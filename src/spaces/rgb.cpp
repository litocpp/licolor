module licolor;

import rstd.core;
import :spaces.rgb;
import :spaces.model;
import :spaces.matrix;

using namespace licolor;
using namespace rstd::prelude;
using namespace rstd::literals;

namespace {
// CSS Color 4 conversion matrices.
constexpr Matrix3 srgb_to_xyz{
    MatrixRow{506752_f64 / 1228815_f64, 87881_f64 / 245763_f64, 12673_f64 / 70218_f64},
    MatrixRow{87098_f64 / 409605_f64, 175762_f64 / 245763_f64, 12673_f64 / 175545_f64},
    MatrixRow{7918_f64 / 409605_f64, 87881_f64 / 737289_f64, 1001167_f64 / 1053270_f64},
};
constexpr Matrix3 xyz_to_srgb{
    MatrixRow{12831_f64 / 3959_f64, -329_f64 / 214_f64, -1974_f64 / 3959_f64},
    MatrixRow{-851781_f64 / 878810_f64, 1648619_f64 / 878810_f64, 36519_f64 / 878810_f64},
    MatrixRow{705_f64 / 12673_f64, -2585_f64 / 12673_f64, 705_f64 / 667_f64},
};
constexpr Matrix3 p3_to_xyz{
    MatrixRow{608311_f64 / 1250200_f64, 189793_f64 / 714400_f64, 198249_f64 / 1000160_f64},
    MatrixRow{35783_f64 / 156275_f64, 247089_f64 / 357200_f64, 198249_f64 / 2500400_f64},
    MatrixRow{0_f64, 32229_f64 / 714400_f64, 5220557_f64 / 5000800_f64},
};
constexpr Matrix3 xyz_to_p3{
    MatrixRow{446124_f64 / 178915_f64, -333277_f64 / 357830_f64, -72051_f64 / 178915_f64},
    MatrixRow{-14852_f64 / 17905_f64, 63121_f64 / 35810_f64, 423_f64 / 17905_f64},
    MatrixRow{11844_f64 / 330415_f64, -50337_f64 / 660830_f64, 316169_f64 / 330415_f64},
};
constexpr Matrix3 a98_to_xyz{
    MatrixRow{573536_f64 / 994567_f64, 263643_f64 / 1420810_f64, 187206_f64 / 994567_f64},
    MatrixRow{591459_f64 / 1989134_f64, 6239551_f64 / 9945670_f64, 374412_f64 / 4972835_f64},
    MatrixRow{53769_f64 / 1989134_f64, 351524_f64 / 4972835_f64, 4929758_f64 / 4972835_f64},
};
constexpr Matrix3 xyz_to_a98{
    MatrixRow{1829569_f64 / 896150_f64, -506331_f64 / 896150_f64, -308931_f64 / 896150_f64},
    MatrixRow{-851781_f64 / 878810_f64, 1648619_f64 / 878810_f64, 36519_f64 / 878810_f64},
    MatrixRow{16779_f64 / 1248040_f64, -147721_f64 / 1248040_f64, 1266979_f64 / 1248040_f64},
};
constexpr Matrix3 prophoto_to_xyz_d50{
    MatrixRow{0.79776664490064230_f64, 0.13518129740053308_f64, 0.03134773412839220_f64},
    MatrixRow{0.28807482881940130_f64, 0.71183523424187300_f64, 0.00008993693872564_f64},
    MatrixRow{0_f64, 0_f64, 0.82510460251046020_f64},
};
constexpr Matrix3 xyz_d50_to_prophoto{
    MatrixRow{1.34578688164715830_f64, -0.25557208737979464_f64, -0.05110186497554526_f64},
    MatrixRow{-0.54463070512490190_f64, 1.50824774284514680_f64, 0.02052744743642139_f64},
    MatrixRow{0_f64, 0_f64, 1.21196754563894520_f64},
};
constexpr Matrix3 rec2020_to_xyz{
    MatrixRow{63426534_f64 / 99577255_f64, 20160776_f64 / 139408157_f64, 47086771_f64 / 278816314_f64},
    MatrixRow{26158966_f64 / 99577255_f64, 472592308_f64 / 697040785_f64, 8267143_f64 / 139408157_f64},
    MatrixRow{0_f64, 19567812_f64 / 697040785_f64, 295819943_f64 / 278816314_f64},
};
constexpr Matrix3 xyz_to_rec2020{
    MatrixRow{30757411_f64 / 17917100_f64, -6372589_f64 / 17917100_f64, -4539589_f64 / 17917100_f64},
    MatrixRow{-19765991_f64 / 29648200_f64, 47925759_f64 / 29648200_f64, 467509_f64 / 29648200_f64},
    MatrixRow{792561_f64 / 44930125_f64, -1921689_f64 / 44930125_f64, 42328811_f64 / 44930125_f64},
};

auto signed_power(f64 channel, f64 exponent) -> f64 { return channel.abs().powf(exponent).copysign(channel); }

constexpr auto srgb_decode_channel = [](f64 encoded) -> f64 {
    const auto magnitude = encoded.abs();
    if (magnitude <= 0.04045_f64)
        return encoded / 12.92_f64;
    return ((magnitude + 0.055_f64) / 1.055_f64).powf(2.4_f64).copysign(encoded);
};

constexpr auto srgb_encode_channel = [](f64 linear) -> f64 {
    const auto magnitude = linear.abs();
    if (magnitude <= 0.0031308_f64)
        return 12.92_f64 * linear;
    const auto power = magnitude.powf(1_f64 / 2.4_f64);
    return (1.055_f64 * power - 0.055_f64).copysign(linear);
};

constexpr auto prophoto_decode_channel = [](f64 encoded) -> f64 {
    return encoded.abs() <= 16_f64 / 512_f64 ? encoded / 16_f64 : signed_power(encoded, 1.8_f64);
};

constexpr auto prophoto_encode_channel = [](f64 linear) -> f64 {
    return linear.abs() < 1_f64 / 512_f64 ? linear * 16_f64 : signed_power(linear, 1_f64 / 1.8_f64);
};

template <typename To, typename From, typename Curve> auto map_channels(From color, Curve curve) -> To {
    return {curve(color.r), curve(color.g), curve(color.b)};
}
} // namespace

namespace licolor {
auto to_linear(Srgb color) -> LinearSrgb { return map_channels<LinearSrgb>(color, srgb_decode_channel); }

auto to_linear(DisplayP3 color) -> LinearDisplayP3 { return map_channels<LinearDisplayP3>(color, srgb_decode_channel); }

auto to_linear(A98Rgb color) -> LinearA98Rgb {
    return map_channels<LinearA98Rgb>(color, [](f64 channel) { return signed_power(channel, 563_f64 / 256_f64); });
}

auto to_linear(ProPhotoRgb color) -> LinearProPhotoRgb {
    return map_channels<LinearProPhotoRgb>(color, prophoto_decode_channel);
}

auto to_linear(Rec2020 color) -> LinearRec2020 {
    // CSS Rec.2020 uses the display transfer function from BT.1886.
    return map_channels<LinearRec2020>(color, [](f64 channel) { return signed_power(channel, 2.4_f64); });
}

auto to_encoded(LinearSrgb color) -> Srgb { return map_channels<Srgb>(color, srgb_encode_channel); }

auto to_encoded(LinearDisplayP3 color) -> DisplayP3 { return map_channels<DisplayP3>(color, srgb_encode_channel); }

auto to_encoded(LinearA98Rgb color) -> A98Rgb {
    return map_channels<A98Rgb>(color, [](f64 channel) { return signed_power(channel, 256_f64 / 563_f64); });
}

auto to_encoded(LinearProPhotoRgb color) -> ProPhotoRgb {
    return map_channels<ProPhotoRgb>(color, prophoto_encode_channel);
}

auto to_encoded(LinearRec2020 color) -> Rec2020 {
    return map_channels<Rec2020>(color, [](f64 channel) { return signed_power(channel, 1_f64 / 2.4_f64); });
}
} // namespace licolor

namespace rstd {
auto Impl<ColorSpace, LinearSrgb>::to_xyz_d65(LinearSrgb color) -> XyzD65 {
    return multiply<XyzD65>(srgb_to_xyz, color.r, color.g, color.b);
}

auto Impl<ColorSpace, LinearSrgb>::from_xyz_d65(XyzD65 color) -> LinearSrgb {
    return multiply<LinearSrgb>(xyz_to_srgb, color.x, color.y, color.z);
}

auto Impl<ColorSpace, LinearDisplayP3>::to_xyz_d65(LinearDisplayP3 color) -> XyzD65 {
    return multiply<XyzD65>(p3_to_xyz, color.r, color.g, color.b);
}

auto Impl<ColorSpace, LinearDisplayP3>::from_xyz_d65(XyzD65 color) -> LinearDisplayP3 {
    return multiply<LinearDisplayP3>(xyz_to_p3, color.x, color.y, color.z);
}

auto Impl<ColorSpace, LinearA98Rgb>::to_xyz_d65(LinearA98Rgb color) -> XyzD65 {
    return multiply<XyzD65>(a98_to_xyz, color.r, color.g, color.b);
}

auto Impl<ColorSpace, LinearA98Rgb>::from_xyz_d65(XyzD65 color) -> LinearA98Rgb {
    return multiply<LinearA98Rgb>(xyz_to_a98, color.x, color.y, color.z);
}

auto Impl<convert::From<LinearProPhotoRgb>, XyzD50>::from(LinearProPhotoRgb color) -> XyzD50 {
    return multiply<XyzD50>(prophoto_to_xyz_d50, color.r, color.g, color.b);
}

auto Impl<convert::From<XyzD50>, LinearProPhotoRgb>::from(XyzD50 color) -> LinearProPhotoRgb {
    return multiply<LinearProPhotoRgb>(xyz_d50_to_prophoto, color.x, color.y, color.z);
}

auto Impl<ColorSpace, LinearProPhotoRgb>::to_xyz_d65(LinearProPhotoRgb color) -> XyzD65 {
    return licolor::convert<XyzD65>(licolor::convert<XyzD50>(color));
}

auto Impl<ColorSpace, LinearProPhotoRgb>::from_xyz_d65(XyzD65 color) -> LinearProPhotoRgb {
    return licolor::convert<LinearProPhotoRgb>(licolor::convert<XyzD50>(color));
}

auto Impl<ColorSpace, LinearRec2020>::to_xyz_d65(LinearRec2020 color) -> XyzD65 {
    return multiply<XyzD65>(rec2020_to_xyz, color.r, color.g, color.b);
}

auto Impl<ColorSpace, LinearRec2020>::from_xyz_d65(XyzD65 color) -> LinearRec2020 {
    return multiply<LinearRec2020>(xyz_to_rec2020, color.x, color.y, color.z);
}
} // namespace rstd
