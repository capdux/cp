// packages/inferno/src/collapse/matcher.cp
// Internal string match helper functions for `perf` stack collapsing,
// mirroring `inferno::collapse::matcher`.

const std = @import("std");
import { isAsciiAlphanumeric } from "./common.cp";

/// Detects `vmlinux` in a stack module name, with or without version suffixes.
///
/// Examples:
/// - `/usr/lib/debug/boot/vmlinux-5.4.14-cloudflare-2020.1.11` -> `true`
/// - `/lib/modules/4.3.0-rc1-virtual/build/vmlinux` -> `true`
/// - `vmlinux/` -> `false`
pub fn isVmlinux(s: []const u8): bool {
    const vm = std.mem.lastIndexOf(u8, s, "vmlinux") ?? return false;
    const tail = s[vm..];
    for (c of tail) {
        if (!(isAsciiAlphanumeric(c) || c == '-' || c == '.' || c == '_')) {
            return false;
        }
    }
    return true;
}

/// Detect kernel frames from module name, kernel object file (`.ko`), or `vmlinux`.
/// Explicitly excludes `[unknown]`.
pub fn isKernel(s: []const u8): bool {
    if (std.mem.eql(u8, s, "[unknown]")) return false;
    if (s.len > 0 && s[0] == '[') return true;
    if (std.mem.endsWith(u8, s, ".ko")) return true;
    return isVmlinux(s);
}
