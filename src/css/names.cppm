module licolor:css.names;

import rstd.core;
import :css.value;

namespace licolor::css {
auto lookup_keyword(rstd::ref<rstd::str> encoded) -> rstd::Option<Value>;
auto lookup_space(rstd::ref<rstd::str> encoded) -> rstd::Option<Space>;
auto space_name(Space space) -> rstd::ref<rstd::str>;
}
