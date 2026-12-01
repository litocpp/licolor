export module licolor:css.parse;

import rstd.core;
import :css.value;

using namespace rstd::prelude;

export namespace licolor::css {
enum class Unit { Number, Percent, Deg, Grad, Rad, Turn };

struct Number {
    f64 value{};
    Unit unit{Unit::Number};
};

enum class ParseErrorCode { Syntax, Number, Unsupported };

struct ParseError {
    ParseErrorCode code;
    rstd::size_t offset;
};

struct ParseOptions {
    void *context{};
    // The host can supply the computed number for a contextual CSS Values expression.
    rstd::Option<Number> (*resolve_numeric)(void *, rstd::ref<rstd::str>){};
    // Enable only in the quirks-mode contexts listed in CSS Color 4 Appendix B.
    bool quirky_hex{};
};

auto parse_color(rstd::ref<rstd::str> text, ParseOptions options = {}) -> rstd::Result<Value, ParseError>;
auto parse_opacity(rstd::ref<rstd::str> text, ParseOptions options = {}) -> rstd::Result<f64, ParseError>;
} // namespace licolor::css
