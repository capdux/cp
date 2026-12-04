// Source: crates.io/idna (https://github.com/servo/rust-url)
// Lower-level UTS #46 API for CP, 1:1 parity with `idna-1.1.0/src/uts46.rs`.
//
// `Uts46.process` is the core that `to_ascii`, `to_unicode`, and `to_user_interface`
// build on.
//
// UTS #46 flags map to this API as follows:
// * CheckHyphens: `Hyphens.Check` / `Hyphens.CheckFirstLast` / `Hyphens.Allow`
// * CheckBidi: Always true
// * CheckJoiners: Always true
// * UseSTD3ASCIIRules: `AsciiDenyList.STD3` / `AsciiDenyList.EMPTY` / `AsciiDenyList.URL`
// * VerifyDnsLength: `DnsLength.Verify` / `DnsLength.VerifyAllowRootDot` / `DnsLength.Ignore`

import { toLowerByte } from "cap:ascii";
import {
    Decoder,
    encode_into_slice,
    encodeUtf8Char,
} from "./punycode.cp";
import {
    BidiClass,
    BidiClassMask,
    JoiningType,
    JoiningTypeMask,
    IdnaAdapter,
    RTL_MASK,
    FIRST_BC_MASK,
    MIDDLE_RTL_MASK,
    LAST_RTL_MASK,
    MIDDLE_LTR_MASK,
    LAST_LTR_MASK,
    LEFT_OR_DUAL_JOINING_MASK,
    RIGHT_OR_DUAL_JOINING_MASK,
    bidiClassToMask,
    bidiClassIsLtr,
    bidiClassIsNonspacingMark,
    bidiClassIsEuropeanNumber,
    bidiClassIsArabicNumber,
    joiningTypeToMask,
    joiningTypeIsTransparent,
} from "./adapter.cp";

/// ICU4C-compatible constraint on maximum Punycode decode input length.
/// https://unicode-org.atlassian.net/browse/ICU-13727
pub const PUNYCODE_DECODE_MAX_INPUT_LENGTH: usize = 2000;

/// ICU4C-compatible constraint on maximum Punycode encode input length in Unicode scalar values.
/// https://unicode-org.atlassian.net/browse/ICU-13727
pub const PUNYCODE_ENCODE_MAX_INPUT_LENGTH: usize = 1000;

/// Maximum inline code points buffered during UTS #46 domain processing.
pub const UTS46_DOMAIN_BUF_CAP: usize = 512;

/// Maximum inline labels tracked for ASCII passthrough optimization.
pub const UTS46_MAX_LABELS: usize = 128;

/// For keeping track of what kind of numerals have been seen in an RTL label.
@[Copy, Clone, PartialEq, Eq, Debug]
enum RtlNumeralState {
    Undecided,
    European,
    Arabic,
}

/// 128-bit ASCII bitset represented as two 64-bit words for zero-cost masking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct AsciiBitSet {
    /// Bits for ASCII code points 0..=63.
    pub lo: u64 = 0,
    /// Bits for ASCII code points 64..=127.
    pub hi: u64 = 0,

    /// Returns an empty `AsciiBitSet`.
    pub static fn empty(): AsciiBitSet {
        return AsciiBitSet{ lo: 0, hi: 0 };
    }

    /// Returns true if bit `b` (0..=127) is set in this bitset.
    pub fn containsByte(b: u8): bool {
        if (b >= (128 as u8)) {
            return false;
        }
        if (b < (64 as u8)) {
            const mask: u64 = (1 as u64) << (b as u6);
            return (_.lo & mask) != 0;
        }
        const mask: u64 = (1 as u64) << ((b - (64 as u8)) as u6);
        return (_.hi & mask) != 0;
    }

    /// Returns a new `AsciiBitSet` with bit `b` (0..=127) set.
    pub fn withByte(b: u8): AsciiBitSet {
        if (b >= (128 as u8)) {
            return AsciiBitSet{ lo: _.lo, hi: _.hi };
        }
        if (b < (64 as u8)) {
            const mask: u64 = (1 as u64) << (b as u6);
            return AsciiBitSet{ lo: _.lo | mask, hi: _.hi };
        }
        const mask: u64 = (1 as u64) << ((b - (64 as u8)) as u6);
        return AsciiBitSet{ lo: _.lo, hi: _.hi | mask };
    }

    /// Returns the bitwise OR of two `AsciiBitSet` values.
    pub fn unionWith(other: AsciiBitSet): AsciiBitSet {
        return AsciiBitSet{
            lo: _.lo | other.lo,
            hi: _.hi | other.hi,
        };
    }
}

/// Computes the bitset for upper-case ASCII (`'A'..='Z'`).
pub fn upperCaseMask(): AsciiBitSet {
    let bits = AsciiBitSet.empty();
    let b: u8 = 'A' as u8;
    while (b <= ('Z' as u8)) : (b += 1) {
        bits = bits.withByte(b);
    }
    return bits;
}

/// Computes the bitset for glyphless ASCII (`0x00..=0x20` and `0x7F`).
pub fn glyphlessMask(): AsciiBitSet {
    let bits = AsciiBitSet.empty();
    let b: u8 = 0;
    while (b <= (' ' as u8)) : (b += 1) {
        bits = bits.withByte(b);
    }
    bits = bits.withByte(0x7F as u8);
    return bits;
}

/// Computes the bitset for the ASCII dot `'.'`.
pub fn dotMask(): AsciiBitSet {
    return AsciiBitSet.empty().withByte('.' as u8);
}

/// Computes the ASCII deny list bitset for STD3 ASCII rules (everything except `a-z`, `0-9`, `-`, `.`).
pub fn ldhMask(): AsciiBitSet {
    let bits = AsciiBitSet.empty();
    let b: u8 = 0;
    while (b < (128 as u8)) : (b += 1) {
        const is_ldh = (b >= ('a' as u8) && b <= ('z' as u8))
            || (b >= ('0' as u8) && b <= ('9' as u8))
            || b == ('-' as u8)
            || b == ('.' as u8);
        if (!is_ldh) {
            bits = bits.withByte(b);
        }
    }
    return bits;
}

/// Little-endian 32-bit packed `"XN--"` prefix for fast case-insensitive ACE prefix checks.
pub const PUNYCODE_PREFIX: u32 =
    ((('-' as u32) << 24) | (('-' as u32) << 16) | (('N' as u32) << 8) | ('X' as u32));

/// Mask clearing bit 5 on the first two bytes (`'x'/'X'`, `'n'/'N'`) while keeping `'-'` exact.
pub const PUNYCODE_PREFIX_MASK: u32 =
    ((0xFF as u32) << 24) | ((0xFF as u32) << 16) | ((0xDF as u32) << 8) | (0xDF as u32);

/// Returns true if `slice` starts with `"xn--"` (ASCII case-insensitive) using a 32-bit mask.
pub fn hasPunycodePrefix(slice: []const u8): bool {
    if (slice.len < 4) {
        return false;
    }
    const a = slice[0] as u32;
    const b = slice[1] as u32;
    const c = slice[2] as u32;
    const d = slice[3] as u32;
    const u = (d << 24) | (c << 16) | (b << 8) | a;
    return (u & PUNYCODE_PREFIX_MASK) == PUNYCODE_PREFIX;
}

/// Returns true if `u` lies within the inclusive byte range `[start, end]`.
pub fn inInclusiveRange8(u: u8, start: u8, end: u8): bool {
    return u >= start && u <= end;
}

/// Returns true if `c` lies within the inclusive Unicode scalar range `[start, end]`.
pub fn inInclusiveRangeChar(c: u32, start: u32, end: u32): bool {
    return c >= start && c <= end;
}

/// Returns true if `label` is a pure lower-case ASCII LDH label that can pass through
/// without normalization, Punycode decoding, or Bidi checks.
pub fn isPassthroughAsciiLabel(label: []const u8): bool {
    if (label.len >= 4 && label[2] == ('-' as u8) && label[3] == ('-' as u8)) {
        return false;
    }
    if (label.len == 0) {
        return true;
    }
    if (!inInclusiveRange8(label[0], 'a' as u8, 'z' as u8)) {
        return false;
    }
    let i: usize = 1;
    while (i < label.len) : (i += 1) {
        const b = label[i];
        if (inInclusiveRange8(b, 'a' as u8, 'z' as u8)) {
            continue;
        }
        if (inInclusiveRange8(b, '0' as u8, '9' as u8)) {
            continue;
        }
        if (b == ('-' as u8)) {
            continue;
        }
        return false;
    }
    return label[label.len - 1] != ('-' as u8);
}

/// Split result for the ASCII fast-path prefix of a label.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsciiSplitResult {
    /// End offset of the pure ASCII prefix (leaving 1 ASCII byte before non-ASCII for combining marks).
    pub split_at: usize = 0,
}

/// Splits `label` into an ASCII fast-path prefix and a remaining suffix containing non-ASCII bytes.
pub fn splitAsciiFastPathPrefix(label: []const u8): AsciiSplitResult {
    let pos: usize = 0;
    while (pos < label.len) : (pos += 1) {
        if (label[pos] >= (0x80 as u8)) {
            if (pos == 0) {
                return AsciiSplitResult{ split_at: 0 };
            }
            return AsciiSplitResult{ split_at: pos - 1 };
        }
    }
    return AsciiSplitResult{ split_at: label.len };
}

/// Applies `deny_list` to a lower-cased Unicode scalar value `c`.
/// Returns `0xFFFD` if `c` is an ASCII byte present in `deny_list`, otherwise `c`.
pub fn applyAsciiDenyListToLowerCasedUnicode(c: u32, deny_list: AsciiBitSet): u32 {
    if (c < 128) {
        if (deny_list.containsByte(c as u8)) {
            return 0xFFFD;
        }
    }
    return c;
}

/// Applies `deny_list` to an ASCII byte `b` (potentially upper-case).
/// Lower-cases ASCII letters; replaces denied bytes with `0xFFFD`.
pub fn applyAsciiDenyListToPotentiallyUpperCaseAscii(b: u8, deny_list: AsciiBitSet): u32 {
    if (!deny_list.containsByte(b)) {
        return b as u32;
    }
    if (inInclusiveRange8(b, 'A' as u8, 'Z' as u8)) {
        return (b + (0x20 as u8)) as u32;
    }
    return 0xFFFD;
}

/// Returns true if every scalar value in `label` is ASCII (`< 0x80`).
pub fn isAsciiChars(label: []const u32): bool {
    let i: usize = 0;
    while (i < label.len) : (i += 1) {
        if (label[i] >= 0x80) {
            return false;
        }
    }
    return true;
}

/// Classification of a normalized label for Punycode encoding decisions.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum PunycodeClassification {
    /// Label is purely ASCII.
    Ascii,
    /// Label contains non-ASCII characters and no replacement error markers.
    Unicode,
    /// Label contains at least one U+FFFD error marker.
    Error,
}

/// Classifies a normalized label into `Ascii`, `Unicode`, or `Error`.
pub fn classifyForPunycode(label: []const u32): PunycodeClassification {
    let i: usize = 0;
    while (i < label.len) : (i += 1) {
        const c = label[i];
        if (c < 0x80) {
            continue;
        }
        if (c == 0xFFFD) {
            return PunycodeClassification.Error;
        }
        let j: usize = i + 1;
        while (j < label.len) : (j += 1) {
            if (label[j] == 0xFFFD) {
                return PunycodeClassification.Error;
            }
        }
        return PunycodeClassification.Unicode;
    }
    return PunycodeClassification.Ascii;
}

/// The ASCII deny list to be applied during UTS #46 processing.
/// Mirrors `idna::uts46::AsciiDenyList`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct AsciiDenyList {
    /// Underlying 128-bit ASCII mask.
    pub bits: AsciiBitSet = AsciiBitSet{},

    /// Computes an ASCII deny list from `deny_glyphless` and a string of ASCII characters to deny.
    /// Prohibited characters (letters, digits, hyphen, dot, non-ASCII) are ignored safely.
    pub static fn new(deny_glyphless: bool, deny_list: []const u8): AsciiDenyList {
        let bits = upperCaseMask();
        if (deny_glyphless) {
            bits = bits.unionWith(glyphlessMask());
        }
        let i: usize = 0;
        while (i < deny_list.len) : (i += 1) {
            const b = deny_list[i];
            if (b >= (0x80 as u8)) {
                continue;
            }
            if (b == ('.' as u8) || b == ('-' as u8)) {
                continue;
            }
            if (inInclusiveRange8(b, '0' as u8, '9' as u8)
                || inInclusiveRange8(b, 'a' as u8, 'z' as u8)
                || inInclusiveRange8(b, 'A' as u8, 'Z' as u8))
            {
                continue;
            }
            bits = bits.withByte(b);
        }
        return AsciiDenyList{ bits: bits };
    }

    /// No ASCII deny list (`UseSTD3ASCIIRules=false`).
    pub static fn empty(): AsciiDenyList {
        return AsciiDenyList.new(false, "");
    }

    /// The STD3 deny list (`UseSTD3ASCIIRules=true`).
    pub static fn std3(): AsciiDenyList {
        return AsciiDenyList{ bits: ldhMask() };
    }

    /// Forbidden domain code point deny list from the WHATWG URL Standard:
    /// `AsciiDenyList::new(true, "%#/:<>?@[\\]^|")`.
    pub static fn url(): AsciiDenyList {
        return AsciiDenyList.new(true, "%#/:<>?@[\\]^|");
    }
}

/// Constant equivalent to `AsciiDenyList::EMPTY`.
pub const ASCII_DENY_LIST_EMPTY_LO: u64 = 0;
/// Constant equivalent to `AsciiDenyList::EMPTY` upper 64 bits (`'A'..='Z'`).
pub const ASCII_DENY_LIST_EMPTY_HI: u64 = 0x0000000007FFFFFE;

/// The UTS #46 _CheckHyphens_ mode.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Hyphens {
    /// _CheckHyphens=false_: Do not place positional restrictions on hyphens.
    Allow,
    /// Prohibit hyphens in the first and last position in the label, but allow in 3rd/4th.
    CheckFirstLast,
    /// _CheckHyphens=true_: Prohibit hyphens in the 1st, 3rd, 4th, and last positions.
    Check,
}

/// The UTS #46 _VerifyDNSLength_ flag.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DnsLength {
    /// _VerifyDNSLength=false_.
    Ignore,
    /// _VerifyDNSLength=true_, allowing a single trailing root label dot.
    VerifyAllowRootDot,
    /// _VerifyDNSLength=true_, disallowing a trailing root label dot.
    Verify,
}

/// Policy for customizing behavior when UTS #46 encounters an error.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorPolicy {
    /// Return as early as possible without producing output on error.
    FailFast,
    /// Mark errors with U+FFFD REPLACEMENT CHARACTER so output can be shown to users.
    MarkErrors,
}

/// The success outcome of `Uts46.process`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProcessingSuccess {
    /// No errors; the caller may use the original input slice directly as valid ASCII/UTF-8.
    Passthrough,
    /// No errors; the output was written to the caller-provided sink.
    WroteToSink,
}

/// The failure outcome of `Uts46.process`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProcessingError {
    /// A UTS #46 validity error occurred according to the chosen options.
    ValidityError,
    /// The output sink had insufficient capacity or returned a write error.
    SinkError,
}

/// Outcome returned by `Uts46.process` combining success/error state cleanly without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ProcessOutcome {
    /// True if processing succeeded without validity or sink errors.
    pub ok: bool = true,
    /// Success variant when `ok == true`.
    pub success: ProcessingSuccess = ProcessingSuccess.WroteToSink,
    /// Error variant when `ok == false`.
    pub err: ProcessingError = ProcessingError.ValidityError,
    /// True if the domain name as a whole is a Bidi domain name.
    pub is_bidi: bool = false,
}

/// Tracks whether an input label was already ASCII (or Punycode) to avoid re-encoding.
@[Copy, Clone, PartialEq, Eq, Debug]
enum AlreadyAsciiKind {
    MixedCaseAscii,
    MixedCasePunycode,
    Other,
}

/// Slice metadata for an already-ASCII label in the original `domain_name` buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
struct AlreadyAsciiLabel {
    kind: AlreadyAsciiKind = AlreadyAsciiKind.Other,
    start: usize = 0,
    end: usize = 0,
}

/// Trait representing a byte/character output sink for `Uts46.process`.
pub trait Uts46Sink {
    /// Writes a UTF-8 byte slice to the sink. Returns false on capacity/write failure.
    pub fn writeBytes(*_, data: []const u8): bool;
    /// Writes a single Unicode scalar value (UTF-8 encoded) to the sink.
    pub fn writeCodePoint(*_, cp: u32): bool;
    /// Returns the number of bytes currently written to the sink.
    pub fn writtenLen(): usize;
}

/// Zero-allocation slice-backed implementation of `Uts46Sink`.
@[Copy, Clone, Debug]
pub struct SliceSink {
    /// Destination byte buffer.
    pub buf: []u8,
    /// Current write cursor in `buf`.
    pub pos: usize = 0,

    /// Creates a new `SliceSink` over `buf`.
    pub static fn init(buf: []u8): SliceSink {
        return SliceSink{ buf: buf, pos: 0 };
    }

    /// Returns the written slice `buf[0..pos]`.
    pub fn asSlice(): []const u8 {
        return _.buf[0.._.pos];
    }
}

impl Uts46Sink for SliceSink {
    pub fn writeBytes(*_, data: []const u8): bool {
        if (_.pos + data.len > _.buf.len) {
            return false;
        }
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            _.buf[_.pos + i] = data[i];
        }
        _.pos += data.len;
        return true;
    }

    pub fn writeCodePoint(*_, cp: u32): bool {
        const written = encodeUtf8Char(cp, _.buf, _.pos);
        if (written == 0) {
            return false;
        }
        _.pos += written;
        return true;
    }

    pub fn writtenLen(): usize {
        return _.pos;
    }
}

/// Trait for deciding whether a non-erroneous non-ASCII label should be output as Unicode
/// (returning `true`) or Punycode (returning `false`).
pub trait OutputUnicodeDecision {
    /// Decides whether `label` should be rendered as Unicode given the domain's `tld` and `is_bidi`.
    pub fn shouldOutputUnicode(*_, label: []const u32, tld: []const u32, is_bidi: bool): bool;
}

/// Policy that always outputs ASCII Punycode (`ToASCII`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct AlwaysPunycodePolicy {
    _marker: u8 = 0,
}

impl OutputUnicodeDecision for AlwaysPunycodePolicy {
    pub fn shouldOutputUnicode(*_, label: []const u32, tld: []const u32, is_bidi: bool): bool {
        const _l = label.len;
        const _t = tld.len;
        const _b = is_bidi;
        if (_l == 999999 && _t == 999999 && _b) {
            return false;
        }
        return false;
    }
}

/// Policy that always outputs Unicode (`ToUnicode`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct AlwaysUnicodePolicy {
    _marker: u8 = 0,
}

impl OutputUnicodeDecision for AlwaysUnicodePolicy {
    pub fn shouldOutputUnicode(*_, label: []const u32, tld: []const u32, is_bidi: bool): bool {
        const _l = label.len;
        const _t = tld.len;
        const _b = is_bidi;
        if (_l == 999999 && _t == 999999 && _b) {
            return true;
        }
        return true;
    }
}

/// Performs the UTS #46 _VerifyDNSLength_ check on an ASCII domain name.
/// If `allow_trailing_dot` is `false`, a trailing root dot is rejected.
pub fn verify_dns_length(domain_name: []const u8, allow_trailing_dot: bool): bool {
    let eff_len = domain_name.len;
    if (eff_len > 0 && domain_name[eff_len - 1] == ('.' as u8)) {
        if (!allow_trailing_dot) {
            return false;
        }
        eff_len -= 1;
    }
    if (eff_len > 253) {
        return false;
    }
    if (eff_len == 0) {
        return false;
    }
    let pos: usize = 0;
    while (pos <= eff_len) {
        let dot = pos;
        while (dot < eff_len && domain_name[dot] != ('.' as u8)) {
            dot += 1;
        }
        const label_len = dot - pos;
        if (label_len == 0 || label_len > 63) {
            return false;
        }
        if (dot == eff_len) {
            break;
        }
        pos = dot + 1;
    }
    return true;
}

/// Checks hyphen placement rules for a label according to UTS #46 _CheckHyphens_.
/// Returns true if `fail_fast` triggered an immediate abort.
pub fn check_hyphens(
    mut_label: []u32,
    allow_third_fourth: bool,
    fail_fast: bool,
    had_errors: *bool,
): bool {
    if (mut_label.len > 0) {
        if (mut_label[0] == ('-' as u32)) {
            if (fail_fast) {
                return true;
            }
            had_errors.* = true;
            mut_label[0] = 0xFFFD;
        }
        const last_idx = mut_label.len - 1;
        if (mut_label[last_idx] == ('-' as u32)) {
            if (fail_fast) {
                return true;
            }
            had_errors.* = true;
            mut_label[last_idx] = 0xFFFD;
        }
    }
    if (allow_third_fourth) {
        return false;
    }
    if (mut_label.len >= 4 && mut_label[2] == ('-' as u32) && mut_label[3] == ('-' as u32)) {
        if (fail_fast) {
            return true;
        }
        had_errors.* = true;
        mut_label[2] = 0xFFFD;
        mut_label[3] = 0xFFFD;
    }
    return false;
}

/// Writes `"xn--"` followed by the Punycode encoding of `label` to `sink`.
fn writePunycodeLabel(label: []const u32, sink: *SliceSink): bool {
    if (!sink.writeBytes("xn--")) {
        return false;
    }
    let enc_buf: [256]u8 = undefined;
    const enc_len_opt = encode_into_slice(label, enc_buf[0..256], false);
    if (enc_len_opt == null) {
        return false;
    }
    return sink.writeBytes(enc_buf[0..enc_len_opt.?]);
}

/// Writes an ASCII slice to `sink`, lower-casing any upper-case ASCII bytes.
fn writeLowerCasedAscii(
    domain_name: []const u8,
    mixed_case: []const u8,
    flushed_prefix: *bool,
    passthrough_up_to_extended: *usize,
    sink: *SliceSink,
): bool {
    let first_upper: usize? = null;
    let i: usize = 0;
    while (i < mixed_case.len) : (i += 1) {
        if (inInclusiveRange8(mixed_case[i], 'A' as u8, 'Z' as u8)) {
            first_upper = i;
            break;
        }
    }

    if (first_upper != null) {
        const split = first_upper.?;
        const head = mixed_case[0..split];
        const tail = mixed_case[split..mixed_case.len];
        if (flushed_prefix.*) {
            if (!sink.writeBytes(head)) {
                return false;
            }
        } else {
            flushed_prefix.* = true;
            passthrough_up_to_extended.* += head.len;
            if (!sink.writeBytes(domain_name[0..passthrough_up_to_extended.*])) {
                return false;
            }
        }
        let j: usize = 0;
        while (j < tail.len) : (j += 1) {
            const b = toLowerByte(tail[j]);
            if (!sink.writeCodePoint(b as u32)) {
                return false;
            }
        }
        return true;
    }

    if (flushed_prefix.*) {
        return sink.writeBytes(mixed_case);
    }
    passthrough_up_to_extended.* += mixed_case.len;
    return true;
}

/// Writes the secondary ToASCII dual-sink output when `had_unicode_output` is true.
fn writeDualAsciiSink(
    domain_name: []const u8,
    dom_slice: []const u32,
    already_punycode: []const AlreadyAsciiLabel,
    label_count: usize,
    passthrough_up_to: usize,
    a_sink: *SliceSink,
): bool {
    let a_seen = false;
    let a_label_idx: usize = 0;
    let a_passthrough = passthrough_up_to;
    let a_flushed = false;
    let a_pos: usize = 0;

    while (a_pos <= dom_slice.len) {
        let a_dot = a_pos;
        while (a_dot < dom_slice.len && dom_slice[a_dot] != ('.' as u32)) {
            a_dot += 1;
        }
        const label = dom_slice[a_pos..a_dot];
        const input_punycode = if (a_label_idx < label_count)
            already_punycode[a_label_idx]
        else
            AlreadyAsciiLabel{ kind: AlreadyAsciiKind.Other, start: 0, end: 0 };
        a_label_idx += 1;

        if (a_seen) {
            if (a_flushed) {
                if (!a_sink.writeCodePoint('.' as u32)) {
                    return false;
                }
            } else {
                a_passthrough += 1;
            }
        }
        a_seen = true;

        if (input_punycode.kind == AlreadyAsciiKind.MixedCaseAscii) {
            const mixed = domain_name[input_punycode.start..input_punycode.end];
            if (!writeLowerCasedAscii(domain_name, mixed, &a_flushed, &a_passthrough, a_sink)) {
                return false;
            }
        } else if (isAsciiChars(label)) {
            if (!a_flushed) {
                a_flushed = true;
                if (!a_sink.writeBytes(domain_name[0..a_passthrough])) {
                    return false;
                }
            }
            let ci: usize = 0;
            while (ci < label.len) : (ci += 1) {
                if (!a_sink.writeCodePoint(label[ci])) {
                    return false;
                }
            }
        } else if (input_punycode.kind == AlreadyAsciiKind.MixedCasePunycode) {
            const mixed = domain_name[input_punycode.start..input_punycode.end];
            if (!writeLowerCasedAscii(domain_name, mixed, &a_flushed, &a_passthrough, a_sink)) {
                return false;
            }
        } else {
            if (!a_flushed) {
                a_flushed = true;
                if (!a_sink.writeBytes(domain_name[0..a_passthrough])) {
                    return false;
                }
            }
            if (!writePunycodeLabel(label, a_sink)) {
                return false;
            }
        }

        if (a_dot == dom_slice.len) {
            break;
        }
        a_pos = a_dot + 1;
    }
    if (!a_flushed) {
        if (!a_sink.writeBytes(domain_name[0..a_passthrough])) {
            return false;
        }
    }
    return true;
}

/// Internal result of `Uts46.process_inner` / `Uts46.process_innermost`.
@[Copy, Clone, PartialEq, Eq, Debug]
struct ProcessInnerResult {
    passthrough_up_to: usize = 0,
    is_bidi: bool = false,
    had_errors: bool = false,
    domain_len: usize = 0,
    label_count: usize = 0,
}

/// An implementation of Unicode Technical Standard #46 (IDNA Compatibility Processing).
/// Mirrors `idna::uts46::Uts46`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct Uts46 {
    /// Compiled Unicode IDNA property & normalization adapter.
    pub data: IdnaAdapter = IdnaAdapter{},

    /// Constructor using data compiled into the binary.
    pub static fn new(): Uts46 {
        return Uts46{
            data: IdnaAdapter.new(),
        };
    }

    /// Performs the UTS #46 _ToASCII_ operation into `out`, returning the number of bytes written
    /// or `null` if a validity error, DNS length error, or buffer overflow occurred.
    pub fn to_ascii(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        dns_length: DnsLength,
        out: []u8,
    ): usize? {
        let sink = SliceSink.init(out);
        const outcome = _.process(
            domain_name,
            ascii_deny_list,
            hyphens,
            ErrorPolicy.FailFast,
            false,
            &sink,
            null,
        );
        if (!outcome.ok) {
            return null;
        }
        if (outcome.success == ProcessingSuccess.Passthrough) {
            if (dns_length != DnsLength.Ignore
                && !verify_dns_length(domain_name, dns_length == DnsLength.VerifyAllowRootDot))
            {
                return null;
            }
            if (domain_name.len > out.len) {
                return null;
            }
            let i: usize = 0;
            while (i < domain_name.len) : (i += 1) {
                out[i] = domain_name[i];
            }
            return domain_name.len;
        }
        const written = sink.writtenLen();
        if (dns_length != DnsLength.Ignore
            && !verify_dns_length(out[0..written], dns_length == DnsLength.VerifyAllowRootDot))
        {
            return null;
        }
        return written;
    }

    /// Performs the UTS #46 _ToUnicode_ operation into `out`.
    /// Returns a `ProcessOutcome` indicating whether errors were encountered; on validity error,
    /// `out` still contains the U+FFFD-marked user-displayable Unicode form.
    pub fn to_unicode(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        out: []u8,
        written_len: *usize,
    ): ProcessOutcome {
        return _.to_user_interface(domain_name, ascii_deny_list, hyphens, true, out, written_len);
    }

    /// Performs the UTS #46 _ToUnicode_ / user-interface operation with configurable
    /// Unicode-vs-Punycode output policy.
    pub fn to_user_interface(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        output_as_unicode: bool,
        out: []u8,
        written_len: *usize,
    ): ProcessOutcome {
        let sink = SliceSink.init(out);
        const outcome = _.process(
            domain_name,
            ascii_deny_list,
            hyphens,
            ErrorPolicy.MarkErrors,
            output_as_unicode,
            &sink,
            null,
        );
        if (outcome.ok && outcome.success == ProcessingSuccess.Passthrough) {
            if (domain_name.len > out.len) {
                written_len.* = 0;
                return ProcessOutcome{
                    ok: false,
                    success: ProcessingSuccess.WroteToSink,
                    err: ProcessingError.SinkError,
                    is_bidi: outcome.is_bidi,
                };
            }
            let i: usize = 0;
            while (i < domain_name.len) : (i += 1) {
                out[i] = domain_name[i];
            }
            written_len.* = domain_name.len;
            return outcome;
        }
        written_len.* = sink.writtenLen();
        return outcome;
    }

    /// Lower-level UTS #46 core processor that `to_ascii`, `to_unicode`, and `to_user_interface`
    /// are built on. Supports optional dual-sink output (`sink` + `ascii_sink`).
    pub fn process(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        error_policy: ErrorPolicy,
        output_as_unicode: bool,
        sink: *SliceSink,
        ascii_sink: (*SliceSink)?,
    ): ProcessOutcome {
        const fail_fast = error_policy == ErrorPolicy.FailFast;
        let domain_buffer: [512]u32 = undefined;
        let already_punycode: [128]AlreadyAsciiLabel = undefined;

        const inner = _.processInner(
            domain_name,
            ascii_deny_list,
            hyphens,
            fail_fast,
            domain_buffer[0..512],
            already_punycode[0..128],
        );

        if (inner.passthrough_up_to == domain_name.len) {
            return ProcessOutcome{
                ok: true,
                success: ProcessingSuccess.Passthrough,
                err: ProcessingError.ValidityError,
                is_bidi: false,
            };
        }

        if (fail_fast && inner.had_errors) {
            return ProcessOutcome{
                ok: false,
                success: ProcessingSuccess.WroteToSink,
                err: ProcessingError.ValidityError,
                is_bidi: inner.is_bidi,
            };
        }

        const dom_slice = domain_buffer[0..inner.domain_len];
        let had_unicode_output = false;
        let seen_label = false;
        let label_idx: usize = 0;
        let passthrough_up_to_extended = inner.passthrough_up_to;
        let flushed_prefix = false;

        let scan_pos: usize = 0;
        while (scan_pos <= dom_slice.len) {
            let dot_pos = scan_pos;
            while (dot_pos < dom_slice.len && dom_slice[dot_pos] != ('.' as u32)) {
                dot_pos += 1;
            }
            const label = dom_slice[scan_pos..dot_pos];
            const input_punycode = if (label_idx < inner.label_count)
                already_punycode[label_idx]
            else
                AlreadyAsciiLabel{ kind: AlreadyAsciiKind.Other, start: 0, end: 0 };
            label_idx += 1;

            if (seen_label) {
                if (flushed_prefix) {
                    if (!sink.writeCodePoint('.' as u32)) {
                        return ProcessOutcome{
                            ok: false,
                            success: ProcessingSuccess.WroteToSink,
                            err: ProcessingError.SinkError,
                            is_bidi: inner.is_bidi,
                        };
                    }
                } else {
                    passthrough_up_to_extended += 1;
                    if (passthrough_up_to_extended == domain_name.len) {
                        return ProcessOutcome{
                            ok: true,
                            success: ProcessingSuccess.Passthrough,
                            err: ProcessingError.ValidityError,
                            is_bidi: inner.is_bidi,
                        };
                    }
                }
            }
            seen_label = true;

            if (input_punycode.kind == AlreadyAsciiKind.MixedCaseAscii) {
                const mixed = domain_name[input_punycode.start..input_punycode.end];
                if (!writeLowerCasedAscii(
                    domain_name,
                    mixed,
                    &flushed_prefix,
                    &passthrough_up_to_extended,
                    sink,
                )) {
                    return ProcessOutcome{
                        ok: false,
                        success: ProcessingSuccess.WroteToSink,
                        err: ProcessingError.SinkError,
                        is_bidi: inner.is_bidi,
                    };
                }
                if (!flushed_prefix && passthrough_up_to_extended == domain_name.len) {
                    return ProcessOutcome{
                        ok: true,
                        success: ProcessingSuccess.Passthrough,
                        err: ProcessingError.ValidityError,
                        is_bidi: inner.is_bidi,
                    };
                }
            } else {
                const potentially_punycode = if (fail_fast)
                    !isAsciiChars(label)
                else
                    classifyForPunycode(label) == PunycodeClassification.Unicode;

                let passthrough = true;
                if (potentially_punycode) {
                    had_unicode_output = had_unicode_output || output_as_unicode;
                    passthrough = output_as_unicode;
                }

                if (passthrough) {
                    if (!flushed_prefix) {
                        flushed_prefix = true;
                        if (!sink.writeBytes(domain_name[0..passthrough_up_to_extended])) {
                            return ProcessOutcome{
                                ok: false,
                                success: ProcessingSuccess.WroteToSink,
                                err: ProcessingError.SinkError,
                                is_bidi: inner.is_bidi,
                            };
                        }
                    }
                    let ci: usize = 0;
                    while (ci < label.len) : (ci += 1) {
                        if (!sink.writeCodePoint(label[ci])) {
                            return ProcessOutcome{
                                ok: false,
                                success: ProcessingSuccess.WroteToSink,
                                err: ProcessingError.SinkError,
                                is_bidi: inner.is_bidi,
                            };
                        }
                    }
                } else if (input_punycode.kind == AlreadyAsciiKind.MixedCasePunycode) {
                    const mixed = domain_name[input_punycode.start..input_punycode.end];
                    if (!writeLowerCasedAscii(
                        domain_name,
                        mixed,
                        &flushed_prefix,
                        &passthrough_up_to_extended,
                        sink,
                    )) {
                        return ProcessOutcome{
                            ok: false,
                            success: ProcessingSuccess.WroteToSink,
                            err: ProcessingError.SinkError,
                            is_bidi: inner.is_bidi,
                        };
                    }
                    if (!flushed_prefix && passthrough_up_to_extended == domain_name.len) {
                        return ProcessOutcome{
                            ok: true,
                            success: ProcessingSuccess.Passthrough,
                            err: ProcessingError.ValidityError,
                            is_bidi: inner.is_bidi,
                        };
                    }
                } else {
                    if (!flushed_prefix) {
                        flushed_prefix = true;
                        if (!sink.writeBytes(domain_name[0..passthrough_up_to_extended])) {
                            return ProcessOutcome{
                                ok: false,
                                success: ProcessingSuccess.WroteToSink,
                                err: ProcessingError.SinkError,
                                is_bidi: inner.is_bidi,
                            };
                        }
                    }
                    if (!writePunycodeLabel(label, sink)) {
                        return ProcessOutcome{
                            ok: false,
                            success: ProcessingSuccess.WroteToSink,
                            err: ProcessingError.SinkError,
                            is_bidi: inner.is_bidi,
                        };
                    }
                }
            }

            if (dot_pos == dom_slice.len) {
                break;
            }
            scan_pos = dot_pos + 1;
        }

        if (inner.had_errors) {
            return ProcessOutcome{
                ok: false,
                success: ProcessingSuccess.WroteToSink,
                err: ProcessingError.ValidityError,
                is_bidi: inner.is_bidi,
            };
        }

        if (had_unicode_output && ascii_sink != null) {
            if (!writeDualAsciiSink(
                domain_name,
                dom_slice,
                already_punycode[0..128],
                inner.label_count,
                inner.passthrough_up_to,
                ascii_sink.?,
            )) {
                return ProcessOutcome{
                    ok: false,
                    success: ProcessingSuccess.WroteToSink,
                    err: ProcessingError.SinkError,
                    is_bidi: inner.is_bidi,
                };
            }
        }

        return ProcessOutcome{
            ok: true,
            success: ProcessingSuccess.WroteToSink,
            err: ProcessingError.ValidityError,
            is_bidi: inner.is_bidi,
        };
    }

    /// Fastest-path ASCII prefix scan before delegating to `processInnermost`.
    fn processInner(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        fail_fast: bool,
        domain_buffer: []u32,
        already_punycode: []AlreadyAsciiLabel,
    ): ProcessInnerResult {
        let pos: usize = 0;
        let most_recent_label_start: usize = 0;
        while (pos < domain_name.len) : (pos += 1) {
            const b = domain_name[pos];
            if (inInclusiveRange8(b, 'a' as u8, 'z' as u8)) {
                continue;
            }
            if (b == ('.' as u8)) {
                most_recent_label_start = pos + 1;
                continue;
            }
            return _.processInnermost(
                domain_name,
                ascii_deny_list,
                hyphens,
                fail_fast,
                domain_buffer,
                already_punycode,
                most_recent_label_start,
            );
        }
        return ProcessInnerResult{
            passthrough_up_to: domain_name.len,
            is_bidi: false,
            had_errors: false,
            domain_len: 0,
            label_count: 0,
        };
    }

    /// Core UTS #46 normalization, Punycode decoding, label validation, and Bidi validation.
    fn processInnermost(
        domain_name: []const u8,
        ascii_deny_list: AsciiDenyList,
        hyphens: Hyphens,
        fail_fast: bool,
        domain_buffer: []u32,
        already_punycode: []AlreadyAsciiLabel,
        tail_start: usize,
    ): ProcessInnerResult {
        const deny_list = ascii_deny_list.bits;
        const deny_list_deny_dot = deny_list.unionWith(dotMask());

        let had_errors = false;
        let passthrough_up_to = tail_start;
        let domain_len: usize = 0;
        let label_count: usize = 0;
        let seen_label = false;
        let in_prefix = true;

        let scan_pos = tail_start;
        while (scan_pos <= domain_name.len) {
            let dot_pos = scan_pos;
            while (dot_pos < domain_name.len && domain_name[dot_pos] != ('.' as u8)) {
                dot_pos += 1;
            }
            const label = domain_name[scan_pos..dot_pos];

            if (in_prefix && isPassthroughAsciiLabel(label)) {
                if (seen_label) {
                    passthrough_up_to += 1;
                }
                seen_label = true;
                passthrough_up_to += label.len;
                if (dot_pos == domain_name.len) {
                    break;
                }
                scan_pos = dot_pos + 1;
                continue;
            }

            if (seen_label) {
                if (in_prefix) {
                    passthrough_up_to += 1;
                } else {
                    if (domain_len >= domain_buffer.len) {
                        return ProcessInnerResult{
                            passthrough_up_to: 0,
                            is_bidi: false,
                            had_errors: true,
                            domain_len: domain_len,
                            label_count: label_count,
                        };
                    }
                    domain_buffer[domain_len] = '.' as u32;
                    domain_len += 1;
                }
            }
            seen_label = true;
            in_prefix = false;
            let current_label_start = domain_len;

            if (label.len > 0) {
                const split = splitAsciiFastPathPrefix(label);
                const ascii = label[0..split.split_at];
                const non_ascii = label[split.split_at..label.len];

                let handled_ascii_punycode = false;
                let non_punycode_ascii_label = false;

                if (non_ascii.len == 0) {
                    if (hasPunycodePrefix(ascii)) {
                        if (ascii[ascii.len - 1] != ('-' as u8)
                            && (ascii.len - 4) <= PUNYCODE_DECODE_MAX_INPUT_LENGTH)
                        {
                            let decoder = Decoder.init();
                            let label_buf: [256]u32 = undefined;
                            const dec_opt = decoder.decodeBytes(
                                ascii[4..ascii.len],
                                false,
                                label_buf[0..256],
                            );
                            if (dec_opt != null) {
                                const dec_len = dec_opt.?;
                                if (_.afterPunycodeDecode(
                                    domain_buffer,
                                    &domain_len,
                                    current_label_start,
                                    label_buf[0..dec_len],
                                    deny_list_deny_dot,
                                    fail_fast,
                                    &had_errors,
                                )) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                                if (_.checkLabel(
                                    hyphens,
                                    domain_buffer[current_label_start..domain_len],
                                    fail_fast,
                                    &had_errors,
                                    true,
                                    true,
                                )) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                            } else {
                                if (fail_fast) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                                had_errors = true;
                                if (domain_len < domain_buffer.len) {
                                    domain_buffer[domain_len] = 0xFFFD;
                                    domain_len += 1;
                                }
                                let ai: usize = 1;
                                while (ai < ascii.len && domain_len < domain_buffer.len) : (ai += 1) {
                                    domain_buffer[domain_len] =
                                        applyAsciiDenyListToPotentiallyUpperCaseAscii(ascii[ai], deny_list);
                                    domain_len += 1;
                                }
                            }
                            if (label_count < already_punycode.len) {
                                already_punycode[label_count] = AlreadyAsciiLabel{
                                    kind: AlreadyAsciiKind.MixedCasePunycode,
                                    start: scan_pos,
                                    end: dot_pos,
                                };
                                label_count += 1;
                            }
                            handled_ascii_punycode = true;
                        } else if (fail_fast) {
                            return ProcessInnerResult{
                                passthrough_up_to: 0,
                                is_bidi: false,
                                had_errors: true,
                                domain_len: domain_len,
                                label_count: label_count,
                            };
                        }
                    } else {
                        non_punycode_ascii_label = true;
                    }
                }

                if (!handled_ascii_punycode) {
                    let ai: usize = 0;
                    while (ai < ascii.len) : (ai += 1) {
                        const c = applyAsciiDenyListToPotentiallyUpperCaseAscii(ascii[ai], deny_list);
                        if (c == 0xFFFD) {
                            if (fail_fast) {
                                return ProcessInnerResult{
                                    passthrough_up_to: 0,
                                    is_bidi: false,
                                    had_errors: true,
                                    domain_len: domain_len,
                                    label_count: label_count,
                                };
                            }
                            had_errors = true;
                        }
                        if (domain_len >= domain_buffer.len) {
                            return ProcessInnerResult{
                                passthrough_up_to: 0,
                                is_bidi: false,
                                had_errors: true,
                                domain_len: domain_len,
                                label_count: label_count,
                            };
                        }
                        domain_buffer[domain_len] = c;
                        domain_len += 1;
                    }

                    if (non_punycode_ascii_label) {
                        if (hyphens != Hyphens.Allow
                            && check_hyphens(
                                domain_buffer[current_label_start..domain_len],
                                hyphens == Hyphens.CheckFirstLast,
                                fail_fast,
                                &had_errors,
                            ))
                        {
                            return ProcessInnerResult{
                                passthrough_up_to: 0,
                                is_bidi: false,
                                had_errors: true,
                                domain_len: domain_len,
                                label_count: label_count,
                            };
                        }
                        if (label_count < already_punycode.len) {
                            already_punycode[label_count] = AlreadyAsciiLabel{
                                kind: if (had_errors) AlreadyAsciiKind.Other else AlreadyAsciiKind.MixedCaseAscii,
                                start: scan_pos,
                                end: dot_pos,
                            };
                            label_count += 1;
                        }
                    } else {
                        if (label_count < already_punycode.len) {
                            already_punycode[label_count] = AlreadyAsciiLabel{
                                kind: AlreadyAsciiKind.Other,
                                start: 0,
                                end: 0,
                            };
                            label_count += 1;
                        }
                        let first_needs_mark_check = ascii.len == 0;
                        let needs_contextj_check = non_ascii.len > 0;

                        let norm_buf: [512]u32 = undefined;
                        const norm_len = _.data.mapNormalizeBytes(non_ascii, norm_buf[0..512]);
                        let ni: usize = 0;
                        while (ni <= norm_len) : (ni += 1) {
                            const is_end = ni == norm_len;
                            const mapped_c: u32 = if (is_end)
                                0
                            else
                                applyAsciiDenyListToLowerCasedUnicode(norm_buf[ni], deny_list);

                            if (is_end || mapped_c == ('.' as u32)) {
                                const cur_len = domain_len - current_label_start;
                                if (cur_len >= 4
                                    && domain_buffer[current_label_start] == ('x' as u32)
                                    && domain_buffer[current_label_start + 1] == ('n' as u32)
                                    && domain_buffer[current_label_start + 2] == ('-' as u32)
                                    && domain_buffer[current_label_start + 3] == ('-' as u32))
                                {
                                    let precondition_failed = false;
                                    let pi: usize = current_label_start + 4;
                                    while (pi < domain_len) : (pi += 1) {
                                        if (domain_buffer[pi] >= 0x80) {
                                            if (fail_fast) {
                                                return ProcessInnerResult{
                                                    passthrough_up_to: 0,
                                                    is_bidi: false,
                                                    had_errors: true,
                                                    domain_len: domain_len,
                                                    label_count: label_count,
                                                };
                                            }
                                            had_errors = true;
                                            domain_buffer[pi] = 0xFFFD;
                                            precondition_failed = true;
                                        }
                                    }
                                    if (domain_len > current_label_start
                                        && domain_buffer[domain_len - 1] == ('-' as u32))
                                    {
                                        if (fail_fast) {
                                            return ProcessInnerResult{
                                                passthrough_up_to: 0,
                                                is_bidi: false,
                                                had_errors: true,
                                                domain_len: domain_len,
                                                label_count: label_count,
                                            };
                                        }
                                        had_errors = true;
                                        domain_buffer[domain_len - 1] = 0xFFFD;
                                        precondition_failed = true;
                                    }
                                    if (cur_len - 4 > PUNYCODE_DECODE_MAX_INPUT_LENGTH) {
                                        if (fail_fast) {
                                            return ProcessInnerResult{
                                                passthrough_up_to: 0,
                                                is_bidi: false,
                                                had_errors: true,
                                                domain_len: domain_len,
                                                label_count: label_count,
                                            };
                                        }
                                        had_errors = true;
                                        precondition_failed = true;
                                    }

                                    if (!precondition_failed) {
                                        let decoder = Decoder.init();
                                        let label_buf: [256]u32 = undefined;
                                        const dec_opt = decoder.decodeChars(
                                            domain_buffer[(current_label_start + 4)..domain_len],
                                            false,
                                            label_buf[0..256],
                                        );
                                        if (dec_opt != null) {
                                            first_needs_mark_check = true;
                                            needs_contextj_check = true;
                                            domain_len = current_label_start;
                                            if (_.afterPunycodeDecode(
                                                domain_buffer,
                                                &domain_len,
                                                current_label_start,
                                                label_buf[0..dec_opt.?],
                                                deny_list_deny_dot,
                                                fail_fast,
                                                &had_errors,
                                            )) {
                                                return ProcessInnerResult{
                                                    passthrough_up_to: 0,
                                                    is_bidi: false,
                                                    had_errors: true,
                                                    domain_len: domain_len,
                                                    label_count: label_count,
                                                };
                                            }
                                        } else {
                                            if (fail_fast) {
                                                return ProcessInnerResult{
                                                    passthrough_up_to: 0,
                                                    is_bidi: false,
                                                    had_errors: true,
                                                    domain_len: domain_len,
                                                    label_count: label_count,
                                                };
                                            }
                                            had_errors = true;
                                            domain_buffer[current_label_start] = 0xFFFD;
                                            first_needs_mark_check = false;
                                            needs_contextj_check = false;
                                        }
                                    } else {
                                        first_needs_mark_check = false;
                                        needs_contextj_check = false;
                                    }
                                }

                                if (_.checkLabel(
                                    hyphens,
                                    domain_buffer[current_label_start..domain_len],
                                    fail_fast,
                                    &had_errors,
                                    first_needs_mark_check,
                                    needs_contextj_check,
                                )) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }

                                if (is_end) {
                                    break;
                                }
                                if (domain_len >= domain_buffer.len) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                                domain_buffer[domain_len] = '.' as u32;
                                domain_len += 1;
                                current_label_start = domain_len;
                                first_needs_mark_check = true;
                                needs_contextj_check = true;
                                if (label_count < already_punycode.len) {
                                    already_punycode[label_count] = AlreadyAsciiLabel{
                                        kind: AlreadyAsciiKind.Other,
                                        start: 0,
                                        end: 0,
                                    };
                                    label_count += 1;
                                }
                            } else {
                                if (mapped_c == 0xFFFD) {
                                    if (fail_fast) {
                                        return ProcessInnerResult{
                                            passthrough_up_to: 0,
                                            is_bidi: false,
                                            had_errors: true,
                                            domain_len: domain_len,
                                            label_count: label_count,
                                        };
                                    }
                                    had_errors = true;
                                }
                                if (domain_len >= domain_buffer.len) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: false,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                                domain_buffer[domain_len] = mapped_c;
                                domain_len += 1;
                            }
                        }
                    }
                }
            } else {
                if (label_count < already_punycode.len) {
                    already_punycode[label_count] = AlreadyAsciiLabel{
                        kind: AlreadyAsciiKind.MixedCaseAscii,
                        start: scan_pos,
                        end: dot_pos,
                    };
                    label_count += 1;
                }
            }

            if (dot_pos == domain_name.len) {
                break;
            }
            scan_pos = dot_pos + 1;
        }

        const is_bidi = _.isBidi(domain_buffer[0..domain_len]);
        if (is_bidi) {
            let b_pos: usize = 0;
            while (b_pos <= domain_len) {
                let b_dot = b_pos;
                while (b_dot < domain_len && domain_buffer[b_dot] != ('.' as u32)) {
                    b_dot += 1;
                }
                const lbl_len = b_dot - b_pos;
                if (lbl_len > 0) {
                    const first_bc = _.data.bidiClass(domain_buffer[b_pos]);
                    if (!FIRST_BC_MASK.intersects(bidiClassToMask(first_bc))) {
                        if (fail_fast) {
                            return ProcessInnerResult{
                                passthrough_up_to: 0,
                                is_bidi: true,
                                had_errors: true,
                                domain_len: domain_len,
                                label_count: label_count,
                            };
                        }
                        had_errors = true;
                        domain_buffer[b_pos] = 0xFFFD;
                    } else {
                        const is_ltr = bidiClassIsLtr(first_bc);
                        let end_idx = b_dot;
                        while (end_idx > b_pos + 1) {
                            const last_bc = _.data.bidiClass(domain_buffer[end_idx - 1]);
                            if (bidiClassIsNonspacingMark(last_bc)) {
                                end_idx -= 1;
                                continue;
                            }
                            const last_mask = if (is_ltr) LAST_LTR_MASK else LAST_RTL_MASK;
                            if (!last_mask.intersects(bidiClassToMask(last_bc))) {
                                if (fail_fast) {
                                    return ProcessInnerResult{
                                        passthrough_up_to: 0,
                                        is_bidi: true,
                                        had_errors: true,
                                        domain_len: domain_len,
                                        label_count: label_count,
                                    };
                                }
                                had_errors = true;
                                domain_buffer[end_idx - 1] = 0xFFFD;
                            }

                            if (is_ltr) {
                                let mi: usize = b_pos + 1;
                                while (mi < end_idx - 1) : (mi += 1) {
                                    const bc = _.data.bidiClass(domain_buffer[mi]);
                                    if (!MIDDLE_LTR_MASK.intersects(bidiClassToMask(bc))) {
                                        if (fail_fast) {
                                            return ProcessInnerResult{
                                                passthrough_up_to: 0,
                                                is_bidi: true,
                                                had_errors: true,
                                                domain_len: domain_len,
                                                label_count: label_count,
                                            };
                                        }
                                        had_errors = true;
                                        domain_buffer[mi] = 0xFFFD;
                                    }
                                }
                            } else {
                                let numeral_state = RtlNumeralState.Undecided;
                                let mi: usize = b_pos + 1;
                                while (mi < end_idx - 1) : (mi += 1) {
                                    const bc = _.data.bidiClass(domain_buffer[mi]);
                                    if (!MIDDLE_RTL_MASK.intersects(bidiClassToMask(bc))) {
                                        if (fail_fast) {
                                            return ProcessInnerResult{
                                                passthrough_up_to: 0,
                                                is_bidi: true,
                                                had_errors: true,
                                                domain_len: domain_len,
                                                label_count: label_count,
                                            };
                                        }
                                        had_errors = true;
                                        domain_buffer[mi] = 0xFFFD;
                                    } else if (numeral_state == RtlNumeralState.Undecided) {
                                        if (bidiClassIsEuropeanNumber(bc)) {
                                            numeral_state = RtlNumeralState.European;
                                        } else if (bidiClassIsArabicNumber(bc)) {
                                            numeral_state = RtlNumeralState.Arabic;
                                        }
                                    } else if (numeral_state == RtlNumeralState.European) {
                                        if (bidiClassIsArabicNumber(bc)) {
                                            if (fail_fast) {
                                                return ProcessInnerResult{
                                                    passthrough_up_to: 0,
                                                    is_bidi: true,
                                                    had_errors: true,
                                                    domain_len: domain_len,
                                                    label_count: label_count,
                                                };
                                            }
                                            had_errors = true;
                                            domain_buffer[mi] = 0xFFFD;
                                        }
                                    } else if (numeral_state == RtlNumeralState.Arabic) {
                                        if (bidiClassIsEuropeanNumber(bc)) {
                                            if (fail_fast) {
                                                return ProcessInnerResult{
                                                    passthrough_up_to: 0,
                                                    is_bidi: true,
                                                    had_errors: true,
                                                    domain_len: domain_len,
                                                    label_count: label_count,
                                                };
                                            }
                                            had_errors = true;
                                            domain_buffer[mi] = 0xFFFD;
                                        }
                                    }
                                }
                                if ((numeral_state == RtlNumeralState.European && bidiClassIsArabicNumber(last_bc))
                                    || (numeral_state == RtlNumeralState.Arabic && bidiClassIsEuropeanNumber(last_bc)))
                                {
                                    if (fail_fast) {
                                        return ProcessInnerResult{
                                            passthrough_up_to: 0,
                                            is_bidi: true,
                                            had_errors: true,
                                            domain_len: domain_len,
                                            label_count: label_count,
                                        };
                                    }
                                    had_errors = true;
                                    domain_buffer[end_idx - 1] = 0xFFFD;
                                }
                            }
                            break;
                        }
                    }
                }
                if (b_dot == domain_len) {
                    break;
                }
                b_pos = b_dot + 1;
            }
        }

        return ProcessInnerResult{
            passthrough_up_to: passthrough_up_to,
            is_bidi: is_bidi,
            had_errors: had_errors,
            domain_len: domain_len,
            label_count: label_count,
        };
    }

    /// Validates and NFC-normalizes a decoded Punycode label, verifying round-trip NFC stability.
    /// Returns true if `fail_fast` triggered an immediate abort.
    fn afterPunycodeDecode(
        domain_buffer: []u32,
        domain_len: *usize,
        current_label_start: usize,
        label_buffer: []const u32,
        deny_list_deny_dot: AsciiBitSet,
        fail_fast: bool,
        had_errors: *bool,
    ): bool {
        let norm_buf: [256]u32 = undefined;
        const norm_len = _.data.normalizeValidateChars(label_buffer, norm_buf[0..256]);
        let i: usize = 0;
        while (i < norm_len) : (i += 1) {
            const c = applyAsciiDenyListToLowerCasedUnicode(norm_buf[i], deny_list_deny_dot);
            if (c == 0xFFFD) {
                if (fail_fast) {
                    return true;
                }
                had_errors.* = true;
            }
            if (domain_len.* >= domain_buffer.len) {
                return true;
            }
            domain_buffer[domain_len.*] = c;
            domain_len.* += 1;
        }
        let normalized = domain_buffer[current_label_start..domain_len.*];
        const min_len = if (normalized.len < label_buffer.len) normalized.len else label_buffer.len;
        let diff_found = normalized.len != label_buffer.len;
        let j: usize = 0;
        while (j < min_len) : (j += 1) {
            if (normalized[j] != label_buffer[j]) {
                normalized[j] = 0xFFFD;
                diff_found = true;
                break;
            }
        }
        if (diff_found) {
            if (fail_fast) {
                return true;
            }
            had_errors.* = true;
        }
        return false;
    }

    /// Performs per-label UTS #46 validity checks: hyphens, leading combining mark,
    /// ContextJ joiners (ZWNJ/ZWJ), and Punycode encode length limit.
    fn checkLabel(
        hyphens: Hyphens,
        mut_label: []u32,
        fail_fast: bool,
        had_errors: *bool,
        first_needs_combining_mark_check: bool,
        needs_contextj_check: bool,
    ): bool {
        if (hyphens != Hyphens.Allow
            && check_hyphens(
                mut_label,
                hyphens == Hyphens.CheckFirstLast,
                fail_fast,
                had_errors,
            ))
        {
            return true;
        }

        if (first_needs_combining_mark_check && mut_label.len > 0) {
            if (_.data.isMark(mut_label[0])) {
                if (fail_fast) {
                    return true;
                }
                had_errors.* = true;
                mut_label[0] = 0xFFFD;
            }
        }

        if (needs_contextj_check) {
            let i: usize = 0;
            while (i < mut_label.len) : (i += 1) {
                const c = mut_label[i];
                if (!inInclusiveRangeChar(c, 0x200C, 0x200D)) {
                    continue;
                }
                if (i > 0) {
                    if (_.data.isVirama(mut_label[i - 1])) {
                        continue;
                    }
                } else {
                    if (fail_fast) {
                        return true;
                    }
                    had_errors.* = true;
                    mut_label[i] = 0xFFFD;
                    continue;
                }
                if (c == 0x200D) {
                    // ZWJ only allows the virama rule
                    if (fail_fast) {
                        return true;
                    }
                    had_errors.* = true;
                    mut_label[i] = 0xFFFD;
                    continue;
                }
                // ZWNJ (U+200C): check Left/Dual joining before and Right/Dual joining after
                const has_left = _.hasJoiningBefore(mut_label[0..i], LEFT_OR_DUAL_JOINING_MASK);
                const has_right = _.hasJoiningAfter(mut_label[(i + 1)..mut_label.len], RIGHT_OR_DUAL_JOINING_MASK);
                if (!has_left || !has_right) {
                    if (fail_fast) {
                        return true;
                    }
                    had_errors.* = true;
                    mut_label[i] = 0xFFFD;
                }
            }
        }

        if (!isAsciiChars(mut_label) && mut_label.len > PUNYCODE_ENCODE_MAX_INPUT_LENGTH) {
            if (fail_fast) {
                return true;
            }
            had_errors.* = true;
            mut_label[PUNYCODE_ENCODE_MAX_INPUT_LENGTH] = 0xFFFD;
        }
        return false;
    }

    /// Scans backwards through `head` skipping transparent characters to find a joining character.
    fn hasJoiningBefore(head: []const u32, required_mask: JoiningTypeMask): bool {
        let i = head.len;
        while (i > 0) {
            i -= 1;
            const jt = _.data.joiningType(head[i]);
            if (joiningTypeToMask(jt).intersects(required_mask)) {
                return true;
            }
            if (joiningTypeIsTransparent(jt)) {
                continue;
            }
            return false;
        }
        return false;
    }

    /// Scans forwards through `tail` skipping transparent characters to find a joining character.
    fn hasJoiningAfter(tail: []const u32, required_mask: JoiningTypeMask): bool {
        let i: usize = 0;
        while (i < tail.len) : (i += 1) {
            const jt = _.data.joiningType(tail[i]);
            if (joiningTypeToMask(jt).intersects(required_mask)) {
                return true;
            }
            if (joiningTypeIsTransparent(jt)) {
                continue;
            }
            return false;
        }
        return false;
    }

    /// Returns true if any code point in `buffer` has an RTL Bidi class (`R`, `AL`, `AN`).
    pub fn isBidi(buffer: []const u32): bool {
        let i: usize = 0;
        while (i < buffer.len) : (i += 1) {
            const c = buffer[i];
            if (c < 0x0590) {
                continue;
            }
            if (inInclusiveRangeChar(c, 0x0900, 0xFB1C)) {
                continue;
            }
            if (inInclusiveRangeChar(c, 0x1F000, 0x3FFFF)) {
                continue;
            }
            if (inInclusiveRangeChar(c, 0xFF00, 0x107FF)) {
                continue;
            }
            if (inInclusiveRangeChar(c, 0x11000, 0x1E7FF)) {
                continue;
            }
            if (RTL_MASK.intersects(bidiClassToMask(_.data.bidiClass(c)))) {
                return true;
            }
        }
        return false;
    }
}
