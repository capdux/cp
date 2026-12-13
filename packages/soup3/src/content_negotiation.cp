// packages/soup3/src/content_negotiation.cp — MediaType, Accept Negotiation, CORS, RFC 8288 Link & RFC 7239 Forwarded

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { QualityItem, headerParseQualityList, appendSlice, HttpDateTime } from "./uri_functions.cp";

pub struct MediaType {
    pub type_part: []const u8;
    pub subtype: []const u8;
    pub charset: []const u8;

    pub static fn parse(raw: []const u8): !MediaType {
        const s = std.mem.trim(u8, raw, " \t");
        const semi = std.mem.indexOfScalar(u8, s, ';') orelse s.len;
        const main = std.mem.trim(u8, s[0..semi], " \t");
        const slash = std.mem.indexOfScalar(u8, main, '/') orelse return SoupErr.InvalidHeader;
        const tp = std.mem.trim(u8, main[0..slash], " \t");
        const sub = std.mem.trim(u8, main[(slash + 1)..], " \t");
        if (tp.len == 0 || sub.len == 0) { return SoupErr.InvalidHeader; }
        let cs: []const u8 = "";
        if (semi < s.len) {
            const rest = s[(semi + 1)..];
            if (idx := std.mem.indexOf(u8, rest, "charset=")) {
                const vstart = idx + 8;
                const vend = std.mem.indexOfScalarPos(u8, rest, vstart, ';') orelse rest.len;
                cs = std.mem.trim(u8, rest[vstart..vend], " \t\"");
            }
        }
        return MediaType { type_part: tp, subtype: sub, charset: cs };
    }

    pub fn matches(pattern: MediaType): bool {
        if (std.mem.eql(u8, pattern.type_part, "*")) { return true; }
        if (!std.ascii.eqlIgnoreCase(_.type_part, pattern.type_part)) { return false; }
        if (std.mem.eql(u8, pattern.subtype, "*")) { return true; }
        return std.ascii.eqlIgnoreCase(_.subtype, pattern.subtype);
    }

    pub fn specificity(): u8 {
        if (std.mem.eql(u8, _.type_part, "*")) { return 0; }
        if (std.mem.eql(u8, _.subtype, "*")) { return 1; }
        return 2;
    }

    pub fn isJson(): bool {
        return std.ascii.eqlIgnoreCase(_.type_part, "application")
            && (std.ascii.eqlIgnoreCase(_.subtype, "json") || std.mem.endsWith(u8, _.subtype, "+json"));
    }

    pub fn isText(): bool {
        return std.ascii.eqlIgnoreCase(_.type_part, "text");
    }
}

pub fn negotiateMediaType(accept_header: []const u8, offered: []const []const u8): ([]const u8)? {
    if (offered.len == 0) { return null; }
    if (accept_header.len == 0) { return offered[0]; }
    let qitems: [32]QualityItem = undefined;
    let init_i: usize = 0;
    while (init_i < 32) {
        qitems[init_i] = QualityItem { value: "", q: 0.0 };
        init_i = init_i + 1;
    }
    const qcnt = headerParseQualityList(accept_header, qitems[0..]);
    let best_idx: (usize)? = null;
    let best_score: f64 = -1.0;

    let oi: usize = 0;
    while (oi < offered.len) {
        const off_mt = MediaType.parse(offered[oi]) catch {
            oi = oi + 1;
            continue;
        };
        let qi: usize = 0;
        while (qi < qcnt) {
            const pat_mt = MediaType.parse(qitems[qi].value) catch {
                qi = qi + 1;
                continue;
            };
            if (off_mt.matches(pat_mt)) {
                const score = qitems[qi].q * 10.0 + @as(f64, @floatFromInt(pat_mt.specificity()));
                if (score > best_score) {
                    best_score = score;
                    best_idx = oi;
                }
            }
            qi = qi + 1;
        }
        oi = oi + 1;
    }
    if (bi := best_idx) { return offered[bi]; }
    return null;
}

// CORS Policy & Preflight Evaluator
pub struct CorsPolicy {
    pub allow_origin: []const u8;
    pub allow_methods: []const u8;
    pub allow_headers: []const u8;
    pub expose_headers: []const u8;
    pub allow_credentials: bool;
    pub max_age: u32;

    pub static fn permissive(): CorsPolicy {
        return CorsPolicy {
            allow_origin: "*",
            allow_methods: "GET, POST, PUT, PATCH, DELETE, OPTIONS",
            allow_headers: "Content-Type, Authorization, X-Requested-With",
            expose_headers: "",
            allow_credentials: false,
            max_age: 86400,
        };
    }

    pub fn isOriginAllowed(origin: []const u8): bool {
        if (origin.len == 0) { return false; }
        if (std.mem.eql(u8, _.allow_origin, "*")) { return true; }
        return std.ascii.eqlIgnoreCase(_.allow_origin, origin);
    }

    pub fn isMethodAllowed(method: []const u8): bool {
        let pos: usize = 0;
        while (pos < _.allow_methods.len) {
            const comma = std.mem.indexOfScalarPos(u8, _.allow_methods, pos, ',') orelse _.allow_methods.len;
            const m = std.mem.trim(u8, _.allow_methods[pos..comma], " \t");
            if (std.ascii.eqlIgnoreCase(m, method)) { return true; }
            if (comma >= _.allow_methods.len) { break; }
            pos = comma + 1;
        }
        return false;
    }
}

// RFC 8288 Web Linking (`Link: <https://...>; rel="next"`)
pub struct LinkEntry {
    pub uri_ref: []const u8;
    pub rel: []const u8;
    pub title: []const u8;
}

pub fn parseLinkHeader(header: []const u8, out_buf: []LinkEntry): usize {
    let cnt: usize = 0;
    let pos: usize = 0;
    while (pos < header.len && cnt < out_buf.len) {
        const lt = std.mem.indexOfScalarPos(u8, header, pos, '<') orelse break;
        const gt = std.mem.indexOfScalarPos(u8, header, lt + 1, '>') orelse break;
        const uri_ref = header[(lt + 1)..gt];
        const next_comma = std.mem.indexOfScalarPos(u8, header, gt + 1, ',') orelse header.len;
        const params = header[(gt + 1)..next_comma];
        let rel: []const u8 = "";
        let title: []const u8 = "";
        let ppos: usize = 0;
        while (ppos < params.len) {
            const semi = std.mem.indexOfScalarPos(u8, params, ppos, ';') orelse params.len;
            const part = std.mem.trim(u8, params[ppos..semi], " \t");
            if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                const k = std.mem.trim(u8, part[0..eq], " \t");
                const v = std.mem.trim(u8, part[(eq + 1)..], " \t\"");
                if (std.ascii.eqlIgnoreCase(k, "rel")) { rel = v; }
                else if (std.ascii.eqlIgnoreCase(k, "title")) { title = v; }
            }
            if (semi >= params.len) { break; }
            ppos = semi + 1;
        }
        out_buf[cnt] = LinkEntry { uri_ref: uri_ref, rel: rel, title: title };
        cnt = cnt + 1;
        if (next_comma >= header.len) { break; }
        pos = next_comma + 1;
    }
    return cnt;
}

// RFC 7239 Forwarded Header (`Forwarded: for=192.0.2.60;proto=https;host=example.com`)
pub struct ForwardedEntry {
    pub for_addr: []const u8;
    pub by_addr: []const u8;
    pub host: []const u8;
    pub proto: []const u8;

    pub static fn parse(header: []const u8): ForwardedEntry {
        let entry = ForwardedEntry { for_addr: "", by_addr: "", host: "", proto: "" };
        const first_comma = std.mem.indexOfScalar(u8, header, ',') orelse header.len;
        const first = header[0..first_comma];
        let pos: usize = 0;
        while (pos < first.len) {
            const semi = std.mem.indexOfScalarPos(u8, first, pos, ';') orelse first.len;
            const part = std.mem.trim(u8, first[pos..semi], " \t");
            if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                const k = std.mem.trim(u8, part[0..eq], " \t");
                const v = std.mem.trim(u8, part[(eq + 1)..], " \t\"");
                if (std.ascii.eqlIgnoreCase(k, "for")) { entry.for_addr = v; }
                else if (std.ascii.eqlIgnoreCase(k, "by")) { entry.by_addr = v; }
                else if (std.ascii.eqlIgnoreCase(k, "host")) { entry.host = v; }
                else if (std.ascii.eqlIgnoreCase(k, "proto")) { entry.proto = v; }
            }
            if (semi >= first.len) { break; }
            pos = semi + 1;
        }
        return entry;
    }
}

// IMF-fixdate parser: "Sun, 06 Nov 1994 08:49:37 GMT"
pub fn parseMonthAbbr(s: []const u8): (u8)? {
    if (std.ascii.eqlIgnoreCase(s, "Jan")) { return 1; }
    if (std.ascii.eqlIgnoreCase(s, "Feb")) { return 2; }
    if (std.ascii.eqlIgnoreCase(s, "Mar")) { return 3; }
    if (std.ascii.eqlIgnoreCase(s, "Apr")) { return 4; }
    if (std.ascii.eqlIgnoreCase(s, "May")) { return 5; }
    if (std.ascii.eqlIgnoreCase(s, "Jun")) { return 6; }
    if (std.ascii.eqlIgnoreCase(s, "Jul")) { return 7; }
    if (std.ascii.eqlIgnoreCase(s, "Aug")) { return 8; }
    if (std.ascii.eqlIgnoreCase(s, "Sep")) { return 9; }
    if (std.ascii.eqlIgnoreCase(s, "Oct")) { return 10; }
    if (std.ascii.eqlIgnoreCase(s, "Nov")) { return 11; }
    if (std.ascii.eqlIgnoreCase(s, "Dec")) { return 12; }
    return null;
}

pub fn parseHttpDate(raw_in: []const u8): !HttpDateTime {
    const s = std.mem.trim(u8, raw_in, " \t\r\n");
    const comma = std.mem.indexOfScalar(u8, s, ',') orelse return SoupErr.InvalidDate;
    const rest = std.mem.trimStart(u8, s[(comma + 1)..], " ");
    // Expect "DD Mon YYYY HH:MM:SS GMT" (at least 20 chars)
    if (rest.len < 20) { return SoupErr.InvalidDate; }
    const day = std.fmt.parseInt(u8, rest[0..2], 10) catch return SoupErr.InvalidDate;
    const mon = parseMonthAbbr(rest[3..6]) orelse return SoupErr.InvalidDate;
    const year = std.fmt.parseInt(i32, rest[7..11], 10) catch return SoupErr.InvalidDate;
    const hr = std.fmt.parseInt(u8, rest[12..14], 10) catch return SoupErr.InvalidDate;
    const mn = std.fmt.parseInt(u8, rest[15..17], 10) catch return SoupErr.InvalidDate;
    const sc = std.fmt.parseInt(u8, rest[18..20], 10) catch return SoupErr.InvalidDate;
    return HttpDateTime.init(year, mon, day, hr, mn, sc);
}
