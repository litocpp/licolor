module licolor;

import rstd.core;
import rstd.alloc;
import :icc.profile;
import :icc.curve;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor {
namespace {
auto interpolate(slice<u16> samples, f64 x) -> f64 {
    const auto last = samples.len() - 1_usize;
    const auto position = x * last.as_cast<f64>();
    const auto i = position.as_cast<usize>().min(last - 1_usize);
    const auto start = samples[i].as_cast<f64>();
    const auto end = samples[i + 1_usize].as_cast<f64>();
    return (start + (end - start) * (position - i.as_cast<f64>())) / 65535_f64;
}

auto invert_samples(slice<u16> samples, f64 y) -> f64 {
    const auto last = samples.len() - 1_usize;
    const auto start = samples[0_usize].as_cast<f64>();
    const auto end = samples[last].as_cast<f64>();
    const auto target = (y * 65535_f64).clamp(start.min(end), start.max(end));
    auto low = 0_usize;
    auto high = last;
    // ICC.1 Annex F.1 takes the right edge of a plateau except at the final sample.
    while (high - low > 1_usize) {
        const auto middle = low + (high - low) / 2_usize;
        const auto value = samples[middle].as_cast<f64>();
        if ((start < end ? value > target : value < target) || (target == end && value == end))
            high = middle;
        else
            low = middle;
    }
    const auto a = samples[low].as_cast<f64>();
    const auto b = samples[high].as_cast<f64>();
    return (low.as_cast<f64>() + (target - a) / (b - a)) / last.as_cast<f64>();
}
}

auto ToneCurve::Parameters::decode(f64 x) const -> f64 {
    const auto value = x < d ? c * x + f : (a * x + b).max(0_f64).powf(g) + e;
    return value.clamp(0_f64, 1_f64);
}

auto ToneCurve::Parameters::encode(f64 y) const -> f64 {
    if (y >= inverse_threshold)
        return (((y - e).max(0_f64).powf(1_f64 / g) - b) / a).clamp(d, 1_f64);
    const auto end = d.next_down().min(1_f64);
    return c == 0_f64 ? end : ((y - f) / c).clamp(0_f64, end);
}

auto ToneCurve::from_icc(slice<u8> tag, SharedAllocator allocator) -> Result<ToneCurve, icc::Error> {
    usize size{};
    return read_icc(tag, rstd::move(allocator), size, true);
}

auto ToneCurve::read_icc(slice<u8> tag, SharedAllocator allocator, usize &size, bool bidirectional)
    -> Result<ToneCurve, icc::Error> {
    using icc::Error;
    if (tag.len() < 12_usize || icc::read_u32(tag, 4_usize) != 0_u32)
        return Err(Error::InvalidData);

    ToneCurve curve;
    Parameters p;
    const auto signature = icc::read_u32(tag, 0_usize);
    if (signature == 0x63757276_u32) {
        const auto count = icc::read_u32(tag, 8_usize).as_cast<usize>();
        if (count > (tag.len() - 12_usize) / 2_usize)
            return Err(Error::InvalidData);
        size = 12_usize + count * 2_usize;
        if (bidirectional && tag.len() != size &&
            !(count % 2_usize == 1_usize && tag.len() - size == 2_usize && icc::read_u16(tag, size) == 0_u16))
            return Err(Error::InvalidData);
        if (count > 1_usize) {
            const auto start = icc::read_u16(tag, 12_usize);
            const auto end = icc::read_u16(tag, size - 2_usize);
            if (bidirectional && start == end)
                return Err(Error::Unsupported);
            auto samples = decltype(samples_)::try_with_capacity_in(count, rstd::move(allocator));
            if (samples.is_err())
                return Err(samples.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow
                               ? Error::LimitExceeded
                               : Error::Allocation);
            auto previous = start;
            for (auto i = 0_usize; i < count; ++i) {
                const auto value = icc::read_u16(tag, 12_usize + i * 2_usize);
                if (bidirectional && (start < end ? value < previous : value > previous))
                    return Err(Error::Unsupported);
                samples->emplace_back(value);
                previous = value;
            }
            curve.samples_ = samples.unwrap();
            return Ok(rstd::move(curve));
        }
        if (count == 1_usize)
            p.g = icc::read_u16(tag, 12_usize).as_cast<f64>() / 256_f64;
    } else if (signature == 0x70617261_u32) {
        const auto type = icc::read_u16(tag, 8_usize).as_cast<usize>();
        constexpr array<usize, 5> sizes{16_usize, 24_usize, 28_usize, 32_usize, 40_usize};
        if (type >= sizes.len())
            return Err(Error::Unsupported);
        size = sizes[type];
        if (icc::read_u16(tag, 10_usize) != 0_u16 || tag.len() < size || (bidirectional && tag.len() != size))
            return Err(Error::InvalidData);
        p.g = icc::read_fixed(tag, 12_usize);
        if (type > 0_usize) {
            p.a = icc::read_fixed(tag, 16_usize);
            p.b = icc::read_fixed(tag, 20_usize);
            if (p.a <= 0_f64)
                return Err(Error::InvalidData);
            if (type <= 2_usize) {
                p.d = -p.b / p.a;
                if (type == 2_usize)
                    p.e = p.f = icc::read_fixed(tag, 24_usize);
            } else {
                p.c = icc::read_fixed(tag, 24_usize);
                p.d = icc::read_fixed(tag, 28_usize);
                if (p.c < 0_f64 || (p.d <= 1_f64 && p.a * p.d.max(0_f64) + p.b < 0_f64))
                    return Err(Error::InvalidData);
                if (type == 4_usize) {
                    p.e = icc::read_fixed(tag, 32_usize);
                    p.f = icc::read_fixed(tag, 36_usize);
                }
            }
        }
    } else {
        return Err(Error::Unsupported);
    }

    if (p.g <= 0_f64)
        return Err(Error::InvalidData);
    p.d = p.d.max(0_f64);
    if (!bidirectional) {
        curve.parameters_ = Some(p);
        return Ok(rstd::move(curve));
    }
    if (p.decode(0_f64) >= p.decode(1_f64))
        return Err(Error::Unsupported);
    if (p.d > 1_f64) {
        p.inverse_threshold = 2_f64;
    } else if (p.d > 0_f64) {
        const auto left = (p.c * p.d + p.f).clamp(0_f64, 1_f64);
        const auto right = p.decode(p.d);
        // BT.709 profiles can have a small overlap at the join. Prefer the power branch there.
        if (left - right > 4_f64 / 65535_f64)
            return Err(Error::Unsupported);
        p.inverse_threshold = left == 1_f64 ? 2_f64 : right.min((left + right) * .5_f64);
    }
    curve.parameters_ = Some(p);
    return Ok(rstd::move(curve));
}

auto ToneCurve::decode(f64 encoded) const -> f64 {
    if (encoded.is_nan())
        return encoded;
    if (parameters_.is_some())
        return parameters_->decode(encoded.clamp(0_f64, 1_f64));
    if (!samples_.is_empty())
        return interpolate(samples_.as_slice(), encoded.clamp(0_f64, 1_f64));
    return builtin_.decode(encoded);
}

auto ToneCurve::encode(f64 linear) const -> f64 {
    if (linear.is_nan())
        return linear;
    if (parameters_.is_some())
        return parameters_->encode(linear.clamp(0_f64, 1_f64));
    if (!samples_.is_empty())
        return invert_samples(samples_.as_slice(), linear.clamp(0_f64, 1_f64));
    return builtin_.encode(linear);
}
}
