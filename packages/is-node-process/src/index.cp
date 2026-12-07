// Source: npm/is-node-process@1.2.0 (https://github.com/mswjs/is-node-process, MIT) | Upstream LOC: 18 -> CP LOC: 19 (105.6%)
const std = @import("std");
const builtin = @import("builtin");

pub struct RuntimeEnv {
    pub navigator_product: ([]const u8)? = null,
    pub has_process: bool = true,
    pub process_type: ([]const u8)? = null,
    pub node_version: ([]const u8)? = null,
}

pub fn isNodeProcessWith(env: RuntimeEnv): bool {
    if (prod := env.navigator_product) { if (std.mem.eql(u8, prod, "ReactNative")) return true; }
    if (!env.has_process) return false;
    if (pt := env.process_type) { if (std.mem.eql(u8, pt, "renderer") || std.mem.eql(u8, pt, "worker")) return false; }
    if (ver := env.node_version) { return ver.len > 0; }
    return false;
}
pub fn isNodeProcess(): bool { return builtin.os.tag != .freestanding && builtin.os.tag != .emscripten && !builtin.cpu.arch.isWasm(); }
