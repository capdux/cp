import * as gd from "../../packages/gpu-descriptor/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    let dev = gd.MockDevice.init();
    let pool_alloc = gd.DescriptorAllocator(u64, u64).init(alloc, 1024);
    defer pool_alloc.deinit();

    const layout_sz = gd.DescriptorTotalCount{ .sampler = 2, .uniform_buffer = 4 };
    let sets = std.ArrayListUnmanaged(gd.DescriptorSet(u64)).empty;
    defer sets.deinit(alloc);

    try pool_alloc.allocate(&dev, layout_sz, gd.DescriptorSetLayoutCreateFlags.EMPTY, 10, &sets);
    if (sets.items.len != 10) return error.AllocCountMismatch;
    if (dev.active_pools != 1 or dev.active_sets != 10) return error.DeviceStateMismatch;

    const st1 = pool_alloc.stats();
    if (st1.total_allocated_sets != 10 or st1.total_pools != 1) return error.StatsMismatch;

    pool_alloc.free(&dev, sets.items);
    if (dev.active_sets != 0) return error.FreeSetsFailed;

    pool_alloc.cleanup(&dev);
    if (dev.active_pools != 0) return error.CleanupPoolsFailed;
    const st2 = pool_alloc.stats();
    if (st2.pools_destroyed != 1) return error.DestroyCountMismatch;

    print("testPkgGpuDescriptor: ALL PASSED\n");
}
