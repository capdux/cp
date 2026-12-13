// Apple Metal GPU memory allocator in pure CP.
// Port of crates.io/gpu-allocator/src/metal/mod.rs.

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

pub const MTL_DEFAULT_ALIGNMENT: u64 = 256;
pub const MTL_PAGE_SIZE: u64 = 16384;

/// Metal storage mode corresponding to `MTLStorageMode`.
pub enum MTLStorageMode {
    Shared,
    Managed,
    Private,
    Memoryless,

    pub static fn fromLocation(loc: MemoryLocation): MTLStorageMode {
        match (loc) {
            .GpuOnly => return MTLStorageMode.Private,
            .CpuToGpu => return MTLStorageMode.Shared,
            .GpuToCpu => return MTLStorageMode.Shared,
            .Unknown => return MTLStorageMode.Private,
        }
    }

    pub fn isHostVisible(): bool {
        match (_) {
            .Shared => return true,
            .Managed => return true,
            else => return false,
        }
    }

    pub fn toIndex(): usize {
        match (_) {
            .Shared => return 0,
            .Managed => return 1,
            .Private => return 2,
            .Memoryless => return 3,
        }
    }

    pub fn name(): string {
        match (_) {
            .Shared => return "Shared",
            .Managed => return "Managed",
            .Private => return "Private",
            .Memoryless => return "Memoryless",
        }
    }
}

/// Metal CPU cache mode corresponding to `MTLCPUCacheMode`.
pub enum MTLCPUCacheMode {
    DefaultCache,
    WriteCombined,

    pub fn name(): string {
        match (_) {
            .DefaultCache => return "DefaultCache",
            .WriteCombined => return "WriteCombined",
        }
    }
}

/// Metal resource hazard tracking mode.
pub enum MTLHazardTrackingMode {
    Default,
    Untracked,
    Tracked,
}

/// Metal size and alignment pair (`MTLSizeAndAlign`).
pub struct MTLSizeAndAlign {
    pub size: u64,
    pub alignment: u64,

    pub static fn new(size: u64, alignment: u64): MTLSizeAndAlign {
        return MTLSizeAndAlign {
            size: size,
            alignment: if (alignment == 0) { MTL_DEFAULT_ALIGNMENT } else { alignment },
        };
    }
}

/// Metal resource kind for allocation requests.
pub enum MetalResourceKind {
    Buffer,
    Texture,
    AccelerationStructure,

    pub fn isLinear(): bool {
        match (_) {
            .Buffer => return true,
            else => return false,
        }
    }
}

/// Metal allocation create descriptor.
pub struct MetalAllocationCreateDesc {
    pub name: string,
    pub location: MemoryLocation,
    pub storage_mode: MTLStorageMode,
    pub cpu_cache_mode: MTLCPUCacheMode,
    pub hazard_tracking: MTLHazardTrackingMode,
    pub size_and_align: MTLSizeAndAlign,
    pub kind: MetalResourceKind,
    pub dedicated: bool,

    pub static fn buffer(name: string, size: u64, location: MemoryLocation): MetalAllocationCreateDesc {
        return MetalAllocationCreateDesc {
            name: name,
            location: location,
            storage_mode: MTLStorageMode.fromLocation(location),
            cpu_cache_mode: if (location.eq(MemoryLocation.CpuToGpu)) { MTLCPUCacheMode.WriteCombined } else { MTLCPUCacheMode.DefaultCache },
            hazard_tracking: MTLHazardTrackingMode.Untracked,
            size_and_align: MTLSizeAndAlign.new(size, MTL_DEFAULT_ALIGNMENT),
            kind: MetalResourceKind.Buffer,
            dedicated: false,
        };
    }

    pub static fn texture(name: string, size_and_align: MTLSizeAndAlign): MetalAllocationCreateDesc {
        return MetalAllocationCreateDesc {
            name: name,
            location: MemoryLocation.GpuOnly,
            storage_mode: MTLStorageMode.Private,
            cpu_cache_mode: MTLCPUCacheMode.DefaultCache,
            hazard_tracking: MTLHazardTrackingMode.Untracked,
            size_and_align: size_and_align,
            kind: MetalResourceKind.Texture,
            dedicated: false,
        };
    }

    pub static fn accelerationStructureWithSize(name: string, size: u64): MetalAllocationCreateDesc {
        return MetalAllocationCreateDesc {
            name: name,
            location: MemoryLocation.GpuOnly,
            storage_mode: MTLStorageMode.Private,
            cpu_cache_mode: MTLCPUCacheMode.DefaultCache,
            hazard_tracking: MTLHazardTrackingMode.Untracked,
            size_and_align: MTLSizeAndAlign.new(size, MTL_DEFAULT_ALIGNMENT),
            kind: MetalResourceKind.AccelerationStructure,
            dedicated: false,
        };
    }
}

/// Metal allocator create descriptor.
pub struct MetalAllocatorCreateDesc {
    pub debug_settings: AllocatorDebugSettings,
    pub allocation_sizes: AllocationSizes,
    pub residency_set_enabled: bool,

    pub static fn default(): MetalAllocatorCreateDesc {
        return MetalAllocatorCreateDesc {
            debug_settings: AllocatorDebugSettings.default(),
            allocation_sizes: AllocationSizes.default(),
            residency_set_enabled: false,
        };
    }
}

/// Committed allocation statistics for Metal.
pub struct MetalCommittedStats {
    pub num_allocations: usize,
    pub total_size: u64,

    pub static fn zero(): MetalCommittedStats {
        return MetalCommittedStats { num_allocations: 0, total_size: 0 };
    }
}

/// A live Metal GPU allocation.
pub struct MetalAllocation {
    pub chunk_id: u64,
    pub offset: u64,
    pub size: u64,
    pub heap_handle: u64,
    pub pool_index: usize,
    pub block_index: usize,
    pub storage_mode: MTLStorageMode,
    pub name: string,
    pub is_dedicated: bool,

    pub fn isNull(): bool {
        return _.chunk_id == 0 || _.size == 0;
    }

    pub fn endOffset(): u64 {
        return _.offset + _.size;
    }
}

/// Backing Metal `MTLHeap` memory block.
pub struct MetalMemoryBlock {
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
    ): !MetalMemoryBlock {
        let fl = try FreeListAllocator.init(allocator, 0);
        return MetalMemoryBlock {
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
    ): !MetalMemoryBlock {
        let fl = try FreeListAllocator.init(allocator, size);
        return MetalMemoryBlock {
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

/// Per-storage-mode Metal heap pool.
pub struct MetalMemoryPool {
    pub pool_index: usize,
    pub storage_mode: MTLStorageMode,
    pub active_general_blocks: usize,
    pub blocks: std.ArrayListUnmanaged(MetalMemoryBlock),

    pub static fn new(pool_index: usize, storage_mode: MTLStorageMode): MetalMemoryPool {
        return MetalMemoryPool {
            pool_index: pool_index,
            storage_mode: storage_mode,
            active_general_blocks: 0,
            blocks: std.ArrayListUnmanaged(MetalMemoryBlock).empty,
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

/// Top-level Apple Metal GPU memory allocator.
pub struct MetalAllocator {
    pub debug_settings: AllocatorDebugSettings,
    pub allocation_sizes: AllocationSizes,
    pub residency_set_enabled: bool,
    pub next_heap_handle: u64,
    pub committed_stats: MetalCommittedStats,
    pub pools: std.ArrayListUnmanaged(MetalMemoryPool),

    pub static fn init(allocator: std.mem.Allocator, desc: MetalAllocatorCreateDesc): !MetalAllocator {
        let pools = std.ArrayListUnmanaged(MetalMemoryPool).empty;
        errdefer pools.deinit(allocator);

        let modes: [4]MTLStorageMode = [
            MTLStorageMode.Shared,
            MTLStorageMode.Managed,
            MTLStorageMode.Private,
            MTLStorageMode.Memoryless,
        ];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            try pools.append(allocator, MetalMemoryPool.new(i, modes[i]));
        }

        return MetalAllocator {
            debug_settings: desc.debug_settings,
            allocation_sizes: desc.allocation_sizes,
            residency_set_enabled: desc.residency_set_enabled,
            next_heap_handle: 1,
            committed_stats: MetalCommittedStats.zero(),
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

    fn allocHeapHandle(*_): u64 {
        let h: u64 = _.next_heap_handle;
        _.next_heap_handle += 1;
        return h;
    }

    /// Allocate a Metal GPU resource sub-allocation or dedicated heap.
    pub fn allocate(
        *_,
        allocator: std.mem.Allocator,
        desc: MetalAllocationCreateDesc,
    ): !MetalAllocation {
        let size: u64 = desc.size_and_align.size;
        let alignment: u64 = if (desc.size_and_align.alignment == 0) { MTL_DEFAULT_ALIGNMENT } else { desc.size_and_align.alignment };
        if (size == 0) {
            return GpuAllocError.InvalidAllocationCreateDesc;
        }
        let pool_idx: usize = desc.storage_mode.toIndex();
        let alloc_type: AllocationType = if (desc.kind.isLinear()) { AllocationType.Linear } else { AllocationType.NonLinear };
        let pool = &_.pools.items[pool_idx];
        let is_host: bool = desc.storage_mode.isHostVisible();
        let max_block_sz: u64 = _.allocation_sizes.nextBlockSize(is_host, pool.active_general_blocks);

        if (desc.dedicated || size > max_block_sz) {
            let aligned_sz: u64 = alignUp(size, alignment);
            let handle: u64 = _.allocHeapHandle();
            let blk = try MetalMemoryBlock.initDedicated(allocator, handle, aligned_sz, pool_idx, is_host);
            let sub = try blk.dedicated.allocate(aligned_sz, alignment, alloc_type, desc.name);
            let block_idx: usize = pool.blocks.items.len;
            try pool.blocks.append(allocator, blk);
            _.committed_stats.num_allocations += 1;
            _.committed_stats.total_size += aligned_sz;
            return MetalAllocation {
                chunk_id: sub.chunk_id,
                offset: sub.offset,
                size: aligned_sz,
                heap_handle: handle,
                pool_index: pool_idx,
                block_index: block_idx,
                storage_mode: desc.storage_mode,
                name: desc.name,
                is_dedicated: true,
            };
        }

        // Try existing pooled heaps
        let bi: usize = 0;
        while (bi < pool.blocks.items.len) : (bi += 1) {
            let blk = &pool.blocks.items[bi];
            if (!blk.alive || blk.is_dedicated) { continue; }
            let sub = blk.free_list.allocate(allocator, size, alignment, alloc_type, 1, desc.name) catch {
                continue;
            };
            return MetalAllocation {
                chunk_id: sub.chunk_id,
                offset: sub.offset,
                size: size,
                heap_handle: blk.heap_handle,
                pool_index: pool_idx,
                block_index: bi,
                storage_mode: desc.storage_mode,
                name: desc.name,
                is_dedicated: false,
            };
        }

        // Allocate new heap block
        let block_sz: u64 = if (max_block_sz >= size) { max_block_sz } else { alignUp(size, alignment) };
        let handle: u64 = _.allocHeapHandle();
        let new_blk = try MetalMemoryBlock.initPooled(allocator, handle, block_sz, pool_idx, is_host);
        let sub = try new_blk.free_list.allocate(allocator, size, alignment, alloc_type, 1, desc.name);
        let block_idx: usize = pool.blocks.items.len;
        try pool.blocks.append(allocator, new_blk);
        pool.active_general_blocks += 1;

        return MetalAllocation {
            chunk_id: sub.chunk_id,
            offset: sub.offset,
            size: size,
            heap_handle: handle,
            pool_index: pool_idx,
            block_index: block_idx,
            storage_mode: desc.storage_mode,
            name: desc.name,
            is_dedicated: false,
        };
    }

    pub fn free(*_, allocator: std.mem.Allocator, allocation: MetalAllocation): !void {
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
