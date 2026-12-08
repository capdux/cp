// Source: crates.io/core2@0.0.0 (https://github.com/bbqsrc/core2, Apache-2.0 OR MIT) | Upstream LOC: 7 -> CP LOC: 7 (100.0%)
// Re-exports `no-std-io2` as `io` for `no_std` I/O compatibility.

import * as io from "../../no-std-io2/src/index.cp";

export { io };
pub const VERSION: []const u8 = "0.0.0";
