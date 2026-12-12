// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/domain/label.rs, name.rs, lower_name.rs, usage.rs)
// DNS domain names, labels, escaping, RFC 3492 Punycode/IDNA ASCII conversion, RFC 4034 canonical ordering,
// and RFC 1035 wire encoding/decoding with compression pointer support.

import { bytesEq } from "cap:bin";
import { isValidUtf8, decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { ProtoErr, fmtU64Into } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    EncodeMode,
    COMPRESSION_POINTER_MASK,
    MAX_COMPRESSION_OFFSET,
} from "./serialize_binary.cp";

pub const MAX_LABEL_LEN: usize = 63;
pub const MAX_NAME_LEN: usize = 255;
pub const MAX_LABELS: usize = 128;
pub const MAX_POINTER_HOPS: usize = 64;

// RFC 3492 Bootstring parameters for Punycode
const PUNY_BASE: u32 = 36;
const PUNY_TMIN: u32 = 1;
const PUNY_TMAX: u32 = 26;
const PUNY_SKEW: u32 = 38;
const PUNY_DAMP: u32 = 700;
const PUNY_INITIAL_BIAS: u32 = 72;
const PUNY_INITIAL_N: u32 = 128;

/// Convert ASCII uppercase letter to lowercase.
pub fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

/// Convert ASCII lowercase letter to uppercase.
pub fn toAsciiUpper(b: u8): u8 {
    if (b >= 'a' && b <= 'z') {
        return b - 32;
    }
    return b;
}

/// Check if a byte is an ASCII alphanumeric character.
pub fn isAsciiAlnum(b: u8): bool {
    return (b >= 'a' && b <= 'z')
        || (b >= 'A' && b <= 'Z')
        || (b >= '0' && b <= '9');
}

/// Check if a byte is a printable ASCII character that does not require escaping in DNS presentation format.
pub fn isSafeLabelChar(b: u8): bool {
    if (b < 0x21 || b > 0x7E) {
        return false;
    }
    if (b == '.' || b == '\\' || b == '"' || b == ';' || b == '(' || b == ')' || b == '@') {
        return false;
    }
    return true;
}

/// Check if a slice contains only ASCII bytes (0x00..=0x7F).
pub fn isAllAscii(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        if (bytes[i] > 0x7F) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// FNV-1a 64-bit hash over bytes with ASCII case folding.
pub fn fnv1aIgnoreCase(bytes: []const u8, seed: u64): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < bytes.len) {
        h = h ^ (toAsciiLower(bytes[i]) as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}

fn punyAdapt(delta_in: u32, num_points: u32, first_time: bool): u32 {
    let delta = if (first_time) delta_in / PUNY_DAMP else delta_in / 2;
    delta = delta + (delta / num_points);
    let k: u32 = 0;
    while (delta > ((PUNY_BASE - PUNY_TMIN) * PUNY_TMAX) / 2) {
        delta = delta / (PUNY_BASE - PUNY_TMIN);
        k += PUNY_BASE;
    }
    return k + (((PUNY_BASE - PUNY_TMIN + 1) * delta) / (delta + PUNY_SKEW));
}

fn punyEncodeDigit(d: u32): u8 {
    if (d < 26) {
        return ('a' as u8) + (d as u8);
    }
    return ('0' as u8) + ((d - 26) as u8);
}

fn punyDecodeDigit(b: u8): u32? {
    if (b >= 'a' && b <= 'z') { return (b - 'a') as u32; }
    if (b >= 'A' && b <= 'Z') { return (b - 'A') as u32; }
    if (b >= '0' && b <= '9') { return (b - '0' + 26) as u32; }
    return null;
}

/// Encode a UTF-8 Unicode label to RFC 3492 Punycode (without `xn--` prefix).
pub fn punycodeEncode(utf8_input: []const u8, dst: []u8): ProtoErr![]const u8 {
    if (!isValidUtf8(utf8_input)) {
        return error.Utf8;
    }
    let codepoints: [128]u32 = [0; 128];
    let cp_count: usize = 0;
    let off: usize = 0;
    while (off < utf8_input.len) {
        const dc = decodeCodepoint(utf8_input, off);
        if (!dc.valid || dc.len == 0) {
            return error.Utf8;
        }
        if (cp_count >= 128) {
            return error.LabelBytesTooLong;
        }
        let cp = dc.codepoint;
        if (cp >= 'A' && cp <= 'Z') {
            cp = cp + 32;
        }
        codepoints[cp_count] = cp;
        cp_count += 1;
        off += dc.len;
    }

    let out_len: usize = 0;
    let i: usize = 0;
    while (i < cp_count) {
        if (codepoints[i] < 0x80) {
            if (out_len >= dst.len) { return error.LabelBytesTooLong; }
            dst[out_len] = codepoints[i] as u8;
            out_len += 1;
        }
        i += 1;
    }

    const basic_count = out_len;
    let handled = basic_count;
    if (basic_count > 0) {
        if (out_len >= dst.len) { return error.LabelBytesTooLong; }
        dst[out_len] = '-';
        out_len += 1;
    }

    let n: u32 = PUNY_INITIAL_N;
    let delta: u32 = 0;
    let bias: u32 = PUNY_INITIAL_BIAS;

    while (handled < cp_count) {
        let m: u32 = 0xFFFFFFFF;
        let j: usize = 0;
        while (j < cp_count) {
            if (codepoints[j] >= n && codepoints[j] < m) {
                m = codepoints[j];
            }
            j += 1;
        }
        const diff = m - n;
        const step = (handled as u32) + 1;
        if (diff > (0xFFFFFFFF - delta) / step) {
            return error.Overflow;
        }
        delta += diff * step;
        n = m;

        j = 0;
        while (j < cp_count) {
            const c = codepoints[j];
            if (c < n) {
                delta += 1;
                if (delta == 0) { return error.Overflow; }
            } else if (c == n) {
                let q = delta;
                let k: u32 = PUNY_BASE;
                while (true) {
                    const t: u32 = if (k <= bias)
                        PUNY_TMIN
                    else if (k >= bias + PUNY_TMAX)
                        PUNY_TMAX
                    else
                        k - bias;
                    if (q < t) {
                        break;
                    }
                    const digit = t + ((q - t) % (PUNY_BASE - t));
                    if (out_len >= dst.len) { return error.LabelBytesTooLong; }
                    dst[out_len] = punyEncodeDigit(digit);
                    out_len += 1;
                    q = (q - t) / (PUNY_BASE - t);
                    k += PUNY_BASE;
                }
                if (out_len >= dst.len) { return error.LabelBytesTooLong; }
                dst[out_len] = punyEncodeDigit(q);
                out_len += 1;
                bias = punyAdapt(delta, (handled as u32) + 1, handled == basic_count);
                delta = 0;
                handled += 1;
            }
            j += 1;
        }
        delta += 1;
        n += 1;
    }
    return dst[0..out_len];
}

/// Decode an RFC 3492 Punycode label (without `xn--` prefix) to UTF-8 bytes.
pub fn punycodeDecode(puny_input: []const u8, dst: []u8): ProtoErr![]const u8 {
    let output_cps: [128]u32 = [0; 128];
    let out_cp_len: usize = 0;

    let last_dash: usize? = null;
    let i: usize = 0;
    while (i < puny_input.len) {
        if (puny_input[i] == '-') {
            last_dash = i;
        }
        i += 1;
    }

    let idx: usize = 0;
    if (dash_pos := last_dash) {
        let j: usize = 0;
        while (j < dash_pos) {
            if (puny_input[j] >= 0x80 || out_cp_len >= 128) {
                return error.InvalidLabel;
            }
            output_cps[out_cp_len] = puny_input[j] as u32;
            out_cp_len += 1;
            j += 1;
        }
        idx = dash_pos + 1;
    }

    let n: u32 = PUNY_INITIAL_N;
    let pos: u32 = 0;
    let bias: u32 = PUNY_INITIAL_BIAS;

    while (idx < puny_input.len) {
        const old_pos = pos;
        let w: u32 = 1;
        let k: u32 = PUNY_BASE;
        while (true) {
            if (idx >= puny_input.len) {
                return error.InvalidLabel;
            }
            const digit = punyDecodeDigit(puny_input[idx]) ?? return error.InvalidLabel;
            idx += 1;
            if (digit > (0xFFFFFFFF - pos) / w) {
                return error.Overflow;
            }
            pos += digit * w;
            const t: u32 = if (k <= bias)
                PUNY_TMIN
            else if (k >= bias + PUNY_TMAX)
                PUNY_TMAX
            else
                k - bias;
            if (digit < t) {
                break;
            }
            if (w > 0xFFFFFFFF / (PUNY_BASE - t)) {
                return error.Overflow;
            }
            w *= (PUNY_BASE - t);
            k += PUNY_BASE;
        }

        const next_len = (out_cp_len as u32) + 1;
        bias = punyAdapt(pos - old_pos, next_len, old_pos == 0);
        if (pos / next_len > 0xFFFFFFFF - n) {
            return error.Overflow;
        }
        n += pos / next_len;
        pos = pos % next_len;

        if (out_cp_len >= 128) {
            return error.LabelBytesTooLong;
        }
        // Insert n at output_cps[pos]
        let shift = out_cp_len;
        while (shift > (pos as usize)) {
            output_cps[shift] = output_cps[shift - 1];
            shift -= 1;
        }
        output_cps[pos as usize] = n;
        out_cp_len += 1;
        pos += 1;
    }

    let dst_len: usize = 0;
    let k_idx: usize = 0;
    while (k_idx < out_cp_len) {
        let enc_buf: [4]u8 = [0; 4];
        const written = encodeCodepoint(output_cps[k_idx], enc_buf[0..4]);
        if (written == 0 || dst_len + written > dst.len) {
            return error.BufferTooSmall;
        }
        let m: usize = 0;
        while (m < written) {
            dst[dst_len + m] = enc_buf[m];
            m += 1;
        }
        dst_len += written;
        k_idx += 1;
    }
    return dst[0..dst_len];
}

/// A single DNS domain label (1..=63 octets).
@[Copy, Clone, Debug]
pub struct Label {
    data: [MAX_LABEL_LEN]u8 = [0; MAX_LABEL_LEN];
    length: u8 = 0;

    /// Construct a label directly from raw wire bytes (1..=63 bytes).
    pub static fn fromRawBytes(bytes: []const u8): ProtoErr!Label {
        if (bytes.len == 0) {
            return error.InvalidLabel;
        }
        if (bytes.len > MAX_LABEL_LEN) {
            return error.LabelBytesTooLong;
        }
        let lbl = Label { length: bytes.len as u8 };
        let i: usize = 0;
        while (i < bytes.len) {
            lbl.data[i] = bytes[i];
            i += 1;
        }
        return lbl;
    }

    /// Construct a label from an ASCII string (rejecting non-ASCII or empty/too-long labels).
    pub static fn fromAscii(s: []const u8): ProtoErr!Label {
        if (!isAllAscii(s)) {
            return error.InvalidCharacter;
        }
        return Label.fromRawBytes(s);
    }

    /// Construct a label from a UTF-8 string, converting non-ASCII labels to IDNA `xn--` Punycode.
    pub static fn fromUtf8(s: []const u8): ProtoErr!Label {
        if (s.len == 0) {
            return error.InvalidLabel;
        }
        if (isAllAscii(s)) {
            return Label.fromRawBytes(s);
        }
        let puny_buf: [MAX_LABEL_LEN]u8 = [0; MAX_LABEL_LEN];
        puny_buf[0] = 'x';
        puny_buf[1] = 'n';
        puny_buf[2] = '-';
        puny_buf[3] = '-';
        const encoded = punycodeEncode(s, puny_buf[4..MAX_LABEL_LEN])?;
        return Label.fromRawBytes(puny_buf[0..(4 + encoded.len)]);
    }

    /// Parse a presentation-format label supporting `\DDD` decimal escapes and `\X` escapes.
    pub static fn fromStrWithEscapes(s: []const u8): ProtoErr!Label {
        let out: [MAX_LABEL_LEN]u8 = [0; MAX_LABEL_LEN];
        let out_len: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            if (out_len >= MAX_LABEL_LEN) {
                return error.LabelBytesTooLong;
            }
            if (s[i] == '\\') {
                if (i + 1 >= s.len) {
                    return error.InvalidEscape;
                }
                const next = s[i + 1];
                if (next >= '0' && next <= '9') {
                    if (i + 3 >= s.len) {
                        return error.InvalidEscape;
                    }
                    const d0 = s[i + 1];
                    const d1 = s[i + 2];
                    const d2 = s[i + 3];
                    if (d1 < '0' || d1 > '9' || d2 < '0' || d2 > '9') {
                        return error.InvalidEscape;
                    }
                    const val: u16 = ((d0 - '0') as u16) * 100
                        + ((d1 - '0') as u16) * 10
                        + ((d2 - '0') as u16);
                    if (val > 255) {
                        return error.InvalidEscape;
                    }
                    out[out_len] = val as u8;
                    out_len += 1;
                    i += 4;
                } else {
                    out[out_len] = next;
                    out_len += 1;
                    i += 2;
                }
            } else {
                out[out_len] = s[i];
                out_len += 1;
                i += 1;
            }
        }
        return Label.fromRawBytes(out[0..out_len]);
    }

    pub fn asBytes(): []const u8 {
        return _.data[0..(_.length as usize)];
    }

    pub fn len(): usize {
        return _.length as usize;
    }

    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    pub fn isWildcard(): bool {
        return _.length == 1 && _.data[0] == '*';
    }

    pub fn isUnderscore(): bool {
        return _.length > 0 && _.data[0] == '_';
    }

    pub fn isAscii(): bool {
        return isAllAscii(_.asBytes());
    }

    pub fn isPunycode(): bool {
        if (_.length < 4) {
            return false;
        }
        return toAsciiLower(_.data[0]) == 'x'
            && toAsciiLower(_.data[1]) == 'n'
            && _.data[2] == '-'
            && _.data[3] == '-';
    }

    pub fn toLowercase(): Label {
        let out = Label { length: _.length };
        let i: usize = 0;
        while (i < (_.length as usize)) {
            out.data[i] = toAsciiLower(_.data[i]);
            i += 1;
        }
        return out;
    }

    pub fn eqExact(other: Label): bool {
        return bytesEq(_.asBytes(), other.asBytes());
    }

    pub fn eqIgnoreCase(other: Label): bool {
        if (_.length != other.length) {
            return false;
        }
        let i: usize = 0;
        while (i < (_.length as usize)) {
            if (toAsciiLower(_.data[i]) != toAsciiLower(other.data[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Canonical DNS label comparison (RFC 4034 §6.1: case-insensitive ASCII byte order).
    pub fn cmpCanonical(other: Label): i32 {
        const min_len = if (_.length < other.length) (_.length as usize) else (other.length as usize);
        let i: usize = 0;
        while (i < min_len) {
            const a = toAsciiLower(_.data[i]);
            const b = toAsciiLower(other.data[i]);
            if (a < b) { return -1; }
            if (a > b) { return 1; }
            i += 1;
        }
        if (_.length < other.length) { return -1; }
        if (_.length > other.length) { return 1; }
        return 0;
    }

    pub fn hashIgnoreCase(): u64 {
        return fnv1aIgnoreCase(_.asBytes(), 0xcbf29ce484222325);
    }

    /// Format the label into `dst` with RFC 1035 §5.1 escaping for special/non-printable bytes.
    pub fn formatEscapedInto(dst: []u8): ProtoErr![]const u8 {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < (_.length as usize)) {
            const b = _.data[i];
            if (isSafeLabelChar(b)) {
                if (pos >= dst.len) { return error.BufferTooSmall; }
                dst[pos] = b;
                pos += 1;
            } else if (b == '.' || b == '\\' || b == '"' || b == ';' || b == '(' || b == ')' || b == '@') {
                if (pos + 2 > dst.len) { return error.BufferTooSmall; }
                dst[pos] = '\\';
                dst[pos + 1] = b;
                pos += 2;
            } else {
                if (pos + 4 > dst.len) { return error.BufferTooSmall; }
                dst[pos] = '\\';
                dst[pos + 1] = ('0' as u8) + (b / 100);
                dst[pos + 2] = ('0' as u8) + ((b / 10) % 10);
                dst[pos + 3] = ('0' as u8) + (b % 10);
                pos += 4;
            }
            i += 1;
        }
        return dst[0..pos];
    }
}

/// Iterator over labels in a `Name` (from leftmost/most-specific to rightmost/TLD).
@[Copy, Clone, Debug]
pub struct NameLabelIter {
    name: Name;
    index: usize = 0;

    pub fn next(*_): Label? {
        if (_.index >= (_.name.label_count as usize)) {
            return null;
        }
        const lbl = _.name.labelAt(_.index);
        _.index += 1;
        return lbl;
    }

    pub fn remaining(): usize {
        if (_.index >= (_.name.label_count as usize)) {
            return 0;
        }
        return (_.name.label_count as usize) - _.index;
    }
}

/// DNS Domain Name (RFC 1035 / RFC 4034), stored in a compact value-type buffer.
/// `label_data` stores concatenated raw label bytes without length prefixes,
/// and `label_ends[i]` stores the exclusive end offset of label `i` in `label_data`.
@[Copy, Clone, Debug]
pub struct Name {
    label_data: [MAX_NAME_LEN]u8 = [0; MAX_NAME_LEN];
    label_ends: [MAX_LABELS]u8 = [0; MAX_LABELS];
    label_count: u8 = 0;
    data_len: u16 = 0;
    is_fqdn: bool = false;

    /// Create an empty relative `Name`.
    pub static fn new(): Name {
        return Name { is_fqdn: false };
    }

    /// Create the root DNS domain `.`.
    pub static fn root(): Name {
        return Name { is_fqdn: true };
    }

    /// Parse a domain name from ASCII presentation format.
    pub static fn fromAscii(s: []const u8): ProtoErr!Name {
        return Name.parseInternal(s, null, false);
    }

    /// Parse a domain name from UTF-8 presentation format (converting non-ASCII labels via Punycode).
    pub static fn fromUtf8(s: []const u8): ProtoErr!Name {
        return Name.parseInternal(s, null, true);
    }

    /// Parse a domain name from presentation format (UTF-8 aware).
    pub static fn fromStr(s: []const u8): ProtoErr!Name {
        return Name.parseInternal(s, null, true);
    }

    /// Parse a domain name from presentation format with an optional `$ORIGIN` for relative names.
    pub static fn parse(s: []const u8, origin: Name?): ProtoErr!Name {
        return Name.parseInternal(s, origin, true);
    }

    static fn parseInternal(s: []const u8, origin: Name?, allow_utf8: bool): ProtoErr!Name {
        if (s.len == 0) {
            if (orig := origin) {
                return orig;
            }
            return Name.new();
        }
        if (s.len == 1 && s[0] == '.') {
            return Name.root();
        }
        if (s.len == 1 && s[0] == '@') {
            if (orig := origin) {
                return orig;
            }
            return error.MissingOrigin;
        }

        let name = Name.new();
        let label_buf: [256]u8 = [0; 256];
        let label_len: usize = 0;
        let i: usize = 0;
        let ended_with_dot = false;
        let had_escape = false;

        while (i < s.len) {
            const ch = s[i];
            if (ch == '\\') {
                had_escape = true;
                if (i + 1 >= s.len) {
                    return error.InvalidEscape;
                }
                const next = s[i + 1];
                if (next >= '0' && next <= '9') {
                    if (i + 3 >= s.len) {
                        return error.InvalidEscape;
                    }
                    const d0 = s[i + 1];
                    const d1 = s[i + 2];
                    const d2 = s[i + 3];
                    if (d1 < '0' || d1 > '9' || d2 < '0' || d2 > '9') {
                        return error.InvalidEscape;
                    }
                    const val: u16 = ((d0 - '0') as u16) * 100
                        + ((d1 - '0') as u16) * 10
                        + ((d2 - '0') as u16);
                    if (val > 255) {
                        return error.InvalidEscape;
                    }
                    if (label_len >= MAX_LABEL_LEN) {
                        return error.LabelBytesTooLong;
                    }
                    label_buf[label_len] = val as u8;
                    label_len += 1;
                    i += 4;
                } else {
                    if (label_len >= MAX_LABEL_LEN) {
                        return error.LabelBytesTooLong;
                    }
                    label_buf[label_len] = next;
                    label_len += 1;
                    i += 2;
                }
            } else if (ch == '.') {
                if (label_len == 0) {
                    return error.InvalidName;
                }
                const lbl = if (!had_escape && allow_utf8 && !isAllAscii(label_buf[0..label_len]))
                    Label.fromUtf8(label_buf[0..label_len])?
                else if (!allow_utf8 && !isAllAscii(label_buf[0..label_len]))
                    return error.InvalidCharacter
                else
                    Label.fromRawBytes(label_buf[0..label_len])?;
                name.appendLabel(lbl)?;
                label_len = 0;
                had_escape = false;
                if (i + 1 == s.len) {
                    ended_with_dot = true;
                }
                i += 1;
            } else {
                if (label_len >= 255) {
                    return error.LabelBytesTooLong;
                }
                label_buf[label_len] = ch;
                label_len += 1;
                i += 1;
            }
        }

        if (label_len > 0) {
            const lbl = if (!had_escape && allow_utf8 && !isAllAscii(label_buf[0..label_len]))
                Label.fromUtf8(label_buf[0..label_len])?
            else if (!allow_utf8 && !isAllAscii(label_buf[0..label_len]))
                return error.InvalidCharacter
            else
                Label.fromRawBytes(label_buf[0..label_len])?;
            name.appendLabel(lbl)?;
        }

        if (ended_with_dot) {
            name.is_fqdn = true;
        } else if (orig := origin) {
            name.appendName(orig)?;
        }
        return name;
    }

    /// Construct a `Name` from a slice of `Label`s.
    pub static fn fromLabels(labels: []const Label, fqdn: bool): ProtoErr!Name {
        let name = Name.new();
        let i: usize = 0;
        while (i < labels.len) {
            name.appendLabel(labels[i])?;
            i += 1;
        }
        name.is_fqdn = fqdn;
        return name;
    }

    /// Construct a `Name` from uncompressed DNS wire bytes.
    pub static fn fromWireBytes(wire: []const u8): ProtoErr!Name {
        let decoder = BinDecoder.init(wire);
        return Name.read(*decoder);
    }

    /// Construct a reverse-lookup IPv4 PTR name (`d.c.b.a.in-addr.arpa.`).
    pub static fn fromIpv4Reverse(octets: [4]u8): ProtoErr!Name {
        let buf: [64]u8 = [0; 64];
        let pos: usize = 0;
        let idx: usize = 4;
        while (idx > 0) {
            idx -= 1;
            pos = fmtU64Into(buf[0..64], pos, octets[idx] as u64);
            buf[pos] = '.';
            pos += 1;
        }
        const suffix = "in-addr.arpa.";
        let j: usize = 0;
        while (j < suffix.len) {
            buf[pos] = suffix[j];
            pos += 1;
            j += 1;
        }
        return Name.fromAscii(buf[0..pos]);
    }

    /// Construct a reverse-lookup IPv6 PTR name (`...ip6.arpa.`).
    pub static fn fromIpv6Reverse(octets: [16]u8): ProtoErr!Name {
        const hex = "0123456789abcdef";
        let buf: [96]u8 = [0; 96];
        let pos: usize = 0;
        let idx: usize = 16;
        while (idx > 0) {
            idx -= 1;
            const b = octets[idx];
            buf[pos] = hex[(b & 0x0F) as usize];
            pos += 1;
            buf[pos] = '.';
            pos += 1;
            buf[pos] = hex[(b >> 4) as usize];
            pos += 1;
            buf[pos] = '.';
            pos += 1;
        }
        const suffix = "ip6.arpa.";
        let j: usize = 0;
        while (j < suffix.len) {
            buf[pos] = suffix[j];
            pos += 1;
            j += 1;
        }
        return Name.fromAscii(buf[0..pos]);
    }

    pub fn numLabels(): usize {
        return _.label_count as usize;
    }

    /// Total wire-format length in bytes (each label has 1 length byte + data bytes, plus 1 root 0 byte).
    pub fn wireLen(): usize {
        return (_.data_len as usize) + (_.label_count as usize) + 1;
    }

    pub fn isEmpty(): bool {
        return _.label_count == 0;
    }

    pub fn isRoot(): bool {
        return _.label_count == 0 && _.is_fqdn;
    }

    pub fn isFqdn(): bool {
        return _.is_fqdn;
    }

    pub fn setFqdn(*_, fqdn: bool) {
        _.is_fqdn = fqdn;
    }

    pub fn isWildcard(): bool {
        if (_.label_count == 0) {
            return false;
        }
        if (first := _.labelBytesAt(0)) {
            return first.len == 1 && first[0] == '*';
        }
        return false;
    }

    pub fn isLocalhost(): bool {
        if (_.label_count != 1) {
            return false;
        }
        if (first := _.labelAt(0)) {
            const lh = Label.fromRawBytes("localhost") catch return false;
            return first.eqIgnoreCase(lh);
        }
        return false;
    }

    /// Return raw byte slice for label `idx` (0 = leftmost label).
    pub fn labelBytesAt(idx: usize): ([]const u8)? {
        if (idx >= (_.label_count as usize)) {
            return null;
        }
        const start: usize = if (idx == 0) 0 else (_.label_ends[idx - 1] as usize);
        const end: usize = _.label_ends[idx] as usize;
        return _.label_data[start..end];
    }

    /// Return `Label` at `idx` (0 = leftmost label).
    pub fn labelAt(idx: usize): Label? {
        const bytes = _.labelBytesAt(idx) ?? return null;
        return Label.fromRawBytes(bytes) catch return null;
    }

    /// Return an iterator over all labels from leftmost to rightmost.
    pub fn iter(): NameLabelIter {
        return NameLabelIter {
            name: _,
            index: 0,
        };
    }

    /// Append a `Label` to the right (parent) side of this name.
    pub fn appendLabel(*_, label: Label): ProtoErr!void {
        return _.appendLabelBytes(label.asBytes());
    }

    /// Append raw label bytes to the right side of this name.
    pub fn appendLabelBytes(*_, bytes: []const u8): ProtoErr!void {
        if (bytes.len == 0) {
            return error.InvalidLabel;
        }
        if (bytes.len > MAX_LABEL_LEN) {
            return error.LabelBytesTooLong;
        }
        if ((_.label_count as usize) >= MAX_LABELS) {
            return error.DomainNameTooLong;
        }
        const new_wire_len = _.wireLen() + 1 + bytes.len;
        if (new_wire_len > MAX_NAME_LEN) {
            return error.DomainNameTooLong;
        }
        const start = _.data_len as usize;
        let i: usize = 0;
        while (i < bytes.len) {
            _.label_data[start + i] = bytes[i];
            i += 1;
        }
        const new_end = start + bytes.len;
        _.label_ends[_.label_count as usize] = new_end as u8;
        _.label_count += 1;
        _.data_len = new_end as u16;
    }

    /// Prepend a `Label` to the left (child) side of this name.
    pub fn prependLabel(*_, label: Label): ProtoErr!void {
        let built = Name.new();
        built.appendLabel(label)?;
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (lb := _.labelBytesAt(i)) {
                built.appendLabelBytes(lb)?;
            }
            i += 1;
        }
        built.is_fqdn = _.is_fqdn;
        _.* = built;
    }

    /// Append another `Name` (e.g., an `$ORIGIN`) to this name.
    pub fn appendName(*_, other: Name): ProtoErr!void {
        let i: usize = 0;
        while (i < (other.label_count as usize)) {
            if (lb := other.labelBytesAt(i)) {
                _.appendLabelBytes(lb)?;
            }
            i += 1;
        }
        if (other.is_fqdn) {
            _.is_fqdn = true;
        }
    }

    /// Return a new `Name` with `other` appended (domain concatenation).
    pub fn appendDomain(other: Name): ProtoErr!Name {
        let copy = _;
        copy.appendName(other)?;
        return copy;
    }

    /// Return the parent domain name (drops the leftmost label; root returns root).
    pub fn baseName(): Name {
        if (_.label_count <= 1) {
            return Name { is_fqdn: _.is_fqdn };
        }
        let parent = Name { is_fqdn: _.is_fqdn };
        let i: usize = 1;
        while (i < (_.label_count as usize)) {
            if (lb := _.labelBytesAt(i)) {
                parent.appendLabelBytes(lb) catch break;
            }
            i += 1;
        }
        return parent;
    }

    /// Trim this name to keep only the rightmost `num_labels` labels.
    pub fn trimTo(num_labels: usize): Name {
        if (num_labels >= (_.label_count as usize)) {
            return _;
        }
        if (num_labels == 0) {
            return Name { is_fqdn: _.is_fqdn };
        }
        let trimmed = Name { is_fqdn: _.is_fqdn };
        const skip = (_.label_count as usize) - num_labels;
        let i = skip;
        while (i < (_.label_count as usize)) {
            if (lb := _.labelBytesAt(i)) {
                trimmed.appendLabelBytes(lb) catch break;
            }
            i += 1;
        }
        return trimmed;
    }

    /// Convert this name to a wildcard name by replacing the leftmost label with `*`.
    pub fn intoWildcard(): ProtoErr!Name {
        let wc = Name { is_fqdn: _.is_fqdn };
        wc.appendLabelBytes("*")?;
        let i: usize = 1;
        while (i < (_.label_count as usize)) {
            if (lb := _.labelBytesAt(i)) {
                wc.appendLabelBytes(lb)?;
            }
            i += 1;
        }
        return wc;
    }

    /// Prepend `*` to form `*.this.name`.
    pub fn prependWildcard(): ProtoErr!Name {
        let wc = _;
        const star = Label.fromRawBytes("*")?;
        wc.prependLabel(star)?;
        return wc;
    }

    /// Returns true if `_` is the zone (same name or ancestor suffix) of `other`.
    pub fn zoneOf(other: Name): bool {
        if (_.label_count > other.label_count) {
            return false;
        }
        const offset = (other.label_count as usize) - (_.label_count as usize);
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            const a = _.labelAt(i) ?? return false;
            const b = other.labelAt(offset + i) ?? return false;
            if (!a.eqIgnoreCase(b)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if `_` is a strict parent/ancestor of `child`.
    pub fn isStrictParentOf(child: Name): bool {
        return _.label_count < child.label_count && _.zoneOf(child);
    }

    /// Return a new `Name` with all ASCII uppercase letters lowered.
    pub fn toLowercase(): Name {
        let out = _;
        let i: usize = 0;
        while (i < (out.data_len as usize)) {
            out.label_data[i] = toAsciiLower(out.label_data[i]);
            i += 1;
        }
        return out;
    }

    /// Convert to a `LowerName`.
    pub fn toLower(): LowerName {
        return LowerName.from(_);
    }

    /// Case-insensitive DNS equality (RFC 1035 §2.3.3).
    pub fn eqIgnoreCase(other: Name): bool {
        if (_.label_count != other.label_count || _.data_len != other.data_len) {
            return false;
        }
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (_.label_ends[i] != other.label_ends[i]) {
                return false;
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < (_.data_len as usize)) {
            if (toAsciiLower(_.label_data[j]) != toAsciiLower(other.label_data[j])) {
                return false;
            }
            j += 1;
        }
        return true;
    }

    /// Case-insensitive DNS equality alias.
    pub fn equals(other: Name): bool {
        return _.eqIgnoreCase(other);
    }

    /// Exact byte-for-byte equality including case and FQDN flag.
    pub fn eqExact(other: Name): bool {
        if (_.label_count != other.label_count || _.data_len != other.data_len || _.is_fqdn != other.is_fqdn) {
            return false;
        }
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (_.label_ends[i] != other.label_ends[i]) {
                return false;
            }
            i += 1;
        }
        return bytesEq(_.label_data[0..(_.data_len as usize)], other.label_data[0..(other.data_len as usize)]);
    }

    /// RFC 4034 §6.1 Canonical DNS Name Order (right-to-left label comparison, ASCII lowercase).
    pub fn cmpCanonical(other: Name): i32 {
        let a_idx = _.label_count as usize;
        let b_idx = other.label_count as usize;
        while (a_idx > 0 && b_idx > 0) {
            a_idx -= 1;
            b_idx -= 1;
            const la = _.labelAt(a_idx) ?? Label {};
            const lb = other.labelAt(b_idx) ?? Label {};
            const cmp = la.cmpCanonical(lb);
            if (cmp != 0) {
                return cmp;
            }
        }
        if (a_idx < b_idx) { return -1; }
        if (a_idx > b_idx) { return 1; }
        return 0;
    }

    /// Case-insensitive hash suitable for hash tables.
    pub fn hashIgnoreCase(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (lb := _.labelBytesAt(i)) {
                h = h ^ (lb.len as u64);
                h = h *% 0x100000001b3;
                h = fnv1aIgnoreCase(lb, h);
            }
            i += 1;
        }
        return h;
    }

    /// Encode this name's suffix starting from label `start_label` into uncompressed wire bytes in `dst`.
    pub fn suffixWireInto(start_label: usize, dst: []u8, canonical: bool): ProtoErr![]const u8 {
        let pos: usize = 0;
        let i = start_label;
        while (i < (_.label_count as usize)) {
            const lb = _.labelBytesAt(i) ?? return error.InvalidName;
            if (pos + 1 + lb.len > dst.len) {
                return error.BufferTooSmall;
            }
            dst[pos] = lb.len as u8;
            pos += 1;
            let j: usize = 0;
            while (j < lb.len) {
                dst[pos] = if (canonical) toAsciiLower(lb[j]) else lb[j];
                pos += 1;
                j += 1;
            }
            i += 1;
        }
        if (pos >= dst.len) {
            return error.BufferTooSmall;
        }
        dst[pos] = 0;
        pos += 1;
        return dst[0..pos];
    }

    /// Encode the full uncompressed wire form into `dst`.
    pub fn toWireBuf(dst: []u8, canonical: bool): ProtoErr![]const u8 {
        return _.suffixWireInto(0, dst, canonical);
    }

    /// Emit this name to a `BinEncoder` (uses RFC 1035 compression unless `Signing` or `canonical` mode).
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return _.emitAsCanonical(encoder, encoder.isCanonicalNames());
    }

    /// Emit this name to a `BinEncoder`, explicitly controlling canonical (uncompressed lowercase) mode.
    pub fn emitAsCanonical(encoder: *BinEncoder, canonical: bool): ProtoErr!void {
        const use_compression = !canonical && !encoder.isSigning();
        let suffix_buf: [MAX_NAME_LEN]u8 = [0; MAX_NAME_LEN];

        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (use_compression) {
                const suffix_wire = _.suffixWireInto(i, suffix_buf[0..MAX_NAME_LEN], false)?;
                if (ptr_off := encoder.findNamePointer(suffix_wire)) {
                    return encoder.emitCompressionPointer(ptr_off);
                }
                const current_off = encoder.getOffset();
                if (current_off <= MAX_COMPRESSION_OFFSET) {
                    encoder.registerNamePointer(current_off, suffix_wire)?;
                }
            }
            const lb = _.labelBytesAt(i) ?? return error.InvalidName;
            if (canonical) {
                encoder.emit(lb.len as u8)?;
                let j: usize = 0;
                while (j < lb.len) {
                    encoder.emit(toAsciiLower(lb[j]))?;
                    j += 1;
                }
            } else {
                encoder.emit(lb.len as u8)?;
                encoder.emitVec(lb)?;
            }
            i += 1;
        }
        return encoder.emit(0);
    }

    /// Decode a DNS wire-encoded domain name from `decoder`, safely following RFC 1035 compression pointers.
    pub static fn read(decoder: *BinDecoder): ProtoErr!Name {
        let name = Name.new();
        name.is_fqdn = true;
        let cur_dec = decoder.*;
        let jumped = false;
        let resume_index: usize = 0;
        let hops: usize = 0;
        let min_ptr_target: usize = cur_dec.getIndex();
        let wire_total: usize = 0;

        while (true) {
            const label_pos = cur_dec.getIndex();
            const len_byte = (cur_dec.pop()?).unverified();

            if (len_byte == 0) {
                wire_total += 1;
                if (wire_total > MAX_NAME_LEN) {
                    return error.DomainNameTooLong;
                }
                if (!jumped) {
                    resume_index = cur_dec.getIndex();
                }
                break;
            }

            const high_bits = len_byte & COMPRESSION_POINTER_MASK;
            if (high_bits == COMPRESSION_POINTER_MASK) {
                const low_byte = (cur_dec.pop()?).unverified();
                const ptr_offset: usize = (((len_byte & 0x3F) as usize) << 8) | (low_byte as usize);
                if (!jumped) {
                    resume_index = cur_dec.getIndex();
                    jumped = true;
                }
                // RFC 1035 §4.1.4: pointer MUST point strictly prior to the current label to prevent loops.
                if (ptr_offset >= label_pos || ptr_offset >= min_ptr_target) {
                    return error.PointerNotPriorToLabel;
                }
                hops += 1;
                if (hops > MAX_POINTER_HOPS) {
                    return error.CompressionLoop;
                }
                min_ptr_target = ptr_offset;
                cur_dec = cur_dec.cloneAt(ptr_offset)?;
            } else if (high_bits == 0) {
                const label_len = len_byte as usize;
                wire_total += 1 + label_len;
                if (wire_total > MAX_NAME_LEN) {
                    return error.DomainNameTooLong;
                }
                const label_bytes = (cur_dec.readSlice(label_len)?).unverified();
                name.appendLabelBytes(label_bytes)?;
            } else {
                // 01 or 10 label types are reserved/extended (RFC 6891 obsoleted bitstring labels).
                return error.UnrecognizedLabelCode;
            }
        }

        decoder.setIndex(resume_index)?;
        return name;
    }

    /// Format this name into `dst` in DNS presentation format (with trailing `.` if FQDN).
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (_.label_count == 0) {
            if (_.is_fqdn) {
                if (dst.len < 1) { return error.BufferTooSmall; }
                dst[0] = '.';
                return dst[0..1];
            }
            return dst[0..0];
        }
        let pos: usize = 0;
        let i: usize = 0;
        while (i < (_.label_count as usize)) {
            if (i > 0) {
                if (pos >= dst.len) { return error.BufferTooSmall; }
                dst[pos] = '.';
                pos += 1;
            }
            const lbl = _.labelAt(i) ?? return error.InvalidName;
            const formatted = lbl.formatEscapedInto(dst[pos..dst.len])?;
            pos += formatted.len;
            i += 1;
        }
        if (_.is_fqdn) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = '.';
            pos += 1;
        }
        return dst[0..pos];
    }

    /// Format this name into `dst` without a trailing `.` (root still formats as `.`).
    pub fn formatWithoutTrailingDotInto(dst: []u8): ProtoErr![]const u8 {
        const s = _.formatInto(dst)?;
        if (s.len > 1 && s[s.len - 1] == '.') {
            return dst[0..(s.len - 1)];
        }
        return s;
    }
}

/// Canonical lowercased DNS domain name suitable as a map key (`RrKey`, zone index, etc.).
@[Copy, Clone, Debug]
pub struct LowerName {
    name: Name = Name.root();

    pub static fn from(name: Name): LowerName {
        return LowerName { name: name.toLowercase() };
    }

    pub static fn fromName(name: Name): LowerName {
        return LowerName.from(name);
    }

    pub static fn fromStr(s: []const u8): ProtoErr!LowerName {
        const n = Name.fromStr(s)?;
        return LowerName.from(n);
    }

    pub static fn root(): LowerName {
        return LowerName { name: Name.root() };
    }

    pub fn asName(): Name {
        return _.name;
    }

    pub fn numLabels(): usize {
        return _.name.numLabels();
    }

    pub fn wireLen(): usize {
        return _.name.wireLen();
    }

    pub fn isRoot(): bool {
        return _.name.isRoot();
    }

    pub fn isWildcard(): bool {
        return _.name.isWildcard();
    }

    pub fn isFqdn(): bool {
        return _.name.isFqdn();
    }

    pub fn baseName(): LowerName {
        return LowerName { name: _.name.baseName() };
    }

    pub fn trimTo(num_labels: usize): LowerName {
        return LowerName { name: _.name.trimTo(num_labels) };
    }

    pub fn zoneOf(other: LowerName): bool {
        return _.name.zoneOf(other.name);
    }

    pub fn equals(other: LowerName): bool {
        return _.name.eqIgnoreCase(other.name);
    }

    pub fn cmpCanonical(other: LowerName): i32 {
        return _.name.cmpCanonical(other.name);
    }

    pub fn hash(): u64 {
        return _.name.hashIgnoreCase();
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return _.name.emit(encoder);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!LowerName {
        const n = Name.read(decoder)?;
        return LowerName.from(n);
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        return _.name.formatInto(dst);
    }
}

// ============================================================================
// RFC 6761 Special-Use Domain Names & Reverse-IP Parsing (rr/domain/usage.rs)
// ============================================================================

/// Classification of RFC 6761 Special-Use and private/reserved DNS domain names.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DomainUsage: u8 {
    Global = 0,
    Localhost = 1,
    LocalMdns = 2,
    Invalid = 3,
    Test = 4,
    Example = 5,
    Onion = 6,
    ReverseIpv4 = 7,
    ReverseIpv6 = 8,
    PrivateArpa = 9,
}

/// Check if `name` is in the `in-addr.arpa.` reverse IPv4 tree.
pub fn isIpv4ReverseName(name: Name): bool {
    const arpa = Name.fromAscii("in-addr.arpa.") catch return false;
    return arpa.zoneOf(name);
}

/// Check if `name` is in the `ip6.arpa.` reverse IPv6 tree.
pub fn isIpv6ReverseName(name: Name): bool {
    const arpa = Name.fromAscii("ip6.arpa.") catch return false;
    return arpa.zoneOf(name);
}

/// Check if `name` is an RFC 6761 `.localhost.` name.
pub fn isLocalhostDomain(name: Name): bool {
    const lh = Name.fromAscii("localhost.") catch return false;
    return lh.zoneOf(name);
}

/// Check if `name` is an RFC 6762 `.local.` mDNS name.
pub fn isLocalMdnsDomain(name: Name): bool {
    const loc = Name.fromAscii("local.") catch return false;
    return loc.zoneOf(name);
}

/// Check if `name` is an RFC 6761 `.invalid.` name.
pub fn isInvalidDomain(name: Name): bool {
    const inv = Name.fromAscii("invalid.") catch return false;
    return inv.zoneOf(name);
}

/// Check if `name` is an RFC 6761 `.test.` name.
pub fn isTestDomain(name: Name): bool {
    const t = Name.fromAscii("test.") catch return false;
    return t.zoneOf(name);
}

/// Check if `name` is an RFC 6761 / RFC 2606 example domain (`.example.`, `example.com/net/org.`).
pub fn isExampleDomain(name: Name): bool {
    const ex = Name.fromAscii("example.") catch return false;
    if (ex.zoneOf(name)) { return true; }
    const ex_com = Name.fromAscii("example.com.") catch return false;
    if (ex_com.zoneOf(name)) { return true; }
    const ex_net = Name.fromAscii("example.net.") catch return false;
    if (ex_net.zoneOf(name)) { return true; }
    const ex_org = Name.fromAscii("example.org.") catch return false;
    return ex_org.zoneOf(name);
}

/// Check if `name` is an RFC 7686 `.onion.` Tor hidden-service name.
pub fn isOnionDomain(name: Name): bool {
    const on = Name.fromAscii("onion.") catch return false;
    return on.zoneOf(name);
}

/// Check if `name` falls inside RFC 6303 private reverse-lookup zones (10.in-addr.arpa, 168.192.in-addr.arpa, etc.).
pub fn isPrivateReverseZone(name: Name): bool {
    const z10 = Name.fromAscii("10.in-addr.arpa.") catch return false;
    if (z10.zoneOf(name)) { return true; }
    const z127 = Name.fromAscii("127.in-addr.arpa.") catch return false;
    if (z127.zoneOf(name)) { return true; }
    const z192 = Name.fromAscii("168.192.in-addr.arpa.") catch return false;
    if (z192.zoneOf(name)) { return true; }
    const z169 = Name.fromAscii("254.169.in-addr.arpa.") catch return false;
    if (z169.zoneOf(name)) { return true; }
    const z_ip6_lo = Name.fromAscii("1.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.ip6.arpa.") catch return false;
    if (z_ip6_lo.zoneOf(name)) { return true; }
    const z_ula_d = Name.fromAscii("d.f.ip6.arpa.") catch return false;
    if (z_ula_d.zoneOf(name)) { return true; }
    const z_ula_c = Name.fromAscii("c.f.ip6.arpa.") catch return false;
    return z_ula_c.zoneOf(name);
}

/// Classify a domain name according to RFC 6761 / RFC 6303 / RFC 7686.
pub fn classifyDomainUsage(name: Name): DomainUsage {
    if (isLocalhostDomain(name)) { return DomainUsage.Localhost; }
    if (isLocalMdnsDomain(name)) { return DomainUsage.LocalMdns; }
    if (isInvalidDomain(name)) { return DomainUsage.Invalid; }
    if (isTestDomain(name)) { return DomainUsage.Test; }
    if (isExampleDomain(name)) { return DomainUsage.Example; }
    if (isOnionDomain(name)) { return DomainUsage.Onion; }
    if (isPrivateReverseZone(name)) { return DomainUsage.PrivateArpa; }
    if (isIpv4ReverseName(name)) { return DomainUsage.ReverseIpv4; }
    if (isIpv6ReverseName(name)) { return DomainUsage.ReverseIpv6; }
    return DomainUsage.Global;
}

/// Parse an `a.b.c.d.in-addr.arpa.` reverse-lookup name back to its 4-byte IPv4 octets `[d, c, b, a]`.
pub fn parseIpv4FromReverseName(name: Name): ([4]u8)? {
    if (name.numLabels() != 6 || !isIpv4ReverseName(name)) {
        return null;
    }
    let out: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < 4) {
        const lbl = name.labelBytesAt(3 - i) ?? return null;
        if (lbl.len == 0 || lbl.len > 3) { return null; }
        let acc: u16 = 0;
        let j: usize = 0;
        while (j < lbl.len) {
            if (lbl[j] < '0' || lbl[j] > '9') { return null; }
            acc = acc * 10 + ((lbl[j] - '0') as u16);
            if (acc > 255) { return null; }
            j += 1;
        }
        out[i] = acc as u8;
        i += 1;
    }
    return out;
}

/// Parse a 32-nibble `ip6.arpa.` reverse-lookup name back to its 16-byte IPv6 octets.
pub fn parseIpv6FromReverseName(name: Name): ([16]u8)? {
    if (name.numLabels() != 34 || !isIpv6ReverseName(name)) {
        return null;
    }
    let out: [16]u8 = [0; 16];
    let byte_idx: usize = 0;
    while (byte_idx < 16) {
        const hi_lbl = name.labelBytesAt(31 - byte_idx * 2) ?? return null;
        const lo_lbl = name.labelBytesAt(30 - byte_idx * 2) ?? return null;
        if (hi_lbl.len != 1 || lo_lbl.len != 1) { return null; }
        const hi = parseHexChar(hi_lbl[0]) ?? return null;
        const lo = parseHexChar(lo_lbl[0]) ?? return null;
        out[byte_idx] = (hi << 4) | lo;
        byte_idx += 1;
    }
    return out;
}

fn parseHexChar(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') { return ch - '0'; }
    if (ch >= 'a' && ch <= 'f') { return ch - 'a' + 10; }
    if (ch >= 'A' && ch <= 'F') { return ch - 'A' + 10; }
    return null;
}

/// Validate a label against RFC 1123 hostname rules (alphanumeric + internal hyphens, no leading/trailing `-`).
pub fn isValidHostnameLabel(label: Label): bool {
    const bytes = label.asBytes();
    if (bytes.len == 0 || bytes.len > MAX_LABEL_LEN) { return false; }
    if (bytes[0] == '-' || bytes[bytes.len - 1] == '-') { return false; }
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (!isAsciiAlnum(b) && b != '-') { return false; }
        i += 1;
    }
    return true;
}

/// Decode a Punycode `xn--` label back to UTF-8 Unicode into `dst` (passes non-punycode labels through unchanged).
pub fn labelToUnicodeInto(label: Label, dst: []u8): ProtoErr![]const u8 {
    const bytes = label.asBytes();
    if (label.isPunycode()) {
        return punycodeDecode(bytes[4..bytes.len], dst);
    }
    if (bytes.len > dst.len) { return error.BufferTooSmall; }
    let i: usize = 0;
    while (i < bytes.len) { dst[i] = bytes[i]; i += 1; }
    return dst[0..bytes.len];
}

/// Format an entire `Name` into UTF-8 Unicode (decoding any `xn--` labels) into `dst`.
pub fn nameToUnicodeInto(name: Name, dst: []u8): ProtoErr![]const u8 {
    if (name.isEmpty()) {
        if (name.isFqdn()) {
            if (dst.len < 1) { return error.BufferTooSmall; }
            dst[0] = '.';
            return dst[0..1];
        }
        return dst[0..0];
    }
    let pos: usize = 0;
    let i: usize = 0;
    while (i < name.numLabels()) {
        if (i > 0) {
            if (pos >= dst.len) { return error.BufferTooSmall; }
            dst[pos] = '.';
            pos += 1;
        }
        const lbl = name.labelAt(i) ?? return error.InvalidName;
        const decoded = labelToUnicodeInto(lbl, dst[pos..dst.len])?;
        pos += decoded.len;
        i += 1;
    }
    if (name.isFqdn()) {
        if (pos >= dst.len) { return error.BufferTooSmall; }
        dst[pos] = '.';
        pos += 1;
    }
    return dst[0..pos];
}
