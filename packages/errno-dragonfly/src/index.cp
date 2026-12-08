// Source: crates.io/errno-dragonfly@0.1.2 (https://github.com/mneumann/errno-dragonfly-rs, MIT) | Upstream LOC: 6 -> CP LOC: 6 (100.0%)
const std = @import("std");

pub fn errnoLocation(): *c_int {
    return std.c._errno();
}
