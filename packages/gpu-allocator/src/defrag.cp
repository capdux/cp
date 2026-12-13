// GPU memory block defragmentation & compaction planner.
// Computes minimal copy-move schedules to compact fragmented FreeListAllocator blocks.

import { AllocationType, alignUp, isOnSamePage, hasGranularityConflict } from "./types.cp";
import { MemoryChunk, FreeListAllocator } from "./free_list_allocator.cp";

/// A planned relocation move of a single live allocation within a GPU memory block.
pub struct DefragMove {
    pub chunk_id: u64,
    pub name: string,
    pub src_offset: u64,
    pub dst_offset: u64,
    pub size: u64,
    pub allocation_type: AllocationType,

    pub fn bytesShifted(): u64 {
        if (_.src_offset >= _.dst_offset) {
            return _.src_offset - _.dst_offset;
        }
        return _.dst_offset - _.src_offset;
    }
}

/// Complete defragmentation plan for a single GPU memory block.
pub struct DefragPlan {
    pub total_block_size: u64,
    pub live_bytes: u64,
    pub bytes_to_copy: u64,
    pub free_tail_before: u64,
    pub free_tail_after: u64,
    pub moves: std.ArrayListUnmanaged(DefragMove),

    pub static fn empty(block_size: u64): DefragPlan {
        return DefragPlan {
            total_block_size: block_size,
            live_bytes: 0,
            bytes_to_copy: 0,
            free_tail_before: 0,
            free_tail_after: 0,
            moves: std.ArrayListUnmanaged(DefragMove).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.moves.deinit(allocator);
    }

    pub fn moveCount(): usize {
        return _.moves.items.len;
    }

    pub fn reclaimedContiguousBytes(): u64 {
        if (_.free_tail_after <= _.free_tail_before) {
            return 0;
        }
        return _.free_tail_after - _.free_tail_before;
    }

    pub fn needsDefrag(): bool {
        return _.moves.items.len > 0 && _.reclaimedContiguousBytes() > 0;
    }
}

/// Configuration for defragmentation planning.
pub struct DefragConfig {
    pub alignment: u64,
    pub granularity: u64,
    pub max_bytes_to_copy: u64,
    pub max_moves: usize,

    pub static fn default(): DefragConfig {
        return DefragConfig {
            alignment: 256,
            granularity: 4096,
            max_bytes_to_copy: 64 * 1024 * 1024,
            max_moves: 1024,
        };
    }
}

/// Compute a safe, non-overlapping left-compaction schedule for a `FreeListAllocator`.
pub fn planBlockDefragmentation(
    allocator: std.mem.Allocator,
    fl: FreeListAllocator,
    cfg: DefragConfig,
): !DefragPlan {
    let plan = DefragPlan.empty(fl.size);
    errdefer plan.deinit(allocator);

    let chunks = std.ArrayListUnmanaged(MemoryChunk).empty;
    defer chunks.deinit(allocator);
    try fl.collectAllChunks(allocator, &chunks);

    if (chunks.items.len == 0) {
        return plan;
    }

    let last = chunks.items[chunks.items.len - 1];
    if (last.isFree()) {
        plan.free_tail_before = last.size;
    }

    let eff_align: u64 = if (cfg.alignment == 0) { 1 } else { cfg.alignment };
    let cursor: u64 = 0;
    let prev_type: AllocationType = AllocationType.Free;
    let prev_offset: u64 = 0;
    let prev_size: u64 = 0;

    let i: usize = 0;
    while (i < chunks.items.len) : (i += 1) {
        let ch = chunks.items[i];
        if (ch.isFree()) { continue; }
        plan.live_bytes += ch.size;

        let dst: u64 = alignUp(cursor, eff_align);
        if (cfg.granularity > 1 && prev_size > 0) {
            if (isOnSamePage(prev_offset, prev_size, dst, cfg.granularity)) {
                if (hasGranularityConflict(prev_type, ch.allocation_type)) {
                    dst = alignUp(dst, cfg.granularity);
                }
            }
        }

        if (dst < ch.offset && plan.moves.items.len < cfg.max_moves && (plan.bytes_to_copy + ch.size) <= cfg.max_bytes_to_copy) {
            try plan.moves.append(allocator, DefragMove {
                chunk_id: ch.chunk_id,
                name: ch.name,
                src_offset: ch.offset,
                dst_offset: dst,
                size: ch.size,
                allocation_type: ch.allocation_type,
            });
            plan.bytes_to_copy += ch.size;
            prev_offset = dst;
            prev_size = ch.size;
            prev_type = ch.allocation_type;
            cursor = dst + ch.size;
        } else {
            prev_offset = ch.offset;
            prev_size = ch.size;
            prev_type = ch.allocation_type;
            cursor = ch.offset + ch.size;
        }
    }

    if (fl.size > cursor) {
        plan.free_tail_after = fl.size - cursor;
    } else {
        plan.free_tail_after = 0;
    }
    return plan;
}

/// Quick estimate of contiguous free tail bytes recoverable via compaction.
pub fn estimateCompactionSavings(fl: FreeListAllocator): u64 {
    let st = fl.stats();
    if (st.free_chunk_count <= 1) {
        return 0;
    }
    if (st.free_bytes <= st.largest_free_chunk) {
        return 0;
    }
    return st.free_bytes - st.largest_free_chunk;
}
