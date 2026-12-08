// Source: crates.io/gpu-descriptor@0.3.2 (https://github.com/zakarumych/gpu-descriptor, MIT OR Apache-2.0) | Upstream LOC: 669 -> CP LOC: 555 (83.0%)
// Pooled GPU descriptor set allocator built on `gpu-descriptor-types`.

const std = @import("std");
import * as types from "../../gpu-descriptor-types/src/index.cp";

export { types };

pub const DescriptorPoolCreateFlags = types.DescriptorPoolCreateFlags;
pub const DescriptorTotalCount = types.DescriptorTotalCount;
pub const CreatePoolError = types.CreatePoolError;
pub const DeviceAllocationError = types.DeviceAllocationError;
pub const DescriptorPoolCreateInfo = types.DescriptorPoolCreateInfo;

pub const MIN_SETS: u32 = 64;
pub const MAX_SETS: u32 = 512;

pub const AllocationError = error{
    OutOfDeviceMemory,
    OutOfHostMemory,
    Fragmentation,
    OutOfMemory,
};

pub const DescriptorSetLayoutCreateFlags = struct {
    pub bits: u32,

    pub const EMPTY: DescriptorSetLayoutCreateFlags = DescriptorSetLayoutCreateFlags{ .bits = 0 };
    pub const UPDATE_AFTER_BIND: DescriptorSetLayoutCreateFlags = DescriptorSetLayoutCreateFlags{ .bits = 0x2 };

    pub static fn empty(): DescriptorSetLayoutCreateFlags {
        return EMPTY;
    }

    pub static fn fromBits(bits: u32): DescriptorSetLayoutCreateFlags {
        return DescriptorSetLayoutCreateFlags{ .bits = bits };
    }

    pub fn contains(other: DescriptorSetLayoutCreateFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: DescriptorSetLayoutCreateFlags): bool {
        return _.bits == other.bits;
    }
};

pub fn DescriptorSet(comptime S: type): type {
    return struct {
        pub raw_val: S,
        pub pool_id: u64,
        pub size: DescriptorTotalCount,
        pub update_after_bind: bool,

        pub fn raw(): *const S {
            return &_.raw_val;
        }

        pub fn rawMut(*_): *S {
            return &_.raw_val;
        }

        pub fn poolId(): u64 {
            return _.pool_id;
        }

        pub fn isUpdateAfterBind(): bool {
            return _.update_after_bind;
        }

        pub fn descriptorCount(): DescriptorTotalCount {
            return _.size;
        }
    };
}

pub fn DescriptorPoolEntry(comptime P: type): type {
    return struct {
        pub raw: P,
        pub allocated: u32,
        pub available: u32,
        pub capacity: u32,
        pub live: bool,

        pub static fn init(raw: P, max_sets: u32): @This() {
            return .{
                .raw = raw,
                .allocated = 0,
                .available = max_sets,
                .capacity = max_sets,
                .live = true,
            };
        }

        pub fn isEmpty(): bool {
            return _.allocated == 0;
        }

        pub fn hasAvailable(): bool {
            return _.live and _.available > 0;
        }
    };
}

pub struct BucketKey {
    pub size: DescriptorTotalCount,
    pub update_after_bind: bool,

    pub fn eql(other: BucketKey): bool {
        return _.update_after_bind == other.update_after_bind and
            _.size.sampler == other.size.sampler and
            _.size.combined_image_sampler == other.size.combined_image_sampler and
            _.size.sampled_image == other.size.sampled_image and
            _.size.storage_image == other.size.storage_image and
            _.size.uniform_texel_buffer == other.size.uniform_texel_buffer and
            _.size.storage_texel_buffer == other.size.storage_texel_buffer and
            _.size.uniform_buffer == other.size.uniform_buffer and
            _.size.storage_buffer == other.size.storage_buffer and
            _.size.uniform_buffer_dynamic == other.size.uniform_buffer_dynamic and
            _.size.storage_buffer_dynamic == other.size.storage_buffer_dynamic and
            _.size.input_attachment == other.size.input_attachment and
            _.size.acceleration_structure == other.size.acceleration_structure and
            _.size.inline_uniform_block_bytes == other.size.inline_uniform_block_bytes and
            _.size.inline_uniform_block_bindings == other.size.inline_uniform_block_bindings;
    }
}

pub fn scaleDescriptorCount(base: DescriptorTotalCount, mult: u32): DescriptorTotalCount {
    return DescriptorTotalCount{
        .sampler = base.sampler *| mult,
        .combined_image_sampler = base.combined_image_sampler *| mult,
        .sampled_image = base.sampled_image *| mult,
        .storage_image = base.storage_image *| mult,
        .uniform_texel_buffer = base.uniform_texel_buffer *| mult,
        .storage_texel_buffer = base.storage_texel_buffer *| mult,
        .uniform_buffer = base.uniform_buffer *| mult,
        .storage_buffer = base.storage_buffer *| mult,
        .uniform_buffer_dynamic = base.uniform_buffer_dynamic *| mult,
        .storage_buffer_dynamic = base.storage_buffer_dynamic *| mult,
        .input_attachment = base.input_attachment *| mult,
        .acceleration_structure = base.acceleration_structure *| mult,
        .inline_uniform_block_bytes = base.inline_uniform_block_bytes *| mult,
        .inline_uniform_block_bindings = base.inline_uniform_block_bindings *| mult,
    };
}

pub fn computePoolSize(total: u32, requested: u32, max_sets_per_pool: u32): u32 {
    const cap = if (max_sets_per_pool == 0) MAX_SETS else max_sets_per_pool;
    let target: u32 = if (total == 0) MIN_SETS else total *| 2;
    if (target < requested) target = requested;
    if (target < MIN_SETS) target = MIN_SETS;
    if (target > cap) target = cap;
    return target;
}

pub struct AllocatorStats {
    pub total_buckets: usize,
    pub total_pools: usize,
    pub total_allocated_sets: u32,
    pub total_available_sets: u32,
    pub pools_created: u64,
    pub pools_destroyed: u64,
}

/// Abstract virtual device handle for pooled allocation (or pluggable with any Vulkan/wgpu backend).
pub struct MockDevice {
    pub next_pool_id: u64,
    pub next_set_id: u64,
    pub active_pools: usize,
    pub active_sets: usize,
    pub fail_oom: bool,

    pub static fn init(): MockDevice {
        return MockDevice{
            .next_pool_id = 1,
            .next_set_id = 1,
            .active_pools = 0,
            .active_sets = 0,
            .fail_oom = false,
        };
    }

    pub fn createDescriptorPool(
        *_,
        descriptor_count: *const DescriptorTotalCount,
        max_sets: u32,
        flags: DescriptorPoolCreateFlags,
    ): !u64 {
        * = descriptor_count;
        * = max_sets;
        * = flags;
        if (_.fail_oom) return AllocationError.OutOfDeviceMemory;
        const id = _.next_pool_id;
        _.next_pool_id += 1;
        _.active_pools += 1;
        return id;
    }

    pub fn destroyDescriptorPool(*_, pool: u64) {
        * = pool;
        if (_.active_pools > 0) {
            _.active_pools -= 1;
        }
    }

    pub fn allocDescriptorSets(
        *_,
        allocator: std.mem.Allocator,
        pool: u64,
        count: u32,
        out: *std.ArrayListUnmanaged(u64),
    ): !void {
        * = pool;
        if (_.fail_oom) return AllocationError.OutOfDeviceMemory;
        let i: u32 = 0;
        while (i < count) {
            const sid = _.next_set_id;
            _.next_set_id += 1;
            _.active_sets += 1;
            try out.append(allocator, sid);
            i += 1;
        }
    }

    pub fn deallocDescriptorSets(*_, pool: u64, sets: []const u64) {
        * = pool;
        if (_.active_sets >= sets.len) {
            _.active_sets -= sets.len;
        } else {
            _.active_sets = 0;
        }
    }
}

pub fn DescriptorBucket(comptime P: type): type {
    return struct {
        const Self = @This();

        pub key: BucketKey,
        pub offset: u64,
        pub pools: std.ArrayListUnmanaged(DescriptorPoolEntry(P)),
        pub total: u32,
        pub update_after_bind: bool,
        pub size: DescriptorTotalCount,

        pub static fn init(size: DescriptorTotalCount, update_after_bind: bool): Self {
            return Self{
                .key = BucketKey{ .size = size, .update_after_bind = update_after_bind },
                .offset = 0,
                .pools = std.ArrayListUnmanaged(DescriptorPoolEntry(P)).empty,
                .total = 0,
                .update_after_bind = update_after_bind,
                .size = size,
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.pools.deinit(allocator);
        }

        pub fn livePoolCount(): usize {
            let n: usize = 0;
            let i: usize = 0;
            while (i < _.pools.items.len) {
                if (_.pools.items[i].live) n += 1;
                i += 1;
            }
            return n;
        }

        pub fn availableSets(): u32 {
            let n: u32 = 0;
            let i: usize = 0;
            while (i < _.pools.items.len) {
                if (_.pools.items[i].live) n += _.pools.items[i].available;
                i += 1;
            }
            return n;
        }

        pub fn findAvailablePool(): usize? {
            let i: usize = 0;
            while (i < _.pools.items.len) {
                if (_.pools.items[i].hasAvailable()) return i;
                i += 1;
            }
            return null;
        }
    };
}

/// Pooled descriptor allocator managing buckets keyed by `(DescriptorTotalCount, update_after_bind)`.
pub fn DescriptorAllocator(comptime P: type, comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Set = DescriptorSet(S);
        pub const Bucket = DescriptorBucket(P);

        pub allocator: std.mem.Allocator,
        pub buckets: std.ArrayListUnmanaged(Bucket),
        pub max_update_after_bind_descriptors_in_all_pools: u32,
        pub total_update_after_bind_descriptors: u32,
        pub max_sets_per_pool: u32,
        pub pools_created: u64,
        pub pools_destroyed: u64,

        pub static fn init(allocator: std.mem.Allocator, max_update_after_bind_descriptors: u32): Self {
            return Self{
                .allocator = allocator,
                .buckets = std.ArrayListUnmanaged(Bucket).empty,
                .max_update_after_bind_descriptors_in_all_pools = max_update_after_bind_descriptors,
                .total_update_after_bind_descriptors = 0,
                .max_sets_per_pool = MAX_SETS,
                .pools_created = 0,
                .pools_destroyed = 0,
            };
        }

        pub fn deinit(*_) {
            let i: usize = 0;
            while (i < _.buckets.items.len) {
                _.buckets.items[i].deinit(_.allocator);
                i += 1;
            }
            _.buckets.deinit(_.allocator);
        }

        fn findOrCreateBucket(*_, size: DescriptorTotalCount, update_after_bind: bool): !usize {
            const target = BucketKey{ .size = size, .update_after_bind = update_after_bind };
            let i: usize = 0;
            while (i < _.buckets.items.len) {
                if (_.buckets.items[i].key.eql(target)) return i;
                i += 1;
            }
            const idx = _.buckets.items.len;
            try _.buckets.append(_.allocator, Bucket.init(size, update_after_bind));
            return idx;
        }

        pub fn allocate(
            *_,
            device: anytype,
            layout_size: DescriptorTotalCount,
            layout_flags: DescriptorSetLayoutCreateFlags,
            count: u32,
            out_sets: *std.ArrayListUnmanaged(Set),
        ): !void {
            if (count == 0) return;
            const uab = layout_flags.contains(DescriptorSetLayoutCreateFlags.UPDATE_AFTER_BIND);
            const bucket_idx = try _.findOrCreateBucket(layout_size, uab);

            let remaining: u32 = count;
            while (remaining > 0) {
                let pool_idx_opt = _.buckets.items[bucket_idx].findAvailablePool();
                if (pool_idx_opt == null) {
                    const pool_sets = computePoolSize(_.buckets.items[bucket_idx].total, remaining, _.max_sets_per_pool);
                    const pool_desc = scaleDescriptorCount(layout_size, pool_sets);
                    if (uab and _.max_update_after_bind_descriptors_in_all_pools > 0) {
                        const needed = pool_desc.total();
                        if (_.total_update_after_bind_descriptors +| needed > _.max_update_after_bind_descriptors_in_all_pools) {
                            return AllocationError.Fragmentation;
                        }
                        _.total_update_after_bind_descriptors += needed;
                    }
                    let pool_flags = DescriptorPoolCreateFlags.FREE_DESCRIPTOR_SET;
                    if (uab) {
                        pool_flags = pool_flags.unionWith(DescriptorPoolCreateFlags.UPDATE_AFTER_BIND);
                    }
                    const raw_pool = try device.createDescriptorPool(&pool_desc, pool_sets, pool_flags);
                    const new_idx = _.buckets.items[bucket_idx].pools.items.len;
                    try _.buckets.items[bucket_idx].pools.append(_.allocator, DescriptorPoolEntry(P).init(raw_pool, pool_sets));
                    _.pools_created += 1;
                    pool_idx_opt = new_idx;
                }

                const pidx = pool_idx_opt.?;
                const avail = _.buckets.items[bucket_idx].pools.items[pidx].available;
                const take: u32 = if (remaining < avail) remaining else avail;

                let raw_sets = std.ArrayListUnmanaged(S).empty;
                defer raw_sets.deinit(_.allocator);
                try device.allocDescriptorSets(_.allocator, _.buckets.items[bucket_idx].pools.items[pidx].raw, take, &raw_sets);

                const pool_id = _.buckets.items[bucket_idx].offset + @as(u64, @intCast(pidx));
                let si: usize = 0;
                while (si < raw_sets.items.len) {
                    try out_sets.append(_.allocator, Set{
                        .raw_val = raw_sets.items[si],
                        .pool_id = pool_id,
                        .size = layout_size,
                        .update_after_bind = uab,
                    });
                    si += 1;
                }

                _.buckets.items[bucket_idx].pools.items[pidx].allocated += take;
                _.buckets.items[bucket_idx].pools.items[pidx].available -= take;
                _.buckets.items[bucket_idx].total += take;
                remaining -= take;
            }
        }

        pub fn free(*_, device: anytype, sets: []const Set) {
            let i: usize = 0;
            while (i < sets.len) {
                const s = sets[i];
                const key = BucketKey{ .size = s.size, .update_after_bind = s.update_after_bind };
                let bi: usize = 0;
                while (bi < _.buckets.items.len) {
                    if (_.buckets.items[bi].key.eql(key)) {
                        let bucket = &_.buckets.items[bi];
                        if (s.pool_id >= bucket.offset) {
                            const rel: usize = @intCast(s.pool_id - bucket.offset);
                            if (rel < bucket.pools.items.len and bucket.pools.items[rel].live) {
                                const raw_arr: [1]S = .{ s.raw_val };
                                device.deallocDescriptorSets(bucket.pools.items[rel].raw, &raw_arr);
                                if (bucket.pools.items[rel].allocated > 0) {
                                    bucket.pools.items[rel].allocated -= 1;
                                    bucket.pools.items[rel].available += 1;
                                }
                                if (bucket.total > 0) {
                                    bucket.total -= 1;
                                }
                            }
                        }
                        break;
                    }
                    bi += 1;
                }
                i += 1;
            }
        }

        pub fn cleanup(*_, device: anytype) {
            let bi: usize = 0;
            while (bi < _.buckets.items.len) {
                let bucket = &_.buckets.items[bi];
                let pi: usize = 0;
                while (pi < bucket.pools.items.len) {
                    if (bucket.pools.items[pi].live and bucket.pools.items[pi].isEmpty()) {
                        device.destroyDescriptorPool(bucket.pools.items[pi].raw);
                        bucket.pools.items[pi].live = false;
                        bucket.pools.items[pi].available = 0;
                        _.pools_destroyed += 1;
                    }
                    pi += 1;
                }
                bi += 1;
            }
        }

        pub fn stats(): AllocatorStats {
            let total_pools: usize = 0;
            let total_alloc: u32 = 0;
            let total_avail: u32 = 0;
            let bi: usize = 0;
            while (bi < _.buckets.items.len) {
                total_pools += _.buckets.items[bi].livePoolCount();
                total_alloc += _.buckets.items[bi].total;
                total_avail += _.buckets.items[bi].availableSets();
                bi += 1;
            }
            return AllocatorStats{
                .total_buckets = _.buckets.items.len,
                .total_pools = total_pools,
                .total_allocated_sets = total_alloc,
                .total_available_sets = total_avail,
                .pools_created = _.pools_created,
                .pools_destroyed = _.pools_destroyed,
            };
        }

        pub fn allocateSingle(
            *_,
            device: anytype,
            layout_size: DescriptorTotalCount,
            layout_flags: DescriptorSetLayoutCreateFlags,
        ): !Set {
            let tmp = std.ArrayListUnmanaged(Set).empty;
            defer tmp.deinit(_.allocator);
            try _.allocate(device, layout_size, layout_flags, 1, &tmp);
            return tmp.items[0];
        }

        pub fn freeSingle(*_, device: anytype, set: Set) {
            const arr: [1]Set = .{ set };
            _.free(device, &arr);
        }

        pub fn setMaxSetsPerPool(*_, max_sets: u32) {
            if (max_sets >= MIN_SETS) {
                _.max_sets_per_pool = max_sets;
            } else {
                _.max_sets_per_pool = MIN_SETS;
            }
        }

        pub fn bucketCount(): usize {
            return _.buckets.items.len;
        }

        pub fn totalAllocatedSets(): u32 {
            let acc: u32 = 0;
            let i: usize = 0;
            while (i < _.buckets.items.len) {
                acc += _.buckets.items[i].total;
                i += 1;
            }
            return acc;
        }

        pub fn destroyAllPools(*_, device: anytype) {
            let bi: usize = 0;
            while (bi < _.buckets.items.len) {
                let bucket = &_.buckets.items[bi];
                let pi: usize = 0;
                while (pi < bucket.pools.items.len) {
                    if (bucket.pools.items[pi].live) {
                        device.destroyDescriptorPool(bucket.pools.items[pi].raw);
                        bucket.pools.items[pi].live = false;
                        bucket.pools.items[pi].allocated = 0;
                        bucket.pools.items[pi].available = 0;
                        _.pools_destroyed += 1;
                    }
                    pi += 1;
                }
                bucket.total = 0;
                bi += 1;
            }
            _.total_update_after_bind_descriptors = 0;
        }

        pub fn updateAfterBindUsed(): u32 {
            return _.total_update_after_bind_descriptors;
        }

        pub fn updateAfterBindLimit(): u32 {
            return _.max_update_after_bind_descriptors_in_all_pools;
        }
    };
}

/// Format an `AllocationError` into a human-readable diagnostic string.
pub fn errorMessage(err: AllocationError): []const u8 {
    return switch (err) {
        AllocationError.OutOfDeviceMemory => "Device memory exhausted",
        AllocationError.OutOfHostMemory => "Host memory exhausted",
        AllocationError.Fragmentation => "Fragmentation",
        AllocationError.OutOfMemory => "Out of host memory",
    };
}
