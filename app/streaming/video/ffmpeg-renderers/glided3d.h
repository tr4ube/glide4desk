#pragma once

#include "../../glide.h"
#include <d3d11.h>
#include <wrl/client.h>

// Owned and used only by the D3D render thread. Never map a streamed frame
// onto the CPU. All textures stay local to this device and this swap chain.
class GlideD3D
{
public:
    void reset() {
        m_Old.Reset();
        m_Live.Reset();
        m_Direction = 0;
        m_Started = 0;
        m_Animating = false;
        m_Disabled = false;
    }

    bool animating() const { return m_Animating.load(); }
    int takeStarted() { int ticket = m_Started; m_Started = 0; return ticket; }

    void compose(ID3D11Device* device, ID3D11DeviceContext* context,
                 ID3D11Texture2D* target, int direction, uint32_t now, bool keyframe)
    {
        if (m_Disabled) return;
        if (!m_Old) {
            target->GetDesc(&m_Desc);
            m_Desc.BindFlags = m_Desc.MiscFlags = m_Desc.CPUAccessFlags = 0;
            m_Desc.Usage = D3D11_USAGE_DEFAULT;
            if (FAILED(device->CreateTexture2D(&m_Desc, nullptr, &m_Old))) {
                m_Disabled = true;
                return;
            }
            context->CopyResource(m_Old.Get(), target);
            m_Started = direction;
            return;
        }

        if (direction) {
            if (animating()) {
                // Reverse from the last visible composite, not the stale endpoint.
                // Leave the incoming frame intact in case it is already an IDR.
                Microsoft::WRL::ComPtr<ID3D11Texture2D> snapshot;
                if (SUCCEEDED(device->CreateTexture2D(&m_Desc, nullptr, &snapshot))) {
                    paint(context, snapshot.Get(), now);
                    m_Old.Swap(snapshot);
                }
                m_Animating = false;
            }
            m_Direction = direction;
            m_Start = now;
            m_Waiting = true;
        }
        // A monitor switch usually restarts the encoder. Hold the previous
        // image until an intra frame arrives, with a bounded fallback.
        if (m_Direction && m_Waiting) {
            if (!keyframe && now - m_Start < 120) {
                context->CopyResource(target, m_Old.Get());
                return;
            }
            m_Start = now;
            m_Waiting = false;
            m_Started = m_Direction;
        }

        if (!m_Direction || now - m_Start >= 210) {
            m_Direction = 0;
            m_Animating = false;
            context->CopyResource(m_Old.Get(), target);
            return;
        }

        if (!m_Live && FAILED(device->CreateTexture2D(&m_Desc, nullptr, &m_Live))) {
            reset();
            m_Disabled = true;
            return;
        }
        context->CopyResource(m_Live.Get(), target);
        m_Animating = true;
        paint(context, target, now);
    }

    // Advance the slide independently of decoding. Never reuse a decoder
    // surface or increment the video frame statistics for these presents.
    void paint(ID3D11DeviceContext* context, ID3D11Texture2D* target, uint32_t now) {
        if (!animating()) return;
        if (now - m_Start >= 210) {
            context->CopyResource(target, m_Live.Get());
            context->CopyResource(m_Old.Get(), m_Live.Get());
            m_Direction = 0;
            m_Animating = false;
            return;
        }
        const auto s = Glide::strips(m_Desc.Width, m_Direction, now - m_Start);
        auto copy = [&](ID3D11Texture2D* src, UINT x, UINT dest, UINT width) {
            if (width) {
                D3D11_BOX box = {x, 0, 0, x + width, m_Desc.Height, 1};
                context->CopySubresourceRegion(target, 0, dest, 0, 0, src, 0, &box);
            }
        };
        copy(m_Old.Get(), s.oldX, s.oldDest, s.oldWidth);
        copy(m_Live.Get(), s.newX, s.newDest, s.newWidth);
    }

private:
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_Old, m_Live;
    D3D11_TEXTURE2D_DESC m_Desc{};
    uint32_t m_Start = 0;
    std::atomic<bool> m_Animating{false};
    int m_Started = 0;
    int m_Direction = 0;
    bool m_Waiting = false;
    bool m_Disabled = false;
};
