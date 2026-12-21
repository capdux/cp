// googleapis-common/src/http2.cp — HTTP/2 Session Pool, Pseudo-Headers & AuthPlus Credential Manager
const std = @import("std");
import { strEq } from "cap:ascii";
import { HeaderEntry, PreparedRequest } from "./schema.cp";

pub const HTTP2_HEADER_METHOD: []const u8 = ":method";
pub const HTTP2_HEADER_PATH: []const u8 = ":path";
pub const HTTP2_HEADER_STATUS: []const u8 = ":status";
pub const HTTP2_HEADER_CONTENT_TYPE: []const u8 = "content-type";
pub const HTTP2_HEADER_CONTENT_ENCODING: []const u8 = "content-encoding";

pub fn validateStatus(status: u16): bool {
    return status >= 200 && status < 300;
}

pub struct Http2Session {
    pub host: []u8,
    pub active_streams: usize = 0,
    pub closed: bool = false,
    pub last_used_ms: i64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.host); }
    }
}

pub struct Http2SessionPool {
    pub sessions: std.ArrayList(Http2Session) = .empty,
    pub idle_timeout_ms: i64 = 5000,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            _.sessions.items[i].deinit(allocator);
            i += 1;
        }
        _.sessions.deinit(allocator);
    }

    pub fn getOrCreateSession(*_, allocator: std.mem.Allocator, host: []const u8, now_ms: i64): !*Http2Session {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (strEq(_.sessions.items[i].host, host) && !_.sessions.items[i].closed) {
                _.sessions.items[i].last_used_ms = now_ms;
                return &_.sessions.items[i];
            }
            i += 1;
        }
        try _.sessions.append(allocator, Http2Session{
            host: try unsafe { allocator.dupe(u8, host) },
            last_used_ms: now_ms,
        });
        return &_.sessions.items[_.sessions.items.len - 1];
    }

    pub fn closeSession(*_, host: []const u8): bool {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (strEq(_.sessions.items[i].host, host) && !_.sessions.items[i].closed) {
                _.sessions.items[i].closed = true;
                _.sessions.items[i].active_streams = 0;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeSessionCount(): usize {
        let count: usize = 0;
        for (s of _.sessions.items) {
            if (!s.closed) count += 1;
        }
        return count;
    }

    pub fn evictIdle(*_, now_ms: i64): usize {
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (!_.sessions.items[i].closed && _.sessions.items[i].active_streams == 0) {
                if ((now_ms - _.sessions.items[i].last_used_ms) >= _.idle_timeout_ms) {
                    _.sessions.items[i].closed = true;
                    evicted += 1;
                }
            }
            i += 1;
        }
        return evicted;
    }
}

pub fn buildHttp2Headers(
    allocator: std.mem.Allocator,
    req: *const PreparedRequest,
    response_type: []const u8,
): !std.ArrayList(HeaderEntry) {
    const uri = std.Uri.parse(req.url) catch return error.InvalidUrlTemplate;
    const path_raw = switch (uri.path) {
        .raw => |s| s,
        .percent_encoded => |s| s,
    };
    let path_with_qs: []u8 = undefined;
    if (q := uri.query) {
        const q_raw = switch (q) {
            .raw => |s| s,
            .percent_encoded => |s| s,
        };
        path_with_qs = try std.fmt.allocPrint(allocator, "{s}?{s}", .{ if (path_raw.len == 0) "/" else path_raw, q_raw });
    } else {
        path_with_qs = try unsafe { allocator.dupe(u8, if (path_raw.len == 0) "/" else path_raw) };
    }

    let out: std.ArrayList(HeaderEntry) = .empty;
    errdefer {
        for (h of out.items) {
            unsafe { allocator.free(h.name); }
            unsafe { allocator.free(h.value); }
        }
        out.deinit(allocator);
    }

    try out.append(allocator, HeaderEntry{
        name: try unsafe { allocator.dupe(u8, HTTP2_HEADER_METHOD) },
        value: try unsafe { allocator.dupe(u8, req.method) },
    });
    try out.append(allocator, HeaderEntry{
        name: try unsafe { allocator.dupe(u8, HTTP2_HEADER_PATH) },
        value: path_with_qs,
    });

    let has_content_type = false;
    for (h of req.headers.items) {
        if (std.ascii.eqlIgnoreCase(h.name, HTTP2_HEADER_CONTENT_TYPE)) has_content_type = true;
        try out.append(allocator, HeaderEntry{
            name: try unsafe { allocator.dupe(u8, h.name) },
            value: try unsafe { allocator.dupe(u8, h.value) },
        });
    }
    if (!has_content_type && !strEq(response_type, "text")) {
        try out.append(allocator, HeaderEntry{
            name: try unsafe { allocator.dupe(u8, HTTP2_HEADER_CONTENT_TYPE) },
            value: try unsafe { allocator.dupe(u8, "application/json") },
        });
    }
    return out;
}

pub enum AuthKind {
    None,
    ApiKey,
    OAuth2,
    JwtServiceAccount,
    ComputeMetadata,
    ExternalAccount,
}

pub struct AuthPlus {
    pub kind: AuthKind = .None,
    pub access_token: ([]const u8)? = null,
    pub api_key: ([]const u8)? = null,
    pub project_id: ([]const u8)? = null,
    pub quota_project_id: ([]const u8)? = null,
    pub scopes: []const []const u8 = &.{},

    pub static fn withOAuth2Token(token: []const u8, project_id: ([]const u8)?): AuthPlus {
        return AuthPlus{ kind: .OAuth2, access_token: token, project_id: project_id };
    }

    pub static fn withApiKey(api_key: []const u8): AuthPlus {
        return AuthPlus{ kind: .ApiKey, api_key: api_key };
    }

    pub static fn withServiceAccount(token: []const u8, project_id: []const u8, scopes: []const []const u8): AuthPlus {
        return AuthPlus{ kind: .JwtServiceAccount, access_token: token, project_id: project_id, scopes: scopes };
    }

    pub fn getRequestHeaders(allocator: std.mem.Allocator): !std.ArrayList(HeaderEntry) {
        let out: std.ArrayList(HeaderEntry) = .empty;
        errdefer {
            for (h of out.items) {
                unsafe { allocator.free(h.name); }
                unsafe { allocator.free(h.value); }
            }
            out.deinit(allocator);
        }
        if (tok := _.access_token) {
            try out.append(allocator, HeaderEntry{
                name: try unsafe { allocator.dupe(u8, "Authorization") },
                value: try std.fmt.allocPrint(allocator, "Bearer {s}", .{tok}),
            });
        }
        if (qp := _.quota_project_id) {
            try out.append(allocator, HeaderEntry{
                name: try unsafe { allocator.dupe(u8, "x-goog-user-project") },
                value: try unsafe { allocator.dupe(u8, qp) },
            });
        }
        return out;
    }
}
