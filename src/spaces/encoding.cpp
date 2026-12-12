module;
#include <rstd/macro.hpp>

module licolor;

import rstd.core;
import rstd.alloc;
import :icc;
import :spaces.encoding;
import :spaces.model;
import :spaces.lab;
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

ColorEncoding::ColorEncoding(usize channels)
    : channels_(channels), media_white_{pcs_white.x, pcs_white.y, pcs_white.z} {}

ColorEncoding::ColorEncoding(bool gray, TransferCurve curve, MatrixRow luminance)
    : ColorEncoding(gray ? 1_usize : 3_usize) {
    luminance_ = luminance;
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

namespace {
constexpr array<icc::Tag, 3> to_pcs_tags{icc::Tag::A2B0, icc::Tag::A2B1, icc::Tag::A2B2};
constexpr array<icc::Tag, 3> from_pcs_tags{icc::Tag::B2A0, icc::Tag::B2A1, icc::Tag::B2A2};
constexpr Matrix3 identity{MatrixRow{1_f64, 0_f64, 0_f64}, MatrixRow{0_f64, 1_f64, 0_f64},
                           MatrixRow{0_f64, 0_f64, 1_f64}};

auto tag_index(RenderingIntent intent) -> Result<usize, icc::Error> {
    switch (intent) {
    case RenderingIntent::Perceptual:
        return Ok(0_usize);
    case RenderingIntent::RelativeColorimetric:
    case RenderingIntent::AbsoluteColorimetric:
        return Ok(1_usize);
    case RenderingIntent::Saturation:
        return Ok(2_usize);
    }
    return Err(icc::Error::Unsupported);
}

// lut16Type keeps the legacy 0xff00 Lab scale even in a v4 profile.
constexpr auto lab_scale(icc::LutType type) -> f64 {
    return type == icc::LutType::Lut16 ? 65280_f64 / 65535_f64 : 1_f64;
}
// ICC leaves lut8Type XYZ unspecified. Use the same normalized range as lut16Type.
constexpr auto xyz_scale = 65535_f64 / 32768_f64;

auto decode_pcs(array<f64, 4> code, const icc::Lut &lut, bool lab) -> MatrixRow {
    if (!lab)
        return {code[0_usize] * xyz_scale, code[1_usize] * xyz_scale, code[2_usize] * xyz_scale};
    const auto scale = lab_scale(lut.type());
    const auto unit = [&](usize i) { return (code[i] / scale).clamp(0_f64, 1_f64); };
    const auto xyz = xyz_from_lab(
        {100_f64 * unit(0_usize), 255_f64 * unit(1_usize) - 128_f64, 255_f64 * unit(2_usize) - 128_f64}, pcs_white);
    return {xyz.x, xyz.y, xyz.z};
}

auto encode_pcs(MatrixRow xyz, const icc::Lut &lut, bool lab) -> array<f64, 4> {
    if (!lab)
        return {xyz[0_usize] / xyz_scale, xyz[1_usize] / xyz_scale, xyz[2_usize] / xyz_scale, 0_f64};
    const auto color = lab_from_xyz({xyz[0_usize], xyz[1_usize], xyz[2_usize]}, pcs_white);
    const auto scale = lab_scale(lut.type());
    return {(color.l / 100_f64).clamp(0_f64, 1_f64) * scale,
            ((color.a + 128_f64) / 255_f64).clamp(0_f64, 1_f64) * scale,
            ((color.b + 128_f64) / 255_f64).clamp(0_f64, 1_f64) * scale, 0_f64};
}
}

auto ColorEncoding::from_icc(const icc::ProfileView &profile, SharedAllocator allocator, usize max_lut_profile_bytes)
    -> Result<ColorEncoding, icc::Error> {
    using icc::Error;
    using icc::Tag;
    const auto header = profile.header();
    if ((header.pcs != icc::xyz_space && header.pcs != icc::lab_space) ||
        (header.color_space != icc::rgb_space && header.color_space != icc::gray_space &&
         header.color_space != icc::cmyk_space) ||
        (header.device_class != icc::input_class && header.device_class != icc::display_class &&
         header.device_class != icc::output_class && header.device_class != icc::color_space_class))
        return Err(Error::Unsupported);
    ColorEncoding result(header.color_space == icc::gray_space   ? 1_usize
                         : header.color_space == icc::cmyk_space ? 4_usize
                                                                 : 3_usize);
    result.lab_ = header.pcs == icc::lab_space;
    const bool legacy_display = header.version < 0x04000000_u32 && header.device_class == icc::display_class;
    if (!legacy_display && profile.tag(Tag::MediaWhitePoint).is_some()) {
        const auto white = rstd_try(profile.xyz(Tag::MediaWhitePoint));
        if (white.x <= 0_f64 || white.y <= 0_f64 || white.z <= 0_f64)
            return Err(Error::InvalidData);
        result.media_white_ = {white.x, white.y, white.z};
    }
    if (profile.has_lut()) {
        for (usize i{}; i < 3_usize; ++i) {
            if (profile.tag(to_pcs_tags[i]).is_none() && profile.tag(from_pcs_tags[i]).is_none())
                continue;
            if (profile.bytes().len() > max_lut_profile_bytes)
                return Err(Error::LimitExceeded);
            result.profile_ = Some(rstd_try(profile.to_owned(rstd::move(allocator))));
            return Ok(rstd::move(result));
        }
    }
    rstd_try(result.read_matrix(profile, rstd::move(allocator)));
    return Ok(rstd::move(result));
}

auto ColorEncoding::read_matrix(const icc::ProfileView &profile, SharedAllocator allocator)
    -> Result<empty, icc::Error> {
    using icc::Error;
    using icc::Tag;
    if (is_cmyk() || (profile.has_lut() && profile.tag(is_gray() ? Tag::GrayTrc : Tag::RedTrc).is_none()))
        return Err(Error::Unsupported);
    // ICC colorant tags are already adapted to the D50 PCS.
    if (is_gray()) {
        to_xyz_ = columns(pcs_white, {}, {});
    } else {
        const auto red = rstd_try(profile.xyz(Tag::RedMatrixColumn));
        const auto green = rstd_try(profile.xyz(Tag::GreenMatrixColumn));
        const auto blue = rstd_try(profile.xyz(Tag::BlueMatrixColumn));
        to_xyz_ = columns(red, green, blue);
        rstd_try(inverse(to_xyz_));
    }
    constexpr array<Tag, 3> rgb_tags{Tag::RedTrc, Tag::GreenTrc, Tag::BlueTrc};
    array<slice<u8>, 3> tags{};
    for (usize i{}; i < channels_; ++i) {
        auto tag = profile.tag(is_gray() ? Tag::GrayTrc : rgb_tags[i]);
        if (tag.is_none())
            return Err(Error::InvalidData);
        tags[i] = *tag;
        usize index{};
        while (index < i && tags[index].as_raw_ptr() != tags[i].as_raw_ptr())
            ++index;
        curve_map_[i] = index;
        if (index == i)
            curves_[i] = rstd_try(ToneCurve::from_icc(tags[i], allocator.clone()));
    }
    return Ok(empty{});
}

auto ColorEncoding::prepare(bool to_pcs, usize intent) -> Result<empty, icc::Error> {
    if (profile_.is_none())
        return Ok(empty{});
    auto profile = profile_.take().unwrap();
    const auto view = profile.view();
    const auto &tags = to_pcs ? to_pcs_tags : from_pcs_tags;
    auto tag = view.tag(tags[intent]);
    if (tag.is_none() && intent != 0_usize)
        tag = view.tag(tags[0_usize]);
    if (tag.is_none())
        return read_matrix(view, profile.allocator());

    using icc::LutType;
    auto lut = rstd_try(icc::Lut::parse(*tag, profile.allocator()));
    if (lut.input_channels() != (to_pcs ? channels_ : 3_usize) ||
        lut.output_channels() != (to_pcs ? 3_usize : channels_) ||
        lut.type() == (to_pcs ? LutType::BToA : LutType::AToB))
        return Err(icc::Error::InvalidData);
    const bool legacy = lut.type() == LutType::Lut8 || lut.type() == LutType::Lut16;
    if (legacy && lut.has_matrix() && (to_pcs || lab_))
        return Err(icc::Error::InvalidData);
    lut_ = Some(rstd::move(lut));
    to_xyz_ = identity;
    return Ok(empty{});
}

auto ColorTransform::make(ColorEncoding source, ColorEncoding destination, RenderingIntent intent)
    -> Result<ColorTransform, icc::Error> {
    const auto index = rstd_try(tag_index(intent));
    rstd_try(source.prepare(true, index));
    rstd_try(destination.prepare(false, index));
    ColorTransform result(rstd::move(source), rstd::move(destination));
    const auto &from = result.source_;
    const auto &to = result.destination_;
    const bool scale_white = intent == RenderingIntent::AbsoluteColorimetric && from.media_white_ != to.media_white_;
    // Inverse-matrix roundoff near zero becomes visible after PQ encoding.
    if (!scale_white && from.to_xyz_ == to.to_xyz_) {
        result.matrix_ = identity;
        return Ok(rstd::move(result));
    }
    Matrix3 from_xyz{};
    if (to.lut_.is_some())
        from_xyz = identity;
    else if (to.is_gray())
        from_xyz[0_usize][1_usize] = 1_f64;
    else
        from_xyz = rstd_try(inverse(to.to_xyz_));
    auto to_xyz = from.to_xyz_;
    if (scale_white) {
        for (usize i{}; i < 3_usize; ++i)
            for (auto &v : to_xyz[i])
                v *= from.media_white_[i] / to.media_white_[i];
    }
    result.matrix_ = multiply(from_xyz, to_xyz);
    return Ok(rstd::move(result));
}

auto ColorTransform::apply(array<f64, 3> color) const -> array<f64, 3> {
    if (source_is_cmyk() || destination_is_cmyk())
        rstd::panic("CMYK requires apply_channels");
    const auto result = apply_channels({color[0_usize], color[1_usize], color[2_usize], 0_f64});
    return {result[0_usize], result[1_usize], result[2_usize]};
}

auto ColorTransform::apply_channels(array<f64, 4> color) const -> array<f64, 4> {
    MatrixRow linear{};
    if (source_.lut_.is_some()) {
        const auto &lut = *source_.lut_;
        linear = decode_pcs(lut.apply(color), lut, source_.lab_);
    } else {
        for (usize i{}; i < source_channels(); ++i)
            linear[i] = source_.curve(i).decode(color[i]);
        if (source_is_gray() && source_.lab_)
            linear[0_usize] = xyz_from_lab({linear[0_usize] * 100_f64, 0_f64, 0_f64}, pcs_white).y;
        apply_ootf(linear, source_.luminance_, source_.hlg_gamma_);
    }
    auto result = multiply(matrix_, linear);
    if (destination_.lut_.is_some()) {
        const auto &lut = *destination_.lut_;
        return lut.apply(encode_pcs(result, lut, destination_.lab_), destination_.lab_);
    }
    apply_ootf(result, destination_.luminance_, 1_f64 / destination_.hlg_gamma_);
    if (destination_is_gray() && destination_.lab_)
        result[0_usize] = lab_from_xyz({0_f64, result[0_usize], 0_f64}, pcs_white).l / 100_f64;
    array<f64, 4> encoded{};
    for (usize i{}; i < destination_channels(); ++i)
        encoded[i] = destination_.curve(i).encode(result[i]);
    return encoded;
}
} // namespace licolor
