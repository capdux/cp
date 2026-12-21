import { OwnedBytes } from "cap:col";
// GPU memory visualizer and allocation breakdown report renderer.
// Port of crates.io/gpu-allocator/src/visualizer/*, vulkan/visualizer.rs, d3d12/visualizer.rs, metal/visualizer.rs.

import {
    AllocationType,
    AllocationReport,
    MemoryBlockReport,
    AllocatorReport,
    formatByteSize,
} from "./types.cp";
import { MemoryChunk, FreeListAllocator } from "./free_list_allocator.cp";

/// RGBA 8-bit color used in memory block visualization.
pub struct Color32 {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,

    pub static fn fromRgb(r: u8, g: u8, b: u8): Color32 {
        return Color32 { r: r, g: g, b: b, a: 255 };
    }

    pub static fn fromRgba(r: u8, g: u8, b: u8, a: u8): Color32 {
        return Color32 { r: r, g: g, b: b, a: a };
    }

    pub fn eq(other: Color32): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a;
    }
}

pub fn defaultColorFree(): Color32 {
    return Color32.fromRgb(159, 159, 159);
}

pub fn defaultColorLinear(): Color32 {
    return Color32.fromRgb(91, 206, 250);
}

pub fn defaultColorNonLinear(): Color32 {
    return Color32.fromRgb(250, 169, 184);
}

/// Color palette for memory chunk visualization.
pub struct ColorScheme {
    pub free_color: Color32,
    pub linear_color: Color32,
    pub non_linear_color: Color32,

    pub static fn default(): ColorScheme {
        return ColorScheme {
            free_color: defaultColorFree(),
            linear_color: defaultColorLinear(),
            non_linear_color: defaultColorNonLinear(),
        };
    }

    pub fn colorFor(alloc_type: AllocationType): Color32 {
        match (alloc_type) {
            .Free => return _.free_color,
            .Linear => return _.linear_color,
            .NonLinear => return _.non_linear_color,
        }
    }
}

/// Visualized horizontal segment inside a memory block bar.
pub struct ChunkBarSegment {
    pub chunk_id: u64,
    pub offset: u64,
    pub size: u64,
    pub start_ratio: f64,
    pub width_ratio: f64,
    pub allocation_type: AllocationType,
    pub color: Color32,
    pub name: string,
}

/// Visualized layout for a single memory block.
pub struct MemoryBlockLayout {
    pub block_index: usize,
    pub memory_type_index: usize,
    pub total_size: u64,
    pub allocated_bytes: u64,
    pub segments: std.ArrayListUnmanaged(ChunkBarSegment),

    pub static fn empty(block_index: usize, memory_type_index: usize, total_size: u64): MemoryBlockLayout {
        return MemoryBlockLayout {
            block_index: block_index,
            memory_type_index: memory_type_index,
            total_size: total_size,
            allocated_bytes: 0,
            segments: std.ArrayListUnmanaged(ChunkBarSegment).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.segments.deinit(allocator);
    }

    /// Render a single-line ASCII bar of width `cols` ('.' = free, 'L' = linear, 'N' = non-linear).
    pub fn renderAsciiBar(allocator: std.mem.Allocator, cols: usize): ![]u8 {
        let width: usize = if (cols == 0) { 64 } else { cols };
        let bar = try unsafe { allocator.alloc(u8, width) };
        let i: usize = 0;
        while (i < width) : (i += 1) {
            bar[i] = '.';
        }
        let s: usize = 0;
        while (s < _.segments.items.len) : (s += 1) {
            let seg = _.segments.items[s];
            let ch: u8 = match (seg.allocation_type) {
                .Free => '.',
                .Linear => 'L',
                .NonLinear => 'N',
            };
            let start_col: usize = @as(usize, @intFromFloat(seg.start_ratio * @as(f64, @floatFromInt(width))));
            let end_col: usize = @as(usize, @intFromFloat((seg.start_ratio + seg.width_ratio) * @as(f64, @floatFromInt(width))));
            if (end_col <= start_col && seg.size > 0 && start_col < width) {
                end_col = start_col + 1;
            }
            if (end_col > width) { end_col = width; }
            let c: usize = start_col;
            while (c < end_col) : (c += 1) {
                bar[c] = ch;
            }
        }
        return bar;
    }
}

/// Visualizer settings and report formatting engine.
pub struct AllocatorVisualizer {
    pub color_scheme: ColorScheme,
    pub bytes_per_row: u64,
    pub show_backtraces: bool,
    pub show_empty_blocks: bool,

    pub static fn new(): AllocatorVisualizer {
        return AllocatorVisualizer {
            color_scheme: ColorScheme.default(),
            bytes_per_row: 64 * 1024 * 1024,
            show_backtraces: false,
            show_empty_blocks: true,
        };
    }

    pub fn setColorScheme(*_, scheme: ColorScheme) {
        _.color_scheme = scheme;
    }

    /// Build a `MemoryBlockLayout` from a `FreeListAllocator`.
    pub fn buildFreeListLayout(
        allocator: std.mem.Allocator,
        block_index: usize,
        memory_type_index: usize,
        fl: FreeListAllocator,
    ): !MemoryBlockLayout {
        let layout = MemoryBlockLayout.empty(block_index, memory_type_index, fl.size);
        errdefer layout.deinit(allocator);
        layout.allocated_bytes = fl.allocated;

        let chunks = std.ArrayListUnmanaged(MemoryChunk).empty;
        defer chunks.deinit(allocator);
        try fl.collectAllChunks(allocator, &chunks);

        let total_f: f64 = if (fl.size == 0) { 1.0 } else { @as(f64, @floatFromInt(fl.size)) };
        let i: usize = 0;
        while (i < chunks.items.len) : (i += 1) {
            let ch = chunks.items[i];
            try layout.segments.append(allocator, ChunkBarSegment {
                chunk_id: ch.chunk_id,
                offset: ch.offset,
                size: ch.size,
                start_ratio: @as(f64, @floatFromInt(ch.offset)) / total_f,
                width_ratio: @as(f64, @floatFromInt(ch.size)) / total_f,
                allocation_type: ch.allocation_type,
                color: _.color_scheme.colorFor(ch.allocation_type),
                name: ch.name,
            });
        }
        return layout;
    }

    /// Render a human-readable text breakdown of an `AllocatorReport`.
    pub fn renderBreakdownText(
        allocator: std.mem.Allocator,
        backend_name: string,
        report: AllocatorReport,
    ): ![]u8 {
        let out = OwnedBytes.init(allocator);

        let alloc_str = try formatByteSize(allocator, report.total_allocated_bytes);
        defer { unsafe { allocator.free(alloc_str); } }
        let res_str = try formatByteSize(allocator, report.total_reserved_bytes);
        defer { unsafe { allocator.free(res_str); } }

        let header = try std.fmt.allocPrint(
            allocator,
            "[{s} Allocator Breakdown] allocated={s} / reserved={s} ({d:.1}%) | blocks={d} (dedicated={d}) | live_allocs={d}\n",
            .{
                backend_name,
                alloc_str,
                res_str,
                report.utilizationRatio() * 100.0,
                report.block_count,
                report.dedicated_block_count,
                report.live_allocation_count,
            },
        );
        defer { unsafe { allocator.free(header); } }
        try out.appendSlice(header);

        let i: usize = 0;
        while (i < report.blocks.items.len) : (i += 1) {
            let b = report.blocks.items[i];
            if (!_.show_empty_blocks && b.allocated == 0) { continue; }
            let line = try std.fmt.allocPrint(
                allocator,
                "  Block #{d} (pool={d}, dedicated={any}, host={any}): {d}/{d} bytes | live={d} | free_chunks={d} | largest_free={d}\n",
                .{
                    b.block_index,
                    b.memory_type_index,
                    b.is_dedicated,
                    b.is_host_visible,
                    b.allocated,
                    b.size,
                    b.allocation_count,
                    b.free_chunk_count,
                    b.largest_free_chunk,
                },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }

        let j: usize = 0;
        while (j < report.allocations.items.len) : (j += 1) {
            let a = report.allocations.items[j];
            let line = try std.fmt.allocPrint(
                allocator,
                "    - [{s}] id={d} off={d} size={d} type={s}\n",
                .{ a.name, a.chunk_id, a.offset, a.size, a.allocation_type.name() },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }

        return out.toOwnedSlice();
    }
}
