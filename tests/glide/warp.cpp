// Build from a Visual Studio x64 developer prompt:
// cl /std:c++17 /EHsc tests\glide\warp.cpp d3d11.lib
#include "../../app/streaming/video/ffmpeg-renderers/glided3d.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using Microsoft::WRL::ComPtr;
int main() {
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    assert(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
                                      D3D11_SDK_VERSION,&dev,nullptr,&ctx)));
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=8; desc.Height=2; desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, readback;
    assert(SUCCEEDED(dev->CreateTexture2D(&desc,nullptr,&target)));
    desc.Usage=D3D11_USAGE_STAGING;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.BindFlags=0;
    assert(SUCCEEDED(dev->CreateTexture2D(&desc,nullptr,&readback)));

    GlideD3D slide;
    for (int direction : {-1,1}) {
        slide.reset();
        auto frame = [&](unsigned base, int request, unsigned tick, bool key, unsigned moved) {
            unsigned pixels[16];
            for(unsigned i=0;i<16;i++) pixels[i]=base+i;
            ctx->UpdateSubresource(target.Get(),0,nullptr,pixels,32,0);
            slide.compose(dev.Get(),ctx.Get(),target.Get(),request,tick,key);
            ctx->CopyResource(readback.Get(),target.Get());
            D3D11_MAPPED_SUBRESOURCE map{};
            assert(SUCCEEDED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&map)));
            for(unsigned y=0;y<2;y++) {
                auto row = reinterpret_cast<unsigned*>(static_cast<char*>(map.pData)+y*map.RowPitch);
                for(unsigned x=0;x<8;x++) {
                    int src = int(x)+direction*int(moved);
                    auto source = (src<0 || src>=8) ? base : 100;
                    assert(row[x] == source + y*8 + ((src+8)%8));
                }
            }
            ctx->Unmap(readback.Get(),0);
        };
        frame(100,0,1,false,0);
        frame(101,direction,10,false,0);
        frame(200,0,50,true,0);
        frame(300,0,155,false,4);
        frame(400,0,260,false,8);
    }
    puts("PASS D3D11 WARP: wait, both directions, live frame, reset, final frame");
}
