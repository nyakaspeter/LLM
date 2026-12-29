#pragma once
// llama-swap v286 sends an initial snapshot and incremental updates as SSE.
// Keep only IDs. No request bodies or headers are written to the tray log.
struct ActivityFeed {
    std::set<std::string> ids;
    std::atomic<bool> busy{false};
    void apply(const std::string& line) {
        if(line.compare(0,5,"data:")!=0 || line.find("\"inflight\"")==std::string::npos) return;
        auto envelope=json::parse(line.begin()+5,line.end());
        if(envelope.value("type","")!="inflight") return;
        auto event=json::parse(envelope.at("data").get<std::string>());
        auto op=event.at("operation").get<std::string>();
        if(op=="snapshot") {
            ids.clear();
            if(event.contains("requests"))
                for(const auto& item:event.at("requests")) ids.insert(item.at("id").get<std::string>());
        } else if(op=="upsert") ids.insert(event.at("request").at("id").get<std::string>());
        else if(op=="remove") ids.erase(event.at("id").get<std::string>());
    }

    // Only the reader thread touches the SSE parser. Asynchronous WinHTTP lets
    // shutdown cancel an idle read even when monitoring someone else's router.
    struct Read {
        Handle ready{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
        Handle closed{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
        DWORD status=0,bytes=0;
        char data[16384];
        static void CALLBACK completed(HINTERNET,DWORD_PTR context,DWORD status,LPVOID info,DWORD size) {
            if(!context) return;
            auto& r=*reinterpret_cast<Read*>(context);
            if(status==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) { SetEvent(r.closed); return; }
            if(status!=WINHTTP_CALLBACK_STATUS_REQUEST_ERROR && status!=WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE &&
               status!=WINHTTP_CALLBACK_STATUS_READ_COMPLETE &&
               status!=WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE && status!=WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE) return;
            r.status=status;
            r.bytes=status==WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE?*static_cast<DWORD*>(info):size;
            SetEvent(r.ready);
        }
        bool wait(HANDLE stop,DWORD expected) {
            HANDLE events[]={stop,ready.h};
            return WaitForMultipleObjects(2,events,FALSE,INFINITE)==WAIT_OBJECT_0+1 && status==expected;
        }
    };
    void listen(unsigned port,HANDLE stop,HWND window,UINT update) {
        auto publish=[&](bool active) {
            if(busy.exchange(active)!=active) PostMessageW(window,update,0,0);
        };
        while(WaitForSingleObject(stop,0)==WAIT_TIMEOUT) {
            Internet session(WinHttpOpen(L"LLM Server/1",WINHTTP_ACCESS_TYPE_NO_PROXY,
                             WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));
            if(!session.h) break;
            WinHttpSetTimeouts(session,1000,1000,2000,60000);
            Internet conn(WinHttpConnect(session,L"127.0.0.1",(INTERNET_PORT)port,0));
            if(!conn.h) break;
            Internet req(WinHttpOpenRequest(conn,L"GET",L"/api/events",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0));
            Read r;
            if(!req.h || !r.ready.h || !r.closed.h) break;
            auto context=reinterpret_cast<DWORD_PTR>(&r);
            if(!WinHttpSetOption(req,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context)) ||
               WinHttpSetStatusCallback(req,Read::completed,WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS|WINHTTP_CALLBACK_FLAG_HANDLES,0)
                   ==WINHTTP_INVALID_STATUS_CALLBACK) break;
            DWORD code=0,size=sizeof(code);
            try {
                if(WinHttpSendRequest(req,L"Accept: text/event-stream\r\n",-1L,nullptr,0,0,context) &&
                   r.wait(stop,WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) &&
                   WinHttpReceiveResponse(req,nullptr) && r.wait(stop,WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE) &&
                   WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&size,nullptr) && code==200) {
                    std::string pending;
                    while(WinHttpQueryDataAvailable(req,nullptr) &&
                          r.wait(stop,WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE) && r.bytes &&
                          WinHttpReadData(req,r.data,std::min<DWORD>(sizeof(r.data),r.bytes),nullptr) &&
                          r.wait(stop,WINHTTP_CALLBACK_STATUS_READ_COMPLETE) && r.bytes) {
                        pending.append(r.data,r.bytes);
                        size_t pos=0,end;
                        while((end=pending.find('\n',pos))!=std::string::npos) {
                            apply(pending.substr(pos,end-pos));
                            pos=end+1;
                        }
                        pending.erase(0,pos);
                        if(pending.size()>1024*1024) break;
                        publish(!ids.empty());
                    }
                }
            } catch(const json::exception&) { /* reconnect to get a fresh snapshot */ }
            ids.clear(); publish(false);
            WinHttpCloseHandle(req.h); req.h=nullptr;
            WaitForSingleObject(r.closed,INFINITE);
            if(WaitForSingleObject(stop,1000)!=WAIT_TIMEOUT) break;
        }
    }
};
