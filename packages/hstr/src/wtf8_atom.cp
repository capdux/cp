// Interned WTF-8 string `Wtf8Atom` (mirroring hstr/src/wtf8_atom.rs).
const std = @import("std");
import { TaggedValue, MAX_INLINE_LEN } from "./tagged_value.cp";
import { Wtf8, Wtf8Buf, Wtf8Error } from "./wtf8.cp";
import { validateWtf8, validateUtf8 } from "./wtf8_codec.cp";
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

/// A potentially ill-formed UTF-8 (WTF-8) interned string with inline SSO (up to 7 bytes)
/// and O(1) equality for atoms interned in the same `AtomStore`.
pub struct Wtf8Atom {
    pub unsafe_data: TaggedValue,

    /// Create an empty `Wtf8Atom` (""), stored inline with zero allocation.
    pub static fn empty(): Wtf8Atom {
        return Wtf8Atom { unsafe_data: TaggedValue.emptyInline() };
    }

    /// Create an inline `Wtf8Atom` from 0..=7 valid WTF-8 bytes without any store or allocator.
    pub static fn inlineFromBytes(bytes: []const u8): Wtf8Atom? {
        if (bytes.len > MAX_INLINE_LEN || !validateWtf8(bytes)) return null;
        return Wtf8Atom { unsafe_data: TaggedValue.newInline(bytes).? };
    }

    /// Intern a `Wtf8` slice inside `store`.
    pub static fn fromWtf8In(store: *AtomStore, w: Wtf8): !Wtf8Atom {
        const tv = try store.internTagged(w.bytes);
        return Wtf8Atom { unsafe_data: tv };
    }

    /// Validate and intern raw bytes as a `Wtf8Atom` inside `store`.
    pub static fn fromBytesIn(store: *AtomStore, bytes: []const u8): !Wtf8Atom {
        if (!validateWtf8(bytes)) return Wtf8Error.InvalidWtf8;
        const tv = try store.internTagged(bytes);
        return Wtf8Atom { unsafe_data: tv };
    }

    /// Intern a valid UTF-8 string slice as a `Wtf8Atom` inside `store`.
    pub static fn fromStrIn(store: *AtomStore, s: []const u8): !Wtf8Atom {
        const tv = try store.internTagged(s);
        return Wtf8Atom { unsafe_data: tv };
    }

    /// Create an uninterned `Wtf8Atom` backed by `alloc` (inline if <= 7 bytes).
    pub static fn fromBytesUninterned(alloc: std.mem.Allocator, bytes: []const u8): !Wtf8Atom {
        if (!validateWtf8(bytes)) return Wtf8Error.InvalidWtf8;
        const tv = try uninternedTagged(alloc, bytes);
        return Wtf8Atom { unsafe_data: tv };
    }

    /// Create a `Wtf8Atom` from a `Wtf8Buf` inside `store`.
    pub static fn fromWtf8BufIn(store: *AtomStore, buf: Wtf8Buf): !Wtf8Atom {
        return Wtf8Atom.fromWtf8In(store, buf.asWtf8());
    }

    /// Increment reference count (O(1); no-op for inline SSO).
    pub fn clone(): Wtf8Atom {
        return Wtf8Atom { unsafe_data: retainTagged(_.unsafe_data) };
    }

    /// Decrement reference count and free if last owner (no-op for inline SSO).
    pub fn deinit() {
        releaseTagged(_.unsafe_data);
    }

    pub fn isInline(): bool {
        return _.unsafe_data.isInline();
    }

    pub fn isDynamic(): bool {
        return _.unsafe_data.isDynamic();
    }

    pub fn len(): usize {
        return taggedLen(_.unsafe_data);
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the strong reference count for dynamic atoms, or 0 for inline SSO atoms.
    pub fn strongCount(): usize {
        if (_.unsafe_data.isDynamic()) {
            return AtomEntry.fromTagged(_.unsafe_data).strongCount();
        }
        return 0;
    }

    /// Copies the atom's bytes into a caller-provided buffer `inline_buf` (needed only if inline)
    /// and returns a slice valid as long as `inline_buf` and the atom live.
    pub fn asBytes(inline_buf: *[7]u8): []const u8 {
        if (_.unsafe_data.isInline()) {
            return _.unsafe_data.copyInlineTo(inline_buf);
        }
        return AtomEntry.fromTagged(_.unsafe_data).data;
    }

    /// Returns the borrowed `Wtf8` view using `inline_buf` if inline.
    pub fn asWtf8(inline_buf: *[7]u8): Wtf8 {
        return Wtf8 { bytes: _.asBytes(inline_buf) };
    }

    /// Returns a UTF-8 slice if this `Wtf8Atom` contains no unpaired surrogates.
    pub fn asStr(inline_buf: *[7]u8): ([]const u8)? {
        const b = _.asBytes(inline_buf);
        if (validateUtf8(b)) return b;
        return null;
    }

    /// Returns true if this `Wtf8Atom` is valid UTF-8 (no unpaired surrogates).
    pub fn isValidUtf8(): bool {
        let buf: [7]u8 = undefined;
        return validateUtf8(_.asBytes(&buf));
    }

    /// Allocates a UTF-8 string replacing unpaired surrogates with U+FFFD.
    pub fn toStringLossy(alloc: std.mem.Allocator): ![]u8 {
        let buf: [7]u8 = undefined;
        return _.asWtf8(&buf).toStringLossy(alloc);
    }

    /// Allocates an owned copy of the raw WTF-8 bytes.
    pub fn toOwnedBytes(alloc: std.mem.Allocator): ![]u8 {
        let buf: [7]u8 = undefined;
        return unsafe { alloc.dupe(u8, _.asBytes(&buf)) };
    }

    /// O(1) equality check (pointer/inline bit equality fast path).
    pub fn eql(other: Wtf8Atom): bool {
        return taggedEql(_.unsafe_data, other.unsafe_data);
    }

    pub fn eqlBytes(bytes: []const u8): bool {
        return taggedEqlBytes(_.unsafe_data, bytes);
    }

    pub fn cmp(other: Wtf8Atom): std.math.Order {
        return taggedCmp(_.unsafe_data, other.unsafe_data);
    }

    pub fn hashVal(): u64 {
        return taggedHash(_.unsafe_data);
    }

    pub fn startsWith(prefix: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.startsWith(u8, _.asBytes(&buf), prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.endsWith(u8, _.asBytes(&buf), suffix);
    }

    pub fn contains(needle: []const u8): bool {
        let buf: [7]u8 = undefined;
        return std.mem.indexOf(u8, _.asBytes(&buf), needle) != null;
    }

    /// Returns a new `Wtf8Atom` with ASCII bytes converted to lowercase (uses stack buffer for <= 64B).
    pub fn toAsciiLowercaseIn(store: *AtomStore): !Wtf8Atom {
        let ibuf: [7]u8 = undefined;
        const src = _.asBytes(&ibuf);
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
            return Wtf8Atom.fromBytesIn(store, stack_buf[0..src.len]);
        }
        let heap_buf = try unsafe { store.alloc.alloc(u8, src.len) };
        defer { unsafe { store.alloc.free(heap_buf); } }
        for (i of 0..src.len) {
            const c = src[i];
            heap_buf[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
        }
        return Wtf8Atom.fromBytesIn(store, heap_buf);
    }

    /// Returns a new `Wtf8Atom` with ASCII bytes converted to uppercase (uses stack buffer for <= 64B).
    pub fn toAsciiUppercaseIn(store: *AtomStore): !Wtf8Atom {
        let ibuf: [7]u8 = undefined;
        const src = _.asBytes(&ibuf);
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
            return Wtf8Atom.fromBytesIn(store, stack_buf[0..src.len]);
        }
        let heap_buf = try unsafe { store.alloc.alloc(u8, src.len) };
        defer { unsafe { store.alloc.free(heap_buf); } }
        for (i of 0..src.len) {
            const c = src[i];
            heap_buf[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        }
        return Wtf8Atom.fromBytesIn(store, heap_buf);
    }
}
