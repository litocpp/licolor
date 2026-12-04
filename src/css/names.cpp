module licolor;

import rstd.core;
import :css.names;
import :css.token;
import :css.value;

using namespace rstd::prelude;
using namespace rstd::literals;

namespace licolor::css {
namespace {
struct NamedColor {
    ref<str> name;
    unsigned rgb;
};
struct SystemColor {
    ref<str> name;
    ref<str> canonical;
};
struct SpaceName {
    ref<str> name;
    Space space;
};

// CSS Color 4 named colors.
constexpr NamedColor named_colors[]{
    {"aliceblue"_str, 0xf0f8ff},
    {"antiquewhite"_str, 0xfaebd7},
    {"aqua"_str, 0x00ffff},
    {"aquamarine"_str, 0x7fffd4},
    {"azure"_str, 0xf0ffff},
    {"beige"_str, 0xf5f5dc},
    {"bisque"_str, 0xffe4c4},
    {"black"_str, 0x000000},
    {"blanchedalmond"_str, 0xffebcd},
    {"blue"_str, 0x0000ff},
    {"blueviolet"_str, 0x8a2be2},
    {"brown"_str, 0xa52a2a},
    {"burlywood"_str, 0xdeb887},
    {"cadetblue"_str, 0x5f9ea0},
    {"chartreuse"_str, 0x7fff00},
    {"chocolate"_str, 0xd2691e},
    {"coral"_str, 0xff7f50},
    {"cornflowerblue"_str, 0x6495ed},
    {"cornsilk"_str, 0xfff8dc},
    {"crimson"_str, 0xdc143c},
    {"cyan"_str, 0x00ffff},
    {"darkblue"_str, 0x00008b},
    {"darkcyan"_str, 0x008b8b},
    {"darkgoldenrod"_str, 0xb8860b},
    {"darkgray"_str, 0xa9a9a9},
    {"darkgreen"_str, 0x006400},
    {"darkgrey"_str, 0xa9a9a9},
    {"darkkhaki"_str, 0xbdb76b},
    {"darkmagenta"_str, 0x8b008b},
    {"darkolivegreen"_str, 0x556b2f},
    {"darkorange"_str, 0xff8c00},
    {"darkorchid"_str, 0x9932cc},
    {"darkred"_str, 0x8b0000},
    {"darksalmon"_str, 0xe9967a},
    {"darkseagreen"_str, 0x8fbc8f},
    {"darkslateblue"_str, 0x483d8b},
    {"darkslategray"_str, 0x2f4f4f},
    {"darkslategrey"_str, 0x2f4f4f},
    {"darkturquoise"_str, 0x00ced1},
    {"darkviolet"_str, 0x9400d3},
    {"deeppink"_str, 0xff1493},
    {"deepskyblue"_str, 0x00bfff},
    {"dimgray"_str, 0x696969},
    {"dimgrey"_str, 0x696969},
    {"dodgerblue"_str, 0x1e90ff},
    {"firebrick"_str, 0xb22222},
    {"floralwhite"_str, 0xfffaf0},
    {"forestgreen"_str, 0x228b22},
    {"fuchsia"_str, 0xff00ff},
    {"gainsboro"_str, 0xdcdcdc},
    {"ghostwhite"_str, 0xf8f8ff},
    {"gold"_str, 0xffd700},
    {"goldenrod"_str, 0xdaa520},
    {"gray"_str, 0x808080},
    {"green"_str, 0x008000},
    {"greenyellow"_str, 0xadff2f},
    {"grey"_str, 0x808080},
    {"honeydew"_str, 0xf0fff0},
    {"hotpink"_str, 0xff69b4},
    {"indianred"_str, 0xcd5c5c},
    {"indigo"_str, 0x4b0082},
    {"ivory"_str, 0xfffff0},
    {"khaki"_str, 0xf0e68c},
    {"lavender"_str, 0xe6e6fa},
    {"lavenderblush"_str, 0xfff0f5},
    {"lawngreen"_str, 0x7cfc00},
    {"lemonchiffon"_str, 0xfffacd},
    {"lightblue"_str, 0xadd8e6},
    {"lightcoral"_str, 0xf08080},
    {"lightcyan"_str, 0xe0ffff},
    {"lightgoldenrodyellow"_str, 0xfafad2},
    {"lightgray"_str, 0xd3d3d3},
    {"lightgreen"_str, 0x90ee90},
    {"lightgrey"_str, 0xd3d3d3},
    {"lightpink"_str, 0xffb6c1},
    {"lightsalmon"_str, 0xffa07a},
    {"lightseagreen"_str, 0x20b2aa},
    {"lightskyblue"_str, 0x87cefa},
    {"lightslategray"_str, 0x778899},
    {"lightslategrey"_str, 0x778899},
    {"lightsteelblue"_str, 0xb0c4de},
    {"lightyellow"_str, 0xffffe0},
    {"lime"_str, 0x00ff00},
    {"limegreen"_str, 0x32cd32},
    {"linen"_str, 0xfaf0e6},
    {"magenta"_str, 0xff00ff},
    {"maroon"_str, 0x800000},
    {"mediumaquamarine"_str, 0x66cdaa},
    {"mediumblue"_str, 0x0000cd},
    {"mediumorchid"_str, 0xba55d3},
    {"mediumpurple"_str, 0x9370db},
    {"mediumseagreen"_str, 0x3cb371},
    {"mediumslateblue"_str, 0x7b68ee},
    {"mediumspringgreen"_str, 0x00fa9a},
    {"mediumturquoise"_str, 0x48d1cc},
    {"mediumvioletred"_str, 0xc71585},
    {"midnightblue"_str, 0x191970},
    {"mintcream"_str, 0xf5fffa},
    {"mistyrose"_str, 0xffe4e1},
    {"moccasin"_str, 0xffe4b5},
    {"navajowhite"_str, 0xffdead},
    {"navy"_str, 0x000080},
    {"oldlace"_str, 0xfdf5e6},
    {"olive"_str, 0x808000},
    {"olivedrab"_str, 0x6b8e23},
    {"orange"_str, 0xffa500},
    {"orangered"_str, 0xff4500},
    {"orchid"_str, 0xda70d6},
    {"palegoldenrod"_str, 0xeee8aa},
    {"palegreen"_str, 0x98fb98},
    {"paleturquoise"_str, 0xafeeee},
    {"palevioletred"_str, 0xdb7093},
    {"papayawhip"_str, 0xffefd5},
    {"peachpuff"_str, 0xffdab9},
    {"peru"_str, 0xcd853f},
    {"pink"_str, 0xffc0cb},
    {"plum"_str, 0xdda0dd},
    {"powderblue"_str, 0xb0e0e6},
    {"purple"_str, 0x800080},
    {"rebeccapurple"_str, 0x663399},
    {"red"_str, 0xff0000},
    {"rosybrown"_str, 0xbc8f8f},
    {"royalblue"_str, 0x4169e1},
    {"saddlebrown"_str, 0x8b4513},
    {"salmon"_str, 0xfa8072},
    {"sandybrown"_str, 0xf4a460},
    {"seagreen"_str, 0x2e8b57},
    {"seashell"_str, 0xfff5ee},
    {"sienna"_str, 0xa0522d},
    {"silver"_str, 0xc0c0c0},
    {"skyblue"_str, 0x87ceeb},
    {"slateblue"_str, 0x6a5acd},
    {"slategray"_str, 0x708090},
    {"slategrey"_str, 0x708090},
    {"snow"_str, 0xfffafa},
    {"springgreen"_str, 0x00ff7f},
    {"steelblue"_str, 0x4682b4},
    {"tan"_str, 0xd2b48c},
    {"teal"_str, 0x008080},
    {"thistle"_str, 0xd8bfd8},
    {"tomato"_str, 0xff6347},
    {"turquoise"_str, 0x40e0d0},
    {"violet"_str, 0xee82ee},
    {"wheat"_str, 0xf5deb3},
    {"white"_str, 0xffffff},
    {"whitesmoke"_str, 0xf5f5f5},
    {"yellow"_str, 0xffff00},
    {"yellowgreen"_str, 0x9acd32},
};

// CSS Color 4 system colors and Appendix A aliases.
constexpr SystemColor system_colors[]{
    {"accentcolor"_str, "accentcolor"_str},
    {"accentcolortext"_str, "accentcolortext"_str},
    {"activeborder"_str, "buttonborder"_str},
    {"activecaption"_str, "canvas"_str},
    {"activetext"_str, "activetext"_str},
    {"appworkspace"_str, "canvas"_str},
    {"background"_str, "canvas"_str},
    {"buttonborder"_str, "buttonborder"_str},
    {"buttonface"_str, "buttonface"_str},
    {"buttonhighlight"_str, "buttonface"_str},
    {"buttonshadow"_str, "buttonface"_str},
    {"buttontext"_str, "buttontext"_str},
    {"canvas"_str, "canvas"_str},
    {"canvastext"_str, "canvastext"_str},
    {"captiontext"_str, "canvastext"_str},
    {"field"_str, "field"_str},
    {"fieldtext"_str, "fieldtext"_str},
    {"graytext"_str, "graytext"_str},
    {"highlight"_str, "highlight"_str},
    {"highlighttext"_str, "highlighttext"_str},
    {"inactiveborder"_str, "buttonborder"_str},
    {"inactivecaption"_str, "canvas"_str},
    {"inactivecaptiontext"_str, "graytext"_str},
    {"infobackground"_str, "canvas"_str},
    {"infotext"_str, "canvastext"_str},
    {"linktext"_str, "linktext"_str},
    {"mark"_str, "mark"_str},
    {"marktext"_str, "marktext"_str},
    {"menu"_str, "canvas"_str},
    {"menutext"_str, "canvastext"_str},
    {"scrollbar"_str, "canvas"_str},
    {"selecteditem"_str, "selecteditem"_str},
    {"selecteditemtext"_str, "selecteditemtext"_str},
    {"threeddarkshadow"_str, "buttonborder"_str},
    {"threedface"_str, "buttonface"_str},
    {"threedhighlight"_str, "buttonborder"_str},
    {"threedlightshadow"_str, "buttonborder"_str},
    {"threedshadow"_str, "buttonborder"_str},
    {"visitedtext"_str, "visitedtext"_str},
    {"window"_str, "canvas"_str},
    {"windowframe"_str, "buttonborder"_str},
    {"windowtext"_str, "canvastext"_str},
};

constexpr SpaceName spaces[]{
    {"a98-rgb"_str, Space::A98Rgb},
    {"display-p3"_str, Space::DisplayP3},
    {"display-p3-linear"_str, Space::LinearDisplayP3},
    {"hsl"_str, Space::Hsl},
    {"hwb"_str, Space::Hwb},
    {"lab"_str, Space::Lab},
    {"lch"_str, Space::Lch},
    {"oklab"_str, Space::Oklab},
    {"oklch"_str, Space::Oklch},
    {"prophoto-rgb"_str, Space::ProPhotoRgb},
    {"rec2020"_str, Space::Rec2020},
    {"srgb"_str, Space::Srgb},
    {"srgb-linear"_str, Space::LinearSrgb},
    {"xyz"_str, Space::XyzD65},
    {"xyz-d50"_str, Space::XyzD50},
    {"xyz-d65"_str, Space::XyzD65},
};

template <typename Entry, rstd::size_t Count>
auto lookup(const Entry (&values)[Count], ref<str> input) -> Option<Entry> {
    slice<Entry> entries;
    [[unsafe]] { entries = slice<Entry>::from_raw_parts(values, usize(Count)); }
    rstd::size_t start = 0;
    rstd::size_t end = Count;
    while (start < end) {
        const auto middle = start + (end - start) / 2;
        const auto relation = compare_name(input, entries[usize(middle)].name);
        if (relation == 0)
            return Some(Entry(entries[usize(middle)]));
        if (relation < 0)
            end = middle;
        else
            start = middle + 1;
    }
    return None();
}
} // namespace

auto lookup_space(ref<str> encoded) -> Option<Space> {
    const auto entry = lookup(spaces, encoded);
    return entry ? Some(Space(entry->space)) : Option<Space>{};
}

auto space_name(Space space) -> ref<str> {
    for (const auto &entry : spaces) {
        if (entry.space == space && entry.name != "xyz"_str)
            return entry.name;
    }
    return {};
}

auto lookup_keyword(ref<str> encoded) -> Option<Value> {
    if (compare_name(encoded, "transparent"_str) == 0)
        return Some(Value{{Space::Srgb, {}, 0_f64, 0, true}, Some("transparent"_str)});
    if (compare_name(encoded, "currentcolor"_str) == 0)
        return Some(Value{{}, Some("currentcolor"_str)});
    if (const auto entry = lookup(named_colors, encoded)) {
        const auto rgb = entry->rgb;
        const Color color{.space = Space::Srgb,
                          .channels = {rstd::as_cast<f64>((rgb >> 16) & 255) / 255_f64,
                                       rstd::as_cast<f64>((rgb >> 8) & 255) / 255_f64,
                                       rstd::as_cast<f64>(rgb & 255) / 255_f64},
                          .legacy_srgb = true};
        return Some(Value{color, Some(ref<str>(entry->name))});
    }
    if (const auto entry = lookup(system_colors, encoded))
        return Some(Value{{}, Some(ref<str>(entry->name)), Some(ref<str>(entry->canonical))});
    return None();
}
} // namespace licolor::css
