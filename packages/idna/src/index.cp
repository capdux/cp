// Source: crates.io/idna (https://github.com/servo/rust-url)
// packages/@cap/idna-uts46/src/index.cp
// Zero-allocation UTS #46 Internationalized Domain Names (IDNA) in pure CP.
// 1:1 Rust `idna-1.1.0` crate parity (UTS #46, WHATWG URL Standard, RFC 3492 Punycode)
// while preserving 100% backward compatibility with existing `@cap/idna` exports.

import { normalizeNfc } from "../../icu_normalizer/src/index.cp";
import { encodeLabel, decodeLabel, isAsciiOnly } from "../../punycode/src/index.cp";
import { toLowerByte, isAlnum } from "cap:ascii";
import {
    AsciiDenyList,
    Hyphens,
    DnsLength,
    ProcessOutcome,
    Uts46,
} from "./uts46.cp";

export {
    BASE,
    T_MIN,
    T_MAX,
    SKEW,
    DAMP,
    INITIAL_BIAS,
    INITIAL_N,
    MAX_CODE_POINT,
    DECODER_MAX_INSERTIONS,
    adapt,
    checkedAddU32,
    checkedMulU32,
    isValidUnicodeScalar,
    encodeUtf8Char,
    Utf8DecodeStep,
    decodeUtf8Next,
    PunycodeCaller,
    InternalCaller,
    ExternalCaller,
    PunycodeCodeUnit,
    ByteCodeUnit,
    CharCodeUnit,
    PunycodeEncodeError,
    PunycodeDecodeError,
    PunycodeInsertion,
    Decoder,
    value_to_digit,
    encode_into_slice,
    decode_to_string,
    decode,
    encode_str,
    encode,
} from "./punycode.cp";

export {
    BidiClass,
    BidiClassMask,
    bidiClassToMask,
    bidiClassIsLtr,
    bidiClassIsNonspacingMark,
    bidiClassIsEuropeanNumber,
    bidiClassIsArabicNumber,
    RTL_MASK,
    FIRST_BC_MASK,
    MIDDLE_RTL_MASK,
    LAST_RTL_MASK,
    MIDDLE_LTR_MASK,
    LAST_LTR_MASK,
    JoiningType,
    JoiningTypeMask,
    joiningTypeToMask,
    joiningTypeIsTransparent,
    LEFT_OR_DUAL_JOINING_MASK,
    RIGHT_OR_DUAL_JOINING_MASK,
    UnicodeIdnaData,
    IdnaAdapter,
} from "./adapter.cp";

export {
    PUNYCODE_DECODE_MAX_INPUT_LENGTH,
    PUNYCODE_ENCODE_MAX_INPUT_LENGTH,
    UTS46_DOMAIN_BUF_CAP,
    UTS46_MAX_LABELS,
    AsciiBitSet,
    upperCaseMask,
    glyphlessMask,
    dotMask,
    ldhMask,
    PUNYCODE_PREFIX,
    PUNYCODE_PREFIX_MASK,
    hasPunycodePrefix,
    inInclusiveRange8,
    inInclusiveRangeChar,
    isPassthroughAsciiLabel,
    AsciiSplitResult,
    splitAsciiFastPathPrefix,
    applyAsciiDenyListToLowerCasedUnicode,
    applyAsciiDenyListToPotentiallyUpperCaseAscii,
    isAsciiChars,
    PunycodeClassification,
    classifyForPunycode,
    AsciiDenyList,
    ASCII_DENY_LIST_EMPTY_LO,
    ASCII_DENY_LIST_EMPTY_HI,
    Hyphens,
    DnsLength,
    ErrorPolicy,
    ProcessingSuccess,
    ProcessingError,
    ProcessOutcome,
    Uts46Sink,
    SliceSink,
    OutputUnicodeDecision,
    AlwaysPunycodePolicy,
    AlwaysUnicodePolicy,
    verify_dns_length,
    check_hyphens,
    Uts46,
} from "./uts46.cp";

export {
    DefaultValue,
    map_transitional,
    Config,
    Idna,
} from "./deprecated.cp";

/// Status code: IDNA operation succeeded.
pub const IDNA_OK: i64 = 0;
/// Error code: input domain string is empty.
pub const IDNA_ERR_EMPTY: i64 = -1;
/// Error code: an empty label was encountered.
pub const IDNA_ERR_EMPTY_LABEL: i64 = -2;
/// Error code: a label exceeds `IDNA_MAX_LABEL_LEN` (63 bytes).
pub const IDNA_ERR_LABEL_TOO_LONG: i64 = -3;
/// Error code: total domain exceeds `IDNA_MAX_DOMAIN_LEN` (253 bytes).
pub const IDNA_ERR_DOMAIN_TOO_LONG: i64 = -4;
/// Error code: invalid hyphen placement (leading, trailing, or positions 3-4).
pub const IDNA_ERR_INVALID_HYPHEN: i64 = -5;
/// Error code: disallowed character in domain label.
pub const IDNA_ERR_INVALID_CHAR: i64 = -6;
/// Error code: malformed or invalid `xn--` Punycode label.
pub const IDNA_ERR_INVALID_PUNYCODE: i64 = -7;
/// Error code: caller-provided output buffer is too small.
pub const IDNA_ERR_BUFFER_TOO_SMALL: i64 = -8;

/// Maximum DNS label length in octets (RFC 1035).
pub const IDNA_MAX_LABEL_LEN: usize = 63;
/// Maximum DNS domain name length in octets excluding trailing root dot (RFC 1035).
pub const IDNA_MAX_DOMAIN_LEN: usize = 253;

/// Type indicating that there were errors during UTS #46 processing (`idna::Errors` parity).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct Errors {
    /// Internal error marker flag.
    pub code: i64 = IDNA_ERR_INVALID_CHAR,

    /// Creates a default `Errors` marker.
    pub static fn new(): Errors {
        return Errors{ code: IDNA_ERR_INVALID_CHAR };
    }

    /// Creates an `Errors` value carrying a specific `IDNA_ERR_*` code.
    pub static fn fromCode(code: i64): Errors {
        return Errors{ code: code };
    }
}

/// Trait for formatting error descriptions (`core::fmt::Display` parity).
pub trait ErrorDisplay {
    /// Returns a human-readable diagnostic description of the error.
    pub fn description(): []const u8;
}

@cfg(FEATURE_STD)
impl ErrorDisplay for Errors {
    pub fn description(): []const u8 {
        return "IDNA UTS #46 processing error";
    }
}

@cfg(!FEATURE_STD)
impl ErrorDisplay for Errors {
    pub fn description(): []const u8 {
        return "IDNA UTS #46 processing error";
    }
}

/// The WHATWG URL Standard domain-to-ASCII algorithm (`idna::domain_to_ascii_cow` parity).
///
/// Most applications should pass `AsciiDenyList.url()` as `ascii_deny_list` so that
/// forbidden domain code points are also rejected.
pub fn domain_to_ascii_cow(
    domain: []const u8,
    ascii_deny_list: AsciiDenyList,
    out: []u8,
): usize? {
    const uts = Uts46.new();
    return uts.to_ascii(domain, ascii_deny_list, Hyphens.Allow, DnsLength.Ignore, out);
}

/// The WHATWG URL Standard domain-to-ASCII algorithm accepting owned/borrowed bytes
/// (`idna::domain_to_ascii_from_cow` parity).
pub fn domain_to_ascii_from_cow(
    domain: []const u8,
    ascii_deny_list: AsciiDenyList,
    out: []u8,
): usize? {
    return domain_to_ascii_cow(domain, ascii_deny_list, out);
}

/// The WHATWG URL Standard domain-to-ASCII algorithm with no ASCII deny list
/// (`UseSTD3ASCIIRules=false`, `idna::domain_to_ascii` parity).
pub fn domain_to_ascii(domain: []const u8, out: []u8): usize? {
    return domain_to_ascii_cow(domain, AsciiDenyList.empty(), out);
}

/// The WHATWG URL Standard domain-to-ASCII algorithm with `beStrict=true`
/// (`AsciiDenyList.std3()`, `Hyphens.Check`, `DnsLength.Verify`, `idna::domain_to_ascii_strict` parity).
pub fn domain_to_ascii_strict(domain: []const u8, out: []u8): usize? {
    const uts = Uts46.new();
    return uts.to_ascii(domain, AsciiDenyList.std3(), Hyphens.Check, DnsLength.Verify, out);
}

/// The WHATWG URL Standard domain-to-Unicode algorithm with no ASCII deny list
/// (`idna::domain_to_unicode` parity).
pub fn domain_to_unicode(
    domain: []const u8,
    out: []u8,
    written_len: *usize,
): ProcessOutcome {
    const uts = Uts46.new();
    return uts.to_unicode(domain, AsciiDenyList.empty(), Hyphens.Allow, out, written_len);
}

fn idnaIsLdhLower(ch: u8): bool {
    return (ch >= ('a' as u8) && ch <= ('z' as u8))
        || (ch >= ('0' as u8) && ch <= ('9' as u8))
        || ch == ('-' as u8);
}

fn idnaIsLdhAnyCase(ch: u8): bool {
    return isAlnum(ch) || ch == ('-' as u8);
}

/// Returns true if `label` starts with the RFC 3492 ACE prefix `"xn--"` (case-insensitive).
pub fn isPunycodeLabel(label: string): bool {
    if (label.len < 4) {
        return false;
    }
    return toLowerByte(label[0]) == ('x' as u8)
        && toLowerByte(label[1]) == ('n' as u8)
        && label[2] == ('-' as u8)
        && label[3] == ('-' as u8);
}

/// Maps UTS #46 Unicode label separators (`U+3002` `。`, `U+FF0E` `．`, `U+FF61` `｡`)
/// to ASCII `.` and lowercases ASCII letters into `out`.
/// Returns mapped byte count, or `IDNA_ERR_BUFFER_TOO_SMALL` if `out` is too small.
fn idnaMapDomain(domain: string, out: []u8): i64 {
    let pos: usize = 0;
    let out_pos: usize = 0;
    while (pos < domain.len) {
        if (out_pos >= out.len) {
            return IDNA_ERR_BUFFER_TOO_SMALL;
        }
        const b0 = domain[pos];
        // Check 3-byte UTF-8 Unicode full stops:
        // U+3002: E3 80 82, U+FF0E: EF BC 8E, U+FF61: EF BD A1
        if (pos + 2 < domain.len) {
            const b1 = domain[pos + 1];
            const b2 = domain[pos + 2];
            const is_3002 = b0 == (0xE3 as u8) && b1 == (0x80 as u8) && b2 == (0x82 as u8);
            const is_ff0e = b0 == (0xEF as u8) && b1 == (0xBC as u8) && b2 == (0x8E as u8);
            const is_ff61 = b0 == (0xEF as u8) && b1 == (0xBD as u8) && b2 == (0xA1 as u8);
            if (is_3002 || is_ff0e || is_ff61) {
                out[out_pos] = '.' as u8;
                out_pos = out_pos + 1;
                pos = pos + 3;
                continue;
            }
        }
        if (b0 < (0x80 as u8)) {
            out[out_pos] = toLowerByte(b0);
        } else {
            out[out_pos] = b0;
        }
        out_pos = out_pos + 1;
        pos = pos + 1;
    }
    return out_pos as i64;
}

fn idnaValidateAsciiLabelLower(label: []const u8): i64 {
    if (label.len == 0) {
        return IDNA_ERR_EMPTY_LABEL;
    }
    if (label.len > IDNA_MAX_LABEL_LEN) {
        return IDNA_ERR_LABEL_TOO_LONG;
    }
    if (isPunycodeLabel(label) && label.len <= 4) {
        return IDNA_ERR_INVALID_PUNYCODE;
    }
    if (label[0] == ('-' as u8) || label[label.len - 1] == ('-' as u8)) {
        return IDNA_ERR_INVALID_HYPHEN;
    }
    let i: usize = 0;
    while (i < label.len) {
        if (!idnaIsLdhLower(label[i])) {
            return IDNA_ERR_INVALID_CHAR;
        }
        i = i + 1;
    }
    if (isPunycodeLabel(label)) {
        if (label.len <= 4) {
            return IDNA_ERR_INVALID_PUNYCODE;
        }
        let check_u8: [256]u8 = undefined;
        const decoded_len = decodeLabel(label[4..label.len], check_u8[0..256]);
        if (decoded_len <= (0 as i64)) {
            return IDNA_ERR_INVALID_PUNYCODE;
        }
    } else if (label.len >= 4 && label[2] == ('-' as u8) && label[3] == ('-' as u8)) {
        // UTS #46 CheckHyphens: positions 3 and 4 cannot both be '-' unless valid ACE "xn--"
        return IDNA_ERR_INVALID_HYPHEN;
    }
    return IDNA_OK;
}

fn idnaAppendBytes(out: []u8, pos: *usize, src: []const u8): bool {
    if (pos.* + src.len > out.len) {
        return false;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[pos.* + i] = src[i];
        i = i + 1;
    }
    pos.* = pos.* + src.len;
    return true;
}

/// Converts a Unicode/ASCII domain name into its canonical UTS #46 ASCII representation
/// (`xn--` Punycode for non-ASCII labels via `@cap/icu-normalizer::normalizeNfc` + `@cap/punycode::encodeLabel`).
/// Returns the number of bytes written to `out` on success, or a negative `IDNA_ERR_*` code.
pub fn domainToAscii(domain: string, out: []u8): i64 {
    if (domain.len == 0) {
        return IDNA_ERR_EMPTY;
    }

    let mapped_buf: [512]u8 = undefined;
    const mapped_len_i64 = idnaMapDomain(domain, mapped_buf[0..512]);
    if (mapped_len_i64 < (0 as i64)) {
        return IDNA_ERR_DOMAIN_TOO_LONG;
    }
    const mapped_len = mapped_len_i64 as usize;

    let out_pos: usize = 0;
    let pos: usize = 0;
    let has_trailing_dot = false;

    while (pos < mapped_len) {
        let dot = pos;
        while (dot < mapped_len && mapped_buf[dot] != ('.' as u8)) {
            dot = dot + 1;
        }
        const label = mapped_buf[pos..dot];
        if (label.len == 0) {
            return IDNA_ERR_EMPTY_LABEL;
        }

        if (isAsciiOnly(label)) {
            const v_err = idnaValidateAsciiLabelLower(label);
            if (v_err != IDNA_OK) {
                return v_err;
            }
            if (!idnaAppendBytes(out, &out_pos, label)) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
        } else {
            // UTS #46: normalize non-ASCII label to NFC via @cap/icu-normalizer
            let nfc_buf: [256]u8 = undefined;
            const nfc_len = normalizeNfc(label, nfc_buf[0..256]);
            if (nfc_len == 0) {
                return IDNA_ERR_EMPTY_LABEL;
            }
            if (nfc_buf[0] == ('-' as u8) || nfc_buf[nfc_len - 1] == ('-' as u8)) {
                return IDNA_ERR_INVALID_HYPHEN;
            }

            if (isAsciiOnly(nfc_buf[0..nfc_len])) {
                const v_err = idnaValidateAsciiLabelLower(nfc_buf[0..nfc_len]);
                if (v_err != IDNA_OK) {
                    return v_err;
                }
                if (!idnaAppendBytes(out, &out_pos, nfc_buf[0..nfc_len])) {
                    return IDNA_ERR_BUFFER_TOO_SMALL;
                }
            } else {
                let ace_buf: [128]u8 = undefined;
                ace_buf[0] = 'x' as u8;
                ace_buf[1] = 'n' as u8;
                ace_buf[2] = '-' as u8;
                ace_buf[3] = '-' as u8;
                const enc_len = encodeLabel(nfc_buf[0..nfc_len], ace_buf[4..128]);
                if (enc_len <= (0 as i64)) {
                    return IDNA_ERR_INVALID_PUNYCODE;
                }
                const total_ace = (4 as usize) + (enc_len as usize);
                if (total_ace > IDNA_MAX_LABEL_LEN) {
                    return IDNA_ERR_LABEL_TOO_LONG;
                }
                if (!idnaAppendBytes(out, &out_pos, ace_buf[0..total_ace])) {
                    return IDNA_ERR_BUFFER_TOO_SMALL;
                }
            }
        }

        if (dot < mapped_len) {
            if (dot + 1 == mapped_len) {
                // Single trailing root dot
                has_trailing_dot = true;
                if (!idnaAppendBytes(out, &out_pos, ".")) {
                    return IDNA_ERR_BUFFER_TOO_SMALL;
                }
                break;
            }
            if (!idnaAppendBytes(out, &out_pos, ".")) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
            pos = dot + 1;
        } else {
            break;
        }
    }

    let eff_len = out_pos;
    if (has_trailing_dot && eff_len > 0) {
        eff_len = eff_len - 1;
    }
    if (eff_len > IDNA_MAX_DOMAIN_LEN) {
        return IDNA_ERR_DOMAIN_TOO_LONG;
    }
    return out_pos as i64;
}

/// Converts an ASCII/IDNA domain name (`xn--` A-labels) back into canonical UTF-8 U-labels
/// via `@cap/punycode::decodeLabel` and `@cap/icu-normalizer::normalizeNfc`.
/// Returns bytes written to `out` on success, or a negative `IDNA_ERR_*` code.
pub fn domainToUnicode(domain: string, out: []u8): i64 {
    if (domain.len == 0) {
        return IDNA_ERR_EMPTY;
    }

    let mapped_buf: [512]u8 = undefined;
    const mapped_len_i64 = idnaMapDomain(domain, mapped_buf[0..512]);
    if (mapped_len_i64 < (0 as i64)) {
        return IDNA_ERR_DOMAIN_TOO_LONG;
    }
    const mapped_len = mapped_len_i64 as usize;

    let out_pos: usize = 0;
    let pos: usize = 0;

    while (pos < mapped_len) {
        let dot = pos;
        while (dot < mapped_len && mapped_buf[dot] != ('.' as u8)) {
            dot = dot + 1;
        }
        const label = mapped_buf[pos..dot];
        if (label.len == 0) {
            return IDNA_ERR_EMPTY_LABEL;
        }

        if (isPunycodeLabel(label)) {
            if (label.len <= 4 || label.len > IDNA_MAX_LABEL_LEN) {
                return IDNA_ERR_INVALID_PUNYCODE;
            }
            let u_buf: [256]u8 = undefined;
            const dec_len = decodeLabel(label[4..label.len], u_buf[0..256]);
            if (dec_len <= (0 as i64)) {
                return IDNA_ERR_INVALID_PUNYCODE;
            }
            let nfc_buf: [256]u8 = undefined;
            const nfc_len = normalizeNfc(u_buf[0..(dec_len as usize)], nfc_buf[0..256]);
            if (nfc_len == 0) {
                return IDNA_ERR_INVALID_PUNYCODE;
            }
            if (!idnaAppendBytes(out, &out_pos, nfc_buf[0..nfc_len])) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
        } else if (isAsciiOnly(label)) {
            const v_err = idnaValidateAsciiLabelLower(label);
            if (v_err != IDNA_OK) {
                return v_err;
            }
            if (!idnaAppendBytes(out, &out_pos, label)) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
        } else {
            let nfc_buf: [256]u8 = undefined;
            const nfc_len = normalizeNfc(label, nfc_buf[0..256]);
            if (nfc_len == 0) {
                return IDNA_ERR_EMPTY_LABEL;
            }
            if (!idnaAppendBytes(out, &out_pos, nfc_buf[0..nfc_len])) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
        }

        if (dot < mapped_len) {
            if (dot + 1 == mapped_len) {
                if (!idnaAppendBytes(out, &out_pos, ".")) {
                    return IDNA_ERR_BUFFER_TOO_SMALL;
                }
                break;
            }
            if (!idnaAppendBytes(out, &out_pos, ".")) {
                return IDNA_ERR_BUFFER_TOO_SMALL;
            }
            pos = dot + 1;
        } else {
            break;
        }
    }

    return out_pos as i64;
}

/// Returns true if `domain` is a valid UTS #46 / RFC 1035 ASCII IDNA domain name
/// (all ASCII LDH labels, 1..=63 bytes per label, <= 253 total bytes, valid `xn--` Punycode).
pub fn isValidIdnaAscii(domain: string): bool {
    if (domain.len == 0 || !isAsciiOnly(domain)) {
        return false;
    }
    let eff_len = domain.len;
    if (domain[domain.len - 1] == ('.' as u8)) {
        if (domain.len == 1) {
            return false;
        }
        eff_len = domain.len - 1;
    }
    if (eff_len > IDNA_MAX_DOMAIN_LEN) {
        return false;
    }

    let pos: usize = 0;
    while (pos < eff_len) {
        let dot = pos;
        while (dot < eff_len && domain[dot] != ('.' as u8)) {
            dot = dot + 1;
        }
        const label = domain[pos..dot];
        if (label.len == 0 || label.len > IDNA_MAX_LABEL_LEN) {
            return false;
        }
        if (label[0] == ('-' as u8) || label[label.len - 1] == ('-' as u8)) {
            return false;
        }
        let i: usize = 0;
        while (i < label.len) {
            if (!idnaIsLdhAnyCase(label[i])) {
                return false;
            }
            i = i + 1;
        }
        if (isPunycodeLabel(label)) {
            if (label.len <= 4) {
                return false;
            }
            let tmp: [256]u8 = undefined;
            if (decodeLabel(label[4..label.len], tmp[0..256]) <= (0 as i64)) {
                return false;
            }
        } else if (label.len >= 4 && label[2] == ('-' as u8) && label[3] == ('-' as u8)) {
            return false;
        }
        pos = dot + 1;
    }
    return true;
}
