module licolor;

import rstd.core;
import rstd.alloc;
import :icc.profile;
import :spaces.model;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor::icc {
auto read_u16(slice<u8> bytes, usize offset) noexcept -> u16 {
    return u16::from_be_bytes({bytes[offset], bytes[offset + 1_usize]});
}

auto read_u32(slice<u8> bytes, usize offset) noexcept -> u32 {
    return u32::from_be_bytes(
        {bytes[offset], bytes[offset + 1_usize], bytes[offset + 2_usize], bytes[offset + 3_usize]});
}

auto read_fixed(slice<u8> bytes, usize offset) noexcept -> f64 {
    return read_u32(bytes, offset).as_cast<i32>().into<f64>() / 65536_f64;
}

namespace {
auto read_xyz(slice<u8> bytes, usize offset) noexcept -> XyzD50 {
    return {read_fixed(bytes, offset), read_fixed(bytes, offset + 4_usize), read_fixed(bytes, offset + 8_usize)};
}

auto is_lut(u32 signature) noexcept -> bool {
    const auto tag = static_cast<Tag>(signature.to_primitive());
    // D2B0..3 and B2D0..3 also indicate a LUT profile.
    return (tag >= Tag::A2B0 && tag <= Tag::A2B2) || (tag >= Tag::B2A0 && tag <= Tag::B2A2) ||
           (signature >= 0x44324230_u32 && signature <= 0x44324233_u32) ||
           (signature >= 0x42324430_u32 && signature <= 0x42324433_u32);
}
}

auto ProfileView::read_index(slice<u8> bytes, SharedAllocator allocator, usize max_index_bytes)
    -> Result<SharedIndex, Error> {
    constexpr auto table_start = 132_usize;
    constexpr auto record_size = 12_usize;
    if (bytes.len() < table_start || read_u32(bytes, 36_usize) != 0x61637370_u32)
        return Err(Error::InvalidData);

    const Header header{read_u32(bytes, 0_usize),  read_u32(bytes, 8_usize),  read_u32(bytes, 12_usize),
                        read_u32(bytes, 16_usize), read_u32(bytes, 20_usize), read_u32(bytes, 64_usize),
                        read_xyz(bytes, 68_usize), read_u32(bytes, 128_usize)};
    if (usize(header.size.to_primitive()) != bytes.len() || header.rendering_intent > 3_u32)
        return Err(Error::InvalidData);
    const auto version = bytes[8_usize];
    if (version != 2_u8 && version != 4_u8)
        return Err(Error::Unsupported);
    const auto count = usize(header.tag_count.to_primitive());
    if (count == 0_usize || count > (bytes.len() - table_start) / record_size)
        return Err(Error::InvalidData);
    const auto data_start = table_start + count * record_size;
    constexpr auto layout = SharedIndex::allocation_layout_in<SharedAllocator>();
    if (max_index_bytes < layout->size() || count > (max_index_bytes - layout->size()) / usize(sizeof(Entry)))
        return Err(Error::LimitExceeded);

    ::alloc::vec::Vec<Entry, SharedAllocator> entries(allocator.clone());
    auto reserve = entries.try_reserve_exact(count);
    if (reserve.is_err())
        return Err(reserve.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow
                       ? Error::LimitExceeded
                       : Error::Allocation);

    bool has_lut = false;
    for (auto i = table_start; i < data_start; i += record_size) {
        const auto signature = read_u32(bytes, i);
        const auto offset = read_u32(bytes, i + 4_usize);
        const auto size = read_u32(bytes, i + 8_usize);
        if (offset % 4_u32 != 0_u32 || usize(offset.to_primitive()) < data_start || offset > header.size ||
            size < 8_u32 || size > header.size - offset)
            return Err(Error::InvalidData);
        has_lut |= is_lut(signature);
        entries.push(Entry{signature, offset, size});
    }

    rstd::slice_::sort_unstable_by_key(entries.deref_mut(), [](const Entry &entry) { return entry.offset; });
    for (auto i = 1_usize; i < count; ++i) {
        const auto previous = entries[i - 1_usize];
        const auto current = entries[i];
        if (current.offset == previous.offset && current.size == previous.size)
            continue;
        if (current.offset < previous.offset + previous.size)
            return Err(Error::InvalidData);
    }
    rstd::slice_::sort_unstable_by_key(entries.deref_mut(), [](const Entry &entry) { return entry.signature; });
    for (auto i = 1_usize; i < count; ++i) {
        if (entries[i - 1_usize].signature == entries[i].signature)
            return Err(Error::InvalidData);
    }

    auto index = SharedIndex::try_make_in(rstd::move(allocator), Index{header, rstd::move(entries), has_lut});
    if (index.is_err())
        return Err(Error::Allocation);
    return Ok(index.unwrap());
}

auto ProfileView::parse(slice<u8> bytes, SharedAllocator allocator, usize max_index_bytes)
    -> Result<ProfileView, Error> {
    auto index = read_index(bytes, rstd::move(allocator), max_index_bytes);
    if (index.is_err())
        return Err(index.unwrap_err());
    return Ok(ProfileView(bytes, index.unwrap()));
}

auto ProfileView::operator=(const ProfileView &other) noexcept -> ProfileView & {
    if (this != &other) {
        bytes_ = other.bytes();
        index_ = other.index_.clone();
    }
    return *this;
}

auto ProfileView::tag(u32 signature) const noexcept -> Option<slice<u8>> {
    if (!index_)
        return None();
    const auto entries = index_.deref()->entries.as_slice();
    auto first = 0_usize;
    auto last = entries.len();
    while (first < last) {
        const auto mid = first + (last - first) / 2_usize;
        const auto entry = entries[mid];
        if (signature < entry.signature)
            last = mid;
        else if (signature > entry.signature)
            first = mid + 1_usize;
        else
            return Some(bytes_.subslice(usize(entry.offset.to_primitive()), usize(entry.size.to_primitive())));
    }
    return None();
}

auto ProfileView::xyz(u32 signature) const noexcept -> Result<XyzD50, Error> {
    const auto data = tag(signature);
    if (data.is_none() || data->len() != 20_usize || read_u32(*data, 0_usize) != xyz_space ||
        read_u32(*data, 4_usize) != 0_u32)
        return Err(Error::InvalidData);
    return Ok(read_xyz(*data, 8_usize));
}

auto ProfileView::to_owned(SharedAllocator allocator) const -> Result<Profile, Error> {
    if (!index_)
        return Err(Error::InvalidData);
    auto copy = Profile::Bytes::try_with_capacity_in(bytes_.len(), rstd::move(allocator));
    if (copy.is_err())
        return Err(copy.unwrap_err() == ::alloc::collections::TryReserveError::CapacityOverflow ? Error::LimitExceeded
                                                                                                : Error::Allocation);
    copy->extend_from_slice(bytes_);
    return Ok(Profile(copy.unwrap(), index_.clone()));
}

auto Profile::from_bytes(Bytes bytes, usize max_index_bytes) -> Result<Profile, Error> {
    auto index = ProfileView::read_index(bytes.as_slice(), bytes.allocator().clone(), max_index_bytes);
    if (index.is_err())
        return Err(index.unwrap_err());
    return Ok(Profile(rstd::move(bytes), index.unwrap()));
}
} // namespace licolor::icc
