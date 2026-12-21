// String validators (Part 2): email, URL, FQDN, IP, port, MAC, UUID, JSON, JWT, SemVer, crypto, dates, password.
import {
    isAlpha,
    isAlnum,
    isDigit,
    isHexDigit,
    strEq,
    eqIgnoreCase,
    startsWith,
    trim,
} from "cap:ascii";
import { Semver } from "cap:semver";
import { Value, daysInMonth, parseUintRange } from "./value.cp";
import { ValidationOptions, ValidationArguments, registerRule } from "./metadata.cp";
import { isBase64 } from "./string_basic.cp";
const std = @import("std");

pub const IS_EMAIL: string = "isEmail";
pub const IS_FQDN: string = "isFqdn";
pub const IS_URL: string = "isUrl";
pub const IS_DATA_URI: string = "isDataUri";
pub const IS_MAGNET_URI: string = "isMagnetUri";
pub const IS_IP: string = "isIp";
pub const IS_PORT: string = "isPort";
pub const IS_MAC_ADDRESS: string = "isMacAddress";
pub const IS_UUID: string = "isUuid";
pub const IS_MONGO_ID: string = "isMongoId";
pub const IS_FIREBASE_PUSH_ID: string = "isFirebasePushId";
pub const IS_JSON: string = "isJson";
pub const IS_JWT: string = "isJwt";
pub const IS_MIME_TYPE: string = "isMimeType";
pub const IS_SEMVER: string = "isSemVer";
pub const IS_HASH: string = "isHash";
pub const IS_BTC_ADDRESS: string = "isBtcAddress";
pub const IS_ETHEREUM_ADDRESS: string = "isEthereumAddress";
pub const IS_DATE_STRING: string = "isDateString";
pub const IS_ISO8601: string = "isIso8601";
pub const IS_RFC3339: string = "isRFC3339";
pub const IS_MILITARY_TIME: string = "isMilitaryTime";
pub const IS_TIMEZONE: string = "isTimeZone";
pub const IS_STRONG_PASSWORD: string = "isStrongPassword";

pub fn isFQDN(value: Value, requireTld: bool, allowUnderscores: bool): bool {
    if (value.kind != .String || value.str_val.len == 0 || value.str_val.len > 253) return false;
    let s = value.str_val;
    if (s[0] == '.' || s[s.len - 1] == '.') return false;
    let labels: usize = 0;
    let start: usize = 0;
    let last_label: string = "";
    let i: usize = 0;
    while (i <= s.len) : (i += 1) {
        if (i == s.len || s[i] == '.') {
            let label = s[start..i];
            if (label.len == 0 || label.len > 63) return false;
            if (label[0] == '-' || label[label.len - 1] == '-') return false;
            for (c of label) {
                let ok = isAlnum(c) || c == '-' || (allowUnderscores && c == '_');
                if (!ok) return false;
            }
            last_label = label;
            labels += 1;
            start = i + 1;
        }
    }
    if (requireTld) {
        if (labels < 2 || last_label.len < 2) return false;
        let all_alpha = true;
        for (c of last_label) {
            if (!isAlpha(c)) {
                all_alpha = false;
                break;
            }
        }
        if (!all_alpha && !startsWith(last_label, "xn--")) return false;
    }
    return true;
}

pub fn isEmail(value: Value): bool {
    if (value.kind != .String || value.str_val.len < 3 || value.str_val.len > 254) return false;
    let s = value.str_val;
    let at_idx: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '@') {
            if (at_idx != null) return false;
            at_idx = i;
        }
    }
    if (pos := at_idx) {
        let local = s[0..pos];
        let domain = s[pos + 1 .. s.len];
        if (local.len == 0 || local.len > 64 || domain.len == 0) return false;
        if (local[0] == '.' || local[local.len - 1] == '.') return false;
        let prev_dot = false;
        for (c of local) {
            if (c == '.') {
                if (prev_dot) return false;
                prev_dot = true;
                continue;
            }
            prev_dot = false;
            let ok = isAlnum(c) || c == '!' || c == '#' || c == '$' || c == '%' ||
                c == '&' || c == '\'' || c == '*' || c == '+' || c == '-' ||
                c == '/' || c == '=' || c == '?' || c == '^' || c == '_' ||
                c == '`' || c == '{' || c == '|' || c == '}' || c == '~';
            if (!ok) return false;
        }
        return isFQDN(Value.fromString(domain), true, false);
    }
    return false;
}

pub fn isUrl(value: Value, requireProtocol: bool): bool {
    if (value.kind != .String || value.str_val.len == 0 || value.str_val.len > 2083) return false;
    let s = value.str_val;
    for (c of s) {
        if (c <= 0x20 || c == 0x7F) return false;
    }
    let rest = s;
    if (sep := std.mem.indexOf(u8, s, "://")) {
        let scheme = s[0..sep];
        if (!eqIgnoreCase(scheme, "http") && !eqIgnoreCase(scheme, "https") && !eqIgnoreCase(scheme, "ftp")) {
            return false;
        }
        rest = s[sep + 3 .. s.len];
    } else if (requireProtocol) {
        return false;
    }
    if (rest.len == 0) return false;
    let host_end = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
            host_end = i;
            break;
        }
    }
    let authority = rest[0..host_end];
    if (at := std.mem.indexOfScalar(u8, authority, '@')) {
        authority = authority[at + 1 .. authority.len];
    }
    if (authority.len == 0) return false;
    let host = authority;
    if (authority[0] == '[') {
        if (close := std.mem.indexOfScalar(u8, authority, ']')) {
            let ip6 = authority[1..close];
            if (!isIPv6Str(ip6)) return false;
            if (close + 1 < authority.len) {
                if (authority[close + 1] != ':') return false;
                return isPort(Value.fromString(authority[close + 2 .. authority.len]));
            }
            return true;
        }
        return false;
    }
    if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        host = authority[0..colon];
        let port_str = authority[colon + 1 .. authority.len];
        if (!isPort(Value.fromString(port_str))) return false;
    }
    if (strEq(host, "localhost") || isIPv4Str(host)) return true;
    return isFQDN(Value.fromString(host), true, true);
}

pub fn isDataURI(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (!startsWith(s, "data:")) return false;
    let comma = std.mem.indexOfScalar(u8, s, ',') ?? return false;
    let meta = s[5..comma];
    let payload = s[comma + 1 .. s.len];
    let is_b64 = false;
    if (meta.len > 0) {
        if (meta.len >= 7 && strEq(meta[meta.len - 7 .. meta.len], ";base64")) {
            is_b64 = true;
            meta = meta[0 .. meta.len - 7];
        }
        if (meta.len > 0) {
            let semi = std.mem.indexOfScalar(u8, meta, ';') ?? meta.len;
            let media = meta[0..semi];
            if (media.len > 0 && std.mem.indexOfScalar(u8, media, '/') == null) return false;
        }
    }
    if (is_b64) {
        return isBase64(Value.fromString(payload), false);
    }
    return true;
}

pub fn isMagnetURI(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (!startsWith(s, "magnet:?")) return false;
    return std.mem.indexOf(u8, s, "xt=urn:") != null;
}

fn isIPv4Str(s: string): bool {
    if (s.len < 7 || s.len > 15) return false;
    let parts: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= s.len) : (i += 1) {
        if (i == s.len || s[i] == '.') {
            let seg = s[start..i];
            if (seg.len == 0 || seg.len > 3) return false;
            if (seg.len > 1 && seg[0] == '0') return false;
            let n = parseUintRange(seg, 0, seg.len) ?? return false;
            if (n < 0 || n > 255) return false;
            parts += 1;
            start = i + 1;
        }
    }
    return parts == 4;
}

fn isIPv6Str(s: string): bool {
    if (s.len < 2 || s.len > 45) return false;
    let double_colon = false;
    let groups: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ':') {
            if (i + 1 < s.len && s[i + 1] == ':') {
                if (double_colon) return false;
                double_colon = true;
                i += 2;
                if (i == s.len) break;
                continue;
            }
            if (i == 0 || i + 1 == s.len) return false;
            i += 1;
        }
        let seg_start = i;
        while (i < s.len && s[i] != ':') : (i += 1) {}
        let seg = s[seg_start..i];
        if (seg.len == 0) return false;
        if (std.mem.indexOfScalar(u8, seg, '.') != null) {
            if (i != s.len || !isIPv4Str(seg)) return false;
            groups += 2;
        } else {
            if (seg.len > 4) return false;
            for (c of seg) {
                if (!isHexDigit(c)) return false;
            }
            groups += 1;
        }
    }
    if (double_colon) return groups < 8;
    return groups == 8;
}

pub fn isIP(value: Value, version: u8): bool {
    if (value.kind != .String) return false;
    if (version == 4) return isIPv4Str(value.str_val);
    if (version == 6) return isIPv6Str(value.str_val);
    return isIPv4Str(value.str_val) || isIPv6Str(value.str_val);
}

pub fn isPort(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0 || value.str_val.len > 5) return false;
    if (value.str_val.len > 1 && value.str_val[0] == '0') return false;
    let n = parseUintRange(value.str_val, 0, value.str_val.len) ?? return false;
    return n >= 0 && n <= 65535;
}

pub fn isMacAddress(value: Value, noSeparators: bool): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (noSeparators && (s.len == 12 || s.len == 16)) {
        for (c of s) {
            if (!isHexDigit(c)) return false;
        }
        return true;
    }
    if (s.len == 17 && (s[2] == ':' || s[2] == '-')) {
        let sep = s[2];
        let i: usize = 0;
        while (i < 17) : (i += 1) {
            if (i % 3 == 2) {
                if (s[i] != sep) return false;
            } else if (!isHexDigit(s[i])) {
                return false;
            }
        }
        return true;
    }
    if (s.len == 14 && s[4] == '.' && s[9] == '.') {
        let i: usize = 0;
        while (i < 14) : (i += 1) {
            if (i == 4 || i == 9) continue;
            if (!isHexDigit(s[i])) return false;
        }
        return true;
    }
    return false;
}

pub fn isUUID(value: Value, version: u8): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len != 36) return false;
    if (s[8] != '-' || s[13] != '-' || s[18] != '-' || s[23] != '-') return false;
    let i: usize = 0;
    while (i < 36) : (i += 1) {
        if (i == 8 || i == 13 || i == 18 || i == 23) continue;
        if (!isHexDigit(s[i])) return false;
    }
    if (version == 0) return true;
    if (strEq(s, "00000000-0000-0000-0000-000000000000")) return true;
    let vchar = s[14];
    if (version >= 1 && version <= 8) {
        if (vchar != @as(u8, '0' + version)) return false;
    }
    let var_c = s[19];
    return var_c == '8' || var_c == '9' || var_c == 'a' || var_c == 'b' || var_c == 'A' || var_c == 'B';
}

pub fn isMongoId(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 24) return false;
    for (c of value.str_val) {
        if (!isHexDigit(c)) return false;
    }
    return true;
}

pub fn isFirebasePushId(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 20) return false;
    for (c of value.str_val) {
        let ok = isAlnum(c) || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

pub fn isJSON(value: Value): bool {
    if (value.kind != .String) return false;
    let s = trim(value.str_val);
    if (s.len == 0) return false;
    let pos: usize = 0;
    if (!parseJsonValueAt(s, *pos, 0)) return false;
    skipJsonWs(s, *pos);
    return pos == s.len;
}

fn skipJsonWs(s: string, pos: *usize) {
    while (pos.* < s.len) {
        let c = s[pos.*];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            pos.* += 1;
        } else {
            break;
        }
    }
}

fn parseJsonStringAt(s: string, pos: *usize): bool {
    if (pos.* >= s.len || s[pos.*] != '"') return false;
    pos.* += 1;
    while (pos.* < s.len) {
        let c = s[pos.*];
        if (c == '"') {
            pos.* += 1;
            return true;
        }
        if (c < 0x20) return false;
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= s.len) return false;
            let esc = s[pos.*];
            if (esc == 'u') {
                if (pos.* + 4 >= s.len) return false;
                let k: usize = 1;
                while (k <= 4) : (k += 1) {
                    if (!isHexDigit(s[pos.* + k])) return false;
                }
                pos.* += 5;
            } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                pos.* += 1;
            } else {
                return false;
            }
        } else {
            pos.* += 1;
        }
    }
    return false;
}

fn parseJsonNumberAt(s: string, pos: *usize): bool {
    if (pos.* < s.len && s[pos.*] == '-') pos.* += 1;
    if (pos.* >= s.len) return false;
    if (s[pos.*] == '0') {
        pos.* += 1;
    } else if (s[pos.*] >= '1' && s[pos.*] <= '9') {
        while (pos.* < s.len && isDigit(s[pos.*])) : (pos.* += 1) {}
    } else {
        return false;
    }
    if (pos.* < s.len && s[pos.*] == '.') {
        pos.* += 1;
        if (pos.* >= s.len || !isDigit(s[pos.*])) return false;
        while (pos.* < s.len && isDigit(s[pos.*])) : (pos.* += 1) {}
    }
    if (pos.* < s.len && (s[pos.*] == 'e' || s[pos.*] == 'E')) {
        pos.* += 1;
        if (pos.* < s.len && (s[pos.*] == '+' || s[pos.*] == '-')) pos.* += 1;
        if (pos.* >= s.len || !isDigit(s[pos.*])) return false;
        while (pos.* < s.len && isDigit(s[pos.*])) : (pos.* += 1) {}
    }
    return true;
}

fn parseJsonValueAt(s: string, pos: *usize, depth: usize): bool {
    if (depth > 64) return false;
    skipJsonWs(s, pos);
    if (pos.* >= s.len) return false;
    let c = s[pos.*];
    if (c == '"') return parseJsonStringAt(s, pos);
    if (c == '-' || isDigit(c)) return parseJsonNumberAt(s, pos);
    if (c == 't' && pos.* + 4 <= s.len && strEq(s[pos.* .. pos.* + 4], "true")) {
        pos.* += 4;
        return true;
    }
    if (c == 'f' && pos.* + 5 <= s.len && strEq(s[pos.* .. pos.* + 5], "false")) {
        pos.* += 5;
        return true;
    }
    if (c == 'n' && pos.* + 4 <= s.len && strEq(s[pos.* .. pos.* + 4], "null")) {
        pos.* += 4;
        return true;
    }
    if (c == '[') {
        pos.* += 1;
        skipJsonWs(s, pos);
        if (pos.* < s.len && s[pos.*] == ']') {
            pos.* += 1;
            return true;
        }
        while (true) {
            if (!parseJsonValueAt(s, pos, depth + 1)) return false;
            skipJsonWs(s, pos);
            if (pos.* >= s.len) return false;
            if (s[pos.*] == ']') {
                pos.* += 1;
                return true;
            }
            if (s[pos.*] != ',') return false;
            pos.* += 1;
        }
    }
    if (c == '{') {
        pos.* += 1;
        skipJsonWs(s, pos);
        if (pos.* < s.len && s[pos.*] == '}') {
            pos.* += 1;
            return true;
        }
        while (true) {
            skipJsonWs(s, pos);
            if (!parseJsonStringAt(s, pos)) return false;
            skipJsonWs(s, pos);
            if (pos.* >= s.len || s[pos.*] != ':') return false;
            pos.* += 1;
            if (!parseJsonValueAt(s, pos, depth + 1)) return false;
            skipJsonWs(s, pos);
            if (pos.* >= s.len) return false;
            if (s[pos.*] == '}') {
                pos.* += 1;
                return true;
            }
            if (s[pos.*] != ',') return false;
            pos.* += 1;
        }
    }
    return false;
}

pub fn isJWT(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    let dot1 = std.mem.indexOfScalar(u8, s, '.') ?? return false;
    let rest1 = s[dot1 + 1 .. s.len];
    let dot2_rel = std.mem.indexOfScalar(u8, rest1, '.') ?? return false;
    let p1 = s[0..dot1];
    let p2 = rest1[0..dot2_rel];
    let p3 = rest1[dot2_rel + 1 .. rest1.len];
    if (std.mem.indexOfScalar(u8, p3, '.') != null) return false;
    if (p1.len == 0 || p2.len == 0) return false;
    if (!isBase64(Value.fromString(p1), true)) return false;
    if (!isBase64(Value.fromString(p2), true)) return false;
    if (p3.len > 0 && !isBase64(Value.fromString(p3), true)) return false;
    return true;
}

pub fn isMimeType(value: Value): bool {
    if (value.kind != .String || value.str_val.len < 3) return false;
    let s = value.str_val;
    let slash = std.mem.indexOfScalar(u8, s, '/') ?? return false;
    let main_t = s[0..slash];
    let sub_part = s[slash + 1 .. s.len];
    let semi = std.mem.indexOfScalar(u8, sub_part, ';') ?? sub_part.len;
    let sub_t = sub_part[0..semi];
    if (main_t.len == 0 || sub_t.len == 0) return false;
    let valid_main = eqIgnoreCase(main_t, "application") || eqIgnoreCase(main_t, "audio") ||
        eqIgnoreCase(main_t, "font") || eqIgnoreCase(main_t, "image") ||
        eqIgnoreCase(main_t, "message") || eqIgnoreCase(main_t, "model") ||
        eqIgnoreCase(main_t, "multipart") || eqIgnoreCase(main_t, "text") ||
        eqIgnoreCase(main_t, "video");
    if (!valid_main) return false;
    for (c of sub_t) {
        let ok = isAlnum(c) || c == '-' || c == '.' || c == '+' || c == '_';
        if (!ok) return false;
    }
    return true;
}

pub fn isSemVer(value: Value): bool {
    if (value.kind != .String) return false;
    const parsed = Semver.parseStrict(value.str_val) catch return false;
    * = parsed;
    return true;
}

pub fn isHash(value: Value, algorithm: string): bool {
    if (value.kind != .String) return false;
    let expected: usize = 0;
    if (strEq(algorithm, "crc32") || strEq(algorithm, "crc32b")) expected = 8;
    else if (strEq(algorithm, "md4") || strEq(algorithm, "md5") || strEq(algorithm, "ripemd128") || strEq(algorithm, "tiger128")) expected = 32;
    else if (strEq(algorithm, "sha1") || strEq(algorithm, "ripemd160") || strEq(algorithm, "tiger160")) expected = 40;
    else if (strEq(algorithm, "tiger192")) expected = 48;
    else if (strEq(algorithm, "sha256") || strEq(algorithm, "sha3-256")) expected = 64;
    else if (strEq(algorithm, "sha384") || strEq(algorithm, "sha3-384")) expected = 96;
    else if (strEq(algorithm, "sha512") || strEq(algorithm, "sha3-512")) expected = 128;
    else return false;
    if (value.str_val.len != expected) return false;
    for (c of value.str_val) {
        if (!isHexDigit(c)) return false;
    }
    return true;
}

pub fn isBtcAddress(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (startsWith(s, "bc1") || startsWith(s, "tb1")) {
        if (s.len < 14 || s.len > 74) return false;
        let i: usize = 3;
        while (i < s.len) : (i += 1) {
            let c = s[i];
            let ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z' && c != 'b' && c != 'i' && c != 'o');
            if (!ok) return false;
        }
        return true;
    }
    if (s.len < 26 || s.len > 35) return false;
    if (s[0] != '1' && s[0] != '3') return false;
    for (c of s) {
        let ok = (c >= '1' && c <= '9') || (c >= 'A' && c <= 'H') || (c >= 'J' && c <= 'N') ||
            (c >= 'P' && c <= 'Z') || (c >= 'a' && c <= 'k') || (c >= 'm' && c <= 'z');
        if (!ok) return false;
    }
    return true;
}

pub fn isEthereumAddress(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 42) return false;
    let s = value.str_val;
    if (s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) return false;
    let i: usize = 2;
    while (i < 42) : (i += 1) {
        if (!isHexDigit(s[i])) return false;
    }
    return true;
}

pub fn isISO8601(value: Value, strict: bool): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len < 10) return false;
    if (s[4] != '-' || s[7] != '-') return false;
    let year = parseUintRange(s, 0, 4) ?? return false;
    let month = parseUintRange(s, 5, 7) ?? return false;
    let day = parseUintRange(s, 8, 10) ?? return false;
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    if (strict && day > daysInMonth(year, month)) return false;
    if (s.len == 10) return true;
    if (s[10] != 'T' && s[10] != 't' && s[10] != ' ') return false;
    if (s.len < 16 || s[13] != ':') return false;
    let hr = parseUintRange(s, 11, 13) ?? return false;
    let min = parseUintRange(s, 14, 16) ?? return false;
    if (hr > 23 || min > 59) return false;
    let pos: usize = 16;
    if (pos < s.len && s[pos] == ':') {
        if (pos + 3 > s.len) return false;
        let sec = parseUintRange(s, pos + 1, pos + 3) ?? return false;
        if (sec > 60) return false;
        pos += 3;
        if (pos < s.len && s[pos] == '.') {
            pos += 1;
            let fstart = pos;
            while (pos < s.len && isDigit(s[pos])) : (pos += 1) {}
            if (pos == fstart) return false;
        }
    }
    if (pos == s.len) return true;
    if (s[pos] == 'Z' || s[pos] == 'z') return pos + 1 == s.len;
    if (s[pos] == '+' || s[pos] == '-') {
        if (pos + 6 == s.len && s[pos + 3] == ':') {
            let tzh = parseUintRange(s, pos + 1, pos + 3) ?? return false;
            let tzm = parseUintRange(s, pos + 4, pos + 6) ?? return false;
            return tzh <= 23 && tzm <= 59;
        }
        if (pos + 5 == s.len) {
            let tzh = parseUintRange(s, pos + 1, pos + 3) ?? return false;
            let tzm = parseUintRange(s, pos + 3, pos + 5) ?? return false;
            return tzh <= 23 && tzm <= 59;
        }
    }
    return false;
}

pub fn isDateString(value: Value, strict: bool): bool {
    return isISO8601(value, strict);
}

pub fn isRFC3339(value: Value): bool {
    if (value.kind != .String || value.str_val.len < 20) return false;
    let s = value.str_val;
    let has_tz = s[s.len - 1] == 'Z' || s[s.len - 1] == 'z' ||
        (s.len >= 6 && (s[s.len - 6] == '+' || s[s.len - 6] == '-') && s[s.len - 3] == ':');
    if (!has_tz) return false;
    return isISO8601(value, true);
}

pub fn isMilitaryTime(value: Value): bool {
    if (value.kind != .String || value.str_val.len != 5) return false;
    let s = value.str_val;
    if (s[2] != ':') return false;
    let hr = parseUintRange(s, 0, 2) ?? return false;
    let min = parseUintRange(s, 3, 5) ?? return false;
    return hr <= 23 && min <= 59;
}

pub fn isTimeZone(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    if (strEq(s, "UTC") || strEq(s, "GMT") || strEq(s, "EST") || strEq(s, "PST") || strEq(s, "CST") || strEq(s, "MST")) {
        return true;
    }
    let slash = std.mem.indexOfScalar(u8, s, '/') ?? return false;
    let region = s[0..slash];
    let city = s[slash + 1 .. s.len];
    if (city.len == 0) return false;
    let valid_region = strEq(region, "Africa") || strEq(region, "America") || strEq(region, "Antarctica") ||
        strEq(region, "Arctic") || strEq(region, "Asia") || strEq(region, "Atlantic") ||
        strEq(region, "Australia") || strEq(region, "Europe") || strEq(region, "Indian") ||
        strEq(region, "Pacific") || strEq(region, "Etc");
    if (!valid_region) return false;
    for (c of city) {
        let ok = isAlnum(c) || c == '_' || c == '-' || c == '/' || c == '+';
        if (!ok) return false;
    }
    return true;
}

pub struct StrongPasswordOptions {
    minLength: usize = 8,
    minLowercase: usize = 1,
    minUppercase: usize = 1,
    minNumbers: usize = 1,
    minSymbols: usize = 1,
}

pub fn isStrongPassword(value: Value, opts: StrongPasswordOptions): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len < opts.minLength) return false;
    let lower: usize = 0;
    let upper: usize = 0;
    let nums: usize = 0;
    let syms: usize = 0;
    for (c of s) {
        if (c >= 'a' && c <= 'z') lower += 1;
        else if (c >= 'A' && c <= 'Z') upper += 1;
        else if (isDigit(c)) nums += 1;
        else syms += 1;
    }
    return lower >= opts.minLowercase &&
        upper >= opts.minUppercase &&
        nums >= opts.minNumbers &&
        syms >= opts.minSymbols;
}

// ===========================================================================
// Decorator Registrars (String Part 2)
// ===========================================================================

fn isEmailVal(v: Value, args: ValidationArguments): bool { * = args; return isEmail(v); }
pub fn IsEmail(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_EMAIL, isEmailVal, "$property must be an email", [], opts); }
fn isFqdnVal(v: Value, args: ValidationArguments): bool { * = args; return isFQDN(v, true, false); }
pub fn IsFQDN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_FQDN, isFqdnVal, "$property must be a valid domain name", [], opts); }
fn isUrlVal(v: Value, args: ValidationArguments): bool { return isUrl(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsUrl(allocator: std.mem.Allocator, target: string, property: string, requireProtocol: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(requireProtocol); try registerRule(allocator, target, property, IS_URL, isUrlVal, "$property must be a URL address", cs, opts); }
fn isDataUriVal(v: Value, args: ValidationArguments): bool { * = args; return isDataURI(v); }
pub fn IsDataURI(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_DATA_URI, isDataUriVal, "$property must be a data uri format", [], opts); }
fn isMagnetVal(v: Value, args: ValidationArguments): bool { * = args; return isMagnetURI(v); }
pub fn IsMagnetURI(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_MAGNET_URI, isMagnetVal, "$property must be a magnet uri format", [], opts); }
fn isIpVal(v: Value, args: ValidationArguments): bool { return isIP(v, if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0); }
pub fn IsIP(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(version)); try registerRule(allocator, target, property, IS_IP, isIpVal, "$property must be an ip address", cs, opts); }
fn isPortVal(v: Value, args: ValidationArguments): bool { * = args; return isPort(v); }
pub fn IsPort(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_PORT, isPortVal, "$property must be a port", [], opts); }
fn isMacVal(v: Value, args: ValidationArguments): bool { return isMacAddress(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsMacAddress(allocator: std.mem.Allocator, target: string, property: string, noSeparators: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(noSeparators); try registerRule(allocator, target, property, IS_MAC_ADDRESS, isMacVal, "$property must be a MAC Address", cs, opts); }
fn isUuidVal(v: Value, args: ValidationArguments): bool { return isUUID(v, if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0); }
pub fn IsUUID(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(version)); try registerRule(allocator, target, property, IS_UUID, isUuidVal, "$property must be a UUID", cs, opts); }
fn isMongoVal(v: Value, args: ValidationArguments): bool { * = args; return isMongoId(v); }
pub fn IsMongoId(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_MONGO_ID, isMongoVal, "$property must be a mongodb id", [], opts); }
fn isFbVal(v: Value, args: ValidationArguments): bool { * = args; return isFirebasePushId(v); }
pub fn IsFirebasePushId(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_FIREBASE_PUSH_ID, isFbVal, "$property must be a Firebase Push Id", [], opts); }
fn isJsonVal(v: Value, args: ValidationArguments): bool { * = args; return isJSON(v); }
pub fn IsJSON(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_JSON, isJsonVal, "$property must be a json string", [], opts); }
fn isJwtVal(v: Value, args: ValidationArguments): bool { * = args; return isJWT(v); }
pub fn IsJWT(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_JWT, isJwtVal, "$property must be a jwt string", [], opts); }
fn isMimeVal(v: Value, args: ValidationArguments): bool { * = args; return isMimeType(v); }
pub fn IsMimeType(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_MIME_TYPE, isMimeVal, "$property must be MIME type format", [], opts); }
fn isSemVerVal(v: Value, args: ValidationArguments): bool { * = args; return isSemVer(v); }
pub fn IsSemVer(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_SEMVER, isSemVerVal, "$property must be a Semantic Versioning Specification", [], opts); }
fn isHashVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isString() && isHash(v, args.constraints[0].str_val); }
pub fn IsHash(allocator: std.mem.Allocator, target: string, property: string, algorithm: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(algorithm); try registerRule(allocator, target, property, IS_HASH, isHashVal, "$property must be a hash of type $constraint1", cs, opts); }
fn isBtcVal(v: Value, args: ValidationArguments): bool { * = args; return isBtcAddress(v); }
pub fn IsBtcAddress(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_BTC_ADDRESS, isBtcVal, "$property must be a BTC address", [], opts); }
fn isEthVal(v: Value, args: ValidationArguments): bool { * = args; return isEthereumAddress(v); }
pub fn IsEthereumAddress(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ETHEREUM_ADDRESS, isEthVal, "$property must be an Ethereum address", [], opts); }
fn isIso8601Val(v: Value, args: ValidationArguments): bool { return isISO8601(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsISO8601(allocator: std.mem.Allocator, target: string, property: string, strict: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(strict); try registerRule(allocator, target, property, IS_ISO8601, isIso8601Val, "$property must be a valid ISO 8601 date string", cs, opts); }
pub fn IsDateString(allocator: std.mem.Allocator, target: string, property: string, strict: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(strict); try registerRule(allocator, target, property, IS_DATE_STRING, isIso8601Val, "$property must be a valid ISO 8601 date string", cs, opts); }
fn isRfc3339Val(v: Value, args: ValidationArguments): bool { * = args; return isRFC3339(v); }
pub fn IsRFC3339(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_RFC3339, isRfc3339Val, "$property must be RFC 3339 date", [], opts); }
fn isMilVal(v: Value, args: ValidationArguments): bool { * = args; return isMilitaryTime(v); }
pub fn IsMilitaryTime(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_MILITARY_TIME, isMilVal, "$property must be a valid representation of military time in the format HH:MM", [], opts); }
fn isTzVal(v: Value, args: ValidationArguments): bool { * = args; return isTimeZone(v); }
pub fn IsTimeZone(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_TIMEZONE, isTzVal, "$property must be a valid IANA time-zone", [], opts); }

fn isStrongPwdVal(v: Value, args: ValidationArguments): bool {
    let o = StrongPasswordOptions{
        minLength: if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 8,
        minLowercase: if (args.constraints.len > 1 && args.constraints[1].isNumber()) @intFromFloat(args.constraints[1].num_val) else 1,
        minUppercase: if (args.constraints.len > 2 && args.constraints[2].isNumber()) @intFromFloat(args.constraints[2].num_val) else 1,
        minNumbers: if (args.constraints.len > 3 && args.constraints[3].isNumber()) @intFromFloat(args.constraints[3].num_val) else 1,
        minSymbols: if (args.constraints.len > 4 && args.constraints[4].isNumber()) @intFromFloat(args.constraints[4].num_val) else 1,
    };
    return isStrongPassword(v, o);
}
pub fn IsStrongPassword(allocator: std.mem.Allocator, target: string, property: string, pwdOpts: StrongPasswordOptions, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 5) };
    cs[0] = Value.fromInt(@intCast(pwdOpts.minLength));
    cs[1] = Value.fromInt(@intCast(pwdOpts.minLowercase));
    cs[2] = Value.fromInt(@intCast(pwdOpts.minUppercase));
    cs[3] = Value.fromInt(@intCast(pwdOpts.minNumbers));
    cs[4] = Value.fromInt(@intCast(pwdOpts.minSymbols));
    try registerRule(allocator, target, property, IS_STRONG_PASSWORD, isStrongPwdVal, "$property is not strong enough", cs, opts);
}
