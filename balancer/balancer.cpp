// #include <iostream>
#include <memory>
#include <optional>
#include <system_error>
#include <vector>
#include <atomic>

#include "cactus/core/exceptions.h"
#include "cactus/core/fiber.h"
#include "cactus/core/group.h"
#include "cactus/net/address.h"
#include "cactus/sync/mutex.h"

#include "balancer.h"

using namespace std::chrono_literals;

template <typename T, typename Compare = std::less<T>>
class Heap {
public:
    Heap() = default;

    explicit Heap(const std::vector<T>& values) : data_(values) {
        std::make_heap(data_.begin(), data_.end(), comp_);
    }

    void Push(const T& value) {
        data_.push_back(value);
        std::push_heap(data_.begin(), data_.end(), comp_);
    }

    void Pop() {
        if (data_.empty()) {
            throw std::out_of_range("Heap is empty");
        }
        std::pop_heap(data_.begin(), data_.end(), comp_);
        data_.pop_back();
    }

    T Top() const {
        if (data_.empty()) {
            throw std::out_of_range("Heap is empty");
        }
        return data_.front();
    }

    bool Empty() const {
        return data_.empty();
    }

    size_t Size() const {
        return data_.size();
    }

private:
    std::vector<T> data_;
    Compare comp_ = Compare();
};

struct NetworkError : std::system_error {
    NetworkError(std::string const& msg) : std::system_error(std::error_code{}, msg) {
    }
};

void ServeProxyFromTo(std::shared_ptr<cactus::IConn> from, std::shared_ptr<cactus::IConn> to) {
    std::vector<std::byte> buf;
    size_t size = 1;

    while (size > 0) {
        // std::cerr << "Runs: " << from->RemoteAddress() << " to "
        // << to->RemoteAddress() << "\n";

        buf.resize(1024);
        // std::cerr << "BEFORE: size = from->Read(cactus::View(buf));\n";
        size = from->Read(cactus::View(buf));
        // std::cerr << "AFTER: size = from->Read(cactus::View(buf));\n";
        buf.resize(size);

        // std::cerr << "BEFORE: to->Write(cactus::View(buf));\n";
        to->Write(cactus::View(buf));  // skips if size==0;
        // std::cerr << "AFTER: to->Write(cactus::View(buf));\n";
    }

    to->CloseWrite();
}

void ServeAsProxy(std::shared_ptr<cactus::IConn> client_conn,
                  std::shared_ptr<cactus::IConn> server_conn) {
    cactus::WaitGroup group;

    group.Spawn([client_conn, server_conn] { ServeProxyFromTo(client_conn, server_conn); });
    group.Spawn([client_conn, server_conn] { ServeProxyFromTo(server_conn, client_conn); });

    group.Wait();
}

struct BackendConn {
    const cactus::SocketAddress address;
    bool alive;
    std::atomic<size_t> load = 0;
    const size_t index;
    cactus::ServerGroup group;

    BackendConn(const cactus::SocketAddress& address, size_t index)
        : address(address), alive(true), load(0), index(index) {
    }

    void AddConnection(std::shared_ptr<cactus::IConn> client_conn) {
        std::optional<std::shared_ptr<cactus::IConn>> opt = TryConnectToAddress(address);

        if (!opt.has_value()) {
            alive = false;
            return;
        }

        load.fetch_add(1);
        group.Spawn([client_conn, server_conn = opt.value(), this] {
            ServeAsProxy(client_conn, server_conn);

            load.fetch_sub(1);
            client_conn->Close();
            server_conn->Close();
            // std::cerr << "THE END OF ServeAsProxy of " << client_conn->RemoteAddress() << " to "
            //           << server_conn->RemoteAddress() << "\n\n";
        });
    }

    static std::optional<std::shared_ptr<cactus::IConn>> TryConnectToAddress(
        const cactus::SocketAddress& address) {
        std::shared_ptr<cactus::IConn> server_conn;

        try {
            cactus::TimeoutGuard guard(100ms);

            while (true) {
                try {
                    server_conn = cactus::DialTCP(address);
                    break;
                } catch (const cactus::TimeoutException&) {
                    throw;
                } catch (...) {
                }
            }
        } catch (const cactus::TimeoutException&) {
            return std::nullopt;
        }

        return server_conn;
    }
};

struct BackendComparator {
    bool operator()(const std::shared_ptr<BackendConn>& left,
                    const std::shared_ptr<BackendConn>& right) {
        if (!left->alive) {
            return true;
        }

        if (!right->alive) {
            return false;
        }

        if (left->load != right->load) {
            return left->load > right->load;
        }

        return left->index > right->index;
    }
};

class Balancer : public IBalancer {
public:
    Balancer(const cactus::SocketAddress& at) : lsn_(cactus::ListenTCP(at)) {
    }

    void SetBackends(const std::vector<cactus::SocketAddress>& peers) override {
        cactus::MutexGuard lock(mutex_);

        while (!conns_.Empty()) {
            old_conns_.push_back(conns_.Top());
            conns_.Pop();
        }

        for (size_t i = 0; i < peers.size(); ++i) {
            std::shared_ptr<BackendConn> backend = std::make_shared<BackendConn>(peers[i], i);

            conns_.Push(backend);
        }
    }

    void Run() override {
        group_.Spawn([this] -> void {
            while (true) {
                std::shared_ptr<cactus::IConn> client = lsn_->Accept();

                ProcessClientConnection(client);
            }
        });
    }

    const cactus::SocketAddress& GetAddress() const override {
        return lsn_->Address();
    }

private:
    void ProcessClientConnection(std::shared_ptr<cactus::IConn> client) {
        // cactus::SleepFor(50ms);
        cactus::MutexGuard lock(mutex_);

        bool success = false;

        while (!success) {
            if (conns_.Empty()) {
                // std::cerr << "No backend server to use\n";

                client->Close();
                throw std::system_error();

                return;
            }

            std::shared_ptr<BackendConn> backend = conns_.Top();
            conns_.Pop();

            backend->AddConnection(client);

            // std::cerr << "[balancer] popping index=" << backend->index
            //           << " addr=" << backend->address << "\n";

            if (backend->alive) {
                // std::cerr << "backend->alive == true\n";

                success = true;
                conns_.Push(backend);
            } else {
                // std::cerr << "backend->alive == FALSE\n\n";

                old_conns_.push_back(backend);
            }
        }
    }

private:
    std::unique_ptr<cactus::IListener> lsn_;

    Heap<std::shared_ptr<BackendConn>, BackendComparator> conns_;
    std::vector<std::shared_ptr<BackendConn>> old_conns_;

    cactus::ServerGroup group_;
    cactus::Mutex mutex_;
};

std::unique_ptr<IBalancer> CreateBalancer(const cactus::SocketAddress& address) {
    return std::make_unique<Balancer>(address);
}
