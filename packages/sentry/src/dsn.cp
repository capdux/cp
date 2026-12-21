// Sentry DSN parsing, envelope/store endpoint construction, and X-Sentry-Auth header formatting.
// Mirrors `sentry-types` DSN / Auth / Scheme used throughout `crates.io/sentry@0.49.6`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, trim } from "cap:ascii";

pub const SENTRY_PROTOCOL_VERSION: u16 = 7;
pub const DEFAULT_SDK_NAME: []const u8 = "sentry.cp";
pub const DEFAULT_SDK_VERSION: []const u8 = "0.49.6";
pub const DEFAULT_USER_AGENT: []const u8 = "sentry.cp/0.49.6";

/// URL scheme supported by a Sentry DSN.
pub enum Scheme {
    Http,
    Https,

    pub static fn fromStr(s: []const u8): Scheme? {
        if (eqIgnoreCase(s, "http")) return Scheme.Http;
        if (eqIgnoreCase(s, "https")) return Scheme.Https;
        return null;
    }

    pub fn asStr(): []const u8 {
        return if (_ == Scheme.Http) "http" else "https";
    }

    pub fn defaultPort(): u16 {
        return if (_ == Scheme.Http) 80 else 443;
    }
}

/// Errors returned when parsing a Sentry DSN string.
pub enum DsnError {
    None,
    InvalidScheme,
    InvalidUrl,
    NoHost,
    NoProjectId,
    NoPublicKey,
    InvalidPort,

    pub fn message(): []const u8 {
        if (_ == DsnError.None) return "ok";
        if (_ == DsnError.InvalidScheme) return "invalid DSN scheme (expected http or https)";
        if (_ == DsnError.InvalidUrl) return "invalid DSN URL";
        if (_ == DsnError.NoHost) return "DSN missing host";
        if (_ == DsnError.NoProjectId) return "DSN missing project ID";
        if (_ == DsnError.NoPublicKey) return "DSN missing public key";
        return "DSN has invalid port";
    }
}

/// Authentication metadata derived from a `Dsn` for the `X-Sentry-Auth` HTTP header.
pub struct Auth {
    pub public_key: []const u8,
    pub secret_key: ([]const u8)?,
    pub client_agent: ([]const u8)?,
    pub timestamp: i64?,
    pub version: u16,

    /// Format the `X-Sentry-Auth` header value.
    pub fn toHeaderString(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);

        try buf.appendSlice("Sentry sentry_key=");
        try buf.appendSlice(_.public_key);
        try buf.appendSlice(", sentry_version=");
        let ver_buf: [16]u8 = undefined;
        try buf.appendSlice(std.fmt.bufPrint(&ver_buf, "{d}", .{_.version}) catch "7");

        if (sec := _.secret_key) {
            if (sec.len > 0) {
                try buf.appendSlice(", sentry_secret=");
                try buf.appendSlice(sec);
            }
        }
        if (agent := _.client_agent) {
            if (agent.len > 0) {
                try buf.appendSlice(", sentry_client=");
                try buf.appendSlice(agent);
            }
        }
        if (ts := _.timestamp) {
            try buf.appendSlice(", sentry_timestamp=");
            let ts_buf: [32]u8 = undefined;
            try buf.appendSlice(std.fmt.bufPrint(&ts_buf, "{d}", .{ts}) catch "0");
        }
        return try buf.toOwnedSlice();
    }
}

pub struct DsnParseResult {
    pub ok: bool,
    pub dsn: Dsn,
    pub err: DsnError,
}

fn dsnFail(alloc: std.mem.Allocator, err: DsnError): DsnParseResult {
    return DsnParseResult { ok: false, dsn: Dsn.empty(alloc), err: err };
}

/// Parsed Sentry Data Source Name (DSN):
/// `{PROTOCOL}://{PUBLIC_KEY}[:{SECRET_KEY}]@{HOST}[:{PORT}]{PATH}/{PROJECT_ID}`
pub struct Dsn {
    pub alloc: std.mem.Allocator,
    pub scheme: Scheme,
    pub public_key: []u8,
    pub secret_key: ([]u8)?,
    pub host: []u8,
    pub port: u16,
    pub path: []u8,
    pub project_id: []u8,

    pub static fn empty(alloc: std.mem.Allocator): Dsn {
        return Dsn {
            alloc: alloc,
            scheme: Scheme.Https,
            public_key: &.{},
            secret_key: null,
            host: &.{},
            port: 443,
            path: &.{},
            project_id: &.{},
        };
    }

    pub fn deinit(*_) {
        if (_.public_key.len > 0) unsafe { _.alloc.free(_.public_key); }
        if (sec := _.secret_key) {
            if (sec.len > 0) unsafe { _.alloc.free(sec); }
        }
        if (_.host.len > 0) unsafe { _.alloc.free(_.host); }
        if (_.path.len > 0) unsafe { _.alloc.free(_.path); }
        if (_.project_id.len > 0) unsafe { _.alloc.free(_.project_id); }
        _.public_key = &.{};
        _.secret_key = null;
        _.host = &.{};
        _.path = &.{};
        _.project_id = &.{};
    }

    pub fn clone(alloc: std.mem.Allocator): !Dsn {
        const pub_copy = try unsafe { alloc.dupe(u8, _.public_key) };
        errdefer { unsafe { alloc.free(pub_copy); } }
        let sec_copy: ([]u8)? = null;
        if (s := _.secret_key) sec_copy = try unsafe { alloc.dupe(u8, s) };
        errdefer if (s := sec_copy) unsafe { alloc.free(s); }
        const host_copy = try unsafe { alloc.dupe(u8, _.host) };
        errdefer { unsafe { alloc.free(host_copy); } }
        const path_copy = try unsafe { alloc.dupe(u8, _.path) };
        errdefer { unsafe { alloc.free(path_copy); } }
        const proj_copy = try unsafe { alloc.dupe(u8, _.project_id) };
        return Dsn {
            alloc: alloc, scheme: _.scheme, public_key: pub_copy, secret_key: sec_copy,
            host: host_copy, port: _.port, path: path_copy, project_id: proj_copy,
        };
    }

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): DsnParseResult {
        const trimmed = trim(raw);
        if (trimmed.len == 0) return dsnFail(alloc, DsnError.InvalidUrl);

        const scheme_sep = std.mem.indexOf(u8, trimmed, "://") orelse return dsnFail(alloc, DsnError.InvalidScheme);
        const scheme = Scheme.fromStr(trimmed[0..scheme_sep]) orelse return dsnFail(alloc, DsnError.InvalidScheme);
        const after_scheme = trimmed[scheme_sep + 3 ..];

        let end_idx: usize = after_scheme.len;
        if (q := std.mem.indexOfScalar(u8, after_scheme, '?')) {
            if (q < end_idx) end_idx = q;
        }
        if (h := std.mem.indexOfScalar(u8, after_scheme, '#')) {
            if (h < end_idx) end_idx = h;
        }
        const core = after_scheme[0..end_idx];

        const path_start = std.mem.indexOfScalar(u8, core, '/') orelse return dsnFail(alloc, DsnError.NoProjectId);
        const authority = core[0..path_start];
        const full_path = core[path_start..];

        const at_idx = std.mem.lastIndexOfScalar(u8, authority, '@') orelse return dsnFail(alloc, DsnError.NoPublicKey);
        const userinfo = authority[0..at_idx];
        const hostport = authority[at_idx + 1 ..];
        if (userinfo.len == 0) return dsnFail(alloc, DsnError.NoPublicKey);

        let pub_slice: []const u8 = userinfo;
        let sec_slice: ([]const u8)? = null;
        if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
            pub_slice = userinfo[0..colon];
            const sec = userinfo[colon + 1 ..];
            if (sec.len > 0) sec_slice = sec;
        }
        if (pub_slice.len == 0) return dsnFail(alloc, DsnError.NoPublicKey);
        if (hostport.len == 0) return dsnFail(alloc, DsnError.NoHost);

        let host_slice: []const u8 = hostport;
        let port: u16 = scheme.defaultPort();
        if (hostport[0] == '[') {
            const close_idx: usize = std.mem.indexOfScalar(u8, hostport, ']') orelse return dsnFail(alloc, DsnError.NoHost);
            host_slice = hostport[0 .. close_idx + 1];
            if (close_idx + 1 < hostport.len) {
                if (hostport[close_idx + 1] != ':') return dsnFail(alloc, DsnError.InvalidPort);
                port = std.fmt.parseInt(u16, hostport[close_idx + 2 ..], 10) catch return dsnFail(alloc, DsnError.InvalidPort);
            }
        } else if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            host_slice = hostport[0..colon];
            const port_str = hostport[colon + 1 ..];
            if (port_str.len == 0) return dsnFail(alloc, DsnError.InvalidPort);
            port = std.fmt.parseInt(u16, port_str, 10) catch return dsnFail(alloc, DsnError.InvalidPort);
        }
        if (host_slice.len == 0) return dsnFail(alloc, DsnError.NoHost);

        let stripped = full_path;
        while (stripped.len > 1 && stripped[stripped.len - 1] == '/') {
            stripped = stripped[0 .. stripped.len - 1];
        }
        const last_slash = std.mem.lastIndexOfScalar(u8, stripped, '/') orelse return dsnFail(alloc, DsnError.NoProjectId);
        const proj_slice = stripped[last_slash + 1 ..];
        if (proj_slice.len == 0) return dsnFail(alloc, DsnError.NoProjectId);
        const prefix_path = stripped[0 .. last_slash + 1];

        const pub_owned = unsafe { alloc.dupe(u8, pub_slice) } catch return dsnFail(alloc, DsnError.InvalidUrl);
        let sec_owned: ([]u8)? = null;
        if (s := sec_slice) {
            sec_owned = unsafe { alloc.dupe(u8, s) } catch {
                unsafe { alloc.free(pub_owned); }
                return dsnFail(alloc, DsnError.InvalidUrl);
            };
        }
        const host_owned = unsafe { alloc.dupe(u8, host_slice) } catch {
            unsafe { alloc.free(pub_owned); }
            if (s := sec_owned) unsafe { alloc.free(s); }
            return dsnFail(alloc, DsnError.InvalidUrl);
        };
        const path_owned = unsafe { alloc.dupe(u8, prefix_path) } catch {
            unsafe { alloc.free(pub_owned); }
            if (s := sec_owned) unsafe { alloc.free(s); }
            unsafe { alloc.free(host_owned); }
            return dsnFail(alloc, DsnError.InvalidUrl);
        };
        const proj_owned = unsafe { alloc.dupe(u8, proj_slice) } catch {
            unsafe { alloc.free(pub_owned); }
            if (s := sec_owned) unsafe { alloc.free(s); }
            unsafe { alloc.free(host_owned); }
            unsafe { alloc.free(path_owned); }
            return dsnFail(alloc, DsnError.InvalidUrl);
        };

        return DsnParseResult {
            ok: true,
            dsn: Dsn {
                alloc: alloc, scheme: scheme, public_key: pub_owned, secret_key: sec_owned,
                host: host_owned, port: port, path: path_owned, project_id: proj_owned,
            },
            err: DsnError.None,
        };
    }

    pub fn toAuth(client_agent: ([]const u8)?): Auth {
        let sec: ([]const u8)? = null;
        if (s := _.secret_key) sec = s;
        return Auth {
            public_key: _.public_key, secret_key: sec, client_agent: client_agent,
            timestamp: null, version: SENTRY_PROTOCOL_VERSION,
        };
    }

    pub fn envelopeApiUrl(alloc: std.mem.Allocator): ![]u8 {
        return try _.buildEndpointUrl(alloc, "envelope");
    }

    pub fn storeApiUrl(alloc: std.mem.Allocator): ![]u8 {
        return try _.buildEndpointUrl(alloc, "store");
    }

    fn buildEndpointUrl(alloc: std.mem.Allocator, endpoint: []const u8): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(_.scheme.asStr());
        try buf.appendSlice("://");
        try buf.appendSlice(_.host);
        if (_.port != _.scheme.defaultPort()) {
            try buf.appendByte(':');
            let pbuf: [16]u8 = undefined;
            try buf.appendSlice(std.fmt.bufPrint(&pbuf, "{d}", .{_.port}) catch "");
        }
        try buf.appendSlice(if (_.path.len > 0) _.path else "/");
        try buf.appendSlice("api/");
        try buf.appendSlice(_.project_id);
        try buf.appendByte('/');
        try buf.appendSlice(endpoint);
        try buf.appendByte('/');
        return try buf.toOwnedSlice();
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(_.scheme.asStr());
        try buf.appendSlice("://");
        try buf.appendSlice(_.public_key);
        if (sec := _.secret_key) {
            try buf.appendByte(':');
            try buf.appendSlice(sec);
        }
        try buf.appendByte('@');
        try buf.appendSlice(_.host);
        if (_.port != _.scheme.defaultPort()) {
            try buf.appendByte(':');
            let pbuf: [16]u8 = undefined;
            try buf.appendSlice(std.fmt.bufPrint(&pbuf, "{d}", .{_.port}) catch "");
        }
        try buf.appendSlice(if (_.path.len > 0) _.path else "/");
        try buf.appendSlice(_.project_id);
        return try buf.toOwnedSlice();
    }
}
