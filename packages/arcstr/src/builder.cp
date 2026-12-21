// Incremental `ArcStrBuilder` and deduplicating `ArcStrPool` for efficient
// construction and sharing of `ArcStr` values.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ArcStrError } from "./packed.cp";
import { ArcStr, Substr } from "./arc_str.cp";

/// Growable UTF-8 buffer that finalizes into an immutable `ArcStr` or `Substr`.
pub struct ArcStrBuilder {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),

    /// Creates an empty `ArcStrBuilder`.
    pub static fn init(alloc: std.mem.Allocator): ArcStrBuilder {
        return ArcStrBuilder {
            alloc: alloc,
            buf: std.ArrayList(u8).empty,
        };
    }

    /// Creates an `ArcStrBuilder` with pre-allocated byte capacity.
    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): ArcStrError!ArcStrBuilder {
        let buf = OwnedBytes.init(alloc);
        buf.reserve(cap) catch return ArcStrError.OutOfMemory;
        return ArcStrBuilder {
            alloc: alloc,
            buf: buf,
        };
    }

    /// Releases the internal staging buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Returns the number of bytes currently buffered.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Returns `true` if no bytes have been pushed.
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    /// Returns a view of the currently buffered UTF-8 bytes.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Clears the buffer while keeping its allocated capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Appends a UTF-8 string slice.
    pub fn pushStr(*_, s: []const u8): ArcStrError!void {
        _.buf.appendSlice(_.alloc, s) catch return ArcStrError.OutOfMemory;
    }

    /// Appends a single ASCII byte.
    pub fn pushByte(*_, b: u8): ArcStrError!void {
        _.buf.append(_.alloc, b) catch return ArcStrError.OutOfMemory;
    }

    /// Appends a Unicode scalar value encoded as UTF-8.
    pub fn pushChar(*_, cp: u21): ArcStrError!void {
        let tmp: [4]u8 = [0, 0, 0, 0];
        const n = std.unicode.utf8Encode(cp, &tmp) catch return ArcStrError.InvalidUtf8;
        _.buf.appendSlice(_.alloc, tmp[0..n]) catch return ArcStrError.OutOfMemory;
    }

    /// Appends an `ArcStr`'s contents.
    pub fn pushArcStr(*_, s: *const ArcStr): ArcStrError!void {
        return _.pushStr(s.asStr());
    }

    /// Appends a `Substr`'s contents.
    pub fn pushSubstr(*_, s: *const Substr): ArcStrError!void {
        return _.pushStr(s.asStr());
    }

    /// Appends `s` repeated `count` times.
    pub fn pushRepeat(*_, s: []const u8, count: usize): ArcStrError!void {
        if (s.len == 0 || count == 0) {
            return;
        }
        for (i of 0..count) {
            * = i;
            _.buf.appendSlice(_.alloc, s) catch return ArcStrError.OutOfMemory;
        }
    }

    /// Finalizes the buffered contents into a new `ArcStr` without clearing the builder.
    pub fn build(): ArcStrError!ArcStr {
        return ArcStr.fromSlice(_.alloc, _.buf.items);
    }

    /// Finalizes the buffered contents into a new `ArcStr` and resets the builder.
    pub fn finish(*_): ArcStrError!ArcStr {
        const arc = try ArcStr.fromSlice(_.alloc, _.buf.items);
        _.buf.clearRetainingCapacity();
        return arc;
    }

    /// Finalizes the buffered contents into a full `Substr` and resets the builder.
    pub fn finishSubstr(*_): ArcStrError!Substr {
        const arc = try _.finish();
        return Substr.full(arc);
    }
}

/// Simple string interning pool that hands out shared `ArcStr` clones for
/// identical strings, ensuring O(1) cloning and `ptrEq` identity.
pub struct ArcStrPool {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(ArcStr),

    /// Creates an empty interning pool.
    pub static fn init(alloc: std.mem.Allocator): ArcStrPool {
        return ArcStrPool {
            alloc: alloc,
            entries: std.ArrayList(ArcStr).empty,
        };
    }

    /// Releases all retained `ArcStr` entries and internal storage.
    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.alloc);
    }

    /// Returns the number of distinct strings stored in the pool.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if the pool contains no entries.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Interns `s`, returning a cloned `ArcStr` sharing the existing buffer if
    /// already present, or allocating and storing a new `ArcStr` otherwise.
    pub fn intern(*_, s: []const u8): ArcStrError!ArcStr {
        if (s.len == 0) {
            return ArcStr.new();
        }
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].eqlSlice(s)) {
                return _.entries.items[i].clone();
            }
        }
        const created = try ArcStr.fromSlice(_.alloc, s);
        _.entries.append(_.alloc, created.clone()) catch {
            let tmp = created;
            tmp.deinit();
            return ArcStrError.OutOfMemory;
        };
        return created;
    }

    /// Interns a static literal without heap allocation if not already present.
    pub fn internStatic(*_, s: []const u8): ArcStrError!ArcStr {
        if (s.len == 0) {
            return ArcStr.new();
        }
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].eqlSlice(s)) {
                return _.entries.items[i].clone();
            }
        }
        const created = ArcStr.literal(s);
        _.entries.append(_.alloc, created) catch return ArcStrError.OutOfMemory;
        return created;
    }

    /// Returns `true` if the pool already contains a string equal to `s`.
    pub fn contains(s: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].eqlSlice(s)) {
                return true;
            }
        }
        return false;
    }
}
