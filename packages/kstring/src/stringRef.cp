// Borrowed or static reference to an immutable UTF-8 string (`KStringRef`).
// 1:1 port of `kstring/src/string_ref.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Ordering,
    BoxedStr,
    compareBytes,
    hashBytes,
    copyBytesToVec,
    appendBytes,
    formatDebugStr,
} from "./backend.cp";

/// Discriminant for `KStringRef` preserving `'static` singleton provenance.
pub enum KStringRefKind {
    Borrowed,
    Singleton,
}

/// A reference to a UTF-8 encoded, immutable string that preserves `'static`
/// singleton information so promoting to an owned `KString` can avoid allocating.
///
/// Mirrors `kstring::KStringRef<'s>`.
pub struct KStringRef {
    pub kind: KStringRefKind = KStringRefKind.Singleton;
    pub data: []const u8 = "";

    /// Create a new empty `KStringRef`.
    pub static fn new(): KStringRef {
        return KStringRef.fromStatic("");
    }

    /// Create a reference to `'static` data.
    pub static fn fromStatic(other: []const u8): KStringRef {
        return KStringRef {
            kind: KStringRefKind.Singleton,
            data: other,
        };
    }

    /// Create a reference to borrowed data.
    pub static fn fromRef(other: []const u8): KStringRef {
        return KStringRef {
            kind: KStringRefKind.Borrowed,
            data: other,
        };
    }

    /// Create a `KStringRef` from a `BoxedStr`.
    pub static fn fromBoxed(other: BoxedStr): KStringRef {
        return KStringRef.fromRef(other.asStr());
    }

    /// Extracts a string slice containing the entire `KStringRef`.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Extracts the underlying UTF-8 byte slice.
    pub fn asBytes(): []const u8 {
        return _.data;
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Returns `true` if backed by a `'static` singleton slice.
    pub fn isStatic(): bool {
        return _.kind == KStringRefKind.Singleton;
    }

    /// Returns `true` if backed by a non-static borrowed slice.
    pub fn isBorrowed(): bool {
        return _.kind == KStringRefKind.Borrowed;
    }

    /// Convert to a mutable string type (`CpVec<u8>`), cloning the data.
    pub fn intoMut(): CpVec<u8> {
        return copyBytesToVec(_.data);
    }

    /// Convert into a `BoxedStr` by cloning the data.
    pub fn toBoxedStr(): BoxedStr {
        return BoxedStr.fromStr(_.data);
    }

    /// Equality against another `KStringRef`.
    pub fn eql(other: KStringRef): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.data, other);
    }

    /// Lexicographical comparison against another `KStringRef`.
    pub fn cmp(other: KStringRef): Ordering {
        return compareBytes(_.data, other.data);
    }

    /// Lexicographical comparison against a string slice.
    pub fn cmpStr(other: []const u8): Ordering {
        return compareBytes(_.data, other);
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.data);
    }

    /// Writes Debug representation (`Singleton("...")` or `Borrowed("...")`) to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        if (_.kind == KStringRefKind.Singleton) {
            appendBytes(out, "Singleton(");
        } else {
            appendBytes(out, "Borrowed(");
        }
        formatDebugStr(out, _.data);
        out.push(')');
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.data);
    }
}
