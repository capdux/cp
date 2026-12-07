const std = @import("std");
import {
    AbiTarget,
    TargetRegistry,
    getNextTarget,
    deprecatedTargets,
    baseSupportedTargets,
} from "../../packages/node-abi/src/index.cp";

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let reg = try TargetRegistry.load(alloc, "packages/node-abi/abi_registry.json");
    defer reg.deinit();

    // Verify loaded targets
    try std.testing.expect(deprecatedTargets.len == 15);
    try std.testing.expect(baseSupportedTargets.len == 18);
    try std.testing.expect(reg.all.items.len > 60);

    // getAbi for node versions (including leading 'v' and direct ABI passthrough)
    try std.testing.expectEqualStrings("51", try reg.getAbi("7.2.0", "node"));
    try std.testing.expectEqualStrings("57", try reg.getAbi("v8.12.0", "node"));
    try std.testing.expectEqualStrings("108", try reg.getAbi("18.17.0", "node"));
    try std.testing.expectEqualStrings("115", try reg.getAbi("20.11.0", "node"));
    try std.testing.expectEqualStrings("127", try reg.getAbi("22.5.0", "node"));
    try std.testing.expectEqualStrings("115", try reg.getAbi("115", "node"));

    // getAbi for electron and node-webkit
    try std.testing.expectEqualStrings("50", try reg.getAbi("1.4.15", "electron"));
    try std.testing.expectEqualStrings("69", try reg.getAbi("4.0.4", "electron"));
    try std.testing.expectEqualStrings("57", try reg.getAbi("0.23.0", "node-webkit"));

    // getTarget for node and electron (including direct target passthrough)
    try std.testing.expectEqualStrings("7.0.0", try reg.getTarget("51", "node"));
    try std.testing.expectEqualStrings("18.0.0", try reg.getTarget("108", "node"));
    try std.testing.expectEqualStrings("20.0.0", try reg.getTarget("115", "node"));
    try std.testing.expectEqualStrings("1.4.0", try reg.getTarget("50", "electron"));
    try std.testing.expectEqualStrings("20.1.0", try reg.getTarget("20.1.0", "node"));

    // getNextTarget
    const next_node = try getNextTarget(alloc, "node", reg.all.items);
    defer alloc.free(next_node);
    try std.testing.expect(next_node.len >= 5);

    // Unknown ABI / target error
    try std.testing.expectError(error.TargetNotFound, reg.getTarget("99999", "node"));
    try std.testing.expectError(error.AbiNotFound, reg.getAbi("999.0.0", "node"));
}
