// Cookie parsing, HMAC-SHA256 cookie signing/unsigning, CookieJar, and CookieAssertion for supertest.
import { eqIgnoreCase, trim } from "cap:ascii";
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ResponseData, SupertestError } from "./types.cp";

pub struct CookieOptions {
    domain: ([]const u8)? = null,
    path: ([]const u8)? = null,
    expires: ([]const u8)? = null,
    max_age: i64? = null,
    secure: bool = false,
    http_only: bool = false,
    same_site: ([]const u8)? = null,
}

pub struct ParsedCookie {
    allocator: std.mem.Allocator,
    name: []u8,
    value: []u8,
    domain: ([]u8)? = null,
    path: ([]u8)? = null,
    expires: ([]u8)? = null,
    max_age: i64? = null,
    secure: bool = false,
    http_only: bool = false,
    same_site: ([]u8)? = null,

    pub fn freeOwned() {
        unsafe { _.allocator.free(_.name); }
        unsafe { _.allocator.free(_.value); }
        if (d := _.domain) unsafe { _.allocator.free(d); }
        if (p := _.path) unsafe { _.allocator.free(p); }
        if (e := _.expires) unsafe { _.allocator.free(e); }
        if (s := _.same_site) unsafe { _.allocator.free(s); }
    }

    pub fn deinit(*_) {
        _.freeOwned();
    }

    pub fn matchesOptions(expected: CookieOptions): bool {
        if (d := expected.domain) {
            const actual = _.domain orelse return false;
            if (!eqIgnoreCase(actual, d)) return false;
        }
        if (p := expected.path) {
            const actual = _.path orelse return false;
            if (!std.mem.eql(u8, actual, p)) return false;
        }
        if (e := expected.expires) {
            const actual = _.expires orelse return false;
            if (!std.mem.eql(u8, actual, e)) return false;
        }
        if (ma := expected.max_age) {
            const actual = _.max_age orelse return false;
            if (actual != ma) return false;
        }
        if (expected.secure and !_.secure) return false;
        if (expected.http_only and !_.http_only) return false;
        if (ss := expected.same_site) {
            const actual = _.same_site orelse return false;
            if (!eqIgnoreCase(actual, ss)) return false;
        }
        return true;
    }
}

/// Parse a single Set-Cookie header value into name, value, and attributes.
pub fn parseSetCookie(allocator: std.mem.Allocator, header: []const u8): !ParsedCookie? {
    let it = std.mem.splitScalar(u8, header, ';');
    const first_raw = it.next() orelse return null;
    const first = trim(first_raw);
    const eq = std.mem.indexOfScalar(u8, first, '=') orelse return null;
    const name = trim(first[0..eq]);
    const val = trim(first[eq + 1 ..]);
    if (name.len == 0) return null;

    let cookie = ParsedCookie{
        .allocator = allocator,
        .name = try unsafe { allocator.dupe(u8, name) },
        .value = try unsafe { allocator.dupe(u8, val) },
    };
    errdefer cookie.deinit();

    while (part_raw := it.next()) {
        const part = trim(part_raw);
        if (part.len == 0) continue;
        if (aeq := std.mem.indexOfScalar(u8, part, '=')) {
            const k = trim(part[0..aeq]);
            const v = trim(part[aeq + 1 ..]);
            if (eqIgnoreCase(k, "Domain")) {
                if (old := cookie.domain) unsafe { allocator.free(old); }
                cookie.domain = try unsafe { allocator.dupe(u8, v) };
            } else if (eqIgnoreCase(k, "Path")) {
                if (old := cookie.path) unsafe { allocator.free(old); }
                cookie.path = try unsafe { allocator.dupe(u8, v) };
            } else if (eqIgnoreCase(k, "Expires")) {
                if (old := cookie.expires) unsafe { allocator.free(old); }
                cookie.expires = try unsafe { allocator.dupe(u8, v) };
            } else if (eqIgnoreCase(k, "Max-Age")) {
                cookie.max_age = std.fmt.parseInt(i64, v, 10) catch null;
            } else if (eqIgnoreCase(k, "SameSite")) {
                if (old := cookie.same_site) unsafe { allocator.free(old); }
                cookie.same_site = try unsafe { allocator.dupe(u8, v) };
            }
        } else {
            if (eqIgnoreCase(part, "Secure")) {
                cookie.secure = true;
            } else if (eqIgnoreCase(part, "HttpOnly")) {
                cookie.http_only = true;
            }
        }
    }

    return cookie;
}

/// Sign a cookie value using HMAC-SHA256 + base64 (compatible with cookie-signature: `s:<val>.<sig>`).
pub fn signCookieValue(allocator: std.mem.Allocator, val: []const u8, secret: []const u8): ![]u8 {
    let mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, val, secret);
    let b64_buf: [44]u8 = undefined;
    const encoded = std.base64.standard_no_pad.Encoder.encode(&b64_buf, &mac);
    return std.fmt.allocPrint(allocator, "s:{s}.{s}", .{ val, encoded });
}

/// Verify and unsign a signed cookie value (`s:<val>.<sig>`). Returns the original value if valid.
pub fn unsignCookieValue(allocator: std.mem.Allocator, signed_val: []const u8, secret: []const u8): !([]u8)? {
    if (!std.mem.startsWith(u8, signed_val, "s:")) return null;
    const rest = signed_val[2..];
    const dot = std.mem.lastIndexOfScalar(u8, rest, '.') orelse return null;
    const raw_val = rest[0..dot];
    const expected = try signCookieValue(allocator, raw_val, secret);
    defer { unsafe { allocator.free(expected); } }
    if (expected.len != signed_val.len) return null;
    let diff: u8 = 0;
    for (i of 0..expected.len) {
        diff |= expected[i] ^ signed_val[i];
    }
    if (diff != 0) return null;
    return try unsafe { allocator.dupe(u8, raw_val) };
}

/// Stateful CookieJar used by TestAgent to persist cookies across requests.
pub struct CookieJar {
    allocator: std.mem.Allocator,
    cookies: std.ArrayListUnmanaged(ParsedCookie) = .empty,

    pub static fn init(allocator: std.mem.Allocator): CookieJar {
        return CookieJar{
            .allocator = allocator,
            .cookies = .empty,
        };
    }

    pub fn deinit(*_) {
        for (*c of _.cookies.items) {
            c.deinit();
        }
        _.cookies.deinit(_.allocator);
    }

    pub fn clear(*_) {
        for (*c of _.cookies.items) {
            c.deinit();
        }
        _.cookies.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.cookies.items.len;
    }

    pub fn saveFromResponse(*_, res: *const ResponseData): !void {
        for (h of res.headers.items) {
            if (!eqIgnoreCase(h.name, "Set-Cookie")) continue;
            const parsed_opt = try parseSetCookie(_.allocator, h.value);
            if (parsed := parsed_opt) {
                try _.upsert(parsed);
            }
        }
    }

    pub fn upsert(*_, cookie: ParsedCookie): !void {
        // Max-Age <= 0 removes cookie
        if (ma := cookie.max_age) {
            if (ma <= 0) {
                _.remove(cookie.name);
                cookie.freeOwned();
                return;
            }
        }
        for (i of 0.._.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name, cookie.name)) {
                _.cookies.items[i].deinit();
                _.cookies.items[i] = cookie;
                return;
            }
        }
        try _.cookies.append(_.allocator, cookie);
    }

    pub fn remove(*_, name: []const u8) {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name, name)) {
                let removed = _.cookies.orderedRemove(i);
                removed.deinit();
                return;
            }
            i += 1;
        }
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (c of _.cookies.items) {
            if (std.mem.eql(u8, c.name, name)) return c.value;
        }
        return null;
    }

    /// Serialize stored cookies into a `Cookie` request header string (`a=1; b=2`).
    pub fn toCookieHeader(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        for (i of 0.._.cookies.items.len) {
            if (i > 0) try out.appendSlice("; ");
            try out.appendSlice(_.cookies.items[i].name);
            try out.appendByte('=');
            try out.appendSlice(_.cookies.items[i].value);
        }
        return out.toOwnedSlice();
    }
}

pub enum CookieRuleKind {
    Set,
    NotSet,
    Contain,
    NotContain,
    SetSigned,
}

pub struct CookieRule {
    kind: CookieRuleKind,
    name: []const u8,
    expected_value: ([]const u8)? = null,
    options: CookieOptions = CookieOptions{},
}

/// Chainable cookie assertion builder matching supertest's `supertest.cookies` API.
pub struct CookieAssertion {
    allocator: std.mem.Allocator,
    secrets: std.ArrayListUnmanaged([]const u8) = .empty,
    rules: std.ArrayListUnmanaged(CookieRule) = .empty,

    pub static fn init(allocator: std.mem.Allocator): CookieAssertion {
        return CookieAssertion{
            .allocator = allocator,
            .secrets = .empty,
            .rules = .empty,
        };
    }

    pub fn deinit(*_) {
        _.secrets.deinit(_.allocator);
        _.rules.deinit(_.allocator);
    }

    pub fn addSecret(*_, secret: []const u8): !void {
        try _.secrets.append(_.allocator, secret);
    }

    pub fn set(*_, name: []const u8, value: ([]const u8)?, opts: CookieOptions): !void {
        try _.rules.append(_.allocator, CookieRule{
            .kind = CookieRuleKind.Set,
            .name = name,
            .expected_value = value,
            .options = opts,
        });
    }

    pub fn notSet(*_, name: []const u8): !void {
        try _.rules.append(_.allocator, CookieRule{
            .kind = CookieRuleKind.NotSet,
            .name = name,
        });
    }

    pub fn contain(*_, name: []const u8, expected_value: []const u8): !void {
        try _.rules.append(_.allocator, CookieRule{
            .kind = CookieRuleKind.Contain,
            .name = name,
            .expected_value = expected_value,
        });
    }

    pub fn notContain(*_, name: []const u8, unexpected_value: []const u8): !void {
        try _.rules.append(_.allocator, CookieRule{
            .kind = CookieRuleKind.NotContain,
            .name = name,
            .expected_value = unexpected_value,
        });
    }

    pub fn setSigned(*_, name: []const u8, expected_unsigned: []const u8, opts: CookieOptions): !void {
        try _.rules.append(_.allocator, CookieRule{
            .kind = CookieRuleKind.SetSigned,
            .name = name,
            .expected_value = expected_unsigned,
            .options = opts,
        });
    }

    /// Evaluate all accumulated cookie rules against `res`.
    pub fn verify(res: *const ResponseData): !void {
        let parsed_list: std.ArrayListUnmanaged(ParsedCookie) = .empty;
        defer {
            for (*c of parsed_list.items) c.deinit();
            parsed_list.deinit(_.allocator);
        }
        for (h of res.headers.items) {
            if (!eqIgnoreCase(h.name, "Set-Cookie")) continue;
            const parsed_opt = try parseSetCookie(_.allocator, h.value);
            if (p := parsed_opt) {
                try parsed_list.append(_.allocator, p);
            }
        }

        for (rule of _.rules.items) {
            let found_idx: usize? = null;
            for (i of 0..parsed_list.items.len) {
                if (std.mem.eql(u8, parsed_list.items[i].name, rule.name)) {
                    found_idx = @intCast(i);
                    break;
                }
            }

            switch (rule.kind) {
                CookieRuleKind.Set => {
                    const idx = found_idx orelse return SupertestError.CookieAssertionFailed;
                    const c = &parsed_list.items[idx];
                    if (ev := rule.expected_value) {
                        if (!std.mem.eql(u8, c.value, ev)) return SupertestError.CookieAssertionFailed;
                    }
                    if (!c.matchesOptions(rule.options)) return SupertestError.CookieAssertionFailed;
                },
                CookieRuleKind.NotSet => {
                    if (found_idx != null) return SupertestError.CookieAssertionFailed;
                },
                CookieRuleKind.Contain => {
                    const idx = found_idx orelse return SupertestError.CookieAssertionFailed;
                    const ev = rule.expected_value orelse return SupertestError.CookieAssertionFailed;
                    if (std.mem.indexOf(u8, parsed_list.items[idx].value, ev) == null) {
                        return SupertestError.CookieAssertionFailed;
                    }
                },
                CookieRuleKind.NotContain => {
                    if (idx := found_idx) {
                        const ev = rule.expected_value orelse "";
                        if (ev.len > 0 and std.mem.indexOf(u8, parsed_list.items[idx].value, ev) != null) {
                            return SupertestError.CookieAssertionFailed;
                        }
                    }
                },
                CookieRuleKind.SetSigned => {
                    const idx = found_idx orelse return SupertestError.CookieAssertionFailed;
                    const c = &parsed_list.items[idx];
                    if (!c.matchesOptions(rule.options)) return SupertestError.CookieAssertionFailed;
                    const expected_raw = rule.expected_value orelse return SupertestError.CookieAssertionFailed;
                    let matched = false;
                    for (sec of _.secrets.items) {
                        const unsigned_opt = try unsignCookieValue(_.allocator, c.value, sec);
                        if (unsigned_val := unsigned_opt) {
                            defer { unsafe { _.allocator.free(unsigned_val); } }
                            if (std.mem.eql(u8, unsigned_val, expected_raw)) {
                                matched = true;
                                break;
                            }
                        }
                    }
                    if (!matched) return SupertestError.CookieAssertionFailed;
                },
            }
        }
    }
}
