// Source: crates.io/gpu-descriptor-types@0.2.0 (https://github.com/zakarumych/gpu-descriptor, MIT OR Apache-2.0) | Upstream LOC: 134 -> CP LOC: 132 (98.5%)
// Descriptor pool flags, descriptor total counts, and device allocation error types.

const std = @import("std");

pub const DescriptorPoolCreateFlags = struct {
    pub bits: u32,

    pub const EMPTY: DescriptorPoolCreateFlags = DescriptorPoolCreateFlags{ .bits = 0 };
    pub const FREE_DESCRIPTOR_SET: DescriptorPoolCreateFlags = DescriptorPoolCreateFlags{ .bits = 0x1 };
    pub const UPDATE_AFTER_BIND: DescriptorPoolCreateFlags = DescriptorPoolCreateFlags{ .bits = 0x2 };

    pub static fn empty(): DescriptorPoolCreateFlags {
        return EMPTY;
    }

    pub static fn fromBits(bits: u32): DescriptorPoolCreateFlags {
        return DescriptorPoolCreateFlags{ .bits = bits };
    }

    pub fn contains(other: DescriptorPoolCreateFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn unionWith(other: DescriptorPoolCreateFlags): DescriptorPoolCreateFlags {
        return DescriptorPoolCreateFlags{ .bits = _.bits | other.bits };
    }

    pub fn intersect(other: DescriptorPoolCreateFlags): DescriptorPoolCreateFlags {
        return DescriptorPoolCreateFlags{ .bits = _.bits & other.bits };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: DescriptorPoolCreateFlags): bool {
        return _.bits == other.bits;
    }
};

pub const DescriptorTotalCount = struct {
    pub sampler: u32 = 0,
    pub combined_image_sampler: u32 = 0,
    pub sampled_image: u32 = 0,
    pub storage_image: u32 = 0,
    pub uniform_texel_buffer: u32 = 0,
    pub storage_texel_buffer: u32 = 0,
    pub uniform_buffer: u32 = 0,
    pub storage_buffer: u32 = 0,
    pub uniform_buffer_dynamic: u32 = 0,
    pub storage_buffer_dynamic: u32 = 0,
    pub input_attachment: u32 = 0,
    pub acceleration_structure: u32 = 0,
    pub inline_uniform_block_bytes: u32 = 0,
    pub inline_uniform_block_bindings: u32 = 0,

    pub static fn default(): DescriptorTotalCount {
        return DescriptorTotalCount{};
    }

    pub fn total(): u32 {
        return _.sampler +
            _.combined_image_sampler +
            _.sampled_image +
            _.storage_image +
            _.uniform_texel_buffer +
            _.storage_texel_buffer +
            _.uniform_buffer +
            _.storage_buffer +
            _.uniform_buffer_dynamic +
            _.storage_buffer_dynamic +
            _.input_attachment +
            _.acceleration_structure +
            _.inline_uniform_block_bytes +
            _.inline_uniform_block_bindings;
    }

    pub fn isZero(): bool {
        return _.total() == 0;
    }

    pub fn add(other: DescriptorTotalCount): DescriptorTotalCount {
        return DescriptorTotalCount{
            .sampler = _.sampler + other.sampler,
            .combined_image_sampler = _.combined_image_sampler + other.combined_image_sampler,
            .sampled_image = _.sampled_image + other.sampled_image,
            .storage_image = _.storage_image + other.storage_image,
            .uniform_texel_buffer = _.uniform_texel_buffer + other.uniform_texel_buffer,
            .storage_texel_buffer = _.storage_texel_buffer + other.storage_texel_buffer,
            .uniform_buffer = _.uniform_buffer + other.uniform_buffer,
            .storage_buffer = _.storage_buffer + other.storage_buffer,
            .uniform_buffer_dynamic = _.uniform_buffer_dynamic + other.uniform_buffer_dynamic,
            .storage_buffer_dynamic = _.storage_buffer_dynamic + other.storage_buffer_dynamic,
            .input_attachment = _.input_attachment + other.input_attachment,
            .acceleration_structure = _.acceleration_structure + other.acceleration_structure,
            .inline_uniform_block_bytes = _.inline_uniform_block_bytes + other.inline_uniform_block_bytes,
            .inline_uniform_block_bindings = _.inline_uniform_block_bindings + other.inline_uniform_block_bindings,
        };
    }
};

pub const CreatePoolError = error{
    OutOfDeviceMemory,
    OutOfHostMemory,
    Fragmentation,
};

pub const DeviceAllocationError = error{
    OutOfDeviceMemory,
    OutOfHostMemory,
    OutOfPoolMemory,
    FragmentedPool,
};

pub const DescriptorPoolCreateInfo = struct {
    pub descriptor_count: DescriptorTotalCount,
    pub max_sets: u32,
    pub flags: DescriptorPoolCreateFlags,

    pub static fn init(
        descriptor_count: DescriptorTotalCount,
        max_sets: u32,
        flags: DescriptorPoolCreateFlags,
    ): DescriptorPoolCreateInfo {
        return DescriptorPoolCreateInfo{
            .descriptor_count = descriptor_count,
            .max_sets = max_sets,
            .flags = flags,
        };
    }
};
