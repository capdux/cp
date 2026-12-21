// packages/soup3/src/uri_functions.cp — URI Parser/Resolver, Form Codec, Header Parsers, HTTP Dates & Public Suffix (TLD)

const std = @import("std");
import { HTTPVersion, DateFormat, SoupErr, parseHttpVersion } from "./enums_flags.cp";

pub struct Uri {
    pub scheme: []const u8;
    pub user: []const u8;
    pub password: []const u8;
    pub host: []const u8;
    pub port: u16;
    pub path: []const u8;
    pub query: []const u8;
    pub fragment: []const u8;

    pub static fn empty(): Uri {
        return Uri {
            scheme: "",
            user: "",
            password: "",
            host: "",
            port: 0,
            path: "/",
            query: "",
            fragment: "",
        };
    }

    pub static fn parse(input: []const u8): !Uri {
        const s = std.mem.trim(u8, input, " \t\r\n");
        if (s.len == 0) { return SoupErr.InvalidUri; }

        let uri = Uri.empty();
        let rest = s;

        // Scheme
        if (colon := std.mem.indexOf(u8, rest, "://")) {
            uri.scheme = rest[0..colon];
            rest = rest[(colon + 3)..];
        } else {
            return SoupErr.InvalidUri;
        }

        // Fragment
        if (hash := std.mem.indexOfScalar(u8, rest, '#')) {
            uri.fragment = rest[(hash + 1)..];
            rest = rest[0..hash];
        }

        // Query
        if (qmark := std.mem.indexOfScalar(u8, rest, '?')) {
            uri.query = rest[(qmark + 1)..];
            rest = rest[0..qmark];
        }

        // Authority vs Path
        let authority = rest;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            authority = rest[0..slash];
            uri.path = rest[slash..];
        } else {
            uri.path = "/";
        }

        // Userinfo
        let hostport = authority;
        if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const uinfo = authority[0..at];
            hostport = authority[(at + 1)..];
            if (pcol := std.mem.indexOfScalar(u8, uinfo, ':')) {
                uri.user = uinfo[0..pcol];
                uri.password = uinfo[(pcol + 1)..];
            } else {
                uri.user = uinfo;
            }
        }

        // Host & Port (handles IPv6 [::1]:8080)
        if (hostport.len > 0 && hostport[0] == '[') {
            if (rb := std.mem.indexOfScalar(u8, hostport, ']')) {
                uri.host = hostport[1..rb];
                if (rb + 1 < hostport.len && hostport[rb + 1] == ':') {
                    uri.port = std.fmt.parseInt(u16, hostport[(rb + 2)..], 10) catch return SoupErr.InvalidUri;
                }
            } else {
                return SoupErr.InvalidUri;
            }
        } else if (pcol := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            uri.host = hostport[0..pcol];
            uri.port = std.fmt.parseInt(u16, hostport[(pcol + 1)..], 10) catch return SoupErr.InvalidUri;
        } else {
            uri.host = hostport;
        }

        if (uri.port == 0) {
            uri.port = defaultPortForScheme(uri.scheme);
        }
        return uri;
    }

    pub fn effectivePort(): u16 {
        if (_.port != 0) { return _.port; }
        return defaultPortForScheme(_.scheme);
    }

    pub fn isHttps(): bool {
        return std.ascii.eqlIgnoreCase(_.scheme, "https") || std.ascii.eqlIgnoreCase(_.scheme, "wss");
    }

    pub fn isDefaultPort(): bool {
        return _.effectivePort() == defaultPortForScheme(_.scheme);
    }

    pub fn equal(other: Uri): bool {
        return std.ascii.eqlIgnoreCase(_.scheme, other.scheme)
            && std.ascii.eqlIgnoreCase(_.host, other.host)
            && _.effectivePort() == other.effectivePort()
            && std.mem.eql(u8, _.path, other.path)
            && std.mem.eql(u8, _.query, other.query);
    }

    pub fn withScheme(new_scheme: []const u8): Uri {
        const new_port: u16 = if (_.isDefaultPort()) defaultPortForScheme(new_scheme) else _.port;
        return Uri {
            scheme: new_scheme,
            user: _.user,
            password: _.password,
            host: _.host,
            port: new_port,
            path: _.path,
            query: _.query,
            fragment: _.fragment,
        };
    }

    pub fn withPath(new_path: []const u8): Uri {
        return Uri {
            scheme: _.scheme,
            user: _.user,
            password: _.password,
            host: _.host,
            port: _.port,
            path: new_path,
            query: _.query,
            fragment: _.fragment,
        };
    }

    pub fn format(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, _.scheme);
        w = appendSlice(buf, w, "://");
        if (_.user.len > 0) {
            w = appendSlice(buf, w, _.user);
            if (_.password.len > 0) {
                w = appendSlice(buf, w, ":");
                w = appendSlice(buf, w, _.password);
            }
            w = appendSlice(buf, w, "@");
        }
        w = appendSlice(buf, w, _.host);
        if (!_.isDefaultPort() && _.port != 0) {
            w = appendSlice(buf, w, ":");
            const pstr = std.fmt.bufPrint(buf[w..], "{d}", .{_.port}) catch "";
            w = w + pstr.len;
        }
        w = appendSlice(buf, w, if (_.path.len > 0) _.path else "/");
        if (_.query.len > 0) {
            w = appendSlice(buf, w, "?");
            w = appendSlice(buf, w, _.query);
        }
        if (_.fragment.len > 0) {
            w = appendSlice(buf, w, "#");
            w = appendSlice(buf, w, _.fragment);
        }
        return buf[0..w];
    }

    pub fn requestTarget(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, if (_.path.len > 0) _.path else "/");
        if (_.query.len > 0) {
            w = appendSlice(buf, w, "?");
            w = appendSlice(buf, w, _.query);
        }
        return buf[0..w];
    }
}

pub fn defaultPortForScheme(scheme: []const u8): u16 {
    if (std.ascii.eqlIgnoreCase(scheme, "http") || std.ascii.eqlIgnoreCase(scheme, "ws")) { return 80; }
    if (std.ascii.eqlIgnoreCase(scheme, "https") || std.ascii.eqlIgnoreCase(scheme, "wss")) { return 443; }
    if (std.ascii.eqlIgnoreCase(scheme, "ftp")) { return 21; }
    return 0;
}

pub fn uriEqual(a: Uri, b: Uri): bool {
    return a.equal(b);
}

pub fn appendSlice(buf: []u8, pos: usize, s: []const u8): usize {
    if (pos >= buf.len) { return pos; }
    const avail = buf.len - pos;
    const n = if (s.len < avail) s.len else avail;
    @memcpy(buf[pos..(pos + n)], s[0..n]);
    return pos + n;
}

// Percent-encoding & application/x-www-form-urlencoded (functions.rs)
pub fn isUnreservedUriChar(c: u8): bool {
    return (c >= 'A' && c <= 'Z')
        || (c >= 'a' && c <= 'z')
        || (c >= '0' && c <= '9')
        || c == '-' || c == '.' || c == '_' || c == '~';
}

pub fn hexDigit(n: u8): u8 {
    return if (n < 10) ('0' + n) else ('A' + (n - 10));
}

pub fn hexVal(c: u8): (u8)? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

pub fn formEncodeComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (isUnreservedUriChar(c) || c == ' ') {
            out_len = out_len + 1;
        } else {
            out_len = out_len + 3;
        }
        i = i + 1;
    }
    let out = try unsafe { allocator.alloc(u8, out_len) };
    let w: usize = 0;
    i = 0;
    while (i < input.len) {
        const c = input[i];
        if (isUnreservedUriChar(c)) {
            out[w] = c;
            w = w + 1;
        } else if (c == ' ') {
            out[w] = '+';
            w = w + 1;
        } else {
            out[w] = '%';
            out[w + 1] = hexDigit((c >> 4) & 0x0F);
            out[w + 2] = hexDigit(c & 0x0F);
            w = w + 3;
        }
        i = i + 1;
    }
    return out;
}

pub fn formDecodeComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, input.len) };
    let w: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '+') {
            out[w] = ' ';
            w = w + 1;
            i = i + 1;
        } else if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    out[w] = (hi << 4) | lo;
                    w = w + 1;
                    i = i + 3;
                    continue;
                }
            }
            out[w] = input[i];
            w = w + 1;
            i = i + 1;
        } else {
            out[w] = input[i];
            w = w + 1;
            i = i + 1;
        }
    }
    const shrunk = try unsafe { allocator.realloc(out, w) };
    return shrunk;
}

pub struct FormEntry {
    pub key: []const u8;
    pub value: []const u8;
}

pub const MAX_FORM_ENTRIES: usize = 64;

pub struct FormData {
    pub entries: [MAX_FORM_ENTRIES]FormEntry;
    pub len: usize;

    pub static fn init(): FormData {
        let fd = FormData {
            entries: undefined,
            len: 0,
        };
        let i: usize = 0;
        while (i < MAX_FORM_ENTRIES) {
            fd.entries[i] = FormEntry { key: "", value: "" };
            i = i + 1;
        }
        return fd;
    }

    pub fn add(*_, key: []const u8, value: []const u8): !void {
        if (_.len >= MAX_FORM_ENTRIES) { return SoupErr.CapacityExceeded; }
        _.entries[_.len] = FormEntry { key: key, value: value };
        _.len = _.len + 1;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len) {
            if (std.mem.eql(u8, _.entries[i].key, key)) {
                return _.entries[i].value;
            }
            i = i + 1;
        }
        return null;
    }

    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            const ek = try formEncodeComponent(allocator, _.entries[i].key);
            defer { unsafe { allocator.free(ek); } }
            const ev = try formEncodeComponent(allocator, _.entries[i].value);
            defer { unsafe { allocator.free(ev); } }
            total = total + ek.len + 1 + ev.len + (if (i > 0) @as(usize, 1) else @as(usize, 0));
            i = i + 1;
        }
        let out = try unsafe { allocator.alloc(u8, total) };
        let w: usize = 0;
        i = 0;
        while (i < _.len) {
            if (i > 0) { out[w] = '&'; w = w + 1; }
            const ek = try formEncodeComponent(allocator, _.entries[i].key);
            defer { unsafe { allocator.free(ek); } }
            @memcpy(out[w..(w + ek.len)], ek);
            w = w + ek.len;
            out[w] = '=';
            w = w + 1;
            const ev = try formEncodeComponent(allocator, _.entries[i].value);
            defer { unsafe { allocator.free(ev); } }
            @memcpy(out[w..(w + ev.len)], ev);
            w = w + ev.len;
            i = i + 1;
        }
        return out;
    }
}

pub fn formDecode(allocator: std.mem.Allocator, encoded: []const u8): !FormData {
    let fd = FormData.init();
    if (encoded.len == 0) { return fd; }
    let pos: usize = 0;
    while (pos <= encoded.len) {
        const amp = std.mem.indexOfScalarPos(u8, encoded, pos, '&') orelse encoded.len;
        const pair = encoded[pos..amp];
        if (pair.len > 0) {
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = try formDecodeComponent(allocator, pair[0..eq]);
                const v = try formDecodeComponent(allocator, pair[(eq + 1)..]);
                try fd.add(k, v);
            } else {
                const k = try formDecodeComponent(allocator, pair);
                try fd.add(k, "");
            }
        }
        if (amp >= encoded.len) { break; }
        pos = amp + 1;
    }
    return fd;
}

// Header list & parameter parsing helpers (soup_header_*)
pub fn headerContains(header: []const u8, token: []const u8): bool {
    let pos: usize = 0;
    while (pos < header.len) {
        const comma = std.mem.indexOfScalarPos(u8, header, pos, ',') orelse header.len;
        const item = std.mem.trim(u8, header[pos..comma], " \t");
        if (std.ascii.eqlIgnoreCase(item, token)) {
            return true;
        }
        if (comma >= header.len) { break; }
        pos = comma + 1;
    }
    return false;
}

pub struct QualityItem {
    pub value: []const u8;
    pub q: f64;
}

pub fn headerParseQualityList(header: []const u8, out_buf: []QualityItem): usize {
    let cnt: usize = 0;
    let pos: usize = 0;
    while (pos < header.len && cnt < out_buf.len) {
        const comma = std.mem.indexOfScalarPos(u8, header, pos, ',') orelse header.len;
        const part = std.mem.trim(u8, header[pos..comma], " \t");
        if (part.len > 0) {
            let val = part;
            let q: f64 = 1.0;
            if (semi := std.mem.indexOfScalar(u8, part, ';')) {
                val = std.mem.trim(u8, part[0..semi], " \t");
                const params = std.mem.trim(u8, part[(semi + 1)..], " \t");
                if (std.mem.startsWith(u8, params, "q=") || std.mem.startsWith(u8, params, "Q=")) {
                    q = std.fmt.parseFloat(f64, params[2..]) catch 1.0;
                }
            }
            if (q > 0.0) {
                out_buf[cnt] = QualityItem { value: val, q: q };
                cnt = cnt + 1;
            }
        }
        if (comma >= header.len) { break; }
        pos = comma + 1;
    }
    // Insertion sort descending by quality q
    let i: usize = 1;
    while (i < cnt) {
        const key = out_buf[i];
        let j: usize = i;
        while (j > 0 && out_buf[j - 1].q < key.q) {
            out_buf[j] = out_buf[j - 1];
            j = j - 1;
        }
        out_buf[j] = key;
        i = i + 1;
    }
    return cnt;
}

pub struct ParsedRequestLine {
    pub method: []const u8;
    pub path: []const u8;
    pub version: HTTPVersion;
}

pub fn headersParseRequestLine(line_in: []const u8): !ParsedRequestLine {
    const line = std.mem.trim(u8, line_in, "\r\n ");
    const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse return SoupErr.InvalidHeader;
    const method = line[0..sp1];
    const rest1 = std.mem.trimStart(u8, line[(sp1 + 1)..], " ");
    const sp2 = std.mem.indexOfScalar(u8, rest1, ' ') orelse return SoupErr.InvalidHeader;
    const path = rest1[0..sp2];
    const ver_str = std.mem.trim(u8, rest1[(sp2 + 1)..], " ");
    const ver = parseHttpVersion(ver_str) orelse return SoupErr.InvalidHeader;
    return ParsedRequestLine { method: method, path: path, version: ver };
}

pub struct ParsedStatusLine {
    pub version: HTTPVersion;
    pub status_code: u32;
    pub reason_phrase: []const u8;
}

pub fn headersParseStatusLine(line_in: []const u8): !ParsedStatusLine {
    const line = std.mem.trim(u8, line_in, "\r\n ");
    const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse return SoupErr.InvalidHeader;
    const ver = parseHttpVersion(line[0..sp1]) orelse return SoupErr.InvalidHeader;
    const rest1 = std.mem.trimStart(u8, line[(sp1 + 1)..], " ");
    let code_end: usize = rest1.len;
    let phrase: []const u8 = "";
    if (sp2 := std.mem.indexOfScalar(u8, rest1, ' ')) {
        code_end = sp2;
        phrase = std.mem.trimStart(u8, rest1[(sp2 + 1)..], " ");
    }
    const code = std.fmt.parseInt(u32, rest1[0..code_end], 10) catch return SoupErr.InvalidHeader;
    return ParsedStatusLine { version: ver, status_code: code, reason_phrase: phrase };
}

// HTTP Date formatting & parsing (RFC 7231 / Cookie format)
pub struct HttpDateTime {
    pub year: i32;
    pub month: u8;
    pub day: u8;
    pub hour: u8;
    pub minute: u8;
    pub second: u8;
    pub weekday: u8; // 0=Sun..6=Sat

    pub static fn init(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8): HttpDateTime {
        return HttpDateTime {
            year: year,
            month: month,
            day: day,
            hour: hour,
            minute: minute,
            second: second,
            weekday: computeWeekday(year, month, day),
        };
    }

    pub fn toUnixSeconds(): i64 {
        const y: i64 = if (_.month <= 2) @as(i64, _.year) - 1 else @as(i64, _.year);
        const era: i64 = @divFloor(y, 400);
        const yoe: i64 = y - era * 400;
        const m: i64 = @as(i64, _.month);
        const d: i64 = @as(i64, _.day);
        const doy: i64 = @divTrunc(153 * (m + (if (m > 2) @as(i64, -3) else @as(i64, 9))) + 2, 5) + d - 1;
        const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
        const days = era * 146097 + doe - 719468;
        return days * 86400 + @as(i64, _.hour) * 3600 + @as(i64, _.minute) * 60 + @as(i64, _.second);
    }

    pub static fn fromUnixSeconds(ts: i64): HttpDateTime {
        const days = @divFloor(ts, 86400);
        const rem = @mod(ts, 86400);
        const z = days + 719468;
        const era = @divFloor(z, 146097);
        const doe = z - era * 146097;
        const yoe = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        const y = yoe + era * 400;
        const doy = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp = @divTrunc(5 * doy + 2, 153);
        const d: u8 = @intCast(doy - @divTrunc(153 * mp + 2, 5) + 1);
        const m: u8 = @intCast(mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9)));
        const year: i32 = @intCast(if (m <= 2) y + 1 else y);
        const hr: u8 = @intCast(@divTrunc(rem, 3600));
        const rem_h = @mod(rem, 3600);
        const mn: u8 = @intCast(@divTrunc(rem_h, 60));
        const sc: u8 = @intCast(@mod(rem_h, 60));
        return HttpDateTime.init(year, m, d, hr, mn, sc);
    }

    pub fn format(fmt: DateFormat, buf: []u8): []const u8 {
        const wd = weekdayName(_.weekday);
        const mn = monthName(_.month);
        if (fmt == DateFormat.Cookie) {
            return std.fmt.bufPrint(
                buf,
                "{s}, {d:0>2}-{s}-{d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT",
                .{ wd, _.day, mn, _.year, _.hour, _.minute, _.second },
            ) catch "";
        }
        return std.fmt.bufPrint(
            buf,
            "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT",
            .{ wd, _.day, mn, _.year, _.hour, _.minute, _.second },
        ) catch "";
    }
}

pub fn computeWeekday(year: i32, month: u8, day: u8): u8 {
    // Sakamoto's algorithm (0=Sun..6=Sat)
    let y = year;
    if (month < 3) { y = y - 1; }
    let t: i32 = 0;
    switch (month) {
        1 => t = 0,
        2 => t = 3,
        3 => t = 2,
        4 => t = 5,
        5 => t = 0,
        6 => t = 3,
        7 => t = 5,
        8 => t = 1,
        9 => t = 4,
        10 => t = 6,
        11 => t = 2,
        12 => t = 4,
        else => t = 0,
    }
    const w = @mod(y + @divFloor(y, 4) - @divFloor(y, 100) + @divFloor(y, 400) + t + @as(i32, day), 7);
    return @intCast(w);
}

pub fn weekdayName(wd: u8): []const u8 {
    switch (wd) {
        0 => return "Sun",
        1 => return "Mon",
        2 => return "Tue",
        3 => return "Wed",
        4 => return "Thu",
        5 => return "Fri",
        6 => return "Sat",
        else => return "Sun",
    }
}

pub fn monthName(m: u8): []const u8 {
    switch (m) {
        1 => return "Jan",
        2 => return "Feb",
        3 => return "Mar",
        4 => return "Apr",
        5 => return "May",
        6 => return "Jun",
        7 => return "Jul",
        8 => return "Aug",
        9 => return "Sep",
        10 => return "Oct",
        11 => return "Nov",
        12 => return "Dec",
        else => return "Jan",
    }
}

// Public Suffix / TLD helpers (soup_tld_*)
pub fn isIpAddressHost(host: []const u8): bool {
    if (host.len == 0) { return false; }
    if (std.mem.indexOfScalar(u8, host, ':') != null) { return true; }
    let i: usize = 0;
    while (i < host.len) {
        const c = host[i];
        if (!((c >= '0' && c <= '9') || c == '.')) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

pub fn isKnownMultiLabelPublicSuffix(suffix: []const u8): bool {
    return std.ascii.eqlIgnoreCase(suffix, "co.uk")
        || std.ascii.eqlIgnoreCase(suffix, "org.uk")
        || std.ascii.eqlIgnoreCase(suffix, "gov.uk")
        || std.ascii.eqlIgnoreCase(suffix, "ac.uk")
        || std.ascii.eqlIgnoreCase(suffix, "com.au")
        || std.ascii.eqlIgnoreCase(suffix, "net.au")
        || std.ascii.eqlIgnoreCase(suffix, "org.au")
        || std.ascii.eqlIgnoreCase(suffix, "co.jp")
        || std.ascii.eqlIgnoreCase(suffix, "ne.jp")
        || std.ascii.eqlIgnoreCase(suffix, "or.jp")
        || std.ascii.eqlIgnoreCase(suffix, "com.cn")
        || std.ascii.eqlIgnoreCase(suffix, "net.cn")
        || std.ascii.eqlIgnoreCase(suffix, "org.cn")
        || std.ascii.eqlIgnoreCase(suffix, "gov.cn")
        || std.ascii.eqlIgnoreCase(suffix, "com.br")
        || std.ascii.eqlIgnoreCase(suffix, "co.kr")
        || std.ascii.eqlIgnoreCase(suffix, "co.nz")
        || std.ascii.eqlIgnoreCase(suffix, "com.sg")
        || std.ascii.eqlIgnoreCase(suffix, "com.tw")
        || std.ascii.eqlIgnoreCase(suffix, "github.io")
        || std.ascii.eqlIgnoreCase(suffix, "gitlab.io");
}

pub fn tldDomainIsPublicSuffix(domain_in: []const u8): bool {
    const domain = std.mem.trim(u8, domain_in, ".");
    if (domain.len == 0) { return false; }
    if (std.mem.indexOfScalar(u8, domain, '.') == null) {
        return true;
    }
    return isKnownMultiLabelPublicSuffix(domain);
}

pub fn tldGetBaseDomain(hostname_in: []const u8): ![]const u8 {
    const hostname = std.mem.trim(u8, hostname_in, ".");
    if (hostname.len == 0) { return SoupErr.TldInvalidHostname; }
    if (isIpAddressHost(hostname)) { return SoupErr.TldIsIpAddress; }
    const last_dot = std.mem.lastIndexOfScalar(u8, hostname, '.') orelse return SoupErr.TldNotEnoughDomains;
    if (last_dot == 0 || last_dot + 1 >= hostname.len) {
        return SoupErr.TldInvalidHostname;
    }
    const prev_dot_opt = std.mem.lastIndexOfScalar(u8, hostname[0..last_dot], '.');
    if (prev_dot := prev_dot_opt) {
        const two_label = hostname[(prev_dot + 1)..];
        if (isKnownMultiLabelPublicSuffix(two_label)) {
            if (prev_prev := std.mem.lastIndexOfScalar(u8, hostname[0..prev_dot], '.')) {
                return hostname[(prev_prev + 1)..];
            }
            return hostname;
        }
        return two_label;
    }
    if (isKnownMultiLabelPublicSuffix(hostname)) {
        return SoupErr.TldNotEnoughDomains;
    }
    return hostname;
}
