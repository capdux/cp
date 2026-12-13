// Verification suite for packages/gpu-allocator (crates.io/gpu-allocator@0.28.0)
import { test, expect } from "cap:test";
import {
    MemoryLocation,
    AllocationType,
    AllocationSizes,
    FreeListAllocator,
    DedicatedBlockAllocator,
    VkPhysicalDeviceMemoryProperties,
    VkMemoryRequirements,
    VkAllocationCreateDesc,
    VkAllocatorCreateDesc,
    VkAllocator,
    D3D12AllocatorCreateDesc,
    D3D12AllocationCreateDesc,
    D3D12Allocator,
    MetalAllocatorCreateDesc,
    MetalAllocationCreateDesc,
    MTLSizeAndAlign,
    MetalAllocator,
    VkAllocatorVisualizer,
    D3D12AllocatorVisualizer,
    MetalAllocatorVisualizer,
    AllocationFilter,
    AllocationSortKey,
    queryAllocationReports,
    serializeReportJson,
    inspectChunks,
    MemoryChunk,
    validateNoOverlaps,
} from "gpu-allocator";

pub fn main() {
    test("FreeListAllocator: alignment, granularity conflict, splitting & coalescing", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;
        let fl = FreeListAllocator.init(alloc, 65536) catch unreachable;
        defer fl.deinit(alloc);

        // Allocate a linear buffer (1024 bytes, align 256, granularity 4096)
        let a1 = fl.allocate(alloc, 1024, 256, AllocationType.Linear, 4096, "buf_a") catch unreachable;
        expect(a1.offset == 0).toBe(true);

        // Allocate a non-linear image with granularity 4096 -> must skip to offset 4096!
        let a2 = fl.allocate(alloc, 2048, 256, AllocationType.NonLinear, 4096, "img_b") catch unreachable;
        expect(a2.offset == 4096).toBe(true);

        // Allocate another linear buffer -> fits into the padding [1024..4096) or after!
        let a3 = fl.allocate(alloc, 512, 256, AllocationType.Linear, 4096, "buf_c") catch unreachable;
        expect(fl.allocatedBytes() == 1024 + 2048 + 512).toBe(true);

        // Free all and verify full coalescing back to 1 free chunk of 65536 bytes
        fl.free(alloc, a1.chunk_id) catch unreachable;
        fl.free(alloc, a2.chunk_id) catch unreachable;
        fl.free(alloc, a3.chunk_id) catch unreachable;
        expect(fl.isEmpty()).toBe(true);
        let st = fl.stats();
        expect(st.free_chunk_count == 1).toBe(true);
        expect(st.largest_free_chunk == 65536).toBe(true);

        let chunks: std.ArrayListUnmanaged(MemoryChunk) = std.ArrayListUnmanaged(MemoryChunk).empty;
        defer chunks.deinit(alloc);
        fl.collectAllChunks(alloc, &chunks) catch unreachable;
        expect(validateNoOverlaps(chunks.items)).toBe(true);
        let insp = inspectChunks(chunks.items);
        expect(!insp.has_adjacent_free_chunks).toBe(true);
    });

    test("DedicatedBlockAllocator: allocate, rename, report, free", () => {
        let ded = DedicatedBlockAllocator.new(8192);
        let sub = ded.allocate(8192, 4096, AllocationType.NonLinear, "swapchain_depth") catch unreachable;
        expect(sub.offset == 0).toBe(true);
        expect(ded.allocatedBytes() == 8192).toBe(true);
        ded.renameAllocation(sub.chunk_id, "main_depth") catch unreachable;
        let rep = ded.getReport().?;
        expect(std.mem.eql(u8, rep.name, "main_depth")).toBe(true);
        ded.free(sub.chunk_id) catch unreachable;
        expect(ded.isEmpty()).toBe(true);
    });

    test("Vulkan, D3D12, Metal Allocators & Visualizers", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;

        // 1. Vulkan allocator with host mapping simulation
        let vk_desc = VkAllocatorCreateDesc.default();
        vk_desc.allocation_sizes = AllocationSizes.new(1024 * 1024, 512 * 1024);
        vk_desc.simulate_host_mapping = true;
        let vk = VkAllocator.init(alloc, vk_desc) catch unreachable;
        defer vk.deinit(alloc);

        let req_gpu = VkMemoryRequirements.new(4096, 256, 0xFFFF);
        let v1 = vk.allocate(alloc, VkAllocationCreateDesc.managed("vertex_buf", req_gpu, MemoryLocation.GpuOnly, true)) catch unreachable;
        let req_up = VkMemoryRequirements.new(1024, 256, 0xFFFF);
        let v2 = vk.allocate(alloc, VkAllocationCreateDesc.managed("staging_buf", req_up, MemoryLocation.CpuToGpu, true)) catch unreachable;
        expect(v2.isHostVisible()).toBe(true);
        let mapped = v2.mappedSlice().?;
        mapped[0] = 0xAB;
        mapped[1023] = 0xCD;
        expect(mapped[0] == 0xAB && mapped[1023] == 0xCD).toBe(true);

        let v_ded = vk.allocate(alloc, VkAllocationCreateDesc.dedicatedImage("shadow_map", VkMemoryRequirements.new(16384, 4096, 0xFFFF), MemoryLocation.GpuOnly, 99)) catch unreachable;
        expect(v_ded.isDedicated()).toBe(true);

        let vk_rep = vk.generateReport(alloc) catch unreachable;
        defer vk_rep.deinit(alloc);
        expect(vk_rep.live_allocation_count == 3).toBe(true);
        expect(vk_rep.dedicated_block_count == 1).toBe(true);

        let sorted = queryAllocationReports(alloc, vk_rep, AllocationFilter.all(), AllocationSortKey.BySizeDesc) catch unreachable;
        defer sorted.deinit(alloc);
        expect(sorted.items[0].size == 16384).toBe(true);

        let json_rep = serializeReportJson(alloc, vk_rep) catch unreachable;
        defer alloc.free(json_rep);
        expect(std.mem.indexOf(u8, json_rep, "\"shadow_map\"") != null).toBe(true);

        let vk_vis = VkAllocatorVisualizer.new();
        defer vk_vis.deinit(alloc);
        let vk_txt = vk_vis.renderSummary(alloc, vk) catch unreachable;
        defer alloc.free(vk_txt);
        expect(std.mem.indexOf(u8, vk_txt, "Vulkan Allocator Breakdown") != null).toBe(true);

        vk.free(alloc, v1) catch unreachable;
        vk.free(alloc, v2) catch unreachable;
        vk.free(alloc, v_ded) catch unreachable;
        expect(vk.reportMemoryLeaks() == 0).toBe(true);

        // 2. D3D12 allocator
        let d3d_desc = D3D12AllocatorCreateDesc.default();
        d3d_desc.allocation_sizes = AllocationSizes.new(1024 * 1024, 512 * 1024);
        let d3d = D3D12Allocator.init(alloc, d3d_desc) catch unreachable;
        defer d3d.deinit(alloc);
        let da1 = d3d.allocate(alloc, D3D12AllocationCreateDesc.buffer("cbuffer", 65536, MemoryLocation.CpuToGpu)) catch unreachable;
        let da2 = d3d.allocate(alloc, D3D12AllocationCreateDesc.texture("gbuffer_albedo", 262144, 65536, true)) catch unreachable;
        expect(d3d.totalAllocated() == 65536 + 262144).toBe(true);
        let d3d_vis = D3D12AllocatorVisualizer.new();
        defer d3d_vis.deinit(alloc);
        let d3d_txt = d3d_vis.renderSummary(alloc, d3d) catch unreachable;
        defer alloc.free(d3d_txt);
        expect(std.mem.indexOf(u8, d3d_txt, "D3D12 Allocator Breakdown") != null).toBe(true);
        d3d.free(alloc, da1) catch unreachable;
        d3d.free(alloc, da2) catch unreachable;
        expect(d3d.totalAllocated() == 0).toBe(true);

        // 3. Metal allocator
        let mtl_desc = MetalAllocatorCreateDesc.default();
        mtl_desc.allocation_sizes = AllocationSizes.new(1024 * 1024, 512 * 1024);
        let mtl = MetalAllocator.init(alloc, mtl_desc) catch unreachable;
        defer mtl.deinit(alloc);
        let ma1 = mtl.allocate(alloc, MetalAllocationCreateDesc.buffer("uniforms", 4096, MemoryLocation.CpuToGpu)) catch unreachable;
        let ma2 = mtl.allocate(alloc, MetalAllocationCreateDesc.texture("env_cubemap", MTLSizeAndAlign.new(65536, 4096))) catch unreachable;
        let ma3 = mtl.allocate(alloc, MetalAllocationCreateDesc.accelerationStructureWithSize("bvh_tlas", 32768)) catch unreachable;
        expect(mtl.totalAllocated() == 4096 + 65536 + 32768).toBe(true);
        let mtl_vis = MetalAllocatorVisualizer.new();
        defer mtl_vis.deinit(alloc);
        let mtl_txt = mtl_vis.renderSummary(alloc, mtl) catch unreachable;
        defer alloc.free(mtl_txt);
        expect(std.mem.indexOf(u8, mtl_txt, "Metal Allocator Breakdown") != null).toBe(true);
        mtl.free(alloc, ma1) catch unreachable;
        mtl.free(alloc, ma2) catch unreachable;
        mtl.free(alloc, ma3) catch unreachable;
        expect(mtl.totalAllocated() == 0).toBe(true);
    });
}
