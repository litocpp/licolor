module licolor;

import rstd.core;
import rstd.alloc;
import :pixel;
import :operations.alpha;
import :spaces.rgb;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor {
auto pixel_layout(PixelFormat format) noexcept -> PixelLayout {
    switch (format) {
    case PixelFormat::Gray8:
        return {1_usize, 1_usize};
    case PixelFormat::GrayAlpha8:
        return {2_usize, 1_usize, true};
    case PixelFormat::Rgb8:
        return {3_usize, 1_usize};
    case PixelFormat::Rgba8:
        return {4_usize, 1_usize, true};
    case PixelFormat::Cmyk8:
        return {4_usize, 1_usize};
    case PixelFormat::Gray16:
        return {1_usize, 2_usize};
    case PixelFormat::GrayAlpha16:
        return {2_usize, 2_usize, true};
    case PixelFormat::Rgb16:
        return {3_usize, 2_usize};
    case PixelFormat::Rgba16:
        return {4_usize, 2_usize, true};
    }
    return {};
}

auto pixel_bytes(PixelFormat format) noexcept -> usize {
    auto layout = pixel_layout(format);
    return layout.channels * layout.bytes_per_sample;
}

namespace {
auto encode_byte(f64 channel) -> u8 {
    if (!(channel > 0_f64))
        return 0_u8;
    if (channel >= 1_f64)
        return 255_u8;
    return (channel * 255_f64).round().as_cast<u8>();
}

auto clip_byte(int value) noexcept -> u8 {
    if (value < 0)
        return 0_u8;
    if (value > 255)
        return 255_u8;
    return u8(static_cast<rstd::uint8_t>(value));
}

auto checked_row_bytes(u32 width, u32 height, PixelFormat format) noexcept -> Result<usize, PixelError> {
    if (width == 0_u32 || height == 0_u32)
        return Err(PixelError::InvalidDimensions);
    const auto bytes_per_pixel = pixel_bytes(format);
    if (bytes_per_pixel == 0_usize)
        return Err(PixelError::InvalidFormat);
    auto length = usize(width.to_primitive()).checked_mul(bytes_per_pixel);
    if (length.is_none())
        return Err(PixelError::LimitExceeded);
    return Ok(length.unwrap());
}

template <typename View> auto view_row_bytes(const View &view) noexcept -> Result<usize, PixelError> {
    auto length = checked_row_bytes(view.width, view.height, view.format);
    if (length.is_err())
        return length;
    const auto row_bytes = length.unwrap();
    if (view.stride < row_bytes)
        return Err(PixelError::InvalidDimensions);
    auto last_row = view.stride.checked_mul(usize(view.height.to_primitive() - 1));
    if (last_row.is_none())
        return Err(PixelError::LimitExceeded);
    auto size = last_row.unwrap().checked_add(row_bytes);
    if (size.is_none())
        return Err(PixelError::LimitExceeded);
    if (size.unwrap() > view.bytes.len())
        return Err(PixelError::InvalidDimensions);
    return Ok(row_bytes);
}

template <typename View> auto view_row(const View &view, u32 y) noexcept -> Result<decltype(view.bytes), PixelError> {
    auto length = view_row_bytes(view);
    if (length.is_err())
        return Err(length.unwrap_err());
    if (y >= view.height)
        return Err(PixelError::InvalidDimensions);
    return Ok(view.bytes.subslice(view.stride * usize(y.to_primitive()), length.unwrap()));
}

template <typename View>
auto view_subview(const View &view, u32 x, u32 y, u32 width, u32 height) noexcept -> Result<View, PixelError> {
    auto length = view_row_bytes(view);
    if (length.is_err())
        return Err(length.unwrap_err());
    if (width == 0_u32 || height == 0_u32 || x > view.width || y > view.height || width > view.width - x ||
        height > view.height - y)
        return Err(PixelError::InvalidDimensions);
    const auto bytes_per_pixel = pixel_bytes(view.format);
    const auto offset = view.stride * usize(y.to_primitive()) + bytes_per_pixel * usize(x.to_primitive());
    const auto size = view.stride * usize(height.to_primitive() - 1) + bytes_per_pixel * usize(width.to_primitive());
    return Ok(View{width, height, view.format, view.stride, view.bytes.subslice(offset, size)});
}
}

auto PixelView::validate() const noexcept -> Result<empty, PixelError> {
    return view_row_bytes(*this).map([](usize) { return empty{}; });
}

auto PixelView::row(u32 y) const noexcept -> Result<slice<u8>, PixelError> { return view_row(*this, y); }

auto PixelView::subview(u32 x, u32 y, u32 width, u32 height) const noexcept -> Result<PixelView, PixelError> {
    return view_subview(*this, x, y, width, height);
}

auto PixelViewMut::validate() const noexcept -> Result<empty, PixelError> {
    return view_row_bytes(*this).map([](usize) { return empty{}; });
}

auto PixelViewMut::row(u32 y) const noexcept -> Result<mut_ref<u8[]>, PixelError> { return view_row(*this, y); }

auto PixelViewMut::subview(u32 x, u32 y, u32 width, u32 height) const noexcept -> Result<PixelViewMut, PixelError> {
    return view_subview(*this, x, y, width, height);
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

auto PixelBuffer::make(u32 width, u32 height, PixelFormat format, usize max_bytes, SharedAllocator allocator)
    -> Result<PixelBuffer, PixelError> {
    auto stride = checked_row_bytes(width, height, format);
    if (stride.is_err())
        return Err(stride.unwrap_err());
    const auto row_bytes = stride.unwrap();
    auto size = row_bytes.checked_mul(usize(height.to_primitive()));
    if (size.is_none())
        return Err(PixelError::LimitExceeded);
    const auto byte_count = size.unwrap();
    if (byte_count > max_bytes)
        return Err(PixelError::LimitExceeded);

    PixelBuffer pixels(rstd::move(allocator));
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

auto convert_to_rgba8(PixelView source, PixelViewMut destination) noexcept -> Result<empty, PixelError> {
    if (destination.format != PixelFormat::Rgba8 || source.format == PixelFormat::Cmyk8)
        return Err(PixelError::InvalidFormat);
    if (source.width != destination.width || source.height != destination.height)
        return Err(PixelError::InvalidDimensions);
    auto input = source.validate();
    if (input.is_err())
        return input;
    auto output = destination.validate();
    if (output.is_err())
        return output;

    const auto layout = pixel_layout(source.format);
    const auto step = layout.channels * layout.bytes_per_sample;
    const auto grayscale = layout.channels <= 2_usize;
    const auto green = grayscale ? 0_usize : layout.bytes_per_sample;
    const auto blue = grayscale ? 0_usize : 2_usize * layout.bytes_per_sample;
    const auto alpha = step - layout.bytes_per_sample;
    for (u32 y{}; y < source.height; ++y) {
        auto from = source.row(y).unwrap();
        auto to = destination.row(y).unwrap();
        if (source.format == PixelFormat::Rgba8) {
            rstd::slice_::copy_from_slice(to, from);
            continue;
        }
        for (usize src{}, dst{}; src < from.len(); src += step, dst += 4_usize) {
            to[dst] = from[src];
            to[dst + 1_usize] = from[src + green];
            to[dst + 2_usize] = from[src + blue];
            to[dst + 3_usize] = layout.has_alpha ? from[src + alpha] : 255_u8;
        }
    }
    return Ok(empty{});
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

auto ycbcr601_limited_range_to_rgb8(u8 y, u8 cb, u8 cr) noexcept -> Rgb8 {
    // libwebp's src/dsp/yuv.h truncates each product before combining terms.
    const auto scaled = [](u8 sample, int coefficient) { return (sample.to_primitive() * coefficient) >> 8; };
    const int luma = scaled(y, 19077);
    const int red = luma + scaled(cr, 26149) - 14234;
    const int green = luma - scaled(cb, 6419) - scaled(cr, 13320) + 8708;
    const int blue = luma + scaled(cb, 33050) - 17685;
    return {clip_byte(red >> 6), clip_byte(green >> 6), clip_byte(blue >> 6)};
}
} // namespace licolor
