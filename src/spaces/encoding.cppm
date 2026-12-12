export module licolor:spaces.encoding;

import rstd.core;
import rstd.alloc;
import :spaces.transfer;
import :icc;

using namespace rstd::prelude;
using namespace rstd::literals;
using ::alloc::sync::SharedAllocator;

export namespace licolor {
enum class RenderingIntent { Perceptual, RelativeColorimetric, Saturation, AbsoluteColorimetric };

struct Chromaticity {
    f64 x{}, y{};

    static constexpr auto d65() -> Chromaticity { return {.3127_f64, .329_f64}; }
    static constexpr auto dci() -> Chromaticity { return {.314_f64, .351_f64}; }
    static constexpr auto equal_energy() -> Chromaticity { return {1_f64 / 3_f64, 1_f64 / 3_f64}; }
    constexpr auto operator==(const Chromaticity &) const -> bool = default;
};

struct RgbPrimaries {
    Chromaticity red, green, blue;

    static constexpr auto srgb() -> RgbPrimaries {
        return {{.64_f64, .33_f64}, {.30_f64, .60_f64}, {.15_f64, .06_f64}};
    }
    static constexpr auto p3() -> RgbPrimaries { return {{.68_f64, .32_f64}, {.265_f64, .69_f64}, {.15_f64, .06_f64}}; }
    static constexpr auto rec2020() -> RgbPrimaries {
        return {{.708_f64, .292_f64}, {.170_f64, .797_f64}, {.131_f64, .046_f64}};
    }
    constexpr auto operator==(const RgbPrimaries &) const -> bool = default;
};

class ColorEncoding {
    friend class ColorTransform;
    usize channels_;
    bool lab_ = false;
    Option<icc::Profile> profile_;
    Option<icc::Lut> lut_;
    array<f64, 3> media_white_{};
    array<array<f64, 3>, 3> to_xyz_{};
    array<ToneCurve, 3> curves_{};
    array<usize, 3> curve_map_{};
    array<f64, 3> luminance_{};
    f64 hlg_gamma_{1_f64};

    auto curve(usize channel) const -> const ToneCurve & { return curves_[curve_map_[channel]]; }

    explicit ColorEncoding(usize channels);
    ColorEncoding(bool gray, TransferCurve curve, array<f64, 3> luminance);
    auto read_matrix(const icc::ProfileView &profile, SharedAllocator allocator) -> Result<empty, icc::Error>;
    auto prepare(bool to_pcs, usize intent) -> Result<empty, icc::Error>;

  public:
    // RGB uses sRGB primaries. Gray represents relative luminance.
    static auto rgb(TransferCurve curve) -> ColorEncoding;
    static auto srgb() -> ColorEncoding { return rgb(TransferCurve::srgb()); }
    static auto linear_srgb() -> ColorEncoding { return rgb(TransferCurve::linear()); }
    static auto gray(TransferCurve curve) -> ColorEncoding;
    static auto rgb(TransferCurve curve, RgbPrimaries primaries, Chromaticity white = Chromaticity::d65())
        -> Result<ColorEncoding, icc::Error>;
    static auto gray(TransferCurve curve, Chromaticity white) -> Result<ColorEncoding, icc::Error>;
    // LUT profiles are copied until make selects and validates the requested direction and intent.
    static auto from_icc(const icc::ProfileView &profile, SharedAllocator allocator = {},
                         usize max_lut_profile_bytes = usize(64 * 1024 * 1024)) -> Result<ColorEncoding, icc::Error>;
    auto channels() const noexcept -> usize { return channels_; }
    auto is_gray() const noexcept -> bool { return channels_ == 1_usize; }
    auto is_cmyk() const noexcept -> bool { return channels_ == 4_usize; }
};

class ColorTransform {
    ColorEncoding source_, destination_;
    array<array<f64, 3>, 3> matrix_{};

    ColorTransform(ColorEncoding source, ColorEncoding destination)
        : source_(rstd::move(source)), destination_(rstd::move(destination)) {}

  public:
    static auto make(ColorEncoding source, ColorEncoding destination,
                     RenderingIntent intent = RenderingIntent::RelativeColorimetric)
        -> Result<ColorTransform, icc::Error>;
    auto source_is_gray() const noexcept -> bool { return source_.is_gray(); }
    auto destination_is_gray() const noexcept -> bool { return destination_.is_gray(); }
    auto source_is_cmyk() const noexcept -> bool { return source_.is_cmyk(); }
    auto destination_is_cmyk() const noexcept -> bool { return destination_.is_cmyk(); }
    auto source_channels() const noexcept -> usize { return source_.channels(); }
    auto destination_channels() const noexcept -> usize { return destination_.channels(); }

    // Gray uses the first element. Panics if either end is CMYK.
    auto apply(array<f64, 3> color) const -> array<f64, 3>;
    // Leading device channels only, without alpha. CMYK uses 0 for no ink and 1 for full ink.
    auto apply_channels(array<f64, 4> color) const -> array<f64, 4>;
};
} // namespace licolor
