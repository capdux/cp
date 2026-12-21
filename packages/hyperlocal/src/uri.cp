// hyperlocal/src/uri.cp — Unix Domain Socket URI construction and parsing
const std = @import("std");
import { Hex } from "cap:encoding";

pub const HyperlocalError = error {
    InvalidScheme,
    MissingHost,
    InvalidHexHost,
    InvalidPath,
    InvalidUri,
    SocketPathTooLong,
    ConnectFailed,
    BindFailed,
    AcceptFailed,
    IoFailed,
    HttpParseFailed,
    ConnectionClosed,
};

/// Parsed URI representation analogous to `hyper::Uri`.
pub struct HyperUri {
    raw: []const u8,
    scheme_end: usize,
    host_start: usize,
    host_end: usize,
    path_start: usize,
    owned: bool,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !HyperUri {
        const scheme_sep = std.mem.indexOf(u8, input, "://") orelse return HyperlocalError.InvalidUri;
        if (scheme_sep == 0) return HyperlocalError.InvalidUri;
        const after_scheme = scheme_sep + 3;
        const rest = input[after_scheme..];
        const slash_rel = std.mem.indexOfScalar(u8, rest, '/');
        const auth_end = if (slash_rel != null) after_scheme + slash_rel.? else input.len;
        const authority = input[after_scheme..auth_end];
        if (authority.len == 0) return HyperlocalError.MissingHost;
        const colon_rel = std.mem.indexOfScalar(u8, authority, ':');
        const host_end = if (colon_rel != null) after_scheme + colon_rel.? else auth_end;
        return HyperUri {
            raw: try unsafe { alloc.dupe(u8, input) },
            scheme_end: scheme_sep,
            host_start: after_scheme,
            host_end: host_end,
            path_start: auth_end,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.raw.len > 0) {
            unsafe { alloc.free(_.raw); }
            _.raw = "";
            _.owned = false;
        }
    }

    pub fn schemeStr(): ([]const u8)? {
        if (_.scheme_end == 0) return null;
        return _.raw[0.._.scheme_end];
    }

    pub fn host(): ([]const u8)? {
        if (_.host_end <= _.host_start) return null;
        return _.raw[_.host_start.._.host_end];
    }

    pub fn pathAndQuery(): []const u8 {
        if (_.path_start >= _.raw.len) return "/";
        return _.raw[_.path_start..];
    }

    pub fn asStr(): []const u8 { return _.raw; }
    pub fn eql(other: HyperUri): bool { return std.mem.eql(u8, _.raw, other.raw); }
}

/// Convenience type that constructs Unix Domain Socket URIs (`unix://<hex-path>:0<path>`).
pub struct Uri {
    hyper_uri: HyperUri,

    pub static fn new(alloc: std.mem.Allocator, socket: []const u8, req_path: []const u8): !Uri {
        if (socket.len == 0) return HyperlocalError.InvalidPath;
        const hex_host = try Hex.encodeAlloc(alloc, socket);
        defer { unsafe { alloc.free(hex_host); } }
        const norm_path = if (req_path.len == 0) "/" else req_path;
        const full = try std.fmt.allocPrint(alloc, "unix://{s}:0{s}", .{ hex_host, norm_path });
        defer { unsafe { alloc.free(full); } }
        return Uri { hyper_uri: try HyperUri.parse(alloc, full) };
    }

    pub fn intoHyperUri(*_): HyperUri {
        const out = _.hyper_uri;
        _.hyper_uri.owned = false;
        _.hyper_uri.raw = "";
        return out;
    }

    pub fn asHyperUri(): HyperUri { return _.hyper_uri; }
    pub fn asStr(): []const u8 { return _.hyper_uri.asStr(); }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hyper_uri.deinit(alloc); }
}
