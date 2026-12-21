// WHATWG URL wrapper with mutable setters for bare-url (npm/bare-url@2.7.0)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toLowerByte, eqIgnoreCase, isAlpha, isAlnum, hexCharUpper } from "cap:ascii";
import {
    URL as CapUrl,
    isSpecialScheme,
    getDefaultPortForScheme,
    normalizeDefaultPort,
    isValidPortStrict,
    isValidHostStrict,
    isValidUrlStrict,
} from "cap:url";
import { BareURLSearchParams } from "./searchParams";

pub const BARE_URL_KIND_VERSION: u32 = 0;

pub fn isValidSchemeName(s: []const u8): bool {
    if (s.len == 0 || !isAlpha(s[0])) return false;
    for (i of 1..s.len) {
        const c = s[i];
        if (!isAlnum(c) && c != '+' && c != '-' && c != '.') return false;
    }
    return true;
}

pub fn stripAsciiTabNewline(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (c of input) {
        if (c == '\t' || c == '\n' || c == '\r') continue;
        try out.appendByte(c);
    }
    return out.toOwnedSlice();
}

pub fn trimC0AndSpace(input: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = input.len;
    while (start < end && input[start] <= 0x20) : (start += 1) {}
    while (end > start && input[end - 1] <= 0x20) : (end -= 1) {}
    return input[start..end];
}

pub fn encodeUserinfoComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        const must_encode = (c <= 0x20) || (c >= 0x7F) ||
            c == '/' || c == '\\' || c == '?' || c == '#' ||
            c == '@' || c == ':' || c == '"' || c == '<' ||
            c == '>' || c == '`' || c == '{' || c == '}';
        if (must_encode) {
            try out.append(allocator, '%');
            try out.append(allocator, hexCharUpper((c >> 4) & 0x0F));
            try out.append(allocator, hexCharUpper(c & 0x0F));
        } else {
            try out.append(allocator, c);
        }
    }
    return out.toOwnedSlice(allocator);
}

pub struct BareURL {
    pub allocator: std.mem.Allocator,
    pub href_buf: []u8,
    pub protocol_buf: []u8,
    pub username_buf: []u8,
    pub password_buf: []u8,
    pub hostname_buf: []u8,
    pub port_buf: []u8,
    pub pathname_buf: []u8,
    pub search_buf: []u8,
    pub hash_buf: []u8,
    pub origin_buf: []u8,
    pub params: BareURLSearchParams,

    pub static fn parse(allocator: std.mem.Allocator, input: []const u8, base: ([]const u8)?): !BareURL {
        const cleaned = try stripAsciiTabNewline(allocator, trimC0AndSpace(input));
        defer { unsafe { allocator.free(cleaned); } }

        let resolve_buf: [8192]u8 = undefined;
        let parsed: CapUrl = undefined;
        if (b := base) {
            const bclean = try stripAsciiTabNewline(allocator, trimC0AndSpace(b));
            defer { unsafe { allocator.free(bclean); } }
            parsed = CapUrl.parseWithBase(cleaned, bclean, null, &resolve_buf) catch return error.InvalidUrl;
        } else {
            parsed = CapUrl.parse(cleaned, null) catch return error.InvalidUrl;
        }

        if (parsed.protocol.len == 0) return error.InvalidUrl;

        let proto_list = OwnedBytes.init(allocator);
        for (c of parsed.protocol) {
            try proto_list.appendByte(toLowerByte(c));
        }
        if (proto_list.items.len == 0 || proto_list.items[proto_list.items.len - 1] != ':') {
            try proto_list.appendByte(':');
        }
        const proto_owned = try proto_list.toOwnedSlice();
        errdefer { unsafe { allocator.free(proto_owned); } }

        const scheme_no_colon = proto_owned[0 .. proto_owned.len - 1];
        if (!isValidSchemeName(scheme_no_colon)) return error.InvalidUrl;

        const norm_port = normalizeDefaultPort(scheme_no_colon, parsed.port);
        const user_owned = try unsafe { allocator.dupe(u8, parsed.username) };
        errdefer { unsafe { allocator.free(user_owned); } }
        const pass_owned = try unsafe { allocator.dupe(u8, parsed.password) };
        errdefer { unsafe { allocator.free(pass_owned); } }

        let host_owned = try unsafe { allocator.alloc(u8, parsed.hostname.len) };
        errdefer { unsafe { allocator.free(host_owned); } }
        for (i of 0..parsed.hostname.len) {
            host_owned[i] = toLowerByte(parsed.hostname[i]);
        }

        const port_owned = try unsafe { allocator.dupe(u8, norm_port) };
        errdefer { unsafe { allocator.free(port_owned); } }

        const path_src = if (parsed.pathname.len > 0) parsed.pathname else if (isSpecialScheme(scheme_no_colon)) "/" else "";
        const path_owned = try unsafe { allocator.dupe(u8, path_src) };
        errdefer { unsafe { allocator.free(path_owned); } }

        const search_owned = try unsafe { allocator.dupe(u8, parsed.search) };
        errdefer { unsafe { allocator.free(search_owned); } }
        const hash_owned = try unsafe { allocator.dupe(u8, parsed.hash) };
        errdefer { unsafe { allocator.free(hash_owned); } }

        let sp = try BareURLSearchParams.parse(allocator, search_owned);
        errdefer sp.deinit();

        let u = BareURL {
            allocator: allocator,
            href_buf: try unsafe { allocator.alloc(u8, 0) },
            protocol_buf: proto_owned,
            username_buf: user_owned,
            password_buf: pass_owned,
            hostname_buf: host_owned,
            port_buf: port_owned,
            pathname_buf: path_owned,
            search_buf: search_owned,
            hash_buf: hash_owned,
            origin_buf: try unsafe { allocator.alloc(u8, 0) },
            params: sp,
        };
        errdefer u.deinit();
        try u.rebuildHrefAndOrigin();
        return u;
    }

    pub static fn parseOrNull(allocator: std.mem.Allocator, input: []const u8, base: ([]const u8)?): BareURL? {
        return BareURL.parse(allocator, input, base) catch null;
    }

    pub static fn canParse(allocator: std.mem.Allocator, input: []const u8, base: ([]const u8)?): bool {
        if (base == null && isValidUrlStrict(input)) return true;
        let u = BareURL.parse(allocator, input, base) catch return false;
        u.deinit();
        return true;
    }

    pub fn schemeName(): []const u8 {
        if (_.protocol_buf.len > 0 && _.protocol_buf[_.protocol_buf.len - 1] == ':') {
            return _.protocol_buf[0 .. _.protocol_buf.len - 1];
        }
        return _.protocol_buf;
    }

    pub fn isSpecial(): bool {
        return isSpecialScheme(_.schemeName());
    }

    pub fn href(): []const u8 { return _.href_buf; }
    pub fn origin(): []const u8 { return _.origin_buf; }
    pub fn protocol(): []const u8 { return _.protocol_buf; }
    pub fn username(): []const u8 { return _.username_buf; }
    pub fn password(): []const u8 { return _.password_buf; }
    pub fn hostname(): []const u8 { return _.hostname_buf; }
    pub fn port(): []const u8 { return _.port_buf; }
    pub fn pathname(): []const u8 { return _.pathname_buf; }
    pub fn search(): []const u8 { return _.search_buf; }
    pub fn hash(): []const u8 { return _.hash_buf; }
    pub fn toString(): []const u8 { return _.href_buf; }
    pub fn toJSON(): []const u8 { return _.href_buf; }

    pub fn host(allocator: std.mem.Allocator): ![]u8 {
        if (_.port_buf.len == 0) return unsafe { allocator.dupe(u8, _.hostname_buf) };
        return std.fmt.allocPrint(allocator, "{s}:{s}", .{ _.hostname_buf, _.port_buf });
    }

    fn rebuildHrefAndOrigin(*_): !void {
        let out = OwnedBytes.init(_.allocator);

        const scheme = _.schemeName();
        const special = isSpecialScheme(scheme);
        const has_authority = special || _.hostname_buf.len > 0 || _.username_buf.len > 0 || _.password_buf.len > 0;

        try out.appendSlice(_.protocol_buf);
        if (has_authority) {
            try out.appendSlice("//");
            if (_.username_buf.len > 0 || _.password_buf.len > 0) {
                try out.appendSlice(_.username_buf);
                if (_.password_buf.len > 0) {
                    try out.appendByte(':');
                    try out.appendSlice(_.password_buf);
                }
                try out.appendByte('@');
            }
            try out.appendSlice(_.hostname_buf);
            if (_.port_buf.len > 0) {
                try out.appendByte(':');
                try out.appendSlice(_.port_buf);
            }
        }
        try out.appendSlice(_.pathname_buf);
        if (_.search_buf.len > 1) {
            try out.appendSlice(_.search_buf);
        }
        if (_.hash_buf.len > 1) {
            try out.appendSlice(_.hash_buf);
        }

        const new_href = try out.toOwnedSlice();
        unsafe { _.allocator.free(_.href_buf); }
        _.href_buf = new_href;

        let new_origin: []u8 = undefined;
        if (eqIgnoreCase(scheme, "http") || eqIgnoreCase(scheme, "https") ||
            eqIgnoreCase(scheme, "ws") || eqIgnoreCase(scheme, "wss") ||
            eqIgnoreCase(scheme, "ftp"))
        {
            if (_.port_buf.len > 0) {
                new_origin = try std.fmt.allocPrint(_.allocator, "{s}//{s}:{s}", .{ _.protocol_buf, _.hostname_buf, _.port_buf });
            } else {
                new_origin = try std.fmt.allocPrint(_.allocator, "{s}//{s}", .{ _.protocol_buf, _.hostname_buf });
            }
        } else {
            new_origin = try unsafe { _.allocator.dupe(u8, "null") };
        }
        unsafe { _.allocator.free(_.origin_buf); }
        _.origin_buf = new_origin;
    }

    pub fn setProtocol(*_, value: []const u8): !void {
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        let end = cleaned.len;
        if (colon := std.mem.indexOfScalar(u8, cleaned, ':')) {
            end = colon;
        }
        const raw_scheme = cleaned[0..end];
        if (!isValidSchemeName(raw_scheme)) return;

        let low = try unsafe { _.allocator.alloc(u8, raw_scheme.len + 1) };
        errdefer { unsafe { _.allocator.free(low); } }
        for (i of 0..raw_scheme.len) {
            low[i] = toLowerByte(raw_scheme[i]);
        }
        low[raw_scheme.len] = ':';
        const new_scheme = low[0..raw_scheme.len];

        // WHATWG: cannot switch between special and non-special schemes
        if (isSpecialScheme(new_scheme) != _.isSpecial()) {
            unsafe { _.allocator.free(low); }
            return;
        }

        unsafe { _.allocator.free(_.protocol_buf); }
        _.protocol_buf = low;
        const np = normalizeDefaultPort(new_scheme, _.port_buf);
        if (np.len != _.port_buf.len) {
            const empty_p = try unsafe { _.allocator.alloc(u8, 0) };
            unsafe { _.allocator.free(_.port_buf); }
            _.port_buf = empty_p;
        }
        try _.rebuildHrefAndOrigin();
    }

    pub fn setUsername(*_, value: []const u8): !void {
        if (_.hostname_buf.len == 0 || eqIgnoreCase(_.schemeName(), "file")) return;
        const enc = try encodeUserinfoComponent(_.allocator, value);
        unsafe { _.allocator.free(_.username_buf); }
        _.username_buf = enc;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setPassword(*_, value: []const u8): !void {
        if (_.hostname_buf.len == 0 || eqIgnoreCase(_.schemeName(), "file")) return;
        const enc = try encodeUserinfoComponent(_.allocator, value);
        unsafe { _.allocator.free(_.password_buf); }
        _.password_buf = enc;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setHostname(*_, value: []const u8): !void {
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        if (cleaned.len == 0 && _.isSpecial() && !eqIgnoreCase(_.schemeName(), "file")) return;
        if (!isValidHostStrict(cleaned) && cleaned.len > 0) return;

        let low = try unsafe { _.allocator.alloc(u8, cleaned.len) };
        for (i of 0..cleaned.len) {
            low[i] = toLowerByte(cleaned[i]);
        }
        unsafe { _.allocator.free(_.hostname_buf); }
        _.hostname_buf = low;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setPort(*_, value: []const u8): !void {
        if (_.hostname_buf.len == 0 || eqIgnoreCase(_.schemeName(), "file")) return;
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        if (cleaned.len == 0) {
            unsafe { _.allocator.free(_.port_buf); }
            _.port_buf = try unsafe { _.allocator.alloc(u8, 0) };
            try _.rebuildHrefAndOrigin();
            return;
        }
        if (!isValidPortStrict(cleaned)) return;
        const norm = normalizeDefaultPort(_.schemeName(), cleaned);
        const dup = try unsafe { _.allocator.dupe(u8, norm) };
        unsafe { _.allocator.free(_.port_buf); }
        _.port_buf = dup;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setPathname(*_, value: []const u8): !void {
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        let new_path: []u8 = undefined;
        if (cleaned.len == 0) {
            new_path = try unsafe { _.allocator.dupe(u8, if (_.isSpecial()) "/" else "") };
        } else if (_.isSpecial() && cleaned[0] != '/') {
            new_path = try std.fmt.allocPrint(_.allocator, "/{s}", .{cleaned});
        } else {
            new_path = try unsafe { _.allocator.dupe(u8, cleaned) };
        }
        unsafe { _.allocator.free(_.pathname_buf); }
        _.pathname_buf = new_path;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setSearch(*_, value: []const u8): !void {
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        let new_search: []u8 = undefined;
        if (cleaned.len == 0 || (cleaned.len == 1 && cleaned[0] == '?')) {
            new_search = try unsafe { _.allocator.alloc(u8, 0) };
        } else if (cleaned[0] == '?') {
            new_search = try unsafe { _.allocator.dupe(u8, cleaned) };
        } else {
            new_search = try std.fmt.allocPrint(_.allocator, "?{s}", .{cleaned});
        }
        unsafe { _.allocator.free(_.search_buf); }
        _.search_buf = new_search;
        try _.params.parseInto(_.search_buf);
        try _.rebuildHrefAndOrigin();
    }

    pub fn syncSearchFromParams(*_): !void {
        const serialized = try _.params.toString(_.allocator);
        defer { unsafe { _.allocator.free(serialized); } }
        let new_search: []u8 = undefined;
        if (serialized.len == 0) {
            new_search = try unsafe { _.allocator.alloc(u8, 0) };
        } else {
            new_search = try std.fmt.allocPrint(_.allocator, "?{s}", .{serialized});
        }
        unsafe { _.allocator.free(_.search_buf); }
        _.search_buf = new_search;
        try _.rebuildHrefAndOrigin();
    }

    pub fn setHash(*_, value: []const u8): !void {
        const cleaned = try stripAsciiTabNewline(_.allocator, value);
        defer { unsafe { _.allocator.free(cleaned); } }
        let new_hash: []u8 = undefined;
        if (cleaned.len == 0 || (cleaned.len == 1 && cleaned[0] == '#')) {
            new_hash = try unsafe { _.allocator.alloc(u8, 0) };
        } else if (cleaned[0] == '#') {
            new_hash = try unsafe { _.allocator.dupe(u8, cleaned) };
        } else {
            new_hash = try std.fmt.allocPrint(_.allocator, "#{s}", .{cleaned});
        }
        unsafe { _.allocator.free(_.hash_buf); }
        _.hash_buf = new_hash;
        try _.rebuildHrefAndOrigin();
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.href_buf); }
        unsafe { _.allocator.free(_.protocol_buf); }
        unsafe { _.allocator.free(_.username_buf); }
        unsafe { _.allocator.free(_.password_buf); }
        unsafe { _.allocator.free(_.hostname_buf); }
        unsafe { _.allocator.free(_.port_buf); }
        unsafe { _.allocator.free(_.pathname_buf); }
        unsafe { _.allocator.free(_.search_buf); }
        unsafe { _.allocator.free(_.hash_buf); }
        unsafe { _.allocator.free(_.origin_buf); }
        _.params.deinit();
    }
}
