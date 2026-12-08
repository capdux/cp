const std = @import("std");
import * as sh from "../../packages/simd-helpers/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const out_arch = try sh.coldForTargetArch(allocator, "\"x86\", \"x86_64\",", "fn fallback() {}");
    defer allocator.free(out_arch);
    if (std.mem.indexOf(u8, out_arch, "#[cfg_attr(target_arch = \"x86\", cold)]") == null) return error.MissingX86;
    if (std.mem.indexOf(u8, out_arch, "#[cfg_attr(target_arch = \"x86_64\", cold)]") == null) return error.MissingX64;
    if (!std.mem.endsWith(u8, out_arch, "fn fallback() {}")) return error.MissingItem;

    const out_feat = try sh.coldForTargetFeature(allocator, "\"sse2\", \"avx2\"", "fn scalar() {}");
    defer allocator.free(out_feat);
    if (std.mem.indexOf(u8, out_feat, "#[cfg_attr(target_feature = \"avx2\", cold)]") == null) return error.MissingAvx2;

    const host = sh.hostTargetArch();
    const list: [1][]const u8 = .{host};
    if (!sh.isColdOnHostArch(&list)) return error.BadHostMatch;

    let bad = false;
    * = sh.coldForTargetArch(allocator, "", "fn f() {}") catch blk: {
        bad = true;
        break :blk "";
    };
    if (!bad) return error.ExpectedEmptyError;
}
