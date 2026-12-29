// Tiny HTTP backend for exercising router/model lifecycle without loading model weights.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <cstdlib>
int main(int argc,char** argv) {
    int port=0; for(int i=1;i+1<argc;++i) if(std::string(argv[i])=="--port") port=atoi(argv[++i]);
    if(!port) return 2;
    WSADATA w; WSAStartup(MAKEWORD(2,2),&w);
    SOCKET server=socket(AF_INET,SOCK_STREAM,0); sockaddr_in address{};
    address.sin_family=AF_INET; address.sin_addr.s_addr=htonl(INADDR_LOOPBACK); address.sin_port=htons((u_short)port);
    if(bind(server,(sockaddr*)&address,sizeof(address))||listen(server,8)) return 3;
    for(;;) {
        SOCKET client=accept(server,nullptr,nullptr); if(client==INVALID_SOCKET) break;
        char buffer[8192]; int n=recv(client,buffer,sizeof(buffer),0);
        if(n>=5 && std::string(buffer,5)=="POST ") {
            std::string request(buffer,n);
            while(request.find("\r\n\r\n")==std::string::npos && (n=recv(client,buffer,sizeof(buffer),0))>0)
                request.append(buffer,n);
            auto len=request.find("Content-Length:");
            if(len!=std::string::npos) {
                auto total=request.find("\r\n\r\n")+4+std::atoi(request.c_str()+len+15);
                while(request.size()<total && (n=recv(client,buffer,sizeof(buffer),0))>0) request.append(buffer,n);
            }
            // Hold the request open both before the first byte and between SSE chunks.
            Sleep(2500);
            const std::string header="HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n";
            const std::string first=header+"data: {\"choices\":[{\"delta\":{\"content\":\"hello\"}}]}\n\n";
            send(client,first.data(),(int)first.size(),0);
            Sleep(2500);
            const std::string end="data: [DONE]\n\n";
            send(client,end.data(),(int)end.size(),0);
            closesocket(client);
            continue;
        }
        std::string body="{\"data\":[{\"id\":\"mock\",\"object\":\"model\"}]}";
        std::string response="HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
        send(client,response.data(),(int)response.size(),0); closesocket(client);
    }
    closesocket(server); WSACleanup(); return 0;
}
