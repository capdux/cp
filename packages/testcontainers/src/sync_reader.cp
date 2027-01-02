// Synchronous log reader, ANSI escape stripper, bounded ring log buffer, and async-drop queue (src/core/containers/sync_container/sync_reader.rs, async_drop.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { LogFrame, LogSource } from "./logs.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Strips ANSI CSI escape sequences (`ESC [ ... letter`) from container logs
/// so log wait strategies match cleanly even when images emit colored output.
pub fn stripAnsiCodes(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b && i + 1 < input.len && input[i + 1] == '[') {
            i += 2;
            while (i < input.len) {
                const c = input[i];
                i += 1;
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) break;
            }
        } else {
            out.appendByte(input[i])?;
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Line-oriented synchronous reader over a byte buffer (mirrors `SyncReadBridge`).
pub struct SyncLogReader {
    data: []const u8 = "",
    pos: usize = 0,
    lines_read: usize = 0,

    pub static fn init(data: []const u8): SyncLogReader {
        return SyncLogReader{ data: data, pos: 0, lines_read: 0 };
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    /// Read the next newline-delimited line (without trailing `\r\n` or `\n`).
    pub fn nextLine(*_): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        let end = _.pos;
        while (end < _.data.len && _.data[end] != '\n') : (end += 1) {}
        const line = std.mem.trimEnd(u8, _.data[_.pos..end], "\r");
        _.pos = if (end < _.data.len) end + 1 else _.data.len;
        _.lines_read += 1;
        return line;
    }

    /// Read up to `dst.len` raw bytes and return the number of bytes copied.
    pub fn readChunk(*_, dst: []u8): usize {
        const rem = _.remaining();
        const n = if (rem < dst.len) rem else dst.len;
        for (i of 0..n) {
            dst[i] = _.data[_.pos + i];
        }
        _.pos += n;
        return n;
    }

    pub fn reset(*_) {
        _.pos = 0;
        _.lines_read = 0;
    }
}

/// Fixed-capacity ring buffer of recent container log lines (evicts oldest on overflow).
pub struct RingLogBuffer {
    lines: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    max_lines: usize = 1024,
    evicted_count: u64 = 0,

    pub static fn init(max_lines: usize): RingLogBuffer {
        return RingLogBuffer{ max_lines: if (max_lines == 0) 1 else max_lines };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (l of _.lines.items) freeBytes(alloc, l);
        _.lines.deinit();
    }

    pub fn push(*_, alloc: std.mem.Allocator, line: []const u8): !void {
        if (_.lines.items.len >= _.max_lines) {
            if (oldest := _.lines.orderedRemove(0)) {
                freeBytes(alloc, oldest);
            }
            _.evicted_count += 1;
        }
        if (_.lines.buf.len == 0) _.lines.alloc = alloc;
        _.lines.push(dupeBytes(alloc, line)?)?;
    }

    pub fn len(): usize { return _.lines.items.len; }
    pub fn evictedCount(): u64 { return _.evicted_count; }

    pub fn latest(): ([]const u8)? {
        if (_.lines.items.len == 0) return null;
        return _.lines.items[_.lines.items.len - 1];
    }

    pub fn joinAll(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        for (i of 0.._.lines.items.len) {
            if (i > 0) out.appendByte('\n')?;
            out.appendSlice(_.lines.items[i])?;
        }
        return out.toOwnedSlice();
    }
}

/// Deferred async cleanup task entry (mirrors `src/core/async_drop.rs`).
pub enum DropActionKind: u8 {
    RemoveContainer,
    RemoveNetwork,
    RemoveVolume,
}

pub struct DeferredDropTask {
    kind: DropActionKind = .RemoveContainer,
    resource_id: []u8 = [],
    force: bool = true,

    pub static fn init(alloc: std.mem.Allocator, kind: DropActionKind, id: []const u8, force: bool): DeferredDropTask! {
        return DeferredDropTask{
            kind: kind,
            resource_id: dupeBytes(alloc, id)?,
            force: force,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.resource_id.len > 0) { freeBytes(alloc, _.resource_id); _.resource_id = []; }
    }
}

/// LIFO queue of deferred container/network/volume cleanup tasks executed during teardown.
pub struct AsyncDropQueue {
    tasks: ManagedVec<DeferredDropTask> = ManagedVec<DeferredDropTask>.init(std.heap.page_allocator),
    executed_count: u64 = 0,

    pub static fn init(): AsyncDropQueue { return AsyncDropQueue{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*t of _.tasks.items) t.deinit(alloc);
        _.tasks.deinit();
    }

    pub fn enqueue(*_, alloc: std.mem.Allocator, kind: DropActionKind, resource_id: []const u8, force: bool): !void {
        if (_.tasks.buf.len == 0) _.tasks.alloc = alloc;
        _.tasks.push(DeferredDropTask.init(alloc, kind, resource_id, force)?)?;
    }

    pub fn popLifo(*_): DeferredDropTask? {
        if (_.tasks.items.len == 0) return null;
        _.executed_count += 1;
        return _.tasks.pop();
    }

    pub fn pendingCount(): usize { return _.tasks.items.len; }
    pub fn executedCount(): u64 { return _.executed_count; }
}
