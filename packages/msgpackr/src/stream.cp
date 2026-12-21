// msgpackr PackrStream & UnpackrStream (1:1 port of stream.js)
const std = @import("std");
import { MsgpackrError, Options, Value } from "./types.cp";
import { Packr } from "./pack.cp";
import { ChunkState, unpackChunk } from "./iterators.cp";

pub struct PackrStream {
    pub allocator: std.mem.Allocator;
    pub packr: Packr;
    pub output: std.ArrayList(u8);

    pub static fn init(allocator: std.mem.Allocator, options: Options): PackrStream {
        const opts = options.withSequential();
        return PackrStream {
            allocator: allocator,
            packr: Packr.init(allocator, opts),
            output: .empty,
        };
    }

    pub fn deinit(*_) {
        _.packr.deinit();
        _.output.deinit(_.allocator);
    }

    pub fn write(*_, val: Value): void! {
        const encoded = try _.packr.pack(val, 0);
        defer { unsafe { _.allocator.free(encoded); } }
        try _.output.appendSlice(_.allocator, encoded);
    }

    pub fn bytes(): []const u8 {
        return _.output.items;
    }

    pub fn takeBytes(*_): ([]u8)! {
        return _.output.toOwnedSlice(_.allocator);
    }

    pub fn reset(*_) {
        _.output.clearRetainingCapacity();
        _.packr.clearSharedData();
    }
}

pub type EncoderStream = PackrStream;

pub struct UnpackrStream {
    pub allocator: std.mem.Allocator;
    pub state: ChunkState;
    pub values: std.ArrayList(Value);

    pub static fn init(allocator: std.mem.Allocator, options: Options): UnpackrStream! {
        let st = try ChunkState.init(allocator, options);
        return UnpackrStream {
            allocator: allocator,
            state: st,
            values: .empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.values.items.len) {
            _.values.items[i].deinit(_.allocator);
        }
        _.values.deinit(_.allocator);
        _.state.deinit();
    }

    pub fn writeChunk(*_, chunk: []const u8): usize! {
        const decoded = try unpackChunk(&_.state, chunk);
        defer if (decoded.len > 0) unsafe { _.allocator.free(decoded); }
        for (i of 0..decoded.len) {
            try _.values.append(_.allocator, decoded[i]);
        }
        return decoded.len;
    }

    pub fn flush(*_): void! {
        if (_.state.hasIncomplete()) {
            _.state.resetIncomplete();
            return MsgpackrError.UnexpectedEnd;
        }
    }

    pub fn takeValues(*_): ([]Value)! {
        return _.values.toOwnedSlice(_.allocator);
    }

    pub fn count(): usize {
        return _.values.items.len;
    }
}

pub type DecoderStream = UnpackrStream;
