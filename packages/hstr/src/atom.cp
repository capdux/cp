// UTF-8 interned string `Atom` and `CachedAtom` (mirroring hstr/src/lib.rs).
const std = @import("std");
import { TaggedValue, MAX_INLINE_LEN } from "./tagged_value.cp";
import { Wtf8, Wtf8Error } from "./wtf8.cp";
import {
    AtomEntry,
    AtomStore,
    uninternedTagged,
    retainTagged,
    releaseTagged,
    taggedLen,
    taggedHash,
    taggedEql,
    taggedEqlBytes,
    taggedCmp,
} from "./store.cp";
import { Wtf8Atom } from "./wtf8_atom.cp";

/// Create an inline SSO `Atom` from a short UTF-8 string (<= 7 bytes) with zero allocation.
/// Returns `null` if `s.len > MAX_INLINE_LEN`.
pub fn inlineAtom(s: []const u8): Atom? {
    if (s.len > MAX_INLINE_LEN) return null;
    return Atom { unsafe_data: TaggedValue.newInline(s).? };
}

/// An immutable, interned UTF-8 string with:
/// - Zero-allocation inline SSO for strings up to 7 bytes (`MAX_INLINE_LEN`)
/// - Reference-counted deduplicated storage in `AtomStore` for longer strings
/// - O(1) equality check (`eql`) when two atoms share the same store or are inline
pub struct Atom {
    pub unsafe_data: TaggedValue,

    /// Default empty `Atom` (""), stored inline.
    pub static fn default(): Atom {
        return Atom { unsafe_data: TaggedValue.emptyInline() };
    }

    /// Intern a UTF-8 string inside `store`.
    pub static fn newIn(store: *AtomStore, s: []const u8): !Atom {
        const tv = try store.internTagged(s);
        return Atom { unsafe_data: tv };
    }

    /// Create an uninterned `Atom` backed by `alloc` (inline if <= 7 bytes).
    pub static fn newUninterned(alloc: std.mem.Allocator, s: []const u8): !Atom {
        const tv = try uninternedTagged(alloc, s);
        return Atom { unsafe_data: tv };
    }

    /// Convert a `Wtf8Atom` into an `Atom` if it is valid UTF-8 (transfers ownership on success).
    pub static fn fromWtf8Atom(w: Wtf8Atom): Wtf8Error!Atom {
        if (!w.isValidUtf8()) return Wtf8Error.InvalidUtf8;
        return Atom { unsafe_data: w.unsafe_data };
    }

    /// Convert this `Atom` into a `Wtf8Atom` (zero cost, transfers ownership).
    pub fn intoWtf8Atom(): Wtf8Atom {
        return Wtf8Atom { unsafe_data: _.unsafe_data };
    }

    /// Increment reference count (O(1); no-op for inline SSO).
    pub fn clone(): Atom {
        return Atom { unsafe_data: retainTagged(_.unsafe_data) };
    }

    /// Decrement reference count and free if last owner (no-op for inline SSO).
    pub fn deinit() {
        releaseTagged(_.unsafe_data);
    }

    /// True if stored inline (<= 7 bytes).
    pub fn isInline(): bool {
        return _.unsafe_data.isInline();
    }

    /// True if stored as a heap-allocated `AtomEntry`.
    pub fn isDynamic(): bool {
        return _.unsafe_data.isDynamic();
    }

    /// Returns the UTF-8 byte length.
    pub fn len(): usize {
        return taggedLen(_.unsafe_data);
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the strong reference count for dynamic atoms, or 0 for inline atoms.
    pub fn strongCount(): usize {
        if (_.unsafe_data.isDynamic()) {
            return AtomEntry.fromTagged(_.unsafe_data).strongCount();
        }
        return 0;
    }

    /// Returns the UTF-8 string slice using `inline_buf` if stored inline.
    pub fn asStr(inline_buf: *[7]u8): []const u8 {
        if (_.unsafe_data.isInline()) {
            return _.unsafe_data.copyInlineTo(inline_buf);
        }
        return AtomEntry.fromTagged(_.unsafe_data).data;
    }

    /// Returns the raw UTF-8 bytes using `inline_buf` if stored inline.
    pub fn asBytes(inline_buf: *[7]u8): []const u8 {
        return _.asStr(inline_buf);
    }

    /// Allocates an owned copy of the UTF-8 string.
    pub fn toOwnedStr(alloc: std.mem.Allocator): ![]u8 {
        let buf: [7]u8 = undefined;
        return unsafe { alloc.dupe(u8, _.asStr(&buf)) };
    }

    /// O(1) equality check when both atoms are inline or interned in the same `AtomStore`.
    pub fn eql(other: Atom): bool {
        return taggedEql(_.unsafe_data, other.unsafe_data);
    }

    /// Equality check against a raw UTF-8 string slice.
    pub fn eqlStr(s: []const u8): bool {
        return taggedEqlBytes(_.unsafe_data, s);
    }

    /// Lexicographical UTF-8 comparison.
    pub fn cmp(other: Atom): std.math.Order {
        return taggedCmp(_.unsafe_data, other.unsafe_data);
    }

    /// Returns the 64-bit hash of the string.
    pub fn hashVal(): u64 {
        return taggedHash(_.unsafe_data);
    }

    pub fn startsWith(prefix: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.startsWith(u8, _.asStr(&buf), prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.endsWith(u8, _.asStr(&buf), suffix);
    }

    pub fn contains(needle: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.indexOf(u8, _.asStr(&buf), needle) != null;
    }

    pub fn eqIgnoreAsciiCase(other: Atom): bool {
        if (_.unsafe_data.raw == other.unsafe_data.raw) return true;
        let b1: [7]u8 = undefined;
        let b2: [7]u8 = undefined;
        return std.ascii.eqlIgnoreCase(_.asStr(&b1), other.asStr(&b2));
    }

    pub fn eqIgnoreAsciiCaseStr(s: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.ascii.eqlIgnoreCase(_.asStr(&buf), s);
    }

    /// Returns a new `Atom` with ASCII letters converted to lowercase (interned in `store`).
    /// Uses a 64-byte stack fast-path matching upstream `hstr::Atom::to_ascii_lowercase`.
    pub fn toAsciiLowercaseIn(store: *AtomStore): !Atom {
        let ibuf: [7]u8 = undefined;
        const src = _.asStr(&ibuf);
        let has_upper = false;
        for (i of 0..src.len) {
            if (src[i] >= 'A' && src[i] <= 'Z') {
                has_upper = true;
                break;
            }
        }
        if (!has_upper) return _.clone();
        if (src.len <= 64) {
            let stack_buf: [64]u8 = undefined;
            for (i of 0..src.len) {
                const c = src[i];
                stack_buf[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
            }
            return Atom.newIn(store, stack_buf[0..src.len]);
        }
        let heap_buf = try unsafe { store.alloc.alloc(u8, src.len) };
        defer { unsafe { store.alloc.free(heap_buf); } }
        for (i of 0..src.len) {
            const c = src[i];
            heap_buf[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
        }
        return Atom.newIn(store, heap_buf);
    }

    /// Returns a new `Atom` with ASCII letters converted to uppercase (interned in `store`).
    pub fn toAsciiUppercaseIn(store: *AtomStore): !Atom {
        let ibuf: [7]u8 = undefined;
        const src = _.asStr(&ibuf);
        let has_lower = false;
        for (i of 0..src.len) {
            if (src[i] >= 'a' && src[i] <= 'z') {
                has_lower = true;
                break;
            }
        }
        if (!has_lower) return _.clone();
        if (src.len <= 64) {
            let stack_buf: [64]u8 = undefined;
            for (i of 0..src.len) {
                const c = src[i];
                stack_buf[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
            }
            return Atom.newIn(store, stack_buf[0..src.len]);
        }
        let heap_buf = try unsafe { store.alloc.alloc(u8, src.len) };
        defer { unsafe { store.alloc.free(heap_buf); } }
        for (i of 0..src.len) {
            const c = src[i];
            heap_buf[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        }
        return Atom.newIn(store, heap_buf);
    }

    /// Concatenates this atom with `suffix` and interns the result in `store`.
    pub fn concatIn(store: *AtomStore, suffix: []const u8): !Atom {
        let ibuf: [7]u8 = undefined;
        const src = _.asStr(&ibuf);
        const total = src.len + suffix.len;
        if (total <= 64) {
            let stack_buf: [64]u8 = undefined;
            @memcpy(stack_buf[0..src.len], src);
            @memcpy(stack_buf[src.len..total], suffix);
            return Atom.newIn(store, stack_buf[0..total]);
        }
        const heap_buf = try unsafe { store.alloc.alloc(u8, total) };
        defer { unsafe { store.alloc.free(heap_buf); } }
        @memcpy(heap_buf[0..src.len], src);
        @memcpy(heap_buf[src.len..total], suffix);
        return Atom.newIn(store, heap_buf);
    }
}

/// Lazily initialized cached atom cell (mirrors `hstr::CachedAtom`).
pub struct CachedAtom {
    pub cached: Atom?,

    pub static fn init(): CachedAtom {
        return CachedAtom { cached: null };
    }

    pub fn getOrInit(*_, store: *AtomStore, text: []const u8): !Atom {
        if (a := _.cached) {
            return a.clone();
        }
        const created = try Atom.newIn(store, text);
        _.cached = created.clone();
        return created;
    }

    pub fn deinit(*_) {
        if (a := _.cached) {
            a.deinit();
            _.cached = null;
        }
    }
}

/// Convenience helper mirroring `AtomStore::atom(&mut self, text)`.
pub fn storeAtom(store: *AtomStore, text: []const u8): !Atom {
    return Atom.newIn(store, text);
}

/// Convenience helper mirroring `AtomStore::wtf8_atom(&mut self, text)`.
pub fn storeWtf8Atom(store: *AtomStore, w: Wtf8): !Wtf8Atom {
    return Wtf8Atom.fromWtf8In(store, w);
}
