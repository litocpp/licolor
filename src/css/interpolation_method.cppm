export module licolor:css.interpolation_method;

import rstd.core;
import :css.parse;
import :css.interpolate;

export namespace licolor::css {
auto parse_interpolation_method(rstd::ref<rstd::str> text) -> rstd::Result<Interpolation, ParseError>;
} // namespace licolor::css
