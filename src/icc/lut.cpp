module;
#include <rstd/macro.hpp>

module licolor;

import rstd.core;
import rstd.alloc;
import :icc.profile;
import :icc.curve;
import :icc.lut;
import :spaces.matrix;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor::icc {
namespace {
using Channels = array<f64, 4>;

auto valid_channels(usize count) -> bool { return count == 1_usize || count == 3_usize || count == 4_usize; }

auto padded_end(slice<u8> bytes, usize end) -> Result<usize, Error> {
    if (end == bytes.len())
        return Ok(end);
    while (end % 4_usize != 0_usize) {
        if (end >= bytes.len() || bytes[end] != 0_u8)
            return Err(Error::InvalidData);
        ++end;
    }
    return Ok(end);
}

struct Region {
    usize start{}, end{};

    auto overlaps(Region other) const -> bool { return start < other.end && other.start < end; }
};
}

void Lut::Storage::read_matrix(slice<u8> bytes, bool affine) {
    for (usize row{}; row < 3_usize; ++row) {
        for (usize col{}; col < 3_usize; ++col) {
            matrix[row][col] = read_fixed(bytes, row * 12_usize + col * 4_usize);
            has_matrix |= matrix[row][col] != (row == col ? 1_f64 : 0_f64);
        }
        if (affine) {
            offsets[row] = read_fixed(bytes, 36_usize + row * 4_usize);
            has_matrix |= offsets[row] != 0_f64;
        }
    }
}

auto Lut::Storage::read_grid(usize available) -> Result<usize, Error> {
    auto count = outputs;
    for (auto i = inputs; i > 0_usize;) {
        --i;
        strides[i] = count;
        if (grid[i] < 2_usize || count > available / grid[i])
            return Err(Error::InvalidData);
        count *= grid[i];
    }
    return Ok(count);
}

auto Lut::Storage::read_legacy(slice<u8> tag) -> Result<slice<u8>, Error> {
    const bool wide = type == LutType::Lut16;
    const auto header = wide ? 52_usize : 48_usize;
    if (tag.len() < header || tag[11_usize] != 0_u8)
        return Err(Error::InvalidData);
    read_matrix(tag.subslice(12_usize, 36_usize), false);
    if (has_matrix && inputs != 3_usize)
        return Err(Error::InvalidData);
    precision = wide ? 2_usize : 1_usize;
    input_entries = wide ? read_u16(tag, 48_usize).as_cast<usize>() : 256_usize;
    output_entries = wide ? read_u16(tag, 50_usize).as_cast<usize>() : 256_usize;
    if (input_entries < 2_usize || input_entries > 4096_usize || output_entries < 2_usize ||
        output_entries > 4096_usize)
        return Err(Error::InvalidData);
    grid_start = inputs * input_entries;
    const auto fixed = grid_start + outputs * output_entries;
    const auto available = (tag.len() - header) / precision;
    if (fixed > available)
        return Err(Error::InvalidData);
    for (usize i{}; i < inputs; ++i)
        grid[i] = tag[10_usize].as_cast<usize>();
    const auto count = rstd_try(read_grid(available - fixed));
    output_start = grid_start + count;
    const auto size = (fixed + count) * precision;
    if (rstd_try(padded_end(tag, header + size)) != tag.len())
        return Err(Error::InvalidData);
    return Ok(tag.subslice(header, size));
}

auto Lut::Storage::read_multistage(slice<u8> tag, const SharedAllocator &allocator) -> Result<slice<u8>, Error> {
    if (tag.len() < 32_usize || read_u16(tag, 10_usize) != 0_u16)
        return Err(Error::InvalidData);
    const auto b_start = read_u32(tag, 12_usize).as_cast<usize>();
    const auto matrix_start = read_u32(tag, 16_usize).as_cast<usize>();
    const auto m_start = read_u32(tag, 20_usize).as_cast<usize>();
    const auto clut_start = read_u32(tag, 24_usize).as_cast<usize>();
    const auto a_start = read_u32(tag, 28_usize).as_cast<usize>();
    for (auto offset : {b_start, matrix_start, m_start, clut_start, a_start})
        if (offset != 0_usize && (offset < 32_usize || offset % 4_usize != 0_usize || offset >= tag.len()))
            return Err(Error::InvalidData);
    const auto b_count = type == LutType::AToB ? outputs : inputs;
    const auto a_count = type == LutType::AToB ? inputs : outputs;
    if (b_start == 0_usize || (matrix_start == 0_usize) != (m_start == 0_usize) ||
        (clut_start == 0_usize) != (a_start == 0_usize) || (clut_start == 0_usize && inputs != outputs))
        return Err(Error::InvalidData);

    Region matrix_region, clut_region;
    if (matrix_start != 0_usize) {
        if (b_count != 3_usize || tag.len() - matrix_start < 48_usize)
            return Err(Error::InvalidData);
        matrix_region = {matrix_start, matrix_start + 48_usize};
        read_matrix(tag.subslice(matrix_start, 48_usize), true);
    }
    slice<u8> entries;
    if (clut_start != 0_usize) {
        if (tag.len() - clut_start < 20_usize)
            return Err(Error::InvalidData);
        for (usize i{}; i < inputs; ++i)
            grid[i] = tag[clut_start + i].as_cast<usize>();
        for (auto i = inputs; i < 16_usize; ++i)
            if (tag[clut_start + i] != 0_u8)
                return Err(Error::InvalidData);
        const auto format = read_u32(tag, clut_start + 16_usize);
        if (format != 0x01000000_u32 && format != 0x02000000_u32)
            return Err(Error::InvalidData);
        precision = tag[clut_start + 16_usize].as_cast<usize>();
        const auto start = clut_start + 20_usize;
        const auto count = rstd_try(read_grid((tag.len() - start) / precision));
        clut_region = {clut_start, rstd_try(padded_end(tag, start + count * precision))};
        if (clut_region.overlaps(matrix_region))
            return Err(Error::InvalidData);
        entries = tag.subslice(start, count * precision);
    }

    // Embedded A, B and M curves may refer to the same data.
    array<Region, 11> regions{};
    usize used{};
    auto last = matrix_region.end.max(clut_region.end);
    auto read_curves = [&](CurveSet &set, usize offset, usize count) -> Result<empty, Error> {
        if (offset == 0_usize)
            return Ok(empty{});
        set.count = count;
        for (usize channel{}; channel < count; ++channel) {
            auto end = tag.len();
            auto index = used;
            for (usize i{}; i < used; ++i) {
                if (regions[i].start == offset) {
                    index = i;
                    break;
                }
                if (regions[i].start > offset)
                    end = end.min(regions[i].start);
                else if (offset < regions[i].end)
                    return Err(Error::InvalidData);
            }
            if (index == used) {
                for (auto region : {clut_region, matrix_region}) {
                    if (region.start > offset)
                        end = end.min(region.start);
                    else if (offset < region.end)
                        return Err(Error::InvalidData);
                }
                usize size{};
                curves[index] =
                    rstd_try(ToneCurve::read_icc(tag.subslice(offset, end - offset), allocator.clone(), size, false));
                const auto next = rstd_try(padded_end(tag, offset + size));
                regions[used++] = {offset, next};
                last = last.max(next);
            }
            set.indices[channel] = index;
            offset = regions[index].end;
        }
        return Ok(empty{});
    };
    rstd_try(read_curves(b, b_start, b_count));
    rstd_try(read_curves(m, m_start, b_count));
    rstd_try(read_curves(a, a_start, a_count));
    if (last != tag.len())
        return Err(Error::InvalidData);
    return Ok(entries);
}

auto Lut::parse(slice<u8> tag, SharedAllocator allocator) -> Result<Lut, Error> {
    if (tag.len() < 12_usize || read_u32(tag, 4_usize) != 0_u32)
        return Err(Error::InvalidData);
    if (tag.len() > u32::MAX.as_cast<usize>())
        return Err(Error::LimitExceeded);
    Storage storage{};
    const auto signature = read_u32(tag, 0_usize);
    if (signature == 0x6d667431_u32)
        storage.type = LutType::Lut8;
    else if (signature == 0x6d667432_u32)
        storage.type = LutType::Lut16;
    else if (signature == 0x6d414220_u32)
        storage.type = LutType::AToB;
    else if (signature == 0x6d424120_u32)
        storage.type = LutType::BToA;
    else
        return Err(Error::Unsupported);
    storage.inputs = tag[8_usize].as_cast<usize>();
    storage.outputs = tag[9_usize].as_cast<usize>();
    if (storage.inputs == 0_usize || storage.outputs == 0_usize || storage.inputs > 15_usize ||
        storage.outputs > 15_usize)
        return Err(Error::InvalidData);
    if (!valid_channels(storage.inputs) || !valid_channels(storage.outputs))
        return Err(Error::Unsupported);

    auto samples = storage.type == LutType::Lut8 || storage.type == LutType::Lut16
                       ? storage.read_legacy(tag)
                       : storage.read_multistage(tag, allocator);
    if (samples.is_err())
        return Err(samples.unwrap_err());
    if (!samples->is_empty()) {
        auto tables = decltype(storage.tables)::try_with_capacity_in(samples->len(), allocator.clone());
        if (tables.is_err())
            return Err(tables.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow
                           ? Error::LimitExceeded
                           : Error::Allocation);
        tables->extend_from_slice(*samples);
        storage.tables = tables.unwrap();
    }
    auto data = decltype(data_)::try_make_in(rstd::move(allocator), rstd::move(storage));
    if (data.is_err())
        return Err(Error::Allocation);
    return Ok(Lut(data.unwrap()));
}

namespace {
auto mix(f64 low, f64 high, f64 t) -> f64 { return low + (high - low) * t; }

struct Axis {
    usize step{};
    f64 fraction{};
};

auto locate(f64 x, usize count, usize stride, usize &base) -> Axis {
    const auto position = x * (count - 1_usize).as_cast<f64>();
    const auto index = position.as_cast<usize>().min(count - 2_usize);
    base += index * stride;
    return {stride, position - index.as_cast<f64>()};
}

void descending(Axis &a, Axis &b) {
    if (a.fraction < b.fraction) {
        const auto temp = a;
        a = b;
        b = temp;
    }
}
}

auto Lut::Storage::sample(usize index) const -> f64 {
    if (precision == 1_usize)
        return tables[index].as_cast<f64>() / 255_f64;
    return read_u16(tables.as_slice(), index * 2_usize).as_cast<f64>() / 65535_f64;
}

auto Lut::Storage::interpolate(Channels values, bool trilinear) const -> Channels {
    auto base = grid_start;
    array<Axis, 4> axes{};
    for (usize i{}; i < inputs; ++i)
        axes[i] = locate(values[i], grid[i], strides[i], base);
    Channels out{};
    const auto first = axes[0_usize];
    if (inputs == 1_usize) {
        for (usize c{}; c < outputs; ++c)
            out[c] = mix(sample(base + c), sample(base + c + first.step), first.fraction);
        return out;
    }

    auto x = axes[inputs - 3_usize];
    auto y = axes[inputs - 2_usize];
    auto z = axes[inputs - 1_usize];
    if (trilinear && inputs == 3_usize) {
        auto bilinear = [&](usize i) {
            return mix(mix(sample(i), sample(i + z.step), z.fraction),
                       mix(sample(i + y.step), sample(i + y.step + z.step), z.fraction), y.fraction);
        };
        for (usize c{}; c < outputs; ++c)
            out[c] = mix(bilinear(base + c), bilinear(base + c + x.step), x.fraction);
        return out;
    }

    // The descending fractional coordinates select a path of four vertices through the cube.
    descending(x, y);
    descending(y, z);
    descending(x, y);
    auto tetrahedron = [&](usize i) {
        const auto v0 = sample(i);
        const auto v1 = sample(i + x.step);
        const auto v2 = sample(i + x.step + y.step);
        const auto v3 = sample(i + x.step + y.step + z.step);
        return v0 + (v1 - v0) * x.fraction + (v2 - v1) * y.fraction + (v3 - v2) * z.fraction;
    };
    for (usize c{}; c < outputs; ++c) {
        const auto low = tetrahedron(base + c);
        out[c] = inputs == 4_usize ? mix(low, tetrahedron(base + c + first.step), first.fraction) : low;
        out[c] = out[c].clamp(0_f64, 1_f64);
    }
    return out;
}

auto Lut::apply(Channels values, bool trilinear) const -> Channels {
    if (!data_)
        return {};
    const auto data = data_.deref();
    for (usize i{}; i < values.len(); ++i)
        values[i] = i < data->inputs && !values[i].is_nan() ? values[i].clamp(0_f64, 1_f64) : 0_f64;

    auto matrix = [&] {
        if (!data->has_matrix)
            return;
        const auto product = multiply<MatrixRow>(data->matrix, values[0_usize], values[1_usize], values[2_usize]);
        for (usize i{}; i < 3_usize; ++i)
            values[i] = (product[i] + data->offsets[i]).clamp(0_f64, 1_f64);
    };
    auto curves = [&](const CurveSet &set) {
        for (usize i{}; i < set.count; ++i)
            values[i] = data->curves[set.indices[i]].decode(values[i]);
    };
    auto tables = [&](usize start, usize count, usize channels) {
        for (usize i{}; i < channels; ++i) {
            auto offset = start + i * count;
            const auto axis = locate(values[i], count, 1_usize, offset);
            values[i] = mix(data->sample(offset), data->sample(offset + 1_usize), axis.fraction);
        }
    };

    switch (data->type) {
    case LutType::Lut8:
    case LutType::Lut16:
        matrix();
        tables(0_usize, data->input_entries, data->inputs);
        values = data->interpolate(values, trilinear);
        tables(data->output_start, data->output_entries, data->outputs);
        break;
    case LutType::AToB:
        curves(data->a);
        if (data->a.count != 0_usize)
            values = data->interpolate(values, trilinear);
        curves(data->m);
        matrix();
        curves(data->b);
        break;
    case LutType::BToA:
        curves(data->b);
        matrix();
        curves(data->m);
        if (data->a.count != 0_usize)
            values = data->interpolate(values, trilinear);
        curves(data->a);
        break;
    }
    return values;
}
} // namespace licolor::icc
