// Source: crates.io/argon2@0.6.0 (https://github.com/RustCrypto/password-hashes, MIT OR Apache-2.0) | Upstream LOC: 2082 -> CP LOC: 2378 (114.2%)
//
// Pure-CP RFC 9106 Argon2d, Argon2i, and Argon2id password hashing and key
// derivation library, ported 1:1 from RustCrypto `argon2` 0.6.0 with built-in
// RFC 7693 BLAKE2b and PHC string format support.

export {
    B64Error,
    Argon2Error,
    PasswordHashError,
    errorMessage,
    toPasswordHashError,
    passwordHashErrorMessage,
} from "./error.cp";

export {
    ARGON2D_IDENT,
    ARGON2I_IDENT,
    ARGON2ID_IDENT,
    Algorithm,
    AlgorithmResult,
    defaultAlgorithm,
    algorithmFromStr,
    algorithmNew,
    algorithmAsStr,
    algorithmToU32,
    algorithmToLeBytes,
    Version,
    VersionResult,
    defaultVersion,
    versionToU32,
    versionFromU32,
    versionToLeBytes,
    u32ToLeBytes,
} from "./algorithm.cp";

export { Blake2b, blake2bLong } from "./blake2b.cp";
export { Block } from "./block.cp";
export {
    SYNC_POINTS,
    b64Encode,
    b64Decode,
    KeyId,
    KeyIdResult,
    AssociatedData,
    AssociatedDataResult,
    Params,
    ParamsResult,
    ParamsBuilder,
} from "./params.cp";
export { ctEq, PasswordHash, PasswordHashResult } from "./phc.cp";

/// Maximum password length in bytes.
pub const MAX_PWD_LEN: usize = 0xFFFFFFFF;

/// Minimum salt length in bytes.
pub const MIN_SALT_LEN: usize = 8;

/// Maximum salt length in bytes.
pub const MAX_SALT_LEN: usize = 0xFFFFFFFF;

/// Recommended salt length for password hashing in bytes.
pub const RECOMMENDED_SALT_LEN: usize = 16;

/// Maximum secret key ("pepper") length in bytes.
pub const MAX_SECRET_LEN: usize = 0xFFFFFFFF;

/// Number of generated reference block addresses per address block.
const ADDRESSES_IN_BLOCK: usize = 128;

/// Segment view over Argon2 memory matrix (`slice x lane`) implementing
/// RFC 9106 Section 3.4 bounds and segment-isolation invariants.
pub struct SegmentView {
    /// Backing slice of Argon2 memory blocks.
    pub blocks: []Block,
    /// Number of blocks per lane (`q = m' / p`).
    pub lane_length: usize,
    /// Current vertical slice index (`0..SYNC_POINTS`).
    pub slice_idx: usize,
    /// Current lane index (`0..lanes`).
    pub lane_idx: usize,

    /// Create a view for a single `(slice_idx, lane_idx)` segment.
    pub static fn new(blocks: []Block, lanes: usize, slice_idx: usize, lane_idx: usize): SegmentView {
        return SegmentView {
            blocks: blocks,
            lane_length: blocks.len / lanes,
            slice_idx: slice_idx,
            lane_idx: lane_idx,
        };
    }

    /// Compute the lane index containing block `index`.
    pub fn laneOf(index: usize): usize {
        return index / _.lane_length;
    }

    /// Compute the slice index containing block `index`.
    pub fn sliceOf(index: usize): usize {
        return (index / (_.lane_length / SYNC_POINTS)) % SYNC_POINTS;
    }

    /// Read a block from memory.
    pub fn getBlock(index: usize): Block {
        return _.blocks[index];
    }

    /// Overwrite a block inside this segment.
    pub fn setBlock(*_, index: usize, value: Block) {
        _.blocks[index] = value;
    }

    /// XOR a block inside this segment with `value`.
    pub fn xorBlock(*_, index: usize, value: Block) {
        _.blocks[index].xorAssign(value);
    }
}

/// Result wrapper for `Argon2.newWithSecret`.
pub struct Argon2Result {
    pub ok: bool,
    pub value: Argon2,
    pub err: Argon2Error,

    pub static fn success(v: Argon2): Argon2Result {
        return Argon2Result { ok: true, value: v, err: Argon2Error.SecretTooLong };
    }

    pub static fn failure(e: Argon2Error): Argon2Result {
        return Argon2Result { ok: false, value: Argon2.default(), err: e };
    }
}

/// Argon2 context.
///
/// Primary type of this crate's API containing:
/// - Argon2 `Algorithm` variant (`Argon2d`, `Argon2i`, `Argon2id`)
/// - Argon2 `Version` (`V0x10`, `V0x13`)
/// - Default set of `Params` (`m_cost`, `t_cost`, `p_cost`, `keyid`, `data`, `output_len`)
/// - Optional secret key ("pepper")
pub struct Argon2 {
    /// Algorithm variant.
    pub algorithm: Algorithm,
    /// Algorithm version.
    pub version: Version,
    /// Algorithm parameters.
    pub params: Params,
    /// Optional secret key ("pepper").
    pub secret: ([]const u8)?,

    /// Create a default Argon2 context (`Argon2id`, `V0x13`, `Params.default()`).
    pub static fn default(): Argon2 {
        return Argon2.new(defaultAlgorithm(), defaultVersion(), Params.default());
    }

    /// Create a new Argon2 context without a secret key.
    pub static fn new(algorithm: Algorithm, version: Version, params: Params): Argon2 {
        return Argon2 {
            algorithm: algorithm,
            version: version,
            params: params,
            secret: null,
        };
    }

    /// Create a new Argon2 context with a secret key ("pepper").
    pub static fn newWithSecret(
        secret: []const u8,
        algorithm: Algorithm,
        version: Version,
        params: Params,
    ): Argon2Result {
        if (secret.len > MAX_SECRET_LEN) {
            return Argon2Result.failure(Argon2Error.SecretTooLong);
        }
        return Argon2Result.success(Argon2 {
            algorithm: algorithm,
            version: version,
            params: params,
            secret: secret,
        });
    }

    /// Create an Argon2 context using default algorithm/version and custom `Params`.
    pub static fn fromParams(params: Params): Argon2 {
        return Argon2.new(defaultAlgorithm(), defaultVersion(), params);
    }

    /// Get the configured `Params`.
    pub fn getParams(): Params {
        return _.params;
    }

    /// Validate password and salt length constraints.
    static fn verifyInputs(pwd: []const u8, salt: []const u8): Argon2Error? {
        if (pwd.len > MAX_PWD_LEN) return Argon2Error.PwdTooLong;
        if (salt.len < MIN_SALT_LEN) return Argon2Error.SaltTooShort;
        if (salt.len > MAX_SALT_LEN) return Argon2Error.SaltTooLong;
        return null;
    }

    /// Hash a password and salt into the provided output buffer `out`,
    /// automatically allocating working memory blocks on the heap and zeroizing
    /// them before release.
    pub fn hashPasswordInto(pwd: []const u8, salt: []const u8, out: []u8): Argon2Error? {
        const blocks_len = _.params.blockCount();
        const alloc = std.heap.page_allocator;
        let blocks = unsafe { alloc.alloc(Block, blocks_len) } catch {
            return Argon2Error.OutOfMemory;
        };
        defer {
            let i: usize = 0;
            while (i < blocks.len) {
                blocks[i].zeroize();
                i += 1;
            }
            unsafe { alloc.free(blocks); }
        }

        let i: usize = 0;
        while (i < blocks.len) {
            blocks[i] = Block.new();
            i += 1;
        }
        return _.hashPasswordIntoWithMemory(pwd, salt, out, blocks);
    }

    /// Hash a password and salt into `out` using caller-supplied `memory_blocks`.
    ///
    /// Suitable for zero-heap / stack-allocated execution when `memory_blocks.len >= params.blockCount()`.
    pub fn hashPasswordIntoWithMemory(
        pwd: []const u8,
        salt: []const u8,
        out: []u8,
        memory_blocks: []Block,
    ): Argon2Error? {
        const min_out = _.params.output_len orelse Params.MIN_OUTPUT_LEN;
        const max_out = _.params.output_len orelse Params.MAX_OUTPUT_LEN;
        if (out.len < min_out) return Argon2Error.OutputTooShort;
        if (out.len > max_out) return Argon2Error.OutputTooLong;

        if (err := Argon2.verifyInputs(pwd, salt)) {
            return err;
        }

        const initial_hash = _.initialHash(pwd, salt, out);
        if (err := _.fillBlocks(memory_blocks, initial_hash)) {
            return err;
        }
        return _.finalize(memory_blocks, out);
    }

    /// Fill `memory_blocks` using password and salt without computing a final digest.
    pub fn fillMemory(pwd: []const u8, salt: []const u8, memory_blocks: []Block): Argon2Error? {
        if (err := Argon2.verifyInputs(pwd, salt)) {
            return err;
        }
        const empty_out: [0]u8 = [];
        const initial_hash = _.initialHash(pwd, salt, empty_out[0..0]);
        return _.fillBlocks(memory_blocks, initial_hash);
    }

    /// Hash a password with an explicit raw `salt` and return a `PasswordHash` PHC structure.
    pub fn hashPasswordWithSalt(password: []const u8, salt: []const u8): PasswordHashResult {
        const out_len = _.params.output_len orelse Params.DEFAULT_OUTPUT_LEN;
        if (out_len > PasswordHash.MAX_HASH_LEN) {
            return PasswordHashResult.failure(Argon2Error.OutputTooLong);
        }
        if (out_len < Params.MIN_OUTPUT_LEN) {
            return PasswordHashResult.failure(Argon2Error.OutputTooShort);
        }

        let buf: [64]u8 = [0; 64];
        if (err := _.hashPasswordInto(password, salt, buf[0..out_len])) {
            return PasswordHashResult.failure(err);
        }

        return PasswordHash.fromParts(
            _.algorithm,
            _.version,
            _.params,
            salt,
            buf[0..out_len],
        );
    }

    /// Hash a password with customized algorithm identifier, version number, and parameters.
    pub fn hashPasswordCustomized(
        password: []const u8,
        salt: []const u8,
        alg_id: ([]const u8)?,
        ver_num: u32?,
        params: Params,
    ): PasswordHashResult {
        let alg = defaultAlgorithm();
        if (id := alg_id) {
            if (parsed := algorithmFromStr(id)) {
                alg = parsed;
            } else {
                return PasswordHashResult.failure(Argon2Error.AlgorithmInvalid);
            }
        }

        let ver = defaultVersion();
        if (vn := ver_num) {
            const vr = versionFromU32(vn);
            if (!vr.ok) return PasswordHashResult.failure(vr.err);
            ver = vr.value;
        }

        const custom = Argon2 {
            algorithm: alg,
            version: ver,
            params: params,
            secret: _.secret,
        };
        return custom.hashPasswordWithSalt(password, salt);
    }

    /// Verify `password` against a parsed `PasswordHash` using the algorithm, version,
    /// salt, and parameters encoded inside `parsed_hash` (preserving `self.secret` pepper).
    pub fn verifyPasswordHash(password: []const u8, parsed_hash: PasswordHash): Argon2Error? {
        if (!parsed_hash.has_salt) return Argon2Error.SaltTooShort;
        if (!parsed_hash.has_hash) return Argon2Error.OutputTooShort;

        const ver = parsed_hash.version orelse Version.V0x13;
        const verifier = Argon2 {
            algorithm: parsed_hash.algorithm,
            version: ver,
            params: parsed_hash.params,
            secret: _.secret,
        };

        let computed: [64]u8 = [0; 64];
        const expected = parsed_hash.hashBytes();
        if (expected.len > 64) return Argon2Error.OutputTooLong;

        if (err := verifier.hashPasswordInto(password, parsed_hash.saltBytes(), computed[0..expected.len])) {
            return err;
        }

        if (!ctEq(computed[0..expected.len], expected)) {
            return Argon2Error.PasswordMismatch;
        }
        return null;
    }

    /// Verify `password` against a PHC-formatted hash string (`$argon2id$v=19$...`).
    pub fn verifyPassword(password: []const u8, phc_str: []const u8): Argon2Error? {
        const parsed = PasswordHash.parse(phc_str);
        if (!parsed.ok) return parsed.err;
        return _.verifyPasswordHash(password, parsed.value);
    }

    /// Compute the 64-byte initial hash `H_0` (RFC 9106 Section 3.2).
    fn initialHash(pwd: []const u8, salt: []const u8, out: []const u8): [64]u8 {
        let digest = Blake2b.new512();
        const p_bytes = u32ToLeBytes(_.params.pCost());
        const out_bytes = u32ToLeBytes(out.len as u32);
        const m_bytes = u32ToLeBytes(_.params.mCost());
        const t_bytes = u32ToLeBytes(_.params.tCost());
        const v_bytes = versionToLeBytes(_.version);
        const a_bytes = algorithmToLeBytes(_.algorithm);
        const pwd_len_bytes = u32ToLeBytes(pwd.len as u32);
        const salt_len_bytes = u32ToLeBytes(salt.len as u32);

        digest.update(p_bytes[0..4]);
        digest.update(out_bytes[0..4]);
        digest.update(m_bytes[0..4]);
        digest.update(t_bytes[0..4]);
        digest.update(v_bytes[0..4]);
        digest.update(a_bytes[0..4]);
        digest.update(pwd_len_bytes[0..4]);
        digest.update(pwd);
        digest.update(salt_len_bytes[0..4]);
        digest.update(salt);

        if (sec := _.secret) {
            const sec_len_bytes = u32ToLeBytes(sec.len as u32);
            digest.update(sec_len_bytes[0..4]);
            digest.update(sec);
        } else {
            const zero4: [4]u8 = [0, 0, 0, 0];
            digest.update(zero4[0..4]);
        }

        const ad = _.params.dataBytes();
        const ad_len_bytes = u32ToLeBytes(ad.len as u32);
        digest.update(ad_len_bytes[0..4]);
        digest.update(ad);

        return digest.finalize512();
    }

    /// Update the data-independent address block (`Argon2i` and first half-pass of `Argon2id`).
    static fn updateAddressBlock(address_block: *Block, input_block: *Block, zero_block: Block) {
        input_block.words[6] += 1;
        const first = Block.compress(zero_block, input_block.*);
        address_block.* = Block.compress(zero_block, first);
    }

    /// Fill all Argon2 memory blocks across `t_cost` passes and `SYNC_POINTS` slices.
    fn fillBlocks(memory_blocks: []Block, initial_hash_in: [64]u8): Argon2Error? {
        const block_count = _.params.blockCount();
        if (memory_blocks.len < block_count) {
            return Argon2Error.MemoryTooLittle;
        }
        const mem = memory_blocks[0..block_count];

        const segment_length = _.params.segmentLength();
        const iterations = usize(_.params.tCost());
        const lane_length = _.params.laneLength();
        const lanes = _.params.lanes();

        let initial_hash: [64]u8 = [0; 64];
        let ih_i: usize = 0;
        while (ih_i < 64) {
            initial_hash[ih_i] = initial_hash_in[ih_i];
            ih_i += 1;
        }

        // Initialize the first two blocks in each lane: B[l][0] and B[l][1].
        let l: usize = 0;
        while (l < lanes) {
            let b_idx: usize = 0;
            while (b_idx < 2) {
                const i_le = u32ToLeBytes(b_idx as u32);
                const l_le = u32ToLeBytes(l as u32);
                const inputs: [3][]const u8 = [
                    initial_hash[0..64],
                    i_le[0..4],
                    l_le[0..4],
                ];
                let hash_buf: [1024]u8 = [0; 1024];
                if (err := blake2bLong(inputs[0..3], hash_buf[0..1024])) {
                    return err;
                }
                mem[l * lane_length + b_idx].load(hash_buf[0..1024]);
                b_idx += 1;
            }
            l += 1;
        }

        // Zeroize initial hash after seeding lanes
        let zi: usize = 0;
        while (zi < 64) {
            initial_hash[zi] = 0;
            zi += 1;
        }

        // Run `iterations` passes over slices and lanes
        let pass: usize = 0;
        while (pass < iterations) {
            let slice_idx: usize = 0;
            while (slice_idx < SYNC_POINTS) {
                let lane: usize = 0;
                while (lane < lanes) {
                    let view = SegmentView.new(mem, lanes, slice_idx, lane);
                    const data_independent = (_.algorithm == Algorithm.Argon2i)
                        || (_.algorithm == Algorithm.Argon2id && pass == 0 && slice_idx < SYNC_POINTS / 2);

                    let address_block = Block.new();
                    let input_block = Block.new();
                    const zero_block = Block.new();

                    if (data_independent) {
                        input_block.words[0] = u64(pass);
                        input_block.words[1] = u64(lane);
                        input_block.words[2] = u64(slice_idx);
                        input_block.words[3] = u64(block_count);
                        input_block.words[4] = u64(iterations);
                        input_block.words[5] = u64(algorithmToU32(_.algorithm));
                    }

                    let first_block: usize = 0;
                    if (pass == 0 && slice_idx == 0) {
                        if (data_independent) {
                            Argon2.updateAddressBlock(*address_block, *input_block, zero_block);
                        }
                        first_block = 2;
                    }

                    let cur_index = lane * lane_length + slice_idx * segment_length + first_block;
                    let prev_index: usize = 0;
                    if (slice_idx == 0 && first_block == 0) {
                        prev_index = cur_index + lane_length - 1;
                    } else {
                        prev_index = cur_index - 1;
                    }

                    let blk = first_block;
                    while (blk < segment_length) {
                        let rand: u64 = 0;
                        if (data_independent) {
                            const address_index = blk % ADDRESSES_IN_BLOCK;
                            if (address_index == 0) {
                                Argon2.updateAddressBlock(*address_block, *input_block, zero_block);
                            }
                            rand = address_block.words[address_index];
                        } else {
                            rand = view.getBlock(prev_index).words[0];
                        }

                        // Reference lane
                        let ref_lane: usize = lane;
                        if (!(pass == 0 && slice_idx == 0)) {
                            ref_lane = usize(rand >> 32) % lanes;
                        }

                        // Reference area size W
                        let ref_area_size: usize = 0;
                        if (pass == 0) {
                            if (slice_idx == 0) {
                                ref_area_size = blk - 1;
                            } else if (ref_lane == lane) {
                                ref_area_size = slice_idx * segment_length + blk - 1;
                            } else {
                                const sub: usize = if (blk == 0) 1 else 0;
                                ref_area_size = slice_idx * segment_length - sub;
                            }
                        } else {
                            if (ref_lane == lane) {
                                ref_area_size = lane_length - segment_length + blk - 1;
                            } else {
                                const sub: usize = if (blk == 0) 1 else 0;
                                ref_area_size = lane_length - segment_length - sub;
                            }
                        }

                        // Map J_1 to relative position in 0..ref_area_size-1
                        let mapped = rand & 0xFFFFFFFF;
                        mapped = (mapped * mapped) >> 32;
                        const rel_pos = ref_area_size - 1 - usize((u64(ref_area_size) * mapped) >> 32);

                        // Starting position
                        let start_pos: usize = 0;
                        if (pass != 0 && slice_idx != SYNC_POINTS - 1) {
                            start_pos = (slice_idx + 1) * segment_length;
                        }

                        const lane_index = (start_pos + rel_pos) % lane_length;
                        const ref_index = ref_lane * lane_length + lane_index;

                        const result = Block.compress(view.getBlock(prev_index), view.getBlock(ref_index));
                        if (_.version == Version.V0x10 || pass == 0) {
                            view.setBlock(cur_index, result);
                        } else {
                            view.xorBlock(cur_index, result);
                        }

                        prev_index = cur_index;
                        cur_index += 1;
                        blk += 1;
                    }

                    lane += 1;
                }
                slice_idx += 1;
            }
            pass += 1;
        }

        return null;
    }

    /// Finalize Argon2 by XORing the last block of each lane and applying `H'` (`blake2bLong`).
    fn finalize(memory_blocks: []const Block, out: []u8): Argon2Error? {
        const lane_length = _.params.laneLength();
        let blockhash = memory_blocks[lane_length - 1];

        let l: usize = 1;
        while (l < _.params.lanes()) {
            const last_in_lane = l * lane_length + (lane_length - 1);
            blockhash.xorAssign(memory_blocks[last_in_lane]);
            l += 1;
        }

        let blockhash_bytes: [1024]u8 = [0; 1024];
        blockhash.store(blockhash_bytes[0..1024]);

        const inputs: [1][]const u8 = [blockhash_bytes[0..1024]];
        const err = blake2bLong(inputs[0..1], out);

        blockhash.zeroize();
        let zi: usize = 0;
        while (zi < 1024) {
            blockhash_bytes[zi] = 0;
            zi += 1;
        }
        return err;
    }
}
