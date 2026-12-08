const std = @import("std");
import * as cf from "../../packages/const-fn/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    const rust_1_70 = cf.CompilerVersion.stable(70);
    const rust_nightly = cf.CompilerVersion.nightlyBuild(85);

    // 1. Version gating (satisfied vs unsatisfied)
    const v_ok = try cf.expand(allocator, "\"1.46\"", "pub const fn add(a: i32, b: i32) -> i32 { a + b }", rust_1_70);
    defer allocator.free(v_ok);
    if (!std.mem.eql(u8, v_ok, "pub const fn add(a: i32, b: i32) -> i32 { a + b }")) return error.BadVersionOk;

    const v_old = try cf.expand(allocator, "\"1.80\"", "pub const fn add(a: i32, b: i32) -> i32 { a + b }", rust_1_70);
    defer allocator.free(v_old);
    if (!std.mem.eql(u8, v_old, "pub fn add(a: i32, b: i32) -> i32 { a + b }")) return error.BadVersionOld;

    // 2. Nightly gating
    const n_stable = try cf.expand(allocator, "nightly", "pub const fn fast() {}", rust_1_70);
    defer allocator.free(n_stable);
    if (!std.mem.eql(u8, n_stable, "pub fn fast() {}")) return error.BadNightlyStable;

    const n_nightly = try cf.expand(allocator, "nightly", "pub const fn fast() {}", rust_nightly);
    defer allocator.free(n_nightly);
    if (!std.mem.eql(u8, n_nightly, "pub const fn fast() {}")) return error.BadNightlyOn;

    // 3. Always (no args) adds const even when omitted
    const always_out = try cf.expand(allocator, "", "pub fn opt() {}", rust_1_70);
    defer allocator.free(always_out);
    if (!std.mem.eql(u8, always_out, "pub const fn opt() {}")) return error.BadAlways;

    // 4. Feature & cfg pair expansion
    const feat_out = try cf.expand(allocator, "feature = \"const_ops\"", "pub const fn f() {}", rust_1_70);
    defer allocator.free(feat_out);
    if (std.mem.indexOf(u8, feat_out, "#[cfg(feature = \"const_ops\")]") == null) return error.MissingFeatCfg;
    if (std.mem.indexOf(u8, feat_out, "#[cfg(not(feature = \"const_ops\"))]") == null) return error.MissingFeatNotCfg;

    const cfg_out = try cf.expand(allocator, "cfg(target_os = \"linux\")", "pub const fn g() {}", rust_1_70);
    defer allocator.free(cfg_out);
    if (std.mem.indexOf(u8, cfg_out, "#[cfg(target_os = \"linux\")]") == null) return error.MissingCfg;
}
