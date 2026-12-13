// Unit tests for packages/use-isomorphic-layout-effect (npm/use-isomorphic-layout-effect@1.2.1)
const std = @import("std");
import { DomEnvironment, EffectKind, runIsomorphicLayoutEffect, selectIsomorphicLayoutEffect } from "../../packages/use-isomorphic-layout-effect/src/index.cp";

fn sampleEffect(dep: usize): bool {
    return dep > 0;
}

pub fn main(): !void {
    const browser = DomEnvironment.browser();
    const server = DomEnvironment.server();
    try std.testing.expectEqual(EffectKind.use_layout_effect, selectIsomorphicLayoutEffect(browser));
    try std.testing.expectEqual(EffectKind.use_effect, selectIsomorphicLayoutEffect(server));
    try std.testing.expectEqual(EffectKind.use_layout_effect, runIsomorphicLayoutEffect(browser, sampleEffect, 42));
    try std.testing.expectEqual(EffectKind.use_effect, runIsomorphicLayoutEffect(server, sampleEffect, 0));
    std.debug.print("testPkgUseIsomorphicLayoutEffect: PASS\n", .{});
}
