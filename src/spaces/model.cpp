module licolor;

import rstd.core;
import :spaces.model;
import :spaces.matrix;

using namespace licolor;
using namespace rstd::literals;

namespace {
// Bradford chromatic adaptation matrices for CSS Color 4.
constexpr Matrix3 d65_to_d50{
    MatrixRow{1.0479297925449969_f64, .022946870601609652_f64, -.05019226628920524_f64},
    MatrixRow{.02962780877005599_f64, .9904344267538799_f64, -.017073799063418826_f64},
    MatrixRow{-.009243040646204504_f64, .015055191490298152_f64, .7518742814281371_f64},
};
constexpr Matrix3 d50_to_d65{
    MatrixRow{.955473421488075_f64, -.02309845494876471_f64, .06325924320057072_f64},
    MatrixRow{-.0283697093338637_f64, 1.0099953980813041_f64, .021041441191917323_f64},
    MatrixRow{.012314014864481998_f64, -.020507649298898964_f64, 1.330365926242124_f64},
};
} // namespace

namespace rstd {
auto Impl<ColorSpace, XyzD50>::to_xyz_d65(XyzD50 color) -> XyzD65 {
    return multiply<XyzD65>(d50_to_d65, color.x, color.y, color.z);
}

auto Impl<ColorSpace, XyzD50>::from_xyz_d65(XyzD65 color) -> XyzD50 {
    return multiply<XyzD50>(d65_to_d50, color.x, color.y, color.z);
}
} // namespace rstd
