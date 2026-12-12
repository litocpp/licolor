module licolor;

import rstd.core;
import :spaces.transfer;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor {
namespace {
constexpr auto pq_m1 = 2610_f64 / 16384_f64;
constexpr auto pq_m2 = 2523_f64 / 32_f64;
constexpr auto pq_c1 = 3424_f64 / 4096_f64;
constexpr auto pq_c2 = 2413_f64 / 128_f64;
constexpr auto pq_c3 = 2392_f64 / 128_f64;
constexpr auto hlg_a = .17883277_f64;
constexpr auto hlg_b = 1_f64 - 4_f64 * hlg_a;
constexpr auto hlg_c = .559910729529562_f64;
}

auto TransferCurve::pq(f64 intensity_target) -> Option<TransferCurve> {
    const auto scale = intensity_target / 10000_f64;
    if (!(scale > 0_f64) || !scale.is_finite() || !(1_f64 / scale).is_finite())
        return {};
    return Some(TransferCurve(Kind::Pq, scale));
}

auto TransferCurve::hlg(f64 intensity_target) -> Option<TransferCurve> {
    const auto scale = intensity_target / 1000_f64;
    if (!(scale > 0_f64) || !scale.is_finite())
        return {};
    const auto gamma = 1.2_f64 * (1.111_f64).powf(scale.log2());
    return Some(TransferCurve(Kind::Hlg, gamma));
}

auto TransferCurve::encode(f64 sample) const -> f64 {
    const auto v = sample.abs();
    switch (kind_) {
    case Kind::Linear:
        return sample;
    case Kind::Srgb:
        if (v <= .0031308_f64)
            return 12.92_f64 * sample;
        return (1.055_f64 * v.powf(1_f64 / 2.4_f64) - .055_f64).copysign(sample);
    case Kind::Bt709:
    case Kind::Bt709LinearExtension:
        if ((kind_ == Kind::Bt709 ? v : sample) < .018_f64)
            return 4.5_f64 * sample;
        return (1.099_f64 * v.powf(.45_f64) - .099_f64).copysign(sample);
    case Kind::Power:
        return v.powf(parameter_).copysign(sample);
    case Kind::Pq: {
        if (v == 0_f64)
            return sample;
        const auto p = (v * parameter_).powf(pq_m1);
        return ((pq_c1 + pq_c2 * p) / (1_f64 + pq_c3 * p)).powf(pq_m2).copysign(sample);
    }
    case Kind::Hlg:
        if (v <= 1_f64 / 12_f64)
            return (3_f64 * v).sqrt().copysign(sample);
        return (hlg_a * (12_f64 * v - hlg_b).ln() + hlg_c).copysign(sample);
    }
}

auto TransferCurve::decode(f64 sample) const -> f64 {
    const auto v = sample.abs();
    switch (kind_) {
    case Kind::Linear:
        return sample;
    case Kind::Srgb:
        if (v <= .04045_f64)
            return sample / 12.92_f64;
        return ((v + .055_f64) / 1.055_f64).powf(2.4_f64).copysign(sample);
    case Kind::Bt709:
    case Kind::Bt709LinearExtension:
        if ((kind_ == Kind::Bt709 ? v : sample) < .081_f64)
            return sample / 4.5_f64;
        return ((v + .099_f64) / 1.099_f64).powf(1_f64 / .45_f64).copysign(sample);
    case Kind::Power:
        return v.powf(1_f64 / parameter_).copysign(sample);
    case Kind::Pq: {
        const auto p = v.powf(1_f64 / pq_m2);
        const auto numerator = (p - pq_c1).max(0_f64);
        const auto denominator = pq_c2 - pq_c3 * p;
        return ((numerator / denominator).powf(1_f64 / pq_m1) / parameter_).copysign(sample);
    }
    case Kind::Hlg:
        if (v <= .5_f64)
            return (v * v / 3_f64).copysign(sample);
        return ((((v - hlg_c) / hlg_a).exp() + hlg_b) / 12_f64).copysign(sample);
    }
}
}
