export module licolor:pixel;

import rstd.core;
import :spaces.rgb;
import :operations.alpha;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
struct Srgba8 {
    u8 r{}, g{}, b{}, a{255_u8};
    friend auto operator==(const Srgba8 &, const Srgba8 &) -> bool = default;
};

auto decode_srgba8(Srgba8 pixel) -> Alpha<Srgb>;
auto encode_srgba8(Alpha<Srgb> color) -> Srgba8;
} // namespace licolor
