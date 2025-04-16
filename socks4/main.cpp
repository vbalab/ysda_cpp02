#include <iostream>

#include "socks4.h"

int main() {
    Proxy proxy1({"cpp-cactus-25.ru", 12000, true}, "prime");
    Proxy proxy2({"4.4.4.4", 80}, "prime");
    const std::vector<Proxy> proxies({proxy1, proxy2});

    const cactus::SocketAddress endpoint("8.8.8.8", 443, false);

    cactus::Scheduler scheduler;
    scheduler.Run([&] {
        auto conn = DialProxyChain(proxies, endpoint);

        std::cerr << conn->ReadAllToString() << '\n';
    });
}