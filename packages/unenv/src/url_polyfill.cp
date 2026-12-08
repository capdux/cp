// packages/unenv/src/url_polyfill.cp
// WHATWG URL & URLSearchParams shim (runtime/node/url & runtime/npm/whatwg-url).

import { trim } from "cap:ascii";

const std = @import("std");

pub const SearchParam = struct {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        alloc.free(_.value);
    }
};

pub struct URLSearchParams {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(SearchParam),

    pub static fn init(alloc: std.mem.Allocator): URLSearchParams {
        return .{ alloc: alloc, entries: .empty };
    }

    pub static fn parse(alloc: std.mem.Allocator, query: []const u8): !URLSearchParams {
        let params = URLSearchParams.init(alloc);
        errdefer params.deinit();
        const raw = if (query.len > 0 and query[0] == '?') query[1..] else query;
        if (raw.len == 0) return params;
        let it = std.mem.splitScalar(u8, raw, '&');
        while (pair := it.next()) {
            if (pair.len == 0) continue;
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = try urlDecode(alloc, pair[0..eq]);
                errdefer alloc.free(k);
                const v = try urlDecode(alloc, pair[eq + 1 ..]);
                try params.entries.append(alloc, .{ name: k, value: v });
            } else {
                const k = try urlDecode(alloc, pair);
                errdefer alloc.free(k);
                const v = try alloc.dupe(u8, "");
                try params.entries.append(alloc, .{ name: k, value: v });
            }
        }
        return params;
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        const k = try _.alloc.dupe(u8, name);
        errdefer _.alloc.free(k);
        const v = try _.alloc.dupe(u8, value);
        try _.entries.append(_.alloc, .{ name: k, value: v });
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        let first_idx: usize? = null;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                if (first_idx == null) {
                    _.alloc.free(_.entries.items[i].value);
                    _.entries.items[i].value = try _.alloc.dupe(u8, value);
                    first_idx = i;
                    i += 1;
                } else {
                    _.entries.items[i].deinit(_.alloc);
                    * = _.entries.orderedRemove(i);
                }
                continue;
            }
            i += 1;
        }
        if (first_idx == null) try _.append(name, value);
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) return e.value;
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn delete(*_, name: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.entries.items[i].deinit(_.alloc);
                * = _.entries.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }

    pub fn size(): usize {
        return _.entries.items.len;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        let idx: usize = 0;
        for (e of _.entries.items) {
            if (idx > 0) try out.append(alloc, '&');
            try appendUrlEncoded(alloc, &out, e.name);
            try out.append(alloc, '=');
            try appendUrlEncoded(alloc, &out, e.value);
            idx += 1;
        }
        return try out.toOwnedSlice(alloc);
    }
}

pub struct ParsedUrl {
    alloc: std.mem.Allocator,
    protocol: []u8,
    username: []u8,
    password: []u8,
    hostname: []u8,
    port: []u8,
    pathname: []u8,
    search: []u8,
    hash: []u8,
    searchParams: URLSearchParams,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !ParsedUrl {
        let rest = trim(input);
        let protocol = try alloc.dupe(u8, "");
        errdefer alloc.free(protocol);
        let username = try alloc.dupe(u8, "");
        errdefer alloc.free(username);
        let password = try alloc.dupe(u8, "");
        errdefer alloc.free(password);
        let hostname = try alloc.dupe(u8, "");
        errdefer alloc.free(hostname);
        let port = try alloc.dupe(u8, "");
        errdefer alloc.free(port);
        let pathname = try alloc.dupe(u8, "/");
        errdefer alloc.free(pathname);
        let search = try alloc.dupe(u8, "");
        errdefer alloc.free(search);
        let hash = try alloc.dupe(u8, "");
        errdefer alloc.free(hash);

        if (h := std.mem.indexOfScalar(u8, rest, '#')) {
            alloc.free(hash);
            hash = try alloc.dupe(u8, rest[h..]);
            rest = rest[0..h];
        }
        if (q := std.mem.indexOfScalar(u8, rest, '?')) {
            alloc.free(search);
            search = try alloc.dupe(u8, rest[q..]);
            rest = rest[0..q];
        }
        if (scheme := std.mem.indexOf(u8, rest, "://")) {
            alloc.free(protocol);
            let p = try alloc.alloc(u8, scheme + 1);
            for (i of 0..scheme) p[i] = std.ascii.toLower(rest[i]);
            p[scheme] = ':';
            protocol = p;
            rest = rest[scheme + 3 ..];
        }

        let auth = rest;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            auth = rest[0..slash];
            alloc.free(pathname);
            pathname = try alloc.dupe(u8, rest[slash..]);
        }

        let hp = auth;
        if (at := std.mem.lastIndexOfScalar(u8, hp, '@')) {
            const ui = hp[0..at];
            if (col := std.mem.indexOfScalar(u8, ui, ':')) {
                alloc.free(username);
                username = try alloc.dupe(u8, ui[0..col]);
                alloc.free(password);
                password = try alloc.dupe(u8, ui[col + 1 ..]);
            } else {
                alloc.free(username);
                username = try alloc.dupe(u8, ui);
            }
            hp = hp[at + 1 ..];
        }

        if (col := std.mem.lastIndexOfScalar(u8, hp, ':')) {
            alloc.free(hostname);
            hostname = try alloc.dupe(u8, hp[0..col]);
            alloc.free(port);
            port = try alloc.dupe(u8, hp[col + 1 ..]);
        } else {
            alloc.free(hostname);
            hostname = try alloc.dupe(u8, hp);
        }

        const sp = try URLSearchParams.parse(alloc, search);
        return .{
            alloc: alloc,
            protocol: protocol,
            username: username,
            password: password,
            hostname: hostname,
            port: port,
            pathname: pathname,
            search: search,
            hash: hash,
            searchParams: sp,
        };
    }

    pub fn deinit(*_) {
        _.alloc.free(_.protocol);
        _.alloc.free(_.username);
        _.alloc.free(_.password);
        _.alloc.free(_.hostname);
        _.alloc.free(_.port);
        _.alloc.free(_.pathname);
        _.alloc.free(_.search);
        _.alloc.free(_.hash);
        _.searchParams.deinit();
    }

    pub fn origin(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.protocol);
        try out.appendSlice(alloc, "//");
        try out.appendSlice(alloc, _.hostname);
        if (_.port.len > 0) {
            try out.append(alloc, ':');
            try out.appendSlice(alloc, _.port);
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn href(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.protocol);
        try out.appendSlice(alloc, "//");
        if (_.username.len > 0) {
            try out.appendSlice(alloc, _.username);
            if (_.password.len > 0) {
                try out.append(alloc, ':');
                try out.appendSlice(alloc, _.password);
            }
            try out.append(alloc, '@');
        }
        try out.appendSlice(alloc, _.hostname);
        if (_.port.len > 0) {
            try out.append(alloc, ':');
            try out.appendSlice(alloc, _.port);
        }
        try out.appendSlice(alloc, _.pathname);
        try out.appendSlice(alloc, _.search);
        try out.appendSlice(alloc, _.hash);
        return try out.toOwnedSlice(alloc);
    }
}

pub fn appendUrlEncoded(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (b of s) {
        if ((b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or (b >= '0' and b <= '9') or b == '-' or b == '_' or b == '.' or b == '*') {
            try out.append(alloc, b);
        } else if (b == ' ') {
            try out.append(alloc, '+');
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
    }
}

pub fn urlDecode(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '+') {
            try out.append(alloc, ' ');
            i += 1;
            continue;
        }
        if (s[i] == '%' and i + 2 < s.len) {
            const hi = hexNibble(s[i + 1]);
            const lo = hexNibble(s[i + 2]);
            if (hi != null and lo != null) {
                try out.append(alloc, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.append(alloc, s[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}
