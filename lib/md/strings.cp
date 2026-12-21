// Source: crates.io/pulldown-cmark (https://github.com/pulldown-cmark/pulldown-cmark)
// lib/md/strings.cp — InlineStr, CowStr, and CommonMark LinkLabel normalization

import * as std from "std";
import { OwnedBytes } from "cap:col";

/// Feature flag enabling heap-allocated `CowStr` operations.
const FEATURE_STRINGS_ALLOC: bool = true;

/// Feature flag enabling CommonMark link-label scanning and normalization (`linklabel.rs`).
const FEATURE_LINK_LABEL: bool = true;

/// Maximum UTF-8 byte length stored inline in `InlineStr` without heap allocation.
///
/// Matches `pulldown_cmark::strings::MAX_INLINE_STR_LEN` on 64-bit targets (`3 * 8 - 2 = 22`).
pub const MAX_INLINE_STR_LEN: usize = 22;

/// Maximum allowed length of a CommonMark link label (1000 characters, per spec).
pub const MAX_LINK_LABEL_LEN: usize = 1000;

/// Returned when trying to convert a byte slice into an `InlineStr` that exceeds
/// `MAX_INLINE_STR_LEN` bytes.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct StringTooLongError {
    /// Actual byte length that failed to fit.
    pub actual_len: usize,
}

/// An inline UTF-8 string storing up to 22 bytes directly on the stack with zero
/// heap allocation.
///
/// Mirrors `pulldown_cmark::InlineStr`.
@[derive(Clone, Copy, Debug)]
pub struct InlineStr {
    /// Inline UTF-8 storage buffer.
    pub inner: [MAX_INLINE_STR_LEN]u8 = [0; MAX_INLINE_STR_LEN],
    /// Number of valid UTF-8 bytes in `inner`.
    pub length: u8 = 0,

    /// Creates an empty `InlineStr`.
    pub static fn empty(): InlineStr {
        return InlineStr{
            inner: [0; MAX_INLINE_STR_LEN],
            length: 0,
        };
    }

    /// Attempts to construct an `InlineStr` from `s`, returning `null` if `s.len > MAX_INLINE_STR_LEN`.
    pub static fn fromSlice(s: []const u8): InlineStr? {
        if (s.len > MAX_INLINE_STR_LEN) return null;
        let out = InlineStr.empty();
        let i: usize = 0;
        while (i < s.len) {
            out.inner[i] = s[i];
            i += 1;
        }
        out.length = s.len as u8;
        return out;
    }

    /// Constructs an `InlineStr` from a single ASCII byte.
    pub static fn fromByte(b: u8): InlineStr {
        let out = InlineStr.empty();
        out.inner[0] = b;
        out.length = 1;
        return out;
    }

    /// Constructs an `InlineStr` from a Unicode scalar value (`u21`).
    pub static fn fromCodepoint(cp: u21): InlineStr {
        let out = InlineStr.empty();
        let encoded_len: u8 = 0;
        if (cp < 0x80) {
            out.inner[0] = cp as u8;
            encoded_len = 1;
        } else if (cp < 0x800) {
            out.inner[0] = (0xC0 | (cp >> 6)) as u8;
            out.inner[1] = (0x80 | (cp & 0x3F)) as u8;
            encoded_len = 2;
        } else if (cp < 0x10000) {
            out.inner[0] = (0xE0 | (cp >> 12)) as u8;
            out.inner[1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
            out.inner[2] = (0x80 | (cp & 0x3F)) as u8;
            encoded_len = 3;
        } else {
            out.inner[0] = (0xF0 | (cp >> 18)) as u8;
            out.inner[1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
            out.inner[2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
            out.inner[3] = (0x80 | (cp & 0x3F)) as u8;
            encoded_len = 4;
        }
        out.length = encoded_len;
        return out;
    }

    /// Returns the stored bytes as a read-only slice.
    pub fn asStr(): []const u8 {
        return _.inner[0..(_.length as usize)];
    }

    /// Returns the byte length of the inline string.
    pub fn len(): usize {
        return _.length as usize;
    }

    /// Returns `true` if the inline string has length 0.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Clears the inline string.
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Appends a single byte if capacity permits; returns `false` if full.
    pub fn pushByte(*_, b: u8): bool {
        const cur = _.length as usize;
        if (cur >= MAX_INLINE_STR_LEN) return false;
        _.inner[cur] = b;
        _.length = (cur + 1) as u8;
        return true;
    }

    /// Appends slice `s` if capacity permits; returns `false` if it does not fit.
    pub fn pushStr(*_, s: []const u8): bool {
        const cur = _.length as usize;
        if (cur + s.len > MAX_INLINE_STR_LEN) return false;
        let i: usize = 0;
        while (i < s.len) {
            _.inner[cur + i] = s[i];
            i += 1;
        }
        _.length = (cur + s.len) as u8;
        return true;
    }

    /// Returns `true` if this `InlineStr` equals `other` byte-for-byte.
    pub fn eql(other: InlineStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Returns `true` if this `InlineStr` equals slice `s`.
    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), s);
    }

    /// Returns `true` if this `InlineStr` starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.asStr(), prefix);
    }

    /// Returns `true` if this `InlineStr` ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.asStr(), suffix);
    }
}

/// Discriminant tag for `CowStr` storage representation.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CowStrKind: u8 {
    /// A borrowed slice referencing the input markdown buffer.
    Borrowed = 0,
    /// A heap-allocated owned slice.
    Boxed = 1,
    /// A short inline string stored inside `InlineStr`.
    Inlined = 2,
}

/// A copy-on-write string that can be borrowed, heap-owned, or inlined.
///
/// Mirrors `pulldown_cmark::CowStr<'a>`.
@[derive(Clone, Copy, Debug)]
pub struct CowStr {
    /// Storage representation kind.
    pub kind: CowStrKind = CowStrKind.Borrowed,
    /// Borrowed or owned slice payload (used when `kind != Inlined`).
    pub slice: []const u8 = "",
    /// Inline buffer payload (used when `kind == Inlined`).
    pub inlined: InlineStr = InlineStr.empty(),

    /// Creates an empty borrowed `CowStr`.
    pub static fn empty(): CowStr {
        return CowStr{
            kind: CowStrKind.Borrowed,
            slice: "",
            inlined: InlineStr.empty(),
        };
    }

    /// Creates a borrowed `CowStr` referencing `s`.
    pub static fn fromBorrowed(s: []const u8): CowStr {
        return CowStr{
            kind: CowStrKind.Borrowed,
            slice: s,
            inlined: InlineStr.empty(),
        };
    }

    /// Creates an inlined `CowStr` from an `InlineStr`.
    pub static fn fromInlined(inl: InlineStr): CowStr {
        return CowStr{
            kind: CowStrKind.Inlined,
            slice: "",
            inlined: inl,
        };
    }

    /// Creates a heap-owned (`Boxed`) `CowStr` from an allocator-owned slice.
    pub static fn fromBoxed(owned: []const u8): CowStr {
        return CowStr{
            kind: CowStrKind.Boxed,
            slice: owned,
            inlined: InlineStr.empty(),
        };
    }

    /// Copies `s` into an `Inlined` `CowStr` if it fits, otherwise allocates a `Boxed` copy.
    @cfg(FEATURE_STRINGS_ALLOC)
    pub static fn fromCopy(allocator: std.mem.Allocator, s: []const u8): CowStr! {
        if (inl := InlineStr.fromSlice(s)) {
            return CowStr.fromInlined(inl);
        }
        const dup = unsafe { try allocator.dupe(u8, s) };
        return CowStr.fromBoxed(dup);
    }

    /// Creates a `CowStr` from `s`, replacing any NUL bytes (`\0`) with U+FFFD (`\u{FFFD}`).
    ///
    /// Mirrors `pulldown_cmark::CowStr::from_replace_nuls`.
    @cfg(FEATURE_STRINGS_ALLOC)
    pub static fn fromReplaceNuls(allocator: std.mem.Allocator, s: []const u8): CowStr! {
        let has_nul = false;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == 0) {
                has_nul = true;
                break;
            }
            i += 1;
        }
        if (!has_nul) {
            return CowStr.fromBorrowed(s);
        }
        let buf = OwnedBytes.init(allocator);
        errdefer buf.deinit();
        buf.reserve(s.len + 4) catch return error.OutOfMemory;
        let j: usize = 0;
        while (j < s.len) {
            if (s[j] == 0) {
                buf.appendSlice("\xEF\xBF\xBD") catch return error.OutOfMemory;
            } else {
                buf.appendByte(s[j]) catch return error.OutOfMemory;
            }
            j += 1;
        }
        const owned = buf.toOwnedSlice() catch return error.OutOfMemory;
        return CowStr.fromBoxed(owned);
    }

    /// Returns the string contents as a read-only byte slice.
    pub fn asStr(): []const u8 {
        if (_.kind == CowStrKind.Inlined) {
            return _.inlined.asStr();
        }
        return _.slice;
    }

    /// Returns the byte length of the string.
    pub fn len(): usize {
        if (_.kind == CowStrKind.Inlined) {
            return _.inlined.len();
        }
        return _.slice.len;
    }

    /// Returns `true` if the string is empty.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns `true` if this `CowStr` owns heap memory (`Boxed`).
    pub fn isBoxed(): bool {
        return _.kind == CowStrKind.Boxed;
    }

    /// Returns `true` if this `CowStr` is stored inline.
    pub fn isInlined(): bool {
        return _.kind == CowStrKind.Inlined;
    }

    /// Returns `true` if this `CowStr` borrows directly from input.
    pub fn isBorrowed(): bool {
        return _.kind == CowStrKind.Borrowed;
    }

    /// Releases heap memory if this `CowStr` is `Boxed`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == CowStrKind.Boxed && _.slice.len > 0) {
            unsafe { allocator.free(_.slice); }
            _.slice = "";
            _.kind = CowStrKind.Borrowed;
        }
    }

    /// Converts this `CowStr` into an owned heap-allocated slice.
    @cfg(FEATURE_STRINGS_ALLOC)
    pub fn intoOwned(allocator: std.mem.Allocator): ([]u8)! {
        return unsafe { try allocator.dupe(u8, _.asStr()) };
    }

    /// Returns `true` if this `CowStr` equals `other` byte-for-byte.
    pub fn eql(other: CowStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Returns `true` if this `CowStr` equals `s`.
    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), s);
    }

    /// Returns `true` if this `CowStr` starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.asStr(), prefix);
    }

    /// Returns `true` if this `CowStr` ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.asStr(), suffix);
    }

    /// Computes an FNV-1a 64-bit hash of the string contents.
    pub fn hash64(): u64 {
        const bytes = _.asStr();
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < bytes.len) {
            h ^= bytes[i] as u64;
            h = h *% 1099511628211;
            i += 1;
        }
        return h;
    }
}

/// Kind of reference label scanned from a Markdown link (`linklabel.rs`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ReferenceLabelKind: u8 {
    /// A full or shortcut reference label (`[foo]`).
    Link = 0,
    /// A footnote reference label (`[^foo]`).
    Footnote = 1,
}

/// Result of scanning a CommonMark link label starting after `[`.
@[derive(Clone, Copy, Debug)]
pub struct LinkLabelScanResult {
    /// Byte length consumed up to and including the closing `]`.
    pub bytes_consumed: usize,
    /// The raw inner label text between `[` and `]`.
    pub label: []const u8,
    /// Whether the label contains at least one non-whitespace character.
    pub has_non_whitespace: bool,
}

/// Scans the remainder of a CommonMark link label starting immediately after `[`.
///
/// Enforces the CommonMark 0.31.2 rules:
/// - At most `MAX_LINK_LABEL_LEN` (1000) bytes
/// - No unescaped `[` or `]` inside the label
/// - Backslash escapes `\[` and `\]` are permitted
/// - Must contain at least one non-whitespace character
///
/// Mirrors `pulldown_cmark::linklabel::scan_link_label_rest`.
@cfg(FEATURE_LINK_LABEL)
pub fn scanLinkLabelRest(data: []const u8): LinkLabelScanResult? {
    let i: usize = 0;
    let has_non_ws = false;
    while (i < data.len && i < MAX_LINK_LABEL_LEN) {
        const c = data[i];
        if (c == ']') {
            if (!has_non_ws) return null;
            return LinkLabelScanResult{
                bytes_consumed: i + 1,
                label: data[0..i],
                has_non_whitespace: true,
            };
        }
        if (c == '[') {
            return null;
        }
        if (c == '\\') {
            has_non_ws = true;
            if (i + 1 < data.len) {
                i += 2;
                continue;
            }
            return null;
        }
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
            has_non_ws = true;
        }
        i += 1;
    }
    return null;
}

/// Normalizes a CommonMark link reference label by trimming outer whitespace,
/// collapsing internal whitespace runs to a single ASCII space, and ASCII-lowercasing.
///
/// Mirrors `pulldown_cmark::linklabel` / Unicode case-folded label matching.
@cfg(FEATURE_LINK_LABEL)
pub fn normalizeLinkLabel(allocator: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    out.reserve(raw.len) catch return error.OutOfMemory;

    let i: usize = 0;
    // Skip leading whitespace
    while (i < raw.len && isLabelWs(raw[i])) {
        i += 1;
    }

    let pending_space = false;
    while (i < raw.len) {
        const c = raw[i];
        if (isLabelWs(c)) {
            pending_space = true;
        } else {
            if (pending_space && out.length() > 0) {
                out.appendByte(' ') catch return error.OutOfMemory;
            }
            pending_space = false;
            if (c >= 'A' && c <= 'Z') {
                out.appendByte(c + 32) catch return error.OutOfMemory;
            } else {
                out.appendByte(c) catch return error.OutOfMemory;
            }
        }
        i += 1;
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Returns `true` if `c` is CommonMark link-label whitespace (` `, `\t`, `\n`, `\r`).
fn isLabelWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}
