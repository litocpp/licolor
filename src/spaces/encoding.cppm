export module licolor:spaces.encoding;

import rstd.core;
import rstd.alloc;
import :spaces.transfer;
import :icc;

using namespace rstd::prelude;
using ::alloc::sync::SharedAllocator;

export namespace licolor {
enum class RenderingIntent { Perceptual, RelativeColorimetric, Saturation, AbsoluteColorimetric };

class ColorEncoding {
    friend class ColorTransform;
    bool gray_;
    array<array<f64, 3>, 3> to_xyz_{};
    array<ToneCurve, 3> curves_{};
    array<usize, 3> curve_map_{};

    auto curve(usize channel) const -> const ToneCurve & { return curves_[curve_map_[channel]]; }

    explicit ColorEncoding(bool gray) : gray_(gray) {}

  public:
    // RGB uses sRGB primaries. Gray represents relative luminance.
    static auto rgb(TransferCurve curve) -> ColorEncoding;
    static auto srgb() -> ColorEncoding { return rgb(TransferCurve::srgb()); }
    static auto linear_srgb() -> ColorEncoding { return rgb(TransferCurve::linear()); }
    static auto gray(TransferCurve curve) -> ColorEncoding;
    static auto from_icc(const icc::ProfileView &profile, SharedAllocator allocator = {})
        -> Result<ColorEncoding, icc::Error>;
    auto is_gray() const noexcept -> bool { return gray_; }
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

    // Channels are RGB or a single gray value in the first element. No integer quantization.
    auto apply(array<f64, 3> color) const -> array<f64, 3>;
};
} // namespace licolor
