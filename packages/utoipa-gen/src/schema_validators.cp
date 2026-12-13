// packages/utoipa-gen/src/schema_validators.cp — JSON Schema Draft 2020-12 & OpenAPI KnownFormat validators
// Validates examples, defaults, UUIDs, ULIDs, RFC 3339 dates/times, IPv4/IPv6, URIs, emails, and hostnames

import { Vec } from "cap:collections";
import { isAsciiDigit, isAsciiLower, isAsciiUpper, strStartsWith } from "./text_buf.cp";
import { KnownFormat } from "./schema_type.cp";
import { ValidationConstraints } from "./features_validation.cp";

pub fn isHexChar(b: u8): bool {
    return isAsciiDigit(b) || (b >= 97 && b <= 102) || (b >= 65 && b <= 70);
}

pub fn isCrockfordBase32(b: u8): bool {
    if (isAsciiDigit(b)) { return true; }
    let u = b;
    if (isAsciiLower(u)) { u = u - 32; }
    if (u >= 65 && u <= 90) {
        // Excludes I, L, O, U
        return u != 73 && u != 76 && u != 79 && u != 85;
    }
    return false;
}

/// Validates RFC 4122 UUID (`8-4-4-4-12` hex digits).
pub fn isValidUuid(s: string): bool {
    if (s.len != 36) { return false; }
    let i: usize = 0;
    while (i < 36) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != 45) { return false; }
        } else {
            if (!isHexChar(s[i])) { return false; }
        }
        i += 1;
    }
    return true;
}

/// Validates ULID (26 Crockford Base32 characters).
pub fn isValidUlid(s: string): bool {
    if (s.len != 26) { return false; }
    let i: usize = 0;
    while (i < 26) {
        if (!isCrockfordBase32(s[i])) { return false; }
        i += 1;
    }
    return true;
}

/// Validates RFC 3339 full-date (`YYYY-MM-DD`).
pub fn isValidDate(s: string): bool {
    if (s.len != 10) { return false; }
    if (s[4] != 45 || s[7] != 45) { return false; }
    if (!isAsciiDigit(s[0]) || !isAsciiDigit(s[1]) || !isAsciiDigit(s[2]) || !isAsciiDigit(s[3])) { return false; }
    if (!isAsciiDigit(s[5]) || !isAsciiDigit(s[6]) || !isAsciiDigit(s[8]) || !isAsciiDigit(s[9])) { return false; }
    let month: u32 = ((s[5] - 48) as u32) * 10 + ((s[6] - 48) as u32);
    let day: u32 = ((s[8] - 48) as u32) * 10 + ((s[9] - 48) as u32);
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

/// Validates RFC 3339 full-time (`HH:MM:SS` with optional fractional seconds and timezone).
pub fn isValidTime(s: string): bool {
    if (s.len < 8) { return false; }
    if (s[2] != 58 || s[5] != 58) { return false; }
    if (!isAsciiDigit(s[0]) || !isAsciiDigit(s[1]) || !isAsciiDigit(s[3]) || !isAsciiDigit(s[4]) || !isAsciiDigit(s[6]) || !isAsciiDigit(s[7])) {
        return false;
    }
    let hour: u32 = ((s[0] - 48) as u32) * 10 + ((s[1] - 48) as u32);
    let minute: u32 = ((s[3] - 48) as u32) * 10 + ((s[4] - 48) as u32);
    let second: u32 = ((s[6] - 48) as u32) * 10 + ((s[7] - 48) as u32);
    return hour <= 23 && minute <= 59 && second <= 60;
}

/// Validates RFC 3339 date-time (`YYYY-MM-DDTHH:MM:SS...`).
pub fn isValidDateTime(s: string): bool {
    if (s.len < 19) { return false; }
    if (s[10] != 84 && s[10] != 116 && s[10] != 32) { return false; }
    return isValidDate(s[0..10]) && isValidTime(s[11..s.len]);
}

/// Validates dotted-quad IPv4 address (`0.0.0.0`..`255.255.255.255`).
pub fn isValidIpv4(s: string): bool {
    let octets: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let digits: usize = 0;
        let val: u32 = 0;
        while (i < s.len && isAsciiDigit(s[i])) {
            val = val * 10 + ((s[i] - 48) as u32);
            digits += 1;
            i += 1;
        }
        if (digits == 0 || digits > 3 || val > 255) { return false; }
        octets += 1;
        if (i < s.len) {
            if (s[i] != 46) { return false; }
            i += 1;
            if (i == s.len) { return false; }
        }
    }
    return octets == 4;
}

/// Validates an IPv6 address (contains at least two `:` and valid hex/colon/dot characters).
pub fn isValidIpv6(s: string): bool {
    if (s.len < 2) { return false; }
    let colons: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == 58) {
            colons += 1;
        } else if (!isHexChar(c) && c != 46) {
            return false;
        }
        i += 1;
    }
    return colons >= 2 && colons <= 7;
}

/// Validates a basic RFC 5322 email address (`local@domain.tld`).
pub fn isValidEmail(s: string): bool {
    let at_pos: usize? = null;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 64) {
            if (at_pos != null) { return false; }
            at_pos = i;
        } else if (s[i] == 32) {
            return false;
        }
        i += 1;
    }
    if (at := at_pos) {
        if (at == 0 || at + 2 >= s.len) { return false; }
        let domain = s[at + 1..s.len];
        let has_dot = false;
        let j: usize = 0;
        while (j < domain.len) {
            if (domain[j] == 46 && j > 0 && j + 1 < domain.len) {
                has_dot = true;
            }
            j += 1;
        }
        return has_dot;
    }
    return false;
}

/// Validates an RFC 3986 URI (`scheme:...`).
pub fn isValidUri(s: string): bool {
    let colon: usize? = null;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 58) {
            colon = i;
            break;
        }
        if (s[i] == 32) { return false; }
        i += 1;
    }
    if (c := colon) {
        return c >= 1 && c + 1 < s.len;
    }
    return false;
}

/// Validates an RFC 1123 hostname.
pub fn isValidHostname(s: string): bool {
    if (s.len == 0 || s.len > 253) { return false; }
    let label_len: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == 46) {
            if (label_len == 0 || label_len > 63) { return false; }
            label_len = 0;
        } else if (isAsciiLower(c) || isAsciiUpper(c) || isAsciiDigit(c) || c == 45) {
            if (label_len == 0 && c == 45) { return false; }
            label_len += 1;
        } else {
            return false;
        }
        i += 1;
    }
    return label_len > 0 && label_len <= 63 && s[s.len - 1] != 45;
}

/// Validates an RFC 6901 JSON Pointer (`""` or starts with `'/'`).
pub fn isValidJsonPointer(s: string): bool {
    return s.len == 0 || s[0] == 47;
}

/// Validates a string value against an OpenAPI `KnownFormat`.
pub fn validateStringFormat(val: string, fmt: KnownFormat): bool {
    match (fmt) {
        KnownFormat.Uuid => return isValidUuid(val),
        KnownFormat.Ulid => return isValidUlid(val),
        KnownFormat.Date => return isValidDate(val),
        KnownFormat.Time => return isValidTime(val),
        KnownFormat.DateTime => return isValidDateTime(val),
        KnownFormat.Ipv4 => return isValidIpv4(val),
        KnownFormat.Ipv6 => return isValidIpv6(val),
        KnownFormat.Email => return isValidEmail(val),
        KnownFormat.IdnEmail => return isValidEmail(val),
        KnownFormat.Uri => return isValidUri(val),
        KnownFormat.Iri => return isValidUri(val),
        KnownFormat.Hostname => return isValidHostname(val),
        KnownFormat.IdnHostname => return isValidHostname(val),
        KnownFormat.JsonPointer => return isValidJsonPointer(val),
        KnownFormat.Duration => return strStartsWith(val, "P"),
        _ => return true,
    }
}

/// Validates a string value against `ValidationConstraints` (`minLength`, `maxLength`).
pub fn validateStringConstraints(val: string, vc: ValidationConstraints): bool {
    if (mn := vc.min_length) {
        if (val.len < mn) { return false; }
    }
    if (mx := vc.max_length) {
        if (val.len > mx) { return false; }
    }
    return true;
}

/// Validates an integer value against `ValidationConstraints` (`minimum`, `maximum`, `exclusive*`, `multipleOf`).
pub fn validateIntConstraints(val: i64, vc: ValidationConstraints): bool {
    if (mn := vc.minimum) {
        if (val < mn) { return false; }
    }
    if (mx := vc.maximum) {
        if (val > mx) { return false; }
    }
    if (emn := vc.exclusive_minimum) {
        if (val <= emn) { return false; }
    }
    if (emx := vc.exclusive_maximum) {
        if (val >= emx) { return false; }
    }
    if (mo := vc.multiple_of) {
        if (mo > 0 && (val % mo) != 0) { return false; }
    }
    return true;
}
