export module licolor:operations.difference;

import rstd.core;
import :spaces.lab;

using namespace rstd::prelude;

export namespace licolor {
auto delta_e_2000(Lab reference, Lab sample) -> f64;
auto delta_e_ok(Oklab reference, Oklab sample) -> f64;
auto delta_e_ok2(Oklab reference, Oklab sample) -> f64;
auto delta_e_okr2(Oklab reference, Oklab sample) -> f64;
} // namespace licolor
