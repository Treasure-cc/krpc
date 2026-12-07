#ifndef KRPC_RPC_REQUEST_H
#define KRPC_RPC_REQUEST_H

#include "krpc/frame_codec.h"

namespace krpc {

struct RpcRequest
{
    std::string service_name;
    std::string method_name;
    std::string_view payload;
};

std::string encode_rpc_request(std::string_view service, std::string_view method,
                               std::string_view payload);

// The payload borrows storage from input. If the frame is intact but its
// metadata is invalid, consumed still identifies the bytes in that frame.
[[nodiscard]] DecodeResult<RpcRequest> decode_rpc_request(std::string_view input);

} // namespace krpc

#endif
