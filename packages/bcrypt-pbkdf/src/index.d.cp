// Type definitions for CP

export fn blowfishF(s_box: &[4][256]u32, val: u32): u32;
export fn stream2word(data: &[]u8, j_ptr: &mut usize): u32;
export class Blowfish {
    S: [4][256]u32,
    P: [18]u32,
    fn init(): Blowfish;
    fn encipher(x: []u32);
    fn decipher(x: []u32);
    fn expand0state(_: auto, key: &[]u8);
    fn expandstate(_: auto, data: &[]u8, key: &[]u8);
    fn enc(data: []u32, blocks: usize);
    fn decBlocks(data: []u32, blocks: usize);
}

export fn hash(sha2pass: &[]u8, sha2salt: &[]u8, out: []u8);
export fn sha512Hash(input: &[]u8, out: &mut [64]u8);
export fn pbkdf(allocator: std.mem.Allocator, pass: &[]u8, salt: &[]u8, key: []u8, rounds: u32): i32;
