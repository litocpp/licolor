module;
#include <rstd/macro.hpp>

module licolor;
import rstd.core;
import rstd.alloc;
import :pixel;
import :pixel.bc;
import :spaces.transfer;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor {
namespace {
using Bytes = ::alloc::vec::Vec<u8, SharedAllocator>;
using Word = rstd::uint64_t;
using Size = rstd::size_t;

auto rgba_size(u32 width, u32 height) -> Result<usize, PixelError> {
    auto pixels = usize(width.to_primitive()).checked_mul(usize(height.to_primitive()));
    if (!pixels || *pixels > usize::MAX / 4_usize)
        return Err(PixelError::LimitExceeded);
    return Ok(*pixels * 4_usize);
}

template <class Write>
auto write_bytes(usize count, usize limit, SharedAllocator allocator, Write write) -> Result<Bytes, PixelError> {
    if (count > limit)
        return Err(PixelError::LimitExceeded);
    Bytes bytes(rstd::move(allocator));
    auto reserved = bytes.try_reserve_exact(count);
    if (!reserved)
        return Err(reserved.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow
                       ? PixelError::LimitExceeded
                       : PixelError::Allocation);
    // Each writer fills exactly the validated output size, including every partial edge block.
    [[unsafe]] {
        write(bytes.data());
        bytes.set_len_unchecked(count);
    }
    return Ok(rstd::move(bytes));
}

struct Premultiplication {
    array<byte, 256 * 256> table{};
    Premultiplication() {
        const auto curve = TransferCurve::srgb();
        for (unsigned channel = 0; channel < 256; ++channel) {
            const auto linear = curve.decode(f64(channel / 255.0));
            for (unsigned alpha = 0; alpha < 256; ++alpha) {
                const auto encoded = curve.encode(linear * f64(alpha / 255.0));
                table[usize(alpha * 256 + channel)] = (encoded * 255_f64).round().as_cast<u8>().to_byte();
            }
        }
    }
};

struct Rgb {
    int r, g, b;
    auto operator+(Rgb other) const -> Rgb { return {r + other.r, g + other.g, b + other.b}; }
    auto operator-(Rgb other) const -> Rgb { return {r - other.r, g - other.g, b - other.b}; }
    auto operator*(int scale) const -> Rgb { return {r * scale, g * scale, b * scale}; }
    auto operator/(int scale) const -> Rgb { return {r / scale, g / scale, b / scale}; }
};

struct Texel {
    Rgb color;
    int alpha;
};

auto premultiplied(const byte *src) -> Texel {
    [[unsafe]] {
        const int a = int(src[3]);
        if (a == 255)
            return {{int(src[0]), int(src[1]), int(src[2])}, a};
        if (!a)
            return {};
        static const Premultiplication lookup;
        const auto *row = lookup.table.data() + a * 256;
        return {{int(row[unsigned(src[0])]), int(row[unsigned(src[1])]), int(row[unsigned(src[2])])}, a};
    }
}

void store_pixel(byte *dest, Texel pixel) {
    [[unsafe]] {
        dest[0] = byte(pixel.color.r);
        dest[1] = byte(pixel.color.g);
        dest[2] = byte(pixel.color.b);
        dest[3] = byte(pixel.alpha);
    }
}

auto opaque(PixelView source) -> bool {
    [[unsafe]] {
        for (Size y = 0; y < source.height.to_primitive(); ++y) {
            const auto *row = source.bytes.as_raw_ptr() + y * source.stride.to_primitive();
            for (Size x = 0; x < source.width.to_primitive(); ++x)
                if (row[x * 4 + 3] != byte(255))
                    return false;
        }
    }
    return true;
}

auto pack565(Rgb color) -> unsigned {
    const auto quantize = [](int value, int max) {
        return value <= 0 ? 0 : value >= 255 ? max : (value * max + 127) / 255;
    };
    return (quantize(color.r, 31) << 11) | (quantize(color.g, 63) << 5) | quantize(color.b, 31);
}

auto unpack565(unsigned bits) -> Rgb {
    const int r = (bits >> 11) & 31, g = (bits >> 5) & 63, b = bits & 31;
    return {(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)};
}

auto palette(unsigned first, unsigned second, BcFormat format) -> array<Rgb, 4> {
    const auto a = unpack565(first), b = unpack565(second);
    if (first <= second && format == BcFormat::Bc1)
        return {a, b, (a + b) / 2, Rgb{}};
    return {a, b, (a * 2 + b) / 3, (a + b * 2) / 3};
}

using Tile = array<Texel, 16>;

auto distance(Rgb a, Rgb b) -> int {
    const auto d = a - b;
    return d.r * d.r + 2 * d.g * d.g + d.b * d.b;
}

auto farthest(const Tile &tile, Rgb origin) -> Rgb {
    Rgb chosen = origin;
    int best = 0;
    for (auto pixel : tile) {
        const int d = distance(origin, pixel.color);
        if (d > best) {
            chosen = pixel.color;
            best = d;
        }
    }
    return chosen;
}

struct Fit {
    unsigned a, b, indices{};
    int error{};
    auto bits() const -> Word { return Word(a) | (Word(b) << 16) | (Word(indices) << 32); }
};

auto fit_colors(const Tile &tile, Rgb first, Rgb second) -> Fit {
    Fit fit{pack565(first), pack565(second)};
    if (fit.a < fit.b)
        rstd::swap(fit.a, fit.b);
    if (fit.a == fit.b) {
        if (!fit.a)
            return {1, 0, 0x55555555u};
        --fit.b;
    }
    const auto colors = palette(fit.a, fit.b, BcFormat::Bc1);
    unsigned shift = 0;
    for (auto pixel : tile) {
        unsigned index = 0;
        auto best = distance(pixel.color, colors[0_usize]);
        for (unsigned i = 1; i < 4; ++i) {
            const auto d = distance(pixel.color, colors[usize(i)]);
            if (d < best) {
                best = d;
                index = i;
            }
        }
        fit.error += best;
        fit.indices |= index << shift;
        shift += 2;
    }
    return fit;
}

auto encode_color(const Tile &tile, bool transparent) -> Word {
    Rgb sum{};
    for (auto pixel : tile)
        sum = sum + pixel.color;
    // Keep black as an exact endpoint where premultiplied zero-alpha texels must remain black.
    const auto a = farthest(tile, transparent ? Rgb{} : sum / 16);
    const auto b = transparent ? Rgb{} : farthest(tile, a);
    const auto fit = fit_colors(tile, a, b);
    if (transparent || fit.error < 16 * 16)
        return fit.bits();

    // One least-squares endpoint refinement with selectors held fixed.
    constexpr array<int, 4> weights{3, 0, 2, 1};
    int aa = 0, ab = 0, bb = 0;
    Rgb ap{}, bp{};
    unsigned selectors = fit.indices;
    for (auto pixel : tile) {
        const int x = weights[usize(selectors & 3)], y = 3 - x;
        selectors >>= 2;
        aa += x * x;
        ab += x * y;
        bb += y * y;
        ap = ap + pixel.color * x;
        bp = bp + pixel.color * y;
    }
    const int determinant = aa * bb - ab * ab;
    if (!determinant)
        return fit.bits();
    const int half = determinant / 2;
    const auto solve = [=](Rgb value) { return (value * 3 + Rgb{half, half, half}) / determinant; };
    auto improved = fit_colors(tile, solve(ap * bb - bp * ab), solve(bp * aa - ap * ab));
    return (improved.error < fit.error ? improved : fit).bits();
}

auto encode_alpha(const Tile &tile) -> Word {
    int low = 255, high = 0;
    for (auto pixel : tile) {
        low = rstd::cmp::min(low, pixel.alpha);
        high = rstd::cmp::max(high, pixel.alpha);
    }
    Word bits = Word(high) | (Word(low) << 8);
    if (low == high)
        return bits;
    const auto span = high - low;
    unsigned shift = 16;
    for (auto pixel : tile) {
        const int step = ((high - pixel.alpha) * 7 + span / 2) / span;
        const int index = step == 0 ? 0 : step == 7 ? 1 : step + 1;
        bits |= Word(index) << shift;
        shift += 3;
    }
    return bits;
}

auto alpha_at(Word bits, unsigned i) -> int {
    const int high = int(bits & 255), low = int((bits >> 8) & 255);
    const int index = int((bits >> (16 + 3 * i)) & 7);
    if (index < 2)
        return index ? low : high;
    const int steps = high > low ? 7 : 5;
    if (index > steps)
        return index == 6 ? 0 : 255;
    return ((steps + 1 - index) * high + (index - 1) * low) / steps;
}

auto read_word(const byte *bytes) -> Word {
    Word result{};
    [[unsafe]] {
        for (unsigned i = 0; i < 8; ++i)
            result |= Word(bytes[i]) << (i * 8);
    }
    return result;
}

void write_word(byte *bytes, Word bits) {
    [[unsafe]] {
        for (unsigned i = 0; i < 8; ++i)
            bytes[i] = byte(bits >> (i * 8));
    }
}
}

auto premultiply_srgba8(PixelView source, usize max_bytes, SharedAllocator allocator) -> Result<Bytes, PixelError> {
    if (source.format != PixelFormat::Rgba8)
        return Err(PixelError::InvalidFormat);
    rstd_try(source.validate());
    const auto size = rstd_try(rgba_size(source.width, source.height));
    return write_bytes(size, max_bytes, rstd::move(allocator), [source](byte *dest) {
        [[unsafe]] {
            for (Size y = 0; y < source.height.to_primitive(); ++y) {
                const auto *row = source.bytes.as_raw_ptr() + y * source.stride.to_primitive();
                for (Size x = 0; x < source.width.to_primitive(); ++x) {
                    store_pixel(dest, premultiplied(row + x * 4));
                    dest += 4;
                }
            }
        }
    });
}

auto bc_byte_size(BcFormat format, u32 width, u32 height) noexcept -> Result<usize, PixelError> {
    if (width == 0_u32 || height == 0_u32)
        return Err(PixelError::InvalidDimensions);
    if (format != BcFormat::Bc1 && format != BcFormat::Bc3)
        return Err(PixelError::InvalidFormat);
    const usize columns((width.to_primitive() - 1) / 4 + 1);
    const usize rows((height.to_primitive() - 1) / 4 + 1);
    const auto count = columns.checked_mul(rows);
    const auto bytes = format == BcFormat::Bc1 ? 8_usize : 16_usize;
    if (!count || *count > usize::MAX / bytes)
        return Err(PixelError::LimitExceeded);
    return Ok(*count * bytes);
}

auto encode_bc_srgb(PixelView source, usize max_bytes, SharedAllocator allocator) -> Result<BcImage, PixelError> {
    if (source.format != PixelFormat::Rgba8)
        return Err(PixelError::InvalidFormat);
    rstd_try(source.validate());
    const auto format = opaque(source) ? BcFormat::Bc1 : BcFormat::Bc3;
    const auto size = rstd_try(bc_byte_size(format, source.width, source.height));
    auto blocks = rstd_try(write_bytes(size, max_bytes, rstd::move(allocator), [=](byte *dest) {
        const Size width = source.width.to_primitive(), height = source.height.to_primitive();
        const auto stride = source.stride.to_primitive();
        for (Size y = 0; y < height; y += 4) {
            for (Size x = 0; x < width; x += 4) {
                Tile tile;
                bool transparent = false;
                [[unsafe]] {
                    for (Size j = 0; j < 4; ++j) {
                        const auto *row = source.bytes.as_raw_ptr() + rstd::cmp::min(y + j, height - 1) * stride;
                        for (Size i = 0; i < 4; ++i) {
                            const auto pixel = premultiplied(row + 4 * rstd::cmp::min(x + i, width - 1));
                            transparent |= !pixel.alpha;
                            tile[usize(4 * j + i)] = pixel;
                        }
                    }
                    if (format == BcFormat::Bc3) {
                        write_word(dest, encode_alpha(tile));
                        dest += 8;
                    }
                    write_word(dest, encode_color(tile, transparent));
                    dest += 8;
                }
            }
        }
    }));
    return Ok(BcImage{format, rstd::move(blocks)});
}

auto decode_bc_srgb(BcFormat format, u32 width, u32 height, slice<u8> blocks, usize max_bytes,
                    SharedAllocator allocator) -> Result<Bytes, PixelError> {
    const auto expected = rstd_try(bc_byte_size(format, width, height));
    if (blocks.len() != expected)
        return Err(PixelError::InvalidDimensions);
    const auto size = rstd_try(rgba_size(width, height));
    return write_bytes(size, max_bytes, rstd::move(allocator), [=](byte *dest) {
        const Size w = width.to_primitive(), h = height.to_primitive();
        [[unsafe]] {
            const auto *input = blocks.as_raw_ptr();
            for (Size y = 0; y < h; y += 4) {
                for (Size x = 0; x < w; x += 4) {
                    Word alpha = 255;
                    if (format == BcFormat::Bc3) {
                        alpha = read_word(input);
                        input += 8;
                    }
                    const Word bits = read_word(input);
                    input += 8;
                    const auto colors = palette(unsigned(bits & 65535), unsigned((bits >> 16) & 65535), format);
                    for (Size j = 0; j < 4 && y + j < h; ++j) {
                        auto *row = dest + ((y + j) * w + x) * 4;
                        for (Size i = 0; i < 4 && x + i < w; ++i) {
                            const auto n = unsigned(j * 4 + i);
                            const auto index = usize((bits >> (32 + 2 * n)) & 3);
                            store_pixel(row + i * 4, {colors[index], alpha_at(alpha, n)});
                        }
                    }
                }
            }
        }
    });
}
}
