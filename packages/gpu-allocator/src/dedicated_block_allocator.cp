// Dedicated single-allocation block sub-allocator.
// 1:1 port of crates.io/gpu-allocator/src/allocator/dedicated_block_allocator/mod.rs.

import { GpuAllocError } from "./result.cp";
import { AllocationType, AllocationReport, SubAllocationResult, isPowerOfTwo } from "./types.cp";

pub const DEDICATED_CHUNK_ID: u64 = 1;

/// Sub-allocator that dedicates an entire GPU memory block to a single allocation.
pub struct DedicatedBlockAllocator {
    pub size: u64,
    pub allocated: u64,
    pub name: string,
    pub allocation_type: AllocationType,
    pub is_live: bool,

    pub static fn new(size: u64): DedicatedBlockAllocator {
        return DedicatedBlockAllocator {
            size: size,
            allocated: 0,
            name: "",
            allocation_type: AllocationType.Free,
            is_live: false,
        };
    }

    pub fn allocate(
        *_,
        size: u64,
        alignment: u64,
        allocation_type: AllocationType,
        name: string,
    ): GpuAllocError!SubAllocationResult {
        if (size == 0) {
            return GpuAllocError.InvalidAllocationCreateDesc;
        }
        if (alignment > 0 && !isPowerOfTwo(alignment)) {
            return GpuAllocError.InvalidAlignment;
        }
        if (_.is_live || _.allocated != 0) {
            return GpuAllocError.OutOfMemory;
        }
        if (_.size != size) {
            return GpuAllocError.OutOfMemory;
        }
        _.allocated = size;
        _.name = name;
        _.allocation_type = allocation_type;
        _.is_live = true;
        return SubAllocationResult {
            offset: 0,
            chunk_id: DEDICATED_CHUNK_ID,
            aligned_size: size,
        };
    }

    pub fn free(*_, chunk_id: u64): GpuAllocError!void {
        if (!_.is_live) {
            return GpuAllocError.DoubleFree;
        }
        if (chunk_id != DEDICATED_CHUNK_ID) {
            return GpuAllocError.AllocationNotFound;
        }
        _.allocated = 0;
        _.name = "";
        _.allocation_type = AllocationType.Free;
        _.is_live = false;
    }

    pub fn renameAllocation(*_, chunk_id: u64, name: string): GpuAllocError!void {
        if (!_.is_live || chunk_id != DEDICATED_CHUNK_ID) {
            return GpuAllocError.AllocationNotFound;
        }
        _.name = name;
    }

    pub fn isEmpty(): bool {
        return !_.is_live && _.allocated == 0;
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
        return false;
    }

    pub fn getReport(): AllocationReport? {
        if (!_.is_live) {
            return null;
        }
        return AllocationReport {
            name: _.name,
            offset: 0,
            size: _.size,
            allocation_type: _.allocation_type,
            chunk_id: DEDICATED_CHUNK_ID,
        };
    }

    pub fn leakCount(): usize {
        return if (_.is_live) { 1 } else { 0 };
    }
}
