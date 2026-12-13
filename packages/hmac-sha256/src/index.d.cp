// Type definitions for CP

export class Hash {
    inner: std.crypto.hash.sha2.Sha256,
    total_len: usize,
    fn new(): Hash;
    fn default(): Hash;
    fn blockSize(): usize;
    fn outputSize(): usize;
    fn update(_: auto, input: &[]u8);
    fn updateByte(_: auto, b: u8);
    fn updateSlices(_: auto, chunks: &[]&[]u8);
    fn bytesProcessed(): usize;
    fn clone(): Hash;
    fn reset(_: auto);
    fn finalize(_: auto): [32]u8;
    fn finalizeInto(_: auto, out: &mut [32]u8);
    fn finalizeReset(_: auto): [32]u8;
    fn finalizeIntoReset(_: auto, out: &mut [32]u8);
    fn finalizeVerify(_: auto, expected: &[32]u8): bool;
    fn verifyWithRef(_: auto, expected: &[]u8): bool;
    fn hash(input: &[]u8): [32]u8;
    fn verify(input: &[]u8, expected: &[32]u8): bool;
    fn verifySlice(input: &[]u8, expected: &[]u8): bool;
    fn hashHex(input: &[]u8, out_hex: &mut [64]u8);
    fn hashHexAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
}

export class HMAC {
    inner: std.crypto.auth.hmac.sha2.HmacSha256,
    initial: std.crypto.auth.hmac.sha2.HmacSha256,
    total_len: usize,
    fn new(k: &[]u8): HMAC;
    fn blockSize(): usize;
    fn outputSize(): usize;
    fn mac(input: &[]u8, k: &[]u8): [32]u8;
    fn verify(input: &[]u8, k: &[]u8, expected: &[32]u8): bool;
    fn verifySlice(input: &[]u8, k: &[]u8, expected: &[]u8): bool;
    fn macHex(input: &[]u8, k: &[]u8, out_hex: &mut [64]u8);
    fn macHexAlloc(alloc: std.mem.Allocator, input: &[]u8, k: &[]u8): ![]u8;
    fn update(_: auto, input: &[]u8);
    fn updateByte(_: auto, b: u8);
    fn updateSlices(_: auto, chunks: &[]&[]u8);
    fn bytesProcessed(): usize;
    fn clone(): HMAC;
    fn reset(_: auto);
    fn finalize(_: auto): [32]u8;
    fn finalizeInto(_: auto, out: &mut [32]u8);
    fn finalizeReset(_: auto): [32]u8;
    fn finalizeVerify(_: auto, expected: &[32]u8): bool;
    fn verifyWithRef(_: auto, expected: &[]u8): bool;
}

export enum HkdfError {
    OutputTooLong
}

export class HKDF {
    fn extract(salt: &[]u8, ikm: &[]u8): [32]u8;
    fn expandChecked(out: []u8, prk: &[]u8, info: &[]u8): HkdfError?;
    fn expand(out: []u8, prk: &[]u8, info: &[]u8);
    fn derive(out: []u8, salt: &[]u8, ikm: &[]u8, info: &[]u8): HkdfError?;
    fn deriveKey32(salt: &[]u8, ikm: &[]u8, info: &[]u8): [32]u8;
    fn deriveAlloc(alloc: std.mem.Allocator, salt: &[]u8, ikm: &[]u8, info: &[]u8, length: usize): !([]u8)?;
}

export fn verify(x: &[]u8, y: &[]u8): bool;
export fn encodeHex(digest: &[32]u8): [64]u8;
export fn decodeHex(hex: &[]u8): [32]u8?;
export fn verifyHex(digest: &[32]u8, expected_hex: &[]u8): bool;
export class WrappedHash {
    core: Hash,
    fn new(): WrappedHash;
    fn default(): WrappedHash;
    fn newWithPrefix(prefix: &[]u8): WrappedHash;
    fn algorithmName(): &[]u8;
    fn outputSize(): usize;
    fn blockSize(): usize;
    fn digest(data: &[]u8): [32]u8;
    fn update(_: auto, data: &[]u8);
    fn chainUpdate(_: auto, data: &[]u8): &mut WrappedHash;
    fn reset(_: auto);
    fn finalize(_: auto): [32]u8;
    fn finalizeInto(_: auto, out: &mut [32]u8);
    fn finalizeReset(_: auto): [32]u8;
    fn finalizeIntoReset(_: auto, out: &mut [32]u8);
    fn finalizeVerify(_: auto, expected: &[32]u8): bool;
    fn clone(): WrappedHash;
}

export fn loadBe(base: &[]u8, offset: usize): u32;
export fn storeBe(base: []u8, offset: usize, x: u32);
export class BlockState {
    h: [8]u32,
    fn new(): BlockState;
    fn fromMidstate(words: [8]u32): BlockState;
    fn compressBlock(_: auto, block: &[]u8);
    fn compressBlocks(_: auto, input: &[]u8): usize;
    fn store(out: &mut [32]u8);
}

