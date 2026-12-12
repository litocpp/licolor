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
auto columns(XyzD50 r, XyzD50 g, XyzD50 b) -> Matrix3 {
    return {MatrixRow{r.x, g.x, b.x}, MatrixRow{r.y, g.y, b.y}, MatrixRow{r.z, g.z, b.z}};
}

constexpr XyzD50 pcs_white{.9642_f64, 1_f64, .8249_f64};

auto srgb_to_pcs(LinearSrgb color) -> XyzD50 {
    // Bradford adaptation from D65 to the ICC PCS white, which differs slightly from CSS D50.
    constexpr Matrix3 adaptation{MatrixRow{1.0478860032225503_f64, .022918765174779414_f64, -.05021609531173301_f64},
                                 MatrixRow{.029581782498003393_f64, .9904835184905485_f64, -.017078707704482693_f64},
                                 MatrixRow{-.009251880839208837_f64, .015072607487031318_f64, .7516781336176035_f64}};
    const auto xyz = convert<XyzD65>(color);
    return multiply<XyzD50>(adaptation, xyz.x, xyz.y, xyz.z);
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
    if (determinant.abs() < 1e-12_f64)
        return Err(icc::Error::InvalidData);
    Matrix3 result{};
    for (usize i{}; i < 3_usize; ++i)
        for (usize j{}; j < 3_usize; ++j)
            result[i][j] = cofactors[j][i] / determinant;
    return Ok(result);
}
}

auto ColorEncoding::rgb(TransferCurve curve) -> ColorEncoding {
    ColorEncoding result(false);
    result.to_xyz_ = columns(srgb_to_pcs(LinearSrgb{1_f64, 0_f64, 0_f64}), srgb_to_pcs(LinearSrgb{0_f64, 1_f64, 0_f64}),
                             srgb_to_pcs(LinearSrgb{0_f64, 0_f64, 1_f64}));
    result.curves_[0_usize] = ToneCurve(curve);
    return result;
}

auto ColorEncoding::gray(TransferCurve curve) -> ColorEncoding {
    ColorEncoding result(true);
    result.to_xyz_ = columns(pcs_white, {}, {});
    result.curves_[0_usize] = ToneCurve(curve);
    return result;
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
    Matrix3 from_xyz{};
    if (destination.is_gray())
        from_xyz[0_usize][1_usize] = 1_f64;
    else
        from_xyz = rstd_try(inverse(destination.to_xyz_));
    ColorTransform result(rstd::move(source), rstd::move(destination));
    for (usize i{}; i < 3_usize; ++i)
        for (usize j{}; j < 3_usize; ++j)
            for (usize k{}; k < 3_usize; ++k)
                result.matrix_[i][j] += from_xyz[i][k] * result.source_.to_xyz_[k][j];
    return Ok(rstd::move(result));
}

auto ColorTransform::apply(array<f64, 3> color) const -> array<f64, 3> {
    MatrixRow linear{};
    const auto input = source_is_gray() ? 1_usize : 3_usize;
    const auto output = destination_is_gray() ? 1_usize : 3_usize;
    for (usize i{}; i < input; ++i)
        linear[i] = source_.curve(i).decode(color[i]);
    auto result = multiply<MatrixRow>(matrix_, linear[0_usize], linear[1_usize], linear[2_usize]);
    for (usize i{}; i < output; ++i)
        result[i] = destination_.curve(i).encode(result[i]);
    return result;
}
} // namespace licolor
