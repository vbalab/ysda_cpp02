#include "socks4.h"

#include <iostream>
#include <string>
#include <vector>
#include <cstddef>
#include <exception>
#include "cactus/net/net.h"
#include <netinet/in.h>

/*
Sends Request:
+----+----+---------+-----------------+--------....-----+
| VN | CD | DSTPORT |     DSTIP       | USERID      NULL|
+----+----+---------+-----------------+--------....-----+
  1    1      2             4           variable     1    bytes

1. VN: 0x04 (SOCKS4)

2. CD - Status code: 0x01 (Connect command)

USERID: Null-terminated string

---

Receives Response:
+----+----+---------+-------------------+
| VN | CD | DSTPORT |      DSTIP        |
+----+----+---------+-------------------+
  1    1      2              4            bytes

1. VN: 0x00 (Ignored)

2. CD - Status code:

    - 0x5a = request granted
    - 0x5b = request rejected
    - 0x5c, 0x5d = other errors

3. DSTPORT & DSTIP: usually just mirrored or set to zero

*/

struct InvalidSOCKSResponse : public std::exception {
public:
    InvalidSOCKSResponse(const std::string& message) : msg_(message) {
    }

    const char* what() const noexcept override {
        return msg_.c_str();
    }

private:
    const std::string msg_;
};

struct Header {
    uint8_t version;
    uint8_t command;
    uint16_t port;
    uint32_t ip;

    Header(uint16_t port, uint32_t ip) : version(4), command(1), port(htons(port)), ip(ip) {
    }

    Header(const cactus::SocketAddress& endpoint) : Header(endpoint.GetPort(), endpoint.GetIp()) {
    }
};

constexpr size_t kHeaderSize = sizeof(Header);
static_assert(kHeaderSize == 8);

std::vector<std::byte> SerializeRequest(const Header& header, const std::string& userid) {
    const size_t userid_size = userid.size();

    std::vector<std::byte> bytes(kHeaderSize + userid_size + 1);  // +1 for null terminator

    std::memcpy(bytes.data(), &header, kHeaderSize);
    std::memcpy(bytes.data() + kHeaderSize, userid.c_str(), userid_size);
    bytes[kHeaderSize + userid_size] = std::byte{0};  // null terminator

    return bytes;
}

void CheckValidSOCKSConnection(cactus::IConn* conn) {
    std::array<std::byte, 8> buffer{};
    cactus::MutableView read_buf{buffer};

    size_t size = conn->Read(read_buf);
    if (size < 8) {
        throw InvalidSOCKSResponse("Invalid byte size of response");
    }

    std::string_view view(reinterpret_cast<const char*>(read_buf.data()), size);

    if (view[0] != 0x00) {
        throw InvalidSOCKSResponse("Invalid version byte (VN)");
    }

    if (view[1] != 0x5a) {
        throw InvalidSOCKSResponse("Reply Code (CD): Request is not granted");
    }
}

// The proxy server attempts to connect to the destination IP:port on behalf of the client.
// Once Proxy 1 grants your request, it dials a new TCP socket to Proxy 2.
// Now your bytes flow raw through Proxy 1 into Proxy 2. From Proxy 2’s perspective, you’re just
// another TCP client.
void Sock4Connect(cactus::IConn* conn, const cactus::SocketAddress& endpoint,
                  const std::string& user) {
    Header header(endpoint);
    std::vector<std::byte> bytes = SerializeRequest(header, user);
    cactus::ConstView write_buf(bytes.data(), bytes.size());

    conn->Write(write_buf);

    CheckValidSOCKSConnection(conn);
}

std::unique_ptr<cactus::IConn> DialProxyChain(const std::vector<Proxy>& proxies,
                                              const cactus::SocketAddress& endpoint) {
    if (proxies.empty()) {
        return cactus::DialTCP(endpoint);
    }

    auto conn = cactus::DialTCP(proxies[0].proxy_address);

    for (size_t i = 1; i < proxies.size(); ++i) {
        Sock4Connect(conn.get(), proxies[i].proxy_address, proxies[i - 1].username);
    }

    Sock4Connect(conn.get(), endpoint, proxies.back().username);

    return conn;
}
