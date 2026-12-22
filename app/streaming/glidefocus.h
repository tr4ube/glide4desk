#pragma once

#include "glidebars.h"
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
                socket.setReadBufferSize(16384);
                Glide::BarReader reader;
                Uint32 received = SDL_GetTicks();
                while (!isInterruptionRequested() && socket.state() == QAbstractSocket::ConnectedState) {
                    if (const char cmd = Glide::mapCommand.exchange(0)) {
                        if (Glide::remoteMode.load()) {
                            if (socket.write(&cmd, 1) != 1) break;
                            socket.flush();
                        }
                    }
                    if (!socket.waitForReadyRead(Glide::remoteMode.load() ? 30 : 200)) {
                        if (SDL_GetTicks() - received > 1800) break;
                        continue;
                    }
                    const auto data = socket.readAll();
                    if (data.isEmpty()) break;
                    received = SDL_GetTicks();
                    const char code = reader.feed(data, [&socket]() {
                        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "glide4desk: negotiating client bars");
                        socket.write("!", 1);
                        socket.flush();
                    });
                    if (reader.failed) break;
                    if (!Glide::outputFor(code)) continue;
                    SDL_Event event{};
                    event.type = SDL_USEREVENT;
                    event.user.code = Glide::focusEvent;
                    event.user.data1 = reinterpret_cast<void*>(static_cast<intptr_t>(code));
                    SDL_PushEvent(&event);
                }
            }
            Glide::remoteMode.store(false);
            Glide::setInfo({});
            Glide::mapCommand.store(0);
            for (int i=0; i<10 && !isInterruptionRequested(); ++i) msleep(100);
        }
    }
private:
    QHostAddress m_Address;
};
