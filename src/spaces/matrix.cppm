module licolor:spaces.matrix;

import rstd.core;

using namespace rstd::prelude;

namespace licolor {
using MatrixRow = array<f64, 3>;
using Matrix3 = array<MatrixRow, 3>;

template <typename Output> auto multiply(const Matrix3 &matrix, f64 x, f64 y, f64 z) -> Output {
    return {
        matrix[usize(0)][usize(0)] * x + matrix[usize(0)][usize(1)] * y + matrix[usize(0)][usize(2)] * z,
        matrix[usize(1)][usize(0)] * x + matrix[usize(1)][usize(1)] * y + matrix[usize(1)][usize(2)] * z,
        matrix[usize(2)][usize(0)] * x + matrix[usize(2)][usize(1)] * y + matrix[usize(2)][usize(2)] * z,
    };
}
} // namespace licolor
