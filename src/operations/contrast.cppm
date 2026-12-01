export module licolor:operations.contrast;

import rstd.core;
import :spaces.rgb;

using namespace rstd::prelude;

export namespace licolor {
// WCAG contrast is defined for two opaque, in-gamut sRGB colors.
auto relative_luminance(LinearSrgb color) -> f64;
auto contrast_ratio(LinearSrgb first, LinearSrgb second) -> f64;
} // namespace licolor
