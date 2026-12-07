// Source: npm/universal-user-agent@7.0.3 (https://github.com/gr2m/universal-user-agent, ISC) | Upstream LOC: 13 -> CP LOC: 14 (107.7%)
const std = @import("std");
import { PlatformInfo } from "cap:platform";
pub fn getUserAgentWith(nav_ua: ([]const u8)?, ver: ([]const u8)?, plat: []const u8, arch: []const u8, buf: []u8): []const u8 {
    if (ua := nav_ua) return ua;
    if (v := ver) {
        const clean = if (v.len > 0 && v[0] == 'v') v[1..] else v;
        return std.fmt.bufPrint(buf, "Node.js/{s} ({s}; {s})", .{ clean, plat, arch }) catch "<environment undetectable>";
    }
    return "<environment undetectable>";
}
pub fn getUserAgent(buf: []u8): []const u8 {
    return getUserAgentWith(null, "v20.0.0", PlatformInfo.currentOs().name(), PlatformInfo.currentArch().name(), buf);
}
