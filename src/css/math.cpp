module;
#include <rstd/macro.hpp>

module licolor;

import rstd.core;
import :css.parse;
import :css.token;
import :css.math;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
auto to_degrees(Number number) -> f64 {
    switch (number.unit) {
    case Unit::Grad:
        return number.value * 0.9_f64;
    case Unit::Rad:
        return number.value * (180_f64 / f64::consts::PI);
    case Unit::Turn:
        return number.value * 360_f64;
    default:
        return number.value;
    }
}

namespace {
using NumericResult = Result<Number, ParseError>;

constexpr unsigned max_depth = 96;

auto fail(ParseErrorCode code, Token token) -> NumericResult { return Err(ParseError{code, token.begin}); }

auto unit_for(ref<str> encoded) -> Option<Unit> {
    if (compare_name(encoded, "deg"_str) == 0)
        return Some(Unit::Deg);
    if (compare_name(encoded, "grad"_str) == 0)
        return Some(Unit::Grad);
    if (compare_name(encoded, "rad"_str) == 0)
        return Some(Unit::Rad);
    if (compare_name(encoded, "turn"_str) == 0)
        return Some(Unit::Turn);
    return None();
}

auto literal(Lexer &lexer, bool in_math) -> NumericResult {
    const auto token = lexer.take();
    Unit unit = Unit::Number;
    if (token.kind == TokenKind::Percent) {
        unit = Unit::Percent;
    } else if (token.kind == TokenKind::Dimension) {
        auto parsed = unit_for(lexer.name(token));
        if (!parsed)
            return fail(in_math ? ParseErrorCode::Unsupported : ParseErrorCode::Number, token);
        unit = *parsed;
    } else if (token.kind != TokenKind::Number) {
        return fail(ParseErrorCode::Number, token);
    }

    auto parsed = rstd::from_str<f64>(lexer.view(token.begin, token.number_end));
    if (parsed.is_ok())
        return Ok(Number{parsed.unwrap(), unit});
    switch (parsed.unwrap_err().kind()) {
    case rstd::num::FloatErrorKind::PosOverflow:
        return Ok(Number{f64::INFINITY_, unit});
    case rstd::num::FloatErrorKind::NegOverflow:
        return Ok(Number{f64::NEG_INFINITY, unit});
    default:
        return fail(ParseErrorCode::Number, token);
    }
}

auto math_sum(Lexer &lexer, unsigned depth) -> NumericResult;

enum class MathFunction { Calc, Min, Max, Clamp, Abs, Sign };

auto function_for(ref<str> name) -> Option<MathFunction> {
    if (compare_name(name, "calc"_str) == 0)
        return Some(MathFunction::Calc);
    if (compare_name(name, "min"_str) == 0)
        return Some(MathFunction::Min);
    if (compare_name(name, "max"_str) == 0)
        return Some(MathFunction::Max);
    if (compare_name(name, "clamp"_str) == 0)
        return Some(MathFunction::Clamp);
    if (compare_name(name, "abs"_str) == 0)
        return Some(MathFunction::Abs);
    if (compare_name(name, "sign"_str) == 0)
        return Some(MathFunction::Sign);
    return None();
}

auto select_extreme(f64 first, f64 second, bool maximum) -> f64 {
    if (first.is_nan() || second.is_nan())
        return f64::NAN_;
    if (first == 0_f64 && second == 0_f64) {
        const auto negative = maximum ? first.is_sign_negative() && second.is_sign_negative()
                                      : first.is_sign_negative() || second.is_sign_negative();
        return negative ? -0_f64 : 0_f64;
    }
    return (maximum ? first >= second : first <= second) ? first : second;
}

auto math_function(Lexer &lexer, Token token, unsigned depth) -> NumericResult {
    if (depth >= max_depth)
        return fail(ParseErrorCode::Unsupported, token);
    auto function = function_for(lexer.name(token));
    if (!function)
        return fail(ParseErrorCode::Unsupported, token);
    auto first = rstd_try(math_sum(lexer, depth + 1));
    switch (*function) {
    case MathFunction::Calc:
        break;
    case MathFunction::Abs:
        first.value = first.value.abs();
        break;
    case MathFunction::Sign: {
        const auto value = first.value;
        first = {value == 0_f64 || value.is_nan() ? value : (1_f64).copysign(value)};
        break;
    }
    case MathFunction::Min:
    case MathFunction::Max: {
        const auto maximum = *function == MathFunction::Max;
        while (lexer.peek().kind == TokenKind::Comma) {
            const auto comma = lexer.take();
            const auto next = rstd_try(math_sum(lexer, depth + 1));
            if (first.unit != next.unit)
                return fail(ParseErrorCode::Unsupported, comma);
            first.value = select_extreme(first.value, next.value, maximum);
        }
        break;
    }
    case MathFunction::Clamp: {
        if (!lexer.accept(TokenKind::Comma))
            return fail(ParseErrorCode::Syntax, lexer.peek());
        const auto preferred = rstd_try(math_sum(lexer, depth + 1));
        if (!lexer.accept(TokenKind::Comma))
            return fail(ParseErrorCode::Syntax, lexer.peek());
        const auto upper = rstd_try(math_sum(lexer, depth + 1));
        if (first.unit != preferred.unit || preferred.unit != upper.unit)
            return fail(ParseErrorCode::Unsupported, token);
        first.value = select_extreme(first.value, select_extreme(preferred.value, upper.value, false), true);
        break;
    }
    }
    if (!lexer.accept(TokenKind::Close))
        return fail(ParseErrorCode::Syntax, lexer.peek());
    return Ok(first);
}

auto math_atom(Lexer &lexer, unsigned depth) -> NumericResult {
    const auto token = lexer.peek();
    if (depth >= max_depth)
        return fail(ParseErrorCode::Unsupported, token);
    if (token.kind == TokenKind::Function) {
        lexer.take();
        return math_function(lexer, token, depth);
    }
    if (lexer.accept(TokenKind::Open)) {
        auto result = rstd_try(math_sum(lexer, depth + 1));
        if (!lexer.accept(TokenKind::Close))
            return fail(ParseErrorCode::Syntax, lexer.peek());
        return Ok(result);
    }
    if (token.kind == TokenKind::Ident) {
        lexer.take();
        const auto name = lexer.name(token);
        if (compare_name(name, "infinity"_str) == 0)
            return Ok(Number{f64::INFINITY_});
        if (compare_name(name, "-infinity"_str) == 0)
            return Ok(Number{f64::NEG_INFINITY});
        if (compare_name(name, "nan"_str) == 0)
            return Ok(Number{f64::NAN_});
        if (compare_name(name, "e"_str) == 0)
            return Ok(Number{f64::consts::E});
        if (compare_name(name, "pi"_str) == 0)
            return Ok(Number{f64::consts::PI});
        return fail(ParseErrorCode::Unsupported, token);
    }
    auto number = rstd_try(literal(lexer, true));
    if (number.unit != Unit::Number && number.unit != Unit::Percent)
        number = {to_degrees(number), Unit::Deg};
    return Ok(number);
}

auto math_product(Lexer &lexer, unsigned depth) -> NumericResult {
    auto first = rstd_try(math_atom(lexer, depth));
    for (auto op = lexer.peek(); op.kind == TokenKind::Star || op.kind == TokenKind::Slash; op = lexer.peek()) {
        lexer.take();
        const auto next = rstd_try(math_atom(lexer, depth));
        if (op.kind == TokenKind::Star) {
            if (first.unit == Unit::Number)
                first.unit = next.unit;
            else if (next.unit != Unit::Number)
                return fail(ParseErrorCode::Unsupported, op);
            first.value *= next.value;
        } else {
            if (next.unit != Unit::Number) {
                if (first.unit != next.unit)
                    return fail(ParseErrorCode::Unsupported, op);
                first.unit = Unit::Number;
            }
            first.value /= next.value;
        }
    }
    return Ok(first);
}

auto math_sum(Lexer &lexer, unsigned depth) -> NumericResult {
    auto first = rstd_try(math_product(lexer, depth));
    for (auto op = lexer.peek(); op.kind == TokenKind::Plus || op.kind == TokenKind::Minus; op = lexer.peek()) {
        lexer.take();
        if (!op.whitespace_before || !lexer.peek().whitespace_before)
            return fail(ParseErrorCode::Syntax, op);
        const auto next = rstd_try(math_product(lexer, depth));
        if (first.unit != next.unit)
            return fail(ParseErrorCode::Unsupported, op);
        first.value += op.kind == TokenKind::Plus ? next.value : -next.value;
    }
    return Ok(first);
}

auto consume_expression(Lexer &lexer, Token first) -> Option<ref<str>> {
    lexer.take();
    rstd::size_t depth = 1;
    while (depth != 0) {
        const auto token = lexer.take();
        if (token.kind == TokenKind::End)
            return None();
        if (token.kind == TokenKind::Open || token.kind == TokenKind::Function)
            ++depth;
        else if (token.kind == TokenKind::Close && --depth == 0)
            return Some(lexer.view(first.begin, token.end));
    }
    return None();
}
} // namespace

auto read_numeric(Lexer &lexer, ParseOptions options) -> NumericResult {
    const auto token = lexer.peek();
    if (token.kind != TokenKind::Function)
        return literal(lexer, false);
    auto beginning = lexer;
    lexer.take();
    auto computed = math_function(lexer, token, 0);
    if (computed.is_ok())
        return computed;
    auto error = computed.unwrap_err();
    if (error.code != ParseErrorCode::Unsupported || !options.resolve_numeric)
        return Err(error);
    auto expression = consume_expression(beginning, token);
    if (!expression)
        return fail(ParseErrorCode::Syntax, token);
    Option<Number> resolved;
    [[unsafe]] { resolved = options.resolve_numeric(options.context, *expression); }
    if (!resolved)
        return Err(error);
    lexer = beginning;
    return Ok(resolved.unwrap());
}
} // namespace licolor::css
