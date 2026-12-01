export module licolor:css.gamut;

import rstd.core;
import :css.value;

export namespace licolor::css {
// Maps to a predefined RGB space using the CSS Local MINDE algorithm.
auto map_to_gamut(Color color, Space destination) -> rstd::Option<Color>;
} // namespace licolor::css
