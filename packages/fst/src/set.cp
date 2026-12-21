// High-level FST `Set`, `SetBuilder`, `SetStream`, `SetStreamBuilder`, and `SetOpBuilder`.
// Mirrors fst/src/set.rs.
const std = @import("std");
import { FstError } from "./error.cp";
import { Output, Bound } from "./types.cp";
import { RawBuilder } from "./builder.cp";
import { RawFst, RawStream, RawStreamBuilder, emptyFstBytes } from "./raw_fst.cp";
import { Automaton } from "./automaton.cp";
import { OpBuilder, Union, Intersection, Difference, SymmetricDifference } from "./ops.cp";

/// An immutable, lexicographically ordered set of byte strings backed by a minimal FST.
pub struct Set {
    pub raw: RawFst,
    pub owned_buf: ([]u8)?,
    pub alloc: std.mem.Allocator?,

    /// Wraps a borrowed serialized FST v3 byte slice as a `Set` (zero-copy).
    pub static fn fromBytes(data: []const u8): FstError!Set {
        const raw = try RawFst.fromBytes(data);
        return Set { raw: raw, owned_buf: null, alloc: null };
    }

    /// Creates an empty owned `Set`.
    pub static fn empty(alloc: std.mem.Allocator): !Set {
        const buf = try emptyFstBytes(alloc);
        const raw = try RawFst.fromBytes(buf);
        return Set { raw: raw, owned_buf: buf, alloc: alloc };
    }

    /// Builds an owned `Set` from a sorted slice of byte strings.
    pub static fn fromSlice(alloc: std.mem.Allocator, keys: []const []const u8): !Set {
        let b = try SetBuilder.memory(alloc);
        defer b.deinit();
        for (i of 0..keys.len) {
            try b.insert(keys[i]);
        }
        return b.intoSet();
    }

    pub fn deinit(*_) {
        if (buf := _.owned_buf) {
            if (a := _.alloc) {
                a.free(buf);
            }
            _.owned_buf = null;
        }
    }

    pub fn contains(key: []const u8): bool {
        return _.raw.containsKey(key);
    }

    pub fn len(): usize {
        return _.raw.len();
    }

    pub fn isEmpty(): bool {
        return _.raw.isEmpty();
    }

    pub fn asBytes(): []const u8 {
        return _.raw.asBytes();
    }

    pub fn asFst(): RawFst {
        return _.raw;
    }

    pub fn verify(): FstError!void {
        return _.raw.verify();
    }

    /// Returns a lexicographical stream over all keys in this set.
    pub fn stream(alloc: std.mem.Allocator): !SetStream {
        return SetStream { inner: try _.raw.stream(alloc) };
    }

    /// Returns a range query stream builder (`ge`, `gt`, `le`, `lt`).
    pub fn range(): SetStreamBuilder {
        return SetStreamBuilder { inner: _.raw.range() };
    }

    /// Returns an automaton-filtered stream builder.
    pub fn search(aut: Automaton): SetStreamBuilder {
        return SetStreamBuilder { inner: _.raw.search(aut) };
    }

    /// Returns true if this set and `other` have no elements in common.
    pub fn isDisjoint(alloc: std.mem.Allocator, other: Set): !bool {
        let op = SetOpBuilder.init(alloc);
        defer op.deinit();
        try op.addSet(_);
        try op.addSet(other);
        let inter = try op.intersectionOp();
        defer inter.deinit();
        return (try inter.next()) == null;
    }

    /// Returns true if every element of this set is contained in `other`.
    pub fn isSubset(alloc: std.mem.Allocator, other: Set): !bool {
        let op = SetOpBuilder.init(alloc);
        defer op.deinit();
        try op.addSet(_);
        try op.addSet(other);
        let diff = try op.differenceOp();
        defer diff.deinit();
        return (try diff.next()) == null;
    }

    /// Returns true if every element of `other` is contained in this set.
    pub fn isSuperset(alloc: std.mem.Allocator, other: Set): !bool {
        return other.isSubset(alloc, _);
    }
}

/// Streaming builder for constructing a `Set` from lexicographically sorted keys.
pub struct SetBuilder {
    pub inner: RawBuilder,
    pub alloc: std.mem.Allocator,

    pub static fn memory(alloc: std.mem.Allocator): !SetBuilder {
        return SetBuilder {
            inner: try RawBuilder.memory(alloc),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Inserts a key into the set (duplicates are ignored; out-of-order keys return `OutOfOrder`).
    pub fn insert(*_, key: []const u8): !void {
        try _.inner.add(key);
    }

    pub fn bytesWritten(): usize {
        return _.inner.bytesWritten();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    /// Finalizes the set and returns the serialized binary FST v3 bytes.
    pub fn finishBytes(*_): ![]u8 {
        return _.inner.finishBytes();
    }

    /// Finalizes and returns an owned `Set`.
    pub fn intoSet(*_): !Set {
        const buf = try _.inner.finishBytes();
        const raw = try RawFst.fromBytes(buf);
        return Set { raw: raw, owned_buf: buf, alloc: _.alloc };
    }
}

/// Lexicographical key stream yielded by `Set.stream`, `Set.range`, or `Set.search`.
pub struct SetStream {
    pub inner: RawStream,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Returns the next key in the stream, or `null` when exhausted.
    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }

    /// Collects all remaining keys as owned slices into an `ArrayListUnmanaged([]u8)`.
    pub fn collectOwned(*_, alloc: std.mem.Allocator): !std.ArrayListUnmanaged([]u8) {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            for (i of 0..out.items.len) {
                unsafe { alloc.free(out.items[i]); }
            }
            out.deinit(alloc);
        }
        while (k := try _.next()) {
            const dup = try unsafe { alloc.dupe(u8, k) };
            try out.append(alloc, dup);
        }
        return out;
    }
}

/// Builder for bounded / automaton-filtered `SetStream`s.
pub struct SetStreamBuilder {
    pub inner: RawStreamBuilder,

    pub fn ge(key: []const u8): SetStreamBuilder {
        return SetStreamBuilder { inner: _.inner.ge(key) };
    }

    pub fn gt(key: []const u8): SetStreamBuilder {
        return SetStreamBuilder { inner: _.inner.gt(key) };
    }

    pub fn le(key: []const u8): SetStreamBuilder {
        return SetStreamBuilder { inner: _.inner.le(key) };
    }

    pub fn lt(key: []const u8): SetStreamBuilder {
        return SetStreamBuilder { inner: _.inner.lt(key) };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !SetStream {
        return SetStream { inner: try _.inner.intoStream(alloc) };
    }
}

/// Streaming set union yielding keys present in any added set.
pub struct SetUnion {
    pub inner: Union,
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }
}

/// Streaming set intersection yielding keys present in all added sets.
pub struct SetIntersection {
    pub inner: Intersection,
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }
}

/// Streaming set difference yielding keys in the first set and absent from all others.
pub struct SetDifference {
    pub inner: Difference,
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }
}

/// Streaming symmetric difference yielding keys in an odd number of sets.
pub struct SetSymmetricDifference {
    pub inner: SymmetricDifference,
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }
}

/// Multi-set operation builder (`unionOp`, `intersectionOp`, `differenceOp`, `symmetricDifferenceOp`).
pub struct SetOpBuilder {
    pub inner: OpBuilder,

    pub static fn init(alloc: std.mem.Allocator): SetOpBuilder {
        return SetOpBuilder { inner: OpBuilder.init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn addSet(*_, s: Set): !void {
        try _.inner.addFst(s.raw);
    }

    pub fn addStream(*_, st: SetStream): !void {
        try _.inner.add(st.inner);
    }

    pub fn unionOp(*_): !SetUnion {
        return SetUnion { inner: try _.inner.unionOp() };
    }

    pub fn intersectionOp(*_): !SetIntersection {
        return SetIntersection { inner: try _.inner.intersectionOp() };
    }

    pub fn differenceOp(*_): !SetDifference {
        return SetDifference { inner: try _.inner.differenceOp() };
    }

    pub fn symmetricDifferenceOp(*_): !SetSymmetricDifference {
        return SetSymmetricDifference { inner: try _.inner.symmetricDifferenceOp() };
    }
}

pub type FstSet = Set;
