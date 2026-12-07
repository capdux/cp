// Type definitions for CP

export enum Encoding {
    Raw,
    Utf8,
    Hex,
    Base64,
    Latin1
}

export error HashBaseError { DigestAlreadyCalled, UpdateNotImplemented, DigestNotImplemented, InvalidEncoding, InvalidHexLength, InvalidHexCharacter, InvalidBase64, OutOfMemory }

export fn toBuffer(alloc: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! HashBaseError;
export fn encodeDigest(alloc: std.mem.Allocator, raw: &[]u8, encoding: Encoding): []u8 ! HashBaseError;
export fn decodeHexNibble(c: u8): u8?;
export class HashBase {
    alloc: std.mem.Allocator,
    _block: []u8,
    _block_size: usize,
    _block_offset: usize,
    _length: [4]u32,
    _finalized: bool,
    _ctx: (&mut anyopaque)?,
    _update_fn: BlockUpdateFn?,
    _digest_fn: DigestFinalizeFn?,
    fn init(alloc: std.mem.Allocator, block_size: usize): HashBase ! HashBaseError;
    fn initWithHooks(alloc: std.mem.Allocator, block_size: usize, ctx: &mut anyopaque, update_fn: BlockUpdateFn, digest_fn: DigestFinalizeFn): HashBase ! HashBaseError;
    fn deinit(_: auto);
    fn _transform(_: auto, chunk: &[]u8, encoding: Encoding): void ! HashBaseError;
    fn _flush(_: auto): []u8 ! HashBaseError;
    fn update(_: auto, data: &[]u8): void ! HashBaseError;
    fn updateEncoded(_: auto, data: &[]u8, encoding: Encoding): void ! HashBaseError;
    fn _update(_: auto): void ! HashBaseError;
    fn digest(_: auto, encoding: Encoding): []u8 ! HashBaseError;
    fn _digest(_: auto): []u8 ! HashBaseError;
    fn totalBitLength(_: auto): u64;
}

