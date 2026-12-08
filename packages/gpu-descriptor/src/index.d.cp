// Type definitions for CP

import {  } from "../../gpu-descriptor-types/src/index.cp";
export fn DescriptorSet(comptime S: type): type;
export fn DescriptorPoolEntry(comptime P: type): type;
export class BucketKey {
    size: DescriptorTotalCount,
    update_after_bind: bool,
    fn eql(other: BucketKey): bool;
}

export fn scaleDescriptorCount(base: DescriptorTotalCount, mult: u32): DescriptorTotalCount;
export fn computePoolSize(total: u32, requested: u32, max_sets_per_pool: u32): u32;
export class AllocatorStats {
    total_buckets: usize,
    total_pools: usize,
    total_allocated_sets: u32,
    total_available_sets: u32,
    pools_created: u64,
    pools_destroyed: u64,
}

export class MockDevice {
    next_pool_id: u64,
    next_set_id: u64,
    active_pools: usize,
    active_sets: usize,
    fail_oom: bool,
    fn init(): MockDevice;
    fn createDescriptorPool(_: auto, descriptor_count: &DescriptorTotalCount, max_sets: u32, flags: DescriptorPoolCreateFlags): !u64;
    fn destroyDescriptorPool(_: auto, pool: u64);
    fn allocDescriptorSets(_: auto, allocator: std.mem.Allocator, pool: u64, count: u32, out: &mut std.ArrayListUnmanaged(u64)): !void;
    fn deallocDescriptorSets(_: auto, pool: u64, sets: &[]u64);
}

export fn DescriptorBucket(comptime P: type): type;
export fn DescriptorAllocator(comptime P: type, comptime S: type): type;
export fn errorMessage(err: AllocationError): &[]u8;
