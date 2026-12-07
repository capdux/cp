// Source: crates.io/fast_chemail@0.9.6 (https://gitlab.com/fast_chemail/fast_chemail-rs, MPL-2.0) | Upstream LOC: 294 -> CP LOC: 257 (87.4%)
// Package fast-chemail validates email addresses per RFC 5321 / RFC 5322 / RFC 3696 / RFC 1034.
// Reuses `ascii-utils` and CP's native `cap:ascii` standard library.

import { findByte } from "cap:ascii";
import { Check, checkAsciiPrintable } from "ascii-utils";

export * from "./errors.cp";
import { ParseError } from "./errors.cp";

// https://tools.ietf.org/html/rfc5321#section-4.5.3.1
// The maximum total length of a user name or other local-part is 64 octets.
// The maximum total length of a domain name or number is 255 octets.
pub const MAX_LOCAL_PART: usize = 64;
pub const MAX_DOMAIN_PART: usize = 255;
pub const MAX_LABEL: usize = 63;

/// Returns true if `b` is an RFC 5322 section 3.2.3 atom special character allowed in local-part.
fn isLocalAtomSpecial(b: u8): bool {
    return switch (b) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '/', '=', '?', '^', '_', '`', '{', '|', '}', '~' => true,
        else => false,
    };
}

/// Returns true if `b` is an ASCII letter or digit (`let-dig` per RFC 1034 section 3.5).
fn isLetDig(b: u8): bool {
    return Check.isLetter(b) || Check.isDigit(b);
}

/// Checks whether `address` is a valid email address.
pub fn isValidEmail(address: []const u8): bool {
    return parseEmail(address) == null;
}

/// Alias matching upstream snake_case naming.
pub fn is_valid_email(address: []const u8): bool {
    return isValidEmail(address);
}

/// Validates an email address and returns `null` if valid, or a detailed `ParseError`.
pub fn parseEmail(address: []const u8): ParseError? {
    if (address.len > 0 && address[0] == '@') {
        return ParseError.NoLocalPart;
    }
    if (address.len > 0 && address[address.len - 1] == '@') {
        return ParseError.NoDomainPart;
    }

    // RFC 5321 section 4.1.2: reject non-ASCII bytes and ASCII control characters.
    const ascii_err = checkAsciiPrintable(address);
    if (ascii_err != null) {
        return ParseError.Ascii(ascii_err.?);
    }

    // Locate the single '@' separating local-part and domain-part.
    const at_pos = findByte(address, '@', 0);
    if (at_pos == null) {
        return ParseError.NoSignAt;
    }
    const at_idx = at_pos.?;
    if (findByte(address, '@', at_idx + 1) != null) {
        return ParseError.TooAt;
    }

    const local = address[0..at_idx];
    const domain = address[at_idx + 1 .. address.len];

    // == Local part (RFC 3696 section 3 & RFC 5322 section 3.2.3)
    if (local.len > MAX_LOCAL_PART) {
        return ParseError.LocalTooLong;
    }
    if (local.len > 0 && local[0] == '.') {
        return ParseError.LocalStartPeriod;
    }
    if (local.len > 0 && local[local.len - 1] == '.') {
        return ParseError.LocalEndPeriod;
    }

    let last_period: bool = false;
    for (i of 0..local.len) {
        const ch = local[i];
        if (isLetDig(ch) || isLocalAtomSpecial(ch)) {
            if (last_period) {
                last_period = false;
            }
            continue;
        }
        if (ch == '.') {
            if (last_period) {
                return ParseError.ConsecutivePeriod;
            }
            last_period = true;
            continue;
        }
        return ParseError.WrongCharLocal(ch);
    }

    // == Domain part (RFC 5321 section 4.1.2, RFC 1034 section 3.5, RFC 3696 section 2)
    if (domain.len > MAX_DOMAIN_PART) {
        return ParseError.DomainTooLong;
    }
    if (domain.len > 0 && domain[0] == '.') {
        return ParseError.DomainStartPeriod;
    }
    if (domain.len > 0 && domain[domain.len - 1] == '.') {
        return ParseError.DomainEndPeriod;
    }

    // Domain must contain at least one period separating labels.
    if (findByte(domain, '.', 0) == null) {
        return ParseError.NoPeriodDomain;
    }

    // Validate each dot-separated label:
    // label = let-dig [ [ ldh-str ] let-dig ], max 63 characters.
    let start: usize = 0;
    while (start <= domain.len) {
        const dot_opt = findByte(domain, '.', start);
        const end = if (dot_opt != null) dot_opt.? else domain.len;
        const label = domain[start..end];

        if (label.len == 0) {
            return ParseError.ConsecutivePeriod;
        }
        if (label.len > MAX_LABEL) {
            return ParseError.LabelTooLong;
        }

        for (j of 0..label.len) {
            const ch = label[j];
            if (!isLetDig(ch) && ch != '-') {
                return ParseError.WrongCharDomain(ch);
            }
        }

        const first_char = label[0];
        if (!isLetDig(first_char)) {
            return ParseError.WrongStartLabel(first_char);
        }
        const last_char = label[label.len - 1];
        if (!isLetDig(last_char)) {
            return ParseError.WrongEndLabel(last_char);
        }

        if (dot_opt == null) {
            break;
        }
        start = end + 1;
    }

    return null;
}

/// Alias matching upstream snake_case naming.
pub fn parse_email(address: []const u8): ParseError? {
    return parseEmail(address);
}
