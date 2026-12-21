// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/queue.cp — Owned Chunk Queue with BYOB Partial Drain
// ============================================================================

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StreamError } from "./errors.cp";
import { QueueTotalSize } from "./strategy.cp";

pub struct QueueEntry {
    data: []u8 = [],
    offset: usize = 0,
    size: f64 = 0.0,

    fn remaining(): []const u8 {
        if (_.offset >= _.data.len) return [];
        return _.data[_.offset..];
    }

    fn remainingLen(): usize {
        if (_.offset >= _.data.len) return 0;
        return _.data.len - _.offset;
    }
}

pub struct ChunkQueue {
    allocator: std.mem.Allocator = undefined,
    items: ManagedVec<QueueEntry> = undefined,
    head: usize = 0,
    total_size: f64 = 0.0,

    static fn init(allocator: std.mem.Allocator): ChunkQueue {
        return ChunkQueue{
            allocator: allocator,
            items: ManagedVec<QueueEntry>.init(allocator),
            head: 0,
            total_size: 0.0,
        };
    }

    fn deinit(*_) {
        _.clear();
        _.items.deinit();
    }

    fn len(): usize {
        if (_.head >= _.items.items.len) return 0;
        return _.items.items.len - _.head;
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }

    fn totalSize(): f64 {
        return _.total_size;
    }

    fn totalBytes(): usize {
        let total: usize = 0;
        let i: usize = _.head;
        while (i < _.items.items.len) {
            total += _.items.items[i].remainingLen();
            i += 1;
        }
        return total;
    }

    fn enqueue(*_, chunk: []const u8, entry_size: f64): void ! StreamError {
        const copied = unsafe { _.allocator.dupe(u8, chunk) } catch return StreamError.OutOfMemory;
        const entry = QueueEntry{
            data: copied,
            offset: 0,
            size: entry_size,
        };
        _.items.push(entry) catch {
            unsafe {
                _.allocator.free(copied);
            }
            return StreamError.OutOfMemory;
        };
        _.total_size = QueueTotalSize.fromStored(_.total_size).accumulate(entry_size).value;
    }

    /// Removes and returns the front entry (caller owns entry.data and must free with allocator).
    /// If the front entry was partially consumed by BYOB reads, returns a fresh compact slice of remaining bytes.
    fn dequeueOwned(*_): ([]u8)? ! StreamError {
        if (_.isEmpty()) return null;
        const idx = _.head;
        const entry = _.items.items[idx];
        _.head += 1;
        _.total_size = QueueTotalSize.fromStored(_.total_size).subtract(entry.size).value;
        if (_.head == _.items.items.len) {
            _.head = 0;
            _.items.clearRetainingCapacity();
        }
        if (entry.offset == 0) {
            return entry.data;
        }
        const rem = entry.remaining();
        const compacted = unsafe { _.allocator.dupe(u8, rem) } catch {
            unsafe {
                _.allocator.free(entry.data);
            }
            return StreamError.OutOfMemory;
        };
        unsafe {
            _.allocator.free(entry.data);
        }
        return compacted;
    }

    /// Zero-allocation BYOB read directly into caller-provided `dest` buffer.
    /// Supports partial chunk consumption across multiple BYOB reads.
    fn dequeueInto(*_, dest: []u8): usize {
        if (dest.len == 0 || _.isEmpty()) return 0;
        let written: usize = 0;
        while (written < dest.len && !_.isEmpty()) {
            const idx = _.head;
            const avail = _.items.items[idx].remainingLen();
            if (avail == 0) {
                const entry = _.items.items[idx];
                unsafe {
                    _.allocator.free(entry.data);
                }
                _.head += 1;
                _.total_size = QueueTotalSize.fromStored(_.total_size).subtract(entry.size).value;
                if (_.head == _.items.items.len) {
                    _.head = 0;
                    _.items.clearRetainingCapacity();
                }
                continue;
            }
            const space = dest.len - written;
            const to_copy = if (avail < space) avail else space;
            const src_start = _.items.items[idx].offset;
            const src_end = src_start + to_copy;
            @memcpy(dest[written..written + to_copy], _.items.items[idx].data[src_start..src_end]);
            written += to_copy;
            _.items.items[idx].offset = src_end;

            if (_.items.items[idx].offset >= _.items.items[idx].data.len) {
                const entry = _.items.items[idx];
                unsafe {
                    _.allocator.free(entry.data);
                }
                _.head += 1;
                _.total_size = QueueTotalSize.fromStored(_.total_size).subtract(entry.size).value;
                if (_.head == _.items.items.len) {
                    _.head = 0;
                    _.items.clearRetainingCapacity();
                }
            } else {
                // Proportional size reduction when partially consuming a byte-sized chunk
                const orig_len = _.items.items[idx].data.len;
                if (orig_len > 0 && _.items.items[idx].size > 0.0) {
                    const delta = _.items.items[idx].size * (f64(to_copy) / f64(orig_len));
                    _.items.items[idx].size = QueueTotalSize.fromStored(_.items.items[idx].size).subtract(delta).value;
                    _.total_size = QueueTotalSize.fromStored(_.total_size).subtract(delta).value;
                }
            }
        }
        return written;
    }

    fn clear(*_) {
        let i: usize = _.head;
        while (i < _.items.items.len) {
            unsafe {
                _.allocator.free(_.items.items[i].data);
            }
            i += 1;
        }
        _.head = 0;
        _.items.clearRetainingCapacity();
        _.total_size = 0.0;
    }
}
