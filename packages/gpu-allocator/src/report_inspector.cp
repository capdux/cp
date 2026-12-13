// Allocation report sorting, filtering, chunk inspection, and JSON serialization.
// Port of crates.io/gpu-allocator/src/visualizer/{allocation_reports,memory_chunks}.rs.

import {
    AllocationType,
    AllocationReport,
    MemoryBlockReport,
    AllocatorReport,
} from "./types.cp";
import { MemoryChunk } from "./free_list_allocator.cp";

/// Sort key for live allocation report listings.
pub enum AllocationSortKey {
    ByOffsetAsc,
    BySizeDesc,
    BySizeAsc,
    ByChunkIdAsc,
    ByNameAsc,
}

/// Filter criteria for querying live allocation reports.
pub struct AllocationFilter {
    pub min_size: u64,
    pub max_size: u64,
    pub filter_type: AllocationType?,
    pub name_substring: string,

    pub static fn all(): AllocationFilter {
        return AllocationFilter {
            min_size: 0,
            max_size: 0xFFFFFFFFFFFFFFFF,
            filter_type: null,
            name_substring: "",
        };
    }

    pub static fn byType(alloc_type: AllocationType): AllocationFilter {
        return AllocationFilter {
            min_size: 0,
            max_size: 0xFFFFFFFFFFFFFFFF,
            filter_type: alloc_type,
            name_substring: "",
        };
    }

    pub static fn minBytes(min_size: u64): AllocationFilter {
        return AllocationFilter {
            min_size: min_size,
            max_size: 0xFFFFFFFFFFFFFFFF,
            filter_type: null,
            name_substring: "",
        };
    }

    pub fn matches(item: AllocationReport): bool {
        if (item.size < _.min_size || item.size > _.max_size) {
            return false;
        }
        if (ft := _.filter_type) {
            if (!item.allocation_type.eq(ft)) {
                return false;
            }
        }
        if (_.name_substring.len > 0) {
            if (std.mem.indexOf(u8, item.name, _.name_substring) == null) {
                return false;
            }
        }
        return true;
    }
}

/// Compare two `AllocationReport` items according to `sort_key`.
pub fn compareAllocationReports(a: AllocationReport, b: AllocationReport, sort_key: AllocationSortKey): bool {
    match (sort_key) {
        .ByOffsetAsc => return a.offset < b.offset,
        .BySizeDesc => return a.size > b.size,
        .BySizeAsc => return a.size < b.size,
        .ByChunkIdAsc => return a.chunk_id < b.chunk_id,
        .ByNameAsc => return std.mem.order(u8, a.name, b.name) == .lt,
    }
}

/// Filter and sort allocations from an `AllocatorReport`.
pub fn queryAllocationReports(
    allocator: std.mem.Allocator,
    report: AllocatorReport,
    filter: AllocationFilter,
    sort_key: AllocationSortKey,
): !std.ArrayListUnmanaged(AllocationReport) {
    let out = std.ArrayListUnmanaged(AllocationReport).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < report.allocations.items.len) : (i += 1) {
        let item = report.allocations.items[i];
        if (filter.matches(item)) {
            try out.append(allocator, item);
        }
    }

    // Insertion sort (stable, minimal overhead for report lists)
    let n: usize = out.items.len;
    let k: usize = 1;
    while (k < n) : (k += 1) {
        let key_item = out.items[k];
        let j: usize = k;
        while (j > 0 && compareAllocationReports(key_item, out.items[j - 1], sort_key)) {
            out.items[j] = out.items[j - 1];
            j -= 1;
        }
        out.items[j] = key_item;
    }
    return out;
}

/// Summary of chunk layout health for a single memory block.
pub struct ChunkInspectorSummary {
    pub total_chunks: usize,
    pub free_chunks: usize,
    pub linear_chunks: usize,
    pub non_linear_chunks: usize,
    pub total_bytes: u64,
    pub free_bytes: u64,
    pub linear_bytes: u64,
    pub non_linear_bytes: u64,
    pub largest_free_bytes: u64,
    pub smallest_free_bytes: u64,
    pub has_adjacent_free_chunks: bool,

    pub fn externalFragmentation(): f64 {
        if (_.free_bytes == 0 || _.largest_free_bytes >= _.free_bytes) {
            return 0.0;
        }
        return 1.0 - (@as(f64, @floatFromInt(_.largest_free_bytes)) / @as(f64, @floatFromInt(_.free_bytes)));
    }
}

/// Inspect a slice of ordered `MemoryChunk`s for fragmentation and coalescing invariants.
pub fn inspectChunks(chunks: []const MemoryChunk): ChunkInspectorSummary {
    let sum = ChunkInspectorSummary {
        total_chunks: chunks.len,
        free_chunks: 0,
        linear_chunks: 0,
        non_linear_chunks: 0,
        total_bytes: 0,
        free_bytes: 0,
        linear_bytes: 0,
        non_linear_bytes: 0,
        largest_free_bytes: 0,
        smallest_free_bytes: 0xFFFFFFFFFFFFFFFF,
        has_adjacent_free_chunks: false,
    };
    let prev_was_free: bool = false;
    let i: usize = 0;
    while (i < chunks.len) : (i += 1) {
        let ch = chunks[i];
        sum.total_bytes += ch.size;
        match (ch.allocation_type) {
            .Free => {
                if (prev_was_free) {
                    sum.has_adjacent_free_chunks = true;
                }
                sum.free_chunks += 1;
                sum.free_bytes += ch.size;
                if (ch.size > sum.largest_free_bytes) { sum.largest_free_bytes = ch.size; }
                if (ch.size < sum.smallest_free_bytes) { sum.smallest_free_bytes = ch.size; }
                prev_was_free = true;
            },
            .Linear => {
                sum.linear_chunks += 1;
                sum.linear_bytes += ch.size;
                prev_was_free = false;
            },
            .NonLinear => {
                sum.non_linear_chunks += 1;
                sum.non_linear_bytes += ch.size;
                prev_was_free = false;
            },
        }
    }
    if (sum.free_chunks == 0) {
        sum.smallest_free_bytes = 0;
    }
    return sum;
}

/// Serialize an `AllocatorReport` to a structured JSON string for tooling/telemetry.
pub fn serializeReportJson(allocator: std.mem.Allocator, report: AllocatorReport): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let head = try std.fmt.allocPrint(
        allocator,
        "{{\"total_allocated_bytes\":{d},\"total_reserved_bytes\":{d},\"live_allocation_count\":{d},\"block_count\":{d},\"dedicated_block_count\":{d},\"blocks\":[",
        .{
            report.total_allocated_bytes,
            report.total_reserved_bytes,
            report.live_allocation_count,
            report.block_count,
            report.dedicated_block_count,
        },
    );
    defer allocator.free(head);
    try out.appendSlice(allocator, head);

    let bi: usize = 0;
    while (bi < report.blocks.items.len) : (bi += 1) {
        let b = report.blocks.items[bi];
        if (bi > 0) { try out.append(allocator, ','); }
        let bl = try std.fmt.allocPrint(
            allocator,
            "{{\"block_index\":{d},\"memory_type_index\":{d},\"size\":{d},\"allocated\":{d},\"is_dedicated\":{any},\"is_host_visible\":{any},\"allocation_count\":{d},\"free_chunk_count\":{d},\"largest_free_chunk\":{d}}}",
            .{
                b.block_index,
                b.memory_type_index,
                b.size,
                b.allocated,
                b.is_dedicated,
                b.is_host_visible,
                b.allocation_count,
                b.free_chunk_count,
                b.largest_free_chunk,
            },
        );
        defer allocator.free(bl);
        try out.appendSlice(allocator, bl);
    }

    try out.appendSlice(allocator, "],\"allocations\":[");
    let ai: usize = 0;
    while (ai < report.allocations.items.len) : (ai += 1) {
        let a = report.allocations.items[ai];
        if (ai > 0) { try out.append(allocator, ','); }
        let al = try std.fmt.allocPrint(
            allocator,
            "{{\"name\":\"{s}\",\"offset\":{d},\"size\":{d},\"type\":\"{s}\",\"chunk_id\":{d}}}",
            .{ a.name, a.offset, a.size, a.allocation_type.name(), a.chunk_id },
        );
        defer allocator.free(al);
        try out.appendSlice(allocator, al);
    }
    try out.appendSlice(allocator, "]}");
    return out.toOwnedSlice(allocator);
}

/// Find the top-N largest live allocations in an `AllocatorReport`.
pub fn topLargestAllocations(
    allocator: std.mem.Allocator,
    report: AllocatorReport,
    limit: usize,
): !std.ArrayListUnmanaged(AllocationReport) {
    let sorted = try queryAllocationReports(
        allocator,
        report,
        AllocationFilter.all(),
        AllocationSortKey.BySizeDesc,
    );
    if (sorted.items.len > limit) {
        sorted.items.len = limit;
    }
    return sorted;
}

/// Compute aggregate allocated bytes grouped by `AllocationType`.
pub struct TypeByteTotals {
    pub linear_bytes: u64,
    pub non_linear_bytes: u64,
    pub linear_count: usize,
    pub non_linear_count: usize,
}

pub fn summarizeByAllocationType(report: AllocatorReport): TypeByteTotals {
    let res = TypeByteTotals {
        linear_bytes: 0,
        non_linear_bytes: 0,
        linear_count: 0,
        non_linear_count: 0,
    };
    let i: usize = 0;
    while (i < report.allocations.items.len) : (i += 1) {
        let a = report.allocations.items[i];
        match (a.allocation_type) {
            .Linear => {
                res.linear_bytes += a.size;
                res.linear_count += 1;
            },
            .NonLinear => {
                res.non_linear_bytes += a.size;
                res.non_linear_count += 1;
            },
            .Free => {},
        }
    }
    return res;
}

/// Validate that no two live allocations within the same memory block overlap.
pub fn validateNoOverlaps(chunks: []const MemoryChunk): bool {
    let i: usize = 1;
    while (i < chunks.len) : (i += 1) {
        let prev = chunks[i - 1];
        let curr = chunks[i];
        if (prev.offset + prev.size != curr.offset) {
            return false;
        }
    }
    return true;
}

/// Check if a block report exceeds a given utilization threshold (0.0..1.0).
pub fn isBlockOverThreshold(block: MemoryBlockReport, threshold: f64): bool {
    if (block.size == 0) { return false; }
    let ratio: f64 = @as(f64, @floatFromInt(block.allocated)) / @as(f64, @floatFromInt(block.size));
    return ratio >= threshold;
}
