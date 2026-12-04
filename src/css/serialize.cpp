module licolor;

import rstd.core;
import rstd.alloc;
import :css.value;
import :css.names;
import :css.serialize;
import :pixel;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::string::String;

namespace licolor::css {
namespace {
auto number(f64 value) -> String {
    if (value.is_nan())
        return "calc(NaN)"_Str;
    if (value.is_infinite())
        return value < 0_f64 ? "calc(-infinity)"_Str : "calc(infinity)"_Str;
    if (value == 0_f64)
        return "0"_Str;
    const auto magnitude = value.abs();
    if (magnitude < 1e-10_f64 || magnitude >= 1e6_f64)
        return rstd::format("{}", value);
    const auto rounded = (value * 1e10_f64 + 0.5_f64).floor() / 1e10_f64;
    auto output = rstd::format("{:.10}", rounded);
    auto remaining = output.len();
    {
        const auto bytes = output.as_str().as_bytes();
        while (remaining != usize() && bytes[remaining - usize(1)] == u8('0'))
            --remaining;
        if (remaining != usize() && bytes[remaining - usize(1)] == u8('.'))
            --remaining;
    }
    output.truncate(remaining);
    return output;
}

void append_component(String &output, const Color &color, unsigned index, f64 value, bool percent = false) {
    if (color.has_missing(index)) {
        output.push_str("none"_str);
        return;
    }
    output.push_str(number(value).as_str());
    if (percent)
        output.push_ascii('%');
}

auto byte_exact(f64 channel) -> bool {
    if (!(channel >= 0_f64 && channel <= 1_f64))
        return false;
    const auto scaled = channel * 255_f64;
    return (scaled - scaled.round()).abs() <= 1e-10_f64;
}

auto html_srgb(const Color &color) -> Option<String> {
    if (color.space != Space::Srgb || color.missing || color.alpha != 1_f64 || !byte_exact(color.channel(usize(0))) ||
        !byte_exact(color.channel(usize(1))) || !byte_exact(color.channel(usize(2))))
        return None();
    const auto pixel = encode_srgba8({{color.channel(usize(0)), color.channel(usize(1)), color.channel(usize(2))}});
    constexpr auto hex = "0123456789abcdef"_bytes;
    auto output = String::with_capacity(usize(7));
    output.push_ascii('#');
    const u8 channels[]{pixel.r, pixel.g, pixel.b};
    for (auto channel : channels) {
        const auto byte = channel.to_primitive();
        output.push_ascii(static_cast<char>(hex[usize(byte >> 4)].to_primitive()));
        output.push_ascii(static_cast<char>(hex[usize(byte & 15)].to_primitive()));
    }
    return Some(rstd::move(output));
}

auto legacy_srgb(const Color &color) -> String {
    const auto alpha = compute_opacity(color.alpha);
    auto output = alpha == 1_f64 ? "rgb("_Str : "rgba("_Str;
    for (unsigned channel = 0; channel < 3; ++channel) {
        if (channel > 0)
            output.push_str(", "_str);
        output.push_str(number(compute_opacity(color.channel(usize(channel))) * 255_f64).as_str());
    }
    if (alpha != 1_f64) {
        output.push_str(", "_str);
        output.push_str(number(alpha).as_str());
    }
    output.push_ascii(')');
    return output;
}
}

auto serialize_color(Color color, Serialization syntax) -> String {
    const bool cylindrical_srgb = color.space == Space::Hsl || color.space == Space::Hwb;
    if (cylindrical_srgb && !color.missing) {
        color = convert(color, Space::Srgb);
        for (auto &channel : color.channels)
            channel = compute_opacity(channel);
        color.legacy_srgb = true;
    }

    if (syntax == Serialization::Html) {
        auto encoded = html_srgb(color);
        if (encoded)
            return encoded.unwrap();
    }
    if (color.space == Space::Srgb && color.legacy_srgb && !color.missing)
        return legacy_srgb(color);

    const auto name = space_name(color.space);
    const bool color_function =
        is_rgb_space(color.space) || color.space == Space::XyzD50 || color.space == Space::XyzD65;
    auto output = color_function ? "color("_Str : String::make(name);
    if (color_function) {
        output.push_str(name);
        output.push_ascii(' ');
    } else {
        output.push_ascii('(');
    }

    for (unsigned channel = 0; channel < 3; ++channel) {
        if (channel > 0)
            output.push_ascii(' ');
        const bool percent = cylindrical_srgb && channel > 0;
        append_component(output, color, channel, color.channel(usize(channel)) * (percent ? 100_f64 : 1_f64), percent);
    }
    const auto alpha = compute_opacity(color.alpha);
    if (color.has_missing(3) || alpha != 1_f64) {
        output.push_str(" / "_str);
        append_component(output, color, 3, alpha);
    }
    output.push_ascii(')');
    return output;
}

auto serialize_value(const Value &value) -> String {
    return value.keyword ? String::make(*value.keyword) : serialize_color(value.color);
}

auto serialize_opacity(f64 opacity) -> String { return number(opacity); }
} // namespace licolor::css
