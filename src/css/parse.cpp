module;
#include <rstd/macro.hpp>

module licolor;

import rstd.core;
import :css.parse;
import :css.value;
import :css.names;
import :css.token;
import :css.math;

using namespace rstd::prelude;
using namespace rstd::literals;
using rstd::size_t;

namespace licolor::css {
namespace {
auto error(const Lexer &lexer, ParseErrorCode code = ParseErrorCode::Syntax) -> ParseError {
    return {code, lexer.peek().begin};
}

auto compare_function(const Lexer &lexer, Token token, ref<str> expected) -> bool {
    return compare_name(lexer.name(token), expected) == 0;
}

auto read_space(Lexer &lexer) -> Result<Space, ParseError> {
    const auto name = lexer.peek();
    if (name.kind != TokenKind::Ident)
        return Err(error(lexer));
    auto parsed = lookup_space(lexer.name(name));
    if (!parsed || (!is_rgb_space(*parsed) && *parsed != Space::XyzD65 && *parsed != Space::XyzD50))
        return Err(error(lexer));
    lexer.take();
    return Ok(parsed.unwrap());
}

auto read_syntax(Lexer &lexer, Token function) -> Result<Color, ParseError> {
    if (compare_function(lexer, function, "color"_str)) {
        const auto space = rstd_try(read_space(lexer));
        if (!lexer.peek().whitespace_before)
            return Err(error(lexer));
        return Ok(Color{space});
    }
    if (compare_function(lexer, function, "rgb"_str) || compare_function(lexer, function, "rgba"_str))
        return Ok(Color{.space = Space::Srgb, .legacy_srgb = true});
    if (compare_function(lexer, function, "hsl"_str) || compare_function(lexer, function, "hsla"_str))
        return Ok(Color{.space = Space::Hsl, .legacy_srgb = true});
    if (compare_function(lexer, function, "hwb"_str))
        return Ok(Color{.space = Space::Hwb, .legacy_srgb = true});
    if (compare_function(lexer, function, "lab"_str))
        return Ok(Color{Space::Lab});
    if (compare_function(lexer, function, "lch"_str))
        return Ok(Color{Space::Lch});
    if (compare_function(lexer, function, "oklab"_str))
        return Ok(Color{Space::Oklab});
    if (compare_function(lexer, function, "oklch"_str))
        return Ok(Color{Space::Oklch});
    return Err(ParseError{ParseErrorCode::Syntax, function.begin});
}

auto append_hex(ref<str> text, array<unsigned, 8> &digits, unsigned &count) -> bool {
    const auto length = text.size().to_primitive();
    for (size_t i = 0; i < length;) {
        const auto digit = hex_digit(next_name_codepoint(text, i));
        if (digit < 0 || count == 8)
            return false;
        digits[usize(count++)] = unsigned(digit);
    }
    return true;
}

auto color_from_hex(const array<unsigned, 8> &digits, unsigned count) -> Value {
    Color color{.space = Space::Srgb, .legacy_srgb = true};
    const bool compact = count <= 4;
    const auto components = compact ? count : count / 2;
    for (unsigned component = 0; component < components; ++component) {
        const auto byte = compact ? digits[usize(component)] * 17
                                  : digits[usize(component * 2)] * 16 + digits[usize(component * 2 + 1)];
        const auto value = rstd::as_cast<f64>(byte) / 255_f64;
        if (component == 3)
            color.alpha = value;
        else
            color.channel(usize(component)) = value;
    }
    return {color};
}

auto read_hex(ref<str> text, size_t offset) -> Result<Value, ParseError> {
    array<unsigned, 8> digits{};
    unsigned count = 0;
    if (!append_hex(text, digits, count) || (count != 3 && count != 4 && count != 6 && count != 8))
        return Err(ParseError{ParseErrorCode::Syntax, offset});
    return Ok(color_from_hex(digits, count));
}

auto read_quirky_hex(const Lexer &lexer, Token token) -> Result<Value, ParseError> {
    array<unsigned, 8> digits{};
    unsigned count = 0;
    const ParseError syntax{ParseErrorCode::Syntax, token.begin};
    if (token.kind == TokenKind::Ident) {
        if (!append_hex(lexer.name(token), digits, count) || (count != 3 && count != 6))
            return Err(syntax);
        return Ok(color_from_hex(digits, count));
    }
    if (token.kind != TokenKind::Number && token.kind != TokenKind::Dimension)
        return Err(syntax);

    const auto number = lexer.view(token.begin, token.number_end);
    const auto length = number.len().to_primitive();
    const auto byte = [number](size_t index) { return number[usize(index)].to_primitive(); };
    const bool minus = byte(0) == '-';
    size_t start = minus || byte(0) == '+' ? 1 : 0;
    while (start + 1 < length && byte(start) == '0')
        ++start;
    if (minus && byte(start) != '0')
        return Err(syntax);
    for (size_t i = start; i < length; ++i) {
        if (byte(i) < '0' || byte(i) > '9' || count == 6)
            return Err(syntax);
        digits[usize(count++)] = byte(i) - '0';
    }
    if (token.kind == TokenKind::Dimension && !append_hex(lexer.name(token), digits, count))
        return Err(syntax);
    if (count > 6)
        return Err(syntax);
    for (unsigned i = 0; i < 6; ++i) {
        const auto destination = 5 - i;
        digits[usize(destination)] = destination >= 6 - count ? digits[usize(destination - (6 - count))] : 0;
    }
    return Ok(color_from_hex(digits, 6));
}

struct Component {
    Number number;
    size_t offset;
    bool missing{};
};

auto read_component(Lexer &lexer, ParseOptions options) -> Result<Component, ParseError> {
    const auto first = lexer.peek();
    if (first.kind == TokenKind::Ident && compare_name(lexer.name(first), "none"_str) == 0) {
        lexer.take();
        return Ok(Component{{}, first.begin, true});
    }
    return Ok(Component{rstd_try(read_numeric(lexer, options)), first.begin});
}

auto has_hue(Space space, unsigned channel) -> bool {
    if (channel == 0)
        return space == Space::Hsl || space == Space::Hwb;
    return channel == 2 && (space == Space::Lch || space == Space::Oklch);
}

auto number_value(Number number, f64 percent_range) -> f64 {
    if (number.value.is_nan())
        return 0_f64;
    return number.unit == Unit::Percent ? (number.value / 100_f64) * percent_range : number.value;
}

auto channel_value(Color color, unsigned axis, Component component) -> Result<f64, ParseError> {
    const auto number = component.number;
    const auto space = color.space;
    if (has_hue(space, axis)) {
        if (number.unit == Unit::Percent)
            return Err(ParseError{ParseErrorCode::Number, component.offset});
        const auto angle = to_degrees(number);
        if (!angle.is_finite())
            return Ok(0_f64);
        return Ok(angle.rem_euclid(360_f64));
    }
    if (number.unit != Unit::Number && number.unit != Unit::Percent)
        return Err(ParseError{ParseErrorCode::Number, component.offset});

    auto coordinate = number_value(number, 1_f64);
    switch (space) {
    case Space::Srgb:
        if (color.legacy_srgb)
            return Ok((number.unit == Unit::Percent ? coordinate : coordinate / 255_f64).clamp(0_f64, 1_f64));
        break;
    case Space::Hsl:
    case Space::Hwb:
        if (number.unit == Unit::Number)
            coordinate /= 100_f64;
        if (space == Space::Hsl && axis == 1 && coordinate < 0_f64)
            coordinate = 0_f64;
        break;
    case Space::Lab:
    case Space::Lch:
        if (axis == 0)
            return Ok(number_value(number, 100_f64).clamp(0_f64, 100_f64));
        coordinate = number_value(number, space == Space::Lab ? 125_f64 : 150_f64);
        if (space == Space::Lch && coordinate < 0_f64)
            coordinate = 0_f64;
        break;
    case Space::Oklab:
    case Space::Oklch:
        if (axis == 0)
            return Ok(coordinate.clamp(0_f64, 1_f64));
        coordinate = number_value(number, 0.4_f64);
        if (space == Space::Oklch && coordinate < 0_f64)
            coordinate = 0_f64;
        break;
    default:
        break;
    }

    // Leave enough range for intermediate conversions of extended RGB and XYZ.
    constexpr auto limit = rstd::as_cast<f64>(f32::MAX);
    return Ok(coordinate.clamp(-limit, limit));
}

auto alpha_value(Component component) -> Result<f64, ParseError> {
    if (component.number.unit != Unit::Number && component.number.unit != Unit::Percent)
        return Err(ParseError{ParseErrorCode::Number, component.offset});
    return Ok(number_value(component.number, 1_f64).clamp(0_f64, 1_f64));
}

auto color_function(Lexer &lexer, Token name, ParseOptions options) -> Result<Value, ParseError> {
    auto color = rstd_try(read_syntax(lexer, name));
    array<Component, 3> channels{};
    channels[usize(0)] = rstd_try(read_component(lexer, options));
    const auto legacy = lexer.peek().kind == TokenKind::Comma;
    if (legacy && (!color.legacy_srgb || color.space == Space::Hwb))
        return Err(error(lexer));
    for (unsigned axis = 1; axis < 3; ++axis) {
        if (legacy ? !lexer.accept(TokenKind::Comma) : !lexer.peek().whitespace_before)
            return Err(error(lexer));
        channels[usize(axis)] = rstd_try(read_component(lexer, options));
    }

    for (unsigned axis = 0; axis < 3; ++axis) {
        const auto &component = channels[usize(axis)];
        if (legacy) {
            if (component.missing)
                return Err(ParseError{ParseErrorCode::Syntax, component.offset});
            if ((color.space == Space::Srgb && component.number.unit != channels[usize(0)].number.unit) ||
                (color.space == Space::Hsl && axis != 0 && component.number.unit != Unit::Percent))
                return Err(ParseError{ParseErrorCode::Number, component.offset});
        }
        if (component.missing)
            color.missing |= 1u << axis;
        else
            color.channel(usize(axis)) = rstd_try(channel_value(color, axis, component));
    }
    if (lexer.accept(legacy ? TokenKind::Comma : TokenKind::Slash)) {
        const auto alpha = rstd_try(read_component(lexer, options));
        if (legacy && alpha.missing)
            return Err(ParseError{ParseErrorCode::Syntax, alpha.offset});
        if (alpha.missing)
            color.missing |= 1u << 3;
        color.alpha = rstd_try(alpha_value(alpha));
    }
    if (!lexer.accept(TokenKind::Close))
        return Err(error(lexer));
    return Ok(Value{color});
}

auto read_color(Lexer &lexer, ParseOptions options) -> Result<Value, ParseError> {
    const auto token = lexer.take();
    if (token.kind == TokenKind::Hash)
        return read_hex(lexer.name(token), token.begin);
    if (token.kind == TokenKind::Function)
        return color_function(lexer, token, options);
    if (token.kind == TokenKind::Ident) {
        auto keyword = lookup_keyword(lexer.name(token));
        if (keyword)
            return Ok(keyword.unwrap());
    }
    if (options.quirky_hex)
        return read_quirky_hex(lexer, token);
    return Err(ParseError{ParseErrorCode::Syntax, token.begin});
}
} // namespace

auto parse_color(ref<str> text, ParseOptions options) -> Result<Value, ParseError> {
    Lexer lexer(text);
    auto color = rstd_try(read_color(lexer, options));
    if (lexer.peek().kind != TokenKind::End)
        return Err(error(lexer));
    return Ok(color);
}

auto parse_opacity(ref<str> text, ParseOptions options) -> Result<f64, ParseError> {
    Lexer lexer(text);
    const auto first = lexer.peek();
    const auto parsed = rstd_try(read_numeric(lexer, options));
    if (parsed.unit != Unit::Number && parsed.unit != Unit::Percent)
        return Err(ParseError{ParseErrorCode::Number, first.begin});
    if (lexer.peek().kind != TokenKind::End)
        return Err(error(lexer));
    return Ok(number_value(parsed, 1_f64));
}
} // namespace licolor::css
