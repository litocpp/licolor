module licolor;

import rstd.core;
import :operations.contrast;
import :spaces.rgb;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor {
auto relative_luminance(LinearSrgb color) -> f64 {
    return .2126_f64 * color.r + .7152_f64 * color.g + .0722_f64 * color.b;
}

auto contrast_ratio(LinearSrgb first, LinearSrgb second) -> f64 {
    const auto a = relative_luminance(first) + .05_f64;
    const auto b = relative_luminance(second) + .05_f64;
    return a >= b ? a / b : b / a;
}
} // namespace licolor
