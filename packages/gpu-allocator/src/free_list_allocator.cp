// Best-fit Free-List GPU sub-allocator with granularity conflict handling & coalescing.
// 1:1 port of crates.io/gpu-allocator/src/allocator/free_list_allocator/mod.rs.

import { GpuAllocError } from "./result.cp";
import {
    AllocationType,
    AllocationReport,
    SubAllocationResult,
    alignUp,
    isPowerOfTwo,
    isOnSamePage,
    hasGranularityConflict,
} from "./types.cp";

pub const NO_CHUNK: u64 = 0;

/// A contiguous slice of a GPU memory block tracked in a doubly-linked chunk list.
pub struct MemoryChunk {
    pub chunk_id: u64,
    pub size: u64,
    pub offset: u64,
    pub allocation_type: AllocationType,
    pub name: string,
    pub prev: u64,
    pub next: u64,
    pub alive: bool,

    pub fn isFree(): bool {
        return _.alive && _.allocation_type.eq(AllocationType.Free);
    }

    pub fn endOffset(): u64 {
        return _.offset + _.size;
    }
}

/// Statistics for a FreeListAllocator instance.
pub struct FreeListStats {
    pub total_size: u64,
    pub allocated_bytes: u64,
    pub free_bytes: u64,
    pub live_allocation_count: usize,
    pub free_chunk_count: usize,
    pub largest_free_chunk: u64,
    pub fragmentation_ratio: f64,
}

/// Doubly-linked best-fit free-list sub-allocator for GPU memory blocks.
pub struct FreeListAllocator {
    pub size: u64,
    pub allocated: u64,
    pub chunk_id_counter: u64,
    pub head_chunk_id: u64,
    pub chunks: std.AutoHashMapUnmanaged(u64, MemoryChunk),
    pub free_chunks: std.ArrayListUnmanaged(u64),

    pub static fn init(allocator: std.mem.Allocator, size: u64): !FreeListAllocator {
        let chunks = std.AutoHashMapUnmanaged(u64, MemoryChunk).empty;
        errdefer chunks.deinit(allocator);
        let free_chunks = std.ArrayListUnmanaged(u64).empty;
        errdefer free_chunks.deinit(allocator);

        let initial_id: u64 = 1;
        try chunks.put(allocator, initial_id, MemoryChunk {
            chunk_id: initial_id,
            size: size,
            offset: 0,
            allocation_type: AllocationType.Free,
            name: "",
            prev: NO_CHUNK,
            next: NO_CHUNK,
            alive: true,
        });
        try free_chunks.append(allocator, initial_id);

        return FreeListAllocator {
            size: size,
            allocated: 0,
            chunk_id_counter: 2,
            head_chunk_id: initial_id,
            chunks: chunks,
            free_chunks: free_chunks,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.chunks.deinit(allocator);
        _.free_chunks.deinit(allocator);
    }

    fn nextChunkId(*_): GpuAllocError!u64 {
        if (_.chunk_id_counter == 0xFFFFFFFFFFFFFFFF) {
            return GpuAllocError.OutOfMemory;
        }
        let id: u64 = _.chunk_id_counter;
        _.chunk_id_counter += 1;
        return id;
    }

    fn removeFromFreeList(*_, chunk_id: u64) {
        let i: usize = 0;
        while (i < _.free_chunks.items.len) : (i += 1) {
            if (_.free_chunks.items[i] == chunk_id) {
                * = _.free_chunks.swapRemove(i);
                return;
            }
        }
    }

    fn mergeFreeChunks(*_, left_id: u64, right_id: u64): GpuAllocError!void {
        let right_opt = _.chunks.fetchRemove(right_id);
        let right_size: u64 = 0;
        let right_next: u64 = NO_CHUNK;
        if (kv := right_opt) {
            right_size = kv.value.size;
            right_next = kv.value.next;
            _.removeFromFreeList(right_id);
        } else {
            return GpuAllocError.Internal;
        }

        if (left_ptr := _.chunks.getPtr(left_id)) {
            left_ptr.size += right_size;
            left_ptr.next = right_next;
        } else {
            return GpuAllocError.Internal;
        }

        if (right_next != NO_CHUNK) {
            if (next_ptr := _.chunks.getPtr(right_next)) {
                next_ptr.prev = left_id;
            }
        }
    }

    /// Compute the effective aligned start offset inside `chunk` respecting `alignment` and `granularity`.
    fn computeAlignedOffset(
        chunk: MemoryChunk,
        size: u64,
        alignment: u64,
        granularity: u64,
        allocation_type: AllocationType,
    ): u64? {
        let eff_align: u64 = if (alignment == 0) { 1 } else { alignment };
        let offset: u64 = alignUp(chunk.offset, eff_align);

        // Check granularity conflict with previous chunk
        if (granularity > 1 && chunk.prev != NO_CHUNK) {
            if (prev_chunk := _.chunks.get(chunk.prev)) {
                if (isOnSamePage(prev_chunk.offset, prev_chunk.size, offset, granularity)) {
                    if (hasGranularityConflict(prev_chunk.allocation_type, allocation_type)) {
                        offset = alignUp(offset, granularity);
                    }
                }
            }
        }

        let padding: u64 = offset - chunk.offset;
        if (padding + size > chunk.size) {
            return null;
        }

        // Check granularity conflict with next chunk
        if (granularity > 1 && chunk.next != NO_CHUNK) {
            if (next_chunk := _.chunks.get(chunk.next)) {
                if (isOnSamePage(offset, size, next_chunk.offset, granularity)) {
                    if (hasGranularityConflict(allocation_type, next_chunk.allocation_type)) {
                        return null;
                    }
                }
            }
        }

        return offset;
    }

    /// Allocate `size` bytes with `alignment` and `granularity` using best-fit selection.
    pub fn allocate(
        *_,
        allocator: std.mem.Allocator,
        size: u64,
        alignment: u64,
        allocation_type: AllocationType,
        granularity: u64,
        name: string,
    ): !SubAllocationResult {
        if (size == 0) {
            return GpuAllocError.InvalidAllocationCreateDesc;
        }
        if (alignment > 0 && !isPowerOfTwo(alignment)) {
            return GpuAllocError.InvalidAlignment;
        }
        if (_.freeBytes() < size) {
            return GpuAllocError.OutOfMemory;
        }

        let best_id: u64 = NO_CHUNK;
        let best_fit_size: u64 = 0xFFFFFFFFFFFFFFFF;
        let best_offset: u64 = 0;

        let i: usize = 0;
        while (i < _.free_chunks.items.len) : (i += 1) {
            let cid: u64 = _.free_chunks.items[i];
            if (chunk := _.chunks.get(cid)) {
                if (!chunk.isFree() || chunk.size < size) {
                    continue;
                }
                if (off := _.computeAlignedOffset(chunk, size, alignment, granularity, allocation_type)) {
                    let wasted: u64 = chunk.size - size;
                    if (wasted < best_fit_size) {
                        best_fit_size = wasted;
                        best_id = cid;
                        best_offset = off;
                        if (wasted == 0) {
                            break;
                        }
                    }
                }
            }
        }

        if (best_id == NO_CHUNK) {
            return GpuAllocError.OutOfMemory;
        }

        let chosen = _.chunks.get(best_id).?;
        let padding: u64 = best_offset - chosen.offset;
        let remaining: u64 = chosen.size - padding - size;
        let orig_prev: u64 = chosen.prev;
        let orig_next: u64 = chosen.next;

        _.removeFromFreeList(best_id);

        let alloc_id: u64 = best_id;

        // Split left padding if non-zero
        if (padding > 0) {
            let new_alloc_id: u64 = try _.nextChunkId();
            if (pad_ptr := _.chunks.getPtr(best_id)) {
                pad_ptr.size = padding;
                pad_ptr.next = new_alloc_id;
                pad_ptr.allocation_type = AllocationType.Free;
            }
            try _.free_chunks.append(allocator, best_id);

            try _.chunks.put(allocator, new_alloc_id, MemoryChunk {
                chunk_id: new_alloc_id,
                size: size,
                offset: best_offset,
                allocation_type: allocation_type,
                name: name,
                prev: best_id,
                next: orig_next,
                alive: true,
            });
            if (orig_next != NO_CHUNK) {
                if (np := _.chunks.getPtr(orig_next)) {
                    np.prev = new_alloc_id;
                }
            }
            alloc_id = new_alloc_id;
        } else {
            if (ptr := _.chunks.getPtr(best_id)) {
                ptr.size = size;
                ptr.offset = best_offset;
                ptr.allocation_type = allocation_type;
                ptr.name = name;
            }
        }

        // Split right remainder if non-zero
        if (remaining > 0) {
            let rem_id: u64 = try _.nextChunkId();
            let rem_offset: u64 = best_offset + size;
            try _.chunks.put(allocator, rem_id, MemoryChunk {
                chunk_id: rem_id,
                size: remaining,
                offset: rem_offset,
                allocation_type: AllocationType.Free,
                name: "",
                prev: alloc_id,
                next: orig_next,
                alive: true,
            });
            if (ap := _.chunks.getPtr(alloc_id)) {
                ap.next = rem_id;
            }
            if (orig_next != NO_CHUNK) {
                if (np := _.chunks.getPtr(orig_next)) {
                    np.prev = rem_id;
                }
            }
            try _.free_chunks.append(allocator, rem_id);
        }

        * = orig_prev;
        _.allocated += size;
        return SubAllocationResult {
            offset: best_offset,
            chunk_id: alloc_id,
            aligned_size: size,
        };
    }

    /// Free an allocated chunk and coalesce with adjacent free neighbors.
    pub fn free(*_, allocator: std.mem.Allocator, chunk_id: u64): !void {
        let chunk_ptr_opt = _.chunks.getPtr(chunk_id);
        let prev_id: u64 = NO_CHUNK;
        let next_id: u64 = NO_CHUNK;
        let freed_size: u64 = 0;

        if (ptr := chunk_ptr_opt) {
            if (ptr.allocation_type.eq(AllocationType.Free)) {
                return GpuAllocError.DoubleFree;
            }
            freed_size = ptr.size;
            prev_id = ptr.prev;
            next_id = ptr.next;
            ptr.allocation_type = AllocationType.Free;
            ptr.name = "";
        } else {
            return GpuAllocError.AllocationNotFound;
        }

        _.allocated -= freed_size;
        try _.free_chunks.append(allocator, chunk_id);

        let cur_id: u64 = chunk_id;
        // Merge with next if free
        if (next_id != NO_CHUNK) {
            if (nc := _.chunks.get(next_id)) {
                if (nc.isFree()) {
                    try _.mergeFreeChunks(cur_id, next_id);
                }
            }
        }
        // Merge with prev if free
        if (prev_id != NO_CHUNK) {
            if (pc := _.chunks.get(prev_id)) {
                if (pc.isFree()) {
                    try _.mergeFreeChunks(prev_id, cur_id);
                }
            }
        }
    }

    /// Rename a live allocation chunk.
    pub fn renameAllocation(*_, chunk_id: u64, name: string): GpuAllocError!void {
        if (ptr := _.chunks.getPtr(chunk_id)) {
            if (ptr.isFree()) {
                return GpuAllocError.AllocationNotFound;
            }
            ptr.name = name;
            return;
        }
        return GpuAllocError.AllocationNotFound;
    }

    pub fn isEmpty(): bool {
        return _.allocated == 0;
    }

    pub fn totalSize(): u64 {
        return _.size;
    }

    pub fn allocatedBytes(): u64 {
        return _.allocated;
    }

    pub fn freeBytes(): u64 {
        return _.size - _.allocated;
    }

    pub fn supportsGeneralAllocations(): bool {
        return true;
    }

    /// Compute detailed statistics including largest free chunk and external fragmentation ratio.
    pub fn stats(): FreeListStats {
        let live_cnt: usize = 0;
        let free_cnt: usize = 0;
        let largest_free: u64 = 0;
        let cur: u64 = _.head_chunk_id;
        while (cur != NO_CHUNK) {
            if (ch := _.chunks.get(cur)) {
                if (ch.isFree()) {
                    free_cnt += 1;
                    if (ch.size > largest_free) {
                        largest_free = ch.size;
                    }
                } else {
                    live_cnt += 1;
                }
                cur = ch.next;
            } else {
                break;
            }
        }
        let fb: u64 = _.freeBytes();
        let frag: f64 = 0.0;
        if (fb > 0 && largest_free < fb) {
            frag = 1.0 - (@as(f64, @floatFromInt(largest_free)) / @as(f64, @floatFromInt(fb)));
        }
        return FreeListStats {
            total_size: _.size,
            allocated_bytes: _.allocated,
            free_bytes: fb,
            live_allocation_count: live_cnt,
            free_chunk_count: free_cnt,
            largest_free_chunk: largest_free,
            fragmentation_ratio: frag,
        };
    }

    /// Append all live allocations in offset order to `out`.
    pub fn collectReports(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(AllocationReport),
    ): !void {
        let cur: u64 = _.head_chunk_id;
        while (cur != NO_CHUNK) {
            if (ch := _.chunks.get(cur)) {
                if (!ch.isFree()) {
                    try out.append(allocator, AllocationReport {
                        name: ch.name,
                        offset: ch.offset,
                        size: ch.size,
                        allocation_type: ch.allocation_type,
                        chunk_id: ch.chunk_id,
                    });
                }
                cur = ch.next;
            } else {
                break;
            }
        }
    }

    /// Collect all chunks (both free and allocated) in ascending offset order for visualization.
    pub fn collectAllChunks(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(MemoryChunk),
    ): !void {
        let cur: u64 = _.head_chunk_id;
        while (cur != NO_CHUNK) {
            if (ch := _.chunks.get(cur)) {
                try out.append(allocator, ch);
                cur = ch.next;
            } else {
                break;
            }
        }
    }
}
