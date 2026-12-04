module licolor;

import rstd.core;
import :css.interpolate;
import :css.value;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
namespace {
constexpr unsigned color_mask = 0b0111;
constexpr unsigned alpha_bit = 0b1000;

enum class Channel { Red, Green, Blue, Lightness, Colorfulness, Hue, OpponentA, OpponentB, Whiteness, Blackness };

struct ChannelSet {
    array<Channel, 3> indices;
};

auto channel_set(Space space) -> ChannelSet {
    using enum Channel;
    switch (space) {
    case Space::Lab:
    case Space::Oklab:
        return {{Lightness, OpponentA, OpponentB}};
    case Space::Lch:
    case Space::Oklch:
        return {{Lightness, Colorfulness, Hue}};
    case Space::Hsl:
        return {{Hue, Colorfulness, Lightness}};
    case Space::Hwb:
        return {{Hue, Whiteness, Blackness}};
    default:
        return {{Red, Green, Blue}};
    }
}

auto carried_components(Color color, Space target) -> unsigned {
    const auto from = channel_set(color.space);
    const auto to = channel_set(target);
    unsigned unmatched_source = color_mask;
    unsigned unmatched_target = color_mask;
    unsigned result = color.missing & alpha_bit;
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            if (from.indices[usize(i)] != to.indices[usize(j)])
                continue;
            const auto source_bit = 1u << i;
            const auto target_bit = 1u << j;
            unmatched_source &= ~source_bit;
            unmatched_target &= ~target_bit;
            if (color.missing & source_bit)
                result |= target_bit;
        }
    }

    if ((color.missing & unmatched_source) == unmatched_source)
        result |= unmatched_target;
    return result;
}

auto interpolation_color(Color color, Space target) -> Color {
    if (color.space == target)
        return color;

    // Carry explicit missing components before conversion changes powerless components.
    const auto carried = carried_components(color, target);
    auto result = convert(color, target);
    result.missing |= carried;
    return result;
}

auto hue_index(Space space) -> int {
    switch (space) {
    case Space::Hsl:
    case Space::Hwb:
        return 0;
    case Space::Lch:
    case Space::Oklch:
        return 2;
    default:
        return -1;
    }
}

auto normalized_hue(f64 angle) -> f64 { return angle.rem_euclid(360_f64); }

auto lerp(f64 first, f64 second, f64 amount) -> f64 { return first * (1_f64 - amount) + second * amount; }

auto interpolate_hue(f64 first, f64 second, f64 amount, HueMethod method) -> f64 {
    first = normalized_hue(first);
    second = normalized_hue(second);
    const auto delta = second - first;
    switch (method) {
    case HueMethod::Shorter:
        if (delta > 180_f64)
            first += 360_f64;
        else if (delta < -180_f64)
            second += 360_f64;
        break;
    case HueMethod::Longer:
        if (delta > 0_f64 && delta < 180_f64)
            first += 360_f64;
        else if (delta > -180_f64 && delta <= 0_f64)
            second += 360_f64;
        break;
    case HueMethod::Increasing:
        if (delta < 0_f64)
            second += 360_f64;
        break;
    case HueMethod::Decreasing:
        if (delta > 0_f64)
            first += 360_f64;
        break;
    }
    return normalized_hue(lerp(first, second, amount));
}
} // namespace

auto interpolate(Color first, Color second, f64 amount, Interpolation options) -> Color {
    const auto legacy = first.legacy_srgb && second.legacy_srgb;
    const auto target = options.space.unwrap_or(legacy ? Space::Srgb : Space::Oklab);
    first = interpolation_color(first, target);
    second = interpolation_color(second, target);

    Color result{target};
    result.legacy_srgb = target == Space::Srgb && legacy;
    result.missing = first.missing & second.missing;

    const bool alpha_missing = result.has_missing(3);
    const auto first_alpha = first.has_missing(3) ? second.alpha : first.alpha;
    const auto second_alpha = second.has_missing(3) ? first.alpha : second.alpha;
    const auto alpha = alpha_missing ? 0_f64 : lerp(first_alpha, second_alpha, amount);
    result.alpha = (1_f64).min((0_f64).max(alpha));
    const auto hue = hue_index(target);

    for (unsigned index = 0; index < 3; ++index) {
        if (result.has_missing(index))
            continue;
        auto lhs = first.has_missing(index) ? second.channel(usize(index)) : first.channel(usize(index));
        auto rhs = second.has_missing(index) ? first.channel(usize(index)) : second.channel(usize(index));
        if (int(index) == hue) {
            result.channel(usize(index)) = interpolate_hue(lhs, rhs, amount, options.hue);
            continue;
        }
        if (!alpha_missing) {
            lhs *= first_alpha;
            rhs *= second_alpha;
        }
        const auto value = lerp(lhs, rhs, amount);
        result.channel(usize(index)) = alpha == 0_f64 ? value : value / alpha;
    }
    return result;
}
} // namespace licolor::css
