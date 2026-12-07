import { StdinDiscarder, StdinState, ASCII_ETX_CODE } from "../../packages/stdin-discarder/src/index.cp";
const std = @import("std");

fn main(): !void {
    let stdin = StdinState.init(true, false, true);
    stdin.is_windows = false;
    let discarder = StdinDiscarder.init();

    // Reference-counted start/stop
    discarder.start(&stdin);
    try std.testing.expectEqual(@as(usize, 1), discarder.activeCount());
    try std.testing.expect(stdin.is_raw);
    try std.testing.expect(!stdin.is_paused);
    try std.testing.expect(stdin.listener_attached);

    discarder.start(&stdin);
    try std.testing.expectEqual(@as(usize, 2), discarder.activeCount());

    // Normal input discarded, Ctrl+C triggers SIGINT counter
    try std.testing.expect(!discarder.handleInput("abc"));
    try std.testing.expect(!discarder.handleInput(""));
    const etx: [1]u8 = [ASCII_ETX_CODE];
    try std.testing.expect(discarder.handleInput(&etx));
    try std.testing.expectEqual(@as(usize, 1), stdin.sigint_count);

    // First stop keeps active
    discarder.stop();
    try std.testing.expectEqual(@as(usize, 1), discarder.activeCount());
    try std.testing.expect(stdin.listener_attached);

    // Final stop restores original raw/paused state
    discarder.stop();
    try std.testing.expectEqual(@as(usize, 0), discarder.activeCount());
    try std.testing.expect(!stdin.listener_attached);
    try std.testing.expect(!stdin.is_raw);
    try std.testing.expect(stdin.is_paused);

    // Extra stop is a no-op
    discarder.stop();
    try std.testing.expectEqual(@as(usize, 0), discarder.activeCount());
}
