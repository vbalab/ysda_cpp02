#include <cstdint>
#include <iostream>
#include "cactus/core/timer.h"
#include "cactus/net/address.h"
#include "portscan.h"

using namespace std::chrono_literals;

int main() {
    cactus::SocketAddress remote("cpp-cactus-25.ru", 0, true);
    const uint16_t start = 11000;
    const uint16_t end = 12000;
    const cactus::Duration timeout = 200ms;

    cactus::Scheduler scheduler;
    scheduler.Run([&] {
        Ports ports = ScanPorts(remote, start, end, timeout);

        for (auto& [port, state] : ports) {
            if (state != PortState::OPEN) {
                continue;
            }

            cactus::SocketAddress address(remote.GetIp(), port);
            std::unique_ptr<cactus::IConn> conn = cactus::DialTCP(address);

            std::cerr << conn->ReadAllToString() << '\n';
        }
    });
}
