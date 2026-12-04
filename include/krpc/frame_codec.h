#ifndef KRPC_FRAME_CODEC_H
#define KRPC_FRAME_CODEC_H

#include <cstddef>
#include <string>
#include <string_view>

namespace krpc {

inline constexpr std::size_t max_frame_body_size = 16 * 1024 * 1024;

enum class FrameStatus { complete, need_more, invalid };

struct RequestFrame
{
    std::string_view header;
    std::string_view payload;
};

template <typename Frame>
struct DecodeResult
{
    FrameStatus status;
    std::size_t consumed = 0;
    Frame frame{};
};

// Request: [body length, u32 BE][header length, u32 BE][header][payload].
// The body length includes the header length field.
std::string encode_request(std::string_view header, std::string_view payload);

// Response: [payload length, u32 BE][payload].
std::string encode_response(std::string_view payload);

// Decodes the first frame. Views borrow storage from the input and are valid
// until it is destroyed or modified. Incomplete and invalid input consumes zero bytes.
[[nodiscard]] DecodeResult<RequestFrame> decode_request(std::string_view input) noexcept;
[[nodiscard]] DecodeResult<std::string_view> decode_response(std::string_view input) noexcept;

} // namespace krpc

#endif
