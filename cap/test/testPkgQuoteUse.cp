const std = @import("std");
import * as qu from "../../packages/quote-use/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const src = "# use std::fs::read;\n# use anyhow::Result;\nSome(read(\"a.txt\")) -> Result";
    const expanded = try qu.expandQuoteUse(allocator, src, qu.PreludeMode.StdAndCore);
    defer allocator.free(expanded);
    if (std.mem.indexOf(u8, expanded, "::core::option::Option::Some") == null) return error.MissingPreludeSome;
    if (std.mem.indexOf(u8, expanded, "::std::fs::read(\"a.txt\")") == null) return error.MissingUserImport;
    if (std.mem.indexOf(u8, expanded, "::anyhow::Result") == null) return error.MissingOverride;

    const no_pre = try qu.expandQuoteUse(allocator, "# use no_prelude;\nSome(1)", qu.PreludeMode.StdAndCore);
    defer allocator.free(no_pre);
    if (!std.mem.eql(u8, no_pre, "Some(1)")) return error.BadNoPrelude;
}
