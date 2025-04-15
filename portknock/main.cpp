#include <iostream>
#include "portknock.h"

using namespace std::chrono_literals;

int main() {
    cactus::SocketAddress remote("cpp-cactus-25.ru", 0, true);
    const Ports ports{
        {10001, KnockProtocol::TCP}, {10022, KnockProtocol::TCP}, {10003, KnockProtocol::TCP}};
    const cactus::Duration delay = 100ms;

    cactus::Scheduler scheduler;
    scheduler.Run([&] {
        KnockPorts(remote, ports, delay);

        auto conn = cactus::DialTCP({remote.GetIp(), 10080});
        std::cerr << conn->ReadAllToString() << '\n';
    });
}
