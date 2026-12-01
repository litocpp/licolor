module licolor;

import rstd.core;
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
}

auto decode_srgba8(Srgba8 pixel) -> Alpha<Srgb> {
    return {{pixel.r.into<f64>() / 255_f64, pixel.g.into<f64>() / 255_f64, pixel.b.into<f64>() / 255_f64},
            pixel.a.into<f64>() / 255_f64};
}

auto encode_srgba8(Alpha<Srgb> color) -> Srgba8 {
    return {encode_byte(color.color.r), encode_byte(color.color.g), encode_byte(color.color.b),
            encode_byte(color.alpha)};
}
} // namespace licolor
