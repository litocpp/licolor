export module licolor:pixel.bc;

import rstd.core;
import rstd.alloc;
import :pixel;

using namespace rstd::prelude;
using ::alloc::sync::SharedAllocator;

export namespace licolor {
// Input is straight sRGB. The output stores RGB premultiplied in linear light and then sRGB encoded.
auto premultiply_srgba8(PixelView source, usize max_bytes, SharedAllocator allocator = {})
    -> Result<::alloc::vec::Vec<u8, SharedAllocator>, PixelError>;

enum class BcFormat { Bc1, Bc3 };

struct BcImage {
    BcFormat format;
    ::alloc::vec::Vec<u8, SharedAllocator> bytes;
};

auto bc_byte_size(BcFormat format, u32 width, u32 height) noexcept -> Result<usize, PixelError>;
// Encodes straight sRGB RGBA8 as opaque BC1 or premultiplied BC3, with tightly packed block rows.
auto encode_bc_srgb(PixelView source, usize max_bytes, SharedAllocator allocator = {}) -> Result<BcImage, PixelError>;
// Returns premultiplied sRGB RGBA8, ready to upload without a second alpha conversion.
auto decode_bc_srgb(BcFormat format, u32 width, u32 height, slice<u8> blocks, usize max_bytes,
                    SharedAllocator allocator = {}) -> Result<::alloc::vec::Vec<u8, SharedAllocator>, PixelError>;
} // namespace licolor
