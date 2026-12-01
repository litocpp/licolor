export module licolor:operations.alpha;

import rstd.core;
import :spaces.model;
import :spaces.rgb;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
template <typename Space> struct Alpha {
    Space color{};
    f64 alpha{1_f64};
};

template <typename Primaries> struct Premultiplied {
    LinearRgb<Primaries> color{};
    f64 alpha{1_f64};
};

template <typename To, typename From>
    requires(rstd::Impled<From, ColorSpace> && rstd::Impled<To, ColorSpace>)
auto convert(Alpha<From> color) -> Alpha<To> {
    return {convert<To>(color.color), color.alpha};
}

// Alpha is in [0, 1]. Premultiplication is performed on linear RGB.
template <typename Primaries>
constexpr auto premultiply(Alpha<LinearRgb<Primaries>> color) -> Premultiplied<Primaries> {
    const auto &[r, g, b] = color.color;
    const auto a = color.alpha;
    return a == 0_f64 ? Premultiplied<Primaries>{{}, 0_f64} : Premultiplied<Primaries>{{r * a, g * a, b * a}, a};
}

template <typename Primaries>
constexpr auto unpremultiply(Premultiplied<Primaries> color) -> Alpha<LinearRgb<Primaries>> {
    const auto &[r, g, b] = color.color;
    const auto a = color.alpha;
    return a == 0_f64 ? Alpha<LinearRgb<Primaries>>{{}, 0_f64} : Alpha<LinearRgb<Primaries>>{{r / a, g / a, b / a}, a};
}

template <typename Primaries>
constexpr auto source_over(Premultiplied<Primaries> source, Premultiplied<Primaries> backdrop)
    -> Premultiplied<Primaries> {
    const auto &[r, g, b] = source.color;
    const auto &[br, bg, bb] = backdrop.color;
    const auto remaining = 1_f64 - source.alpha;
    return {{r + br * remaining, g + bg * remaining, b + bb * remaining}, source.alpha + backdrop.alpha * remaining};
}
} // namespace licolor
