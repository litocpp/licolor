module licolor;

import rstd.core;
import :spaces.transfer;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor {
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
        return v.powf(exponent_).copysign(sample);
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
        return v.powf(1_f64 / exponent_).copysign(sample);
    }
}
}
