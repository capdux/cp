// Type definitions for CP

export class SegmentView {
    blocks: []Block,
    lane_length: usize,
    slice_idx: usize,
    lane_idx: usize,
    fn new(blocks: []Block, lanes: usize, slice_idx: usize, lane_idx: usize): SegmentView;
    fn laneOf(index: usize): usize;
    fn sliceOf(index: usize): usize;
    fn getBlock(index: usize): Block;
    fn setBlock(_: auto, index: usize, value: Block);
    fn xorBlock(_: auto, index: usize, value: Block);
}

export class Argon2Result {
    ok: bool,
    value: Argon2,
    err: Argon2Error,
    fn success(v: Argon2): Argon2Result;
    fn failure(e: Argon2Error): Argon2Result;
}

export class Argon2 {
    algorithm: Algorithm,
    version: Version,
    params: Params,
    secret: (&[]u8)?,
    fn default(): Argon2;
    fn new(algorithm: Algorithm, version: Version, params: Params): Argon2;
    fn newWithSecret(secret: &[]u8, algorithm: Algorithm, version: Version, params: Params): Argon2Result;
    fn fromParams(params: Params): Argon2;
    fn getParams(): Params;
    fn verifyInputs(pwd: &[]u8, salt: &[]u8): Argon2Error?;
    fn hashPasswordInto(pwd: &[]u8, salt: &[]u8, out: []u8): Argon2Error?;
    fn hashPasswordIntoWithMemory(pwd: &[]u8, salt: &[]u8, out: []u8, memory_blocks: []Block): Argon2Error?;
    fn fillMemory(pwd: &[]u8, salt: &[]u8, memory_blocks: []Block): Argon2Error?;
    fn hashPasswordWithSalt(password: &[]u8, salt: &[]u8): PasswordHashResult;
    fn hashPasswordCustomized(password: &[]u8, salt: &[]u8, alg_id: (&[]u8)?, ver_num: u32?, params: Params): PasswordHashResult;
    fn verifyPasswordHash(password: &[]u8, parsed_hash: PasswordHash): Argon2Error?;
    fn verifyPassword(password: &[]u8, phc_str: &[]u8): Argon2Error?;
    fn initialHash(pwd: &[]u8, salt: &[]u8, out: &[]u8): [64]u8;
    fn updateAddressBlock(address_block: &mut Block, input_block: &mut Block, zero_block: Block);
    fn fillBlocks(memory_blocks: []Block, initial_hash_in: [64]u8): Argon2Error?;
    fn finalize(memory_blocks: &[]Block, out: []u8): Argon2Error?;
}

