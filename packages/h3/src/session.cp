import { sha256 } from "cap:crypto";
import { Base64Encoder, Base64Decoder } from "cap:encoding";
import { H3Err } from "./error.cp";
import { H3Event } from "./event.cp";
import { CookieSerializeOptions, SameSite, getCookie, setCookie, deleteCookie } from "./cookie.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct SessionConfig {
    pub name: []const u8 = "h3",
    pub password: []const u8 = "",
    pub max_age: i64? = 86400,
    pub cookie_path: []const u8 = "/",
    pub http_only: bool = true,
    pub secure: bool = false,
    pub same_site: SameSite = SameSite.Lax,
}

pub struct SessionEntry {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct Session {
    pub id: []u8 = "",
    pub created_at: i64 = 0,
    pub data: std.ArrayList(SessionEntry) = std.ArrayList(SessionEntry).empty,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8, created_at: i64): !Session {
        return Session{
            id: try unsafe { allocator.dupe(u8, id) },
            created_at: created_at,
            data: std.ArrayList(SessionEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        for (e of _.data.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.value); }
        }
        _.data.deinit(allocator);
        _.id = "";
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (i of 0.._.data.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.data.items[idx].key, key)) {
                unsafe { allocator.free(_.data.items[idx].value); }
                _.data.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.data.append(allocator, SessionEntry{ key: k, value: v });
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (e of _.data.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (e of _.data.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.value); }
        }
        _.data.clearRetainingCapacity();
    }

    pub fn serializePayload(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const head = try std.fmt.allocPrint(allocator, "{s}|{d}", .{ _.id, _.created_at });
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(head);
        for (e of _.data.items) {
            try out.appendByte('\n');
            try out.appendSlice(e.key);
            try out.appendByte('=');
            try out.appendSlice(e.value);
        }
        return try out.toOwnedSlice();
    }

    pub static fn deserializePayload(allocator: std.mem.Allocator, payload: []const u8): !Session {
        let it = std.mem.splitScalar(u8, payload, '\n');
        const head = it.next() orelse return H3Err.InvalidSession;
        const bar = std.mem.indexOfScalar(u8, head, '|') orelse return H3Err.InvalidSession;
        const id = head[0..bar];
        const ts = std.fmt.parseInt(i64, head[bar + 1 ..], 10) catch return H3Err.InvalidSession;
        let sess = try Session.init(allocator, id, ts);
        errdefer sess.deinit(allocator);
        while (line := it.next()) {
            if (line.len == 0) continue;
            if (eq := std.mem.indexOfScalar(u8, line, '=')) {
                try sess.set(allocator, line[0..eq], line[eq + 1 ..]);
            }
        }
        return sess;
    }
}

fn computeSessionMacHex(allocator: std.mem.Allocator, password: []const u8, payload: []const u8): ![]u8 {
    const inner_in = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ password, payload });
    defer { unsafe { allocator.free(inner_in); } }
    const h1 = sha256(inner_in);
    const outer_in = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ password, h1 });
    defer { unsafe { allocator.free(outer_in); } }
    const h2 = sha256(outer_in);
    return try unsafe { allocator.dupe(u8, h2) };
}

/// Seal a session into an authenticated `base64(payload).hex(mac)` token.
pub fn sealSession(allocator: std.mem.Allocator, sess: *const Session, password: []const u8): ![]u8 {
    if (password.len < 8) return H3Err.InvalidSession;
    const payload = try sess.serializePayload(allocator);
    defer { unsafe { allocator.free(payload); } }

    const b64_len = std.base64.standard.Encoder.calcSize(payload.len);
    let b64_buf = try unsafe { allocator.alloc(u8, b64_len) };
    defer { unsafe { allocator.free(b64_buf); } }
    const enc = std.base64.standard.Encoder.encode(b64_buf, payload);

    const mac_hex = try computeSessionMacHex(allocator, password, payload);
    defer { unsafe { allocator.free(mac_hex); } }
    return try std.fmt.allocPrint(allocator, "{s}.{s}", .{ enc, mac_hex });
}

/// Verify and unseal a session token.
pub fn unsealSession(allocator: std.mem.Allocator, token: []const u8, password: []const u8): !Session {
    if (password.len < 8) return H3Err.InvalidSession;
    const dot = std.mem.indexOfScalar(u8, token, '.') orelse return H3Err.InvalidSession;
    const b64_part = token[0..dot];
    const mac_part = token[dot + 1 ..];
    if (mac_part.len != 64) return H3Err.InvalidSession;

    const dec_len = std.base64.standard.Decoder.calcSizeForSlice(b64_part) catch return H3Err.InvalidSession;
    let dec_buf = try unsafe { allocator.alloc(u8, dec_len) };
    defer { unsafe { allocator.free(dec_buf); } }
    std.base64.standard.Decoder.decode(dec_buf, b64_part) catch return H3Err.InvalidSession;
    const payload = dec_buf;

    const expected_mac = try computeSessionMacHex(allocator, password, payload);
    defer { unsafe { allocator.free(expected_mac); } }
    if (expected_mac.len != mac_part.len) return H3Err.InvalidSession;
    // Constant-time comparison
    let diff: u8 = 0;
    for (i of 0..expected_mac.len) {
        const idx = @as(usize, @intCast(i));
        diff |= expected_mac[idx] ^ mac_part[idx];
    }
    if (diff != 0) return H3Err.InvalidSession;
    return try Session.deserializePayload(allocator, payload);
}

pub fn getSession(allocator: std.mem.Allocator, event: *const H3Event, config: SessionConfig): !Session {
    if (cookie_val := try getCookie(allocator, event, config.name)) {
        defer { unsafe { allocator.free(cookie_val); } }
        const unsealed: Session? = unsealSession(allocator, cookie_val, config.password) catch null;
        if (s := unsealed) return s;
    }
    return try Session.init(allocator, "sess-1", 0);
}

pub fn updateSession(
    event: *H3Event,
    allocator: std.mem.Allocator,
    config: SessionConfig,
    sess: *const Session,
): !void {
    const sealed = try sealSession(allocator, sess, config.password);
    defer { unsafe { allocator.free(sealed); } }
    try setCookie(event, allocator, config.name, sealed, CookieSerializeOptions{
        path: config.cookie_path,
        max_age: config.max_age,
        http_only: config.http_only,
        secure: config.secure,
        same_site: config.same_site,
    });
}

pub fn clearSession(event: *H3Event, allocator: std.mem.Allocator, config: SessionConfig): !void {
    try deleteCookie(event, allocator, config.name, CookieSerializeOptions{
        path: config.cookie_path,
        http_only: config.http_only,
        secure: config.secure,
        same_site: config.same_site,
    });
}
