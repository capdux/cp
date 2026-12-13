// Type definitions for CP

export fn readUInt32BE(bytes: &[]u8, off: usize): u32;
export fn writeUInt32BE(bytes: []u8, val: u32, off: usize);
export fn ip(in_l: u32, in_r: u32, out: []u32, off: usize);
export fn rip(in_l: u32, in_r: u32, out: []u32, off: usize);
export fn pc1(in_l: u32, in_r: u32, out: []u32, off: usize);
export fn r28shl(num: u32, shift: u5): u32;
export fn pc2(in_l: u32, in_r: u32, out: []u32, off: usize);
export fn expand(r: u32, out: []u32, off: usize);
export fn substitute(in_l: u32, in_r: u32): u32;
export fn permute(num: u32): u32;
export fn padSplit(alloc: std.mem.Allocator, num: u32, size: usize, group: usize): ![]u8;
export fn StreamCipher(comptime Impl: type): type;
export fn CbcCore(comptime BaseCore: type): type;
export fn instantiate(comptime BaseCore: type): type;
