// Core configuration, memory location, alignment helpers, and reporting structures.
// 1:1 port of crates.io/gpu-allocator/src/lib.rs & src/allocator/mod.rs.

pub const DEFAULT_DEVICE_MEMBLOCK_SIZE: u64 = 256 * 1024 * 1024;
pub const DEFAULT_HOST_MEMBLOCK_SIZE: u64 = 64 * 1024 * 1024;
pub const MB: u64 = 1024 * 1024;
pub const KB: u64 = 1024;

/// Desired physical memory location for a GPU allocation.
pub enum MemoryLocation {
    /// Mainly used for processing data on the GPU, no CPU access required.
    Unknown,
    /// GPU-local device memory (fastest for GPU reads/writes).
    GpuOnly,
    /// Host-visible upload memory optimized for CPU writes and GPU reads.
    CpuToGpu,
    /// Host-visible readback memory optimized for GPU writes and CPU reads.
    GpuToCpu,

    pub fn name(): string {
        match (_) {
            .Unknown => return "Unknown",
            .GpuOnly => return "GpuOnly",
            .CpuToGpu => return "CpuToGpu",
            .GpuToCpu => return "GpuToCpu",
        }
    }

    pub fn isHostVisible(): bool {
        match (_) {
            .CpuToGpu => return true,
            .GpuToCpu => return true,
            else => return false,
        }
    }

    pub fn eq(other: MemoryLocation): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Type of sub-allocation within a memory block (used for granularity conflict checks).
pub enum AllocationType {
    Free,
    Linear,
    NonLinear,

    pub fn name(): string {
        match (_) {
            .Free => return "Free",
            .Linear => return "Linear",
            .NonLinear => return "NonLinear",
        }
    }

    pub fn eq(other: AllocationType): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Debug logging & leak tracking configuration for GPU allocators.
pub struct AllocatorDebugSettings {
    pub log_memory_information: bool,
    pub log_leaks_on_shutdown: bool,
    pub store_stack_traces: bool,
    pub log_allocations: bool,
    pub log_frees: bool,
    pub log_stack_traces: bool,

    pub static fn default(): AllocatorDebugSettings {
        return AllocatorDebugSettings {
            log_memory_information: false,
            log_leaks_on_shutdown: true,
            store_stack_traces: false,
            log_allocations: false,
            log_frees: false,
            log_stack_traces: false,
        };
    }

    pub static fn verbose(): AllocatorDebugSettings {
        return AllocatorDebugSettings {
            log_memory_information: true,
            log_leaks_on_shutdown: true,
            store_stack_traces: true,
            log_allocations: true,
            log_frees: true,
            log_stack_traces: true,
        };
    }

    pub static fn silent(): AllocatorDebugSettings {
        return AllocatorDebugSettings {
            log_memory_information: false,
            log_leaks_on_shutdown: false,
            store_stack_traces: false,
            log_allocations: false,
            log_frees: false,
            log_stack_traces: false,
        };
    }
}

/// Control memory block sizes allocated from the underlying GPU driver.
pub struct AllocationSizes {
    pub min_device_memblock_size: u64,
    pub max_device_memblock_size: u64,
    pub min_host_memblock_size: u64,
    pub max_host_memblock_size: u64,

    pub static fn default(): AllocationSizes {
        return AllocationSizes {
            min_device_memblock_size: DEFAULT_DEVICE_MEMBLOCK_SIZE,
            max_device_memblock_size: DEFAULT_DEVICE_MEMBLOCK_SIZE,
            min_host_memblock_size: DEFAULT_HOST_MEMBLOCK_SIZE,
            max_host_memblock_size: DEFAULT_HOST_MEMBLOCK_SIZE,
        };
    }

    pub static fn new(device_memblock_size: u64, host_memblock_size: u64): AllocationSizes {
        return AllocationSizes {
            min_device_memblock_size: device_memblock_size,
            max_device_memblock_size: device_memblock_size,
            min_host_memblock_size: host_memblock_size,
            max_host_memblock_size: host_memblock_size,
        };
    }

    pub fn withMaxDeviceMemblockSize(size: u64): AllocationSizes {
        return AllocationSizes {
            min_device_memblock_size: _.min_device_memblock_size,
            max_device_memblock_size: if (size > _.min_device_memblock_size) { size } else { _.min_device_memblock_size },
            min_host_memblock_size: _.min_host_memblock_size,
            max_host_memblock_size: _.max_host_memblock_size,
        };
    }

    pub fn withMaxHostMemblockSize(size: u64): AllocationSizes {
        return AllocationSizes {
            min_device_memblock_size: _.min_device_memblock_size,
            max_device_memblock_size: _.max_device_memblock_size,
            min_host_memblock_size: _.min_host_memblock_size,
            max_host_memblock_size: if (size > _.min_host_memblock_size) { size } else { _.min_host_memblock_size },
        };
    }

    /// Compute next block size using exponential doubling clamped to `[min, max]`.
    pub fn nextBlockSize(is_host: bool, existing_block_count: usize): u64 {
        let min_sz: u64 = if (is_host) { _.min_host_memblock_size } else { _.min_device_memblock_size };
        let max_sz: u64 = if (is_host) { _.max_host_memblock_size } else { _.max_device_memblock_size };
        if (min_sz >= max_sz || existing_block_count == 0) {
            return min_sz;
        }
        let shift: u6 = if (existing_block_count > 10) { 10 } else { @as(u6, @truncate(existing_block_count)) };
        let grown: u64 = min_sz << shift;
        return if (grown > max_sz) { max_sz } else { grown };
    }
}

/// Summary of a single live allocation within a memory block.
pub struct AllocationReport {
    pub name: string,
    pub offset: u64,
    pub size: u64,
    pub allocation_type: AllocationType,
    pub chunk_id: u64,
}

/// Summary of a single GPU memory block (heap / VkDeviceMemory / MTLHeap).
pub struct MemoryBlockReport {
    pub block_index: usize,
    pub memory_type_index: usize,
    pub size: u64,
    pub allocated: u64,
    pub is_dedicated: bool,
    pub is_host_visible: bool,
    pub allocation_count: usize,
    pub free_chunk_count: usize,
    pub largest_free_chunk: u64,
}

/// Aggregate snapshot report of an entire GPU allocator's usage.
pub struct AllocatorReport {
    pub total_allocated_bytes: u64,
    pub total_reserved_bytes: u64,
    pub live_allocation_count: usize,
    pub block_count: usize,
    pub dedicated_block_count: usize,
    pub allocations: std.ArrayListUnmanaged(AllocationReport),
    pub blocks: std.ArrayListUnmanaged(MemoryBlockReport),

    pub static fn empty(): AllocatorReport {
        return AllocatorReport {
            total_allocated_bytes: 0,
            total_reserved_bytes: 0,
            live_allocation_count: 0,
            block_count: 0,
            dedicated_block_count: 0,
            allocations: std.ArrayListUnmanaged(AllocationReport).empty,
            blocks: std.ArrayListUnmanaged(MemoryBlockReport).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.allocations.deinit(allocator);
        _.blocks.deinit(allocator);
    }

    pub fn utilizationRatio(): f64 {
        if (_.total_reserved_bytes == 0) {
            return 0.0;
        }
        return @as(f64, @floatFromInt(_.total_allocated_bytes)) / @as(f64, @floatFromInt(_.total_reserved_bytes));
    }

    pub fn freeBytes(): u64 {
        if (_.total_reserved_bytes <= _.total_allocated_bytes) {
            return 0;
        }
        return _.total_reserved_bytes - _.total_allocated_bytes;
    }
}

/// Result of a sub-allocator `allocate()` call.
pub struct SubAllocationResult {
    pub offset: u64,
    pub chunk_id: u64,
    pub aligned_size: u64,
}

/// Check if `v` is a non-zero power of two.
pub fn isPowerOfTwo(v: u64): bool {
    return (v != 0) && ((v & (v - 1)) == 0);
}

/// Align `val` down to a power-of-two `alignment`.
pub fn alignDown(val: u64, alignment: u64): u64 {
    if (alignment <= 1) { return val; }
    return val & ~(alignment - 1);
}

/// Align `val` up to a power-of-two `alignment`.
pub fn alignUp(val: u64, alignment: u64): u64 {
    if (alignment <= 1) { return val; }
    return alignDown(val + alignment - 1, alignment);
}

/// Test whether the end of region A `[offset_a, offset_a + size_a)` and start of B `offset_b`
/// fall on the same granularity page.
pub fn isOnSamePage(offset_a: u64, size_a: u64, offset_b: u64, page_size: u64): bool {
    if (page_size <= 1 || size_a == 0) {
        return false;
    }
    let end_a: u64 = offset_a + size_a - 1;
    let end_page_a: u64 = alignDown(end_a, page_size);
    let start_page_b: u64 = alignDown(offset_b, page_size);
    return end_page_a == start_page_b;
}

/// Test whether two adjacent sub-allocations have a Vulkan bufferImageGranularity conflict.
pub fn hasGranularityConflict(type0: AllocationType, type1: AllocationType): bool {
    if (type0.eq(AllocationType.Free) || type1.eq(AllocationType.Free)) {
        return false;
    }
    return !type0.eq(type1);
}

/// Format a byte count into a human-readable string (e.g. "64.0 MiB", "512 KiB").
pub fn formatByteSize(allocator: std.mem.Allocator, bytes: u64): ![]u8 {
    if (bytes >= 1024 * 1024 * 1024) {
        let gib: f64 = @as(f64, @floatFromInt(bytes)) / @as(f64, 1024.0 * 1024.0 * 1024.0);
        return try std.fmt.allocPrint(allocator, "{d:.2} GiB", .{gib});
    }
    if (bytes >= 1024 * 1024) {
        let mib: f64 = @as(f64, @floatFromInt(bytes)) / @as(f64, 1024.0 * 1024.0);
        return try std.fmt.allocPrint(allocator, "{d:.2} MiB", .{mib});
    }
    if (bytes >= 1024) {
        let kib: f64 = @as(f64, @floatFromInt(bytes)) / @as(f64, 1024.0);
        return try std.fmt.allocPrint(allocator, "{d:.2} KiB", .{kib});
    }
    return try std.fmt.allocPrint(allocator, "{d} B", .{bytes});
}
