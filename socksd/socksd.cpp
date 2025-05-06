#include <netinet/in.h>
#include <optional>
#include <cstring>
#include <memory>
#include <vector>

#include "cactus/core/group.h"
#include "cactus/core/scheduler.h"
#include "cactus/io/view.h"
#include "cactus/net/net.h"

#include "socksd.h"

struct InvalidSOCKS : public std::exception {
public:
    InvalidSOCKS(const std::string& message) : msg_(message) {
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

    Header(uint8_t version, uint8_t command, uint16_t port, uint32_t ip)
        : version(version), command(command), port(htons(port)), ip(ip) {
    }

    Header(uint8_t version, uint8_t command, const cactus::SocketAddress& endpoint)
        : Header(version, command, endpoint.GetPort(), endpoint.GetIp()) {
    }

    static Header Deserialize(const std::string& str);

    static std::vector<std::byte> Serialize(const Header& header);
};

constexpr size_t kHeaderSize = sizeof(Header);
static_assert(kHeaderSize == 8);

Header Header::Deserialize(const std::string& str) {
    if (str.size() != kHeaderSize) {
        throw InvalidSOCKS("Invalid bytetsize of Header");
    }

    const uint8_t* data = reinterpret_cast<const uint8_t*>(str.data());

    uint16_t port;
    std::memcpy(&port, data + 2, sizeof(port));

    uint32_t ip;
    std::memcpy(&ip, data + 4, sizeof(ip));

    return Header{data[0], data[1], port, ip};
}

std::vector<std::byte> Header::Serialize(const Header& header) {
    std::vector<std::byte> bytes(kHeaderSize);

    std::memcpy(bytes.data(), &header, kHeaderSize);

    return bytes;
}

struct Request {
    Header header;
    std::string userid;
    char end;

    static Request Deserialize(const std::string& str) {
        if (str.size() < kHeaderSize) {
            throw InvalidSOCKS("Invalid bytetsize of Request");
        }
        Header header = Header::Deserialize(str.substr(0, 8));

        return {header, str.substr(8, str.size() - 8 - 1), '\0'};
    }

    bool Valid() {
        return header.version == '\x04' && header.command == '\x01';
    }
};

constexpr char kOkReply[] = {
    0x00,                   // version
    0x5a,                   // command
    0x00, 0x00,             // port in network byte order (htons(0))
    0x00, 0x00, 0x00, 0x00  // ip
};

constexpr char kErrorReply[] = {
    0x00,                   // version
    0x5b,                   // command
    0x00, 0x00,             // port in network byte order (htons(0))
    0x00, 0x00, 0x00, 0x00  // ip
};

using namespace std::chrono_literals;

std::optional<Request> ReceiveSocksRequest(std::shared_ptr<cactus::IConn> conn) {
    constexpr size_t kMinRequestSize = 8;
    constexpr size_t kMaxRequestSize = 8 + 256 + 1;

    std::string str(1024, '\0');
    size_t size = 0;

    while (true) {
        auto buf = cactus::View(str).subspan(size);

        cactus::SleepFor(50ms);
        size_t len = conn->Read(buf);
        size += len;

        if (len == 0) {
            return std::nullopt;
        }

        if (size > kMaxRequestSize) {
            break;
        }

        if (size > kMinRequestSize && str[size - 1] == '\0') {
            str.resize(size);

            Request request = Request::Deserialize(str);

            if (!request.Valid()) {
                break;
            }

            return request;
        }
    }

    conn->Write(cactus::View(kErrorReply));
    return std::nullopt;
}

std::optional<std::shared_ptr<cactus::IConn>> ConnectToServerOnRequest(
    std::shared_ptr<cactus::IConn> conn, const Request& request) {
    uint16_t port = request.header.port;
    uint32_t ip = request.header.ip;
    const cactus::SocketAddress& proxy_addr{ip, port};

    try {
        std::shared_ptr<cactus::IConn> proxy_conn = cactus::DialTCP(proxy_addr);
        return proxy_conn;
    } catch (...) {
        conn->Write(cactus::View(kErrorReply));
        return std::nullopt;
    }
}

// we - proxy
void ServeProxyToClient(std::shared_ptr<cactus::IConn> client_conn,
                        std::shared_ptr<cactus::IConn> server_conn) {
    std::vector<std::byte> buf;
    size_t size = 1;

    while (size > 0) {
        cactus::Yield();

        buf.resize(1024);
        size = client_conn->Read(cactus::View(buf));
        buf.resize(size);

        server_conn->Write(cactus::View(buf));
    }

    server_conn->CloseWrite();
}

void ServeProxyToServer(std::shared_ptr<cactus::IConn> client_conn,
                        std::shared_ptr<cactus::IConn> server_conn) {
    std::vector<std::byte> buf;
    size_t size = 1;

    while (size > 0) {
        cactus::Yield();

        buf.resize(1024);
        size = server_conn->Read(cactus::View(buf));
        buf.resize(size);

        client_conn->Write(cactus::View(buf));
    }

    client_conn->CloseWrite();
}

void ServeAsProxy(std::shared_ptr<cactus::IConn> client_conn,
                  std::shared_ptr<cactus::IConn> server_conn) {
    cactus::WaitGroup group;
    group.Spawn([&] { ServeProxyToClient(client_conn, server_conn); });
    group.Spawn([&] { ServeProxyToServer(client_conn, server_conn); });

    group.Wait();
}

void SocksServer::Serve() {
    while (true) {
        std::shared_ptr<cactus::IConn> conn = lsn_->Accept();

        group_.Spawn([client_conn = std::move(conn)] -> void {
            std::optional<Request> request = ReceiveSocksRequest(client_conn);

            if (!request.has_value()) {
                return;
            }

            std::optional<std::shared_ptr<cactus::IConn>> server_conn =
                ConnectToServerOnRequest(client_conn, request.value());

            if (!server_conn.has_value()) {
                return;
            }

            client_conn->Write(cactus::View(kOkReply));

            ServeAsProxy(client_conn, server_conn.value());
        });
    }
}

SocksServer::SocksServer(const cactus::SocketAddress& at) : lsn_(cactus::ListenTCP(at)) {
}

const cactus::SocketAddress& SocksServer::GetAddress() const {
    return lsn_->Address();
}
