// Heap-allocated string backends for `kstring`.
// 1:1 port of `kstring/src/backend.rs`.
//
// Provides `BoxedStr`, `ArcStr`, `RcStr`, `DefaultStr`, and `CowStr`
// with uniform construction, borrowing, comparison, hashing, and formatting.

const std = @import("std");
import { CpVec } from "cap:col";

/// Lexicographical ordering result matching `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Compares two byte slices lexicographically.
pub fn compareBytes(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) return Ordering.Less;
        if (a[i] > b[i]) return Ordering.Greater;
        i += 1;
    }
    if (a.len < b.len) return Ordering.Less;
    if (a.len > b.len) return Ordering.Greater;
    return Ordering.Equal;
}

/// Computes a fast 64-bit FNV-1a hash over UTF-8 string bytes.
pub fn hashBytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < bytes.len) {
        h = h ^ (bytes[i] as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Copies a byte slice into a freshly allocated `CpVec<u8>`.
pub fn copyBytesToVec(s: []const u8): CpVec<u8> {
    let out: CpVec<u8> = CpVec<u8>.new();
    let i: usize = 0;
    while (i < s.len) {
        out.push(s[i]);
        i += 1;
    }
    return out;
}

/// Appends `bytes` onto `out`.
pub fn appendBytes(out: *CpVec<u8>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        out.push(bytes[i]);
        i += 1;
    }
}

/// Formats a UTF-8 string slice in Rust Debug format (`"..."` with standard escapes).
pub fn formatDebugStr(out: *CpVec<u8>, s: []const u8) {
    out.push('"');
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\') {
            appendBytes(out, "\\\\");
        } else if (b == '"') {
            appendBytes(out, "\\\"");
        } else if (b == '\n') {
            appendBytes(out, "\\n");
        } else if (b == '\r') {
            appendBytes(out, "\\r");
        } else if (b == '\t') {
            appendBytes(out, "\\t");
        } else {
            out.push(b);
        }
        i += 1;
    }
    out.push('"');
}

/// Backend strategy tag identifying heap storage semantics.
pub enum HeapStrKind {
    Boxed,
    Arc,
    Rc,
}

/// Fast allocations, O(n) clones.
/// Mirrors `kstring::backend::BoxedStr` (`Box<str>`).
pub struct BoxedStr {
    pub data: CpVec<u8>;

    /// Creates an empty `BoxedStr`.
    pub static fn empty(): BoxedStr {
        let v: CpVec<u8> = CpVec<u8>.new();
        return BoxedStr { data: v };
    }

    /// Creates a `BoxedStr` by copying `other`.
    pub static fn fromStr(other: []const u8): BoxedStr {
        return BoxedStr { data: copyBytesToVec(other) };
    }

    /// Takes ownership of a `CpVec<u8>` buffer as a `BoxedStr`.
    pub static fn fromString(other: CpVec<u8>): BoxedStr {
        return BoxedStr { data: other };
    }

    /// Identity conversion from `BoxedStr`.
    pub static fn fromBoxedStr(other: BoxedStr): BoxedStr {
        return other;
    }

    /// Returns the string slice view.
    pub fn asStr(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the raw byte slice view.
    pub fn asBytes(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Clones the underlying heap buffer.
    pub fn clone(): BoxedStr {
        return BoxedStr.fromStr(_.asStr());
    }

    /// Releases the underlying heap buffer.
    pub fn deinit(*_) {
        _.data.deinit();
    }

    /// Equality against another `BoxedStr`.
    pub fn eql(other: BoxedStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: BoxedStr): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Cross-thread reference-counted string backend.
/// Mirrors `kstring::backend::ArcStr` (`Arc<str>`).
pub struct ArcStr {
    pub data: CpVec<u8>;
    pub strong_count: usize = 1;

    /// Creates an empty `ArcStr`.
    pub static fn empty(): ArcStr {
        let v: CpVec<u8> = CpVec<u8>.new();
        return ArcStr { data: v, strong_count: 1 };
    }

    /// Creates an `ArcStr` from a string slice.
    pub static fn fromStr(other: []const u8): ArcStr {
        return ArcStr { data: copyBytesToVec(other), strong_count: 1 };
    }

    /// Creates an `ArcStr` from an owned `CpVec<u8>`.
    pub static fn fromString(other: CpVec<u8>): ArcStr {
        return ArcStr { data: other, strong_count: 1 };
    }

    /// Creates an `ArcStr` from a `BoxedStr`.
    pub static fn fromBoxedStr(other: BoxedStr): ArcStr {
        return ArcStr { data: other.data, strong_count: 1 };
    }

    /// Returns the string slice view.
    pub fn asStr(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the raw byte slice view.
    pub fn asBytes(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Clones this `ArcStr`.
    pub fn clone(): ArcStr {
        return ArcStr.fromStr(_.asStr());
    }

    /// Releases the underlying buffer.
    pub fn deinit(*_) {
        _.data.deinit();
    }

    /// Equality against another `ArcStr`.
    pub fn eql(other: ArcStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: ArcStr): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Single-threaded reference-counted string backend.
/// Mirrors `kstring::backend::RcStr` (`Rc<str>`).
pub struct RcStr {
    pub data: CpVec<u8>;
    pub strong_count: usize = 1;

    /// Creates an empty `RcStr`.
    pub static fn empty(): RcStr {
        let v: CpVec<u8> = CpVec<u8>.new();
        return RcStr { data: v, strong_count: 1 };
    }

    /// Creates an `RcStr` from a string slice.
    pub static fn fromStr(other: []const u8): RcStr {
        return RcStr { data: copyBytesToVec(other), strong_count: 1 };
    }

    /// Creates an `RcStr` from an owned `CpVec<u8>`.
    pub static fn fromString(other: CpVec<u8>): RcStr {
        return RcStr { data: other, strong_count: 1 };
    }

    /// Creates an `RcStr` from a `BoxedStr`.
    pub static fn fromBoxedStr(other: BoxedStr): RcStr {
        return RcStr { data: other.data, strong_count: 1 };
    }

    /// Returns the string slice view.
    pub fn asStr(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the raw byte slice view.
    pub fn asBytes(): []const u8 {
        return _.data.asSlice();
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Clones this `RcStr`.
    pub fn clone(): RcStr {
        return RcStr.fromStr(_.asStr());
    }

    /// Releases the underlying buffer.
    pub fn deinit(*_) {
        _.data.deinit();
    }

    /// Equality against another `RcStr`.
    pub fn eql(other: RcStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: RcStr): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Default heap string backend (`BoxedStr`, matching default `kstring` feature flags).
pub type DefaultStr = BoxedStr;

/// Clone-on-write string mirroring `alloc::borrow::Cow<'a, str>`.
pub enum CowStrKind {
    Borrowed,
    Owned,
}

/// Clone-on-write string returned by `KString.intoCowStr` and `KStringCow.intoCowStr`.
pub struct CowStr {
    pub kind: CowStrKind = CowStrKind.Borrowed;
    pub borrowed: []const u8 = "";
    pub owned: CpVec<u8>;

    /// Constructs a borrowed `CowStr`.
    pub static fn fromBorrowed(s: []const u8): CowStr {
        let empty_v: CpVec<u8> = CpVec<u8>.new();
        return CowStr {
            kind: CowStrKind.Borrowed,
            borrowed: s,
            owned: empty_v,
        };
    }

    /// Constructs an owned `CowStr` from a `CpVec<u8>`.
    pub static fn fromOwned(v: CpVec<u8>): CowStr {
        return CowStr {
            kind: CowStrKind.Owned,
            borrowed: "",
            owned: v,
        };
    }

    /// Returns `true` if this `CowStr` is borrowed.
    pub fn isBorrowed(): bool {
        return _.kind == CowStrKind.Borrowed;
    }

    /// Returns `true` if this `CowStr` is owned.
    pub fn isOwned(): bool {
        return _.kind == CowStrKind.Owned;
    }

    /// Extracts the underlying string slice.
    pub fn asStr(): []const u8 {
        if (_.kind == CowStrKind.Borrowed) {
            return _.borrowed;
        }
        return _.owned.asSlice();
    }

    /// Releases owned storage if any.
    pub fn deinit(*_) {
        _.owned.deinit();
    }
}
