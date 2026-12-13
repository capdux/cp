// Error types for gpu-allocator (1:1 port of src/result.rs).

pub err GpuAllocError {
    OutOfMemory,
    FailedToMap,
    NoCompatibleMemoryTypeFound,
    InvalidAllocationCreateDesc,
    InvalidAllocatorCreateDesc,
    Internal,
    BarrierLayoutNeedsDevice10,
    CastableFormatsRequiresEnhancedBarriers,
    CastableFormatsRequiresAtLeastDevice12,
    AllocationNotFound,
    DoubleFree,
    InvalidAlignment,
    SizeExceedsCapacity,
}

pub enum AllocationErrorKind {
    OutOfMemory,
    FailedToMap,
    NoCompatibleMemoryTypeFound,
    InvalidAllocationCreateDesc,
    InvalidAllocatorCreateDesc,
    Internal,
    BarrierLayoutNeedsDevice10,
    CastableFormatsRequiresEnhancedBarriers,
    CastableFormatsRequiresAtLeastDevice12,
    AllocationNotFound,
    DoubleFree,
    InvalidAlignment,
    SizeExceedsCapacity,

    pub fn message(): string {
        match (_) {
            .OutOfMemory => return "Out of memory",
            .FailedToMap => return "Failed to map GPU memory",
            .NoCompatibleMemoryTypeFound => return "No compatible memory type found",
            .InvalidAllocationCreateDesc => return "Invalid allocation create description",
            .InvalidAllocatorCreateDesc => return "Invalid allocator create description",
            .Internal => return "Internal allocator error",
            .BarrierLayoutNeedsDevice10 => return "Barrier layout requires ID3D12Device10",
            .CastableFormatsRequiresEnhancedBarriers => return "Castable formats require enhanced barriers",
            .CastableFormatsRequiresAtLeastDevice12 => return "Castable formats require at least ID3D12Device12",
            .AllocationNotFound => return "Allocation chunk not found",
            .DoubleFree => return "Attempted to free an already freed allocation",
            .InvalidAlignment => return "Alignment must be a non-zero power of two",
            .SizeExceedsCapacity => return "Requested allocation size exceeds block capacity",
        }
    }

    pub fn isFatal(): bool {
        match (_) {
            .Internal => return true,
            .DoubleFree => return true,
            else => return false,
        }
    }

    pub fn toErr(): GpuAllocError {
        match (_) {
            .OutOfMemory => return GpuAllocError.OutOfMemory,
            .FailedToMap => return GpuAllocError.FailedToMap,
            .NoCompatibleMemoryTypeFound => return GpuAllocError.NoCompatibleMemoryTypeFound,
            .InvalidAllocationCreateDesc => return GpuAllocError.InvalidAllocationCreateDesc,
            .InvalidAllocatorCreateDesc => return GpuAllocError.InvalidAllocatorCreateDesc,
            .Internal => return GpuAllocError.Internal,
            .BarrierLayoutNeedsDevice10 => return GpuAllocError.BarrierLayoutNeedsDevice10,
            .CastableFormatsRequiresEnhancedBarriers => return GpuAllocError.CastableFormatsRequiresEnhancedBarriers,
            .CastableFormatsRequiresAtLeastDevice12 => return GpuAllocError.CastableFormatsRequiresAtLeastDevice12,
            .AllocationNotFound => return GpuAllocError.AllocationNotFound,
            .DoubleFree => return GpuAllocError.DoubleFree,
            .InvalidAlignment => return GpuAllocError.InvalidAlignment,
            .SizeExceedsCapacity => return GpuAllocError.SizeExceedsCapacity,
        }
    }
}
