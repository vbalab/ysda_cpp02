#include <array>
#include <vector>
#include <memory>
#include <string>
#include <cstddef>
#include <numeric>
#include <cstdint>

#include "fanout.h"
#include "cactus/io/view.h"
#include "cactus/net/net.h"

uint64_t FanoutOfNormalHumanBeing(std::unique_ptr<cactus::IConn>& conn,
                                  const cactus::SocketAddress& address) {
    uint64_t n;
    conn->ReadFull(cactus::View(n));

    // uint64_t* tokens = new uint64_t(n);  // too lazy to delete[] later
    // conn->ReadFull(cactus::View(tokens, n));

    std::vector<uint64_t> tokens(n);
    conn->ReadFull(cactus::View(tokens));

    uint32_t ip = address.GetIp();
    uint16_t port = address.GetPort();

    std::vector<std::unique_ptr<cactus::IConn>> connections(n);
    for (size_t i = 0; i < n; ++i) {
        uint16_t dep_port = port + i + 1;
        connections[i] = cactus::DialTCP({ip, dep_port});

        connections[i]->Write(cactus::View(tokens[i]));
    }

    std::vector<uint64_t> secrets(n);
    for (size_t i = 0; i < n; ++i) {
        connections[i]->ReadFull(cactus::View(secrets[i]));
        // std::cerr << secrets[i] << '\n';
    }

    uint64_t answer = std::reduce(std::begin(secrets), std::end(secrets), 0ul);

    return answer;
}

std::string Fanout(const cactus::SocketAddress& address) {
    auto conn = cactus::DialTCP(address);

    return "sum is " + std::to_string(FanoutOfNormalHumanBeing(conn, address));
}