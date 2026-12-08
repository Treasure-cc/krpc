#ifndef KRPC_RPC_REPLY_H
#define KRPC_RPC_REPLY_H

#include "krpc/service_registry.h"

#include <stdexcept>

namespace krpc {

inline std::string encode_rpc_reply(const DispatchResult& reply)
{
    if (reply.payload.size() >= max_frame_body_size) {
        return encode_response(std::string(1, static_cast<char>(DispatchStatus::internal_error)));
    }

    std::string body(1, static_cast<char>(reply.status));
    body += reply.payload;
    return encode_response(body);
}

inline DispatchResult decode_rpc_reply(std::string_view body)
{
    if (body.empty()) {
        throw std::runtime_error("RPC response has no status");
    }
    const auto status = static_cast<unsigned char>(body.front());
    if (status > static_cast<unsigned char>(DispatchStatus::internal_error)) {
        throw std::runtime_error("RPC response has an unknown status");
    }
    return {static_cast<DispatchStatus>(status), std::string(body.substr(1))};
}

} // namespace krpc

#endif
