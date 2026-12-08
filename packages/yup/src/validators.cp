// ISO 8601 date/datetime parsing, email/URL/UUID/regex validators, and case transforms for yup.
import { isSpace, isDigit, isAlnum, toLowerByte, toUpperByte, strEq } from "cap:ascii";
import { simdIsHex32 } from "cap:uuid";
import { YupDate } from "./value.cp";
const std = @import("std");

pub struct IsoDateStruct {
    year: i32 = 0,
    month: i32 = 0,
    day: i32 = 1,
    hour: i32 = 0,
    minute: i32 = 0,
    second: i32 = 0,
    millisecond: i32 = 0,
    precision: usize? = null,
    has_z: bool = false,
    plus_minus: u8 = 0,
    hour_offset: i32 = 0,
    minute_offset: i32 = 0,
}

fn parseFixedDigits(s: string, pos: usize, count: usize): i32? {
    if (pos + count > s.len) return null;
    let acc: i32 = 0;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let c = s[pos + i];
        if (!isDigit(c)) return null;
        acc = acc * 10 + i32(c - '0');
    }
    return acc;
}

pub fn parseDateStruct(s: string): IsoDateStruct? {
    if (s.len < 4) return null;
    let pos: usize = 0;
    let res = IsoDateStruct{};
    if (s[0] == '+' || s[0] == '-') {
        let sign: i32 = if (s[0] == '-') -1 else 1;
        res.year = sign * (parseFixedDigits(s, 1, 6) ?? return null);
        pos = 7;
    } else {
        res.year = parseFixedDigits(s, 0, 4) ?? return null;
        pos = 4;
    }
    if (pos < s.len && (s[pos] == '-' || isDigit(s[pos]))) {
        if (s[pos] == '-') pos += 1;
        let mo = parseFixedDigits(s, pos, 2) ?? return null;
        if (mo < 1 || mo > 12) return null;
        res.month = mo - 1;
        pos += 2;
        if (pos < s.len && (s[pos] == '-' || isDigit(s[pos]))) {
            let saved = pos;
            if (s[pos] == '-') pos += 1;
            if (dy := parseFixedDigits(s, pos, 2)) {
                if (dy < 1 || dy > 31) return null;
                res.day = dy;
                pos += 2;
            } else pos = saved;
        }
    }
    if (pos < s.len) {
        if (s[pos] == 'T' || s[pos] == ' ') pos += 1;
        let hr = parseFixedDigits(s, pos, 2) ?? return null;
        if (hr < 0 || hr > 24) return null;
        res.hour = hr;
        pos += 2;
        if (pos < s.len && s[pos] == ':') pos += 1;
        let mn = parseFixedDigits(s, pos, 2) ?? return null;
        if (mn < 0 || mn > 59) return null;
        res.minute = mn;
        pos += 2;
        if (pos < s.len && (s[pos] == ':' || isDigit(s[pos]))) {
            if (s[pos] == ':') pos += 1;
            let sc = parseFixedDigits(s, pos, 2) ?? return null;
            if (sc < 0 || sc > 60) return null;
            res.second = sc;
            pos += 2;
            if (pos < s.len && (s[pos] == '.' || s[pos] == ',')) {
                pos += 1;
                let frac_start = pos;
                while (pos < s.len && isDigit(s[pos])) pos += 1;
                let frac_len = pos - frac_start;
                if (frac_len == 0) return null;
                res.precision = frac_len;
                let ms_val: i32 = 0;
                let k: usize = 0;
                while (k < 3) : (k += 1) {
                    ms_val *= 10;
                    if (k < frac_len) ms_val += i32(s[frac_start + k] - '0');
                }
                res.millisecond = ms_val;
            }
        }
        if (pos < s.len) {
            if (s[pos] == 'Z') {
                res.has_z = true;
                pos += 1;
            } else if (s[pos] == '+' || s[pos] == '-') {
                res.plus_minus = s[pos];
                pos += 1;
                res.hour_offset = parseFixedDigits(s, pos, 2) ?? return null;
                pos += 2;
                if (pos < s.len) {
                    if (s[pos] == ':') pos += 1;
                    res.minute_offset = parseFixedDigits(s, pos, 2) ?? return null;
                    pos += 2;
                }
            }
        }
    }
    if (pos != s.len) return null;
    return res;
}

fn daysFromCivil(year: i64, month: i64, day: i64): i64 {
    let y = if (month <= 2) year - 1 else year;
    let era = @divFloor(y, 400);
    let yoe = y - era * 400;
    let m_adj = if (month > 2) month - 3 else month + 9;
    let doy = @divFloor(153 * m_adj + 2, 5) + day - 1;
    let doe = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

pub fn parseIsoDate(s: string): YupDate {
    let st = parseDateStruct(s) ?? return YupDate.invalid();
    let days = daysFromCivil(i64(st.year), i64(st.month) + 1, i64(st.day));
    let offset_min: i64 = 0;
    if (!st.has_z && st.plus_minus != 0) {
        offset_min = i64(st.hour_offset) * 60 + i64(st.minute_offset);
        if (st.plus_minus == '+') offset_min = -offset_min;
    }
    let sec = days * 86400 + i64(st.hour) * 3600 + (i64(st.minute) + offset_min) * 60 + i64(st.second);
    return YupDate.fromMs(sec * 1000 + i64(st.millisecond));
}

pub fn isValidIsoDateTime(s: string, allow_offset: bool, precision: usize?): bool {
    if (s.len == 0) return true;
    if (s.len < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;
    let st = parseDateStruct(s) ?? return false;
    if (!st.has_z && st.plus_minus == 0) return false;
    if (!allow_offset && !st.has_z) return false;
    if (req_prec := precision) {
        if (actual := st.precision) { if (actual != req_prec) return false; } else return false;
    }
    return true;
}

fn isEmailLocalChar(c: u8): bool {
    if (isAlnum(c)) return true;
    switch (c) {
        '.', '!', '#', '$', '%', '&', '\'', '*', '+', '/', '=', '?', '^', '_', '`', '{', '|', '}', '~', '-' => return true,
        else => return false,
    }
}

pub fn isValidEmail(s: string): bool {
    if (s.len == 0) return true;
    let at_pos: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '@') { if (at_pos != null) return false; at_pos = i; }
    }
    let at = at_pos ?? return false;
    if (at == 0 || at + 1 >= s.len) return false;
    for (c of s[0..at]) { if (!isEmailLocalChar(c)) return false; }
    let domain = s[at + 1 .. s.len];
    let pos: usize = 0;
    while (pos < domain.len) {
        let start = pos;
        while (pos < domain.len && domain[pos] != '.') pos += 1;
        let label = domain[start..pos];
        if (label.len == 0 || label.len > 63 || !isAlnum(label[0]) || !isAlnum(label[label.len - 1])) return false;
        for (c of label) { if (!isAlnum(c) && c != '-') return false; }
        if (pos < domain.len && domain[pos] == '.') {
            pos += 1;
            if (pos == domain.len) return false;
        }
    }
    return true;
}

pub fn isValidUrl(s: string): bool {
    if (s.len == 0) return true;
    let rest = s;
    if (rest.len >= 7 && (strEq(rest[0..7], "http://") || strEq(rest[0..7], "HTTP://"))) rest = rest[7..rest.len]
    else if (rest.len >= 8 && (strEq(rest[0..8], "https://") || strEq(rest[0..8], "HTTPS://"))) rest = rest[8..rest.len]
    else if (rest.len >= 6 && (strEq(rest[0..6], "ftp://") || strEq(rest[0..6], "FTP://"))) rest = rest[6..rest.len]
    else if (rest.len >= 2 && rest[0] == '/' && rest[1] == '/') rest = rest[2..rest.len]
    else return false;
    if (rest.len == 0) return false;

    let auth_end: usize = 0;
    while (auth_end < rest.len && rest[auth_end] != '/' && rest[auth_end] != '?' && rest[auth_end] != '#') {
        if (isSpace(rest[auth_end])) return false;
        auth_end += 1;
    }
    let auth = rest[0..auth_end];
    if (auth.len == 0) return false;
    let host_port = auth;
    if (at_idx := std.mem.indexOfScalar(u8, auth, '@')) host_port = auth[at_idx + 1 .. auth.len];
    let host = host_port;
    if (ci := std.mem.indexOfScalar(u8, host_port, ':')) {
        host = host_port[0..ci];
        for (pc of host_port[ci + 1 .. host_port.len]) { if (!isDigit(pc)) return false; }
    }
    if (host.len == 0) return false;
    let has_dot = false;
    let label_len: usize = 0;
    for (hc of host) {
        if (!(isAlnum(hc) || hc == '-' || hc == '.' || hc == '_' || hc == '~' || hc >= 0x80)) return false;
        if (hc == '.') { if (label_len == 0) return false; has_dot = true; label_len = 0; } else label_len += 1;
    }
    if (!has_dot) return false;
    for (rc of rest[auth_end..rest.len]) { if (isSpace(rc)) return false; }
    return true;
}

pub fn isValidUuid(s: string): bool {
    if (s.len != 36 || s[8] != '-' || s[13] != '-' || s[18] != '-' || s[23] != '-') return false;
    let hex32: [32]u8 = undefined;
    @memcpy(hex32[0..8], s[0..8]);
    @memcpy(hex32[8..12], s[9..13]);
    @memcpy(hex32[12..16], s[14..18]);
    @memcpy(hex32[16..20], s[19..23]);
    @memcpy(hex32[20..32], s[24..36]);
    if (!simdIsHex32(hex32[0..32])) return false;
    let all_zero = true;
    for (c of hex32) { if (c != '0') { all_zero = false; break; } }
    if (all_zero) return true;
    if (s[14] < '1' || s[14] > '5') return false;
    let v = toLowerByte(s[19]);
    return v == '8' || v == '9' || v == 'a' || v == 'b';
}

// ============================================================================
// Lightweight regex matcher for StringSchema.matches()
// ============================================================================

struct AtomRes { matched: bool, next_p: usize }

fn matchCharClass(pat: string, p_idx: usize, ch: u8, ci: bool): AtomRes {
    let i = p_idx + 1;
    let negate = i < pat.len && pat[i] == '^';
    if (negate) i += 1;
    let matched = false;
    let cc = if (ci) toLowerByte(ch) else ch;
    while (i < pat.len && pat[i] != ']') {
        let lo = pat[i];
        if (lo == '\\' && i + 1 < pat.len) { i += 1; lo = pat[i]; }
        if (i + 2 < pat.len && pat[i + 1] == '-' && pat[i + 2] != ']') {
            let hi = pat[i + 2];
            let lo_c = if (ci) toLowerByte(lo) else lo;
            let hi_c = if (ci) toLowerByte(hi) else hi;
            if (cc >= lo_c && cc <= hi_c) matched = true;
            i += 3;
        } else {
            if (cc == (if (ci) toLowerByte(lo) else lo)) matched = true;
            i += 1;
        }
    }
    if (i < pat.len && pat[i] == ']') i += 1;
    return AtomRes{ matched: if (negate) !matched else matched, next_p: i };
}

fn matchAtom(pat: string, p: usize, ch: u8, ci: bool): AtomRes {
    let pc = pat[p];
    if (pc == '.') return AtomRes{ matched: ch != '\n', next_p: p + 1 };
    if (pc == '[') return matchCharClass(pat, p, ch, ci);
    if (pc == '\\' && p + 1 < pat.len) {
        let esc = pat[p + 1];
        let ok = switch (esc) {
            'd' => isDigit(ch),
            'D' => !isDigit(ch),
            'w' => isAlnum(ch) || ch == '_',
            'W' => !(isAlnum(ch) || ch == '_'),
            's' => isSpace(ch),
            'S' => !isSpace(ch),
            else => if (ci) toLowerByte(ch) == toLowerByte(esc) else ch == esc,
        };
        return AtomRes{ matched: ok, next_p: p + 2 };
    }
    return AtomRes{ matched: if (ci) toLowerByte(ch) == toLowerByte(pc) else ch == pc, next_p: p + 1 };
}

fn atomEnd(pat: string, p: usize): usize {
    if (p >= pat.len) return p;
    if (pat[p] == '\\') return if (p + 2 <= pat.len) p + 2 else pat.len;
    if (pat[p] == '[') {
        let i = p + 1;
        while (i < pat.len && pat[i] != ']') {
            let step: usize = if (pat[i] == '\\' && i + 1 < pat.len) 2 else 1;
            i += step;
        }
        return if (i < pat.len) i + 1 else pat.len;
    }
    return p + 1;
}

fn matchHere(pat: string, p: usize, text: string, t: usize, ci: bool): bool {
    if (p >= pat.len) return true;
    if (pat[p] == '$' && p + 1 == pat.len) return t == text.len;
    let a_end = atomEnd(pat, p);
    if (a_end < pat.len) {
        let q = pat[a_end];
        if (q == '*' || q == '+' || q == '?') {
            return matchQuantified(pat, p, a_end + 1, text, t, if (q == '+') 1 else 0, if (q == '?') 1 else (text.len - t), ci);
        }
        if (q == '{') {
            let j = a_end + 1;
            let n1 = j;
            while (j < pat.len && isDigit(pat[j])) j += 1;
            if (j > n1 && j < pat.len) {
                let min_r = std.fmt.parseInt(usize, pat[n1..j], 10) catch 0;
                let max_r = min_r;
                if (pat[j] == ',') {
                    j += 1;
                    let n2 = j;
                    while (j < pat.len && isDigit(pat[j])) j += 1;
                    max_r = if (j > n2) (std.fmt.parseInt(usize, pat[n2..j], 10) catch min_r) else (text.len - t);
                }
                if (j < pat.len && pat[j] == '}') return matchQuantified(pat, p, j + 1, text, t, min_r, max_r, ci);
            }
        }
    }
    if (t >= text.len) return false;
    let m = matchAtom(pat, p, text[t], ci);
    return m.matched && matchHere(pat, m.next_p, text, t + 1, ci);
}

fn matchQuantified(pat: string, atom_p: usize, rest_p: usize, text: string, t: usize, min_r: usize, max_r: usize, ci: bool): bool {
    let count: usize = 0;
    while (count < max_r && t + count < text.len) {
        if (!matchAtom(pat, atom_p, text[t + count], ci).matched) break;
        count += 1;
    }
    if (count < min_r) return false;
    let k = count;
    while (true) {
        if (matchHere(pat, rest_p, text, t + k, ci)) return true;
        if (k == min_r) break;
        k -= 1;
    }
    return false;
}

pub fn regexSearch(pattern: string, text: string, ci: bool): bool {
    if (pattern.len == 0) return true;
    let depth: usize = 0;
    let in_b = false;
    let start: usize = 0;
    let has_alt = false;
    let i: usize = 0;
    while (i < pattern.len) : (i += 1) {
        let c = pattern[i];
        if (c == '\\' && i + 1 < pattern.len) { i += 1; continue; }
        if (c == '[') in_b = true else if (c == ']') in_b = false
        else if (!in_b && c == '(') depth += 1 else if (!in_b && c == ')' && depth > 0) depth -= 1
        else if (!in_b && depth == 0 && c == '|') {
            has_alt = true;
            if (regexSearchSingle(pattern[start..i], text, ci)) return true;
            start = i + 1;
        }
    }
    return if (has_alt) regexSearchSingle(pattern[start..pattern.len], text, ci) else regexSearchSingle(pattern, text, ci);
}

fn regexSearchSingle(pat: string, text: string, ci: bool): bool {
    if (pat.len > 0 && pat[0] == '^') return matchHere(pat, 1, text, 0, ci);
    let t: usize = 0;
    while (t <= text.len) : (t += 1) {
        if (matchHere(pat, 0, text, t, ci)) return true;
    }
    return false;
}

// ============================================================================
// String case transforms (replaces npm `tiny-case`, reuses `cap:ascii`)
// ============================================================================

pub fn toLowerString(allocator: std.mem.Allocator, s: string): string! {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) : (i += 1) out[i] = toLowerByte(s[i]);
    return out;
}

pub fn toUpperString(allocator: std.mem.Allocator, s: string): string! {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) : (i += 1) out[i] = toUpperByte(s[i]);
    return out;
}

pub fn isLowerString(s: string): bool {
    for (c of s) { if (c >= 'A' && c <= 'Z') return false; }
    return true;
}

pub fn isUpperString(s: string): bool {
    for (c of s) { if (c >= 'a' && c <= 'z') return false; }
    return true;
}

pub fn toCamelCase(allocator: std.mem.Allocator, s: string): string! {
    let out = std.ArrayList(u8).empty;
    let cap_next = false;
    let seen = false;
    for (c of s) {
        if (c == '_' || c == '-' || isSpace(c)) { if (seen) cap_next = true; continue; }
        if (cap_next) { try out.append(allocator, toUpperByte(c)); cap_next = false; }
        else if (!seen) try out.append(allocator, toLowerByte(c))
        else try out.append(allocator, c);
        seen = true;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn toSnakeCase(allocator: std.mem.Allocator, s: string): string! {
    let out = std.ArrayList(u8).empty;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (c == '-' || isSpace(c)) {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '_') try out.append(allocator, '_');
            continue;
        }
        if (c >= 'A' && c <= 'Z') {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '_') {
                let prev = s[i - 1];
                let prev_lo = (prev >= 'a' && prev <= 'z') || isDigit(prev);
                let next_lo = (i + 1 < s.len) && (s[i + 1] >= 'a' && s[i + 1] <= 'z');
                if (prev_lo || next_lo) try out.append(allocator, '_');
            }
            try out.append(allocator, toLowerByte(c));
        } else try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn toConstantCase(allocator: std.mem.Allocator, s: string): string! {
    return try toUpperString(allocator, try toSnakeCase(allocator, s));
}
