// Multi-FST streaming set/map algebra: Union, Intersection, Difference, SymmetricDifference.
// Mirrors fst/src/raw/ops.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Output } from "./types.cp";
import { RawFst, RawStream } from "./raw_fst.cp";

/// A value yielded by a multi-stream FST operation, tagged with the index of the source stream.
pub struct IndexedValue {
    pub index: usize,
    pub value: u64,

    pub static fn new(index: usize, value: u64): IndexedValue {
        return IndexedValue { index: index, value: value };
    }

    pub fn eql(other: IndexedValue): bool {
        return _.index == other.index && _.value == other.value;
    }
}

/// A single item yielded by `Union`, `Intersection`, `Difference`, or `SymmetricDifference`.
pub struct OpItem {
    pub key: []const u8,
    pub values: []const IndexedValue,
}

/// One buffered stream slot inside `StreamHeap`.
struct StreamSlot {
    stream: RawStream,
    cur_key: std.ArrayListUnmanaged(u8),
    cur_val: u64,
    active: bool,
    index: usize,

    pub static fn init(stream: RawStream, index: usize): StreamSlot {
        return StreamSlot {
            stream: stream,
            cur_key: .empty,
            cur_val: 0,
            active: false,
            index: index,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stream.deinit();
        _.cur_key.deinit(alloc);
    }

    pub fn advance(*_, alloc: std.mem.Allocator): !bool {
        if (item := try _.stream.next()) {
            _.cur_key.clearRetainingCapacity();
            try _.cur_key.appendSlice(alloc, item.key);
            _.cur_val = item.output.val;
            _.active = true;
            return true;
        }
        _.active = false;
        return false;
    }
}

/// Coordinates K sorted `RawStream`s in lockstep lexicographical order.
struct StreamMerger {
    alloc: std.mem.Allocator,
    slots: std.ArrayListUnmanaged(StreamSlot),
    out_key: std.ArrayListUnmanaged(u8),
    out_vals: std.ArrayListUnmanaged(IndexedValue),

    pub static fn init(alloc: std.mem.Allocator, streams: []RawStream): !StreamMerger {
        let slots = ManagedVec<StreamSlot>.init(alloc);
        errdefer {
            for (i of 0..slots.items.len) {
                slots.items[i].deinit(alloc);
            }
            slots.deinit();
        }
        for (i of 0..streams.len) {
            let slot = StreamSlot.init(streams[i], i);
            * = try slot.advance(alloc);
            try slots.push(slot);
        }
        return StreamMerger {
            alloc: alloc,
            slots: slots,
            out_key: .empty,
            out_vals: .empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.slots.items.len) {
            _.slots.items[i].deinit(_.alloc);
        }
        _.slots.deinit(_.alloc);
        _.out_key.deinit(_.alloc);
        _.out_vals.deinit(_.alloc);
    }

    pub fn streamCount(): usize {
        return _.slots.items.len;
    }

    /// Finds the lexicographically smallest active key across all streams, collects all
    /// `(index, value)` pairs for that key, and advances those streams.
    pub fn nextMinGroup(*_): !OpItem? {
        let min_idx: usize? = null;
        for (i of 0.._.slots.items.len) {
            if (!_.slots.items[i].active) continue;
            if (mi := min_idx) {
                if (std.mem.order(u8, _.slots.items[i].cur_key.items, _.slots.items[mi].cur_key.items) == .lt) {
                    min_idx = i;
                }
            } else {
                min_idx = i;
            }
        }
        const winner = min_idx orelse return null;

        _.out_key.clearRetainingCapacity();
        try _.out_key.appendSlice(_.alloc, _.slots.items[winner].cur_key.items);
        _.out_vals.clearRetainingCapacity();

        for (i of 0.._.slots.items.len) {
            if (!_.slots.items[i].active) continue;
            if (std.mem.eql(u8, _.slots.items[i].cur_key.items, _.out_key.items)) {
                try _.out_vals.append(_.alloc, IndexedValue {
                    index: _.slots.items[i].index,
                    value: _.slots.items[i].cur_val,
                });
                * = try _.slots.items[i].advance(_.alloc);
            }
        }

        return OpItem {
            key: _.out_key.items,
            values: _.out_vals.items,
        };
    }
}

/// Union stream: yields every key present in at least one input stream.
pub struct Union {
    merger: StreamMerger,

    pub static fn init(alloc: std.mem.Allocator, streams: []RawStream): !Union {
        return Union { merger: try StreamMerger.init(alloc, streams) };
    }

    pub fn deinit(*_) {
        _.merger.deinit();
    }

    pub fn next(*_): !OpItem? {
        return _.merger.nextMinGroup();
    }
}

/// Intersection stream: yields only keys present in ALL input streams.
pub struct Intersection {
    merger: StreamMerger,

    pub static fn init(alloc: std.mem.Allocator, streams: []RawStream): !Intersection {
        return Intersection { merger: try StreamMerger.init(alloc, streams) };
    }

    pub fn deinit(*_) {
        _.merger.deinit();
    }

    pub fn next(*_): !OpItem? {
        const needed = _.merger.streamCount();
        if (needed == 0) return null;
        while (item := try _.merger.nextMinGroup()) {
            if (item.values.len == needed) {
                return item;
            }
        }
        return null;
    }
}

/// Difference stream: yields keys present in stream 0 and absent from all streams `1..K`.
pub struct Difference {
    merger: StreamMerger,

    pub static fn init(alloc: std.mem.Allocator, streams: []RawStream): !Difference {
        return Difference { merger: try StreamMerger.init(alloc, streams) };
    }

    pub fn deinit(*_) {
        _.merger.deinit();
    }

    pub fn next(*_): !OpItem? {
        if (_.merger.streamCount() == 0) return null;
        while (item := try _.merger.nextMinGroup()) {
            if (item.values.len == 1 && item.values[0].index == 0) {
                return item;
            }
        }
        return null;
    }
}

/// SymmetricDifference stream: yields keys present in an odd number of input streams.
pub struct SymmetricDifference {
    merger: StreamMerger,

    pub static fn init(alloc: std.mem.Allocator, streams: []RawStream): !SymmetricDifference {
        return SymmetricDifference { merger: try StreamMerger.init(alloc, streams) };
    }

    pub fn deinit(*_) {
        _.merger.deinit();
    }

    pub fn next(*_): !OpItem? {
        while (item := try _.merger.nextMinGroup()) {
            if ((item.values.len & 1) == 1) {
                return item;
            }
        }
        return null;
    }
}

/// Builder for composing multi-FST set/map operations (`union`, `intersection`, `difference`, `symmetricDifference`).
pub struct OpBuilder {
    pub alloc: std.mem.Allocator,
    pub streams: std.ArrayListUnmanaged(RawStream),

    pub static fn init(alloc: std.mem.Allocator): OpBuilder {
        return OpBuilder {
            alloc: alloc,
            streams: .empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.streams.items.len) {
            _.streams.items[i].deinit();
        }
        _.streams.deinit(_.alloc);
    }

    /// Adds an already-constructed `RawStream` to this operation builder (takes ownership).
    pub fn add(*_, stream: RawStream): !void {
        try _.streams.append(_.alloc, stream);
    }

    /// Adds a full stream over `fst` to this operation builder.
    pub fn addFst(*_, fst: RawFst): !void {
        const s = try fst.stream(_.alloc);
        try _.streams.append(_.alloc, s);
    }

    pub fn unionOp(*_): !Union {
        const owned = try _.streams.toOwnedSlice(_.alloc);
        defer { unsafe { _.alloc.free(owned); } }
        return Union.init(_.alloc, owned);
    }

    pub fn intersectionOp(*_): !Intersection {
        const owned = try _.streams.toOwnedSlice(_.alloc);
        defer { unsafe { _.alloc.free(owned); } }
        return Intersection.init(_.alloc, owned);
    }

    pub fn differenceOp(*_): !Difference {
        const owned = try _.streams.toOwnedSlice(_.alloc);
        defer { unsafe { _.alloc.free(owned); } }
        return Difference.init(_.alloc, owned);
    }

    pub fn symmetricDifferenceOp(*_): !SymmetricDifference {
        const owned = try _.streams.toOwnedSlice(_.alloc);
        defer { unsafe { _.alloc.free(owned); } }
        return SymmetricDifference.init(_.alloc, owned);
    }
}
