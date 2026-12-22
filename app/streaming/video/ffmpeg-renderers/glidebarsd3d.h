#pragma once
#include "../../glidepaint.h"
#include <d3d11.h>
#include <Limelight.h>
#include <wrl/client.h>

class GlideBarsD3D {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    int width=0, height=0, output=0, frames=0, fps=0;
    uint32_t start=0;
    QByteArray info;
    bool poor=false;
    bool logged=false;

public:
    void draw(ID3D11Device* device, ID3D11DeviceContext* ctx, ID3D11Texture2D* target,
              int margin, uint32_t now, bool videoFrame) {
        if (!Glide::remoteMode.load() || margin<28) {
            texture.Reset();
            frames=0;
            start=now;
            return;
        }
        D3D11_TEXTURE2D_DESC desc{};
        target->GetDesc(&desc);
        if (desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM || desc.Width<760 || margin>int(desc.Height/2)) return;
        const int h=qMin(margin,84);
        const int out=Glide::visibleOutput.load();
        const auto data=Glide::getInfo();
        if (data.isEmpty()) return;
        if (videoFrame) ++frames;
        const bool tick=now-start>=1000;
        if (tick) {
            fps=int((frames*1000u+(now-start)/2)/(now-start));
            frames=0;
            start=now;
        }
        if (!texture || tick || data!=info || output!=out || width!=int(desc.Width) ||
            height!=h || poor!=Glide::poorConnection.load()) {
            uint32_t rtt=0,jitter=0;
            LiGetEstimatedRttInfo(&rtt,&jitter);
            poor=Glide::poorConnection.load();
            const auto img=Glide::paintBars(desc.Width,h,data,out,fps,rtt,jitter,poor);
            if (img.isNull()) { texture.Reset(); return; }
            if (!texture || width!=int(desc.Width) || height!=h) {
                texture.Reset();
                desc.Height=2*h;
                desc.BindFlags=desc.MiscFlags=desc.CPUAccessFlags=0;
                desc.Usage=D3D11_USAGE_DEFAULT;
                if (FAILED(device->CreateTexture2D(&desc,nullptr,&texture))) return;
                target->GetDesc(&desc);
            }
            width=desc.Width;
            height=h;
            info=data;
            output=out;
            ctx->UpdateSubresource(texture.Get(),0,nullptr,img.constBits(),UINT(img.bytesPerLine()),0);
            if (!logged) {
                qInfo("glide4desk: client bars painted %d x %d", width, height);
                logged=true;
            }
        }
        for (UINT i=0;i<2;++i) {
            D3D11_BOX box={0,i*UINT(h),0,desc.Width,(i+1)*UINT(h),1};
            ctx->CopySubresourceRegion(target,0,0,i ? desc.Height-h : 0,0,texture.Get(),0,&box);
        }
    }
};
