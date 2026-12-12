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

inline auto multiply(const Matrix3 &matrix, const MatrixRow &v) -> MatrixRow {
    return multiply<MatrixRow>(matrix, v[usize(0)], v[usize(1)], v[usize(2)]);
}

inline auto multiply(const Matrix3 &left, const Matrix3 &right) -> Matrix3 {
    Matrix3 product{};
    for (usize i{}; i < usize(3); ++i)
        for (usize j{}; j < usize(3); ++j)
            for (usize k{}; k < usize(3); ++k)
                product[i][j] += left[i][k] * right[k][j];
    return product;
}
} // namespace licolor
