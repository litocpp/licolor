export module licolor:spaces.lab;

import rstd.core;
import :spaces.model;

using namespace rstd::prelude;

export namespace licolor {
// CIE Lab and LCH use D50. Their lightness scale is 0–100.
struct Lab {
    f64 l{}, a{}, b{};
};

struct Lch {
    f64 l{}, c{}, h{};
};

// Oklab and Oklch use D65. Their lightness scale is 0–1.
struct Oklab {
    f64 l{}, a{}, b{};
};

struct Oklch {
    f64 l{}, c{}, h{};
};
} // namespace licolor

namespace licolor {
auto lab_from_xyz(XyzD50 color, XyzD50 white) -> Lab;
auto xyz_from_lab(Lab color, XyzD50 white) -> XyzD50;
}

export namespace rstd {
template <> struct Impl<licolor::ColorSpace, licolor::Lab> {
    static auto to_xyz_d65(licolor::Lab color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Lab;
};

template <> struct Impl<licolor::ColorSpace, licolor::Lch> {
    static auto to_xyz_d65(licolor::Lch color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Lch;
};

template <> struct Impl<licolor::ColorSpace, licolor::Oklab> {
    static auto to_xyz_d65(licolor::Oklab color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Oklab;
};

template <> struct Impl<licolor::ColorSpace, licolor::Oklch> {
    static auto to_xyz_d65(licolor::Oklch color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::Oklch;
};

template <> struct Impl<convert::From<licolor::XyzD50>, licolor::Lab> {
    static auto from(licolor::XyzD50 color) -> licolor::Lab;
};

template <> struct Impl<convert::From<licolor::Lab>, licolor::XyzD50> {
    static auto from(licolor::Lab color) -> licolor::XyzD50;
};

template <> struct Impl<convert::From<licolor::Lab>, licolor::Lch> {
    static auto from(licolor::Lab color) -> licolor::Lch;
};

template <> struct Impl<convert::From<licolor::Lch>, licolor::Lab> {
    static auto from(licolor::Lch color) -> licolor::Lab;
};

template <> struct Impl<convert::From<licolor::Oklab>, licolor::Oklch> {
    static auto from(licolor::Oklab color) -> licolor::Oklch;
};

template <> struct Impl<convert::From<licolor::Oklch>, licolor::Oklab> {
    static auto from(licolor::Oklch color) -> licolor::Oklab;
};
} // namespace rstd
