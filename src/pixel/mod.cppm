export module licolor:pixel;

import rstd.core;
import rstd.alloc;
import :spaces.rgb;
import :spaces.encoding;
import :operations.alpha;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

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
// CMYK stores C, M, Y, K in that order. The source determines sample polarity.
enum class PixelFormat { Gray8, GrayAlpha8, Rgb8, Rgba8, Gray16, GrayAlpha16, Rgb16, Rgba16, Cmyk8, Cmyk16 };

enum class PixelError { InvalidDimensions, InvalidFormat, LimitExceeded, Allocation };

struct PixelLayout {
    usize channels{};
    usize bytes_per_sample{};
    bool has_alpha = false;
};

// Alpha, when present, is straight and stored in the last channel.
auto pixel_layout(PixelFormat format) noexcept -> PixelLayout;
auto pixel_bytes(PixelFormat format) noexcept -> usize;

// Views borrow their backing bytes. Stride includes padding between rows.
struct PixelView {
    u32 width;
    u32 height;
    PixelFormat format;
    usize stride;
    slice<u8> bytes;

    auto validate() const noexcept -> Result<empty, PixelError>;
    auto row(u32 y) const noexcept -> Result<slice<u8>, PixelError>;
    auto subview(u32 x, u32 y, u32 width, u32 height) const noexcept -> Result<PixelView, PixelError>;
};

struct PixelViewMut {
    u32 width;
    u32 height;
    PixelFormat format;
    usize stride;
    mut_ref<u8[]> bytes;

    auto validate() const noexcept -> Result<empty, PixelError>;
    auto row(u32 y) const noexcept -> Result<mut_ref<u8[]>, PixelError>;
    auto subview(u32 x, u32 y, u32 width, u32 height) const noexcept -> Result<PixelViewMut, PixelError>;
};

class PixelBuffer {
    u32 width_{};
    u32 height_{};
    PixelFormat format_{};
    usize stride_{};
    ::alloc::vec::Vec<u8, SharedAllocator> bytes_;

    explicit PixelBuffer(SharedAllocator allocator) noexcept : bytes_(rstd::move(allocator)) {}

  public:
    static auto make(u32 width, u32 height, PixelFormat format, usize max_bytes, SharedAllocator allocator = {})
        -> Result<PixelBuffer, PixelError>;

    PixelBuffer(PixelBuffer &&other) noexcept;
    auto operator=(PixelBuffer &&other) noexcept -> PixelBuffer &;

    auto width() const noexcept -> u32 { return width_; }
    auto height() const noexcept -> u32 { return height_; }
    auto format() const noexcept -> PixelFormat { return format_; }
    auto stride() const noexcept -> usize { return stride_; }
    auto into_bytes() && -> ::alloc::vec::Vec<u8, SharedAllocator> { return rstd::move(bytes_); }
    auto bytes() const & noexcept [[clang::lifetimebound]] -> slice<u8> { return bytes_.as_slice(); }
    auto bytes_mut() & noexcept [[clang::lifetimebound]] -> mut_ptr<u8[]> { return bytes_.as_mut_slice(); }
    auto view() const & noexcept [[clang::lifetimebound]] -> PixelView {
        return {width_, height_, format_, stride_, bytes()};
    }
    auto view_mut() & noexcept [[clang::lifetimebound]] -> PixelViewMut {
        return {width_, height_, format_, stride_, bytes_.deref_mut()};
    }
    auto bytes() const && -> slice<u8> = delete;
    auto view() const && -> PixelView = delete;
    auto view_mut() && -> PixelViewMut = delete;
};

// Disjoint views must agree on alpha presence. CMYK samples represent ink coverage.
auto transform_pixels(const ColorTransform &transform, PixelView source, PixelViewMut destination)
    -> Result<empty, PixelError>;

// Converts nonoverlapping grayscale or RGB views to RGBA8. Sixteen-bit samples use their high byte.
auto convert_to_rgba8(PixelView source, PixelViewMut destination) noexcept -> Result<empty, PixelError>;
auto decode_srgba8(Srgba8 pixel) -> Alpha<Srgb>;
auto encode_srgba8(Alpha<Srgb> color) -> Srgba8;
// Returns the IEEE 754 binary16 bit pattern, rounded to nearest with ties to even.
auto encode_f16(f32 sample) noexcept -> u16;
// Luma is normalized to [0, 1]. Chroma is centered on zero. RGB is returned without clipping.
auto ycbcr601_full_range_to_rgb(f32 y, f32 cb, f32 cr) noexcept -> array<f32, 3>;
auto ycbcr601_full_range_to_rgb8(u8 y, u8 cb, u8 cr) noexcept -> Rgb8;
// Converts equal-length planes to packed RGB8 in disjoint output storage.
// Any padding after the RGB pixels is preserved.
auto ycbcr601_full_range_to_rgb8(slice<u8> luma, slice<u8> cb, slice<u8> cr, mut_ref<u8[]> output) noexcept
    -> Result<empty, PixelError>;
auto ycbcr601_limited_range_to_rgb8(u8 y, u8 cb, u8 cr) noexcept -> Rgb8;
} // namespace licolor
