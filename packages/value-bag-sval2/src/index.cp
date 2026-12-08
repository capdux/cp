// Source: crates.io/value-bag-sval2@1.14.1 (https://crates.io/crates/value-bag-sval2, Apache-2.0 OR MIT) | Upstream LOC: 20 -> CP LOC: 20 (100.0%)
// Implementation detail for `value-bag`; re-exports the sval2 ecosystem modules.

import * as lib from "../../sval/src/index.cp";
import * as buffer from "../../sval-buffer/src/index.cp";
import * as dynamic from "../../sval-dynamic/src/index.cp";
import * as fmt from "../../sval-fmt/src/index.cp";
import * as lib_ref from "../../sval-ref/src/index.cp";
import * as serde1 from "../../sval-serde/src/index.cp";
import * as json from "../../sval-json/src/index.cp";

export {
    lib,
    buffer,
    dynamic,
    fmt,
    lib_ref,
    serde1,
    json,
};
