export module licolor:icc.curve;

import rstd.core;
import rstd.alloc;
import :spaces.transfer;
import :icc.profile;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

export namespace licolor::icc {
class Lut;
}

export namespace licolor {
class ToneCurve {
    friend class icc::Lut;
    struct Parameters {
        f64 g{1_f64}, a{1_f64}, b{}, c{}, d{}, e{}, f{};
        f64 inverse_threshold{};

        auto decode(f64 x) const -> f64;
        auto encode(f64 y) const -> f64;
    };

    TransferCurve builtin_ = TransferCurve::linear();
    Option<Parameters> parameters_;
    ::alloc::vec::Vec<u16, SharedAllocator> samples_;

    static auto read_icc(slice<u8> tag, SharedAllocator allocator, usize &size, bool bidirectional)
        -> Result<ToneCurve, icc::Error>;

  public:
    ToneCurve() = default;
    explicit ToneCurve(TransferCurve curve) : builtin_(curve) {}

    // ICC curves own their samples and operate on [0, 1]. Built-in curves retain their extended domain.
    static auto from_icc(slice<u8> tag, SharedAllocator allocator = {}) -> Result<ToneCurve, icc::Error>;
    auto decode(f64 encoded) const -> f64;
    auto encode(f64 linear) const -> f64;
};
}
