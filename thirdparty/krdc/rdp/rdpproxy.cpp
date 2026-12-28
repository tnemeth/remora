/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "rdpproxy.h"

#include <QByteArray>

#include <optional>
#include <utility>

// Replaces the functions of a layer, and calls them
struct Watcher {
    rdpTransportLayer original;
    std::function<void(RdpProxy::Answer)> onAnswer; // Empty once it is known
    QByteArray received;
};

// Sets done once the rest does not matter. Both protocols are told apart by their first byte.
static std::optional<RdpProxy::Answer> readAnswer(const QByteArray &received, bool &done)
{
    using RdpProxy::Answer;
    static constexpr QByteArrayView httpStart("HTTP/1.");
    static constexpr char SocksVersion = 5;
    static constexpr char NoLogin = 0;
    static constexpr char UserAndPassword = 2;
    static constexpr char NoMethod = char(0xff);

    done = false;
    if (received.at(0) == SocksVersion) {
        if (received.size() < 2) {
            return {};
        }
        // The answer to the password has two bytes: a version, then zero for success
        if (received.at(1) == UserAndPassword && received.size() < 4) {
            return {};
        }
        done = true;
        switch (received.at(1)) {
        case NoLogin:
            return Answer::Accepted;
        case UserAndPassword:
            return received.at(3) == 0 ? Answer::Accepted : Answer::LoginRefused;
        case NoMethod:
            return Answer::NoCommonMethod;
        default:
            return {};
        }
    }

    // Such as "HTTP/1.1 407 Proxy Authentication Required"
    static constexpr qsizetype StatusStart = 9;
    static constexpr qsizetype StatusEnd = 12;
    if (!received.startsWith(httpStart.first(qMin(received.size(), httpStart.size())))) {
        done = true;
        return {};
    }
    if (received.size() < StatusEnd) {
        return {};
    }
    done = true;
    const QByteArray status = received.sliced(StatusStart, StatusEnd - StatusStart);
    if (status == "200") {
        return Answer::Accepted;
    }
    return status == "407" ? std::optional(Answer::LoginRefused) : std::nullopt;
}

static int readLayer(void *context, void *data, int bytes)
{
    auto *watcher = static_cast<Watcher *>(context);
    const int count = watcher->original.Read(watcher->original.userContext, data, bytes);
    if (count > 0 && watcher->onAnswer) {
        watcher->received.append(static_cast<const char *>(data), count);
        bool done = false;
        const auto answer = readAnswer(watcher->received, done);
        if (done) {
            const auto onAnswer = std::exchange(watcher->onAnswer, nullptr);
            watcher->received.clear();
            if (answer) {
                onAnswer(*answer);
            }
        }
    }
    return count;
}

static int writeLayer(void *context, const void *data, int bytes)
{
    const rdpTransportLayer &original = static_cast<Watcher *>(context)->original;
    return original.Write(original.userContext, data, bytes);
}

// FreeRDP calls it once, when it frees the layer. It then frees the original context itself.
static BOOL closeLayer(void *context)
{
    auto *watcher = static_cast<Watcher *>(context);
    const BOOL closed = watcher->original.Close(watcher->original.userContext);
    delete watcher;
    return closed;
}

static BOOL waitForLayer(void *context, BOOL waitWrite, DWORD timeout)
{
    const rdpTransportLayer &original = static_cast<Watcher *>(context)->original;
    return original.Wait(original.userContext, waitWrite, timeout);
}

static HANDLE layerEvent(void *context)
{
    const rdpTransportLayer &original = static_cast<Watcher *>(context)->original;
    return original.GetEvent(original.userContext);
}

bool RdpProxy::isUsed(const rdpSettings *settings)
{
    const UINT32 type = freerdp_settings_get_uint32(settings, FreeRDP_ProxyType);
    return type == PROXY_TYPE_HTTP || type == PROXY_TYPE_SOCKS;
}

void RdpProxy::watch(rdpTransportLayer *layer, std::function<void(Answer)> onAnswer)
{
    if (!layer->Read || !layer->Write || !layer->Close || !layer->Wait || !layer->GetEvent) {
        return;
    }
    layer->userContext = new Watcher{.original = *layer, .onAnswer = std::move(onAnswer), .received = {}};
    layer->Read = readLayer;
    layer->Write = writeLayer;
    layer->Close = closeLayer;
    layer->Wait = waitForLayer;
    layer->GetEvent = layerEvent;
}
