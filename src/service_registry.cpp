#include "krpc/service_registry.h"

#include <stdexcept>
#include <utility>

namespace krpc {

bool ServiceRegistry::register_method(std::string service, std::string method,
                                      Handler handler)
{
    if (service.empty() || method.empty() || !handler) {
        throw std::invalid_argument("RPC registration requires a service, a method and a handler");
    }

    auto& methods = services_[std::move(service)];
    return methods.try_emplace(std::move(method), std::move(handler)).second;
}

DispatchResult ServiceRegistry::dispatch(const RpcRequest& request) const
{
    const auto service = services_.find(request.service_name);
    if (service == services_.end()) {
        return {DispatchStatus::unknown_method};
    }

    const auto method = service->second.find(request.method_name);
    if (method == service->second.end()) {
        return {DispatchStatus::unknown_method};
    }

    try {
        return method->second(request.payload);
    } catch (...) {
        return {DispatchStatus::internal_error};
    }
}

} // namespace krpc
