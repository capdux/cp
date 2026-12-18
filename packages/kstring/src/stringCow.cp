// Clone-on-write immutable UTF-8 key string (`KStringCow`).
// 1:1 port of `kstring/src/string_cow.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Ordering,
    BoxedStr,
    CowStr,
    compareBytes,
    hashBytes,
    copyBytesToVec,
    appendBytes,
    formatDebugStr,
} from "./backend.cp";
import { KStringRef, KStringRefKind } from "./stringRef.cp";
import { KString } from "./string.cp";

/// Discriminant for `KStringCow`.
pub enum KStringCowKind {
    Borrowed,
    Owned,
}

/// A clone-on-write reference to a UTF-8 encoded, immutable string that
/// preserves `'static` singletons and inline strings without unnecessary
/// allocations.
///
/// Mirrors `kstring::KStringCow<'s>` (`KStringCowBase<'s, DefaultStr>`).
pub struct KStringCow {
    pub kind: KStringCowKind = KStringCowKind.Owned;
    pub borrowed: []const u8 = "";
    pub owned: KString;

    /// Create a new empty `KStringCow`.
    pub static fn new(): KStringCow {
        return KStringCow.fromStatic("");
    }

    /// Create a reference to `'static` data.
    pub static fn fromStatic(other: []const u8): KStringCow {
        return KStringCow {
            kind: KStringCowKind.Owned,
            borrowed: "",
            owned: KString.fromStatic(other),
        };
    }

    /// Create an owned `KStringCow` from a `BoxedStr`.
    pub static fn fromBoxed(other: BoxedStr): KStringCow {
        return KStringCow {
            kind: KStringCowKind.Owned,
            borrowed: "",
            owned: KString.fromBoxed(other),
        };
    }

    /// Create an owned `KStringCow` from a `CpVec<u8>`.
    pub static fn fromString(other: CpVec<u8>): KStringCow {
        return KStringCow {
            kind: KStringCowKind.Owned,
            borrowed: "",
            owned: KString.fromString(other),
        };
    }

    /// Create a borrowed `KStringCow` from a string slice.
    pub static fn fromRef(other: []const u8): KStringCow {
        return KStringCow {
            kind: KStringCowKind.Borrowed,
            borrowed: other,
            owned: KString.new(),
        };
    }

    /// Create an owned `KStringCow` from a `KString`.
    pub static fn fromKString(other: KString): KStringCow {
        return KStringCow {
            kind: KStringCowKind.Owned,
            borrowed: "",
            owned: other,
        };
    }

    /// Create a `KStringCow` from a `KStringRef`, preserving `'static` singletons.
    pub static fn fromKStringRef(other: KStringRef): KStringCow {
        if (other.kind == KStringRefKind.Singleton) {
            return KStringCow.fromStatic(other.data);
        }
        return KStringCow.fromRef(other.data);
    }

    /// Parses/constructs an owned `KStringCow` from a string slice (`FromStr`).
    pub static fn fromStr(s: []const u8): KStringCow {
        return KStringCow.fromString(copyBytesToVec(s));
    }

    /// Returns `true` if this `KStringCow` holds a borrowed slice.
    pub fn isBorrowed(): bool {
        return _.kind == KStringCowKind.Borrowed;
    }

    /// Returns `true` if this `KStringCow` holds an owned `KString`.
    pub fn isOwned(): bool {
        return _.kind == KStringCowKind.Owned;
    }

    /// Get a `KStringRef` borrowing this string.
    pub fn asRef(): KStringRef {
        if (_.kind == KStringCowKind.Borrowed) {
            return KStringRef.fromRef(_.borrowed);
        }
        return _.owned.asRef();
    }

    /// Clone or convert the data into an owned `KString`.
    pub fn intoOwned(): KString {
        if (_.kind == KStringCowKind.Borrowed) {
            return KString.fromRef(_.borrowed);
        }
        return _.owned.clone();
    }

    /// Extracts a string slice containing the entire `KStringCow`.
    pub fn asStr(): []const u8 {
        if (_.kind == KStringCowKind.Borrowed) {
            return _.borrowed;
        }
        return _.owned.asStr();
    }

    /// Extracts the underlying UTF-8 byte slice.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.asStr().len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Convert to a mutable `CpVec<u8>`, cloning the data if necessary.
    pub fn intoString(): CpVec<u8> {
        return copyBytesToVec(_.asStr());
    }

    /// Convert to a `BoxedStr`, cloning the data if necessary.
    pub fn intoBoxedStr(): BoxedStr {
        return BoxedStr.fromStr(_.asStr());
    }

    /// Convert to a `CowStr`.
    pub fn intoCowStr(): CowStr {
        if (_.kind == KStringCowKind.Borrowed) {
            return CowStr.fromBorrowed(_.borrowed);
        }
        return _.owned.intoCowStr();
    }

    /// Clones this `KStringCow`.
    pub fn clone(): KStringCow {
        if (_.kind == KStringCowKind.Borrowed) {
            return KStringCow.fromRef(_.borrowed);
        }
        return KStringCow.fromKString(_.owned.clone());
    }

    /// Releases any owned heap memory.
    pub fn deinit(*_) {
        _.owned.deinit();
    }

    /// Equality against another `KStringCow`.
    pub fn eql(other: KStringCow): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison against another `KStringCow`.
    pub fn cmp(other: KStringCow): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Lexicographical comparison against a string slice.
    pub fn cmpStr(other: []const u8): Ordering {
        return compareBytes(_.asStr(), other);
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

/// Alias mirroring `kstring::KStringCowBase`.
pub type KStringCowBase = KStringCow;
