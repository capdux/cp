// Source: crates.io/value-bag-serde1@1.14.1 (https://crates.io/crates/value-bag-serde1, Apache-2.0 OR MIT) | Upstream LOC: 18 -> CP LOC: 20 (111.1%)
// Implementation detail for `value-bag`; re-exports serde1 ecosystem modules.

import * as fmt from "../../serde-fmt/src/index.cp";
import * as plain from "../../serde-plain/src/index.cp";
import * as ignored from "../../serde-ignored/src/index.cp";
import * as sval_serde from "../../sval-serde/src/index.cp";
import * as json from "cap:json";

export const FEATURE_OWNED: bool = true;
export const FEATURE_JSON: bool = true;
export const FEATURE_TEST: bool = true;

export {
    fmt,
    plain,
    ignored,
    sval_serde,
    json,
};
