// Source: npm/js-cookie@3.0.8 (https://github.com/js-cookie/js-cookie, MIT) | Upstream LOC: 129 -> CP LOC: 150 (116.3%)
const std = @import("std");
pub const MS_PER_DAY: i64 = 86_400_000;
pub type ConverterFn = *const fn (std.mem.Allocator, []const u8, []const u8): anyerror![]u8;
pub struct CookieConverter { pub read: ConverterFn = defaultConverterRead, pub write: ConverterFn = defaultConverterWrite }
pub struct CookieEntry { pub name: []u8, pub value: []u8 }

pub struct CookieAttributes {
    pub path: ([]const u8)? = null,
    pub domain: ([]const u8)? = null,
    pub expires_days: f64? = null,
    pub expires_utc: ([]const u8)? = null,
    pub secure: bool = false,
    pub same_site: ([]const u8)? = null,
    pub http_only: bool = false,
    pub static fn merge(b: CookieAttributes, o: CookieAttributes) -> CookieAttributes {
        return CookieAttributes { path: o.path ?? b.path, domain: o.domain ?? b.domain, expires_days: o.expires_days ?? b.expires_days, expires_utc: o.expires_utc ?? (if (o.expires_days != null) null else b.expires_utc), secure: b.secure || o.secure, same_site: o.same_site ?? b.same_site, http_only: b.http_only || o.http_only };
    }
}

fn percentEncode(a: std.mem.Allocator, input: []const u8, extra: []const u8, esc_parens: bool) -> ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(a);
    const hex = "0123456789ABCDEF";
    for (ch of input) {
        const ok = std.ascii.isAlphanumeric(ch) || std.mem.indexOfScalar(u8, "-_.!~*'()", ch) != null || std.mem.indexOfScalar(u8, extra, ch) != null;
        if (ok && (!esc_parens || (ch != '(' && ch != ')'))) { try out.append(a, ch); }
        else { try out.append(a, '%'); try out.append(a, hex[(ch >> 4) & 0x0F]); try out.append(a, hex[ch & 0x0F]); }
    }
    return try out.toOwnedSlice(a);
}

fn percentDecode(a: std.mem.Allocator, input: []const u8, strict: bool) -> ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(a);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            const hi: u8? = if (i + 2 < input.len) (std.fmt.charToDigit(input[i + 1], 16) catch null) else null;
            const lo: u8? = if (i + 2 < input.len) (std.fmt.charToDigit(input[i + 2], 16) catch null) else null;
            if (hi != null && lo != null) { try out.append(a, (hi.? << 4) | lo.?); i += 3; continue; }
            if (strict) return error.InvalidUriEncoding;
        }
        try out.append(a, input[i]); i += 1;
    }
    return try out.toOwnedSlice(a);
}

pub fn encodeURIComponent(a: std.mem.Allocator, s: []const u8) -> ![]u8 { return percentEncode(a, s, "", false); }
pub fn decodeURIComponent(a: std.mem.Allocator, s: []const u8) -> ![]u8 { return percentDecode(a, s, true); }
pub fn defaultConverterWrite(a: std.mem.Allocator, v: []const u8, _: []const u8) -> ![]u8 { return percentEncode(a, v, "#$&+/:<=>?@[]^`{|}", false); }
pub fn encodeCookieName(a: std.mem.Allocator, n: []const u8) -> ![]u8 { return percentEncode(a, n, "#$&+^`|", true); }
pub fn defaultConverterRead(a: std.mem.Allocator, v: []const u8, _: []const u8) -> ![]u8 {
    return percentDecode(a, if (v.len >= 2 && v[0] == '"') v[1..(v.len - 1)] else if (v.len == 1 && v[0] == '"') "" else v, false);
}

pub fn formatUtcDate(a: std.mem.Allocator, unix_ms: i64) -> ![]u8 {
    const secs = @divFloor(unix_ms, 1000); const days = @divFloor(secs, 86400); const sod = @mod(secs, 86400);
    const dow: [7][]const u8 = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
    const mon: [12][]const u8 = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    const z: i64 = days + 719468; const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe: u64 = @intCast(z - era * 146097); const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100); const mp: u64 = (5 * doy + 2) / 153;
    const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    const y: i64 = @as(i64, @intCast(yoe)) + era * 400 + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
    return std.fmt.allocPrint(a, "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT", .{
        dow[@as(usize, @intCast(@mod(days + 4, 7)))], @as(u8, @intCast(doy - (153 * mp + 2) / 5 + 1)), mon[m - 1], @as(u64, @intCast(if (y >= 0) y else 0)),
        @as(u8, @intCast(@divTrunc(sod, 3600))), @as(u8, @intCast(@divTrunc(@mod(sod, 3600), 60))), @as(u8, @intCast(@mod(sod, 60))),
    });
}

pub struct Cookies {
    allocator: std.mem.Allocator,
    pub converter: CookieConverter,
    pub attributes: CookieAttributes,
    entries: std.ArrayList(CookieEntry),
    pub static fn init(a: std.mem.Allocator) -> Cookies { return Cookies { allocator: a, converter: CookieConverter {}, attributes: CookieAttributes { path: "/" }, entries: std.ArrayList(CookieEntry).empty }; }
    pub fn deinit(*_) { for (e of _.entries.items) { _.allocator.free(e.name); _.allocator.free(e.value); } _.entries.deinit(_.allocator); }
    pub fn withAttributes(attrs: CookieAttributes) -> Cookies { return Cookies { allocator: _.allocator, converter: _.converter, attributes: CookieAttributes.merge(_.attributes, attrs), entries: std.ArrayList(CookieEntry).empty }; }
    pub fn withConverter(conv: CookieConverter) -> Cookies { return Cookies { allocator: _.allocator, converter: conv, attributes: _.attributes, entries: std.ArrayList(CookieEntry).empty }; }
    pub fn serialize(name: []const u8, value: []const u8, attrs_opt: CookieAttributes?, now_ms: i64) -> ![]u8 {
        const m = if (attrs_opt != null) CookieAttributes.merge(_.attributes, attrs_opt.?) else _.attributes;
        const en = try encodeCookieName(_.allocator, name); defer _.allocator.free(en);
        const ev = try _.converter.write(_.allocator, value, name); defer _.allocator.free(ev);
        let out = std.ArrayList(u8).empty; errdefer out.deinit(_.allocator);
        try out.appendSlice(_.allocator, en); try out.append(_.allocator, '='); try out.appendSlice(_.allocator, ev);
        if (m.path != null && m.path.?.len > 0) { try out.appendSlice(_.allocator, "; path="); try out.appendSlice(_.allocator, std.mem.sliceTo(m.path.?, ';')); }
        if (m.domain != null && m.domain.?.len > 0) { try out.appendSlice(_.allocator, "; domain="); try out.appendSlice(_.allocator, std.mem.sliceTo(m.domain.?, ';')); }
        if (m.expires_utc != null && m.expires_utc.?.len > 0) { try out.appendSlice(_.allocator, "; expires="); try out.appendSlice(_.allocator, std.mem.sliceTo(m.expires_utc.?, ';')); }
        else if (m.expires_days != null) {
            const utc = try formatUtcDate(_.allocator, now_ms + @as(i64, @intFromFloat(m.expires_days.? * @as(f64, @floatFromInt(MS_PER_DAY)))));
            defer _.allocator.free(utc); try out.appendSlice(_.allocator, "; expires="); try out.appendSlice(_.allocator, utc);
        }
        if (m.secure) try out.appendSlice(_.allocator, "; secure");
        if (m.same_site != null && m.same_site.?.len > 0) { try out.appendSlice(_.allocator, "; samesite="); try out.appendSlice(_.allocator, std.mem.sliceTo(m.same_site.?, ';')); }
        if (m.http_only) try out.appendSlice(_.allocator, "; httponly");
        return try out.toOwnedSlice(_.allocator);
    }
    pub fn setAt(*_, name: []const u8, value: []const u8, attrs_opt: CookieAttributes?, now_ms: i64) -> ![]u8 {
        const ser = try _.serialize(name, value, attrs_opt, now_ms);
        const m = if (attrs_opt != null) CookieAttributes.merge(_.attributes, attrs_opt.?) else _.attributes;
        const exp = m.expires_days != null && m.expires_days.? < 0.0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                if (exp) { _.allocator.free(_.entries.items[i].name); _.allocator.free(_.entries.items[i].value); * = _.entries.orderedRemove(i); return ser; }
                const nv = try _.allocator.dupe(u8, value); _.allocator.free(_.entries.items[i].value); _.entries.items[i].value = nv; return ser;
            }
        }
        if (!exp) {
            const nd = try _.allocator.dupe(u8, name); errdefer _.allocator.free(nd);
            const vd = try _.allocator.dupe(u8, value); errdefer _.allocator.free(vd);
            try _.entries.append(_.allocator, CookieEntry { name: nd, value: vd });
        }
        return ser;
    }
    pub fn set(*_, name: []const u8, value: []const u8, attrs_opt: CookieAttributes?) -> ![]u8 { return _.setAt(name, value, attrs_opt, 0); }
    pub fn remove(*_, name: []const u8, attrs_opt: CookieAttributes?) -> ![]u8 { return _.setAt(name, "", CookieAttributes.merge(attrs_opt ?? CookieAttributes {}, CookieAttributes { expires_days: -1.0 }), 0); }
    pub fn toCookieHeader() -> ![]u8 {
        let out = std.ArrayList(u8).empty; errdefer out.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) try out.appendSlice(_.allocator, "; ");
            const en = try encodeCookieName(_.allocator, _.entries.items[i].name); defer _.allocator.free(en);
            const ev = try _.converter.write(_.allocator, _.entries.items[i].value, _.entries.items[i].name); defer _.allocator.free(ev);
            try out.appendSlice(_.allocator, en); try out.append(_.allocator, '='); try out.appendSlice(_.allocator, ev);
        }
        return try out.toOwnedSlice(_.allocator);
    }
    pub fn get(header: []const u8, name: []const u8) -> !([]u8)? {
        const all = try _.getAll(header); defer freeCookieEntries(_.allocator, all);
        for (e of all) { if (std.mem.eql(u8, e.name, name)) return try _.allocator.dupe(u8, e.value); }
        return null;
    }
    pub fn getFromJar(name: []const u8) -> ([]const u8)? { for (e of _.entries.items) { if (std.mem.eql(u8, e.name, name)) return e.value; } return null; }
    pub fn getAll(header: []const u8) -> ![]CookieEntry {
        let list = std.ArrayList(CookieEntry).empty;
        errdefer { for (e of list.items) { _.allocator.free(e.name); _.allocator.free(e.value); } list.deinit(_.allocator); }
        if (header.len == 0) return try list.toOwnedSlice(_.allocator);
        let it = std.mem.splitSequence(u8, header, "; ");
        while (pair := it.next()) {
            if (pair.len == 0) continue;
            const eq = std.mem.indexOfScalar(u8, pair, '=') ?? pair.len;
            const dn = decodeURIComponent(_.allocator, pair[0..eq]) catch continue;
            let dup = false; for (e of list.items) { if (std.mem.eql(u8, e.name, dn)) { dup = true; break; } }
            if (dup) { _.allocator.free(dn); continue; }
            if (dv := _.converter.read(_.allocator, if (eq < pair.len) pair[(eq + 1)..] else "", dn) catch null) { try list.append(_.allocator, CookieEntry { name: dn, value: dv }); } else { _.allocator.free(dn); }
        }
        return try list.toOwnedSlice(_.allocator);
    }
}
pub fn freeCookieEntries(a: std.mem.Allocator, entries: []CookieEntry) { for (e of entries) { a.free(e.name); a.free(e.value); } a.free(entries); }
