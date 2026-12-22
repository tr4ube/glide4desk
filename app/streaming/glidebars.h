#pragma once
#include "glide.h"
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <mutex>

namespace Glide {
inline std::atomic<int> visibleOutput{1};
inline std::atomic<bool> poorConnection{false};
inline std::mutex infoLock;
inline QByteArray info;
inline void setInfo(const QByteArray& bytes) {
    std::lock_guard<std::mutex> guard(infoLock);
    info = bytes;
}
inline QByteArray getInfo() {
    std::lock_guard<std::mutex> guard(infoLock);
    return info;
}

// Only accept framed metadata after the companion advertises support.
// Keep each JSON payload separate from one-byte focus and mode commands.
struct BarReader {
    QByteArray line;
    bool negotiated = false;
    bool failed = false;

    template<typename Offer>
    char feed(const QByteArray& bytes, Offer offer) {
        char code = 0;
        for (char byte : bytes) {
            if (!line.isEmpty()) {
                if (byte == '\n') {
                    if (!QJsonDocument::fromJson(line.mid(1)).isObject()) {
                        failed = true;
                        return 0;
                    }
                    setInfo(line.mid(1));
                    line.clear();
                } else if (line.size() < 8192) line.append(byte);
                else {
                    failed = true;
                    return 0;
                }
            } else if (byte == '*' && !negotiated) {
                negotiated = true;
                offer();
            } else if (byte == '@' && negotiated) line.append(byte);
            else if (byte == '+' || byte == '-') remoteMode.store(byte == '+');
            else if (outputFor(byte)) code = byte;
        }
        return code;
    }
};
}
