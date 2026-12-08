// HTTP protocol version enumeration (`HTTP/0.9` through `HTTP/3`).
// Ported 1:1 from crates.io/http-types@2.12.0 src/version.rs.

const std = @import("std");

/// The version of the HTTP protocol in use.
pub enum Version: u8 {
    /// HTTP/0.9
    Http0_9 = 0,
    /// HTTP/1.0
    Http1_0 = 1,
    /// HTTP/1.1
    Http1_1 = 2,
    /// HTTP/2.0
    Http2_0 = 3,
    /// HTTP/3.0
    Http3_0 = 4,

    /// Return the wire-format string representation of this HTTP version.
    pub fn asStr(): []const u8 {
        switch (_) {
            Version.Http0_9 => return "HTTP/0.9",
            Version.Http1_0 => return "HTTP/1.0",
            Version.Http1_1 => return "HTTP/1.1",
            Version.Http2_0 => return "HTTP/2",
            Version.Http3_0 => return "HTTP/3",
        }
    }

    /// Parse an HTTP version wire string (e.g. `"HTTP/1.1"`, `"HTTP/2"`, `"HTTP/2.0"`).
    pub static fn fromStr(s: []const u8): Version? {
        if (std.mem.eql(u8, s, "HTTP/0.9")) return Version.Http0_9;
        if (std.mem.eql(u8, s, "HTTP/1.0")) return Version.Http1_0;
        if (std.mem.eql(u8, s, "HTTP/1.1")) return Version.Http1_1;
        if (std.mem.eql(u8, s, "HTTP/2") || std.mem.eql(u8, s, "HTTP/2.0")) return Version.Http2_0;
        if (std.mem.eql(u8, s, "HTTP/3") || std.mem.eql(u8, s, "HTTP/3.0")) return Version.Http3_0;
        return null;
    }

    /// Return the major version number (0, 1, 2, or 3).
    pub fn major(): u8 {
        switch (_) {
            Version.Http0_9 => return 0,
            Version.Http1_0, Version.Http1_1 => return 1,
            Version.Http2_0 => return 2,
            Version.Http3_0 => return 3,
        }
    }

    /// Return the minor version number (9, 0, or 1).
    pub fn minor(): u8 {
        switch (_) {
            Version.Http0_9 => return 9,
            Version.Http1_0 => return 0,
            Version.Http1_1 => return 1,
            Version.Http2_0 => return 0,
            Version.Http3_0 => return 0,
        }
    }

    /// Compare two HTTP versions chronologically (`-1`, `0`, or `1`).
    pub fn cmp(other: Version): i8 {
        const a = @intFromEnum(_);
        const b = @intFromEnum(other);
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Returns `true` if this version supports persistent connections by default.
    pub fn isKeepAliveDefault(): bool {
        return @intFromEnum(_) >= @intFromEnum(Version.Http1_1);
    }

    /// Returns `true` if this version uses binary framing (HTTP/2 or HTTP/3).
    pub fn isBinaryFramed(): bool {
        return _ == Version.Http2_0 || _ == Version.Http3_0;
    }
}
