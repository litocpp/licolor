export module licolor:icc.profile;

import rstd.core;
import rstd.alloc;
import :spaces.model;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor::icc {
auto read_u16(slice<u8> bytes, usize offset) noexcept -> u16;
auto read_u32(slice<u8> bytes, usize offset) noexcept -> u32;
auto read_fixed(slice<u8> bytes, usize offset) noexcept -> f64;
}

export namespace licolor::icc {
enum class Error { InvalidData, Unsupported, Allocation, LimitExceeded };

inline constexpr u32 rgb_space = 0x52474220_u32;
inline constexpr u32 gray_space = 0x47524159_u32;
inline constexpr u32 cmyk_space = 0x434d594b_u32;
inline constexpr u32 xyz_space = 0x58595a20_u32;
inline constexpr u32 lab_space = 0x4c616220_u32;

inline constexpr u32 input_class = 0x73636e72_u32;
inline constexpr u32 display_class = 0x6d6e7472_u32;
inline constexpr u32 output_class = 0x70727472_u32;
inline constexpr u32 color_space_class = 0x73706163_u32;

enum class Tag : rstd::uint32_t {
    A2B0 = 0x41324230,
    A2B1 = 0x41324231,
    A2B2 = 0x41324232,
    B2A0 = 0x42324130,
    B2A1 = 0x42324131,
    B2A2 = 0x42324132,
    RedMatrixColumn = 0x7258595a,
    GreenMatrixColumn = 0x6758595a,
    BlueMatrixColumn = 0x6258595a,
    RedTrc = 0x72545243,
    GreenTrc = 0x67545243,
    BlueTrc = 0x62545243,
    GrayTrc = 0x6b545243,
    MediaWhitePoint = 0x77747074
};

struct Header {
    u32 size{};
    u32 version{};
    u32 device_class{};
    u32 color_space{};
    u32 pcs{};
    u32 rendering_intent{};
    XyzD50 illuminant{};
    u32 tag_count{};
};

class Profile;

// Views share the checked directory and borrow the original immutable bytes.
class ProfileView {
    friend class Profile;

    struct Entry {
        u32 signature;
        u32 offset;
        u32 size;
    };
    struct Index {
        Header header;
        ::alloc::vec::Vec<Entry, SharedAllocator> entries;
        bool has_lut;
    };
    using SharedIndex = ::alloc::sync::Arc<Index>;

    slice<u8> bytes_;
    SharedIndex index_;

    ProfileView(slice<u8> bytes, SharedIndex index) noexcept : bytes_(bytes), index_(rstd::move(index)) {}

    static auto read_index(slice<u8> bytes, SharedAllocator allocator, usize max_index_bytes)
        -> Result<SharedIndex, Error>;

  public:
    static auto parse(slice<u8> bytes [[clang::lifetimebound]], SharedAllocator allocator = {},
                      usize max_index_bytes = usize::MAX) -> Result<ProfileView, Error>;

    ProfileView(const ProfileView &other) noexcept : ProfileView(other.bytes(), other.index_.clone()) {}
    auto operator=(const ProfileView &other) noexcept -> ProfileView &;
    ProfileView(ProfileView &&) noexcept = default;
    auto operator=(ProfileView &&) noexcept -> ProfileView & = default;

    auto bytes() const noexcept -> slice<u8> { return index_ ? bytes_ : slice<u8>{}; }
    auto header() const noexcept -> Header { return index_ ? index_.deref()->header : Header{}; }
    auto has_lut() const noexcept -> bool { return index_ && index_.deref()->has_lut; }
    auto to_owned(SharedAllocator allocator = {}) const -> Result<Profile, Error>;

    auto tag(u32 signature) const noexcept -> Option<slice<u8>>;
    auto tag(Tag id) const noexcept -> Option<slice<u8>> { return tag(u32(static_cast<rstd::uint32_t>(id))); }
    auto xyz(u32 signature) const noexcept -> Result<XyzD50, Error>;
    auto xyz(Tag id) const noexcept -> Result<XyzD50, Error> { return xyz(u32(static_cast<rstd::uint32_t>(id))); }
};

class Profile {
    friend class ProfileView;
    using Bytes = ::alloc::vec::Vec<u8, SharedAllocator>;
    Bytes bytes_;
    ProfileView::SharedIndex index_;

    Profile(Bytes bytes, ProfileView::SharedIndex index) noexcept
        : bytes_(rstd::move(bytes)), index_(rstd::move(index)) {}

  public:
    static auto from_bytes(Bytes bytes, usize max_index_bytes = usize::MAX) -> Result<Profile, Error>;

    auto allocator() const -> SharedAllocator { return bytes_.allocator().clone(); }
    auto bytes() const & noexcept [[clang::lifetimebound]] -> slice<u8> { return bytes_.as_slice(); }
    auto view() const & noexcept [[clang::lifetimebound]] -> ProfileView {
        return ProfileView(bytes(), index_.clone());
    }
    auto bytes() const && -> slice<u8> = delete;
    auto view() const && -> ProfileView = delete;
};
} // namespace licolor::icc
