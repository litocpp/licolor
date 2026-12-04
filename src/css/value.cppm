export module licolor:css.value;

import rstd.core;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor::css {
enum class Space {
    Srgb,
    LinearSrgb,
    DisplayP3,
    LinearDisplayP3,
    A98Rgb,
    ProPhotoRgb,
    Rec2020,
    XyzD50,
    XyzD65,
    Hsl,
    Hwb,
    Lab,
    Lch,
    Oklab,
    Oklch
};

struct Color {
    Space space{Space::Srgb};
    f64 channels[3]{};
    f64 alpha{1_f64};
    unsigned missing{};
    bool legacy_srgb{};

    auto channel(usize index) & noexcept [[clang::lifetimebound]] -> f64 & {
        if (index >= usize(3))
            rstd::panic{"color channel out of bounds"};
        [[unsafe]] { return channels[index.to_primitive()]; }
    }

    auto channel(usize index) const & noexcept -> f64 {
        if (index >= usize(3))
            rstd::panic{"color channel out of bounds"};
        [[unsafe]] { return channels[index.to_primitive()]; }
    }

    constexpr auto has_missing(unsigned component) const -> bool {
        return component < 4 && (missing & (1u << component)) != 0;
    }
};

struct Value {
    Color color{};
    rstd::Option<rstd::ref<rstd::str>> keyword;
    rstd::Option<rstd::ref<rstd::str>> system;
};

struct ResolveContext {
    rstd::Option<Color> current_color;
    rstd::Option<Color> inherited_color;
    bool for_color_property{};
    void *context{};
    rstd::Option<Color> (*system_color)(void *, rstd::ref<rstd::str>){};
};

enum class ResolveError { CurrentColor, SystemColor };

auto is_rgb_space(Space space) -> bool;
auto mark_powerless(Color color) -> Color;
auto convert(Color color, Space destination) -> Color;
auto luminance(Color color) -> f64;
auto equivalent(Color first, Color second, f64 same_space_epsilon = 1e-12_f64) -> bool;

auto compute(Value value, ResolveContext context = {}) -> rstd::Result<Value, ResolveError>;
auto resolve(Value value, ResolveContext context = {}) -> rstd::Result<Color, ResolveError>;
auto compute_opacity(f64 specified) -> f64;
} // namespace licolor::css
