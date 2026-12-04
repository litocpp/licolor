module licolor;

import rstd.core;
import :css.gamut;
import :css.value;
import :operations.difference;
import :spaces.lab;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
namespace {
auto channels_finite(Color color) -> bool {
    for (auto channel : color.channels) {
        if (!channel.is_finite())
            return false;
    }
    return true;
}

auto rgb_in_gamut(Color color) -> bool {
    for (auto channel : color.channels) {
        if (!(channel >= 0_f64 && channel <= 1_f64))
            return false;
    }
    return true;
}

auto clip_rgb(Color color) -> Color {
    for (auto &channel : color.channels)
        channel = channel.clamp(0_f64, 1_f64);
    return color;
}

auto display_color(Color color) -> Color {
    for (unsigned index = 0; index < 3; ++index) {
        if (color.has_missing(index))
            color.channel(usize(index)) = 0_f64;
    }
    if (color.has_missing(3))
        color.alpha = 0_f64;
    color.missing = 0;
    return color;
}

auto oklab(Color color) -> Oklab {
    const auto converted = convert(color, Space::Oklab);
    return {converted.channel(usize(0)), converted.channel(usize(1)), converted.channel(usize(2))};
}
} // namespace

auto map_to_gamut(Color color, Space destination) -> rstd::Option<Color> {
    if (!is_rgb_space(destination))
        return rstd::None();

    const auto direct = display_color(convert(color, destination));
    if (!direct.alpha.is_finite())
        return rstd::None();
    if (rgb_in_gamut(direct))
        return rstd::Some(Color(direct));

    auto polar = display_color(convert(color, Space::Oklch));
    if (!channels_finite(polar))
        return rstd::None();
    const auto lightness = polar.channel(usize(0));
    if (lightness >= 1_f64 || lightness <= 0_f64) {
        const auto neutral = lightness >= 1_f64 ? 1_f64 : 0_f64;
        return rstd::Some(Color{destination, {neutral, neutral, neutral}, direct.alpha, 0, direct.legacy_srgb});
    }

    constexpr auto perceptual_threshold = 0.02_f64;
    constexpr auto epsilon = 0.0001_f64;

    auto rgb = convert(polar, destination);
    rgb.legacy_srgb = direct.legacy_srgb;
    auto clipped = clip_rgb(rgb);
    auto difference = delta_e_ok(oklab(polar), oklab(clipped));
    if (difference < perceptual_threshold)
        return rstd::Some(Color(clipped));

    auto lower = 0_f64;
    auto upper = polar.channel(usize(1));
    bool lower_in_gamut = true;
    while (upper - lower > epsilon) {
        const auto chroma = lower + (upper - lower) / 2_f64;
        if (chroma == lower || chroma == upper)
            break;
        polar.channel(usize(1)) = chroma;
        rgb = convert(polar, destination);
        rgb.legacy_srgb = direct.legacy_srgb;
        if (lower_in_gamut && rgb_in_gamut(rgb)) {
            lower = chroma;
            continue;
        }
        clipped = clip_rgb(rgb);
        difference = delta_e_ok(oklab(polar), oklab(clipped));
        if (difference < perceptual_threshold) {
            if (perceptual_threshold - difference < epsilon)
                break;
            lower_in_gamut = false;
            lower = chroma;
        } else {
            upper = chroma;
        }
    }

    if (!rgb_in_gamut(clipped))
        return rstd::None();
    return rstd::Some(Color(clipped));
}
} // namespace licolor::css
