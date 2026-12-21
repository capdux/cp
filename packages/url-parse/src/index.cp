// Source: npm/url-parse@1.5.10 (https://github.com/unshiftio/url-parse, MIT) | Upstream LOC: 589 -> CP LOC: 640 (108.7%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";
import { requiresPort } from "requires-port";
import { percentEncode, percentDecode, parseFormPairs, FormPair } from "querystringify";

pub enum UrlPart {
    Protocol,
    Auth,
    Username,
    Password,
    Host,
    Hostname,
    Port,
    Pathname,
    Query,
    Hash,
}

/// Remove control characters (<= 0x20) and Unicode whitespace from the beginning of `str`.
pub fn trimLeft(str: []const u8): []const u8 {
    let i: usize = 0;
    while (i < str.len) {
        const b = str[i];
        if (b <= 0x20) {
            i += 1;
            continue;
        }
        // U+00A0 (C2 A0)
        if (b == 0xC2 && i + 1 < str.len && str[i + 1] == 0xA0) {
            i += 2;
            continue;
        }
        // U+1680 (E1 9A 80)
        if (b == 0xE1 && i + 2 < str.len && str[i + 1] == 0x9A && str[i + 2] == 0x80) {
            i += 3;
            continue;
        }
        // U+2000..U+200A, U+2028..U+2029, U+202F, U+205F
        if (b == 0xE2 && i + 2 < str.len) {
            const b1 = str[i + 1];
            const b2 = str[i + 2];
            if (b1 == 0x80 && ((b2 >= 0x80 && b2 <= 0x8A) || b2 == 0xA8 || b2 == 0xA9 || b2 == 0xAF)) {
                i += 3;
                continue;
            }
            if (b1 == 0x81 && b2 == 0x9F) {
                i += 3;
                continue;
            }
        }
        // U+3000 (E3 80 80)
        if (b == 0xE3 && i + 2 < str.len && str[i + 1] == 0x80 && str[i + 2] == 0x80) {
            i += 3;
            continue;
        }
        // U+FEFF BOM (EF BB BF)
        if (b == 0xEF && i + 2 < str.len && str[i + 1] == 0xBB && str[i + 2] == 0xBF) {
            i += 3;
            continue;
        }
        break;
    }
    return str[i..];
}

/// Strip CR, LF, and HT characters from `str`.
pub fn stripCrHtLf(allocator: std.mem.Allocator, str: []const u8): ([]const u8)! {
    let out = OwnedBytes.init(allocator);
    for (i of 0..str.len) {
        const c = str[i];
        if (c != '\n' && c != '\r' && c != '\t') {
            try out.appendByte(c);
        }
    }
    return out.toOwnedSlice();
}

/// Check whether a protocol scheme is special (`file:`, `ftp:`, `http:`, `https:`, `ws:`, `wss:`).
pub fn isSpecial(scheme: []const u8): bool {
    return eqIgnoreCase(scheme, "file:") ||
        eqIgnoreCase(scheme, "ftp:") ||
        eqIgnoreCase(scheme, "http:") ||
        eqIgnoreCase(scheme, "https:") ||
        eqIgnoreCase(scheme, "ws:") ||
        eqIgnoreCase(scheme, "wss:");
}

fn isAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isSchemeChar(c: u8): bool {
    return isAlpha(c) || (c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-';
}

fn isWindowsDriveLetter(s: []const u8): bool {
    return s.len >= 2 && isAlpha(s[0]) && s[1] == ':';
}

fn hasSlashesPrefix(href: []const u8): bool {
    if (href.len < 4 || !isAlpha(href[0])) return false;
    let i: usize = 1;
    while (i < href.len && isSchemeChar(href[i])) i += 1;
    return i + 2 < href.len && href[i] == ':' && href[i + 1] == '/' && href[i + 2] == '/';
}

fn toLowerAlloc(allocator: std.mem.Allocator, s: []const u8): ([]const u8)! {
    let buf = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) buf[i] = std.ascii.toLower(s[i]);
    return buf;
}

fn replaceBackslashes(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) {
        buf[i] = if (s[i] == '\\') '/' else s[i];
    }
    return buf;
}

fn encodeComponentAlloc(allocator: std.mem.Allocator, s: []const u8): ([]const u8)! {
    if (s.len == 0) return try unsafe { allocator.dupe(u8, "") };
    const max_len = s.len * 3 + 4;
    const tmp = try unsafe { allocator.alloc(u8, max_len) };
    defer { unsafe { allocator.free(tmp); } }
    const n = percentEncode(s, false, tmp);
    return try unsafe { allocator.dupe(u8, tmp[0..n]) };
}

fn decodeThenEncodeAlloc(allocator: std.mem.Allocator, s: []const u8): ([]const u8)! {
    if (s.len == 0) return try unsafe { allocator.dupe(u8, "") };
    const dec_buf = try unsafe { allocator.alloc(u8, s.len + 4) };
    defer { unsafe { allocator.free(dec_buf); } }
    const dn = percentDecode(s, false, dec_buf);
    return encodeComponentAlloc(allocator, dec_buf[0..dn]);
}

fn parsePortU16(port_str: []const u8): u16 {
    if (port_str.len == 0) return 0;
    return std.fmt.parseInt(u16, port_str, 10) catch 0;
}

fn isPortRequiredStr(port_str: []const u8, protocol: []const u8): bool {
    if (port_str.len == 0) return false;
    const p = parsePortU16(port_str);
    if (p == 0) return true;
    return requiresPort(p, protocol);
}

fn hasTrailingPort(s: []const u8): usize? {
    if (s.len == 0) return null;
    let i = s.len;
    while (i > 0 && s[i - 1] >= '0' && s[i - 1] <= '9') {
        i -= 1;
    }
    if (i > 0 && s[i - 1] == ':') {
        return i - 1;
    }
    return null;
}

fn hasNonEmptyTrailingPort(s: []const u8): usize? {
    if (colon := hasTrailingPort(s)) {
        if (colon + 1 < s.len) return colon;
    }
    return null;
}

pub struct ProtocolExtract {
    pub allocator: std.mem.Allocator;
    pub protocol: []const u8;
    pub slashes: bool;
    pub slashes_count: usize;
    pub rest: []const u8;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.protocol); }
        unsafe { _.allocator.free(_.rest); }
    }
}

/// Extract protocol information from a URL with/without double slash ("//").
pub fn extractProtocol(allocator: std.mem.Allocator, raw_address: []const u8, base_protocol: []const u8): ProtocolExtract! {
    const trimmed = trimLeft(raw_address);
    const cleaned = try stripCrHtLf(allocator, trimmed);
    defer { unsafe { allocator.free(cleaned); } }

    // Match ^([a-z][a-z0-9.+-]*:)?(\/\/)?([\\/]+)?([\S\s]*)
    let pos: usize = 0;
    let proto_slice: []const u8 = "";
    if (cleaned.len > 0 && isAlpha(cleaned[0])) {
        let j: usize = 1;
        while (j < cleaned.len && isSchemeChar(cleaned[j])) j += 1;
        if (j < cleaned.len && cleaned[j] == ':') {
            proto_slice = cleaned[0..j + 1];
            pos = j + 1;
        }
    }

    let fwd_slashes: []const u8 = "";
    if (pos + 1 < cleaned.len && cleaned[pos] == '/' && cleaned[pos + 1] == '/') {
        fwd_slashes = cleaned[pos..pos + 2];
        pos += 2;
    }

    const other_start = pos;
    while (pos < cleaned.len && (cleaned[pos] == '/' || cleaned[pos] == '\\')) {
        pos += 1;
    }
    const other_slashes = cleaned[other_start..pos];
    const tail = cleaned[pos..];

    const protocol = try toLowerAlloc(allocator, proto_slice);
    errdefer { unsafe { allocator.free(protocol); } }

    const slashes_count = fwd_slashes.len + other_slashes.len;
    let rest_raw: []const u8 = "";
    let rest_owned = false;

    if (fwd_slashes.len > 0 || other_slashes.len > 0) {
        const start_idx = proto_slice.len;
        rest_raw = cleaned[start_idx..];
    } else {
        rest_raw = tail;
    }

    let final_rest: []const u8 = rest_raw;
    if (std.mem.eql(u8, protocol, "file:")) {
        if (slashes_count >= 2 && rest_raw.len >= 2) {
            final_rest = rest_raw[2..];
        }
    } else if (isSpecial(protocol)) {
        final_rest = tail;
    } else if (protocol.len > 0) {
        if (fwd_slashes.len > 0 && rest_raw.len >= 2) {
            final_rest = rest_raw[2..];
        }
    } else if (slashes_count >= 2 && isSpecial(base_protocol)) {
        final_rest = tail;
    }
    * = rest_owned;

    const rest_copy = try unsafe { allocator.dupe(u8, final_rest) };
    return ProtocolExtract {
        allocator: allocator,
        protocol: protocol,
        slashes: (fwd_slashes.len > 0) || isSpecial(protocol),
        slashes_count: slashes_count,
        rest: rest_copy,
    };
}

/// Resolve a relative URL pathname against a base URL pathname.
pub fn resolvePath(allocator: std.mem.Allocator, relative: []const u8, base: []const u8): ([]const u8)! {
    if (relative.len == 0) return try unsafe { allocator.dupe(u8, base) };

    const eff_base = if (base.len == 0) "/" else base;
    let parts = ManagedVec<[]const u8>.init(allocator);

    let bit = std.mem.splitScalar(u8, eff_base, '/');
    while (seg := bit.next()) try parts.push(seg);
    if (parts.items.len > 0) * = parts.pop();

    let rit = std.mem.splitScalar(u8, relative, '/');
    while (seg := rit.next()) try parts.push(seg);

    const last = if (parts.items.len > 0) parts.items[parts.items.len - 1] else "";
    let unshift = false;
    let up: usize = 0;
    let i = parts.items.len;
    while (i > 0) {
        i -= 1;
        const cur = parts.items[i];
        if (std.mem.eql(u8, cur, ".")) {
            * = parts.orderedRemove(i);
        } else if (std.mem.eql(u8, cur, "..")) {
            * = parts.orderedRemove(i);
            up += 1;
        } else if (up > 0) {
            if (i == 0) unshift = true;
            * = parts.orderedRemove(i);
            up -= 1;
        }
    }

    if (unshift) try parts.insert(0, "");
    if (std.mem.eql(u8, last, ".") || std.mem.eql(u8, last, "..")) {
        try parts.push("");
    }
    return std.mem.join(allocator, "/", parts.items);
}

pub struct Url {
    pub allocator: std.mem.Allocator;
    pub slashes: bool = false;
    pub protocol: []const u8;
    pub hash: []const u8;
    pub query: []const u8;
    pub pathname: []const u8;
    pub auth: []const u8;
    pub host: []const u8;
    pub port: []const u8;
    pub hostname: []const u8;
    pub username: []const u8;
    pub password: []const u8;
    pub origin: []const u8;
    pub href: []const u8;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.protocol); }
        unsafe { _.allocator.free(_.hash); }
        unsafe { _.allocator.free(_.query); }
        unsafe { _.allocator.free(_.pathname); }
        unsafe { _.allocator.free(_.auth); }
        unsafe { _.allocator.free(_.host); }
        unsafe { _.allocator.free(_.port); }
        unsafe { _.allocator.free(_.hostname); }
        unsafe { _.allocator.free(_.username); }
        unsafe { _.allocator.free(_.password); }
        unsafe { _.allocator.free(_.origin); }
        unsafe { _.allocator.free(_.href); }
    }

    fn setField(*_, target: *[]const u8, val: []const u8): void! {
        const dup = try unsafe { _.allocator.dupe(u8, val) };
        unsafe { _.allocator.free(target.*); }
        target.* = dup;
    }

    fn setOwned(*_, target: *[]const u8, owned: []const u8) {
        unsafe { _.allocator.free(target.*); }
        target.* = owned;
    }

    pub static fn parse(allocator: std.mem.Allocator, address: []const u8): Url! {
        return Url.parseWithBase(allocator, address, null);
    }

    pub static fn parseWithBase(allocator: std.mem.Allocator, raw_address: []const u8, base_opt: (*const Url)?): Url! {
        const trimmed = trimLeft(raw_address);
        const cleaned = try stripCrHtLf(allocator, trimmed);
        defer { unsafe { allocator.free(cleaned); } }

        const base_proto = if (b := base_opt) b.protocol else "";
        const base_slashes = if (b := base_opt) b.slashes else false;

        let extracted = try extractProtocol(allocator, cleaned, base_proto);
        defer extracted.deinit();

        const relative = (extracted.protocol.len == 0) && !extracted.slashes;
        const slashes = extracted.slashes || (relative && base_slashes);
        const proto_val = if (extracted.protocol.len > 0) extracted.protocol else base_proto;

        let url = Url {
            allocator: allocator,
            slashes: slashes,
            protocol: try unsafe { allocator.dupe(u8, proto_val) },
            hash: try unsafe { allocator.dupe(u8, "") },
            query: try unsafe { allocator.dupe(u8, "") },
            pathname: try unsafe { allocator.dupe(u8, "") },
            auth: try unsafe { allocator.dupe(u8, "") },
            host: try unsafe { allocator.dupe(u8, "") },
            port: try unsafe { allocator.dupe(u8, "") },
            hostname: try unsafe { allocator.dupe(u8, "") },
            username: try unsafe { allocator.dupe(u8, "") },
            password: try unsafe { allocator.dupe(u8, "") },
            origin: try unsafe { allocator.dupe(u8, "null") },
            href: try unsafe { allocator.dupe(u8, "") },
        };
        errdefer url.deinit();

        let addr = try unsafe { allocator.dupe(u8, extracted.rest) };
        defer { unsafe { allocator.free(addr); } }

        const no_authority = (std.mem.eql(u8, extracted.protocol, "file:") &&
            (extracted.slashes_count != 2 || isWindowsDriveLetter(addr))) ||
            (!extracted.slashes &&
                (extracted.protocol.len > 0 || extracted.slashes_count < 2 || !isSpecial(url.protocol)));

        // 1. '#' -> hash
        if (idx := std.mem.indexOfScalar(u8, addr, '#')) {
            try url.setField(&url.hash, addr[idx..]);
            const next = try unsafe { allocator.dupe(u8, addr[0..idx]) };
            unsafe { allocator.free(addr); }
            addr = next;
        }

        // 2. '?' -> query
        if (idx := std.mem.indexOfScalar(u8, addr, '?')) {
            try url.setField(&url.query, addr[idx..]);
            const next = try unsafe { allocator.dupe(u8, addr[0..idx]) };
            unsafe { allocator.free(addr); }
            addr = next;
        }

        // 3. sanitize backslashes for special schemes
        if (isSpecial(url.protocol)) {
            const san = try replaceBackslashes(allocator, addr);
            unsafe { allocator.free(addr); }
            addr = san;
        }

        // 4. '/' -> pathname (or entire remaining addr when no_authority)
        if (no_authority) {
            try url.setField(&url.pathname, addr);
            unsafe { allocator.free(addr); }
            addr = try unsafe { allocator.dupe(u8, "") };
        } else if (idx := std.mem.indexOfScalar(u8, addr, '/')) {
            try url.setField(&url.pathname, addr[idx..]);
            const next = try unsafe { allocator.dupe(u8, addr[0..idx]) };
            unsafe { allocator.free(addr); }
            addr = next;
        }

        // 5. '@' -> auth (lastIndexOf)
        if (idx := std.mem.lastIndexOfScalar(u8, addr, '@')) {
            try url.setField(&url.auth, addr[0..idx]);
            const next = try unsafe { allocator.dupe(u8, addr[idx + 1..]) };
            unsafe { allocator.free(addr); }
            addr = next;
        }

        // 6. leftover -> host (inherit from base if relative, lowercase)
        let host_raw: []const u8 = addr;
        if (host_raw.len == 0 && relative) {
            if (b := base_opt) host_raw = b.host;
        }
        url.setOwned(&url.host, try toLowerAlloc(allocator, host_raw));

        // 7. /:(\d*)$/ -> port
        if (colon := hasTrailingPort(addr)) {
            try url.setField(&url.port, addr[colon + 1..]);
            const next = try unsafe { allocator.dupe(u8, addr[0..colon]) };
            unsafe { allocator.free(addr); }
            addr = next;
        } else if (relative) {
            if (b := base_opt) try url.setField(&url.port, b.port);
        }

        // 8. leftover -> hostname (inherit from base if relative, lowercase)
        let hn_raw: []const u8 = addr;
        if (hn_raw.len == 0 && relative) {
            if (b := base_opt) hn_raw = b.hostname;
        }
        url.setOwned(&url.hostname, try toLowerAlloc(allocator, hn_raw));

        // Relative pathname resolution against base
        if (relative && base_slashes && (url.pathname.len == 0 || url.pathname[0] != '/')) {
            const base_path = if (b := base_opt) b.pathname else "";
            if (url.pathname.len > 0 || base_path.len > 0) {
                const resolved = try resolvePath(allocator, url.pathname, base_path);
                url.setOwned(&url.pathname, resolved);
            }
        }

        // Default leading '/' for special schemes
        if (isSpecial(url.protocol) && (url.pathname.len == 0 || url.pathname[0] != '/')) {
            const prefixed = try std.fmt.allocPrint(allocator, "/{s}", .{url.pathname});
            url.setOwned(&url.pathname, prefixed);
        }

        // Strip default port
        if (!isPortRequiredStr(url.port, url.protocol)) {
            try url.setField(&url.host, url.hostname);
            try url.setField(&url.port, "");
        }

        // Parse auth into username & password
        if (url.auth.len > 0) {
            if (colon := std.mem.indexOfScalar(u8, url.auth, ':')) {
                url.setOwned(&url.username, try decodeThenEncodeAlloc(allocator, url.auth[0..colon]));
                url.setOwned(&url.password, try decodeThenEncodeAlloc(allocator, url.auth[colon + 1..]));
            } else {
                url.setOwned(&url.username, try decodeThenEncodeAlloc(allocator, url.auth));
            }
            try url.rebuildAuth();
        }

        try url.rebuildOriginAndHref();
        return url;
    }

    fn rebuildAuth(*_): void! {
        if (_.password.len > 0) {
            const a = try std.fmt.allocPrint(_.allocator, "{s}:{s}", .{_.username, _.password});
            _.setOwned(&_.auth, a);
        } else {
            try _.setField(&_.auth, _.username);
        }
    }

    fn rebuildOriginAndHref(*_): void! {
        if (!std.mem.eql(u8, _.protocol, "file:") && isSpecial(_.protocol) && _.host.len > 0) {
            const orig = try std.fmt.allocPrint(_.allocator, "{s}//{s}", .{_.protocol, _.host});
            _.setOwned(&_.origin, orig);
        } else {
            try _.setField(&_.origin, "null");
        }
        const full = try _.toString(_.allocator);
        _.setOwned(&_.href, full);
    }

    /// Mutate a URL component and propagate all dependent fields (`host`, `hostname`, `port`, `origin`, `href`).
    pub fn set(*_, part: UrlPart, value: []const u8, no_slashes: bool): void! {
        switch (part) {
            .Query => try _.setField(&_.query, value),
            .Port => {
                if (!isPortRequiredStr(value, _.protocol)) {
                    try _.setField(&_.host, _.hostname);
                    try _.setField(&_.port, "");
                } else if (value.len > 0) {
                    try _.setField(&_.port, value);
                    const h = try std.fmt.allocPrint(_.allocator, "{s}:{s}", .{_.hostname, value});
                    _.setOwned(&_.host, h);
                } else {
                    try _.setField(&_.port, "");
                }
            },
            .Hostname => {
                _.setOwned(&_.hostname, try toLowerAlloc(_.allocator, value));
                if (_.port.len > 0) {
                    const h = try std.fmt.allocPrint(_.allocator, "{s}:{s}", .{_.hostname, _.port});
                    _.setOwned(&_.host, h);
                } else {
                    try _.setField(&_.host, _.hostname);
                }
            },
            .Host => {
                _.setOwned(&_.host, try toLowerAlloc(_.allocator, value));
                if (colon := hasNonEmptyTrailingPort(_.host)) {
                    const p_slice = _.host[colon + 1..];
                    const hn_slice = _.host[0..colon];
                    try _.setField(&_.port, p_slice);
                    try _.setField(&_.hostname, hn_slice);
                } else {
                    try _.setField(&_.hostname, _.host);
                    try _.setField(&_.port, "");
                }
            },
            .Protocol => {
                _.setOwned(&_.protocol, try toLowerAlloc(_.allocator, value));
                _.slashes = !no_slashes;
            },
            .Pathname => {
                if (value.len > 0 && value[0] != '/') {
                    const p = try std.fmt.allocPrint(_.allocator, "/{s}", .{value});
                    _.setOwned(&_.pathname, p);
                } else {
                    try _.setField(&_.pathname, value);
                }
            },
            .Hash => {
                if (value.len > 0 && value[0] != '#') {
                    const h = try std.fmt.allocPrint(_.allocator, "#{s}", .{value});
                    _.setOwned(&_.hash, h);
                } else {
                    try _.setField(&_.hash, value);
                }
            },
            .Username => _.setOwned(&_.username, try encodeComponentAlloc(_.allocator, value)),
            .Password => _.setOwned(&_.password, try encodeComponentAlloc(_.allocator, value)),
            .Auth => {
                if (colon := std.mem.indexOfScalar(u8, value, ':')) {
                    _.setOwned(&_.username, try decodeThenEncodeAlloc(_.allocator, value[0..colon]));
                    _.setOwned(&_.password, try decodeThenEncodeAlloc(_.allocator, value[colon + 1..]));
                } else {
                    _.setOwned(&_.username, try decodeThenEncodeAlloc(_.allocator, value));
                    try _.setField(&_.password, "");
                }
            },
        }
        try _.rebuildAuth();
        try _.rebuildOriginAndHref();
    }

    /// Reconstruct the full URL string.
    pub fn toString(allocator: std.mem.Allocator): ([]const u8)! {
        let out = OwnedBytes.init(allocator);

        if (_.protocol.len > 0) {
            try out.appendSlice(_.protocol);
            if (_.protocol[_.protocol.len - 1] != ':') {
                try out.appendByte(':');
            }
        }
        if ((_.protocol.len > 0 && _.slashes) || isSpecial(_.protocol)) {
            try out.appendSlice("//");
        }

        if (_.username.len > 0) {
            try out.appendSlice(_.username);
            if (_.password.len > 0) {
                try out.appendByte(':');
                try out.appendSlice(_.password);
            }
            try out.appendByte('@');
        } else if (_.password.len > 0) {
            try out.appendByte(':');
            try out.appendSlice(_.password);
            try out.appendByte('@');
        } else if (!std.mem.eql(u8, _.protocol, "file:") && isSpecial(_.protocol) &&
            _.host.len == 0 && !std.mem.eql(u8, _.pathname, "/")) {
            try out.appendByte('@');
        }

        try out.appendSlice(_.host);
        if ((_.host.len > 0 && _.host[_.host.len - 1] == ':') ||
            (hasNonEmptyTrailingPort(_.hostname) != null && _.port.len == 0)) {
            try out.appendByte(':');
        }

        try out.appendSlice(_.pathname);
        if (_.query.len > 0) {
            if (_.query[0] != '?') try out.appendByte('?');
            try out.appendSlice(_.query);
        }
        if (_.hash.len > 0) {
            try out.appendSlice(_.hash);
        }
        return out.toOwnedSlice();
    }

    /// Parse query string into key/value pairs using `querystringify`.
    pub fn parseQuery(out: []FormPair): usize {
        const q = if (_.query.len > 0 && _.query[0] == '?') _.query[1..] else _.query;
        return parseFormPairs(q, out);
    }
}

pub fn parse(allocator: std.mem.Allocator, address: []const u8): Url! {
    return Url.parse(allocator, address);
}

pub fn parseWithBase(allocator: std.mem.Allocator, address: []const u8, base: *const Url): Url! {
    return Url.parseWithBase(allocator, address, base);
}
