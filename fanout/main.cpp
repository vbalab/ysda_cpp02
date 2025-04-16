#include <iostream>

#include "cactus/net/address.h"
#include "fanout.h"

int main() {
    cactus::SocketAddress address({"cpp-cactus-25.ru", 13000, true});

    cactus::Scheduler scheduler;
    scheduler.Run([&] { std::cerr << Fanout(address) << '\n'; });
}
