// Backend-specific visualizers for Vulkan, Direct3D 12, and Metal allocators.
// Port of crates.io/gpu-allocator/src/{vulkan,d3d12,metal}/visualizer.rs.

import { AllocationType, AllocatorReport, formatByteSize } from "./types.cp";
import { ColorScheme, MemoryBlockLayout, AllocatorVisualizer } from "./visualizer.cp";
import { VkAllocator, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT } from "./vulkan.cp";
import { D3D12Allocator } from "./d3d12.cp";
import { MetalAllocator } from "./metal.cp";

/// Window/panel visibility state for inspecting a single memory block.
pub struct BlockWindowKey {
    pub pool_index: usize,
    pub block_index: usize,

    pub fn eq(other: BlockWindowKey): bool {
        return _.pool_index == other.pool_index && _.block_index == other.block_index;
    }
}

/// Summary row for a single memory pool in a backend breakdown table.
pub struct PoolBreakdownRow {
    pub pool_index: usize,
    pub label: string,
    pub block_count: usize,
    pub dedicated_count: usize,
    pub reserved_bytes: u64,
    pub allocated_bytes: u64,
    pub utilization_pct: f64,
}

/// Vulkan-specific allocator visualizer (memory types, heaps, BAR/ReBAR, granularity).
pub struct VkAllocatorVisualizer {
    pub base: AllocatorVisualizer,
    pub selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    pub hide_empty_memory_types: bool,

    pub static fn new(): VkAllocatorVisualizer {
        return VkAllocatorVisualizer {
            base: AllocatorVisualizer.new(),
            selected_blocks: std.ArrayListUnmanaged(BlockWindowKey).empty,
            hide_empty_memory_types: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selected_blocks.deinit(allocator);
    }

    pub fn setColorScheme(*_, scheme: ColorScheme) {
        _.base.setColorScheme(scheme);
    }

    pub fn toggleBlockSelection(*_, allocator: std.mem.Allocator, pool_index: usize, block_index: usize): !void {
        let key = BlockWindowKey { pool_index: pool_index, block_index: block_index };
        let i: usize = 0;
        while (i < _.selected_blocks.items.len) : (i += 1) {
            if (_.selected_blocks.items[i].eq(key)) {
                * = _.selected_blocks.swapRemove(i);
                return;
            }
        }
        try _.selected_blocks.append(allocator, key);
    }

    pub fn collectPoolBreakdown(
        allocator: std.mem.Allocator,
        vk_alloc: VkAllocator,
    ): !std.ArrayListUnmanaged(PoolBreakdownRow) {
        let rows = std.ArrayListUnmanaged(PoolBreakdownRow).empty;
        errdefer rows.deinit(allocator);
        let pi: usize = 0;
        while (pi < vk_alloc.pools.items.len) : (pi += 1) {
            let pool = &vk_alloc.pools.items[pi];
            let res: u64 = pool.totalReserved();
            let used: u64 = pool.totalAllocated();
            if (_.hide_empty_memory_types && res == 0) { continue; }
            let blk_cnt: usize = 0;
            let ded_cnt: usize = 0;
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                if (!pool.blocks.items[bi].alive) { continue; }
                blk_cnt += 1;
                if (pool.blocks.items[bi].is_dedicated) { ded_cnt += 1; }
            }
            let pct: f64 = if (res == 0) { 0.0 } else { (@as(f64, @floatFromInt(used)) / @as(f64, @floatFromInt(res))) * 100.0 };
            let label: string = "Other";
            if ((pool.memory_properties & (VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) == (VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
                label = "DeviceLocal|HostVisible";
            } else if ((pool.memory_properties & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0) {
                label = "DeviceLocal";
            } else if ((pool.memory_properties & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) != 0) {
                label = "HostVisible|HostCached";
            } else if ((pool.memory_properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0) {
                label = "HostVisible|HostCoherent";
            }
            try rows.append(allocator, PoolBreakdownRow {
                pool_index: pi,
                label: label,
                block_count: blk_cnt,
                dedicated_count: ded_cnt,
                reserved_bytes: res,
                allocated_bytes: used,
                utilization_pct: pct,
            });
        }
        return rows;
    }

    pub fn renderSummary(allocator: std.mem.Allocator, vk_alloc: VkAllocator): ![]u8 {
        let rep = try vk_alloc.generateReport(allocator);
        defer rep.deinit(allocator);
        return try _.base.renderBreakdownText(allocator, "Vulkan", rep);
    }

    pub fn renderPoolLayouts(
        allocator: std.mem.Allocator,
        vk_alloc: VkAllocator,
        bar_cols: usize,
    ): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let pi: usize = 0;
        while (pi < vk_alloc.pools.items.len) : (pi += 1) {
            let pool = &vk_alloc.pools.items[pi];
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                let blk = &pool.blocks.items[bi];
                if (!blk.alive || blk.is_dedicated) { continue; }
                let layout = try _.base.buildFreeListLayout(allocator, bi, pi, blk.free_list);
                defer layout.deinit(allocator);
                let bar = try layout.renderAsciiBar(allocator, bar_cols);
                defer allocator.free(bar);
                let sz_str = try formatByteSize(allocator, blk.size);
                defer allocator.free(sz_str);
                let line = try std.fmt.allocPrint(allocator, "VkPool[{d}] Block[{d}] ({s}): [{s}]\n", .{ pi, bi, sz_str, bar });
                defer allocator.free(line);
                try out.appendSlice(allocator, line);
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Direct3D 12-specific allocator visualizer (heap types, committed vs placed stats).
pub struct D3D12AllocatorVisualizer {
    pub base: AllocatorVisualizer,
    pub selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    pub hide_empty_pools: bool,

    pub static fn new(): D3D12AllocatorVisualizer {
        return D3D12AllocatorVisualizer {
            base: AllocatorVisualizer.new(),
            selected_blocks: std.ArrayListUnmanaged(BlockWindowKey).empty,
            hide_empty_pools: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selected_blocks.deinit(allocator);
    }

    pub fn setColorScheme(*_, scheme: ColorScheme) {
        _.base.setColorScheme(scheme);
    }

    pub fn collectPoolBreakdown(
        allocator: std.mem.Allocator,
        d3d_alloc: D3D12Allocator,
    ): !std.ArrayListUnmanaged(PoolBreakdownRow) {
        let rows = std.ArrayListUnmanaged(PoolBreakdownRow).empty;
        errdefer rows.deinit(allocator);
        let pi: usize = 0;
        while (pi < d3d_alloc.pools.items.len) : (pi += 1) {
            let pool = &d3d_alloc.pools.items[pi];
            let res: u64 = pool.totalReserved();
            let used: u64 = pool.totalAllocated();
            if (_.hide_empty_pools && res == 0) { continue; }
            let blk_cnt: usize = 0;
            let ded_cnt: usize = 0;
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                if (!pool.blocks.items[bi].alive) { continue; }
                blk_cnt += 1;
                if (pool.blocks.items[bi].is_dedicated) { ded_cnt += 1; }
            }
            let pct: f64 = if (res == 0) { 0.0 } else { (@as(f64, @floatFromInt(used)) / @as(f64, @floatFromInt(res))) * 100.0 };
            let label: string = match (pool.heap_type) {
                .Default => "D3D12_HEAP_TYPE_DEFAULT",
                .Upload => "D3D12_HEAP_TYPE_UPLOAD",
                .Readback => "D3D12_HEAP_TYPE_READBACK",
                .Custom => "D3D12_HEAP_TYPE_CUSTOM",
            };
            try rows.append(allocator, PoolBreakdownRow {
                pool_index: pi,
                label: label,
                block_count: blk_cnt,
                dedicated_count: ded_cnt,
                reserved_bytes: res,
                allocated_bytes: used,
                utilization_pct: pct,
            });
        }
        return rows;
    }

    pub fn renderSummary(allocator: std.mem.Allocator, d3d_alloc: D3D12Allocator): ![]u8 {
        let rep = try d3d_alloc.generateReport(allocator);
        defer rep.deinit(allocator);
        return try _.base.renderBreakdownText(allocator, "D3D12", rep);
    }

    pub fn renderPoolLayouts(
        allocator: std.mem.Allocator,
        d3d_alloc: D3D12Allocator,
        bar_cols: usize,
    ): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let pi: usize = 0;
        while (pi < d3d_alloc.pools.items.len) : (pi += 1) {
            let pool = &d3d_alloc.pools.items[pi];
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                let blk = &pool.blocks.items[bi];
                if (!blk.alive || blk.is_dedicated) { continue; }
                let layout = try _.base.buildFreeListLayout(allocator, bi, pi, blk.free_list);
                defer layout.deinit(allocator);
                let bar = try layout.renderAsciiBar(allocator, bar_cols);
                defer allocator.free(bar);
                let sz_str = try formatByteSize(allocator, blk.size);
                defer allocator.free(sz_str);
                let line = try std.fmt.allocPrint(allocator, "D3D12Pool[{d}] Block[{d}] ({s}): [{s}]\n", .{ pi, bi, sz_str, bar });
                defer allocator.free(line);
                try out.appendSlice(allocator, line);
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Apple Metal-specific allocator visualizer (storage modes, residency sets, heaps).
pub struct MetalAllocatorVisualizer {
    pub base: AllocatorVisualizer,
    pub selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    pub hide_empty_pools: bool,

    pub static fn new(): MetalAllocatorVisualizer {
        return MetalAllocatorVisualizer {
            base: AllocatorVisualizer.new(),
            selected_blocks: std.ArrayListUnmanaged(BlockWindowKey).empty,
            hide_empty_pools: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selected_blocks.deinit(allocator);
    }

    pub fn setColorScheme(*_, scheme: ColorScheme) {
        _.base.setColorScheme(scheme);
    }

    pub fn collectPoolBreakdown(
        allocator: std.mem.Allocator,
        mtl_alloc: MetalAllocator,
    ): !std.ArrayListUnmanaged(PoolBreakdownRow) {
        let rows = std.ArrayListUnmanaged(PoolBreakdownRow).empty;
        errdefer rows.deinit(allocator);
        let pi: usize = 0;
        while (pi < mtl_alloc.pools.items.len) : (pi += 1) {
            let pool = &mtl_alloc.pools.items[pi];
            let res: u64 = pool.totalReserved();
            let used: u64 = pool.totalAllocated();
            if (_.hide_empty_pools && res == 0) { continue; }
            let blk_cnt: usize = 0;
            let ded_cnt: usize = 0;
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                if (!pool.blocks.items[bi].alive) { continue; }
                blk_cnt += 1;
                if (pool.blocks.items[bi].is_dedicated) { ded_cnt += 1; }
            }
            let pct: f64 = if (res == 0) { 0.0 } else { (@as(f64, @floatFromInt(used)) / @as(f64, @floatFromInt(res))) * 100.0 };
            try rows.append(allocator, PoolBreakdownRow {
                pool_index: pi,
                label: pool.storage_mode.name(),
                block_count: blk_cnt,
                dedicated_count: ded_cnt,
                reserved_bytes: res,
                allocated_bytes: used,
                utilization_pct: pct,
            });
        }
        return rows;
    }

    pub fn renderSummary(allocator: std.mem.Allocator, mtl_alloc: MetalAllocator): ![]u8 {
        let rep = try mtl_alloc.generateReport(allocator);
        defer rep.deinit(allocator);
        return try _.base.renderBreakdownText(allocator, "Metal", rep);
    }

    pub fn renderPoolLayouts(
        allocator: std.mem.Allocator,
        mtl_alloc: MetalAllocator,
        bar_cols: usize,
    ): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let pi: usize = 0;
        while (pi < mtl_alloc.pools.items.len) : (pi += 1) {
            let pool = &mtl_alloc.pools.items[pi];
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                let blk = &pool.blocks.items[bi];
                if (!blk.alive || blk.is_dedicated) { continue; }
                let layout = try _.base.buildFreeListLayout(allocator, bi, pi, blk.free_list);
                defer layout.deinit(allocator);
                let bar = try layout.renderAsciiBar(allocator, bar_cols);
                defer allocator.free(bar);
                let sz_str = try formatByteSize(allocator, blk.size);
                defer allocator.free(sz_str);
                let line = try std.fmt.allocPrint(allocator, "MetalPool[{d}] Block[{d}] ({s}): [{s}]\n", .{ pi, bi, sz_str, bar });
                defer allocator.free(line);
                try out.appendSlice(allocator, line);
            }
        }
        return out.toOwnedSlice(allocator);
    }
}
