// Type definitions for CP

export class CoreId {
    id: usize,
    fn new(id: usize): CoreId;
    fn eql(other: CoreId): bool;
    fn cmp(other: CoreId): std.math.Order;
    fn lessThan(other: CoreId): bool;
    fn hash(): u64;
    fn isValid(): bool;
}

export class CpuSet {
    words: [CPU_SET_WORDS]usize,
    fn empty(): CpuSet;
    fn single(core_id: CoreId): CpuSet;
    fn fromSlice(ids: &[]CoreId): CpuSet;
    fn fromRange(start_id: usize, end_exclusive: usize): CpuSet;
    fn zero(_: auto);
    fn set(_: auto, cpu: usize);
    fn clear(_: auto, cpu: usize);
    fn isSet(cpu: usize): bool;
    fn isEmpty(): bool;
    fn count(): usize;
    fn first(): CoreId?;
    fn last(): CoreId?;
    fn eql(other: CpuSet): bool;
    fn bitwiseAnd(other: CpuSet): CpuSet;
    fn bitwiseOr(other: CpuSet): CpuSet;
    fn bitwiseXor(other: CpuSet): CpuSet;
    fn isSubsetOf(superset: CpuSet): bool;
    fn toCoreIds(allocator: std.mem.Allocator): ![]CoreId;
    fn toU64Mask(): u64;
    fn fromU64Mask(mask: u64): CpuSet;
}

export enum PlatformBackend {
    linux,
    windows,
    macos,
    freebsd,
    netbsd,
    unsupported
}

export fn activeBackend(): PlatformBackend;
export class AffinityGuard {
    saved_mask: CpuSet?,
    restored: bool,
    fn capture(): AffinityGuard;
    fn restore(_: auto): bool;
}

export fn getCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn setForCurrent(core_id: CoreId): bool;
export fn getAffinityMask(): CpuSet?;
export fn setMaskForCurrent(mask: CpuSet): bool;
export fn getAffinityMaskForPid(pid: i32): CpuSet?;
export fn setAffinityMaskForPid(pid: i32, mask: CpuSet): bool;
export fn getNumCpus(): usize;
export fn parseCpuList(text: &[]u8): CpuSet?;
export fn formatCpuList(allocator: std.mem.Allocator, set: CpuSet): ![]u8;
export fn getCoreIdsHelper(allocator: std.mem.Allocator): ([]CoreId)?;
export fn setForCurrentHelper(core_id: CoreId): bool;
export fn linuxGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn linuxSetForCurrent(core_id: CoreId): bool;
export fn linuxGetAffinityMask(pid: i32): CpuSet?;
export fn linuxSetAffinityMask(pid: i32, mask: CpuSet): bool;
export fn windowsGetAffinityMask(): CpuSet?;
export fn windowsGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn windowsSetAffinityMask(mask: CpuSet): bool;
export fn windowsSetForCurrent(core_id: CoreId): bool;
export fn macosGetAffinityMask(): CpuSet?;
export fn macosGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn macosSetForCurrent(core_id: CoreId): bool;
export fn freebsdGetAffinityMask(): CpuSet?;
export fn freebsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn freebsdSetAffinityMask(mask: CpuSet): bool;
export fn freebsdSetForCurrent(core_id: CoreId): bool;
export fn netbsdGetAffinityMask(): CpuSet?;
export fn netbsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)?;
export fn netbsdSetAffinityMask(mask: CpuSet): bool;
export fn netbsdSetForCurrent(core_id: CoreId): bool;
