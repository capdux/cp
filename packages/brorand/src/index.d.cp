// Type definitions for CP

import { fillRandom, randomBytes } from "cap:crypto";
export class CustomRandSource {
    ctx: &mut anyopaque,
    get_bytes: GetBytesFn?,
    get_byte: GetByteFn?,
}

export class Rand {
    source: CustomRandSource?,
    fn init(): Rand;
    fn initCustom(source: CustomRandSource): Rand;
    fn generateInto(buf: []u8);
    fn generate(len: usize): []u8;
    fn generateAlloc(alloc: std.mem.Allocator, len: usize): ![]u8;
    fn _randInto(out: []u8);
}

export fn rand(len: usize): []u8;
