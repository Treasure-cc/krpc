#include "krpc/service_registry.h"

#include <iostream>
#include <stdexcept>

namespace {

using krpc::DispatchResult;
using krpc::DispatchStatus;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

DispatchResult echo(std::string_view payload)
{
    return {DispatchStatus::ok, std::string(payload)};
}

void test_registration_and_dispatch()
{
    krpc::ServiceRegistry registry;
    require(registry.register_method("Echo", "Run", echo), "First registration must succeed");
    require(!registry.register_method("Echo", "Run", [](auto) {
        return DispatchResult{DispatchStatus::ok, "replacement"};
    }), "Duplicate registration must be rejected");
    require(registry.register_method("Other", "Run", [](auto) {
        return DispatchResult{DispatchStatus::ok, "other"};
    }), "Two services must be able to use the same method name");

    const std::string_view payload{"\0\xff", 2};
    const auto wire = krpc::encode_rpc_request("Echo", "Run", payload);
    const auto decoded = krpc::decode_rpc_request(wire);
    require(decoded.status == krpc::FrameStatus::complete, "Expected a complete request");
    const auto result = registry.dispatch(decoded.frame);
    require(result.status == DispatchStatus::ok && result.payload == payload,
            "Dispatch must preserve the payload and use the original registration");

    require(registry.dispatch({"Other", "Run", {}}).payload == "other",
            "Dispatch must distinguish methods belonging to different services");
    require(registry.dispatch({"Echo", "Missing", {}}).status == DispatchStatus::unknown_method,
            "Dispatch must reject an unknown method");
    require(registry.dispatch({"Missing", "Run", {}}).status == DispatchStatus::unknown_method,
            "Dispatch must reject an unknown service");
}

void test_handler_failure()
{
    krpc::ServiceRegistry registry;
    registry.register_method("Echo", "Reject", [](auto) {
        return DispatchResult{DispatchStatus::invalid_request};
    });
    registry.register_method("Echo", "Throw", [](auto) -> DispatchResult {
        throw std::runtime_error("handler failed");
    });

    require(registry.dispatch({"Echo", "Reject", {}}).status == DispatchStatus::invalid_request,
            "An explicit handler error must be preserved");
    const auto failure = registry.dispatch({"Echo", "Throw", {}});
    require(failure.status == DispatchStatus::internal_error && failure.payload.empty(),
            "A handler exception must become an internal error");
}

} // namespace

int main()
{
    try {
        test_registration_and_dispatch();
        test_handler_failure();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
