#include "krpc/rpc_request.h"

#include "rpc_header.pb.h"

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace krpc {

std::string encode_rpc_request(std::string_view service, std::string_view method,
                               std::string_view payload)
{
    if (service.empty() || method.empty()) {
        throw std::invalid_argument("RPC service and method names must not be empty");
    }
    if (service.size() > max_frame_body_size ||
        method.size() > max_frame_body_size - service.size() ||
        payload.size() > max_frame_body_size - service.size() - method.size()) {
        throw std::length_error("RPC request exceeds the frame size limit");
    }

    proto::RpcHeader header;
    header.set_service_name(service.data(), service.size());
    header.set_method_name(method.data(), method.size());
    header.set_args_size(static_cast<std::uint32_t>(payload.size()));

    std::string header_bytes;
    if (!header.SerializeToString(&header_bytes)) {
        throw std::runtime_error("Unable to serialize the RPC request header");
    }
    return encode_request(header_bytes, payload);
}

DecodeResult<RpcRequest> decode_rpc_request(std::string_view input)
{
    const auto wire = decode_request(input);
    if (wire.status != FrameStatus::complete) {
        return {wire.status};
    }

    proto::RpcHeader header;
    if (!header.ParseFromArray(wire.frame.header.data(),
                               static_cast<int>(wire.frame.header.size())) ||
        header.service_name().empty() || header.method_name().empty() ||
        header.args_size() != wire.frame.payload.size()) {
        return {FrameStatus::invalid, wire.consumed};
    }

    return {FrameStatus::complete, wire.consumed,
            {std::move(*header.mutable_service_name()), std::move(*header.mutable_method_name()),
             wire.frame.payload}};
}

} // namespace krpc
