export module licolor:css.interpolate;

import rstd.core;
import :css.value;

using namespace rstd::prelude;

export namespace licolor::css {
enum class HueMethod { Shorter, Longer, Increasing, Decreasing };

struct Interpolation {
    rstd::Option<Space> space;
    HueMethod hue{HueMethod::Shorter};
};

auto interpolate(Color first, Color second, f64 amount, Interpolation options = {}) -> Color;
} // namespace licolor::css
