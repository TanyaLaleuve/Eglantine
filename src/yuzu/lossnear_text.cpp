// SPDX-License-Identifier: GPL-3.0-or-later
// (lossnear) THE LOSSNEAR CONSOLE'S TEXT INPUT. Added by the TanyaLaleuve/Eglantine fork.
//
// When a game asks for text (a name, a message), the Lossnear application shows ITS on-screen keyboard - usable with
// the gamepad, over the game - instead of Eglantine's Qt dialog, which a player on a couch cannot reach. Same pipe and
// same protocol as the Lossnear fork of Ryujinx (--text-input-pipe): one JSON line each way,
//   request  {"prompt": "...", "initial": "...", "maxLength": 32}
//   reply    {"accepted": true, "text": "..."}
// One request at a time; the application creates a fresh pipe server for each one.

#include "yuzu/lossnear_text.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>

#include "common/logging/log.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace Lossnear {

bool TextInputAvailable() {
    return !qEnvironmentVariable("LOSSNEAR_TEXT_INPUT_PIPE").isEmpty();
}

std::optional<TextInputReply> AskText(const std::u16string& prompt, const std::u16string& initial,
                                      int max_length) {
#ifdef _WIN32
    const QString channel = qEnvironmentVariable("LOSSNEAR_TEXT_INPUT_PIPE");
    if (channel.isEmpty()) {
        return std::nullopt;
    }
    const std::wstring path = L"\\\\.\\pipe\\" + channel.toStdWString();

    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 20 && pipe == INVALID_HANDLE_VALUE; ++attempt) {
        pipe = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_PIPE_BUSY) {
                WaitNamedPipeW(path.c_str(), 250);
            } else {
                Sleep(100);
            }
        }
    }
    if (pipe == INVALID_HANDLE_VALUE) {
        LOG_WARNING(Frontend, "(lossnear) text input: no pipe {}, Eglantine's own keyboard instead",
                    channel.toStdString());
        return std::nullopt;
    }

    QJsonObject request;
    request.insert(QStringLiteral("prompt"), QString::fromStdU16String(prompt));
    request.insert(QStringLiteral("initial"), QString::fromStdU16String(initial));
    request.insert(QStringLiteral("maxLength"), max_length > 0 ? max_length : 32);
    QByteArray line = QJsonDocument(request).toJson(QJsonDocument::Compact);
    line.append('\n');

    DWORD written = 0;
    bool ok = WriteFile(pipe, line.constData(), static_cast<DWORD>(line.size()), &written, nullptr) &&
              written == static_cast<DWORD>(line.size());

    // The answer comes when the player is done: wait for it, as long as it takes.
    QByteArray reply;
    while (ok && !reply.contains('\n')) {
        char buffer[512];
        DWORD read = 0;
        if (!ReadFile(pipe, buffer, sizeof buffer, &read, nullptr) || read == 0) {
            break;
        }
        reply.append(buffer, static_cast<qsizetype>(read));
    }
    CloseHandle(pipe);

    const qsizetype end = reply.indexOf('\n');
    const QJsonDocument document = QJsonDocument::fromJson(end >= 0 ? reply.left(end) : reply);
    if (!ok || !document.isObject()) {
        LOG_WARNING(Frontend, "(lossnear) text input: no usable answer, Eglantine's own keyboard instead");
        return std::nullopt;
    }

    const QJsonObject object = document.object();
    TextInputReply result;
    result.accepted = object.value(QStringLiteral("accepted")).toBool(false);
    result.text = object.value(QStringLiteral("text")).toString().toStdU16String();
    if (max_length > 0 && result.text.size() > static_cast<std::size_t>(max_length)) {
        result.text.resize(static_cast<std::size_t>(max_length));
    }
    LOG_INFO(Frontend, "(lossnear) text input: {}", result.accepted ? "accepted" : "given up");
    return result;
#else
    (void)prompt;
    (void)initial;
    (void)max_length;
    return std::nullopt;
#endif
}

} // namespace Lossnear
