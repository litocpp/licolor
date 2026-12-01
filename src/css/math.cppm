module licolor:css.math;

import rstd.core;
import :css.parse;
import :css.token;

using namespace rstd::prelude;

namespace licolor::css {
auto read_numeric(Lexer &lexer, ParseOptions options) -> rstd::Result<Number, ParseError>;
auto to_degrees(Number number) -> f64;
}
