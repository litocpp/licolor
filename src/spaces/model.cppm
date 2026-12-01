export module licolor:spaces.model;

import rstd.core;

using namespace rstd::prelude;

export namespace licolor {
// XYZ components are relative to a reference white with Y = 1.
struct XyzD65 {
    f64 x{}, y{}, z{};
};

struct XyzD50 {
    f64 x{}, y{}, z{};
};

struct ColorSpace {
    template <typename Self, typename = void> struct Api {
        using Trait = ColorSpace;

        static auto to_xyz_d65(Self color) -> XyzD65 { return rstd::trait_static_call<0, Api>(color); }
        static auto from_xyz_d65(XyzD65 color) -> Self { return rstd::trait_static_call<1, Api>(color); }
    };

    template <typename T> using Funcs = rstd::TraitFuncs<&T::to_xyz_d65, &T::from_xyz_d65>;
};

template <typename To, typename From>
    requires(rstd::Impled<From, ColorSpace> && rstd::Impled<To, ColorSpace>)
auto convert(From color) -> To {
    using Direct = rstd::convert::From<From>;
    if constexpr (rstd::mtp::same_as<To, From>)
        return color;
    else if constexpr (rstd::Impled<To, Direct>)
        return Direct::template Api<To>::from(color);
    else
        return ColorSpace::Api<To>::from_xyz_d65(ColorSpace::Api<From>::to_xyz_d65(color));
}
} // namespace licolor

export namespace rstd {
template <> struct Impl<licolor::ColorSpace, licolor::XyzD65> {
    static constexpr auto to_xyz_d65(licolor::XyzD65 color) -> licolor::XyzD65 { return color; }
    static constexpr auto from_xyz_d65(licolor::XyzD65 color) -> licolor::XyzD65 { return color; }
};

template <> struct Impl<licolor::ColorSpace, licolor::XyzD50> {
    static auto to_xyz_d65(licolor::XyzD50 color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::XyzD50;
};
} // namespace rstd
