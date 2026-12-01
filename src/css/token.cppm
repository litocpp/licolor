module licolor:css.token;

import rstd.core;

namespace licolor::css {
enum class TokenKind {
    End,
    Ident,
    Function,
    Hash,
    Number,
    Percent,
    Dimension,
    Comma,
    Open,
    Close,
    Plus,
    Minus,
    Star,
    Slash,
    Other,
};

struct Token {
    TokenKind kind;
    rstd::size_t begin;
    rstd::size_t end;
    rstd::size_t number_end{};
    bool whitespace_before{};
};

class Lexer {
    rstd::ref<rstd::str> source;
    Token current;

    auto scan(rstd::size_t position) const -> Token;

  public:
    explicit Lexer(rstd::ref<rstd::str> source);

    auto peek() const -> Token { return current; }
    auto take() -> Token;
    auto accept(TokenKind kind) -> bool;
    auto view(rstd::size_t begin, rstd::size_t end) const -> rstd::ref<rstd::str>;
    auto name(Token token) const -> rstd::ref<rstd::str>;
};

auto next_name_codepoint(rstd::ref<rstd::str> text, rstd::size_t &index) -> unsigned;
auto compare_name(rstd::ref<rstd::str> encoded, rstd::ref<rstd::str> lowercase) -> int;
auto hex_digit(unsigned codepoint) -> int;
}
