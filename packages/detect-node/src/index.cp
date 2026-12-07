// Source: npm/detect-node@2.1.0 (https://github.com/iliakan/detect-node, MIT) | Upstream LOC: 6 -> CP LOC: 6 (100.0%)
const std = @import("std");
const builtin = @import("builtin");
pub const isNode: bool = builtin.os.tag != .freestanding && builtin.os.tag != .emscripten && !builtin.cpu.arch.isWasm();
pub const isBrowserEntry: bool = false;
pub fn detectNodeFromTag(tag: []const u8): bool { return std.mem.eql(u8, tag, "[object process]"); }
