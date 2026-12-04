#include "krpc/frame_codec.h"

#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace krpc {
namespace {

constexpr std::size_t length_size = sizeof(std::uint32_t);
constexpr std::size_t request_prefix_size = 2 * length_size;

void append_length(std::string& output, std::size_t length)
{
    const auto network_length = htonl(static_cast<std::uint32_t>(length));
    output.append(reinterpret_cast<const char*>(&network_length), length_size);
}

std::uint32_t read_length(const char* input) noexcept
{
    std::uint32_t network_length;
    std::memcpy(&network_length, input, length_size);
    return ntohl(network_length);
}

} // namespace

std::string encode_request(std::string_view header, std::string_view payload)
{
    if (header.empty()) {
        throw std::invalid_argument("Request header must not be empty");
    }
    if (header.size() > max_frame_body_size - length_size ||
        payload.size() > max_frame_body_size - length_size - header.size()) {
        throw std::length_error("Request frame exceeds limit");
    }

    const auto body_size = length_size + header.size() + payload.size();
    std::string output;
    output.reserve(length_size + body_size);
    append_length(output, body_size);
    append_length(output, header.size());
    output.append(header);
    output.append(payload);
    return output;
}

std::string encode_response(std::string_view payload)
{
    if (payload.size() > max_frame_body_size) {
        throw std::length_error("Response frame exceeds limit");
    }

    std::string output;
    output.reserve(length_size + payload.size());
    append_length(output, payload.size());
    output.append(payload);
    return output;
}

DecodeResult<RequestFrame> decode_request(std::string_view input) noexcept
{
    if (input.size() < length_size) {
        return {FrameStatus::need_more};
    }
    const std::size_t body_size = read_length(input.data());
    if (body_size <= length_size || body_size > max_frame_body_size) {
        return {FrameStatus::invalid};
    }
    if (input.size() < request_prefix_size) {
        return {FrameStatus::need_more};
    }
    const std::size_t header_size = read_length(input.data() + length_size);
    if (header_size == 0 || header_size > body_size - length_size) {
        return {FrameStatus::invalid};
    }

    const auto frame_size = length_size + body_size;
    if (input.size() < frame_size) {
        return {FrameStatus::need_more};
    }
    return {FrameStatus::complete, frame_size,
            {input.substr(request_prefix_size, header_size),
             input.substr(request_prefix_size + header_size, body_size - length_size - header_size)}};
}

DecodeResult<std::string_view> decode_response(std::string_view input) noexcept
{
    if (input.size() < length_size) {
        return {FrameStatus::need_more};
    }
    const std::size_t payload_size = read_length(input.data());
    if (payload_size > max_frame_body_size) {
        return {FrameStatus::invalid};
    }

    const auto frame_size = length_size + payload_size;
    if (input.size() < frame_size) {
        return {FrameStatus::need_more};
    }
    return {FrameStatus::complete, frame_size, input.substr(length_size, payload_size)};
}

} // namespace krpc
