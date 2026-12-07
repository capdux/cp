import {
    MINIMUM_BUN_VERSION,
    isBunModule,
    isBunBuiltin,
    isImplementedNodeModule,
    getAllBunModules,
} from "../../packages/is-bun-module/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expectEqualStrings("1.0.0", MINIMUM_BUN_VERSION);

    // Bun builtins
    try std.testing.expect(try isBunBuiltin("bun:sqlite", "1.0.0"));
    try std.testing.expect(try isBunModule("bun:ffi", "latest"));
    try std.testing.expect(!(try isBunBuiltin("node:fs", "latest")));

    // Node modules implemented by Bun with version gates
    try std.testing.expect(try isImplementedNodeModule("node:fs", "1.0.0"));
    try std.testing.expect(!(try isImplementedNodeModule("http2", "1.0.12")));
    try std.testing.expect(try isImplementedNodeModule("http2", "1.0.13"));
    try std.testing.expect(!(try isImplementedNodeModule("cluster", "1.1.24")));
    try std.testing.expect(try isImplementedNodeModule("cluster", "1.1.25"));
    try std.testing.expect(!(try isImplementedNodeModule("node:test", "1.2.5")));
    try std.testing.expect(try isImplementedNodeModule("node:test", "1.2.6"));
    try std.testing.expect(!(try isBunModule("left-pad", "latest")));

    // Error handling
    try std.testing.expectError(error.BunVersionTooOld, isBunModule("bun", "0.9.0"));
    try std.testing.expectError(error.InvalidBunVersion, isBunModule("bun", "not-a-version"));

    let all = try getAllBunModules(alloc, "latest");
    defer all.deinit(alloc);
    try std.testing.expect(all.items.len > 100);
}
