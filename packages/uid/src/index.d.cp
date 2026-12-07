// Type definitions for CP

export fn byteToHex(b: u8): [2]u8;
export class UidGenerator {
    prng: std.Random.DefaultPrng,
    buffer: [512]u8,
    initialized: bool,
    idx: u64,
    fn initWithSeed(seed: u64): UidGenerator;
    fn init(): UidGenerator;
    fn refill(_: auto);
    fn next(_: auto, alloc: std.mem.Allocator, len: u64): ![]u8;
}

export class SecureUidGenerator {
    buffer: [4096]u8,
    initialized: bool,
    idx: u64,
    fn init(): SecureUidGenerator;
    fn next(_: auto, alloc: std.mem.Allocator, len: u64): ![]u8;
}

export class SingleUidGenerator {
    prng: std.Random.DefaultPrng,
    fn initWithSeed(seed: u64): SingleUidGenerator;
    fn init(): SingleUidGenerator;
    fn next(_: auto, alloc: std.mem.Allocator, len: u64): ![]u8;
}

export fn uid(alloc: std.mem.Allocator, len: u64): ![]u8;
export fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8;
export fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8;
