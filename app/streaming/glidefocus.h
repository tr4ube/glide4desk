#pragma once

#include "glide.h"
#include "SDL_compat.h"
#include <QHostAddress>
#include <QTcpSocket>
#include <QThread>

// The Qt event loop is suspended while streaming. Use a blocking reader on
// its own thread. Only the SDL thread may issue keyboard or pointer events.
class GlideFocusReader : public QThread
{
public:
    void startForHost() {
        if (!Glide::enabled.load() || !Glide::focusHost) return;
        if (!m_Address.setAddress(QString::fromLatin1(qgetenv("GLIDE4DESK_FOLLOW_IP"))) ||
            !m_Address.isInSubnet(QHostAddress(QStringLiteral("100.64.0.0")), 10)) return;
        start();
    }
    void stop() {
        requestInterruption();
        wait();
    }

protected:
    void run() override {
        while (!isInterruptionRequested()) {
            QTcpSocket socket;
            socket.connectToHost(m_Address, 18767);
            if (socket.waitForConnected(500)) {
                socket.setReadBufferSize(128);
                Uint32 received = SDL_GetTicks();
                while (!isInterruptionRequested() && socket.state() == QAbstractSocket::ConnectedState) {
                    if (!socket.waitForReadyRead(200)) {
                        if (SDL_GetTicks() - received > 1800) break;
                        continue;
                    }
                    const auto data = socket.readAll();
                    if (data.isEmpty()) break;
                    received = SDL_GetTicks();
                    const char code = data.at(data.size()-1);
                    if (code!='L' && code!='R' && code!='l' && code!='r') continue;
                    SDL_Event event{};
                    event.type = SDL_USEREVENT;
                    event.user.code = Glide::focusEvent;
                    event.user.data1 = reinterpret_cast<void*>(static_cast<intptr_t>(code));
                    SDL_PushEvent(&event);
                }
            }
            for (int i=0; i<10 && !isInterruptionRequested(); ++i) msleep(100);
        }
    }
private:
    QHostAddress m_Address;
};
