export module licolor:icc.lut;

import rstd.core;
import rstd.alloc;
import :icc.profile;
import :icc.curve;

using namespace rstd::prelude;
using ::alloc::sync::SharedAllocator;

export namespace licolor::icc {
enum class LutType { Lut8, Lut16, AToB, BToA };

class Lut {
    struct CurveSet {
        array<usize, 4> indices{};
        usize count{};
    };

    struct Storage {
        LutType type;
        usize inputs{}, outputs{}, precision{};
        array<array<f64, 3>, 3> matrix{};
        array<f64, 3> offsets{};
        bool has_matrix{};
        usize input_entries{}, output_entries{}, grid_start{}, output_start{};
        array<usize, 4> grid{}, strides{};
        ::alloc::vec::Vec<u8, SharedAllocator> tables;
        CurveSet a, b, m;
        array<ToneCurve, 11> curves{};

        auto read_matrix(slice<u8> bytes, bool affine) -> void;
        auto read_grid(usize available) -> Result<usize, Error>;
        auto read_legacy(slice<u8> tag) -> Result<slice<u8>, Error>;
        auto read_multistage(slice<u8> tag, const SharedAllocator &allocator) -> Result<slice<u8>, Error>;

        auto sample(usize index) const -> f64;
        auto interpolate(array<f64, 4> values, bool trilinear) const -> array<f64, 4>;
    };

    ::alloc::sync::Arc<Storage> data_;
    explicit Lut(::alloc::sync::Arc<Storage> data) : data_(rstd::move(data)) {}

  public:
    static auto parse(slice<u8> tag, SharedAllocator allocator = {}) -> Result<Lut, Error>;
    auto input_channels() const noexcept -> usize { return data_ ? data_.deref()->inputs : usize{}; }
    auto output_channels() const noexcept -> usize { return data_ ? data_.deref()->outputs : usize{}; }
    auto type() const noexcept -> LutType { return data_ ? data_.deref()->type : LutType{}; }
    auto has_matrix() const noexcept -> bool { return data_ && data_.deref()->has_matrix; }

    // Input and output are normalized ICC code values. The caller handles PCS encoding.
    auto apply(array<f64, 4> values, bool trilinear = false) const -> array<f64, 4>;
};
} // namespace licolor::icc
