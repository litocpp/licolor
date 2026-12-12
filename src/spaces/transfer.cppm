export module licolor:spaces.transfer;

import rstd.core;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
// Single-channel curves use odd symmetry below zero unless specified otherwise.
class TransferCurve {
    enum class Kind { Linear, Srgb, Bt709, Bt709LinearExtension, Power };
    Kind kind_;
    f64 exponent_;

    constexpr explicit TransferCurve(Kind kind, f64 exponent = 1_f64) : kind_(kind), exponent_(exponent) {}

  public:
    static constexpr auto linear() -> TransferCurve { return TransferCurve(Kind::Linear); }
    static constexpr auto srgb() -> TransferCurve { return TransferCurve(Kind::Srgb); }
    static constexpr auto bt709() -> TransferCurve { return TransferCurve(Kind::Bt709); }

    // Continue the linear segment below black in both directions of conversion.
    static constexpr auto bt709_linear_extension() -> TransferCurve {
        return TransferCurve(Kind::Bt709LinearExtension);
    }

    // For nonnegative samples, encoded = linear ^ encoding_exponent.
    static auto power(f64 encoding_exponent) -> Option<TransferCurve> {
        if (!(encoding_exponent > 0_f64) || !encoding_exponent.is_finite() || !(1_f64 / encoding_exponent).is_finite())
            return {};
        return Some(TransferCurve(Kind::Power, encoding_exponent));
    }

    auto encode(f64 sample) const -> f64;
    auto decode(f64 sample) const -> f64;
};
}
