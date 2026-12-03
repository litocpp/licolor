export module licolor:pixel;

import rstd.core;
import rstd.alloc;
import :spaces.rgb;
import :operations.alpha;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
struct Srgba8 {
    u8 r{}, g{}, b{}, a{255_u8};
    friend auto operator==(const Srgba8 &, const Srgba8 &) -> bool = default;
};

struct Rgb8 {
    u8 red{}, green{}, blue{};
    friend auto operator==(const Rgb8 &, const Rgb8 &) -> bool = default;
};

// Channels are interleaved. Sixteen-bit samples are stored in big-endian byte order.
// Cmyk8 stores C, M, Y, K in that order; the source determines sample polarity.
enum class PixelFormat { Gray8, GrayAlpha8, Rgb8, Rgba8, Gray16, GrayAlpha16, Rgb16, Rgba16, Cmyk8 };

enum class PixelError { InvalidDimensions, InvalidFormat, LimitExceeded, Allocation };

struct PixelView {
    u32 width;
    u32 height;
    PixelFormat format;
    usize stride;
    slice<u8> bytes;
};

class PixelBuffer {
    u32 width_{};
    u32 height_{};
    PixelFormat format_{};
    usize stride_{};
    ::alloc::vec::Vec<u8> bytes_;

    PixelBuffer() = default;

  public:
    static auto make(u32 width, u32 height, PixelFormat format, usize max_bytes) -> Result<PixelBuffer, PixelError>;

    PixelBuffer(PixelBuffer &&other) noexcept;
    auto operator=(PixelBuffer &&other) noexcept -> PixelBuffer &;

    auto width() const noexcept -> u32 { return width_; }
    auto height() const noexcept -> u32 { return height_; }
    auto format() const noexcept -> PixelFormat { return format_; }
    auto stride() const noexcept -> usize { return stride_; }
    auto bytes() const & noexcept [[clang::lifetimebound]] -> slice<u8> { return bytes_.as_slice(); }
    auto bytes_mut() & noexcept [[clang::lifetimebound]] -> mut_ptr<u8[]> { return bytes_.as_mut_slice(); }
    auto view() const & noexcept [[clang::lifetimebound]] -> PixelView {
        return {width_, height_, format_, stride_, bytes()};
    }
    auto bytes() const && -> slice<u8> = delete;
    auto view() const && -> PixelView = delete;
};

auto decode_srgba8(Srgba8 pixel) -> Alpha<Srgb>;
auto encode_srgba8(Alpha<Srgb> color) -> Srgba8;
auto ycbcr601_full_range_to_rgb8(u8 y, u8 cb, u8 cr) noexcept -> Rgb8;
} // namespace licolor
