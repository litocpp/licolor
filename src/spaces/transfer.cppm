export module licolor:spaces.transfer;

import rstd.core;

using namespace rstd::prelude;
using namespace rstd::literals;

export namespace licolor {
// Single-channel curves use odd symmetry below zero unless specified otherwise.
class TransferCurve {
    friend class ColorEncoding;
    enum class Kind { Linear, Srgb, Bt709, Bt709LinearExtension, Power, Pq, Hlg };
    Kind kind_;
    f64 parameter_;

    constexpr explicit TransferCurve(Kind kind, f64 parameter = 1_f64) : kind_(kind), parameter_(parameter) {}

  public:
    static constexpr auto linear() -> TransferCurve { return TransferCurve(Kind::Linear); }
    static constexpr auto srgb() -> TransferCurve { return TransferCurve(Kind::Srgb); }
    static constexpr auto bt709() -> TransferCurve { return TransferCurve(Kind::Bt709); }
    static constexpr auto dci() -> TransferCurve { return TransferCurve(Kind::Power, 1_f64 / 2.6_f64); }

    // Linear 1.0 corresponds to intensity_target cd/m².
    static auto pq(f64 intensity_target) -> Option<TransferCurve>;
    // The scalar curve maps scene light. ColorTransform applies the display OOTF using intensity_target in cd/m².
    static auto hlg(f64 intensity_target) -> Option<TransferCurve>;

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
