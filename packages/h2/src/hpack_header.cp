// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HPACK header types (`Header`, `Name`, `BytesStr`, `HeaderName`, `HeaderValue`, `HeaderMap`),
// RFC 7541 Appendix A 61-entry static table, and Section 5.1 N-bit prefixed integer codec.

import { Protocol } from "./error.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Overhead per entry in the HPACK dynamic table (RFC 7541 Section 4.1 = 32 octets).
pub const HPACK_ENTRY_OVERHEAD: usize = 32;
/// Number of entries in the RFC 7541 Appendix A HPACK static table (`61`).
pub const HPACK_STATIC_TABLE_LEN: usize = 61;
/// First 1-based index of the HPACK dynamic table (`62`).
pub const HPACK_DYNAMIC_TABLE_OFFSET: usize = 62;
/// Maximum number of headers stored in a fixed-capacity `HeaderMap`.
pub const MAX_HEADER_MAP_ENTRIES: usize = 128;

/// Compares two byte slices for exact equality.
pub fn hpackEqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compares two ASCII byte slices case-insensitively.
pub fn hpackEqAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 65 && ca <= 90) { ca += 32; }
        if (cb >= 65 && cb <= 90) { cb += 32; }
        if (ca != cb) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Computes a 64-bit FNV-1a hash of a byte slice (used by HPACK dynamic table indexing).
pub fn fnv1aHashBytes(data: []const u8): u64 {
    let hash: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) {
        hash = hash ^ (data[i] as u64);
        hash = hash *% 0x100000001b3;
        i += 1;
    }
    return hash;
}

/// Computes a combined FNV-1a hash over a header `(name, value)` pair.
pub fn fnv1aHashHeaderPair(name: []const u8, value: []const u8): u64 {
    let hash: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < name.len) {
        hash = hash ^ (name[i] as u64);
        hash = hash *% 0x100000001b3;
        i += 1;
    }
    hash = hash ^ (0x3A as u64);
    hash = hash *% 0x100000001b3;
    let j: usize = 0;
    while (j < value.len) {
        hash = hash ^ (value[j] as u64);
        hash = hash *% 0x100000001b3;
        j += 1;
    }
    return hash;
}

/// Validates that `name` is a legal lowercase HTTP/2 header field name (RFC 9113 Section 8.2.1).
pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < name.len) {
        const b = name[i];
        // Uppercase ASCII letters A-Z are strictly forbidden in HTTP/2 header names.
        if (b >= 65 && b <= 90) {
            return false;
        }
        // Control chars, DEL, whitespace, and non-ASCII bytes are forbidden.
        if (b <= 32 || b >= 127) {
            return false;
        }
        // Colon is only allowed as the first byte of a pseudo-header.
        if (b == 58 && i > 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validates that `value` is a legal HTTP/2 header field value (RFC 9113 Section 8.2.1).
pub fn isValidHeaderValue(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        // NUL (0x00), LF (0x0A), CR (0x0D) are strictly forbidden.
        if (b == 0 || b == 10 || b == 13) {
            return false;
        }
        // Other control characters except HTAB (0x09) are forbidden.
        if (b < 32 && b != 9) {
            return false;
        }
        if (b == 127) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// UTF-8 validated immutable byte string mirroring `h2::hpack::BytesStr`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BytesStr {
    /// Underlying UTF-8 string slice.
    pub inner: string = "";

    /// Creates a `BytesStr` from a static string literal.
    pub static fn fromStatic(val: string): BytesStr {
        return BytesStr{ inner: val };
    }

    /// Creates a `BytesStr` from a string slice.
    pub static fn fromStr(val: string): BytesStr {
        return BytesStr{ inner: val };
    }

    /// Returns the string slice view.
    pub fn asStr(): string {
        return _.inner;
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.inner.len;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.inner.len == 0;
    }

    /// Returns true if byte-for-byte equal to `other`.
    pub fn eq(other: BytesStr): bool {
        return hpackEqBytes(_.inner, other.inner);
    }
}

/// An entry in the RFC 7541 Appendix A 61-entry HPACK static table.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StaticEntry {
    /// Header field name.
    pub name: string = "";
    /// Header field value.
    pub value: string = "";
    /// True if the index was in `1..=61`.
    pub valid: bool = false;
}

/// Result of decoding an RFC 7541 Section 5.1 N-bit prefixed integer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IntDecodeResult {
    /// Decoded unsigned 64-bit integer value.
    pub value: u64 = 0;
    /// Number of wire bytes consumed.
    pub consumed: usize = 0;
    /// True if decoding succeeded without truncation or overflow.
    pub valid: bool = false;
}

fn makeStaticEntry(n: string, v: string): StaticEntry {
    return StaticEntry{ name: n, value: v, valid: true };
}

/// Look up an entry in the RFC 7541 Appendix A HPACK static table (1-based index `1..=61`).
/// Returns `valid: false` if `index` is out of range.
pub fn staticTableGet(index: usize): StaticEntry {
    if (index == 1) { return makeStaticEntry(":authority", ""); }
    if (index == 2) { return makeStaticEntry(":method", "GET"); }
    if (index == 3) { return makeStaticEntry(":method", "POST"); }
    if (index == 4) { return makeStaticEntry(":path", "/"); }
    if (index == 5) { return makeStaticEntry(":path", "/index.html"); }
    if (index == 6) { return makeStaticEntry(":scheme", "http"); }
    if (index == 7) { return makeStaticEntry(":scheme", "https"); }
    if (index == 8) { return makeStaticEntry(":status", "200"); }
    if (index == 9) { return makeStaticEntry(":status", "204"); }
    if (index == 10) { return makeStaticEntry(":status", "206"); }
    if (index == 11) { return makeStaticEntry(":status", "304"); }
    if (index == 12) { return makeStaticEntry(":status", "400"); }
    if (index == 13) { return makeStaticEntry(":status", "404"); }
    if (index == 14) { return makeStaticEntry(":status", "500"); }
    if (index == 15) { return makeStaticEntry("accept-charset", ""); }
    if (index == 16) { return makeStaticEntry("accept-encoding", "gzip, deflate"); }
    if (index == 17) { return makeStaticEntry("accept-language", ""); }
    if (index == 18) { return makeStaticEntry("accept-ranges", ""); }
    if (index == 19) { return makeStaticEntry("accept", ""); }
    if (index == 20) { return makeStaticEntry("access-control-allow-origin", ""); }
    if (index == 21) { return makeStaticEntry("age", ""); }
    if (index == 22) { return makeStaticEntry("allow", ""); }
    if (index == 23) { return makeStaticEntry("authorization", ""); }
    if (index == 24) { return makeStaticEntry("cache-control", ""); }
    if (index == 25) { return makeStaticEntry("content-disposition", ""); }
    if (index == 26) { return makeStaticEntry("content-encoding", ""); }
    if (index == 27) { return makeStaticEntry("content-language", ""); }
    if (index == 28) { return makeStaticEntry("content-length", ""); }
    if (index == 29) { return makeStaticEntry("content-location", ""); }
    if (index == 30) { return makeStaticEntry("content-range", ""); }
    if (index == 31) { return makeStaticEntry("content-type", ""); }
    if (index == 32) { return makeStaticEntry("cookie", ""); }
    if (index == 33) { return makeStaticEntry("date", ""); }
    if (index == 34) { return makeStaticEntry("etag", ""); }
    if (index == 35) { return makeStaticEntry("expect", ""); }
    if (index == 36) { return makeStaticEntry("expires", ""); }
    if (index == 37) { return makeStaticEntry("from", ""); }
    if (index == 38) { return makeStaticEntry("host", ""); }
    if (index == 39) { return makeStaticEntry("if-match", ""); }
    if (index == 40) { return makeStaticEntry("if-modified-since", ""); }
    if (index == 41) { return makeStaticEntry("if-none-match", ""); }
    if (index == 42) { return makeStaticEntry("if-range", ""); }
    if (index == 43) { return makeStaticEntry("if-unmodified-since", ""); }
    if (index == 44) { return makeStaticEntry("last-modified", ""); }
    if (index == 45) { return makeStaticEntry("link", ""); }
    if (index == 46) { return makeStaticEntry("location", ""); }
    if (index == 47) { return makeStaticEntry("max-forwards", ""); }
    if (index == 48) { return makeStaticEntry("proxy-authenticate", ""); }
    if (index == 49) { return makeStaticEntry("proxy-authorization", ""); }
    if (index == 50) { return makeStaticEntry("range", ""); }
    if (index == 51) { return makeStaticEntry("referer", ""); }
    if (index == 52) { return makeStaticEntry("refresh", ""); }
    if (index == 53) { return makeStaticEntry("retry-after", ""); }
    if (index == 54) { return makeStaticEntry("server", ""); }
    if (index == 55) { return makeStaticEntry("set-cookie", ""); }
    if (index == 56) { return makeStaticEntry("strict-transport-security", ""); }
    if (index == 57) { return makeStaticEntry("transfer-encoding", ""); }
    if (index == 58) { return makeStaticEntry("user-agent", ""); }
    if (index == 59) { return makeStaticEntry("vary", ""); }
    if (index == 60) { return makeStaticEntry("via", ""); }
    if (index == 61) { return makeStaticEntry("www-authenticate", ""); }
    return StaticEntry{ name: "", value: "", valid: false };
}

/// Find an exact `(name, value)` match in the HPACK static table (returns `1..=61`, or `0`).
pub fn staticTableFind(name: string, value: string): usize {
    let i: usize = 1;
    while (i <= HPACK_STATIC_TABLE_LEN) {
        const entry = staticTableGet(i);
        if (hpackEqBytes(entry.name, name) && hpackEqBytes(entry.value, value)) {
            return i;
        }
        i += 1;
    }
    return 0;
}

/// Find the first static table entry matching `name` (returns `1..=61`, or `0`).
pub fn staticTableFindName(name: string): usize {
    let i: usize = 1;
    while (i <= HPACK_STATIC_TABLE_LEN) {
        const entry = staticTableGet(i);
        if (hpackEqBytes(entry.name, name)) {
            return i;
        }
        i += 1;
    }
    return 0;
}

/// Encode an unsigned integer using RFC 7541 Section 5.1 N-bit prefix representation (`prefix_bits` in `1..=8`).
pub fn encodePrefixedInt(val: u64, prefix_bits: u8, first_byte_mask: u8, out: []u8): usize {
    if (prefix_bits < (1 as u8) || prefix_bits > (8 as u8) || out.len == 0) {
        return 0;
    }
    const max_prefix_u16: u16 = ((1 as u16) << (prefix_bits as u4)) - (1 as u16);
    const max_prefix: u64 = max_prefix_u16 as u64;
    const clear_mask: u8 = (0xFF as u8) - (max_prefix_u16 as u8);

    if (val < max_prefix) {
        out[0] = (first_byte_mask & clear_mask) | (val as u8);
        return 1;
    }

    out[0] = (first_byte_mask & clear_mask) | (max_prefix_u16 as u8);
    let rem = val - max_prefix;
    let pos: usize = 1;

    while (rem >= (128 as u64)) {
        if (pos >= out.len) {
            return 0;
        }
        out[pos] = ((rem & (0x7F as u64)) as u8) | (0x80 as u8);
        rem = rem >> (7 as u6);
        pos += 1;
    }

    if (pos >= out.len) {
        return 0;
    }
    out[pos] = rem as u8;
    pos += 1;
    return pos;
}

/// Decode an RFC 7541 Section 5.1 N-bit prefixed integer (`prefix_bits` in `1..=8`).
pub fn decodePrefixedInt(data: []const u8, prefix_bits: u8): IntDecodeResult {
    const invalid = IntDecodeResult{ value: 0, consumed: 0, valid: false };
    if (prefix_bits < (1 as u8) || prefix_bits > (8 as u8) || data.len == 0) {
        return invalid;
    }

    const max_prefix_u16: u16 = ((1 as u16) << (prefix_bits as u4)) - (1 as u16);
    const max_prefix: u64 = max_prefix_u16 as u64;
    let val: u64 = (data[0] as u64) & max_prefix;
    if (val < max_prefix) {
        return IntDecodeResult{ value: val, consumed: 1, valid: true };
    }

    const max_u64: u64 = ((0xFFFFFFFF as u64) << (32 as u6)) | (0xFFFFFFFF as u64);
    let pos: usize = 1;
    let shift: u32 = 0;

    while (pos < data.len) {
        const b = data[pos];
        pos += 1;
        const low7: u64 = (b & (0x7F as u8)) as u64;

        if (shift >= (64 as u32)) {
            return invalid;
        }
        if (shift == (63 as u32) && low7 > (1 as u64)) {
            return invalid;
        }
        const addend = low7 << (shift as u6);
        if (addend > (max_u64 - val)) {
            return invalid;
        }
        val += addend;

        if ((b & (0x80 as u8)) == (0 as u8)) {
            return IntDecodeResult{ value: val, consumed: pos, valid: true };
        }
        shift += 7;
    }

    return invalid;
}

/// Encode an RFC 7541 Section 6.1 Indexed Header Field (`1xxxxxxx`, 7-bit prefix).
pub fn encodeIndexedHeader(index: usize, out: []u8): usize {
    if (index == 0) {
        return 0;
    }
    return encodePrefixedInt(index as u64, 7 as u8, 0x80 as u8, out);
}

/// Classification of an HPACK header field (`h2::hpack::Header`, `src/hpack/header.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HeaderKind {
    /// Regular HTTP header field (`name: value`).
    Field,
    /// `:authority` pseudo-header.
    Authority,
    /// `:scheme` pseudo-header.
    Scheme,
    /// `:method` pseudo-header.
    Method,
    /// `:path` pseudo-header.
    Path,
    /// `:status` pseudo-header.
    Status,
    /// `:protocol` pseudo-header (RFC 8441 Extended CONNECT).
    Protocol,
}

/// A decoded or encodable HPACK header entry (`h2::hpack::Header`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Header {
    /// Header discriminant (regular field or pseudo-header).
    pub header_kind: HeaderKind = HeaderKind.Field;
    /// Header field name (for pseudo-headers, canonical `:authority`, `:method`, etc.).
    pub field_name: string = "";
    /// Header field value.
    pub field_value: string = "";
    /// Whether the value is marked sensitive (RFC 7541 never-indexed).
    pub sensitive: bool = false;

    /// Constructs a regular HTTP header field.
    pub static fn field(n: string, v: string): Header {
        return Header{
            header_kind: HeaderKind.Field,
            field_name: n,
            field_value: v,
            sensitive: false,
        };
    }

    /// Constructs a sensitive (never-indexed) regular HTTP header field.
    pub static fn sensitiveField(n: string, v: string): Header {
        return Header{
            header_kind: HeaderKind.Field,
            field_name: n,
            field_value: v,
            sensitive: true,
        };
    }

    /// Constructs an `:authority` pseudo-header.
    pub static fn authority(val: string): Header {
        return Header{
            header_kind: HeaderKind.Authority,
            field_name: ":authority",
            field_value: val,
            sensitive: false,
        };
    }

    /// Constructs a `:scheme` pseudo-header.
    pub static fn scheme(val: string): Header {
        return Header{
            header_kind: HeaderKind.Scheme,
            field_name: ":scheme",
            field_value: val,
            sensitive: false,
        };
    }

    /// Constructs a `:method` pseudo-header.
    pub static fn method(val: string): Header {
        return Header{
            header_kind: HeaderKind.Method,
            field_name: ":method",
            field_value: val,
            sensitive: false,
        };
    }

    /// Constructs a `:path` pseudo-header.
    pub static fn path(val: string): Header {
        return Header{
            header_kind: HeaderKind.Path,
            field_name: ":path",
            field_value: val,
            sensitive: false,
        };
    }

    /// Constructs a `:status` pseudo-header.
    pub static fn status(val: string): Header {
        return Header{
            header_kind: HeaderKind.Status,
            field_name: ":status",
            field_value: val,
            sensitive: false,
        };
    }

    /// Constructs a `:protocol` pseudo-header (RFC 8441).
    pub static fn protocol(p: Protocol): Header {
        return Header{
            header_kind: HeaderKind.Protocol,
            field_name: ":protocol",
            field_value: p.asStr(),
            sensitive: false,
        };
    }

    /// Classifies a raw `(n, v)` pair into the appropriate `Header` variant.
    pub static fn fromNameValue(n: string, v: string): Header {
        if (hpackEqBytes(n, ":authority")) { return Header.authority(v); }
        if (hpackEqBytes(n, ":scheme")) { return Header.scheme(v); }
        if (hpackEqBytes(n, ":method")) { return Header.method(v); }
        if (hpackEqBytes(n, ":path")) { return Header.path(v); }
        if (hpackEqBytes(n, ":status")) { return Header.status(v); }
        if (hpackEqBytes(n, ":protocol")) { return Header.protocol(Protocol.fromStr(v)); }
        return Header.field(n, v);
    }

    /// Returns the RFC 7541 Section 4.1 size of this header entry (`name.len + value.len + 32`).
    pub fn len(): usize {
        return _.field_name.len + _.field_value.len + HPACK_ENTRY_OVERHEAD;
    }

    /// Returns the canonical header name.
    pub fn name(): string {
        return _.field_name;
    }

    /// Returns the header value.
    pub fn value(): string {
        return _.field_value;
    }

    /// Returns true if this is a pseudo-header (`name` begins with `':'`).
    pub fn isPseudo(): bool {
        match (_.header_kind) {
            HeaderKind.Field => return false;
            else => return true;
        }
    }

    /// Returns true if this header is marked sensitive (never-indexed).
    pub fn isSensitive(): bool {
        return _.sensitive;
    }

    /// Returns true if `self` and `other` have identical name and value.
    pub fn eq(other: Header): bool {
        return hpackEqBytes(_.field_name, other.field_name)
            && hpackEqBytes(_.field_value, other.field_value);
    }

    /// Computes the FNV-1a hash of `(name, value)`.
    pub fn hashValue(): u64 {
        return fnv1aHashHeaderPair(_.field_name, _.field_value);
    }

    /// Computes the FNV-1a hash of `name` alone.
    pub fn hashName(): u64 {
        return fnv1aHashBytes(_.field_name);
    }
}

/// Represents a header name (either pseudo-header or regular field name, `h2::hpack::Name`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Name {
    /// Header kind classification.
    pub name_kind: HeaderKind = HeaderKind.Field;
    /// Canonical lowercase header name string.
    pub text: string = "";

    /// Constructs a `Name` from a raw string.
    pub static fn fromStr(s: string): Name {
        if (hpackEqBytes(s, ":authority")) { return Name{ name_kind: HeaderKind.Authority, text: ":authority" }; }
        if (hpackEqBytes(s, ":scheme")) { return Name{ name_kind: HeaderKind.Scheme, text: ":scheme" }; }
        if (hpackEqBytes(s, ":method")) { return Name{ name_kind: HeaderKind.Method, text: ":method" }; }
        if (hpackEqBytes(s, ":path")) { return Name{ name_kind: HeaderKind.Path, text: ":path" }; }
        if (hpackEqBytes(s, ":status")) { return Name{ name_kind: HeaderKind.Status, text: ":status" }; }
        if (hpackEqBytes(s, ":protocol")) { return Name{ name_kind: HeaderKind.Protocol, text: ":protocol" }; }
        return Name{ name_kind: HeaderKind.Field, text: s };
    }

    /// Combines this name with `val` to produce a [`Header`].
    pub fn intoHeader(val: string): Header {
        return Header{
            header_kind: _.name_kind,
            field_name: _.text,
            field_value: val,
            sensitive: false,
        };
    }

    /// Returns the name string slice.
    pub fn asStr(): string {
        return _.text;
    }
}

/// Fixed-capacity ordered HTTP header map (`HeaderMap`) for zero-allocation HTTP/2 processing.
@[Copy, Clone, Debug]
pub struct HeaderMap {
    /// Stored header entries.
    pub entries: [128]Header = [Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false }; 128];
    /// Number of valid entries in `entries[0..count]`.
    pub count: usize = 0;

    /// Creates an empty `HeaderMap`.
    pub static fn new(): HeaderMap {
        const empty_h = Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false };
        const arr: [128]Header = [empty_h; 128];
        return HeaderMap{ entries: arr, count: 0 };
    }

    /// Returns the number of headers in the map.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns true if the map contains no headers.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Appends a `(name, value)` header field; returns false if capacity (`128`) is full.
    pub fn append(*_, name: string, value: string): bool {
        if (_.count >= MAX_HEADER_MAP_ENTRIES) {
            return false;
        }
        _.entries[_.count] = Header.fromNameValue(name, value);
        _.count += 1;
        return true;
    }

    /// Appends a [`Header`] entry; returns false if capacity is full.
    pub fn appendHeader(*_, h: Header): bool {
        if (_.count >= MAX_HEADER_MAP_ENTRIES) {
            return false;
        }
        _.entries[_.count] = h;
        _.count += 1;
        return true;
    }

    /// Looks up the first header value matching `name` (case-insensitive).
    pub fn get(name: string): string? {
        let i: usize = 0;
        while (i < _.count) {
            if (hpackEqAsciiIgnoreCase(_.entries[i].field_name, name)) {
                return _.entries[i].field_value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns true if any header matches `name` (case-insensitive).
    pub fn containsKey(name: string): bool {
        if (_ := _.get(name)) {
            return true;
        }
        return false;
    }

    /// Returns the header at `index`, or `null` if out of bounds.
    pub fn at(index: usize): Header? {
        if (index >= _.count) {
            return null;
        }
        return _.entries[index];
    }

    /// Computes total RFC 7541 header list byte size (`sum(name.len + value.len + 32)`).
    pub fn totalHeaderListSize(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            total += _.entries[i].len();
            i += 1;
        }
        return total;
    }

    /// Clears all entries from the map.
    pub fn clear(*_) {
        _.count = 0;
    }
}
