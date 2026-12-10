#include "krpc/rpc_client.h"

#include "rpc_reply.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <limits>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace krpc {
namespace {

class Socket
{
public:
    Socket()
        : fd_(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, IPPROTO_TCP))
    {
        if (fd_ == -1) {
            throw std::system_error(errno, std::generic_category(), "socket");
        }
    }

    ~Socket() { ::close(fd_); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    int get() const noexcept { return fd_; }

private:
    int fd_;
};

using Clock = std::chrono::steady_clock;

[[noreturn]] void throw_timeout()
{
    throw std::system_error(std::make_error_code(std::errc::timed_out), "RPC call");
}

void wait_for_socket(int fd, short events, Clock::time_point deadline)
{
    pollfd socket{fd, events, 0};
    for (;;) {
        const auto remaining = deadline - Clock::now();
        if (remaining <= Clock::duration::zero()) {
            throw_timeout();
        }
        const auto milliseconds = std::chrono::ceil<std::chrono::milliseconds>(remaining);
        const auto ready = ::poll(&socket, 1, static_cast<int>(milliseconds.count()));
        if (ready < 0 && errno != EINTR) {
            throw std::system_error(errno, std::generic_category(), "poll");
        }
        if (ready > 0) {
            if (Clock::now() >= deadline) {
                throw_timeout();
            }
            return;
        }
    }
}

void connect_until(int fd, const sockaddr_in& endpoint, Clock::time_point deadline)
{
    if (::connect(fd, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0) {
        return;
    }
    if (errno != EINPROGRESS && errno != EINTR) {
        throw std::system_error(errno, std::generic_category(), "connect");
    }
    wait_for_socket(fd, POLLOUT, deadline);

    int error = 0;
    socklen_t size = sizeof(error);
    if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) < 0) {
        throw std::system_error(errno, std::generic_category(), "getsockopt(SO_ERROR)");
    }
    if (error != 0) {
        throw std::system_error(error, std::generic_category(), "connect");
    }
}

void send_all(int fd, std::string_view bytes, Clock::time_point deadline)
{
    while (!bytes.empty()) {
        wait_for_socket(fd, POLLOUT, deadline);
        const auto count = ::send(fd, bytes.data(), bytes.size(), MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            throw std::system_error(errno, std::generic_category(), "send");
        }
        if (count == 0) {
            throw std::runtime_error("Socket send made no progress");
        }
        bytes.remove_prefix(static_cast<std::size_t>(count));
    }
}

void receive_exactly(int fd, void* output, std::size_t size, Clock::time_point deadline)
{
    auto* next = static_cast<char*>(output);
    while (size > 0) {
        wait_for_socket(fd, POLLIN, deadline);
        const auto count = ::recv(fd, next, size, 0);
        if (count < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            throw std::system_error(errno, std::generic_category(), "recv");
        }
        if (count == 0) {
            throw std::runtime_error("Socket closed before the full RPC response arrived");
        }
        next += count;
        size -= static_cast<std::size_t>(count);
    }
}

} // namespace

RpcClient::RpcClient(std::string address, std::uint16_t port,
                     std::chrono::milliseconds timeout)
    : address_(std::move(address)), port_(port), timeout_(timeout)
{
    if (timeout_.count() <= 0 || timeout_.count() > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("RPC timeout must be between 1 and INT_MAX milliseconds");
    }
}

DispatchResult RpcClient::call(std::string_view service, std::string_view method,
                               std::string_view payload) const
{
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port_);
    if (port_ == 0 || address_.find('\0') != std::string::npos ||
        ::inet_pton(AF_INET, address_.c_str(), &endpoint.sin_addr) != 1) {
        throw std::invalid_argument("Expected a numeric IPv4 address and nonzero port");
    }

    const auto request = encode_rpc_request(service, method, payload);
    const auto deadline = Clock::now() + timeout_;
    const Socket socket;
    connect_until(socket.get(), endpoint, deadline);
    send_all(socket.get(), request, deadline);

    std::uint32_t network_size;
    receive_exactly(socket.get(), &network_size, sizeof(network_size), deadline);
    const auto size = ntohl(network_size);
    if (size == 0 || size > max_frame_body_size) {
        throw std::runtime_error("Invalid RPC response size");
    }
    std::string body(size, '\0');
    receive_exactly(socket.get(), body.data(), body.size(), deadline);
    return decode_rpc_reply(body);
}

} // namespace krpc
