// Direct3D 12 GPU memory allocator in pure CP.
// Port of crates.io/gpu-allocator/src/d3d12/mod.rs.

import { GpuAllocError } from "./result.cp";
import {
    MemoryLocation,
    AllocationType,
    AllocatorDebugSettings,
    AllocationSizes,
    MemoryBlockReport,
    AllocatorReport,
    alignUp,
} from "./types.cp";
import { DedicatedBlockAllocator } from "./dedicated_block_allocator.cp";
import { FreeListAllocator } from "./free_list_allocator.cp";

pub const D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT: u64 = 65536;
pub const D3D12_DEFAULT_MSAA_RESOURCE_PLACEMENT_ALIGNMENT: u64 = 4 * 1024 * 1024;
pub const D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT: u64 = 4096;

/// Direct3D 12 resource category (required for Tier 1 heap segregation).
pub enum ResourceCategory {
    Buffer,
    RtvDsvTexture,
    OtherTexture,

    pub fn name(): string {
        match (_) {
            .Buffer => return "Buffer",
            .RtvDsvTexture => return "RtvDsvTexture",
            .OtherTexture => return "OtherTexture",
        }
    }

    pub fn toPoolOffset(): usize {
        match (_) {
            .Buffer => return 0,
            .RtvDsvTexture => return 1,
            .OtherTexture => return 2,
        }
    }

    pub fn isLinear(): bool {
        match (_) {
            .Buffer => return true,
            else => return false,
        }
    }
}

/// Direct3D 12 heap tier supported by the adapter.
pub enum D3D12HeapTier {
    Tier1,
    Tier2,
}

/// Direct3D 12 heap type corresponding to `D3D12_HEAP_TYPE`.
pub enum D3D12HeapType {
    Default,
    Upload,
    Readback,
    Custom,

    pub static fn fromLocation(loc: MemoryLocation): D3D12HeapType {
        match (loc) {
            .GpuOnly => return D3D12HeapType.Default,
            .CpuToGpu => return D3D12HeapType.Upload,
            .GpuToCpu => return D3D12HeapType.Readback,
            .Unknown => return D3D12HeapType.Default,
        }
    }

    pub fn isHostVisible(): bool {
        match (_) {
            .Upload => return true,
            .Readback => return true,
            else => return false,
        }
    }

    pub fn toIndex(): usize {
        match (_) {
            .Default => return 0,
            .Upload => return 1,
            .Readback => return 2,
            .Custom => return 3,
        }
    }
}

/// Device version feature level for barrier/castable format validation.
pub enum ID3D12DeviceVersion {
    Device,
    Device4,
    Device8,
    Device10,
    Device12,

    pub fn supportsEnhancedBarriers(): bool {
        match (_) {
            .Device10 => return true,
            .Device12 => return true,
            else => return false,
        }
    }

    pub fn supportsCastableFormats(): bool {
        match (_) {
            .Device12 => return true,
            else => return false,
        }
    }
}

/// Direct3D 12 allocation create descriptor.
pub struct D3D12AllocationCreateDesc {
    pub name: string,
    pub location: MemoryLocation,
    pub size: u64,
    pub alignment: u64,
    pub resource_category: ResourceCategory,
    pub committed: bool,

    pub static fn buffer(name: string, size: u64, location: MemoryLocation): D3D12AllocationCreateDesc {
        return D3D12AllocationCreateDesc {
            name: name,
            location: location,
            size: size,
            alignment: D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT,
            resource_category: ResourceCategory.Buffer,
            committed: false,
        };
    }

    pub static fn texture(
        name: string,
        size: u64,
        alignment: u64,
        is_rtv_dsv: bool,
    ): D3D12AllocationCreateDesc {
        return D3D12AllocationCreateDesc {
            name: name,
            location: MemoryLocation.GpuOnly,
            size: size,
            alignment: if (alignment == 0) { D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT } else { alignment },
            resource_category: if (is_rtv_dsv) { ResourceCategory.RtvDsvTexture } else { ResourceCategory.OtherTexture },
            committed: false,
        };
    }
}

/// Descriptor for creating a D3D12 allocator.
pub struct D3D12AllocatorCreateDesc {
    pub device_version: ID3D12DeviceVersion,
    pub heap_tier: D3D12HeapTier,
    pub debug_settings: AllocatorDebugSettings,
    pub allocation_sizes: AllocationSizes,

    pub static fn default(): D3D12AllocatorCreateDesc {
        return D3D12AllocatorCreateDesc {
            device_version: ID3D12DeviceVersion.Device10,
            heap_tier: D3D12HeapTier.Tier2,
            debug_settings: AllocatorDebugSettings.default(),
            allocation_sizes: AllocationSizes.default(),
        };
    }
}

/// Statistics for committed (non-sub-allocated) D3D12 resources.
pub struct D3D12CommittedStats {
    pub num_allocations: usize,
    pub total_size: u64,

    pub static fn zero(): D3D12CommittedStats {
        return D3D12CommittedStats {
            num_allocations: 0,
            total_size: 0,
        };
    }
}

/// A live D3D12 allocation handle.
pub struct D3D12Allocation {
    pub chunk_id: u64,
    pub offset: u64,
    pub size: u64,
    pub heap_handle: u64,
    pub pool_index: usize,
    pub block_index: usize,
    pub heap_type: D3D12HeapType,
    pub resource_category: ResourceCategory,
    pub name: string,
    pub is_committed: bool,

    pub fn isNull(): bool {
        return _.chunk_id == 0 || _.size == 0;
    }

    pub fn endOffset(): u64 {
        return _.offset + _.size;
    }
}

/// Backing D3D12 ID3D12Heap memory block.
pub struct D3D12MemoryBlock {
    pub heap_handle: u64,
    pub size: u64,
    pub pool_index: usize,
    pub is_dedicated: bool,
    pub is_host_visible: bool,
    pub alive: bool,
    pub dedicated: DedicatedBlockAllocator,
    pub free_list: FreeListAllocator,

    pub static fn initDedicated(
        allocator: std.mem.Allocator,
        handle: u64,
        size: u64,
        pool_index: usize,
        is_host_visible: bool,
    ): !D3D12MemoryBlock {
        let fl = try FreeListAllocator.init(allocator, 0);
        return D3D12MemoryBlock {
            heap_handle: handle,
            size: size,
            pool_index: pool_index,
            is_dedicated: true,
            is_host_visible: is_host_visible,
            alive: true,
            dedicated: DedicatedBlockAllocator.new(size),
            free_list: fl,
        };
    }

    pub static fn initPooled(
        allocator: std.mem.Allocator,
        handle: u64,
        size: u64,
        pool_index: usize,
        is_host_visible: bool,
    ): !D3D12MemoryBlock {
        let fl = try FreeListAllocator.init(allocator, size);
        return D3D12MemoryBlock {
            heap_handle: handle,
            size: size,
            pool_index: pool_index,
            is_dedicated: false,
            is_host_visible: is_host_visible,
            alive: true,
            dedicated: DedicatedBlockAllocator.new(0),
            free_list: fl,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.free_list.deinit(allocator);
        _.alive = false;
    }

    pub fn allocatedBytes(): u64 {
        if (!_.alive) { return 0; }
        if (_.is_dedicated) { return _.dedicated.allocatedBytes(); }
        return _.free_list.allocatedBytes();
    }

    pub fn isEmpty(): bool {
        if (!_.alive) { return true; }
        if (_.is_dedicated) { return _.dedicated.isEmpty(); }
        return _.free_list.isEmpty();
    }
}

/// Per-heap-type (and per-category on Tier 1) pool of D3D12 memory blocks.
pub struct D3D12MemoryPool {
    pub pool_index: usize,
    pub heap_type: D3D12HeapType,
    pub active_general_blocks: usize,
    pub blocks: std.ArrayListUnmanaged(D3D12MemoryBlock),

    pub static fn new(pool_index: usize, heap_type: D3D12HeapType): D3D12MemoryPool {
        return D3D12MemoryPool {
            pool_index: pool_index,
            heap_type: heap_type,
            active_general_blocks: 0,
            blocks: std.ArrayListUnmanaged(D3D12MemoryBlock).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (_.blocks.items[i].alive) {
                _.blocks.items[i].deinit(allocator);
            }
        }
        _.blocks.deinit(allocator);
    }

    pub fn totalReserved(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (_.blocks.items[i].alive) { sum += _.blocks.items[i].size; }
        }
        return sum;
    }

    pub fn totalAllocated(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (_.blocks.items[i].alive) { sum += _.blocks.items[i].allocatedBytes(); }
        }
        return sum;
    }
}

/// Top-level Direct3D 12 GPU memory allocator.
pub struct D3D12Allocator {
    pub device_version: ID3D12DeviceVersion,
    pub heap_tier: D3D12HeapTier,
    pub debug_settings: AllocatorDebugSettings,
    pub allocation_sizes: AllocationSizes,
    pub next_heap_handle: u64,
    pub committed_stats: D3D12CommittedStats,
    pub pools: std.ArrayListUnmanaged(D3D12MemoryPool),

    pub static fn init(allocator: std.mem.Allocator, desc: D3D12AllocatorCreateDesc): !D3D12Allocator {
        let pools = std.ArrayListUnmanaged(D3D12MemoryPool).empty;
        errdefer pools.deinit(allocator);

        // 3 heap types (Default, Upload, Readback) x 3 categories (for Tier 1 compatibility) = 9 pools
        let heap_types: [3]D3D12HeapType = [D3D12HeapType.Default, D3D12HeapType.Upload, D3D12HeapType.Readback];
        let hi: usize = 0;
        while (hi < 3) : (hi += 1) {
            let ci: usize = 0;
            while (ci < 3) : (ci += 1) {
                let idx: usize = hi * 3 + ci;
                try pools.append(allocator, D3D12MemoryPool.new(idx, heap_types[hi]));
            }
        }

        return D3D12Allocator {
            device_version: desc.device_version,
            heap_tier: desc.heap_tier,
            debug_settings: desc.debug_settings,
            allocation_sizes: desc.allocation_sizes,
            next_heap_handle: 1,
            committed_stats: D3D12CommittedStats.zero(),
            pools: pools,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            _.pools.items[i].deinit(allocator);
        }
        _.pools.deinit(allocator);
    }

    fn resolvePoolIndex(heap_type: D3D12HeapType, category: ResourceCategory): usize {
        let h_idx: usize = heap_type.toIndex();
        if (h_idx >= 3) { h_idx = 0; }
        let c_idx: usize = match (_.heap_tier) {
            .Tier1 => category.toPoolOffset(),
            .Tier2 => 0,
        };
        return h_idx * 3 + c_idx;
    }

    fn allocHeapHandle(*_): u64 {
        let h: u64 = _.next_heap_handle;
        _.next_heap_handle += 1;
        return h;
    }

    /// Allocate D3D12 GPU memory according to `desc`.
    pub fn allocate(
        *_,
        allocator: std.mem.Allocator,
        desc: D3D12AllocationCreateDesc,
    ): !D3D12Allocation {
        if (desc.size == 0) {
            return GpuAllocError.InvalidAllocationCreateDesc;
        }
        let heap_type = D3D12HeapType.fromLocation(desc.location);
        let pool_idx: usize = _.resolvePoolIndex(heap_type, desc.resource_category);
        let alignment: u64 = if (desc.alignment == 0) { D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT } else { desc.alignment };
        let alloc_type: AllocationType = if (desc.resource_category.isLinear()) { AllocationType.Linear } else { AllocationType.NonLinear };
        let pool = &_.pools.items[pool_idx];
        let is_host: bool = heap_type.isHostVisible();
        let max_block_sz: u64 = _.allocation_sizes.nextBlockSize(is_host, pool.active_general_blocks);

        if (desc.committed || desc.size > max_block_sz) {
            let aligned_sz: u64 = alignUp(desc.size, alignment);
            let handle: u64 = _.allocHeapHandle();
            let blk = try D3D12MemoryBlock.initDedicated(allocator, handle, aligned_sz, pool_idx, is_host);
            let sub = try blk.dedicated.allocate(aligned_sz, alignment, alloc_type, desc.name);
            let block_idx: usize = pool.blocks.items.len;
            try pool.blocks.append(allocator, blk);
            _.committed_stats.num_allocations += 1;
            _.committed_stats.total_size += aligned_sz;
            return D3D12Allocation {
                chunk_id: sub.chunk_id,
                offset: sub.offset,
                size: aligned_sz,
                heap_handle: handle,
                pool_index: pool_idx,
                block_index: block_idx,
                heap_type: heap_type,
                resource_category: desc.resource_category,
                name: desc.name,
                is_committed: true,
            };
        }

        // Try existing pooled heaps
        let bi: usize = 0;
        while (bi < pool.blocks.items.len) : (bi += 1) {
            let blk = &pool.blocks.items[bi];
            if (!blk.alive || blk.is_dedicated) { continue; }
            let sub = blk.free_list.allocate(allocator, desc.size, alignment, alloc_type, 1, desc.name) catch {
                continue;
            };
            return D3D12Allocation {
                chunk_id: sub.chunk_id,
                offset: sub.offset,
                size: desc.size,
                heap_handle: blk.heap_handle,
                pool_index: pool_idx,
                block_index: bi,
                heap_type: heap_type,
                resource_category: desc.resource_category,
                name: desc.name,
                is_committed: false,
            };
        }

        // Create new heap block
        let block_sz: u64 = if (max_block_sz >= desc.size) { max_block_sz } else { alignUp(desc.size, alignment) };
        let handle: u64 = _.allocHeapHandle();
        let new_blk = try D3D12MemoryBlock.initPooled(allocator, handle, block_sz, pool_idx, is_host);
        let sub = try new_blk.free_list.allocate(allocator, desc.size, alignment, alloc_type, 1, desc.name);
        let block_idx: usize = pool.blocks.items.len;
        try pool.blocks.append(allocator, new_blk);
        pool.active_general_blocks += 1;

        return D3D12Allocation {
            chunk_id: sub.chunk_id,
            offset: sub.offset,
            size: desc.size,
            heap_handle: handle,
            pool_index: pool_idx,
            block_index: block_idx,
            heap_type: heap_type,
            resource_category: desc.resource_category,
            name: desc.name,
            is_committed: false,
        };
    }

    /// Free a previously allocated D3D12 allocation.
    pub fn free(*_, allocator: std.mem.Allocator, allocation: D3D12Allocation): !void {
        if (allocation.isNull()) { return; }
        if (allocation.pool_index >= _.pools.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let pool = &_.pools.items[allocation.pool_index];
        if (allocation.block_index >= pool.blocks.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let blk = &pool.blocks.items[allocation.block_index];
        if (!blk.alive) {
            return GpuAllocError.DoubleFree;
        }
        if (blk.is_dedicated) {
            try blk.dedicated.free(allocation.chunk_id);
            blk.deinit(allocator);
            if (_.committed_stats.num_allocations > 0) { _.committed_stats.num_allocations -= 1; }
            if (_.committed_stats.total_size >= allocation.size) { _.committed_stats.total_size -= allocation.size; }
        } else {
            try blk.free_list.free(allocator, allocation.chunk_id);
            if (blk.isEmpty() && pool.active_general_blocks > 1) {
                blk.deinit(allocator);
                pool.active_general_blocks -= 1;
            }
        }
    }

    /// Rename a live D3D12 allocation.
    pub fn renameAllocation(*_, allocation: *D3D12Allocation, name: string): GpuAllocError!void {
        if (allocation.isNull() || allocation.pool_index >= _.pools.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let pool = &_.pools.items[allocation.pool_index];
        if (allocation.block_index >= pool.blocks.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let blk = &pool.blocks.items[allocation.block_index];
        if (!blk.alive) { return GpuAllocError.AllocationNotFound; }
        if (blk.is_dedicated) {
            try blk.dedicated.renameAllocation(allocation.chunk_id, name);
        } else {
            try blk.free_list.renameAllocation(allocation.chunk_id, name);
        }
        allocation.name = name;
    }

    pub fn capacity(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            total += _.pools.items[i].totalReserved();
        }
        return total;
    }

    pub fn totalAllocated(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            total += _.pools.items[i].totalAllocated();
        }
        return total;
    }

    pub fn generateReport(allocator: std.mem.Allocator): !AllocatorReport {
        let report = AllocatorReport.empty();
        errdefer report.deinit(allocator);
        let pi: usize = 0;
        while (pi < _.pools.items.len) : (pi += 1) {
            let pool = &_.pools.items[pi];
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                let blk = &pool.blocks.items[bi];
                if (!blk.alive) { continue; }
                report.total_reserved_bytes += blk.size;
                report.block_count += 1;
                if (blk.is_dedicated) {
                    report.dedicated_block_count += 1;
                    let ab: u64 = blk.dedicated.allocatedBytes();
                    report.total_allocated_bytes += ab;
                    let cnt: usize = blk.dedicated.leakCount();
                    report.live_allocation_count += cnt;
                    if (rep := blk.dedicated.getReport()) {
                        try report.allocations.append(allocator, rep);
                    }
                    try report.blocks.append(allocator, MemoryBlockReport {
                        block_index: bi,
                        memory_type_index: pi,
                        size: blk.size,
                        allocated: ab,
                        is_dedicated: true,
                        is_host_visible: blk.is_host_visible,
                        allocation_count: cnt,
                        free_chunk_count: if (cnt == 0) { 1 } else { 0 },
                        largest_free_chunk: blk.dedicated.freeBytes(),
                    });
                } else {
                    let st = blk.free_list.stats();
                    report.total_allocated_bytes += st.allocated_bytes;
                    report.live_allocation_count += st.live_allocation_count;
                    try blk.free_list.collectReports(allocator, &report.allocations);
                    try report.blocks.append(allocator, MemoryBlockReport {
                        block_index: bi,
                        memory_type_index: pi,
                        size: blk.size,
                        allocated: st.allocated_bytes,
                        is_dedicated: false,
                        is_host_visible: blk.is_host_visible,
                        allocation_count: st.live_allocation_count,
                        free_chunk_count: st.free_chunk_count,
                        largest_free_chunk: st.largest_free_chunk,
                    });
                }
            }
        }
        return report;
    }
}
