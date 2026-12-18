// Owned, immutable UTF-8 key string optimized for map keys (`KString` / `KStringMaxInline` / `KStringArc` / `KStringRc`).
// 1:1 port of `kstring/src/string.rs`.
//
// Representations:
// - `Singleton`: zero-allocation reference to `'static` string literals
// - `Inline`: small strings stored inline in a fixed stack buffer (15 or 22 bytes)
// - `Owned`: heap-allocated string (`BoxedStr`, `ArcStr`, or `RcStr`)

const std = @import("std");
import { CpVec } from "cap:col";
import {
    Ordering,
    BoxedStr,
    ArcStr,
    RcStr,
    CowStr,
    compareBytes,
    hashBytes,
    copyBytesToVec,
    appendBytes,
    formatDebugStr,
} from "./backend.cp";
import {
    ALIGNED_INLINE_CAPACITY,
    MAX_INLINE_CAPACITY,
    StackString15,
    StackString22,
} from "./stack.cp";
import { KStringRef, KStringRefKind } from "./stringRef.cp";

/// Storage representation tag for `KString` variants.
pub enum KStringTag {
    Singleton,
    Inline,
    Owned,
}

/// A UTF-8 encoded, immutable string optimized for map keys using `BoxedStr`
/// heap backend and 15-byte aligned inline storage.
///
/// Mirrors `kstring::KString` (`KStringBase<BoxedStr>`).
pub struct KString {
    pub tag: KStringTag = KStringTag.Singleton;
    pub singleton: []const u8 = "";
    pub inlined: StackString15 = StackString15 {};
    pub owned: BoxedStr;

    /// Create a new empty `KString` (zero-allocation singleton).
    pub static fn new(): KString {
        return KString.fromStatic("");
    }

    /// Alias for `KString.new()` matching `KString::EMPTY`.
    pub static fn empty(): KString {
        return KString.fromStatic("");
    }

    /// Create a reference to `'static` data without heap allocation.
    pub static fn fromStatic(other: []const u8): KString {
        return KString {
            tag: KStringTag.Singleton,
            singleton: other,
            inlined: StackString15.empty(),
            owned: BoxedStr.empty(),
        };
    }

    /// Create an inline string if `other.len <= 15`, otherwise return `null`.
    pub static fn tryInline(other: []const u8): KString? {
        if (s := StackString15.tryNew(other)) {
            return KString {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: s,
                owned: BoxedStr.empty(),
            };
        }
        return null;
    }

    /// Create an owned `KString` directly from a `BoxedStr`.
    pub static fn fromBoxed(other: BoxedStr): KString {
        return KString {
            tag: KStringTag.Owned,
            singleton: "",
            inlined: StackString15.empty(),
            owned: other,
        };
    }

    /// Create an owned `KString` from a `CpVec<u8>`, inlining it if it fits
    /// within `ALIGNED_INLINE_CAPACITY` (15 bytes).
    pub static fn fromString(other: CpVec<u8>): KString {
        let owned_buf = CpVec<u8> { data: other.data, len: other.len, cap: other.cap };
        if (owned_buf.len <= ALIGNED_INLINE_CAPACITY) {
            const s = StackString15.new(owned_buf.asSlice());
            owned_buf.deinit();
            return KString {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: s,
                owned: BoxedStr.empty(),
            };
        }
        return KString.fromBoxed(BoxedStr.fromString(owned_buf));
    }

    /// Create an owned `KString` optimally from a borrowed string slice:
    /// stores inline if `other.len <= 15`, otherwise allocates on the heap.
    pub static fn fromRef(other: []const u8): KString {
        if (other.len <= ALIGNED_INLINE_CAPACITY) {
            return KString {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: StackString15.new(other),
                owned: BoxedStr.empty(),
            };
        }
        return KString {
            tag: KStringTag.Owned,
            singleton: "",
            inlined: StackString15.empty(),
            owned: BoxedStr.fromStr(other),
        };
    }

    /// Parses/constructs a `KString` from a string slice (mirrors `FromStr`).
    pub static fn fromStr(s: []const u8): KString {
        return KString.fromRef(s);
    }

    /// Promotes a `KStringRef` into an owned `KString`, preserving `'static`
    /// singletons without allocating.
    pub static fn fromKStringRef(other: KStringRef): KString {
        if (other.kind == KStringRefKind.Singleton) {
            return KString.fromStatic(other.data);
        }
        return KString.fromRef(other.data);
    }

    /// Returns `true` if backed by a `'static` singleton.
    pub fn isSingleton(): bool {
        return _.tag == KStringTag.Singleton;
    }

    /// Returns `true` if stored inline on the stack.
    pub fn isInline(): bool {
        return _.tag == KStringTag.Inline;
    }

    /// Returns `true` if stored on the heap.
    pub fn isOwned(): bool {
        return _.tag == KStringTag.Owned;
    }

    /// Get a `KStringRef` preserving `'static` singleton provenance.
    pub fn asRef(): KStringRef {
        return switch (_.tag) {
            KStringTag.Singleton => KStringRef.fromStatic(_.singleton),
            KStringTag.Inline => KStringRef.fromRef(_.inlined.asStr()),
            KStringTag.Owned => KStringRef.fromRef(_.owned.asStr()),
        };
    }

    /// Extracts a string slice containing the entire `KString`.
    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            KStringTag.Singleton => _.singleton,
            KStringTag.Inline => _.inlined.asStr(),
            KStringTag.Owned => _.owned.asStr(),
        };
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

    /// Convert to a mutable `CpVec<u8>`, cloning if necessary.
    pub fn intoString(): CpVec<u8> {
        return copyBytesToVec(_.asStr());
    }

    /// Convert to a `BoxedStr`, cloning if necessary.
    pub fn intoBoxedStr(): BoxedStr {
        return BoxedStr.fromStr(_.asStr());
    }

    /// Convert to a `CowStr` (borrowed for singletons, owned otherwise).
    pub fn intoCowStr(): CowStr {
        if (_.tag == KStringTag.Singleton) {
            return CowStr.fromBorrowed(_.singleton);
        }
        return CowStr.fromOwned(copyBytesToVec(_.asStr()));
    }

    /// Clones this `KString` (zero-allocation for `Singleton` and `Inline`).
    pub fn clone(): KString {
        return switch (_.tag) {
            KStringTag.Singleton => KString.fromStatic(_.singleton),
            KStringTag.Inline => KString {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: _.inlined,
                owned: BoxedStr.empty(),
            },
            KStringTag.Owned => KString {
                tag: KStringTag.Owned,
                singleton: "",
                inlined: StackString15.empty(),
                owned: _.owned.clone(),
            },
        };
    }

    /// Releases any heap-allocated memory held by this `KString`.
    pub fn deinit(*_) {
        _.owned.deinit();
    }

    /// Equality against another `KString`.
    pub fn eql(other: KString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison against another `KString`.
    pub fn cmp(other: KString): Ordering {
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

    /// Returns `true` if this string starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.asStr(), prefix);
    }

    /// Returns `true` if this string ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.asStr(), suffix);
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

/// `KString` variant with `max_inline` enabled (22-byte inline capacity).
pub struct KStringMaxInline {
    pub tag: KStringTag = KStringTag.Singleton;
    pub singleton: []const u8 = "";
    pub inlined: StackString22 = StackString22 {};
    pub owned: BoxedStr;

    /// Create a new empty `KStringMaxInline`.
    pub static fn new(): KStringMaxInline {
        return KStringMaxInline.fromStatic("");
    }

    /// Create from `'static` data.
    pub static fn fromStatic(other: []const u8): KStringMaxInline {
        return KStringMaxInline {
            tag: KStringTag.Singleton,
            singleton: other,
            inlined: StackString22.empty(),
            owned: BoxedStr.empty(),
        };
    }

    /// Create an inline string if `other.len <= 22`, otherwise return `null`.
    pub static fn tryInline(other: []const u8): KStringMaxInline? {
        if (s := StackString22.tryNew(other)) {
            return KStringMaxInline {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: s,
                owned: BoxedStr.empty(),
            };
        }
        return null;
    }

    /// Create optimally from a borrowed string slice (inline up to 22 bytes).
    pub static fn fromRef(other: []const u8): KStringMaxInline {
        if (other.len <= MAX_INLINE_CAPACITY) {
            return KStringMaxInline {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: StackString22.new(other),
                owned: BoxedStr.empty(),
            };
        }
        return KStringMaxInline {
            tag: KStringTag.Owned,
            singleton: "",
            inlined: StackString22.empty(),
            owned: BoxedStr.fromStr(other),
        };
    }

    /// Extracts string slice.
    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            KStringTag.Singleton => _.singleton,
            KStringTag.Inline => _.inlined.asStr(),
            KStringTag.Owned => _.owned.asStr(),
        };
    }

    /// Returns `true` if stored inline.
    pub fn isInline(): bool {
        return _.tag == KStringTag.Inline;
    }

    /// Returns byte length.
    pub fn len(): usize {
        return _.asStr().len;
    }

    /// Releases heap memory.
    pub fn deinit(*_) {
        _.owned.deinit();
    }
}

/// `KString` variant backed by `ArcStr` (`KStringBase<ArcStr>`).
pub struct KStringArc {
    pub tag: KStringTag = KStringTag.Singleton;
    pub singleton: []const u8 = "";
    pub inlined: StackString15 = StackString15 {};
    pub owned: ArcStr;

    /// Create an empty `KStringArc`.
    pub static fn new(): KStringArc {
        return KStringArc.fromStatic("");
    }

    /// Create from `'static` data.
    pub static fn fromStatic(other: []const u8): KStringArc {
        return KStringArc {
            tag: KStringTag.Singleton,
            singleton: other,
            inlined: StackString15.empty(),
            owned: ArcStr.empty(),
        };
    }

    /// Create from borrowed slice (inline <= 15 bytes, else `ArcStr`).
    pub static fn fromRef(other: []const u8): KStringArc {
        if (other.len <= ALIGNED_INLINE_CAPACITY) {
            return KStringArc {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: StackString15.new(other),
                owned: ArcStr.empty(),
            };
        }
        return KStringArc {
            tag: KStringTag.Owned,
            singleton: "",
            inlined: StackString15.empty(),
            owned: ArcStr.fromStr(other),
        };
    }

    /// Extracts string slice.
    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            KStringTag.Singleton => _.singleton,
            KStringTag.Inline => _.inlined.asStr(),
            KStringTag.Owned => _.owned.asStr(),
        };
    }

    /// Clones this `KStringArc`.
    pub fn clone(): KStringArc {
        return switch (_.tag) {
            KStringTag.Singleton => KStringArc.fromStatic(_.singleton),
            KStringTag.Inline => KStringArc {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: _.inlined,
                owned: ArcStr.empty(),
            },
            KStringTag.Owned => KStringArc {
                tag: KStringTag.Owned,
                singleton: "",
                inlined: StackString15.empty(),
                owned: _.owned.clone(),
            },
        };
    }

    /// Releases heap memory.
    pub fn deinit(*_) {
        _.owned.deinit();
    }
}

/// `KString` variant backed by `RcStr` (`KStringBase<RcStr>`).
pub struct KStringRc {
    pub tag: KStringTag = KStringTag.Singleton;
    pub singleton: []const u8 = "";
    pub inlined: StackString15 = StackString15 {};
    pub owned: RcStr;

    /// Create an empty `KStringRc`.
    pub static fn new(): KStringRc {
        return KStringRc.fromStatic("");
    }

    /// Create from `'static` data.
    pub static fn fromStatic(other: []const u8): KStringRc {
        return KStringRc {
            tag: KStringTag.Singleton,
            singleton: other,
            inlined: StackString15.empty(),
            owned: RcStr.empty(),
        };
    }

    /// Create from borrowed slice (inline <= 15 bytes, else `RcStr`).
    pub static fn fromRef(other: []const u8): KStringRc {
        if (other.len <= ALIGNED_INLINE_CAPACITY) {
            return KStringRc {
                tag: KStringTag.Inline,
                singleton: "",
                inlined: StackString15.new(other),
                owned: RcStr.empty(),
            };
        }
        return KStringRc {
            tag: KStringTag.Owned,
            singleton: "",
            inlined: StackString15.empty(),
            owned: RcStr.fromStr(other),
        };
    }

    /// Extracts string slice.
    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            KStringTag.Singleton => _.singleton,
            KStringTag.Inline => _.inlined.asStr(),
            KStringTag.Owned => _.owned.asStr(),
        };
    }

    /// Releases heap memory.
    pub fn deinit(*_) {
        _.owned.deinit();
    }
}

/// Convenience alias mirroring `kstring::KStringBase`.
pub type KStringBase = KString;
