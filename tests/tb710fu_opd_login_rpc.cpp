// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "OPDLoginRpc.h"
#include <cassert>
#include <thread>
using namespace opd_unlock;
using namespace std::chrono_literals;

int main() {
    char tmp[] = "/tmp/opd-rpc.XXXXXX";
    assert(mkdtemp(tmp));
    sockaddr_un addr = {};
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/test", tmp);
    std::string reply;
    auto begin = RpcClock::now();
    assert(!loginRpc(addr.sun_path, "test", reply, begin + 100ms, true));
    assert(RpcClock::now() - begin < 400ms);
    for (int mode = 0; mode < 3; ++mode) {
        const int listener = socket(AF_UNIX, SOCK_STREAM, 0);
        assert(listener >= 0);
        std::thread peer([&] {
            usleep(30000);
            assert(bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0);
            assert(listen(listener, 1) == 0);
            const int fd = accept(listener, nullptr, nullptr);
            assert(fd >= 0);
            char request[80];
            assert(read(fd, request, sizeof(request)) > 0);
            if (mode == 0) assert(write(fd, "{}\n", 3) == 3);
            if (mode == 1) assert(write(fd, "{", 1) == 1);
            if (mode == 2) usleep(400000);
            close(fd);
        });
        begin = RpcClock::now();
        const bool ok = loginRpc(addr.sun_path, "test", reply, begin + 180ms, true);
        assert(ok == (mode == 0));
        assert(reply == (ok ? "{}\n" : ""));
        assert(RpcClock::now() - begin < 350ms);
        peer.join();
        close(listener);
        unlink(addr.sun_path);
    }
    assert(rmdir(tmp) == 0);
    puts("PASS: missing, delayed, truncated and stalled local replies");
}
