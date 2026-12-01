export module licolor:spaces.rgb;

import rstd.core;
import :spaces.model;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
struct SrgbPrimaries {};
struct DisplayP3Primaries {};
struct A98RgbPrimaries {};
struct ProPhotoRgbPrimaries {};
struct Rec2020Primaries {};

template <typename P> struct Rgb {
    using Primaries = P;

    f64 r{}, g{}, b{};
};

template <typename P> struct LinearRgb {
    using Primaries = P;

    f64 r{}, g{}, b{};
};

using Srgb = Rgb<SrgbPrimaries>;
using LinearSrgb = LinearRgb<SrgbPrimaries>;
using DisplayP3 = Rgb<DisplayP3Primaries>;
using LinearDisplayP3 = LinearRgb<DisplayP3Primaries>;
using A98Rgb = Rgb<A98RgbPrimaries>;
using LinearA98Rgb = LinearRgb<A98RgbPrimaries>;
using ProPhotoRgb = Rgb<ProPhotoRgbPrimaries>;
using LinearProPhotoRgb = LinearRgb<ProPhotoRgbPrimaries>;
using Rec2020 = Rgb<Rec2020Primaries>;
using LinearRec2020 = LinearRgb<Rec2020Primaries>;

auto to_linear(Srgb color) -> LinearSrgb;
auto to_linear(DisplayP3 color) -> LinearDisplayP3;
auto to_linear(A98Rgb color) -> LinearA98Rgb;
auto to_linear(ProPhotoRgb color) -> LinearProPhotoRgb;
auto to_linear(Rec2020 color) -> LinearRec2020;
auto to_encoded(LinearSrgb color) -> Srgb;
auto to_encoded(LinearDisplayP3 color) -> DisplayP3;
auto to_encoded(LinearA98Rgb color) -> A98Rgb;
auto to_encoded(LinearProPhotoRgb color) -> ProPhotoRgb;
auto to_encoded(LinearRec2020 color) -> Rec2020;

// The nominal RGB gamut is [0, 1] per channel. A tolerance can account for roundoff.
template <typename T>
    requires(rstd::mtp::same_as<T, Rgb<typename T::Primaries>> ||
             rstd::mtp::same_as<T, LinearRgb<typename T::Primaries>>)
constexpr auto in_gamut(T color, f64 tolerance = {}) -> bool {
    const auto upper = 1_f64 + tolerance;
    return color.r >= -tolerance && color.r <= upper && color.g >= -tolerance && color.g <= upper &&
           color.b >= -tolerance && color.b <= upper;
}

template <typename T>
    requires(rstd::mtp::same_as<T, Rgb<typename T::Primaries>> ||
             rstd::mtp::same_as<T, LinearRgb<typename T::Primaries>>)
constexpr auto clip(T color) -> T {
    const auto bound = [](f64 channel) { return channel < 0_f64 ? 0_f64 : channel > 1_f64 ? 1_f64 : channel; };
    return {bound(color.r), bound(color.g), bound(color.b)};
}
} // namespace licolor

export namespace rstd {
template <> struct Impl<licolor::ColorSpace, licolor::LinearSrgb> {
    static auto to_xyz_d65(licolor::LinearSrgb color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::LinearSrgb;
};

template <> struct Impl<licolor::ColorSpace, licolor::LinearDisplayP3> {
    static auto to_xyz_d65(licolor::LinearDisplayP3 color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::LinearDisplayP3;
};

template <> struct Impl<licolor::ColorSpace, licolor::LinearA98Rgb> {
    static auto to_xyz_d65(licolor::LinearA98Rgb color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::LinearA98Rgb;
};

template <> struct Impl<licolor::ColorSpace, licolor::LinearProPhotoRgb> {
    static auto to_xyz_d65(licolor::LinearProPhotoRgb color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::LinearProPhotoRgb;
};

template <> struct Impl<licolor::ColorSpace, licolor::LinearRec2020> {
    static auto to_xyz_d65(licolor::LinearRec2020 color) -> licolor::XyzD65;
    static auto from_xyz_d65(licolor::XyzD65 color) -> licolor::LinearRec2020;
};

template <typename Primaries>
    requires requires(licolor::Rgb<Primaries> encoded, licolor::LinearRgb<Primaries> linear) {
        licolor::to_linear(encoded);
        licolor::to_encoded(linear);
    } && Impled<licolor::LinearRgb<Primaries>, licolor::ColorSpace>
struct Impl<licolor::ColorSpace, licolor::Rgb<Primaries>> {
    using Encoded = licolor::Rgb<Primaries>;
    using Linear = licolor::LinearRgb<Primaries>;

    static auto to_xyz_d65(Encoded color) -> licolor::XyzD65 {
        return licolor::ColorSpace::Api<Linear>::to_xyz_d65(licolor::to_linear(color));
    }

    static auto from_xyz_d65(licolor::XyzD65 color) -> Encoded {
        return licolor::to_encoded(licolor::ColorSpace::Api<Linear>::from_xyz_d65(color));
    }
};

template <> struct Impl<convert::From<licolor::LinearProPhotoRgb>, licolor::XyzD50> {
    static auto from(licolor::LinearProPhotoRgb color) -> licolor::XyzD50;
};

template <> struct Impl<convert::From<licolor::XyzD50>, licolor::LinearProPhotoRgb> {
    static auto from(licolor::XyzD50 color) -> licolor::LinearProPhotoRgb;
};

template <typename Primaries>
    requires requires(licolor::Rgb<Primaries> color) { licolor::to_linear(color); }
struct Impl<convert::From<licolor::Rgb<Primaries>>, licolor::LinearRgb<Primaries>> {
    static auto from(licolor::Rgb<Primaries> color) -> licolor::LinearRgb<Primaries> {
        return licolor::to_linear(color);
    }
};

template <typename Primaries>
    requires requires(licolor::LinearRgb<Primaries> color) { licolor::to_encoded(color); }
struct Impl<convert::From<licolor::LinearRgb<Primaries>>, licolor::Rgb<Primaries>> {
    static auto from(licolor::LinearRgb<Primaries> color) -> licolor::Rgb<Primaries> {
        return licolor::to_encoded(color);
    }
};
} // namespace rstd
