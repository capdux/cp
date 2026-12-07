// Type definitions for CP

export class NUIDStr {
    buf: [TOTAL_LEN]u8,
    fn asStr(): &[]u8;
    fn len(): usize;
    fn intoBytes(): [TOTAL_LEN]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn eql(other: NUIDStr): bool;
}

export class NUID {
    pre: [PRE_LEN]u8,
    seq: u64,
    inc: u64,
    rng_state: u64,
    fn new(): NUID;
    fn newWithSeed(seed: u64): NUID;
    fn default(): NUID;
    fn nextRandU64(_: auto): u64;
    fn randomizePrefix(_: auto);
    fn resetSequential(_: auto);
    fn next(_: auto): NUIDStr;
}

export fn acquireGlobalLock();
export fn releaseGlobalLock();
export fn next(): NUIDStr;
