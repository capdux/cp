import { ManagedVec } from "cap:col";
// Vulkan GPU memory allocator in pure CP.
// Port of crates.io/gpu-allocator/src/vulkan/mod.rs.

import { GpuAllocError } from "./result.cp";
import {
    MemoryLocation,
    AllocationType,
    AllocatorDebugSettings,
    AllocationSizes,
    AllocationReport,
    MemoryBlockReport,
    AllocatorReport,
    alignUp,
} from "./types.cp";
import { DedicatedBlockAllocator } from "./dedicated_block_allocator.cp";
import { FreeListAllocator } from "./free_list_allocator.cp";

// Vulkan memory property flags (bitmask matching VkMemoryPropertyFlagBits)
pub const VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT: u32 = 0x00000001;
pub const VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT: u32 = 0x00000002;
pub const VK_MEMORY_PROPERTY_HOST_COHERENT_BIT: u32 = 0x00000004;
pub const VK_MEMORY_PROPERTY_HOST_CACHED_BIT: u32 = 0x00000008;
pub const VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT: u32 = 0x00000010;
pub const VK_MEMORY_PROPERTY_PROTECTED_BIT: u32 = 0x00000020;

// Vulkan memory heap flags (matching VkMemoryHeapFlagBits)
pub const VK_MEMORY_HEAP_DEVICE_LOCAL_BIT: u32 = 0x00000001;
pub const VK_MEMORY_HEAP_MULTI_INSTANCE_BIT: u32 = 0x00000002;

/// Describes a single Vulkan memory type.
pub struct VkMemoryType {
    pub property_flags: u32,
    pub heap_index: u32,

    pub fn hasFlags(flags: u32): bool {
        return (_.property_flags & flags) == flags;
    }

    pub fn isDeviceLocal(): bool {
        return _.hasFlags(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    }

    pub fn isHostVisible(): bool {
        return _.hasFlags(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    }

    pub fn isHostCoherent(): bool {
        return _.hasFlags(VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    }

    pub fn isHostCached(): bool {
        return _.hasFlags(VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    }
}

/// Describes a single Vulkan physical device memory heap.
pub struct VkMemoryHeap {
    pub size: u64,
    pub flags: u32,

    pub fn isDeviceLocal(): bool {
        return (_.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0;
    }
}

/// Physical device memory properties (up to 32 memory types and 16 heaps per Vulkan spec).
pub struct VkPhysicalDeviceMemoryProperties {
    pub memory_type_count: usize,
    pub memory_types: [32]VkMemoryType,
    pub memory_heap_count: usize,
    pub memory_heaps: [16]VkMemoryHeap,
    pub buffer_image_granularity: u64,

    pub static fn empty(): VkPhysicalDeviceMemoryProperties {
        return VkPhysicalDeviceMemoryProperties {
            memory_type_count: 0,
            memory_types: [VkMemoryType { property_flags: 0, heap_index: 0 }; 32],
            memory_heap_count: 0,
            memory_heaps: [VkMemoryHeap { size: 0, flags: 0 }; 16],
            buffer_image_granularity: 1,
        };
    }

    /// Standard discrete GPU preset (8 GiB VRAM + 16 GiB Host + 256 MiB ReBAR/BAR).
    pub static fn discreteGpuPreset(): VkPhysicalDeviceMemoryProperties {
        let props = VkPhysicalDeviceMemoryProperties.empty();
        props.buffer_image_granularity = 4096;
        props.memory_heap_count = 3;
        props.memory_heaps[0] = VkMemoryHeap { size: 8 * 1024 * 1024 * 1024, flags: VK_MEMORY_HEAP_DEVICE_LOCAL_BIT };
        props.memory_heaps[1] = VkMemoryHeap { size: 16 * 1024 * 1024 * 1024, flags: 0 };
        props.memory_heaps[2] = VkMemoryHeap { size: 256 * 1024 * 1024, flags: VK_MEMORY_HEAP_DEVICE_LOCAL_BIT };

        props.memory_type_count = 4;
        // Type 0: DeviceLocal only (GpuOnly)
        props.memory_types[0] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            heap_index: 0,
        };
        // Type 1: HostVisible | HostCoherent (CpuToGpu upload)
        props.memory_types[1] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            heap_index: 1,
        };
        // Type 2: HostVisible | HostCoherent | HostCached (GpuToCpu readback)
        props.memory_types[2] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
            heap_index: 1,
        };
        // Type 3: DeviceLocal | HostVisible | HostCoherent (BAR / ReBAR)
        props.memory_types[3] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            heap_index: 2,
        };
        return props;
    }

    /// Standard integrated / UMA GPU preset (16 GiB unified memory).
    pub static fn integratedGpuPreset(): VkPhysicalDeviceMemoryProperties {
        let props = VkPhysicalDeviceMemoryProperties.empty();
        props.buffer_image_granularity = 4096;
        props.memory_heap_count = 1;
        props.memory_heaps[0] = VkMemoryHeap { size: 16 * 1024 * 1024 * 1024, flags: VK_MEMORY_HEAP_DEVICE_LOCAL_BIT };
        props.memory_type_count = 2;
        props.memory_types[0] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            heap_index: 0,
        };
        props.memory_types[1] = VkMemoryType {
            property_flags: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
            heap_index: 0,
        };
        return props;
    }

    pub fn addHeap(*_, size: u64, flags: u32): usize {
        let idx: usize = _.memory_heap_count;
        if (idx < 16) {
            _.memory_heaps[idx] = VkMemoryHeap { size: size, flags: flags };
            _.memory_heap_count += 1;
        }
        return idx;
    }

    pub fn addMemoryType(*_, property_flags: u32, heap_index: u32): usize {
        let idx: usize = _.memory_type_count;
        if (idx < 32) {
            _.memory_types[idx] = VkMemoryType { property_flags: property_flags, heap_index: heap_index };
            _.memory_type_count += 1;
        }
        return idx;
    }
}

/// Memory requirements corresponding to `VkMemoryRequirements`.
pub struct VkMemoryRequirements {
    pub size: u64,
    pub alignment: u64,
    pub memory_type_bits: u32,

    pub static fn new(size: u64, alignment: u64, memory_type_bits: u32): VkMemoryRequirements {
        return VkMemoryRequirements {
            size: size,
            alignment: if (alignment == 0) { 1 } else { alignment },
            memory_type_bits: memory_type_bits,
        };
    }

    pub fn allowsMemoryType(type_index: usize): bool {
        if (type_index >= 32) { return false; }
        let bit: u32 = @as(u32, 1) << @as(u5, @truncate(type_index));
        return (_.memory_type_bits & bit) != 0;
    }
}

/// Allocation scheme matching `gpu_allocator::vulkan::AllocationScheme`.
pub enum VkAllocationScheme {
    /// Dedicated VkDeviceMemory for a specific buffer handle.
    DedicatedBuffer,
    /// Dedicated VkDeviceMemory for a specific image handle.
    DedicatedImage,
    /// Managed sub-allocation from pooled memory blocks.
    GpuAllocatorManaged,

    pub fn isDedicated(): bool {
        match (_) {
            .GpuAllocatorManaged => return false,
            else => return true,
        }
    }
}

/// Descriptor for creating a Vulkan allocation.
pub struct VkAllocationCreateDesc {
    pub name: string,
    pub requirements: VkMemoryRequirements,
    pub location: MemoryLocation,
    pub linear: bool,
    pub allocation_scheme: VkAllocationScheme,
    pub resource_handle: u64,

    pub static fn managed(
        name: string,
        requirements: VkMemoryRequirements,
        location: MemoryLocation,
        linear: bool,
    ): VkAllocationCreateDesc {
        return VkAllocationCreateDesc {
            name: name,
            requirements: requirements,
            location: location,
            linear: linear,
            allocation_scheme: VkAllocationScheme.GpuAllocatorManaged,
            resource_handle: 0,
        };
    }

    pub static fn dedicatedBuffer(
        name: string,
        requirements: VkMemoryRequirements,
        location: MemoryLocation,
        buffer_handle: u64,
    ): VkAllocationCreateDesc {
        return VkAllocationCreateDesc {
            name: name,
            requirements: requirements,
            location: location,
            linear: true,
            allocation_scheme: VkAllocationScheme.DedicatedBuffer,
            resource_handle: buffer_handle,
        };
    }

    pub static fn dedicatedImage(
        name: string,
        requirements: VkMemoryRequirements,
        location: MemoryLocation,
        image_handle: u64,
    ): VkAllocationCreateDesc {
        return VkAllocationCreateDesc {
            name: name,
            requirements: requirements,
            location: location,
            linear: false,
            allocation_scheme: VkAllocationScheme.DedicatedImage,
            resource_handle: image_handle,
        };
    }
}

/// Descriptor for creating a Vulkan GPU allocator.
pub struct VkAllocatorCreateDesc {
    pub memory_properties: VkPhysicalDeviceMemoryProperties,
    pub debug_settings: AllocatorDebugSettings,
    pub buffer_device_address: bool,
    pub allocation_sizes: AllocationSizes,
    pub simulate_host_mapping: bool,

    pub static fn default(): VkAllocatorCreateDesc {
        return VkAllocatorCreateDesc {
            memory_properties: VkPhysicalDeviceMemoryProperties.discreteGpuPreset(),
            debug_settings: AllocatorDebugSettings.default(),
            buffer_device_address: false,
            allocation_sizes: AllocationSizes.default(),
            simulate_host_mapping: false,
        };
    }
}

/// A single live Vulkan allocation returned by `VkAllocator.allocate()`.
pub struct VkAllocation {
    pub chunk_id: u64,
    pub offset: u64,
    pub size: u64,
    pub memory_block_index: usize,
    pub memory_type_index: usize,
    pub device_memory_handle: u64,
    pub memory_properties: u32,
    pub name: string,
    pub dedicated_allocation: bool,
    pub mapped_base: ([]u8)?,

    pub static fn empty(): VkAllocation {
        return VkAllocation {
            chunk_id: 0,
            offset: 0,
            size: 0,
            memory_block_index: 0,
            memory_type_index: 0,
            device_memory_handle: 0,
            memory_properties: 0,
            name: "",
            dedicated_allocation: false,
            mapped_base: null,
        };
    }

    pub fn isNull(): bool {
        return _.chunk_id == 0 || _.size == 0;
    }

    pub fn isDedicated(): bool {
        return _.dedicated_allocation;
    }

    pub fn isHostVisible(): bool {
        return (_.memory_properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0;
    }

    pub fn mappedSlice(): ([]u8)? {
        if (base := _.mapped_base) {
            let start: usize = @as(usize, @intCast(_.offset));
            let end: usize = start + @as(usize, @intCast(_.size));
            if (end <= base.len) {
                return base[start..end];
            }
        }
        return null;
    }

    pub fn endOffset(): u64 {
        return _.offset + _.size;
    }
}

/// Internal backing memory block (either dedicated or free-list managed).
pub struct VkMemoryBlock {
    pub device_memory_handle: u64,
    pub size: u64,
    pub memory_type_index: usize,
    pub is_dedicated: bool,
    pub is_host_visible: bool,
    pub alive: bool,
    pub mapped_memory: ([]u8)?,
    pub dedicated: DedicatedBlockAllocator,
    pub free_list: FreeListAllocator,

    pub static fn initDedicated(
        allocator: std.mem.Allocator,
        handle: u64,
        size: u64,
        memory_type_index: usize,
        is_host_visible: bool,
        simulate_host_mapping: bool,
    ): !VkMemoryBlock {
        let mapped: ([]u8)? = null;
        if (is_host_visible && simulate_host_mapping) {
            let buf = try unsafe { allocator.alloc(u8, @as(usize, @intCast(size))) };
            let i: usize = 0;
            while (i < buf.len) : (i += 1) { buf[i] = 0; }
            mapped = buf;
        }
        let fl = try FreeListAllocator.init(allocator, 0);
        return VkMemoryBlock {
            device_memory_handle: handle,
            size: size,
            memory_type_index: memory_type_index,
            is_dedicated: true,
            is_host_visible: is_host_visible,
            alive: true,
            mapped_memory: mapped,
            dedicated: DedicatedBlockAllocator.new(size),
            free_list: fl,
        };
    }

    pub static fn initPooled(
        allocator: std.mem.Allocator,
        handle: u64,
        size: u64,
        memory_type_index: usize,
        is_host_visible: bool,
        simulate_host_mapping: bool,
    ): !VkMemoryBlock {
        let mapped: ([]u8)? = null;
        if (is_host_visible && simulate_host_mapping) {
            let buf = try unsafe { allocator.alloc(u8, @as(usize, @intCast(size))) };
            let i: usize = 0;
            while (i < buf.len) : (i += 1) { buf[i] = 0; }
            mapped = buf;
        }
        let fl = try FreeListAllocator.init(allocator, size);
        return VkMemoryBlock {
            device_memory_handle: handle,
            size: size,
            memory_type_index: memory_type_index,
            is_dedicated: false,
            is_host_visible: is_host_visible,
            alive: true,
            mapped_memory: mapped,
            dedicated: DedicatedBlockAllocator.new(0),
            free_list: fl,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.mapped_memory) {
            unsafe { allocator.free(buf); }
            _.mapped_memory = null;
        }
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

/// Manages all memory blocks belonging to one Vulkan memory type index.
pub struct VkMemoryTypePool {
    pub memory_type_index: usize,
    pub memory_properties: u32,
    pub heap_index: usize,
    pub mappable: bool,
    pub active_general_blocks: usize,
    pub blocks: std.ArrayListUnmanaged(VkMemoryBlock),

    pub static fn new(
        memory_type_index: usize,
        memory_properties: u32,
        heap_index: usize,
    ): VkMemoryTypePool {
        return VkMemoryTypePool {
            memory_type_index: memory_type_index,
            memory_properties: memory_properties,
            heap_index: heap_index,
            mappable: (memory_properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0,
            active_general_blocks: 0,
            blocks: std.ArrayListUnmanaged(VkMemoryBlock).empty,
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
            if (_.blocks.items[i].alive) {
                sum += _.blocks.items[i].size;
            }
        }
        return sum;
    }

    pub fn totalAllocated(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (_.blocks.items[i].alive) {
                sum += _.blocks.items[i].allocatedBytes();
            }
        }
        return sum;
    }
}

/// Top-level Vulkan GPU memory allocator.
pub struct VkAllocator {
    pub memory_properties: VkPhysicalDeviceMemoryProperties,
    pub debug_settings: AllocatorDebugSettings,
    pub buffer_device_address: bool,
    pub allocation_sizes: AllocationSizes,
    pub simulate_host_mapping: bool,
    pub next_device_memory_handle: u64,
    pub pools: std.ArrayListUnmanaged(VkMemoryTypePool),

    pub static fn init(allocator: std.mem.Allocator, desc: VkAllocatorCreateDesc): !VkAllocator {
        if (desc.memory_properties.memory_type_count == 0) {
            return GpuAllocError.InvalidAllocatorCreateDesc;
        }
        let pools = ManagedVec<VkMemoryTypePool>.init(allocator);

        let i: usize = 0;
        while (i < desc.memory_properties.memory_type_count) : (i += 1) {
            let mt = desc.memory_properties.memory_types[i];
            try pools.push(VkMemoryTypePool.new(i, mt.property_flags, @as(usize, mt.heap_index)));
        }

        return VkAllocator {
            memory_properties: desc.memory_properties,
            debug_settings: desc.debug_settings,
            buffer_device_address: desc.buffer_device_address,
            allocation_sizes: desc.allocation_sizes,
            simulate_host_mapping: desc.simulate_host_mapping,
            next_device_memory_handle: 1,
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

    /// Select the best Vulkan memory type index matching `location` and `memory_type_bits`.
    pub fn findMemoryTypeIndex(location: MemoryLocation, memory_type_bits: u32): usize? {
        let req_flags: u32 = 0;
        let pref_flags: u32 = 0;
        match (location) {
            .GpuOnly => {
                req_flags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
                pref_flags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            },
            .CpuToGpu => {
                req_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
                pref_flags = req_flags | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            },
            .GpuToCpu => {
                req_flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
                pref_flags = req_flags | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
            },
            .Unknown => {
                req_flags = 0;
                pref_flags = 0;
            },
        }

        // Pass 1: try preferred flags
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            let bit: u32 = @as(u32, 1) << @as(u5, @truncate(i));
            if ((memory_type_bits & bit) == 0) { continue; }
            if ((_.pools.items[i].memory_properties & pref_flags) == pref_flags) {
                return i;
            }
        }
        // Pass 2: fallback to required flags
        i = 0;
        while (i < _.pools.items.len) : (i += 1) {
            let bit: u32 = @as(u32, 1) << @as(u5, @truncate(i));
            if ((memory_type_bits & bit) == 0) { continue; }
            if ((_.pools.items[i].memory_properties & req_flags) == req_flags) {
                return i;
            }
        }
        // Pass 3: for CpuToGpu/GpuToCpu fallback to any HostVisible
        if (location.isHostVisible()) {
            i = 0;
            while (i < _.pools.items.len) : (i += 1) {
                let bit: u32 = @as(u32, 1) << @as(u5, @truncate(i));
                if ((memory_type_bits & bit) == 0) { continue; }
                if ((_.pools.items[i].memory_properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0) {
                    return i;
                }
            }
        }
        return null;
    }

    fn allocDeviceHandle(*_): u64 {
        let h: u64 = _.next_device_memory_handle;
        _.next_device_memory_handle += 1;
        return h;
    }

    /// Allocate GPU memory according to `desc`.
    pub fn allocate(
        *_,
        allocator: std.mem.Allocator,
        desc: VkAllocationCreateDesc,
    ): !VkAllocation {
        let size: u64 = desc.requirements.size;
        let alignment: u64 = if (desc.requirements.alignment == 0) { 1 } else { desc.requirements.alignment };
        if (size == 0) {
            return GpuAllocError.InvalidAllocationCreateDesc;
        }

        let mem_type_opt = _.findMemoryTypeIndex(desc.location, desc.requirements.memory_type_bits);
        let mem_type_idx: usize = 0;
        if (idx := mem_type_opt) {
            mem_type_idx = idx;
        } else {
            return GpuAllocError.NoCompatibleMemoryTypeFound;
        }

        let alloc_type: AllocationType = if (desc.linear) { AllocationType.Linear } else { AllocationType.NonLinear };
        let granularity: u64 = _.memory_properties.buffer_image_granularity;
        let pool = &_.pools.items[mem_type_idx];
        let max_block_sz: u64 = _.allocation_sizes.nextBlockSize(pool.mappable, pool.active_general_blocks);

        // Dedicated allocation path
        let use_dedicated: bool = desc.allocation_scheme.isDedicated() || (size > max_block_sz);
        if (use_dedicated) {
            let aligned_sz: u64 = alignUp(size, alignment);
            let handle: u64 = _.allocDeviceHandle();
            let blk = try VkMemoryBlock.initDedicated(
                allocator,
                handle,
                aligned_sz,
                mem_type_idx,
                pool.mappable,
                _.simulate_host_mapping,
            );
            let sub = try blk.dedicated.allocate(aligned_sz, alignment, alloc_type, desc.name);
            let mapped = blk.mapped_memory;
            let block_idx: usize = pool.blocks.items.len;
            try pool.blocks.append(allocator, blk);
            return VkAllocation {
                chunk_id: sub.chunk_id,
                offset: sub.offset,
                size: aligned_sz,
                memory_block_index: block_idx,
                memory_type_index: mem_type_idx,
                device_memory_handle: handle,
                memory_properties: pool.memory_properties,
                name: desc.name,
                dedicated_allocation: true,
                mapped_base: mapped,
            };
        }

        // Try existing pooled blocks in this memory type
        let bi: usize = 0;
        while (bi < pool.blocks.items.len) : (bi += 1) {
            let blk = &pool.blocks.items[bi];
            if (!blk.alive || blk.is_dedicated) { continue; }
            let sub_res = blk.free_list.allocate(allocator, size, alignment, alloc_type, granularity, desc.name) catch {
                continue;
            };
            return VkAllocation {
                chunk_id: sub_res.chunk_id,
                offset: sub_res.offset,
                size: size,
                memory_block_index: bi,
                memory_type_index: mem_type_idx,
                device_memory_handle: blk.device_memory_handle,
                memory_properties: pool.memory_properties,
                name: desc.name,
                dedicated_allocation: false,
                mapped_base: blk.mapped_memory,
            };
        }

        // Allocate a new pooled memory block
        let block_sz: u64 = if (max_block_sz >= size) { max_block_sz } else { alignUp(size, alignment) };
        let handle: u64 = _.allocDeviceHandle();
        let new_blk = try VkMemoryBlock.initPooled(
            allocator,
            handle,
            block_sz,
            mem_type_idx,
            pool.mappable,
            _.simulate_host_mapping,
        );
        let sub = try new_blk.free_list.allocate(allocator, size, alignment, alloc_type, granularity, desc.name);
        let mapped = new_blk.mapped_memory;
        let block_idx: usize = pool.blocks.items.len;
        try pool.blocks.append(allocator, new_blk);
        pool.active_general_blocks += 1;

        return VkAllocation {
            chunk_id: sub.chunk_id,
            offset: sub.offset,
            size: size,
            memory_block_index: block_idx,
            memory_type_index: mem_type_idx,
            device_memory_handle: handle,
            memory_properties: pool.memory_properties,
            name: desc.name,
            dedicated_allocation: false,
            mapped_base: mapped,
        };
    }

    /// Free a previously allocated `VkAllocation`.
    pub fn free(*_, allocator: std.mem.Allocator, allocation: VkAllocation): !void {
        if (allocation.isNull()) {
            return;
        }
        if (allocation.memory_type_index >= _.pools.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let pool = &_.pools.items[allocation.memory_type_index];
        if (allocation.memory_block_index >= pool.blocks.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let blk = &pool.blocks.items[allocation.memory_block_index];
        if (!blk.alive) {
            return GpuAllocError.DoubleFree;
        }
        if (blk.is_dedicated) {
            try blk.dedicated.free(allocation.chunk_id);
            blk.deinit(allocator);
        } else {
            try blk.free_list.free(allocator, allocation.chunk_id);
            if (blk.isEmpty() && pool.active_general_blocks > 1) {
                blk.deinit(allocator);
                pool.active_general_blocks -= 1;
            }
        }
    }

    /// Rename a live allocation for debugging/profiling reports.
    pub fn renameAllocation(*_, allocation: *VkAllocation, name: string): GpuAllocError!void {
        if (allocation.isNull() || allocation.memory_type_index >= _.pools.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let pool = &_.pools.items[allocation.memory_type_index];
        if (allocation.memory_block_index >= pool.blocks.items.len) {
            return GpuAllocError.AllocationNotFound;
        }
        let blk = &pool.blocks.items[allocation.memory_block_index];
        if (!blk.alive) {
            return GpuAllocError.AllocationNotFound;
        }
        if (blk.is_dedicated) {
            try blk.dedicated.renameAllocation(allocation.chunk_id, name);
        } else {
            try blk.free_list.renameAllocation(allocation.chunk_id, name);
        }
        allocation.name = name;
    }

    /// Total reserved capacity across all live memory blocks.
    pub fn capacity(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            total += _.pools.items[i].totalReserved();
        }
        return total;
    }

    /// Total live allocated bytes across all memory types.
    pub fn totalAllocated(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.pools.items.len) : (i += 1) {
            total += _.pools.items[i].totalAllocated();
        }
        return total;
    }

    /// Count leaked (still-live) allocations across all pools.
    pub fn reportMemoryLeaks(): usize {
        let leaks: usize = 0;
        let pi: usize = 0;
        while (pi < _.pools.items.len) : (pi += 1) {
            let pool = &_.pools.items[pi];
            let bi: usize = 0;
            while (bi < pool.blocks.items.len) : (bi += 1) {
                let blk = &pool.blocks.items[bi];
                if (!blk.alive) { continue; }
                if (blk.is_dedicated) {
                    leaks += blk.dedicated.leakCount();
                } else {
                    let st = blk.free_list.stats();
                    leaks += st.live_allocation_count;
                }
            }
        }
        return leaks;
    }

    /// Generate a comprehensive snapshot report of all blocks and live allocations.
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
                    let alloc_bytes: u64 = blk.dedicated.allocatedBytes();
                    report.total_allocated_bytes += alloc_bytes;
                    let cnt: usize = blk.dedicated.leakCount();
                    report.live_allocation_count += cnt;
                    if (rep := blk.dedicated.getReport()) {
                        try report.allocations.append(allocator, rep);
                    }
                    try report.blocks.append(allocator, MemoryBlockReport {
                        block_index: bi,
                        memory_type_index: pi,
                        size: blk.size,
                        allocated: alloc_bytes,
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
