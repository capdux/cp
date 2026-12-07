// fileURLToPath, pathToFileURL, domainToASCII, format for bare-url (npm/bare-url@2.7.0)
const std = @import("std");
const builtin = @import("builtin");
import { hexCharUpper, hexVal, toLowerByte, eqIgnoreCase, isAlpha } from "cap:ascii";
import { BareURL } from "./url";
import { BareURLSearchParams, SearchParamInput } from "./searchParams";

fn hasEncodedByte(s: []const u8, target: u8): bool {
    let i: usize = 0;
    while (i + 2 < s.len) : (i += 1) {
        if (s[i] == '%') {
            const hi = hexVal(s[i + 1]);
            const lo = hexVal(s[i + 2]);
            if (hi != null && lo != null) {
                if (((hi.? << 4) | lo.?) == target) return true;
            }
        }
    }
    return false;
}

pub fn decodePercentPath(allocator: std.mem.Allocator, encoded: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < encoded.len) {
        if (encoded[i] == '%' && i + 2 < encoded.len) {
            const hi = hexVal(encoded[i + 1]);
            const lo = hexVal(encoded[i + 2]);
            if (hi != null && lo != null) {
                try out.append(allocator, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.append(allocator, encoded[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub fn encodeFilePath(allocator: std.mem.Allocator, pathname: []const u8, is_windows: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of pathname) {
        if (is_windows && c == '\\') {
            try out.append(allocator, '/');
            continue;
        }
        const need_enc = c == '%' || c == '#' || c == '?' || c == '\n' || c == '\r' || c == '\t' ||
            (!is_windows && c == '\\') || c == ' ';
        if (need_enc) {
            try out.append(allocator, '%');
            try out.append(allocator, hexCharUpper((c >> 4) & 0x0F));
            try out.append(allocator, hexCharUpper(c & 0x0F));
        } else {
            try out.append(allocator, c);
        }
    }
    return out.toOwnedSlice(allocator);
}

pub fn fileURLToPathWithPlatform(allocator: std.mem.Allocator, url_str: []const u8, is_windows: bool): ![]u8 {
    let u = try BareURL.parse(allocator, url_str, null);
    defer u.deinit();

    if (!eqIgnoreCase(u.protocol(), "file:")) {
        return error.InvalidUrlScheme;
    }

    const host = u.hostname();
    if (!is_windows && host.len > 0 && !eqIgnoreCase(host, "localhost")) {
        return error.InvalidFileUrlHost;
    }

    const encoded = u.pathname();
    if (std.mem.indexOfScalar(u8, encoded, '%') != null) {
        if (hasEncodedByte(encoded, '/')) return error.InvalidFileUrlPath;
        if (is_windows && hasEncodedByte(encoded, '\\')) return error.InvalidFileUrlPath;
        if (hasEncodedByte(encoded, 0x00)) return error.InvalidFileUrlPath;
    }

    const decoded = try decodePercentPath(allocator, encoded);
    errdefer allocator.free(decoded);

    if (is_windows) {
        let win_buf = try allocator.alloc(u8, decoded.len);
        defer allocator.free(win_buf);
        for (i of 0..decoded.len) {
            win_buf[i] = if (decoded[i] == '/') '\\' else decoded[i];
        }
        if (host.len > 0 && !eqIgnoreCase(host, "localhost")) {
            allocator.free(decoded);
            return std.fmt.allocPrint(allocator, "\\\\{s}{s}", .{ host, win_buf });
        }
        if (win_buf.len < 3 || !isAlpha(win_buf[1]) || win_buf[2] != ':') {
            allocator.free(decoded);
            return error.InvalidFileUrlPath;
        }
        const res = try allocator.dupe(u8, win_buf[1..]);
        allocator.free(decoded);
        return res;
    }

    return decoded;
}

pub fn fileURLToPath(allocator: std.mem.Allocator, url_str: []const u8): ![]u8 {
    return fileURLToPathWithPlatform(allocator, url_str, builtin.os.tag == .windows);
}

pub fn pathToFileURLWithPlatform(allocator: std.mem.Allocator, pathname: []const u8, is_windows: bool): !BareURL {
    if (pathname.len == 0) return error.InvalidArgValue;

    if (is_windows && pathname.len >= 2 && pathname[0] == '\\' && pathname[1] == '\\') {
        const host_start: usize = if (std.mem.startsWith(u8, pathname, "\\\\?\\UNC\\")) 8 else 2;
        const rest = pathname[host_start..];
        const slash_rel = std.mem.indexOfScalar(u8, rest, '\\') orelse return error.InvalidArgValue;
        if (slash_rel == 0) return error.InvalidArgValue;
        const unc_host = rest[0..slash_rel];
        const unc_path = rest[slash_rel..];
        const enc_path = try encodeFilePath(allocator, unc_path, true);
        defer allocator.free(enc_path);
        const full = try std.fmt.allocPrint(allocator, "file://{s}{s}", .{ unc_host, enc_path });
        defer allocator.free(full);
        return BareURL.parse(allocator, full, null);
    }

    const enc = try encodeFilePath(allocator, pathname, is_windows);
    defer allocator.free(enc);

    let full: []u8 = undefined;
    if (enc.len > 0 && enc[0] == '/') {
        full = try std.fmt.allocPrint(allocator, "file://{s}", .{enc});
    } else {
        full = try std.fmt.allocPrint(allocator, "file:///{s}", .{enc});
    }
    defer allocator.free(full);
    return BareURL.parse(allocator, full, null);
}

pub fn pathToFileURL(allocator: std.mem.Allocator, pathname: []const u8): !BareURL {
    return pathToFileURLWithPlatform(allocator, pathname, builtin.os.tag == .windows);
}

pub fn domainToASCII(allocator: std.mem.Allocator, domain: []const u8): ![]u8 {
    if (domain.len == 0) return allocator.alloc(u8, 0);
    const probe = try std.fmt.allocPrint(allocator, "ws://{s}/", .{domain});
    defer allocator.free(probe);
    let u = BareURL.parse(allocator, probe, null) catch return allocator.alloc(u8, 0);
    defer u.deinit();
    return allocator.dupe(u8, u.hostname());
}

pub fn domainToUnicode(allocator: std.mem.Allocator, domain: []const u8): ![]u8 {
    return domainToASCII(allocator, domain);
}

pub struct UrlFormatParts {
    pub protocol: ([]const u8)? = null,
    pub auth: ([]const u8)? = null,
    pub host: ([]const u8)? = null,
    pub hostname: ([]const u8)? = null,
    pub port: ([]const u8)? = null,
    pub pathname: ([]const u8)? = null,
    pub search: ([]const u8)? = null,
    pub query: ([]const SearchParamInput)? = null,
    pub hash: ([]const u8)? = null,
    pub slashes: bool = false,
}

fn needsSlashesForProtocol(proto: []const u8): bool {
    const clean = if (proto.len > 0 && proto[proto.len - 1] == ':') proto[0 .. proto.len - 1] else proto;
    return eqIgnoreCase(clean, "http") || eqIgnoreCase(clean, "https") ||
        eqIgnoreCase(clean, "ftp") || eqIgnoreCase(clean, "gopher") ||
        eqIgnoreCase(clean, "file");
}

pub fn formatUrl(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (proto := parts.protocol) {
        try out.appendSlice(allocator, proto);
        if (proto.len == 0 || proto[proto.len - 1] != ':') {
            try out.append(allocator, ':');
        }
        if (parts.slashes || needsSlashesForProtocol(proto)) {
            try out.appendSlice(allocator, "//");
        }
    }

    if (auth := parts.auth) {
        if (parts.host != null || parts.hostname != null) {
            try out.appendSlice(allocator, auth);
            try out.append(allocator, '@');
        }
    }

    if (h := parts.host) {
        try out.appendSlice(allocator, h);
    } else if (hn := parts.hostname) {
        try out.appendSlice(allocator, hn);
        if (p := parts.port) {
            if (p.len > 0) {
                try out.append(allocator, ':');
                try out.appendSlice(allocator, p);
            }
        }
    }

    if (pn := parts.pathname) {
        if (pn.len > 0) {
            if (pn[0] != '/') try out.append(allocator, '/');
            try out.appendSlice(allocator, pn);
        }
    }

    if (s := parts.search) {
        if (s.len > 0) {
            if (s[0] != '?') try out.append(allocator, '?');
            try out.appendSlice(allocator, s);
        }
    } else if (q := parts.query) {
        let sp = try BareURLSearchParams.fromPairs(allocator, q);
        defer sp.deinit();
        const qs = try sp.toString(allocator);
        defer allocator.free(qs);
        if (qs.len > 0) {
            try out.append(allocator, '?');
            try out.appendSlice(allocator, qs);
        }
    }

    if (ha := parts.hash) {
        if (ha.len > 0) {
            if (ha[0] != '#') try out.append(allocator, '#');
            try out.appendSlice(allocator, ha);
        }
    }

    return out.toOwnedSlice(allocator);
}
