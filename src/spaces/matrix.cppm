module licolor:spaces.matrix;

import rstd.core;

using namespace rstd::prelude;

namespace licolor {
using Matrix3 = f64[3][3];

template <typename Output> auto multiply(const Matrix3 &matrix, f64 x, f64 y, f64 z) -> Output {
    return {
        matrix[0][0] * x + matrix[0][1] * y + matrix[0][2] * z,
        matrix[1][0] * x + matrix[1][1] * y + matrix[1][2] * z,
        matrix[2][0] * x + matrix[2][1] * y + matrix[2][2] * z,
    };
}
} // namespace licolor
