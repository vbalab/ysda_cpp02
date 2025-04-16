#include <cstdint>
#include <iostream>

#include "cactus/io/view.h"
#include "cactus/net/address.h"
#include "fanout.h"

int main() {
    cactus::SocketAddress address({"cpp-cactus-25.ru", 13000, true});

    cactus::Scheduler scheduler;
    scheduler.Run([&] { 
        auto conn = cactus::DialTCP(address);

        uint64_t answer = FanoutOfNormalHumanBeing(conn, address);
        
        conn->Write(cactus::View(answer));
        std::cerr << conn->ReadAllToString() << '\n';
    });
}
