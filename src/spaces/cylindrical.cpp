module licolor;

import rstd.core;
import :spaces.model;
import :spaces.rgb;
import :spaces.cylindrical;

using namespace licolor;
using namespace rstd::prelude;
using namespace rstd::literals;

namespace {
constexpr f64 powerless_epsilon = 1e-5_f64;

auto wrap_degrees(f64 hue) -> f64 { return hue.rem_euclid(360_f64); }

auto rgb_hue(Srgb color, f64 highest, f64 chroma) -> f64 {
    if (chroma == 0_f64)
        return 0_f64;
    if (highest == color.r)
        return wrap_degrees(60_f64 * (color.g - color.b) / chroma);
    if (highest == color.g)
        return 60_f64 * ((color.b - color.r) / chroma + 2_f64);
    return 60_f64 * ((color.r - color.g) / chroma + 4_f64);
}
} // namespace

namespace rstd {
auto Impl<convert::From<Hsl>, Srgb>::from(Hsl color) -> Srgb {
    const auto sector = wrap_degrees(color.h) / 30_f64;
    const auto amplitude = color.s * cmp::min(color.l, 1_f64 - color.l);
    if (amplitude == 0_f64)
        return {color.l, color.l, color.l};
    const auto channel = [&](f64 offset) {
        const auto k = (offset + sector) % 12_f64;
        return color.l - amplitude * cmp::max(-1_f64, cmp::min(1_f64, cmp::min(k - 3_f64, 9_f64 - k)));
    };
    return {channel(0_f64), channel(8_f64), channel(4_f64)};
}

auto Impl<convert::From<Srgb>, Hsl>::from(Srgb color) -> Hsl {
    const auto highest = cmp::max(color.r, cmp::max(color.g, color.b));
    const auto lowest = cmp::min(color.r, cmp::min(color.g, color.b));
    const auto light = (highest + lowest) / 2_f64;
    const auto chroma = highest - lowest;
    if (chroma == 0_f64 || light.abs() <= powerless_epsilon || (1_f64 - light).abs() < powerless_epsilon)
        return {0_f64, 0_f64, light};

    const auto saturation = (highest - light) / cmp::min(light, 1_f64 - light);
    const auto magnitude = saturation.abs();
    if (magnitude <= powerless_epsilon)
        return {0_f64, 0_f64, light};

    // Extended sRGB can produce negative saturation before hue correction.
    const auto hue = rgb_hue(color, highest, chroma);
    return {saturation < 0_f64 ? wrap_degrees(hue + 180_f64) : hue, magnitude, light};
}

auto Impl<convert::From<Hwb>, Srgb>::from(Hwb color) -> Srgb {
    const auto achromatic = color.w + color.b;
    if (achromatic >= 1_f64) {
        const auto gray = color.w / achromatic;
        return {gray, gray, gray};
    }
    const auto hue = licolor::convert<Srgb>(Hsl{color.h, 1_f64, .5_f64});
    const auto scale = 1_f64 - achromatic;
    return {color.w + scale * hue.r, color.w + scale * hue.g, color.w + scale * hue.b};
}

auto Impl<convert::From<Srgb>, Hwb>::from(Srgb color) -> Hwb {
    const auto highest = cmp::max(color.r, cmp::max(color.g, color.b));
    const auto white = cmp::min(color.r, cmp::min(color.g, color.b));
    const auto black = 1_f64 - highest;
    const auto hue = white + black >= 1_f64 - powerless_epsilon ? 0_f64 : rgb_hue(color, highest, highest - white);
    return {hue, white, black};
}

auto Impl<convert::From<Hsl>, Hwb>::from(Hsl color) -> Hwb {
    return licolor::convert<Hwb>(licolor::convert<Srgb>(color));
}

auto Impl<convert::From<Hwb>, Hsl>::from(Hwb color) -> Hsl {
    return licolor::convert<Hsl>(licolor::convert<Srgb>(color));
}

auto Impl<ColorSpace, Hsl>::to_xyz_d65(Hsl color) -> XyzD65 {
    return licolor::convert<XyzD65>(licolor::convert<Srgb>(color));
}

auto Impl<ColorSpace, Hsl>::from_xyz_d65(XyzD65 color) -> Hsl {
    return licolor::convert<Hsl>(licolor::convert<Srgb>(color));
}

auto Impl<ColorSpace, Hwb>::to_xyz_d65(Hwb color) -> XyzD65 {
    return licolor::convert<XyzD65>(licolor::convert<Srgb>(color));
}

auto Impl<ColorSpace, Hwb>::from_xyz_d65(XyzD65 color) -> Hwb {
    return licolor::convert<Hwb>(licolor::convert<Srgb>(color));
}
} // namespace rstd
