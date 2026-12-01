export module licolor:css.serialize;

import rstd.core;
import rstd.alloc;
import :css.value;

using namespace rstd::prelude;

export namespace licolor::css {
enum class Serialization { Css, Html };

auto serialize_color(Color color, Serialization syntax = Serialization::Css) -> ::alloc::string::String;
auto serialize_value(const Value &value) -> ::alloc::string::String;
auto serialize_opacity(f64 opacity) -> ::alloc::string::String;
} // namespace licolor::css
