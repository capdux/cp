import { exists, readFileSync, writeFileSync } from "cap:fs";
import { AbstractStream, EntryType, FstreamProps, ensureParentDirs } from "./types.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Chunked streaming file reader backed by cap:fs (port of fstream/lib/file-reader.js).
pub struct FileReader {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    content: ([]u8)? = null,
    cursor: usize = 0,
    pub bytes_read: u64 = 0,
    pub file_size: u64 = 0,
    pub eof: bool = false,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): FileReader {
        return FileReader {
            allocator: allocator,
            base: AbstractStream.init(props.path, EntryType.File, "FileReader"),
            props: props,
        };
    }

    pub fn open(*_): !void {
        if (_.base.aborted) return error.Aborted;
        if (!exists(_.props.path)) return error.IoFailed;
        const raw = readFileSync(_.props.path);
        const owned = try unsafe { _.allocator.dupe(u8, raw) };
        _.content = owned;
        _.file_size = owned.len;
        const start_idx: usize = @intCast(@min(_.props.start, owned.len));
        _.cursor = start_idx;
        _.base.markReady();
    }

    pub fn readChunk(*_, out_alloc: std.mem.Allocator): !([]u8)? {
        if (_.base.aborted) return error.Aborted;
        if (_.base.paused || _.eof) return null;
        if (_.content == null) try _.open();
        const data = _.content.?;

        let end_exclusive: usize = data.len;
        if (end_pos := _.props.end) {
            const want: usize = @intCast(end_pos + 1);
            if (want < end_exclusive) end_exclusive = want;
        }
        if (_.cursor >= end_exclusive) {
            _.eof = true;
            _.base.markEnded();
            return null;
        }

        const chunk_sz: usize = if (_.props.buffer_size > 0) _.props.buffer_size else 65536;
        const avail = end_exclusive - _.cursor;
        const take = if (avail < chunk_sz) avail else chunk_sz;
        const slice = try out_alloc.dupe(u8, data[_.cursor.._.cursor + take]);
        _.cursor += take;
        _.bytes_read += take;
        if (_.cursor >= end_exclusive) {
            _.eof = true;
            _.base.markEnded();
        }
        return slice;
    }

    pub fn readAll(*_, out_alloc: std.mem.Allocator): ![]u8 {
        if (_.content == null) try _.open();
        let all = OwnedBytes.init(out_alloc);
        while (true) {
            const maybe_chunk = try _.readChunk(out_alloc);
            if (chunk := maybe_chunk) {
                defer out_alloc.free(chunk);
                try all.appendSlice(chunk);
            } else {
                break;
            }
        }
        return try all.toOwnedSlice();
    }

    pub fn pause(*_) {
        _.base.pause();
    }

    pub fn resumeStream(*_) {
        _.base.resumeStream();
    }

    pub fn abort(*_) {
        _.base.abort();
        _.close();
    }

    pub fn close(*_) {
        if (buf := _.content) {
            unsafe { _.allocator.free(buf); }
            _.content = null;
        }
        _.base.markClosed();
    }

    pub fn deinit(*_) {
        _.close();
    }
}

/// Streaming file writer backed by cap:fs (port of fstream/lib/file-writer.js).
pub struct FileWriter {
    pub base: AbstractStream,
    pub props: FstreamProps,
    buffer: std.ArrayList(u8) = std.ArrayList(u8).empty,
    pub bytes_written: u64 = 0,
    pub finished: bool = false,

    pub static fn init(props: FstreamProps): FileWriter {
        return FileWriter {
            base: AbstractStream.init(props.path, EntryType.File, "FileWriter"),
            props: props,
        };
    }

    pub fn open(*_): !void {
        if (_.base.aborted) return error.Aborted;
        try ensureParentDirs(_.props.path);
        if (!_.props.clobber && exists(_.props.path)) {
            return error.ClobberDenied;
        }
        _.base.markReady();
    }

    pub fn write(*_, data: []const u8): !usize {
        if (_.base.aborted) return error.Aborted;
        if (_.finished) return error.AlreadyEnded;
        if (!_.base.ready) try _.open();
        try _.buffer.appendSlice(std.heap.page_allocator, data);
        _.bytes_written += data.len;
        return data.len;
    }

    pub fn end(*_, final_chunk: ([]const u8)?): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.finished) return;
        if (!_.base.ready) try _.open();
        if (chunk := final_chunk) {
            if (chunk.len > 0) * = try _.write(chunk);
        }
        writeFileSync(_.props.path, _.buffer.items);
        _.finished = true;
        _.base.markEnded();
        _.close();
    }

    pub fn abort(*_) {
        _.base.abort();
        _.close();
    }

    pub fn close(*_) {
        _.buffer.deinit(std.heap.page_allocator);
        _.buffer = std.ArrayList(u8).empty;
        _.base.markClosed();
    }

    pub fn deinit(*_) {
        _.close();
    }
}
