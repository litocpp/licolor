module licolor;

import rstd.core;
import rstd.alloc;
import :pixel;
import :operations.alpha;
import :spaces.rgb;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor {
namespace {
auto encode_byte(f64 channel) -> u8 {
    if (!(channel > 0_f64))
        return 0_u8;
    if (channel >= 1_f64)
        return 255_u8;
    return (channel * 255_f64).round().as_cast<u8>();
}

auto pixel_bytes(PixelFormat format) noexcept -> usize {
    switch (format) {
    case PixelFormat::Gray8:
        return 1_usize;
    case PixelFormat::GrayAlpha8:
    case PixelFormat::Gray16:
        return 2_usize;
    case PixelFormat::Rgb8:
        return 3_usize;
    case PixelFormat::Rgba8:
    case PixelFormat::GrayAlpha16:
    case PixelFormat::Cmyk8:
        return 4_usize;
    case PixelFormat::Rgb16:
        return 6_usize;
    case PixelFormat::Rgba16:
        return 8_usize;
    }
    return 0_usize;
}

auto clip_byte(int value) noexcept -> u8 {
    if (value < 0)
        return 0_u8;
    if (value > 255)
        return 255_u8;
    return u8(static_cast<rstd::uint8_t>(value));
}
}

auto decode_srgba8(Srgba8 pixel) -> Alpha<Srgb> {
    return {{pixel.r.into<f64>() / 255_f64, pixel.g.into<f64>() / 255_f64, pixel.b.into<f64>() / 255_f64},
            pixel.a.into<f64>() / 255_f64};
}

auto encode_srgba8(Alpha<Srgb> color) -> Srgba8 {
    return {encode_byte(color.color.r), encode_byte(color.color.g), encode_byte(color.color.b),
            encode_byte(color.alpha)};
}

PixelBuffer::PixelBuffer(PixelBuffer &&other) noexcept
    : width_(rstd::exchange(other.width_, u32())), height_(rstd::exchange(other.height_, u32())),
      format_(other.format_), stride_(rstd::exchange(other.stride_, usize())), bytes_(rstd::move(other.bytes_)) {}

auto PixelBuffer::operator=(PixelBuffer &&other) noexcept -> PixelBuffer & {
    if (this != &other) {
        width_ = rstd::exchange(other.width_, u32());
        height_ = rstd::exchange(other.height_, u32());
        format_ = other.format_;
        stride_ = rstd::exchange(other.stride_, usize());
        bytes_ = rstd::move(other.bytes_);
    }
    return *this;
}

auto PixelBuffer::make(u32 width, u32 height, PixelFormat format, usize max_bytes) -> Result<PixelBuffer, PixelError> {
    if (width == 0_u32 || height == 0_u32)
        return Err(PixelError::InvalidDimensions);
    const auto bytes_per_pixel = pixel_bytes(format);
    if (bytes_per_pixel == 0_usize)
        return Err(PixelError::InvalidFormat);

    auto stride = usize(width.to_primitive()).checked_mul(bytes_per_pixel);
    if (stride.is_none())
        return Err(PixelError::LimitExceeded);
    const auto row_bytes = stride.unwrap();
    auto size = row_bytes.checked_mul(usize(height.to_primitive()));
    if (size.is_none())
        return Err(PixelError::LimitExceeded);
    const auto byte_count = size.unwrap();
    if (byte_count > max_bytes)
        return Err(PixelError::LimitExceeded);

    PixelBuffer pixels;
    pixels.width_ = width;
    pixels.height_ = height;
    pixels.format_ = format;
    pixels.stride_ = row_bytes;
    auto reserve = pixels.bytes_.try_reserve_exact(byte_count);
    if (reserve.is_err()) {
        return Err(reserve.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow
                       ? PixelError::LimitExceeded
                       : PixelError::Allocation);
    }
    pixels.bytes_.resize(byte_count, 0_u8);
    return Ok(rstd::move(pixels));
}

auto ycbcr601_full_range_to_rgb8(u8 y, u8 cb, u8 cr) noexcept -> Rgb8 {
    constexpr int rounding = 1 << 15;
    const int luma = y.to_primitive();
    const int blue_chroma = cb.to_primitive() - 128;
    const int red_chroma = cr.to_primitive() - 128;
    return {
        clip_byte(luma + ((91881 * red_chroma + rounding) >> 16)),
        clip_byte(luma + ((-22554 * blue_chroma - 46802 * red_chroma + rounding) >> 16)),
        clip_byte(luma + ((116130 * blue_chroma + rounding) >> 16)),
    };
}
} // namespace licolor
