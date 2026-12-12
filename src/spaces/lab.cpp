module licolor;

import rstd.core;
import :spaces.model;
import :spaces.matrix;
import :spaces.lab;

using namespace licolor;
using namespace rstd::prelude;
using namespace rstd::literals;

namespace {
constexpr Matrix3 xyz_to_lms{
    MatrixRow{0.8190224379967030_f64, 0.3619062600528904_f64, -0.1288737815209879_f64},
    MatrixRow{0.0329836539323885_f64, 0.9292868615863434_f64, 0.0361446663506424_f64},
    MatrixRow{0.0481771893596242_f64, 0.2642395317527308_f64, 0.6335478284694309_f64},
};
constexpr Matrix3 lms_to_xyz{
    MatrixRow{1.2268798758459243_f64, -0.5578149944602171_f64, 0.2813910456659647_f64},
    MatrixRow{-0.0405757452148008_f64, 1.1122868032803170_f64, -0.0717110580655164_f64},
    MatrixRow{-0.0763729366746601_f64, -0.4214933324022432_f64, 1.5869240198367816_f64},
};
constexpr Matrix3 lms_root_to_oklab{
    MatrixRow{0.2104542683093140_f64, 0.7936177747023054_f64, -0.0040720430116193_f64},
    MatrixRow{1.9779985324311684_f64, -2.4285922420485799_f64, 0.4505937096174110_f64},
    MatrixRow{0.0259040424655478_f64, 0.7827717124575296_f64, -0.8086757549230774_f64},
};
constexpr Matrix3 oklab_to_lms_root{
    MatrixRow{1_f64, 0.3963377773761749_f64, 0.2158037573099136_f64},
    MatrixRow{1_f64, -0.1055613458156586_f64, -0.0638541728258133_f64},
    MatrixRow{1_f64, -0.0894841775298119_f64, -1.2914855480194092_f64},
};

constexpr f64 lab_epsilon = 216_f64 / 24389_f64;
constexpr f64 lab_kappa = 24389_f64 / 27_f64;
constexpr f64 radians_per_degree = 0.0174532925199432957692_f64;
constexpr XyzD50 d50_white{.3457_f64 / .3585_f64, 1_f64, (1_f64 - .3457_f64 - .3585_f64) / .3585_f64};

struct Lms {
    f64 l, m, s;
};

auto cube(f64 value) -> f64 { return value * value * value; }
} // namespace

namespace licolor {
auto lab_from_xyz(XyzD50 color, XyzD50 white) -> Lab {
    const auto response = [](f64 value) {
        return value > lab_epsilon ? value.cbrt() : (lab_kappa * value + 16_f64) / 116_f64;
    };
    const auto x = response(color.x / white.x);
    const auto y = response(color.y / white.y);
    const auto z = response(color.z / white.z);
    return {116_f64 * y - 16_f64, 500_f64 * (x - y), 200_f64 * (y - z)};
}

auto xyz_from_lab(Lab color, XyzD50 white) -> XyzD50 {
    const auto response = [](f64 value) {
        const auto cubic = cube(value);
        return cubic > lab_epsilon ? cubic : (116_f64 * value - 16_f64) / lab_kappa;
    };
    const auto y = (color.l + 16_f64) / 116_f64;
    return {white.x * response(y + color.a / 500_f64), white.y * response(y),
            white.z * response(y - color.b / 200_f64)};
}
} // namespace licolor

namespace {
template <typename Cartesian, typename Polar> auto cartesian(Polar color) -> Cartesian {
    if (color.c == 0_f64)
        return {color.l, 0_f64, 0_f64};
    const auto radians = color.h * radians_per_degree;
    return {color.l, color.c * radians.cos(), color.c * radians.sin()};
}

template <typename Polar, typename Cartesian> auto polar(Cartesian color) -> Polar {
    const auto chroma = color.a.hypot(color.b);
    if (chroma == 0_f64)
        return {color.l, 0_f64, 0_f64};
    const auto angle = color.b.atan2(color.a) / radians_per_degree;
    return {color.l, chroma, angle < 0_f64 ? angle + 360_f64 : angle};
}
} // namespace

namespace rstd {
auto Impl<ColorSpace, Lab>::to_xyz_d65(Lab color) -> XyzD65 {
    return Impl<ColorSpace, XyzD50>::to_xyz_d65(xyz_from_lab(color, d50_white));
}

auto Impl<ColorSpace, Lab>::from_xyz_d65(XyzD65 color) -> Lab {
    return lab_from_xyz(Impl<ColorSpace, XyzD50>::from_xyz_d65(color), d50_white);
}

auto Impl<ColorSpace, Lch>::to_xyz_d65(Lch color) -> XyzD65 {
    return Impl<ColorSpace, Lab>::to_xyz_d65(cartesian<Lab>(color));
}

auto Impl<ColorSpace, Lch>::from_xyz_d65(XyzD65 color) -> Lch {
    return polar<Lch>(Impl<ColorSpace, Lab>::from_xyz_d65(color));
}

auto Impl<ColorSpace, Oklab>::to_xyz_d65(Oklab color) -> XyzD65 {
    const auto root = multiply<Lms>(oklab_to_lms_root, color.l, color.a, color.b);
    return multiply<XyzD65>(lms_to_xyz, cube(root.l), cube(root.m), cube(root.s));
}

auto Impl<ColorSpace, Oklab>::from_xyz_d65(XyzD65 color) -> Oklab {
    const auto lms = multiply<Lms>(xyz_to_lms, color.x, color.y, color.z);
    return multiply<Oklab>(lms_root_to_oklab, lms.l.cbrt(), lms.m.cbrt(), lms.s.cbrt());
}

auto Impl<ColorSpace, Oklch>::to_xyz_d65(Oklch color) -> XyzD65 {
    return Impl<ColorSpace, Oklab>::to_xyz_d65(cartesian<Oklab>(color));
}

auto Impl<ColorSpace, Oklch>::from_xyz_d65(XyzD65 color) -> Oklch {
    return polar<Oklch>(Impl<ColorSpace, Oklab>::from_xyz_d65(color));
}

auto Impl<convert::From<XyzD50>, Lab>::from(XyzD50 color) -> Lab { return lab_from_xyz(color, d50_white); }
auto Impl<convert::From<Lab>, XyzD50>::from(Lab color) -> XyzD50 { return xyz_from_lab(color, d50_white); }
auto Impl<convert::From<Lab>, Lch>::from(Lab color) -> Lch { return polar<Lch>(color); }
auto Impl<convert::From<Lch>, Lab>::from(Lch color) -> Lab { return cartesian<Lab>(color); }
auto Impl<convert::From<Oklab>, Oklch>::from(Oklab color) -> Oklch { return polar<Oklch>(color); }
auto Impl<convert::From<Oklch>, Oklab>::from(Oklch color) -> Oklab { return cartesian<Oklab>(color); }
} // namespace rstd
