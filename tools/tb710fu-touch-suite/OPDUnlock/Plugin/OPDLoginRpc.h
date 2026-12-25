// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
#include "OPDUnlockCore.h"
#include <chrono>
#include <cerrno>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace opd_unlock {
using RpcClock = std::chrono::steady_clock;

inline bool loginRpc(const char *path, const std::string &request, std::string &reply,
                     RpcClock::time_point deadline, bool waitForLaunch = false) {
    using namespace std::chrono;
    secureZeroString(reply);
    sockaddr_un addr = {};
    addr.sun_family = AF_UNIX;
    if (strlcpy(addr.sun_path, path, sizeof(addr.sun_path)) >= sizeof(addr.sun_path)) return false;
    int fd = -1;
    auto setTimeout = [&](int option) {
        const auto us = duration_cast<microseconds>(deadline - RpcClock::now()).count();
        if (us <= 0) return false;
        timeval tv = {static_cast<time_t>(us / 1000000), static_cast<suseconds_t>(us % 1000000)};
        return setsockopt(fd, SOL_SOCKET, option, &tv, sizeof(tv)) == 0;
    };
    for (;;) {
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) return false;
#ifdef SO_NOSIGPIPE
        const int one = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)) || !setTimeout(SO_SNDTIMEO)) {
#else
        if (!setTimeout(SO_SNDTIMEO)) {
#endif
            close(fd);
            return false;
        }
        if (connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0) break;
        const int err = errno;
        close(fd);
        if (!waitForLaunch || (err != ENOENT && err != ECONNREFUSED)) return false;
        const auto left = duration_cast<microseconds>(deadline - RpcClock::now()).count();
        if (left <= 0) return false;
        usleep(static_cast<useconds_t>(left < 50000 ? left : 50000));
    }
    std::string line = request + "\n";
    size_t offset = 0;
    while (offset < line.size() && setTimeout(SO_SNDTIMEO)) {
#ifdef MSG_NOSIGNAL
        ssize_t n = send(fd, line.data() + offset, line.size() - offset, MSG_NOSIGNAL);
#else
        ssize_t n = write(fd, line.data() + offset, line.size() - offset);
#endif
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        offset += static_cast<size_t>(n);
    }
    const bool sent = offset == line.size();
    secureZeroString(line);
    char buf[4096];
    bool complete = false;
    while (sent && setTimeout(SO_RCVTIMEO)) {
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0 || reply.size() + static_cast<size_t>(n) > 16384) break;
        reply.append(buf, static_cast<size_t>(n));
        if (reply.back() == '\n') { complete = true; break; }
    }
    secureZero(buf, sizeof(buf));
    close(fd);
    if (!complete) secureZeroString(reply);
    return complete;
}
} // namespace opd_unlock
