#include "portknock.h"
#include <memory>

#include "cactus/core/scheduler.h"
#include "cactus/io/view.h"
#include "cactus/net/address.h"
#include "cactus/net/net.h"

void KnockPorts(const cactus::SocketAddress& remote, const Ports& ports, cactus::Duration delay) {
    cactus::SocketAddress ephemeral_address("0.0.0.0", 0);
    std::unique_ptr<cactus::IPacketConn> udp_conn = cactus::ListenUDP(ephemeral_address);

    for (auto& [port, protocol] : ports) {
        cactus::SocketAddress address(remote.GetIp(), port);

        if (protocol == KnockProtocol::UDP) {
            udp_conn->SendTo({}, address);
        } else {
            auto conn = cactus::DialTCP(address);
            conn->Close();
        }

        cactus::SleepFor(delay);
    }

    udp_conn->Close();
}
