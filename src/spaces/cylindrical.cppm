export module licolor:spaces.cylindrical;

import rstd.core;
import :spaces.model;
import :spaces.rgb;

using namespace rstd::prelude;

export namespace licolor {
// Hue is in degrees. Saturation, lightness, whiteness, and blackness are fractions.
struct Hsl {
    f64 h{}, s{}, l{};
};

struct Hwb {
    f64 h{}, w{}, b{};
};
} // namespace licolor

export namespace rstd {
template <> struct Impl<licolor::ColorSpace, licolor::Hsl> {
    static auto to_xyz_d65(licolor::Hsl color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Hsl;
};

template <> struct Impl<licolor::ColorSpace, licolor::Hwb> {
    static auto to_xyz_d65(licolor::Hwb color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Hwb;
};

template <> struct Impl<convert::From<licolor::Hsl>, licolor::Srgb> {
    static auto from(licolor::Hsl color) -> licolor::Srgb;
};

template <> struct Impl<convert::From<licolor::Srgb>, licolor::Hsl> {
    static auto from(licolor::Srgb color) -> licolor::Hsl;
};

template <> struct Impl<convert::From<licolor::Hwb>, licolor::Srgb> {
    static auto from(licolor::Hwb color) -> licolor::Srgb;
};

template <> struct Impl<convert::From<licolor::Srgb>, licolor::Hwb> {
    static auto from(licolor::Srgb color) -> licolor::Hwb;
};

template <> struct Impl<convert::From<licolor::Hsl>, licolor::Hwb> {
    static auto from(licolor::Hsl color) -> licolor::Hwb;
};

template <> struct Impl<convert::From<licolor::Hwb>, licolor::Hsl> {
    static auto from(licolor::Hwb color) -> licolor::Hsl;
};
} // namespace rstd
