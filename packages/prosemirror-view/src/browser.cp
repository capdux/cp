const std = @import("std");

pub const BrowserInfo = struct {
    pub mac: bool = false,
    pub ios: bool = false,
    pub windows: bool = false,
    pub linux: bool = true,
    pub android: bool = false,
    pub ie: bool = false,
    pub ie_version: u32 = 0,
    pub gecko: bool = false,
    pub gecko_version: u32 = 0,
    pub chrome: bool = false,
    pub chrome_version: u32 = 0,
    pub safari: bool = false,
    pub safari_version: u32 = 0,
    pub webkit: bool = false,
    pub webkit_version: u32 = 0,

    pub static fn defaultHost(): BrowserInfo {
        return BrowserInfo{ linux: true };
    }

    pub static fn detectFromUserAgent(ua: []const u8, platform: []const u8, maxTouchPoints: u32): BrowserInfo {
        let info = BrowserInfo{ linux: false };

        if (std.mem.indexOf(u8, ua, "Android") != null) {
            info.android = true;
        }
        if (std.mem.indexOf(u8, platform, "Mac") != null || std.mem.indexOf(u8, ua, "Macintosh") != null) {
            info.mac = true;
        }
        if (std.mem.indexOf(u8, ua, "iPhone") != null ||
            std.mem.indexOf(u8, ua, "iPad") != null ||
            std.mem.indexOf(u8, ua, "iPod") != null ||
            (info.mac && maxTouchPoints > 2))
        {
            info.ios = true;
        }
        if (std.mem.indexOf(u8, ua, "Windows") != null || std.mem.indexOf(u8, platform, "Win") != null) {
            info.windows = true;
        }
        if (!info.mac && !info.ios && !info.windows && !info.android) {
            info.linux = true;
        }

        if (idx := std.mem.indexOf(u8, ua, "MSIE ")) {
            info.ie = true;
            info.ie_version = parseLeadingUint(ua[(idx + 5)..]);
        } else if (std.mem.indexOf(u8, ua, "Trident/") != null) {
            info.ie = true;
            info.ie_version = 11;
        } else if (idx := std.mem.indexOf(u8, ua, "Edge/")) {
            info.ie = true;
            info.ie_version = parseLeadingUint(ua[(idx + 5)..]);
        }

        if (idx := std.mem.indexOf(u8, ua, "rv:")) {
            if (std.mem.indexOf(u8, ua, "Gecko/") != null) {
                info.gecko = true;
                info.gecko_version = parseLeadingUint(ua[(idx + 3)..]);
            }
        }

        if (idx := std.mem.indexOf(u8, ua, "Chrome/")) {
            info.chrome = true;
            info.chrome_version = parseLeadingUint(ua[(idx + 7)..]);
        }

        if (idx := std.mem.indexOf(u8, ua, "AppleWebKit/")) {
            info.webkit = true;
            info.webkit_version = parseLeadingUint(ua[(idx + 12)..]);
        }

        if (info.webkit && !info.chrome && !info.android) {
            if (idx := std.mem.indexOf(u8, ua, "Version/")) {
                info.safari = true;
                info.safari_version = parseLeadingUint(ua[(idx + 8)..]);
            } else if (info.ios) {
                info.safari = true;
                info.safari_version = 16;
            }
        }

        return info;
    }

    pub fn supportsBeforeInput(): bool {
        if (_.ie) return false;
        if (_.gecko && _.gecko_version < 87) return false;
        return true;
    }

    pub fn needsCompositionHack(): bool {
        return _.android || (_.safari && _.safari_version < 14) || _.ie;
    }

    pub fn prefersMetaForShortcuts(): bool {
        return _.mac || _.ios;
    }
};

fn parseLeadingUint(s: []const u8): u32 {
    let acc: u32 = 0;
    for (c of s) {
        if (c >= '0' && c <= '9') {
            acc = acc * 10 + @as(u32, c - '0');
        } else {
            break;
        }
    }
    return acc;
}
