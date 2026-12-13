// Unit tests for packages/server-only (npm/server-only@0.0.1)
const std = @import("std");
import { SERVER_ONLY_ERROR, assertServerOnly, isServerOnlyGuard } from "../../packages/server-only/src/index.cp";

pub fn main(): !void {
    try std.testing.expect(isServerOnlyGuard());
    try std.testing.expect(SERVER_ONLY_ERROR.len > 10);
    try assertServerOnly(true);
    try std.testing.expectError(error.ClientComponentImportNotAllowed, assertServerOnly(false));
    std.debug.print("testPkgServerOnly: PASS\n", .{});
}
