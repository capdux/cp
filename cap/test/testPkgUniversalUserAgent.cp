// Tests for universal-user-agent (npm/universal-user-agent@7.0.3)
const std = @import("std");
import { getUserAgent, getUserAgentWith } from "universal-user-agent";

pub fn main(): !void {
    let buf: [128]u8 = undefined;

    // 1. Browser navigator.userAgent takes precedence
    const browser_ua = getUserAgentWith("Mozilla/5.0 (Macintosh)", "v20.11.0", "darwin", "arm64", &buf);
    try std.testing.expectEqualStrings("Mozilla/5.0 (Macintosh)", browser_ua);

    // 2. Node.js version strips leading 'v' and formats platform + arch
    const node_ua = getUserAgentWith(null, "v20.11.1", "linux", "x64", &buf);
    try std.testing.expectEqualStrings("Node.js/20.11.1 (linux; x64)", node_ua);

    // 3. Version without leading 'v' is preserved
    const raw_ver_ua = getUserAgentWith(null, "18.19.0", "darwin", "arm64", &buf);
    try std.testing.expectEqualStrings("Node.js/18.19.0 (darwin; arm64)", raw_ver_ua);

    // 4. Undetectable environment fallback
    const unknown_ua = getUserAgentWith(null, null, "linux", "x64", &buf);
    try std.testing.expectEqualStrings("<environment undetectable>", unknown_ua);

    // 5. Default getUserAgent uses cap:platform host OS & arch
    const host_ua = getUserAgent(&buf);
    try std.testing.expect(std.mem.startsWith(u8, host_ua, "Node.js/20.0.0 ("));
    try std.testing.expect(std.mem.endsWith(u8, host_ua, ")"));
}
