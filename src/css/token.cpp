module licolor;

import rstd.core;
import :css.token;

using namespace rstd::prelude;
using rstd::size_t;

namespace licolor::css {
namespace {
constexpr unsigned eof = ~0u;

auto byte_at(ref<str> text, size_t index) -> unsigned {
    return index < text.size().to_primitive() ? text[usize(index)].to_primitive() : eof;
}

auto ascii_lower(unsigned byte) -> unsigned { return byte >= 'A' && byte <= 'Z' ? byte + ('a' - 'A') : byte; }

auto ascii_digit(unsigned byte) -> bool { return byte >= '0' && byte <= '9'; }

auto css_newline(unsigned byte) -> bool { return byte == '\n' || byte == '\r' || byte == '\f'; }

auto css_whitespace(unsigned byte) -> bool { return css_newline(byte) || byte == ' ' || byte == '\t'; }

auto name_start(unsigned byte) -> bool {
    const auto lower = ascii_lower(byte);
    return (lower >= 'a' && lower <= 'z') || byte == '_' || (byte >= 0x80 && byte != eof) || byte == 0;
}

auto name_character(unsigned byte) -> bool { return name_start(byte) || ascii_digit(byte) || byte == '-'; }

auto escape_start(unsigned byte, unsigned following) -> bool { return byte == '\\' && !css_newline(following); }

auto starts_name(ref<str> text, size_t index) -> bool {
    const auto first = byte_at(text, index);
    const auto next = byte_at(text, index + 1);
    if (first == '-')
        return name_start(next) || next == '-' || escape_start(next, byte_at(text, index + 2));
    return name_start(first) || escape_start(first, next);
}

auto starts_number(ref<str> text, size_t index) -> bool {
    if (byte_at(text, index) == '+' || byte_at(text, index) == '-')
        ++index;
    const auto first = byte_at(text, index);
    return ascii_digit(first) || (first == '.' && ascii_digit(byte_at(text, index + 1)));
}

auto skip_name(ref<str> text, size_t index) -> size_t {
    auto c = byte_at(text, index);
    while (name_character(c) || escape_start(c, byte_at(text, index + 1))) {
        next_name_codepoint(text, index);
        c = byte_at(text, index);
    }
    return index;
}

auto skip_number(ref<str> text, size_t index) -> size_t {
    if (byte_at(text, index) == '+' || byte_at(text, index) == '-')
        ++index;
    while (ascii_digit(byte_at(text, index)))
        ++index;
    if (byte_at(text, index) == '.' && ascii_digit(byte_at(text, index + 1))) {
        ++index;
        while (ascii_digit(byte_at(text, index)))
            ++index;
    }
    const auto exponent = ascii_lower(byte_at(text, index));
    if (exponent == 'e') {
        auto exponent_start = index + 1;
        if (byte_at(text, exponent_start) == '+' || byte_at(text, exponent_start) == '-')
            ++exponent_start;
        if (ascii_digit(byte_at(text, exponent_start))) {
            index = exponent_start + 1;
            while (ascii_digit(byte_at(text, index)))
                ++index;
        }
    }
    return index;
}
} // namespace

auto hex_digit(unsigned codepoint) -> int {
    if (ascii_digit(codepoint))
        return int(codepoint - '0');
    const auto lower = ascii_lower(codepoint);
    return lower >= 'a' && lower <= 'f' ? int(lower - 'a' + 10) : -1;
}

auto next_name_codepoint(ref<str> text, size_t &index) -> unsigned {
    const auto first = byte_at(text, index);
    ++index;
    if (first != '\\')
        return first == 0 ? 0xfffd : first;

    auto next = byte_at(text, index);
    if (hex_digit(next) < 0) {
        if (next != eof)
            ++index;
        return next == 0 || next == eof ? 0xfffd : next;
    }
    unsigned value = 0;
    for (unsigned digits = 0; digits < 6; ++digits) {
        auto digit = hex_digit(next);
        if (digit < 0)
            break;
        value = value * 16 + unsigned(digit);
        next = byte_at(text, ++index);
    }
    if (css_whitespace(next)) {
        ++index;
        if (next == '\r' && byte_at(text, index) == '\n')
            ++index;
    }
    return value == 0 || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff) ? 0xfffd : value;
}

auto compare_name(ref<str> encoded, ref<str> lowercase) -> int {
    const auto length = encoded.size().to_primitive();
    const auto expected_length = lowercase.size().to_primitive();
    size_t source = 0;
    size_t target = 0;
    for (; source < length && target < expected_length; ++target) {
        const auto actual = ascii_lower(next_name_codepoint(encoded, source));
        const auto expected = byte_at(lowercase, target);
        if (actual != expected)
            return actual < expected ? -1 : 1;
    }
    return source < length ? 1 : target < expected_length ? -1 : 0;
}

Lexer::Lexer(ref<str> source) : source(source), current(scan(0)) {}

auto Lexer::scan(size_t index) const -> Token {
    const auto length = source.size().to_primitive();
    bool whitespace = false;
    for (;;) {
        if (css_whitespace(byte_at(source, index))) {
            whitespace = true;
            ++index;
            continue;
        }
        if (byte_at(source, index) != '/' || byte_at(source, index + 1) != '*')
            break;
        index += 2;
        while (index < length && (byte_at(source, index) != '*' || byte_at(source, index + 1) != '/'))
            ++index;
        if (index < length)
            index += 2;
    }
    const auto c = byte_at(source, index);
    if (c == eof)
        return {TokenKind::End, index, index, 0, whitespace};
    if (starts_number(source, index)) {
        const auto end = skip_number(source, index);
        if (starts_name(source, end))
            return {TokenKind::Dimension, index, skip_name(source, end), end, whitespace};
        if (byte_at(source, end) == '%')
            return {TokenKind::Percent, index, end + 1, end, whitespace};
        return {TokenKind::Number, index, end, end, whitespace};
    }
    if (starts_name(source, index)) {
        const auto end = skip_name(source, index);
        if (byte_at(source, end) == '(')
            return {TokenKind::Function, index, end + 1, 0, whitespace};
        return {TokenKind::Ident, index, end, 0, whitespace};
    }
    if (c == '#' && (name_character(byte_at(source, index + 1)) ||
                     escape_start(byte_at(source, index + 1), byte_at(source, index + 2))))
        return {TokenKind::Hash, index, skip_name(source, index + 1), 0, whitespace};
    auto kind = TokenKind::Other;
    switch (c) {
    case ',':
        kind = TokenKind::Comma;
        break;
    case '(':
        kind = TokenKind::Open;
        break;
    case ')':
        kind = TokenKind::Close;
        break;
    case '+':
        kind = TokenKind::Plus;
        break;
    case '-':
        kind = TokenKind::Minus;
        break;
    case '*':
        kind = TokenKind::Star;
        break;
    case '/':
        kind = TokenKind::Slash;
        break;
    default:
        break;
    }
    return {kind, index, index + 1, 0, whitespace};
}

auto Lexer::take() -> Token {
    const auto token = current;
    current = scan(current.end);
    return token;
}

auto Lexer::accept(TokenKind kind) -> bool {
    if (current.kind != kind)
        return false;
    take();
    return true;
}

auto Lexer::view(size_t begin, size_t end) const -> ref<str> { return source.get(usize(begin), usize(end)).unwrap(); }

auto Lexer::name(Token token) const -> ref<str> {
    if (token.kind == TokenKind::Function)
        return view(token.begin, token.end - 1);
    if (token.kind == TokenKind::Hash)
        return view(token.begin + 1, token.end);
    if (token.kind == TokenKind::Dimension)
        return view(token.number_end, token.end);
    return view(token.begin, token.end);
}
} // namespace licolor::css
