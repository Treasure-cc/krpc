#include "krpc/rpc_request.h"

#include <iostream>
#include <stdexcept>

namespace {

using krpc::FrameStatus;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_round_trip()
{
    const std::string_view payload{"\0\xff", 2};
    const auto encoded = krpc::encode_rpc_request("S", "M", payload);
    const auto frame = krpc::decode_request(encoded);
    const std::string_view expected_header{"\x0a\x01S\x12\x01M\x18\x02", 8};
    require(frame.status == FrameStatus::complete && frame.frame.header == expected_header,
            "The request header must use the published protobuf field numbers");
    const auto decoded = krpc::decode_rpc_request(encoded);
    require(decoded.status == FrameStatus::complete && decoded.consumed == encoded.size() &&
            decoded.frame.service_name == "S" && decoded.frame.method_name == "M" &&
            decoded.frame.payload == payload, "RPC metadata and binary payload must round-trip");

    const auto truncated = krpc::decode_rpc_request(
        std::string_view(encoded).substr(0, encoded.size() - 1));
    require(truncated.status == FrameStatus::need_more && truncated.consumed == 0,
            "Incomplete requests must wait for remaining bytes");

    const auto empty_request = krpc::encode_rpc_request("S", "M", {});
    const auto empty = krpc::decode_rpc_request(empty_request);
    require(empty.status == FrameStatus::complete && empty.frame.payload.empty(),
            "An empty protobuf payload must be supported");
}

void test_invalid_metadata()
{
    for (const std::string_view header : {
             std::string_view("\x0a", 1),
             std::string_view("\x0a\x01S", 3),
             std::string_view("\x0a\x01S\x12\x01M\x18\x02", 8)}) {
        const auto wire = krpc::encode_request(header, "x");
        const auto decoded = krpc::decode_rpc_request(wire);
        require(decoded.status == FrameStatus::invalid && decoded.consumed == wire.size(),
                "Invalid protobuf, missing names and mismatched sizes must reject one whole frame");
    }
}

} // namespace

int main()
{
    try {
        test_round_trip();
        test_invalid_metadata();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
