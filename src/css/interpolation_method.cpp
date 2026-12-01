module licolor;

import rstd.core;
import :css.value;
import :css.parse;
import :css.interpolate;
import :css.interpolation_method;
import :css.token;
import :css.names;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
namespace {
auto is_ident(const Lexer &lexer, Token token, ref<str> name) -> bool {
    return token.kind == TokenKind::Ident && compare_name(lexer.name(token), name) == 0;
}

auto parse_direction(const Lexer &lexer, Token token) -> Option<HueMethod> {
    if (is_ident(lexer, token, "shorter"_str))
        return Some(HueMethod::Shorter);
    if (is_ident(lexer, token, "longer"_str))
        return Some(HueMethod::Longer);
    if (is_ident(lexer, token, "increasing"_str))
        return Some(HueMethod::Increasing);
    if (is_ident(lexer, token, "decreasing"_str))
        return Some(HueMethod::Decreasing);
    return None();
}

auto is_polar(Space space) -> bool {
    return space == Space::Hsl || space == Space::Hwb || space == Space::Lch || space == Space::Oklch;
}
}

auto parse_interpolation_method(ref<str> text) -> Result<Interpolation, ParseError> {
    Lexer lexer(text);
    const auto in = lexer.take();
    if (!is_ident(lexer, in, "in"_str))
        return Err(ParseError{ParseErrorCode::Syntax, in.begin});
    const auto name = lexer.take();
    if (name.kind != TokenKind::Ident)
        return Err(ParseError{ParseErrorCode::Syntax, name.begin});
    auto space = lookup_space(lexer.name(name));
    if (!space)
        return Err(ParseError{ParseErrorCode::Syntax, name.begin});

    Interpolation result{space};
    if (lexer.peek().kind == TokenKind::End)
        return Ok(result);
    const auto direction = lexer.take();
    auto hue = parse_direction(lexer, direction);
    if (!is_polar(*space) || !hue)
        return Err(ParseError{ParseErrorCode::Syntax, direction.begin});
    const auto keyword = lexer.take();
    if (!is_ident(lexer, keyword, "hue"_str))
        return Err(ParseError{ParseErrorCode::Syntax, keyword.begin});
    if (lexer.peek().kind != TokenKind::End)
        return Err(ParseError{ParseErrorCode::Syntax, lexer.peek().begin});
    result.hue = *hue;
    return Ok(result);
}
} // namespace licolor::css
