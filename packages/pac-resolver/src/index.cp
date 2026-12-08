// Source: npm/pac-resolver@9.0.2 (https://github.com/TooTallNate/proxy-agents, MIT) | Upstream LOC: 654 -> CP LOC: 562 (85.9%)

import { isDigit, strEq, eqIgnoreCase, startsWith, endsWith, findByte } from "cap:ascii";
import { NameMatcher, CompileOptions, CompiledFunction, compile } from "../../degenerator/src/index.cp";
const std = @import("std");

pub const PacError = error{
    MissingHost,
    InvalidFamily,
    InvalidUrl,
    OutOfMemory,
};

// ---------------------------------------------------------------------------
// Utility & Timezone Helpers
// ---------------------------------------------------------------------------

pub fn isGMT(v: string): bool {
    return strEq(v, "GMT");
}

pub struct PacDateTime {
    pub year: i32,
    pub month: u8,    // 1..12
    pub day: u8,      // 1..31
    pub weekday: u8,  // 0=SUN .. 6=SAT
    pub hour: u8,     // 0..23
    pub minute: u8,   // 0..59
    pub second: u8,   // 0..59

    /// Converts Unix epoch seconds (UTC) into a civil PacDateTime using Howard Hinnant's algorithm.
    pub static fn fromUnixSeconds(epoch_secs: i64): PacDateTime {
        let days = @divFloor(epoch_secs, 86400);
        let rem: u64 = @intCast(@mod(epoch_secs, 86400));
        const hour: u8 = @intCast(rem / 3600);
        const minute: u8 = @intCast((rem % 3600) / 60);
        const second: u8 = @intCast(rem % 60);

        // 1970-01-01 was Thursday (4)
        const weekday: u8 = @intCast(@mod(days + 4, 7));

        const z = days + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
        const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
        if (m <= 2) { y += 1; }

        return PacDateTime{
            year: @intCast(y),
            month: m,
            day: d,
            weekday: weekday,
            hour: hour,
            minute: minute,
            second: second,
        };
    }

    pub static fn now(): PacDateTime {
        return PacDateTime.fromUnixSeconds(0);
    }
}

fn valueInRange(start: i64, value: i64, finish: i64): bool {
    return start <= value && value <= finish;
}

// ---------------------------------------------------------------------------
// DNS / Hostname PAC Functions
// ---------------------------------------------------------------------------

/// Returns true iff the domain of hostname matches `domain`.
/// Example: `dnsDomainIs("www.netscape.com", ".netscape.com") == true`.
pub fn dnsDomainIs(host: string, domain: string): bool {
    if (domain.len == 0) { return true; }
    if (host.len < domain.len) { return false; }
    return strEq(host[(host.len - domain.len)..host.len], domain);
}

/// Returns the number of DNS domain levels (number of dots) in the hostname.
/// Example: `dnsDomainLevels("www.netscape.com") == 2`.
pub fn dnsDomainLevels(host: string): usize {
    let levels: usize = 0;
    for (i of 0..host.len) {
        if (host[i] == '.') { levels += 1; }
    }
    return levels;
}

/// True iff there is no domain name in the hostname (no dots).
/// Example: `isPlainHostName("www") == true`.
pub fn isPlainHostName(host: string): bool {
    return findByte(host, '.', 0) == null;
}

/// True if the hostname matches `hostdom` exactly, or if there is no domain
/// part in `host` and its labels match the prefix of `hostdom`.
pub fn localHostOrDomainIs(host: string, hostdom: string): bool {
    let h_start: usize = 0;
    let d_start: usize = 0;
    while (true) {
        const h_dot = findByte(host, '.', h_start);
        const d_dot = findByte(hostdom, '.', d_start);
        const h_end = if (h_dot != null) h_dot.? else host.len;
        const d_end = if (d_dot != null) d_dot.? else hostdom.len;

        if (!strEq(host[h_start..h_end], hostdom[d_start..d_end])) {
            return false;
        }
        if (h_dot == null) {
            return true;
        }
        if (d_dot == null) {
            return false;
        }
        h_start = h_end + 1;
        d_start = d_end + 1;
    }
}

/// Returns true if `str` matches the PAC shell expression `shexp` (`*` and `?`).
pub fn shExpMatch(str: string, shexp: string): bool {
    let si: usize = 0;
    let pi: usize = 0;
    let star_pi: usize? = null;
    let star_si: usize = 0;

    while (si < str.len) {
        if (pi < shexp.len && (shexp[pi] == '?' || shexp[pi] == str[si])) {
            si += 1;
            pi += 1;
        } else if (pi < shexp.len && shexp[pi] == '*') {
            star_pi = pi;
            star_si = si;
            pi += 1;
        } else if (star_pi != null) {
            pi = star_pi.? + 1;
            star_si += 1;
            si = star_si;
        } else {
            return false;
        }
    }
    while (pi < shexp.len && shexp[pi] == '*') {
        pi += 1;
    }
    return pi == shexp.len;
}

// ---------------------------------------------------------------------------
// IPv4 / Netmask / Loopback Helpers (ip.js, isInNet.js, myIpAddress.js)
// ---------------------------------------------------------------------------

/// Parses a dotted-quad IPv4 address string into a big-endian `u32`.
pub fn parseIpv4(addr: string): u32? {
    let result: u32 = 0;
    let octet_count: usize = 0;
    let pos: usize = 0;
    while (pos < addr.len) {
        if (octet_count >= 4) { return null; }
        let val: u32 = 0;
        let digits: usize = 0;
        while (pos < addr.len && isDigit(addr[pos])) {
            val = val * 10 + @as(u32, addr[pos] - '0');
            if (val > 255) { return null; }
            digits += 1;
            pos += 1;
        }
        if (digits == 0) { return null; }
        result = (result << 8) | val;
        octet_count += 1;
        if (pos < addr.len) {
            if (addr[pos] != '.') { return null; }
            pos += 1;
            if (pos == addr.len) { return null; }
        }
    }
    if (octet_count != 4) { return null; }
    return result;
}

pub fn normalizeFamily(family: string): string {
    if (strEq(family, "4") || eqIgnoreCase(family, "ipv4") || family.len == 0) {
        return "ipv4";
    }
    if (strEq(family, "6") || eqIgnoreCase(family, "ipv6")) {
        return "ipv6";
    }
    return family;
}

pub fn isLoopback(addr: string): bool {
    if (strEq(addr, "::1") || strEq(addr, "::") || strEq(addr, "fe80::1")) {
        return true;
    }
    let check = addr;
    if (startsWith(addr, "::ffff:") || startsWith(addr, "::FFFF:")) {
        check = addr[7..addr.len];
    }
    if (ip_val := parseIpv4(check)) {
        return (ip_val >> 24) == 127;
    }
    return false;
}

pub fn loopback(family: string): !string {
    const norm = normalizeFamily(family);
    if (strEq(norm, "ipv4")) { return "127.0.0.1"; }
    if (strEq(norm, "ipv6")) { return "fe80::1"; }
    return PacError.InvalidFamily;
}

pub fn myIpAddress(): string {
    return "127.0.0.1";
}

/// Netmask matcher: true iff `(ip & mask) == (pattern & mask)`.
pub struct Netmask {
    pub network: u32,
    pub mask: u32,

    pub static fn parse(pattern: string, mask_str: string): Netmask? {
        const p = parseIpv4(pattern) orelse return null;
        const m = parseIpv4(mask_str) orelse return null;
        return Netmask{ network: p & m, mask: m };
    }

    pub fn contains(ip_str: string): bool {
        const ip_val = parseIpv4(ip_str) orelse return false;
        return (ip_val & _.mask) == _.network;
    }
}

/// Optional host-to-IPv4 mapping table for deterministic DNS resolution in PAC scripts.
pub struct DnsEntry {
    pub host: string,
    pub ip: string,
}

pub struct DnsTable {
    pub entries: []const DnsEntry,

    pub static fn empty(): DnsTable {
        return DnsTable{ entries: &.{} };
    }

    pub fn lookup(host: string): string? {
        if (parseIpv4(host) != null) {
            return host;
        }
        for (i of 0.._.entries.len) {
            if (eqIgnoreCase(_.entries[i].host, host)) {
                return _.entries[i].ip;
            }
        }
        if (eqIgnoreCase(host, "localhost")) {
            return "127.0.0.1";
        }
        return null;
    }
}

/// Resolves a hostname into a dot-separated IPv4 string using the provided DNS table.
pub fn dnsResolve(host: string, table: DnsTable): string? {
    return table.lookup(host);
}

/// Returns true iff `host` can be resolved to an IPv4 address.
pub fn isResolvable(host: string, table: DnsTable): bool {
    return table.lookup(host) != null;
}

/// True iff the resolved IPv4 address of `host` matches `(pattern, mask)`.
pub fn isInNet(host: string, pattern: string, mask: string, table: DnsTable): bool {
    const resolved = table.lookup(host) orelse return false;
    const nm = Netmask.parse(pattern, mask) orelse return false;
    return nm.contains(resolved);
}

// ---------------------------------------------------------------------------
// Weekday, Time, and Date Range PAC Functions
// ---------------------------------------------------------------------------

fn weekdayIndex(name: string): i32 {
    if (eqIgnoreCase(name, "SUN")) { return 0; }
    if (eqIgnoreCase(name, "MON")) { return 1; }
    if (eqIgnoreCase(name, "TUE")) { return 2; }
    if (eqIgnoreCase(name, "WED")) { return 3; }
    if (eqIgnoreCase(name, "THU")) { return 4; }
    if (eqIgnoreCase(name, "FRI")) { return 5; }
    if (eqIgnoreCase(name, "SAT")) { return 6; }
    return -1;
}

fn monthIndex(name: string): i32 {
    if (eqIgnoreCase(name, "JAN")) { return 1; }
    if (eqIgnoreCase(name, "FEB")) { return 2; }
    if (eqIgnoreCase(name, "MAR")) { return 3; }
    if (eqIgnoreCase(name, "APR")) { return 4; }
    if (eqIgnoreCase(name, "MAY")) { return 5; }
    if (eqIgnoreCase(name, "JUN")) { return 6; }
    if (eqIgnoreCase(name, "JUL")) { return 7; }
    if (eqIgnoreCase(name, "AUG")) { return 8; }
    if (eqIgnoreCase(name, "SEP")) { return 9; }
    if (eqIgnoreCase(name, "OCT")) { return 10; }
    if (eqIgnoreCase(name, "NOV")) { return 11; }
    if (eqIgnoreCase(name, "DEC")) { return 12; }
    return -1;
}

/// True if `dt.weekday` matches `wd1` or lies inclusively between `wd1` and `wd2`
/// (with wrap-around support, e.g. `weekdayRange("FRI", "MON", ...)`).
pub fn weekdayRange(wd1: string, wd2: string?, gmt_opt: string?, dt: PacDateTime): bool {
    let wd2_is_gmt = false;
    if (gmt_opt == null && wd2 != null && isGMT(wd2.?)) {
        wd2_is_gmt = true;
    }
    const idx1 = weekdayIndex(wd1);
    if (idx1 < 0) { return false; }

    let idx2: i32 = -1;
    if (!wd2_is_gmt && wd2 != null) {
        idx2 = weekdayIndex(wd2.?);
    }

    const today: i32 = @intCast(dt.weekday);
    if (idx2 < 0) {
        return today == idx1;
    }
    if (idx1 <= idx2) {
        return valueInRange(idx1, today, idx2);
    }
    return valueInRange(idx1, today, 6) || valueInRange(0, today, idx2);
}

fn secondsElapsedToday(hh: i64, mm: i64, ss: i64): i64 {
    return hh * 3600 + mm * 60 + ss;
}

/// Evaluates PAC `timeRange(...)` with 1, 2, 4, or 6 numeric arguments against `dt`.
pub fn timeRange(args: []const i32, dt: PacDateTime): bool {
    const h: i64 = @intCast(dt.hour);
    const m: i64 = @intCast(dt.minute);
    const s: i64 = @intCast(dt.second);

    if (args.len == 1) {
        return h == args[0];
    }
    if (args.len == 2) {
        return args[0] <= h && h < args[1];
    }
    if (args.len == 4) {
        const start = secondsElapsedToday(args[0], args[1], 0);
        const cur = secondsElapsedToday(h, m, 0);
        const end = secondsElapsedToday(args[2], args[3], 59);
        return valueInRange(start, cur, end);
    }
    if (args.len == 6) {
        const start = secondsElapsedToday(args[0], args[1], args[2]);
        const cur = secondsElapsedToday(h, m, s);
        const end = secondsElapsedToday(args[3], args[4], args[5]);
        return valueInRange(start, cur, end);
    }
    return false;
}

pub enum DateArgKind {
    Day,
    Month,
    Year,
    Gmt,
}

pub struct DateArg {
    pub kind: DateArgKind,
    pub value: i32,

    pub static fn day(d: i32): DateArg { return DateArg{ kind: DateArgKind.Day, value: d }; }
    pub static fn month(name: string): DateArg { return DateArg{ kind: DateArgKind.Month, value: monthIndex(name) }; }
    pub static fn year(y: i32): DateArg { return DateArg{ kind: DateArgKind.Year, value: y }; }
    pub static fn gmt(): DateArg { return DateArg{ kind: DateArgKind.Gmt, value: 0 }; }
}

fn packDateKey(y: i32, m: i32, d: i32): i64 {
    return @as(i64, y) * 10000 + @as(i64, m) * 100 + @as(i64, d);
}

/// Evaluates PAC `dateRange(...)` for single or bounded day/month/year specifications.
pub fn dateRange(raw_args: []const DateArg, dt: PacDateTime): bool {
    let n = raw_args.len;
    if (n > 0 && raw_args[n - 1].kind == DateArgKind.Gmt) {
        n -= 1;
    }
    if (n == 0) { return false; }

    const cur_y: i32 = dt.year;
    const cur_m: i32 = @intCast(dt.month);
    const cur_d: i32 = @intCast(dt.day);

    if (n == 1) {
        const a = raw_args[0];
        if (a.kind == DateArgKind.Day) { return cur_d == a.value; }
        if (a.kind == DateArgKind.Month) { return cur_m == a.value; }
        if (a.kind == DateArgKind.Year) { return cur_y == a.value; }
        return false;
    }
    if (n == 2) {
        const a = raw_args[0];
        const b = raw_args[1];
        if (a.kind == DateArgKind.Day && b.kind == DateArgKind.Day) {
            return if (a.value <= b.value) valueInRange(a.value, cur_d, b.value) else (cur_d >= a.value || cur_d <= b.value);
        }
        if (a.kind == DateArgKind.Month && b.kind == DateArgKind.Month) {
            return if (a.value <= b.value) valueInRange(a.value, cur_m, b.value) else (cur_m >= a.value || cur_m <= b.value);
        }
        if (a.kind == DateArgKind.Year && b.kind == DateArgKind.Year) {
            return valueInRange(a.value, cur_y, b.value);
        }
        if (a.kind == DateArgKind.Day && b.kind == DateArgKind.Month) {
            return cur_d == a.value && cur_m == b.value;
        }
        if (a.kind == DateArgKind.Month && b.kind == DateArgKind.Year) {
            return cur_m == a.value && cur_y == b.value;
        }
        return false;
    }
    if (n == 3) {
        if (raw_args[0].kind == DateArgKind.Day && raw_args[1].kind == DateArgKind.Month && raw_args[2].kind == DateArgKind.Year) {
            return cur_d == raw_args[0].value && cur_m == raw_args[1].value && cur_y == raw_args[2].value;
        }
        return false;
    }
    if (n == 4) {
        if (raw_args[0].kind == DateArgKind.Day && raw_args[1].kind == DateArgKind.Month &&
            raw_args[2].kind == DateArgKind.Day && raw_args[3].kind == DateArgKind.Month) {
            const start = packDateKey(0, raw_args[1].value, raw_args[0].value);
            const cur = packDateKey(0, cur_m, cur_d);
            const end = packDateKey(0, raw_args[3].value, raw_args[2].value);
            return if (start <= end) valueInRange(start, cur, end) else (cur >= start || cur <= end);
        }
        if (raw_args[0].kind == DateArgKind.Month && raw_args[1].kind == DateArgKind.Year &&
            raw_args[2].kind == DateArgKind.Month && raw_args[3].kind == DateArgKind.Year) {
            const start = packDateKey(raw_args[1].value, raw_args[0].value, 1);
            const cur = packDateKey(cur_y, cur_m, cur_d);
            const end = packDateKey(raw_args[3].value, raw_args[2].value, 31);
            return valueInRange(start, cur, end);
        }
        return false;
    }
    if (n == 6) {
        const start = packDateKey(raw_args[2].value, raw_args[1].value, raw_args[0].value);
        const cur = packDateKey(cur_y, cur_m, cur_d);
        const end = packDateKey(raw_args[5].value, raw_args[4].value, raw_args[3].value);
        return valueInRange(start, cur, end);
    }
    return false;
}

// ---------------------------------------------------------------------------
// URL Host Extraction & PAC Resolver Compiler (index.js)
// ---------------------------------------------------------------------------

/// Extracts the hostname from a URL string (e.g. `https://example.com:8443/path` -> `example.com`).
pub fn extractHostFromUrl(url: string): !string {
    let start: usize = 0;
    if (scheme_end := std.mem.indexOf(u8, url, "://")) {
        start = scheme_end + 3;
    } else {
        return PacError.InvalidUrl;
    }
    let end = start;
    while (end < url.len && url[end] != '/' && url[end] != '?' && url[end] != '#') {
        end += 1;
    }
    let authority = url[start..end];
    if (at_idx := findByte(authority, '@', 0)) {
        authority = authority[(at_idx + 1)..authority.len];
    }
    if (authority.len == 0) { return PacError.MissingHost; }
    if (authority[0] == '[') {
        const close_b = findByte(authority, ']', 1) orelse return PacError.InvalidUrl;
        return authority[0..(close_b + 1)];
    }
    if (colon_idx := findByte(authority, ':', 0)) {
        authority = authority[0..colon_idx];
    }
    if (authority.len == 0) { return PacError.MissingHost; }
    return authority;
}

pub const PAC_SANDBOX_NAMES: [13]string = [
    "alert",
    "dateRange",
    "dnsDomainIs",
    "dnsDomainLevels",
    "dnsResolve",
    "isInNet",
    "isPlainHostName",
    "isResolvable",
    "localHostOrDomainIs",
    "myIpAddress",
    "shExpMatch",
    "timeRange",
    "weekdayRange",
];

pub struct PacResolverOptions {
    pub filename: string = "proxy.pac",
    pub extra_async_names: []const NameMatcher = &.{},
    pub dns_table: DnsTable = DnsTable.empty(),
}

pub struct PacResolver {
    pub compiled: CompiledFunction,
    pub dns_table: DnsTable,

    pub fn toString(): string {
        return _.compiled.toString();
    }

    pub fn resolveHost(url: string, host_override: string?): !string {
        if (host_override != null && host_override.?.len > 0) {
            return host_override.?;
        }
        return extractHostFromUrl(url);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.compiled.deinit(alloc);
    }
}

/// Compiles a PAC script's `FindProxyForURL` function using `degenerator`,
/// automatically injecting `async`/`await` for async PAC builtins (`dnsResolve`,
/// `isInNet`, `isResolvable`, `myIpAddress`) and any user-provided async names.
pub fn createPacResolver(alloc: std.mem.Allocator, script: string, opts: PacResolverOptions): !PacResolver {
    let async_names: std.ArrayListUnmanaged(NameMatcher) = .empty;
    defer async_names.deinit(alloc);

    try async_names.append(alloc, NameMatcher.exact("dnsResolve"));
    try async_names.append(alloc, NameMatcher.exact("isInNet"));
    try async_names.append(alloc, NameMatcher.exact("isResolvable"));
    try async_names.append(alloc, NameMatcher.exact("myIpAddress"));
    for (i of 0..opts.extra_async_names.len) {
        try async_names.append(alloc, opts.extra_async_names[i]);
    }

    const compiled = try compile(alloc, script, "FindProxyForURL", CompileOptions{
        filename: opts.filename,
        names: async_names.items,
        sandbox_names: &PAC_SANDBOX_NAMES,
    });
    return PacResolver{
        compiled: compiled,
        dns_table: opts.dns_table,
    };
}
