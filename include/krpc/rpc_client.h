#ifndef KRPC_RPC_CLIENT_H
#define KRPC_RPC_CLIENT_H

#include "krpc/service_registry.h"

#include <chrono>
#include <cstdint>

namespace krpc {

class RpcClient
{
public:
    RpcClient(std::string address, std::uint16_t port,
              std::chrono::milliseconds timeout = std::chrono::seconds(5));

    // Each call opens one IPv4 connection and shares one timeout across
    // connect, send and receive. Timeout throws std::system_error with errc::timed_out.
    [[nodiscard]] DispatchResult call(std::string_view service, std::string_view method,
                                      std::string_view payload) const;

private:
    std::string address_;
    std::uint16_t port_;
    std::chrono::milliseconds timeout_;
};

} // namespace krpc

#endif
