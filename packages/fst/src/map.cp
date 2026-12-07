// High-level FST `Map`, `MapBuilder`, `MapStream`, `MapStreamBuilder`, and `MapOpBuilder`.
// Mirrors fst/src/map.rs.
const std = @import("std");
import { FstError } from "./error.cp";
import { Output, StreamItem } from "./types.cp";
import { RawBuilder } from "./builder.cp";
import { RawFst, RawStream, RawStreamBuilder, emptyFstBytes } from "./raw_fst.cp";
import { Automaton } from "./automaton.cp";
import { OpBuilder, OpItem, Union, Intersection, Difference, SymmetricDifference } from "./ops.cp";

/// A key-value entry used for building or inspecting an FST `Map`.
pub struct MapEntry {
    pub key: []const u8,
    pub value: u64,

    pub static fn new(key: []const u8, value: u64): MapEntry {
        return MapEntry { key: key, value: value };
    }
}

/// An immutable, lexicographically ordered map from byte strings to `u64` backed by a minimal FST.
pub struct Map {
    pub raw: RawFst,
    pub owned_buf: ([]u8)?,
    pub alloc: std.mem.Allocator?,

    /// Wraps a borrowed serialized FST v3 byte slice as a `Map` (zero-copy).
    pub static fn fromBytes(data: []const u8): FstError!Map {
        const raw = try RawFst.fromBytes(data);
        return Map { raw: raw, owned_buf: null, alloc: null };
    }

    /// Creates an empty owned `Map`.
    pub static fn empty(alloc: std.mem.Allocator): !Map {
        const buf = try emptyFstBytes(alloc);
        const raw = try RawFst.fromBytes(buf);
        return Map { raw: raw, owned_buf: buf, alloc: alloc };
    }

    /// Builds an owned `Map` from a strictly sorted slice of `MapEntry` pairs.
    pub static fn fromEntries(alloc: std.mem.Allocator, entries: []const MapEntry): !Map {
        let b = try MapBuilder.memory(alloc);
        defer b.deinit();
        for (i of 0..entries.len) {
            try b.insert(entries[i].key, entries[i].value);
        }
        return b.intoMap();
    }

    pub fn deinit(*_) {
        if (buf := _.owned_buf) {
            if (a := _.alloc) {
                a.free(buf);
            }
            _.owned_buf = null;
        }
    }

    pub fn containsKey(key: []const u8): bool {
        return _.raw.containsKey(key);
    }

    /// Looks up `key` and returns its `u64` value, or `null` if absent.
    pub fn get(key: []const u8): u64? {
        const out = _.raw.get(key) orelse return null;
        return out.val;
    }

    /// Inverse lookup: finds a key whose associated value equals `value` (monotonic outputs).
    pub fn getKey(alloc: std.mem.Allocator, value: u64): !([]u8)? {
        return _.raw.getKey(alloc, value);
    }

    pub fn getKeyInto(value: u64, out_key: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !bool {
        return _.raw.getKeyInto(value, out_key, alloc);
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

    /// Returns a lexicographical stream over all `(key, value)` pairs in this map.
    pub fn stream(alloc: std.mem.Allocator): !MapStream {
        return MapStream { inner: try _.raw.stream(alloc) };
    }

    /// Returns a range query stream builder (`ge`, `gt`, `le`, `lt`).
    pub fn range(): MapStreamBuilder {
        return MapStreamBuilder { inner: _.raw.range() };
    }

    /// Returns an automaton-filtered stream builder.
    pub fn search(aut: Automaton): MapStreamBuilder {
        return MapStreamBuilder { inner: _.raw.search(aut) };
    }

    /// Returns a stream over all keys in lexicographical order.
    pub fn keys(alloc: std.mem.Allocator): !MapKeys {
        return MapKeys { inner: try _.raw.stream(alloc) };
    }

    /// Returns a stream over all values in key-lexicographical order.
    pub fn values(alloc: std.mem.Allocator): !MapValues {
        return MapValues { inner: try _.raw.stream(alloc) };
    }
}

/// Streaming builder for constructing a `Map` from strictly sorted `(key, u64)` pairs.
pub struct MapBuilder {
    pub inner: RawBuilder,
    pub alloc: std.mem.Allocator,

    pub static fn memory(alloc: std.mem.Allocator): !MapBuilder {
        return MapBuilder {
            inner: try RawBuilder.memory(alloc),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Inserts `(key, val)`. Returns `DuplicateKey` or `OutOfOrder` if keys are not strictly ascending.
    pub fn insert(*_, key: []const u8, val: u64): !void {
        try _.inner.insert(key, val);
    }

    pub fn bytesWritten(): usize {
        return _.inner.bytesWritten();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn finishBytes(*_): ![]u8 {
        return _.inner.finishBytes();
    }

    pub fn intoMap(*_): !Map {
        const buf = try _.inner.finishBytes();
        const raw = try RawFst.fromBytes(buf);
        return Map { raw: raw, owned_buf: buf, alloc: _.alloc };
    }
}

/// Lexicographical `(key, value)` stream yielded by `Map.stream`, `Map.range`, or `Map.search`.
pub struct MapStream {
    pub inner: RawStream,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): !MapEntry? {
        const item = (try _.inner.next()) orelse return null;
        return MapEntry { key: item.key, value: item.output.val };
    }
}

/// Stream over keys of a `Map`.
pub struct MapKeys {
    pub inner: RawStream,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): !([]const u8)? {
        const item = (try _.inner.next()) orelse return null;
        return item.key;
    }
}

/// Stream over values of a `Map`.
pub struct MapValues {
    pub inner: RawStream,

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn next(*_): !u64? {
        const item = (try _.inner.next()) orelse return null;
        return item.output.val;
    }
}

/// Builder for bounded / automaton-filtered `MapStream`s.
pub struct MapStreamBuilder {
    pub inner: RawStreamBuilder,

    pub fn ge(key: []const u8): MapStreamBuilder {
        return MapStreamBuilder { inner: _.inner.ge(key) };
    }

    pub fn gt(key: []const u8): MapStreamBuilder {
        return MapStreamBuilder { inner: _.inner.gt(key) };
    }

    pub fn le(key: []const u8): MapStreamBuilder {
        return MapStreamBuilder { inner: _.inner.le(key) };
    }

    pub fn lt(key: []const u8): MapStreamBuilder {
        return MapStreamBuilder { inner: _.inner.lt(key) };
    }

    pub fn intoStream(alloc: std.mem.Allocator): !MapStream {
        return MapStream { inner: try _.inner.intoStream(alloc) };
    }
}

/// Multi-map operation builder (`unionOp`, `intersectionOp`, `differenceOp`, `symmetricDifferenceOp`).
pub struct MapOpBuilder {
    pub inner: OpBuilder,

    pub static fn init(alloc: std.mem.Allocator): MapOpBuilder {
        return MapOpBuilder { inner: OpBuilder.init(alloc) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn addMap(*_, m: Map): !void {
        try _.inner.addFst(m.raw);
    }

    pub fn addStream(*_, st: MapStream): !void {
        try _.inner.add(st.inner);
    }

    pub fn unionOp(*_): !Union {
        return _.inner.unionOp();
    }

    pub fn intersectionOp(*_): !Intersection {
        return _.inner.intersectionOp();
    }

    pub fn differenceOp(*_): !Difference {
        return _.inner.differenceOp();
    }

    pub fn symmetricDifferenceOp(*_): !SymmetricDifference {
        return _.inner.symmetricDifferenceOp();
    }
}

pub type FstMap = Map;
