#ifndef KRPC_RPC_CLIENT_H
#define KRPC_RPC_CLIENT_H

#include "krpc/service_registry.h"

#include <cstdint>

namespace krpc {

class RpcClient
{
public:
    RpcClient(std::string address, std::uint16_t port);

    // Opens one blocking IPv4 connection for one call.
    [[nodiscard]] DispatchResult call(std::string_view service, std::string_view method,
                                      std::string_view payload) const;

private:
    std::string address_;
    std::uint16_t port_;
};

} // namespace krpc

#endif
