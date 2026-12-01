module licolor;

import rstd.core;
import :css.value;
import :spaces;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
namespace {
template <typename T> auto to_xyz(const f64 (&channels)[3]) -> XyzD65 {
    return licolor::convert<XyzD65>(T{channels[0], channels[1], channels[2]});
}

template <typename T> void from_xyz(Color &output, XyzD65 xyz) {
    const auto [a, b, c] = licolor::convert<T>(xyz);
    output.channels[0] = a;
    output.channels[1] = b;
    output.channels[2] = c;
}

auto to_xyz(Space space, const f64 (&channels)[3]) -> XyzD65 {
    switch (space) {
    case Space::Srgb:
        return to_xyz<Srgb>(channels);
    case Space::LinearSrgb:
        return to_xyz<LinearSrgb>(channels);
    case Space::DisplayP3:
        return to_xyz<DisplayP3>(channels);
    case Space::LinearDisplayP3:
        return to_xyz<LinearDisplayP3>(channels);
    case Space::A98Rgb:
        return to_xyz<A98Rgb>(channels);
    case Space::ProPhotoRgb:
        return to_xyz<ProPhotoRgb>(channels);
    case Space::Rec2020:
        return to_xyz<Rec2020>(channels);
    case Space::XyzD50:
        return to_xyz<XyzD50>(channels);
    case Space::XyzD65:
        return to_xyz<XyzD65>(channels);
    case Space::Hsl:
        return to_xyz<Hsl>(channels);
    case Space::Hwb:
        return to_xyz<Hwb>(channels);
    case Space::Lab:
        return to_xyz<Lab>(channels);
    case Space::Lch:
        return to_xyz<Lch>(channels);
    case Space::Oklab:
        return to_xyz<Oklab>(channels);
    case Space::Oklch:
        return to_xyz<Oklch>(channels);
    }
    return {};
}

void from_xyz(Color &output, XyzD65 xyz) {
    switch (output.space) {
    case Space::Srgb:
        return from_xyz<Srgb>(output, xyz);
    case Space::LinearSrgb:
        return from_xyz<LinearSrgb>(output, xyz);
    case Space::DisplayP3:
        return from_xyz<DisplayP3>(output, xyz);
    case Space::LinearDisplayP3:
        return from_xyz<LinearDisplayP3>(output, xyz);
    case Space::A98Rgb:
        return from_xyz<A98Rgb>(output, xyz);
    case Space::ProPhotoRgb:
        return from_xyz<ProPhotoRgb>(output, xyz);
    case Space::Rec2020:
        return from_xyz<Rec2020>(output, xyz);
    case Space::XyzD50:
        return from_xyz<XyzD50>(output, xyz);
    case Space::XyzD65:
        return from_xyz<XyzD65>(output, xyz);
    case Space::Hsl:
        return from_xyz<Hsl>(output, xyz);
    case Space::Hwb:
        return from_xyz<Hwb>(output, xyz);
    case Space::Lab:
        return from_xyz<Lab>(output, xyz);
    case Space::Lch:
        return from_xyz<Lch>(output, xyz);
    case Space::Oklab:
        return from_xyz<Oklab>(output, xyz);
    case Space::Oklch:
        return from_xyz<Oklch>(output, xyz);
    }
}

auto is_legacy_space(Space space) -> bool { return space == Space::Srgb || space == Space::Hsl || space == Space::Hwb; }

auto is_current(const Value &value) -> bool { return value.keyword && *value.keyword == "currentcolor"_str; }

auto computed_absolute(Color color) -> Color {
    if (color.missing == 0 && (color.space == Space::Hsl || color.space == Space::Hwb)) {
        color = convert(color, Space::Srgb);
        for (auto &channel : color.channels)
            channel = compute_opacity(channel);
    }
    return color;
}

auto compare_channels(const Color &a, const Color &b, f64 epsilon) -> bool {
    if (a.missing != b.missing)
        return false;
    for (unsigned index = 0; index < 3; ++index)
        if (!a.has_missing(index) && !((a.channels[index] - b.channels[index]).abs() <= epsilon))
            return false;
    return a.has_missing(3) || (a.alpha - b.alpha).abs() <= epsilon;
}

template <typename To, typename From> void direct_convert(Color &output, const Color &source) {
    const auto [a, b, c] = licolor::convert<To>(From{source.channels[0], source.channels[1], source.channels[2]});
    output.channels[0] = a;
    output.channels[1] = b;
    output.channels[2] = c;
}
}

auto is_rgb_space(Space space) -> bool { return unsigned(space) <= unsigned(Space::Rec2020); }

auto mark_powerless(Color color) -> Color {
    if (color.space == Space::Hsl && (color.has_missing(1) || color.channels[1] <= 0.00001_f64)) {
        color.missing |= 1;
        if (color.channels[1] > 0_f64)
            color.channels[1] = 0_f64;
    } else if (color.space == Space::Hwb) {
        const auto white = color.has_missing(1) ? 0_f64 : color.channels[1];
        const auto black = color.has_missing(2) ? 0_f64 : color.channels[2];
        if (white + black >= 0.99999_f64) {
            color.missing |= 1;
            if (white + black < 1_f64) {
                if (color.has_missing(1))
                    color.channels[2] = 1_f64;
                else if (color.has_missing(2))
                    color.channels[1] = 1_f64;
                else
                    color.channels[2] = 1_f64 - white;
            }
        }
    } else if (color.space == Space::Lch || color.space == Space::Oklch) {
        const auto threshold = color.space == Space::Lch ? 0.0015_f64 : 0.000004_f64;
        if (color.has_missing(1) || color.channels[1] <= threshold) {
            color.missing |= 4;
            if (color.channels[1] > 0_f64)
                color.channels[1] = 0_f64;
        }
    }
    return color;
}

auto convert(Color color, Space destination) -> Color {
    if (color.space == destination)
        return color;

    color = mark_powerless(color);
    for (unsigned index = 0; index < 3; ++index)
        if (color.has_missing(index))
            color.channels[index] = 0_f64;
    Color output{.space = destination,
                 .alpha = color.has_missing(3) ? 0_f64 : color.alpha,
                 .legacy_srgb = color.legacy_srgb && is_legacy_space(destination)};
    if (color.space == Space::Srgb && destination == Space::LinearSrgb)
        direct_convert<LinearSrgb, Srgb>(output, color);
    else if (color.space == Space::LinearSrgb && destination == Space::Srgb)
        direct_convert<Srgb, LinearSrgb>(output, color);
    else if (color.space == Space::DisplayP3 && destination == Space::LinearDisplayP3)
        direct_convert<LinearDisplayP3, DisplayP3>(output, color);
    else if (color.space == Space::LinearDisplayP3 && destination == Space::DisplayP3)
        direct_convert<DisplayP3, LinearDisplayP3>(output, color);
    else if (color.space == Space::Hsl && destination == Space::Srgb)
        direct_convert<Srgb, Hsl>(output, color);
    else if (color.space == Space::Hwb && destination == Space::Srgb)
        direct_convert<Srgb, Hwb>(output, color);
    else
        from_xyz(output, to_xyz(color.space, color.channels));
    return mark_powerless(output);
}

auto luminance(Color color) -> f64 {
    const auto xyz = convert(color, Space::XyzD65);
    return xyz.has_missing(1) ? 0_f64 : xyz.channels[1];
}

auto equivalent(Color first, Color second, f64 same_space_epsilon) -> bool {
    first = mark_powerless(computed_absolute(first));
    second = mark_powerless(computed_absolute(second));
    if (first.space == second.space)
        return compare_channels(first, second, same_space_epsilon);
    if (first.missing || second.missing)
        return false;
    return compare_channels(convert(first, Space::Oklab), convert(second, Space::Oklab), 0.00001_f64);
}

auto compute(Value value, ResolveContext context) -> Result<Value, ResolveError> {
    if (is_current(value))
        return Ok(rstd::move(value));
    if (value.system) {
        if (!context.system_color)
            return Err(ResolveError::SystemColor);
        const auto color = context.system_color(context.context, *value.system);
        if (!color)
            return Err(ResolveError::SystemColor);
        return Ok(Value{computed_absolute(*color)});
    }
    return Ok(Value{computed_absolute(value.color)});
}

auto resolve(Value value, ResolveContext context) -> Result<Color, ResolveError> {
    if (is_current(value)) {
        const auto &color = context.for_color_property ? context.inherited_color : context.current_color;
        if (!color)
            return Err(ResolveError::CurrentColor);
        return Ok(computed_absolute(*color));
    }
    auto computed = compute(rstd::move(value), context);
    if (computed.is_err())
        return Err(computed.unwrap_err());
    return Ok(computed.unwrap().color);
}

auto compute_opacity(f64 specified) -> f64 {
    if (!(specified > 0_f64))
        return 0_f64;
    return specified > 1_f64 ? 1_f64 : specified;
}
} // namespace licolor::css
