// Synthetic letterbox test, no capture or real streaming session.
#include "../../app/streaming/video/ffmpeg-renderers/glidebarsd3d.h"
#include <QGuiApplication>
#include <cassert>
#include <vector>
#include <cstdio>
using Microsoft::WRL::ComPtr;

bool LiGetEstimatedRttInfo(uint32_t* rtt, uint32_t* jitter) {
    *rtt = 24;
    *jitter = 3;
    return true;
}

int main(int argc, char** argv) {
    QGuiApplication app(argc,argv);
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
                                      D3D11_SDK_VERSION,&dev,nullptr,&ctx)));
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=1920; desc.Height=1200; desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, readback;
    assert(SUCCEEDED(dev->CreateTexture2D(&desc,nullptr,&target)));
    desc.Usage=D3D11_USAGE_STAGING;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.BindFlags=0;
    assert(SUCCEEDED(dev->CreateTexture2D(&desc,nullptr,&readback)));
    GlideBarsD3D bars;
    constexpr unsigned sentinel=0xff207006;
    std::vector<unsigned> pixels(1920*1200,sentinel);
    Glide::setInfo(R"({"dark":"requested","screens":[{"id":3,"ws":2,"apps":"Firefox  +2"},{"id":1,"ws":3,"spaces":[1,2,3,4,5]},{"id":2,"ws":1,"apps":"Discord  +1","urgent":true}]})");
    auto check=[&](bool on,int margin,bool frame,UINT ms) {
        Glide::remoteMode=on;
        ctx->UpdateSubresource(target.Get(),0,nullptr,pixels.data(),1920*4,0);
        bars.draw(dev.Get(),ctx.Get(),target.Get(),margin,ms,frame);
        ctx->CopyResource(readback.Get(),target.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        assert(SUCCEEDED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&map)));
        for(unsigned y=0;y<1200;++y) {
            const auto row=reinterpret_cast<unsigned*>(static_cast<char*>(map.pData)+y*map.RowPitch);
            const bool painted=on && margin==60 && (y<60 || y>=1140);
            for(unsigned x=0;x<1920;++x) assert((row[x]!=sentinel)==painted);
        }
        ctx->Unmap(readback.Get(),0);
    };
    check(true,60,true,1200);
    check(true,60,false,1216);
    Glide::visibleOutput=3;
    check(true,60,true,1250);
    check(false,60,true,1270);
    check(true,0,true,1310);
    puts("PASS both 60px bands, 1920x1080 untouched, slide redraw, mode off, no space");
}
