#include "portscan.h"

#include <bits/socket.h>
#include <cstdint>
#include <iostream>
#include <memory>
#include <random>

#include "cactus/core/timer.h"
#include "cactus/net/net.h"

Ports ScanPorts(const cactus::SocketAddress& remote, uint16_t start, uint16_t end,
                [[maybe_unused]] cactus::Duration timeout) {
    Ports ports(end - start);

    for (size_t i = 0; uint16_t port : std::views::iota(start, end)) {
        ports[i].first = port;

        cactus::SocketAddress addr(remote.GetIp(), port);

        try {
            cactus::TimeoutGuard guard(timeout);

            std::unique_ptr<cactus::IConn> conn = cactus::DialTCP(addr);

            ports[i].second = PortState::OPEN;
            // std::cerr << port << " - OPEN" << std::endl;
        } catch (const cactus::TimeoutException&) {
            ports[i].second = PortState::TIMEOUT;
            // std::cerr << port << " - TIMEOUT" << std::endl;
        } catch (const std::exception& e) {
            // std::cerr << "Caught exception: " << e.what() << std::endl;

            ports[i].second = PortState::CLOSED;
            // std::cerr << port << " - CLOSED" << std::endl;
        }

        ++i;
    }

    return ports;
}
