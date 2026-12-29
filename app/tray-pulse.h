#pragma once
// The amber knot has three rotationally symmetric folds. Follow one from the
// top through the left bend to the lower right, then rotate it twice.
struct TrayPulse {
    static constexpr unsigned count=30, intervalMs=60;
    HICON frames[count]{};
    ~TrayPulse() { for(auto icon:frames) if(icon) DestroyIcon(icon); }

    struct Point { double x,y; bool front; };
    static Point ribbon(int fold,double t) {
        double u=1-t;
        auto cubic=[&](double a,double b,double c,double d) {
            return u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;
        };
        double x,y;
        bool front=t<1;
        if(front) {
            x=cubic(627,465,337,515);
            y=cubic(250,250,541,793);
        } else {
            t-=1; u=1-t;
            x=cubic(515,673,799,1004);
            y=cubic(793,989,1040,902.5);
        }
        // Rotate about the knot's center in the original 1254 px artwork.
        double a=fold*2.0943951023931953;
        return {627+(x-627)*cos(a)-(y-685)*sin(a),
                685+(x-627)*sin(a)+(y-685)*cos(a),front};
    }

    bool build(HICON source,int size) {
        ICONINFO ii{};
        if(!GetIconInfo(source,&ii)) return false;
        BITMAPINFO info{};
        auto& b=info.bmiHeader;
        b.biSize=sizeof(b); b.biWidth=size; b.biHeight=-size;
        b.biPlanes=1; b.biBitCount=32; b.biCompression=BI_RGB;
        std::vector<RGBQUAD> pixels(size*size);
        HDC dc=GetDC(nullptr);
        bool ok=ii.hbmColor && GetDIBits(dc,ii.hbmColor,0,size,pixels.data(),&info,DIB_RGB_COLORS)==size;
        ReleaseDC(nullptr,dc);
        if(ii.hbmColor) DeleteObject(ii.hbmColor);
        void* bits=nullptr;
        ii.hbmColor=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        ok=ok && ii.hbmColor && bits;
        if(ok) {
            // PNG-backed icons can arrive with straight alpha. Normalize the
            // whole image before blending so translucent edges cannot overflow.
            if(std::any_of(pixels.begin(),pixels.end(),[](RGBQUAD p) {
                return p.rgbReserved && std::max({p.rgbRed,p.rgbGreen,p.rgbBlue})>p.rgbReserved;
            })) {
                for(auto& p:pixels) {
                    p.rgbRed=(p.rgbRed*p.rgbReserved+127)/255;
                    p.rgbGreen=(p.rgbGreen*p.rgbReserved+127)/255;
                    p.rgbBlue=(p.rgbBlue*p.rgbReserved+127)/255;
                }
            }
            // Map each opaque pixel once. Favor the visible face at crossings.
            struct Sample { double phase,gain,edge,glow; };
            std::vector<Sample> samples(pixels.size());
            Point path[3][120];
            for(int j=0;j<3;j++) for(int k=0;k<120;k++)
                path[j][k]=ribbon(j,k<72?k/72.0:1+(k-72)/48.0);
            for(int i=0;i<size*size;i++) {
                auto p=pixels[i];
                double x=(i%size+0.5)*1254/size,y=(i/size+0.5)*1254/size;
                // Feather the halo before the square icon boundary.
                double edge=std::min(1.,std::min({x,y,1254-x,1254-y})/78.);
                samples[i].edge=edge;
                double face=std::clamp((double(p.rgbGreen)/std::max(1,int(p.rgbReserved))-0.31)*3.1,0.,1.);
                double best=1e12,nearest=1e12;
                for(auto& fold:path) for(int k=0;k<120;k++) {
                    auto q=fold[k];
                    double r2=(x-q.x)*(x-q.x)+(y-q.y)*(y-q.y);
                    nearest=std::min(nearest,r2);
                    double score=r2+39000*(q.front?1-face:face);
                    if(score<best) {
                        best=score;
                        samples[i].phase=k/120.;
                        samples[i].gain=(0.58+0.42*face)*exp(-r2/15500.);
                    }
                }
                // Follow the entire silhouette, including the back folds.
                double distance=std::max(0.,sqrt(nearest)-100.);
                samples[i].glow=exp(-distance*distance/13500.);
            }
            for(unsigned f=0;f<count;f++) {
                // Fade both halos completely for three frames while the ribbon keeps moving.
                double pulse=std::max(0.,0.48+0.52*cos(6.283185307179586*f/count));
                for(size_t i=0;i<pixels.size();i++) {
                    auto p=pixels[i];
                    auto [phase,gain,edge,glow]=samples[i];
                    double lag=double(f)/count-phase;
                    lag-=floor(lag+0.25);
                    double width=lag<0?0.065:0.19;
                    double intensity=std::min(1.,1.45*gain*exp(-lag*lag/(width*width)));
                    // Composite a warm glow behind the ribbon in premultiplied BGRA.
                    double halo=0;
                    if(!p.rgbReserved) p={};
                    if(pulse>0 && p.rgbReserved<255) {
                        double x=(i%size+0.5)*1254/size,y=(i/size+0.5)*1254/size;
                        for(auto& fold:path) {
                            auto center=fold[(f*120/count+116)%120];
                            double dx=x-center.x,dy=y-center.y;
                            halo+=exp(-(dx*dx+dy*dy)/33000.);
                        }
                        halo=pulse*std::min(0.94,0.77*glow+0.42*halo)*edge*(255-p.rgbReserved);
                    }
                    auto mix=[&](BYTE original,double target,double amber) {
                        return BYTE(std::lround(original*(1-intensity)+p.rgbReserved*target*intensity+amber*halo));
                    };
                    static_cast<RGBQUAD*>(bits)[i]={mix(p.rgbBlue,1,0.21),mix(p.rgbGreen,1,0.72),
                        mix(p.rgbRed,0.82,1),BYTE(std::lround(p.rgbReserved+halo))};
                }
                frames[f]=CreateIconIndirect(&ii);
                if(!frames[f]) {ok=false; break;}
            }
        }
        if(ii.hbmColor) DeleteObject(ii.hbmColor);
        if(ii.hbmMask) DeleteObject(ii.hbmMask);
        return ok;
    }
};
