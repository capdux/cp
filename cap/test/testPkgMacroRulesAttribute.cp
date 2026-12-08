const std = @import("std");
import * as mra from "../../packages/macro-rules-attribute/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. expandApply
    const applied = try mra.expandApply(allocator, "crate::my_macro!", "fn foo() {}");
    defer allocator.free(applied);
    if (std.mem.indexOf(u8, applied, "crate::my_macro! {") == null) return error.BadApply;
    if (std.mem.indexOf(u8, applied, "fn foo() {}") == null) return error.MissingFn;

    // 2. expandDerive
    const derived = try mra.expandDerive(allocator, "CustomDebug!, CustomClone", "struct S;");
    defer allocator.free(derived);
    if (mra.countMacroInvocations(derived) != 2) return error.BadDeriveCount;

    // 3. AttributeAlias & AliasRegistry
    const attrs: [2][]const u8 = .{ "#[derive(Debug, Clone)]", "#[allow(dead_code)]" };
    const alias = mra.AttributeAlias.init("my_common", &attrs);
    let reg = mra.AliasRegistry.init();
    defer reg.deinit(allocator);
    try reg.register(allocator, alias);

    const expanded_alias = try reg.expandOrApply(allocator, "my_common", "struct User;");
    defer allocator.free(expanded_alias);
    if (std.mem.indexOf(u8, expanded_alias, "#[derive(Debug, Clone)]\n#[allow(dead_code)]\nstruct User;") == null) return error.BadAlias;

    // 4. expandSource from raw #[apply(...)]
    const raw_src = "#[apply(async_test!)]\nfn check() {}";
    const from_src = try mra.expandSource(allocator, raw_src);
    defer allocator.free(from_src);
    if (std.mem.indexOf(u8, from_src, "async_test! {") == null) return error.BadExpandSource;

    // 5. Path helpers
    if (mra.pathSegmentCount("a::b::c!") != 3) return error.BadSegCount;
    if (!std.mem.eql(u8, mra.macroBaseName("crate::foo::bar!"), "bar")) return error.BadBaseName;
}
