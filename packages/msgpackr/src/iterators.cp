// msgpackr iterators & incremental chunk unpacker (1:1 port of iterators.js)
const std = @import("std");
import {
    DEFAULT_MAX_INCOMPLETE_BUFFER_SIZE,
    MsgpackrError, Options, Value,
} from "./types.cp";
import { Packr } from "./pack.cp";
import { Unpackr } from "./unpack.cp";
import { StructureScanner } from "./scan.cp";

pub struct ChunkState {
    pub allocator: std.mem.Allocator;
    pub unpackr: Unpackr;
    pub scanner: StructureScanner;
    pub max_incomplete_buffer_size: usize;
    pub incomplete_buffer: std.ArrayList(u8);
    pub incomplete_needed: usize = 0;
    pub has_incomplete: bool = false;

    pub static fn init(allocator: std.mem.Allocator, options: Options): ChunkState! {
        const opts = options.withSequential();
        let scanner = try StructureScanner.init(allocator);
        errdefer scanner.deinit();
        return ChunkState {
            allocator: allocator,
            unpackr: Unpackr.init(allocator, opts),
            scanner: scanner,
            max_incomplete_buffer_size: options.max_incomplete_buffer_size,
            incomplete_buffer: .empty,
        };
    }

    pub fn deinit(*_) {
        _.unpackr.deinit();
        _.scanner.deinit();
        _.incomplete_buffer.deinit(_.allocator);
    }

    pub fn hasIncomplete(): bool {
        return _.has_incomplete && _.incomplete_buffer.items.len > 0;
    }

    pub fn resetIncomplete(*_) {
        _.incomplete_buffer.clearRetainingCapacity();
        _.incomplete_needed = 0;
        _.has_incomplete = false;
    }
}

/// Unpacks all complete values from `chunk`, holding any trailing incomplete value in `state`.
/// Uses `StructureScanner` to avoid re-unpacking large fragmented values across chunks.
pub fn unpackChunk(state: *ChunkState, chunk: []const u8): ([]Value)! {
    const alloc = state.allocator;
    if (chunk.len == 0) return &[];

    let source: []const u8 = chunk;
    if (state.has_incomplete) {
        const new_len = state.incomplete_buffer.items.len + chunk.len;
        if (new_len > state.max_incomplete_buffer_size) {
            state.resetIncomplete();
            return MsgpackrError.MaxIncompleteBufferExceeded;
        }
        try state.incomplete_buffer.appendSlice(alloc, chunk);
        if (new_len < state.incomplete_needed) {
            return &[];
        }
        source = state.incomplete_buffer.items;
    }

    let values: std.ArrayList(Value) = .empty;
    errdefer {
        for (i of 0..values.items.len) values.items[i].deinit(alloc);
        values.deinit(alloc);
    }

    let pos: usize = 0;
    while (pos < source.len) {
        try state.scanner.reset();
        const rem = source[pos..];
        const framed = try state.scanner.scan(&state.unpackr, rem, rem.len);
        if (!framed) {
            // Incomplete value at tail — hold remaining bytes
            const tail = source[pos..];
            if (tail.len > state.max_incomplete_buffer_size) {
                state.resetIncomplete();
                return MsgpackrError.MaxIncompleteBufferExceeded;
            }
            if (state.has_incomplete) {
                // Shift tail to front of incomplete_buffer
                if (pos > 0) {
                    std.mem.copyForwards(u8, state.incomplete_buffer.items[0..tail.len], tail);
                    state.incomplete_buffer.shrinkRetainingCapacity(tail.len);
                }
            } else {
                state.incomplete_buffer.clearRetainingCapacity();
                try state.incomplete_buffer.appendSlice(alloc, tail);
            }
            state.has_incomplete = true;
            state.incomplete_needed = state.scanner.needed_length;
            return values.toOwnedSlice(alloc);
        }

        const value_end = if (state.scanner.unframeable) rem.len else state.scanner.position;
        state.unpackr.src = rem;
        state.unpackr.position = 0;
        state.unpackr.src_end = value_end;
        const val = state.unpackr.readValue(0) catch e => {
            if (e == MsgpackrError.UnexpectedEnd) {
                const tail = source[pos..];
                if (tail.len > state.max_incomplete_buffer_size) {
                    state.resetIncomplete();
                    return MsgpackrError.MaxIncompleteBufferExceeded;
                }
                if (state.has_incomplete) {
                    if (pos > 0) {
                        std.mem.copyForwards(u8, state.incomplete_buffer.items[0..tail.len], tail);
                        state.incomplete_buffer.shrinkRetainingCapacity(tail.len);
                    }
                } else {
                    state.incomplete_buffer.clearRetainingCapacity();
                    try state.incomplete_buffer.appendSlice(alloc, tail);
                }
                state.has_incomplete = true;
                state.incomplete_needed = tail.len + 1;
                return values.toOwnedSlice(alloc);
            }
            return e;
        };
        try values.append(alloc, val);
        pos += state.unpackr.position;
    }

    // Consumed entire source cleanly
    state.resetIncomplete();
    return values.toOwnedSlice(alloc);
}

/// Iterator that packs a slice of `Value` items one by one (mirrors `encodeIter` / `packIter`).
pub struct PackIterator {
    pub packr: Packr;
    pub items: []const Value;
    pub index: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, items: []const Value, options: Options): PackIterator {
        const opts = options.withSequential();
        return PackIterator {
            packr: Packr.init(allocator, opts),
            items: items,
            index: 0,
        };
    }

    pub fn deinit(*_) {
        _.packr.deinit();
    }

    pub fn next(*_): ([]u8)?! {
        if (_.index >= _.items.len) return null;
        const item = _.items[_.index];
        _.index += 1;
        return try _.packr.pack(item, 0);
    }
}

/// Iterator that unpacks a sequence of byte chunks into `Value` items (mirrors `decodeIter` / `unpackIter`).
pub struct UnpackIterator {
    pub state: ChunkState;
    pub chunks: []const []const u8;
    pub chunk_index: usize = 0;
    pub buffered: std.ArrayList(Value);
    pub buf_pos: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, chunks: []const []const u8, options: Options): UnpackIterator! {
        let st = try ChunkState.init(allocator, options);
        return UnpackIterator {
            state: st,
            chunks: chunks,
            chunk_index: 0,
            buffered: .empty,
            buf_pos: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of _.buf_pos.._.buffered.items.len) {
            _.buffered.items[i].deinit(_.state.allocator);
        }
        _.buffered.deinit(_.state.allocator);
        _.state.deinit();
    }

    pub fn next(*_): Value?! {
        while (true) {
            if (_.buf_pos < _.buffered.items.len) {
                const v = _.buffered.items[_.buf_pos];
                _.buf_pos += 1;
                return v;
            }
            _.buffered.clearRetainingCapacity();
            _.buf_pos = 0;

            if (_.chunk_index >= _.chunks.len) {
                if (_.state.hasIncomplete()) {
                    _.state.resetIncomplete();
                    return MsgpackrError.UnexpectedEnd;
                }
                return null;
            }

            const chunk = _.chunks[_.chunk_index];
            _.chunk_index += 1;
            const decoded = try unpackChunk(&_.state, chunk);
            defer if (decoded.len > 0) unsafe { _.state.allocator.free(decoded); }
            for (i of 0..decoded.len) {
                try _.buffered.append(_.state.allocator, decoded[i]);
            }
        }
    }
}

pub fn encodeIter(allocator: std.mem.Allocator, items: []const Value, options: Options): PackIterator {
    return PackIterator.init(allocator, items, options);
}

pub fn decodeIter(allocator: std.mem.Allocator, chunks: []const []const u8, options: Options): UnpackIterator! {
    return UnpackIterator.init(allocator, chunks, options);
}
