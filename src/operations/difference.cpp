module licolor;

import rstd.core;
import :operations.difference;
import :spaces.lab;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor {
namespace {
constexpr f64 degrees_to_radians = 0.017453292519943295769236907684886_f64;

auto square(f64 value) -> f64 { return value * value; }

auto chroma_weight(f64 chroma) -> f64 {
    if (chroma == 0_f64)
        return 0_f64;
    const auto power = (25_f64 / chroma).powf(7_f64);
    return 1_f64 / (1_f64 + power).sqrt();
}

auto hue(f64 a, f64 b) -> f64 {
    if (a == 0_f64 && b == 0_f64)
        return 0_f64;
    const auto angle = b.atan2(a) / degrees_to_radians;
    return angle < 0_f64 ? angle + 360_f64 : angle;
}

auto hue_delta(f64 first, f64 second, bool neutral) -> f64 {
    if (neutral)
        return 0_f64;
    const auto difference = second - first;
    if (difference > 180_f64)
        return difference - 360_f64;
    if (difference < -180_f64)
        return difference + 360_f64;
    return difference;
}

auto mean_hue(f64 first, f64 second, bool neutral) -> f64 {
    const auto sum = first + second;
    if (neutral)
        return sum;
    if ((first - second).abs() <= 180_f64)
        return sum / 2_f64;
    return (sum + (sum < 360_f64 ? 360_f64 : -360_f64)) / 2_f64;
}

auto lightness_toe(f64 l) -> f64 {
    constexpr auto k1 = 0.206_f64;
    constexpr auto k2 = 0.03_f64;
    constexpr auto k3 = (1_f64 + k1) / (1_f64 + k2);
    const auto scaled = k3 * l;
    const auto root = (square(scaled - k1) + 4_f64 * k2 * scaled).sqrt();
    return (scaled - k1 + root) / 2_f64;
}

auto oklab_distance(Oklab first, Oklab second, f64 chroma_scale) -> f64 {
    const auto chroma_distance = (first.a - second.a).hypot(first.b - second.b);
    return (first.l - second.l).hypot(chroma_scale * chroma_distance);
}
} // namespace

auto delta_e_2000(Lab reference, Lab sample) -> f64 {
    const auto chroma_mean = (reference.a.hypot(reference.b) + sample.a.hypot(sample.b)) / 2_f64;
    const auto a_scale = 1.5_f64 - 0.5_f64 * chroma_weight(chroma_mean);
    const auto reference_a = reference.a * a_scale;
    const auto sample_a = sample.a * a_scale;
    const auto reference_chroma = reference_a.hypot(reference.b);
    const auto sample_chroma = sample_a.hypot(sample.b);
    const auto reference_hue = hue(reference_a, reference.b);
    const auto sample_hue = hue(sample_a, sample.b);
    const auto neutral = reference_chroma == 0_f64 || sample_chroma == 0_f64;

    const auto adjusted_chroma = (reference_chroma + sample_chroma) / 2_f64;
    const auto adjusted_hue = mean_hue(reference_hue, sample_hue, neutral);
    const auto lightness_offset = square((reference.l + sample.l) / 2_f64 - 50_f64);
    const auto hue_factor = 1_f64 - 0.17_f64 * ((adjusted_hue - 30_f64) * degrees_to_radians).cos() +
                            0.24_f64 * (2_f64 * adjusted_hue * degrees_to_radians).cos() +
                            0.32_f64 * ((3_f64 * adjusted_hue + 6_f64) * degrees_to_radians).cos() -
                            0.20_f64 * ((4_f64 * adjusted_hue - 63_f64) * degrees_to_radians).cos();

    const auto lightness_term =
        (sample.l - reference.l) / (1_f64 + 0.015_f64 * lightness_offset / (20_f64 + lightness_offset).sqrt());
    const auto chroma_term = (sample_chroma - reference_chroma) / (1_f64 + 0.045_f64 * adjusted_chroma);
    const auto radians = hue_delta(reference_hue, sample_hue, neutral) * degrees_to_radians;
    const auto hue_term = 2_f64 * (reference_chroma * sample_chroma).sqrt() * (radians / 2_f64).sin() /
                          (1_f64 + 0.015_f64 * adjusted_chroma * hue_factor);
    const auto rotation = 30_f64 * (-square((adjusted_hue - 275_f64) / 25_f64)).exp();
    const auto interaction = -2_f64 * chroma_weight(adjusted_chroma) * (2_f64 * rotation * degrees_to_radians).sin();

    return (square(lightness_term) + square(chroma_term) + square(hue_term) + interaction * chroma_term * hue_term)
        .sqrt();
}

auto delta_e_ok(Oklab reference, Oklab sample) -> f64 { return oklab_distance(reference, sample, 1_f64); }

auto delta_e_ok2(Oklab reference, Oklab sample) -> f64 { return oklab_distance(reference, sample, 2_f64); }

auto delta_e_okr2(Oklab reference, Oklab sample) -> f64 {
    reference.l = lightness_toe(reference.l);
    sample.l = lightness_toe(sample.l);
    return oklab_distance(reference, sample, 2_f64);
}
} // namespace licolor
