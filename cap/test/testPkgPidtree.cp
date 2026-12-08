// Tests for pidtree (npm/pidtree@1.0.0)
const std = @import("std");
import {
    PidTreeError,
    PidPair,
    PidTreeOptions,
    BackendKind,
    CliMode,
    platformBackend,
    parse,
    encodePowerShellCommand,
    POWERSHELL_COMMAND,
    pidtreeFromPairs,
    pidtreePidsFromPairs,
    pidtree,
    pidtreePids,
    parseCliArgs,
    formatHelp,
    formatList,
    formatTree,
} from "pidtree";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Platform backend mapping
    try std.testing.expectEqual(BackendKind.Ps, platformBackend("linux").?);
    try std.testing.expectEqual(BackendKind.Ps, platformBackend("darwin").?);
    try std.testing.expectEqual(BackendKind.Windows, platformBackend("win32").?);
    try std.testing.expect(platformBackend("unknown_os") == null);

    // 2. Parsing ps / wmic / powershell output (with headers & CRLF)
    const sample = "  PPID   PID\r\n     0     1\r\n     1   100\n   100   200\r\r\n   100   201\n   200   300\n";
    const pairs = try parse(alloc, sample);
    defer alloc.free(pairs);
    try std.testing.expectEqual(5 as usize, pairs.len);
    try std.testing.expectEqual(0 as i32, pairs[0].ppid);
    try std.testing.expectEqual(1 as i32, pairs[0].pid);
    try std.testing.expectEqual(200 as i32, pairs[4].ppid);
    try std.testing.expectEqual(300 as i32, pairs[4].pid);

    // 3. Subtree BFS traversal (default, root=true, advanced=true, pid=-1, errors)
    const children = try pidtreePidsFromPairs(alloc, pairs, 100, false);
    defer alloc.free(children);
    try std.testing.expectEqual(3 as usize, children.len);
    try std.testing.expectEqual(200 as i32, children[0]);
    try std.testing.expectEqual(201 as i32, children[1]);
    try std.testing.expectEqual(300 as i32, children[2]);

    const with_root = try pidtreePidsFromPairs(alloc, pairs, 100, true);
    defer alloc.free(with_root);
    try std.testing.expectEqual(4 as usize, with_root.len);
    try std.testing.expectEqual(100 as i32, with_root[0]);

    const adv = try pidtreeFromPairs(alloc, pairs, 100, PidTreeOptions{ root: false, advanced: true });
    defer alloc.free(adv);
    try std.testing.expectEqual(3 as usize, adv.len);
    try std.testing.expectEqual(100 as i32, adv[0].ppid.?);
    try std.testing.expectEqual(200 as i32, adv[0].pid);
    try std.testing.expectEqual(200 as i32, adv[2].ppid.?);
    try std.testing.expectEqual(300 as i32, adv[2].pid);

    const all = try pidtreeFromPairs(alloc, pairs, -1, PidTreeOptions{ root: false, advanced: true });
    defer alloc.free(all);
    try std.testing.expectEqual(5 as usize, all.len);

    try std.testing.expectError(PidTreeError.InvalidPid, pidtreeFromPairs(alloc, pairs, -2, PidTreeOptions{}));
    try std.testing.expectError(PidTreeError.NoMatchingPid, pidtreeFromPairs(alloc, pairs, 99999, PidTreeOptions{}));

    // 4. PowerShell UTF-16LE Base64 encoding
    const encoded = try encodePowerShellCommand(alloc, POWERSHELL_COMMAND);
    defer alloc.free(encoded);
    try std.testing.expect(encoded.len > 40);

    // 5. CLI arg parsing, list formatting & tree rendering
    const cli1 = try parseCliArgs(&.{ "100", "--list" });
    try std.testing.expectEqual(CliMode.List, cli1.mode);
    try std.testing.expectEqual(100 as i32, cli1.ppid);
    const cli2 = try parseCliArgs(&.{"--help"});
    try std.testing.expectEqual(CliMode.Help, cli2.mode);
    try std.testing.expect(formatHelp().len > 20);

    const list_txt = try formatList(alloc, children);
    defer alloc.free(list_txt);
    try std.testing.expectEqualStrings("200\n201\n300", list_txt);

    const tree_txt = try formatTree(alloc, adv, 100);
    defer alloc.free(tree_txt);
    try std.testing.expect(std.mem.indexOf(u8, tree_txt, "100\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, tree_txt, "200\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, tree_txt, "300\n") != null);

    // 6. Live system pidtree query (current PID & all PIDs via ps)
    const my_pid: i32 = std.os.linux.getpid();
    const my_tree = try pidtreePids(alloc, my_pid, true);
    defer alloc.free(my_tree);
    try std.testing.expect(my_tree.len >= 1);
    try std.testing.expectEqual(my_pid, my_tree[0]);

    const sys_all = try pidtree(alloc, -1, PidTreeOptions{ advanced: true });
    defer alloc.free(sys_all);
    try std.testing.expect(sys_all.len >= 1);
}
