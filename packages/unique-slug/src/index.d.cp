// Type definitions for CP

export class MurmurHash3 {
    len: u32,
    rem: u32,
    k1: u32,
    h1: u32,
    fn init(seed: u32): MurmurHash3;
    fn hash(_: auto, data: &[]u8): &mut MurmurHash3;
    fn result(): u32;
}

export fn formatHex8(value: u32): [8]u8;
export fn uniqueSlugBuf(uniq: (&[]u8)?): [8]u8;
export fn uniqueSlug(allocator: std.mem.Allocator, uniq: (&[]u8)?): ![]u8;
