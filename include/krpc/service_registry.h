#ifndef KRPC_SERVICE_REGISTRY_H
#define KRPC_SERVICE_REGISTRY_H

#include "krpc/rpc_request.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace krpc {

enum class DispatchStatus : std::uint8_t
{
    ok = 0,
    unknown_method = 1,
    invalid_request = 2,
    internal_error = 3
};

struct DispatchResult
{
    DispatchStatus status;
    std::string payload{};
};

class ServiceRegistry
{
public:
    using Handler = std::function<DispatchResult(std::string_view)>;

    // Register before passing the registry to the server. Each handler
    // receives a payload view valid for the duration of the call.
    // Returns false if this service and method are already registered.
    bool register_method(std::string service, std::string method, Handler handler);

    [[nodiscard]] DispatchResult dispatch(const RpcRequest& request) const;

private:
    using Methods = std::map<std::string, Handler>;
    std::map<std::string, Methods> services_;
};

} // namespace krpc

#endif
