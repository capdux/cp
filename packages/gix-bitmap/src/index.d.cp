// Type definitions for CP

export enum EwahError {
    EofReadingNumBits,
    EofReadingChunkLength,
    ChunkLengthOverflow,
    EofReadingBitData,
    EofReadingRlw,
    WordCountExceedsU32,
    RlwOffsetExceedsU32,
    OutOfMemory
}

export class DecodedU32 {
    value: u32,
    rest: &[]u8,
}

export fn decodeU32(data: &[]u8): DecodedU32?;
export fn rlwRunningLen(w: u64): u64;
export fn rlwRunningLenBits(w: u64): u64;
export fn rlwLiteralWords(w: u64): u64;
export fn rlwRunbitIsSet(w: u64): bool;
export class EwahVec {
    num_bits_raw: u32,
    bits: std.ArrayList(u64),
    rlw: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !EwahVec;
    fn fromBits(alloc: std.mem.Allocator, bit_values: &[]bool): !EwahVec?;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): EwahError?;
    fn forEachSetBit(comptime Ctx: type, ctx: &mut Ctx, callback: (&mut Ctx, usize) => bool): bool;
    fn numBits(): usize;
}

export class DecodedEwah {
    bitmap: EwahVec,
    rest: &[]u8,
}

export union(enum) DecodeResult {
    ok: DecodedEwah,
    err: EwahError,
}

export fn decode(alloc: std.mem.Allocator, data: &[]u8): DecodeResult;
