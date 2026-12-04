#include "krpc/frame_codec.h"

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

template <typename Exception, typename Callback>
void expect_exception(Callback callback, const char* message)
{
    try {
        callback();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

void test_request()
{
    const std::string_view header = "\x0a\x03" "Svc";
    const std::string_view payload{"\0\xff", 2};
    const auto wire = krpc::encode_request(header, payload);
    const std::string_view expected{"\0\0\0\x0b\0\0\0\x05\x0a\x03" "Svc\0\xff", 15};
    require(wire == expected, "Request lengths must use big-endian wire order");

    for (std::size_t size = 0; size < wire.size(); ++size) {
        const auto result = krpc::decode_request(std::string_view(wire).substr(0, size));
        require(result.status == FrameStatus::need_more && result.consumed == 0,
                "A partial request must consume no bytes");
    }

    const auto second = krpc::encode_request("method", {});
    const auto joined = wire + second;
    const auto first = krpc::decode_request(joined);
    require(first.status == FrameStatus::complete && first.consumed == wire.size() &&
            first.frame.header == header && first.frame.payload == payload,
            "The first request must decode without consuming the next request");
    const auto next = krpc::decode_request(std::string_view(joined).substr(first.consumed));
    require(next.status == FrameStatus::complete && next.consumed == second.size() &&
            next.frame.header == "method" && next.frame.payload.empty(),
            "The second request must support an empty payload");
}

void test_response()
{
    const std::string_view payload{"\0\xff", 2};
    const auto wire = krpc::encode_response(payload);
    require(wire == std::string_view("\0\0\0\x02\0\xff", 6),
            "Response length must use big-endian wire order");

    for (std::size_t size = 0; size < wire.size(); ++size) {
        const auto result = krpc::decode_response(std::string_view(wire).substr(0, size));
        require(result.status == FrameStatus::need_more && result.consumed == 0,
                "A partial response must consume no bytes");
    }

    const auto empty = krpc::encode_response({});
    const auto joined = wire + empty;
    const auto first = krpc::decode_response(joined);
    require(first.status == FrameStatus::complete && first.consumed == wire.size() &&
            first.frame == payload, "The first response must preserve binary payload bytes");
    const auto last = krpc::decode_response(std::string_view(joined).substr(first.consumed));
    require(last.status == FrameStatus::complete && last.consumed == empty.size() &&
            last.frame.empty(), "A response can carry an empty payload");
}

void test_invalid_and_oversized()
{
    const std::string_view oversized_length{"\x01\0\0\x01", 4};
    const auto big_request = krpc::decode_request(oversized_length);
    const auto big_response = krpc::decode_response(oversized_length);
    require(big_request.status == FrameStatus::invalid && big_request.consumed == 0 &&
            big_response.status == FrameStatus::invalid && big_response.consumed == 0,
            "Decoders must reject oversized advertised bodies after the length prefix");

    for (const std::string_view malformed : {
             std::string_view("\0\0\0\x04", 4),
             std::string_view("\0\0\0\x05\0\0\0\0", 8),
             std::string_view("\0\0\0\x05\0\0\0\x02", 8)}) {
        const auto result = krpc::decode_request(malformed);
        require(result.status == FrameStatus::invalid && result.consumed == 0,
                "The header length must describe a nonempty header inside the frame");
    }

    expect_exception<std::invalid_argument>([] { krpc::encode_request({}, "data"); },
                                            "An empty request header must be rejected");
    const std::string largest_body(krpc::max_frame_body_size, 'x');
    const auto response = krpc::encode_response(largest_body);
    const auto decoded = krpc::decode_response(response);
    require(decoded.status == FrameStatus::complete && decoded.frame == largest_body,
            "A response at the size limit must round-trip");
    expect_exception<std::length_error>([&] { krpc::encode_request("h", largest_body); },
                                        "Request length includes the header and its length");
    expect_exception<std::length_error>([] {
        krpc::encode_response(std::string(krpc::max_frame_body_size + 1, 'x'));
    }, "An oversized response must be rejected by the encoder");
}

} // namespace

int main()
{
    try {
        test_request();
        test_response();
        test_invalid_and_oversized();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
