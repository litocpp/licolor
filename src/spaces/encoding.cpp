module;
#include <rstd/macro.hpp>

module licolor;

import rstd.core;
import rstd.alloc;
import :icc;
import :spaces.encoding;
import :spaces.model;
import :spaces.rgb;
import :spaces.matrix;
import :spaces.transfer;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

namespace licolor {
namespace {
template <typename Xyz> auto columns(Xyz r, Xyz g, Xyz b) -> Matrix3 {
    return {MatrixRow{r.x, g.x, b.x}, MatrixRow{r.y, g.y, b.y}, MatrixRow{r.z, g.z, b.z}};
}

constexpr XyzD50 pcs_white{.9642_f64, 1_f64, .8249_f64};

// Bradford adaptation from D65 to the ICC PCS white, which differs slightly from CSS D50.
constexpr Matrix3 d65_to_pcs{MatrixRow{1.0478860032225503_f64, .022918765174779414_f64, -.05021609531173301_f64},
                             MatrixRow{.029581782498003393_f64, .9904835184905485_f64, -.017078707704482693_f64},
                             MatrixRow{-.009251880839208837_f64, .015072607487031318_f64, .7516781336176035_f64}};

template <typename Rgb> auto standard_primaries() -> Matrix3 {
    return columns(convert<XyzD65>(Rgb{1_f64, 0_f64, 0_f64}), convert<XyzD65>(Rgb{0_f64, 1_f64, 0_f64}),
                   convert<XyzD65>(Rgb{0_f64, 0_f64, 1_f64}));
}

auto cross(const MatrixRow &a, const MatrixRow &b) -> MatrixRow {
    return {a[1_usize] * b[2_usize] - a[2_usize] * b[1_usize], a[2_usize] * b[0_usize] - a[0_usize] * b[2_usize],
            a[0_usize] * b[1_usize] - a[1_usize] * b[0_usize]};
}

auto inverse(const Matrix3 &m) -> Result<Matrix3, icc::Error> {
    const Matrix3 cofactors{cross(m[1_usize], m[2_usize]), cross(m[2_usize], m[0_usize]),
                            cross(m[0_usize], m[1_usize])};
    f64 determinant{};
    for (usize i{}; i < 3_usize; ++i)
        determinant += m[0_usize][i] * cofactors[0_usize][i];
    if (!determinant.is_finite() || determinant.abs() < 1e-12_f64)
        return Err(icc::Error::InvalidData);
    Matrix3 result{};
    for (usize i{}; i < 3_usize; ++i)
        for (usize j{}; j < 3_usize; ++j) {
            result[i][j] = cofactors[j][i] / determinant;
            if (!result[i][j].is_finite())
                return Err(icc::Error::InvalidData);
        }
    return Ok(result);
}

auto white_xyz(Chromaticity white) -> Result<MatrixRow, icc::Error> {
    if (!(white.x >= 0_f64 && white.x <= 1_f64 && white.y > 0_f64 && white.y <= 1_f64))
        return Err(icc::Error::InvalidData);
    MatrixRow xyz{white.x / white.y, 1_f64, (1_f64 - white.x - white.y) / white.y};
    if (!xyz[0_usize].is_finite() || !xyz[2_usize].is_finite())
        return Err(icc::Error::InvalidData);
    return Ok(xyz);
}

auto adapt_to_pcs(const MatrixRow &white) -> Result<Matrix3, icc::Error> {
    constexpr Matrix3 bradford{MatrixRow{.8951_f64, .2664_f64, -.1614_f64},
                               MatrixRow{-.7502_f64, 1.7135_f64, .0367_f64},
                               MatrixRow{.0389_f64, -.0685_f64, 1.0296_f64}};
    const auto src = multiply(bradford, white);
    const auto dst = multiply<MatrixRow>(bradford, pcs_white.x, pcs_white.y, pcs_white.z);
    auto adapted = bradford;
    for (usize i{}; i < 3_usize; ++i) {
        if (!src[i].is_finite() || src[i].abs() < 1e-12_f64)
            return Err(icc::Error::InvalidData);
        for (auto &v : adapted[i])
            v *= dst[i] / src[i];
    }
    return Ok(multiply(rstd_try(inverse(bradford)), adapted));
}

auto primary_matrix(RgbPrimaries p, const MatrixRow &white) -> Result<Matrix3, icc::Error> {
    // Use unscaled columns so imaginary primaries, including y <= 0, remain representable.
    Matrix3 basis{MatrixRow{p.red.x, p.green.x, p.blue.x}, MatrixRow{p.red.y, p.green.y, p.blue.y}, MatrixRow{}};
    for (usize i{}; i < 3_usize; ++i)
        basis[2_usize][i] = 1_f64 - basis[0_usize][i] - basis[1_usize][i];
    const auto scales = multiply(rstd_try(inverse(basis)), white);
    for (auto &row : basis)
        for (usize i{}; i < 3_usize; ++i)
            row[i] *= scales[i];
    return Ok(basis);
}

void apply_ootf(MatrixRow &color, const MatrixRow &weights, f64 gamma) {
    if (gamma == 1_f64)
        return;
    f64 luminance{};
    for (usize i{}; i < 3_usize; ++i)
        luminance += color[i] * weights[i];
    if (luminance == 0_f64)
        return;
    const auto ratio = luminance.abs().powf(gamma - 1_f64).min(1e9_f64);
    for (auto &c : color)
        c *= ratio;
}
}

ColorEncoding::ColorEncoding(bool gray, TransferCurve curve, MatrixRow luminance) : gray_(gray), luminance_(luminance) {
    curves_[0_usize] = ToneCurve(curve);
    // Suppress near-unity gamma in both directions at the same display luminance.
    if (curve.kind_ == TransferCurve::Kind::Hlg && (curve.parameter_ - 1_f64).abs() > .01_f64)
        hlg_gamma_ = curve.parameter_;
}

auto ColorEncoding::rgb(TransferCurve curve) -> ColorEncoding {
    const auto xyz = standard_primaries<LinearSrgb>();
    ColorEncoding result(false, curve, xyz[1_usize]);
    result.to_xyz_ = multiply(d65_to_pcs, xyz);
    return result;
}

auto ColorEncoding::gray(TransferCurve curve) -> ColorEncoding {
    ColorEncoding result(true, curve, {1_f64, 0_f64, 0_f64});
    result.to_xyz_ = columns(pcs_white, {}, {});
    return result;
}

auto ColorEncoding::rgb(TransferCurve curve, RgbPrimaries primaries, Chromaticity white)
    -> Result<ColorEncoding, icc::Error> {
    if (white == Chromaticity::d65() && primaries == RgbPrimaries::srgb())
        return Ok(rgb(curve));
    const auto w = rstd_try(white_xyz(white));
    const bool d65 = white == Chromaticity::d65();
    Matrix3 xyz{};
    if (d65 && primaries == RgbPrimaries::p3())
        xyz = standard_primaries<LinearDisplayP3>();
    else if (d65 && primaries == RgbPrimaries::rec2020())
        xyz = standard_primaries<LinearRec2020>();
    else
        xyz = rstd_try(primary_matrix(primaries, w));
    ColorEncoding result(false, curve, xyz[1_usize]);
    result.to_xyz_ = multiply(d65 ? d65_to_pcs : rstd_try(adapt_to_pcs(w)), xyz);
    rstd_try(inverse(result.to_xyz_));
    return Ok(rstd::move(result));
}

auto ColorEncoding::gray(TransferCurve curve, Chromaticity white) -> Result<ColorEncoding, icc::Error> {
    rstd_try(white_xyz(white));
    return Ok(gray(curve));
}

auto ColorEncoding::from_icc(const icc::ProfileView &profile, SharedAllocator allocator)
    -> Result<ColorEncoding, icc::Error> {
    using icc::Error;
    using icc::Tag;
    const auto header = profile.header();
    if (header.pcs != icc::xyz_space ||
        (header.color_space != icc::rgb_space && header.color_space != icc::gray_space) ||
        (header.device_class != icc::input_class && header.device_class != icc::display_class &&
         header.device_class != icc::output_class && header.device_class != icc::color_space_class) ||
        profile.has_lut())
        return Err(Error::Unsupported);
    ColorEncoding result(header.color_space == icc::gray_space);
    // ICC colorant tags are already adapted to the D50 PCS.
    if (result.gray_) {
        result.to_xyz_ = columns(pcs_white, {}, {});
    } else {
        const auto red = rstd_try(profile.xyz(Tag::RedMatrixColumn));
        const auto green = rstd_try(profile.xyz(Tag::GreenMatrixColumn));
        const auto blue = rstd_try(profile.xyz(Tag::BlueMatrixColumn));
        result.to_xyz_ = columns(red, green, blue);
        rstd_try(inverse(result.to_xyz_));
    }
    constexpr array<Tag, 3> rgb_tags{Tag::RedTrc, Tag::GreenTrc, Tag::BlueTrc};
    array<slice<u8>, 3> tags{};
    for (usize i{}; i < (result.gray_ ? 1_usize : 3_usize); ++i) {
        auto tag = profile.tag(result.gray_ ? Tag::GrayTrc : rgb_tags[i]);
        if (tag.is_none())
            return Err(Error::InvalidData);
        tags[i] = *tag;
        usize index{};
        while (index < i && tags[index].as_raw_ptr() != tags[i].as_raw_ptr())
            ++index;
        result.curve_map_[i] = index;
        if (index == i)
            result.curves_[i] = rstd_try(ToneCurve::from_icc(tags[i], allocator.clone()));
    }
    return Ok(rstd::move(result));
}

auto ColorTransform::make(ColorEncoding source, ColorEncoding destination, RenderingIntent intent)
    -> Result<ColorTransform, icc::Error> {
    if (intent != RenderingIntent::RelativeColorimetric)
        return Err(icc::Error::Unsupported);
    ColorTransform result(rstd::move(source), rstd::move(destination));
    // Inverse-matrix roundoff near zero becomes visible after PQ encoding.
    if (result.source_.to_xyz_ == result.destination_.to_xyz_) {
        const auto channels = result.source_is_gray() ? 1_usize : 3_usize;
        for (usize i{}; i < channels; ++i)
            result.matrix_[i][i] = 1_f64;
        return Ok(rstd::move(result));
    }
    Matrix3 from_xyz{};
    if (result.destination_is_gray())
        from_xyz[0_usize][1_usize] = 1_f64;
    else
        from_xyz = rstd_try(inverse(result.destination_.to_xyz_));
    result.matrix_ = multiply(from_xyz, result.source_.to_xyz_);
    return Ok(rstd::move(result));
}

auto ColorTransform::apply(array<f64, 3> color) const -> array<f64, 3> {
    MatrixRow linear{};
    const auto input = source_is_gray() ? 1_usize : 3_usize;
    const auto output = destination_is_gray() ? 1_usize : 3_usize;
    for (usize i{}; i < input; ++i)
        linear[i] = source_.curve(i).decode(color[i]);
    apply_ootf(linear, source_.luminance_, source_.hlg_gamma_);
    auto result = multiply(matrix_, linear);
    apply_ootf(result, destination_.luminance_, 1_f64 / destination_.hlg_gamma_);
    for (usize i{}; i < output; ++i)
        result[i] = destination_.curve(i).encode(result[i]);
    return result;
}
} // namespace licolor
