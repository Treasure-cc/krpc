#include "krpc/rpc_client.h"

#include "rpc_reply.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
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
    Socket() : fd_(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP))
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

void send_all(int fd, std::string_view bytes)
{
    while (!bytes.empty()) {
        const auto count = ::send(fd, bytes.data(), bytes.size(), MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) {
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

void receive_exactly(int fd, void* output, std::size_t size)
{
    auto* next = static_cast<char*>(output);
    while (size > 0) {
        const auto count = ::recv(fd, next, size, 0);
        if (count < 0) {
            if (errno == EINTR) {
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

RpcClient::RpcClient(std::string address, std::uint16_t port)
    : address_(std::move(address)), port_(port)
{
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
    const Socket socket;
    if (::connect(socket.get(), reinterpret_cast<const sockaddr*>(&endpoint),
                  sizeof(endpoint)) < 0) {
        throw std::system_error(errno, std::generic_category(), "connect");
    }
    send_all(socket.get(), request);

    std::uint32_t network_size;
    receive_exactly(socket.get(), &network_size, sizeof(network_size));
    const auto size = ntohl(network_size);
    if (size == 0 || size > max_frame_body_size) {
        throw std::runtime_error("Invalid RPC response size");
    }
    std::string body(size, '\0');
    receive_exactly(socket.get(), body.data(), body.size());
    return decode_rpc_reply(body);
}

} // namespace krpc
