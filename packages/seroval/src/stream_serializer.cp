const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    escapeJsString, getCrossReferenceHeader,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import { ValuePool } from "./value.cp";
import { ParserOptions, ParsedTree, parseSync } from "./parser.cp";
import { SerializerContext, crossSerialize, toJSON } from "./serializer.cp";

pub enum ChunkKind: u8 {
    Header,
    Initial,
    PromiseResolve,
    PromiseReject,
    StreamNext,
    StreamThrow,
    StreamReturn,
    Done,
}

pub struct StreamChunk {
    pub kind: ChunkKind,
    pub target_ref_id: usize = 0,
    pub payload: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.payload); }
    }
}

pub struct StreamSerializer {
    pub allocator: std.mem.Allocator,
    pub options: ParserOptions = ParserOptions{},
    pub scope_id: ([]const u8)? = null,
    pub chunks: std.ArrayList(StreamChunk) = .empty,
    pub started: bool = false,
    pub finished: bool = false,
    pub aborted: bool = false,
    pub pending_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, options: ParserOptions, scope_id: ([]const u8)?): StreamSerializer {
        return StreamSerializer{
            allocator: allocator,
            options: options,
            scope_id: scope_id,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            _.chunks.items[i].deinit(_.allocator);
        }
        _.chunks.deinit(_.allocator);
    }

    pub fn abort(*_) {
        _.aborted = true;
    }

    fn formatRefSlot(ref_id: usize): ![]u8 {
        if (sid := _.scope_id) {
            const esc = try escapeJsString(_.allocator, sid);
            defer { unsafe { _.allocator.free(esc); } }
            return try std.fmt.allocPrint(_.allocator, "$R[\"{s}\"][{d}]", .{ esc, ref_id });
        }
        return try std.fmt.allocPrint(_.allocator, "$R[{d}]", .{ref_id});
    }

    pub fn emitHeader(*_): !void {
        if (_.aborted) return error.Aborted;
        const hdr = try getCrossReferenceHeader(_.allocator, _.scope_id);
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.Header,
            target_ref_id: 0,
            payload: hdr,
        });
    }

    pub fn emitInitial(*_, pool: *const ValuePool, root_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const code = try crossSerialize(_.allocator, pool, root_id, opts);
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.Initial,
            target_ref_id: 0,
            payload: code,
        });
        _.started = true;
    }

    pub fn emitPromiseResolve(*_, target_ref_id: usize, pool: *const ValuePool, val_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const val_code = try crossSerialize(_.allocator, pool, val_id, opts);
        defer { unsafe { _.allocator.free(val_code); } }
        const slot = try _.formatRefSlot(target_ref_id);
        defer { unsafe { _.allocator.free(slot); } }
        const code = try std.fmt.allocPrint(_.allocator, "{s}.s({s})", .{ slot, val_code });
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.PromiseResolve,
            target_ref_id: target_ref_id,
            payload: code,
        });
    }

    pub fn emitPromiseReject(*_, target_ref_id: usize, pool: *const ValuePool, err_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const err_code = try crossSerialize(_.allocator, pool, err_id, opts);
        defer { unsafe { _.allocator.free(err_code); } }
        const slot = try _.formatRefSlot(target_ref_id);
        defer { unsafe { _.allocator.free(slot); } }
        const code = try std.fmt.allocPrint(_.allocator, "{s}.f({s})", .{ slot, err_code });
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.PromiseReject,
            target_ref_id: target_ref_id,
            payload: code,
        });
    }

    pub fn emitStreamNext(*_, target_ref_id: usize, pool: *const ValuePool, val_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const val_code = try crossSerialize(_.allocator, pool, val_id, opts);
        defer { unsafe { _.allocator.free(val_code); } }
        const slot = try _.formatRefSlot(target_ref_id);
        defer { unsafe { _.allocator.free(slot); } }
        const code = try std.fmt.allocPrint(_.allocator, "{s}.next({s})", .{ slot, val_code });
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.StreamNext,
            target_ref_id: target_ref_id,
            payload: code,
        });
    }

    pub fn emitStreamThrow(*_, target_ref_id: usize, pool: *const ValuePool, err_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const err_code = try crossSerialize(_.allocator, pool, err_id, opts);
        defer { unsafe { _.allocator.free(err_code); } }
        const slot = try _.formatRefSlot(target_ref_id);
        defer { unsafe { _.allocator.free(slot); } }
        const code = try std.fmt.allocPrint(_.allocator, "{s}.throw({s})", .{ slot, err_code });
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.StreamThrow,
            target_ref_id: target_ref_id,
            payload: code,
        });
    }

    pub fn emitStreamReturn(*_, target_ref_id: usize, pool: *const ValuePool, val_id: usize): !void {
        if (_.aborted) return error.Aborted;
        if (_.finished) return error.StreamConsumed;
        let opts = _.options;
        opts.scope_id = _.scope_id;
        const val_code = try crossSerialize(_.allocator, pool, val_id, opts);
        defer { unsafe { _.allocator.free(val_code); } }
        const slot = try _.formatRefSlot(target_ref_id);
        defer { unsafe { _.allocator.free(slot); } }
        const code = try std.fmt.allocPrint(_.allocator, "{s}.return({s})", .{ slot, val_code });
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.StreamReturn,
            target_ref_id: target_ref_id,
            payload: code,
        });
    }

    pub fn emitDone(*_): !void {
        if (_.aborted) return error.Aborted;
        _.finished = true;
        try _.chunks.append(_.allocator, StreamChunk{
            kind: ChunkKind.Done,
            target_ref_id: 0,
            payload: try unsafe { _.allocator.dupe(u8, "") },
        });
    }

    pub fn joinScript(separator: []const u8): ![]u8 {
        let out = OwnedBytes.init(_.allocator);
        let i: usize = 0;
        let emitted: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            const p = _.chunks.items[i].payload;
            if (p.len == 0) continue;
            if (emitted > 0) try out.appendSlice(separator);
            try out.appendSlice(p);
            emitted += 1;
        }
        return try out.toOwnedSlice();
    }
}

pub fn toCrossJSONStream(
    allocator: std.mem.Allocator,
    pool: *const ValuePool,
    root_ids: []const usize,
    options: ParserOptions,
): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) unsafe { allocator.free(out.items[j]); }
        out.deinit(allocator);
    }
    let i: usize = 0;
    while (i < root_ids.len) : (i += 1) {
        const chunk = try toJSON(allocator, pool, root_ids[i], options);
        try out.append(allocator, chunk);
    }
    return try out.toOwnedSlice(allocator);
}
