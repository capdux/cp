// packages/scrypt/src/core.cp — Errors, Params, Salsa20/8, BlockMix, and ROMix (RFC 7914)
// Mirrors upstream `src/errors.rs`, `src/params.rs`, `src/block_mix/soft.rs`, and `src/romix.rs`.

// ============================================================================
// 1. Errors (src/errors.rs)
// ============================================================================

/// Unified error enum for scrypt KDF, parameter validation, PHC, and MCF operations.
pub enum ScryptError {
    /// No error.
    None,
    /// Invalid output buffer length (`output.len == 0` or `output.len > (2^32 - 1) * 32`).
    InvalidOutputLen,
    /// Invalid scrypt parameters (`log_n`, `r`, `p`, or `len`).
    InvalidParams,
    /// Memory allocation failure while allocating `B`, `V`, or `T`.
    OutOfMemory,
    /// Caller-supplied scratch buffer is smaller than `params.scratchBytes()`.
    ScratchTooSmall,
    /// Unsupported or mismatched algorithm identifier in PHC/MCF string.
    Algorithm,
    /// Unsupported version field in PHC/MCF string (scrypt does not use versions).
    Version,
    /// Invalid individual parameter value in PHC string.
    ParamInvalid,
    /// Invalid parameter set in PHC/MCF string.
    ParamsInvalid,
    /// Invalid Base64 or structural encoding in PHC/MCF string.
    EncodingInvalid,
    /// Output buffer too small or hash length outside PHC bounds (10..=64).
    OutputSize,
    /// Password verification failed (derived key did not match expected hash).
    PasswordInvalid,
}

/// Human-readable error message matching upstream `Display` implementations.
pub fn scryptErrorMessage(err: ScryptError): string {
    if (err == ScryptError.None) return "ok";
    if (err == ScryptError.InvalidOutputLen) return "invalid output buffer length";
    if (err == ScryptError.InvalidParams) return "invalid scrypt parameters";
    if (err == ScryptError.OutOfMemory) return "out of memory";
    if (err == ScryptError.ScratchTooSmall) return "scratch buffer too small";
    if (err == ScryptError.Algorithm) return "unsupported algorithm identifier";
    if (err == ScryptError.Version) return "unsupported version";
    if (err == ScryptError.ParamInvalid) return "invalid parameter value";
    if (err == ScryptError.ParamsInvalid) return "invalid parameters";
    if (err == ScryptError.EncodingInvalid) return "invalid password hash encoding";
    if (err == ScryptError.OutputSize) return "invalid output size";
    return "password verification failed";
}

// ============================================================================
// 2. Scrypt Parameters (src/params.rs)
// ============================================================================

/// Minimum PHC hash output length in bytes (80 bits).
pub const PHC_OUTPUT_MIN_LEN: usize = 10;

/// Maximum PHC hash output length in bytes (512 bits).
pub const PHC_OUTPUT_MAX_LEN: usize = 64;

/// Recommended log₂ of the Scrypt parameter `N`: CPU/memory cost (OWASP).
pub const RECOMMENDED_LOG_N: u8 = 17;

/// Recommended Scrypt parameter `r`: block size.
pub const RECOMMENDED_R: u32 = 8;

/// Recommended Scrypt parameter `p`: parallelism.
pub const RECOMMENDED_P: u32 = 1;

/// Recommended Scrypt derived key length in bytes.
pub const RECOMMENDED_LEN: usize = 32;

/// The Scrypt parameter values (`log_n`, `r`, `p`, and optional PHC output `len`).
pub struct Params {
    pub log_n: u8 = RECOMMENDED_LOG_N;
    pub r: u32 = RECOMMENDED_R;
    pub p: u32 = RECOMMENDED_P;
    pub len: usize? = null;

    /// Recommended values according to the OWASP Password Storage Cheat Sheet:
    /// `log_n = 17` (`N = 131072`), `r = 8`, `p = 1`.
    pub static fn recommended(): Params {
        return Params {
            log_n: RECOMMENDED_LOG_N,
            r: RECOMMENDED_R,
            p: RECOMMENDED_P,
            len: null,
        };
    }

    /// Create a new validated instance of `Params`.
    ///
    /// Conditions:
    /// - `log_n < 64` (and `N * r * 128` must not overflow `usize`)
    /// - `r > 0` and `p > 0`
    /// - `r * p < 0x4000_0000` (RFC 7914 bound `p <= ((2^32 - 1) * 32) / (128 * r)`)
    ///
    /// Returns `null` if any parameter is invalid.
    pub static fn new(log_n: u8, r: u32, p: u32): Params? {
        if (r == 0 || p == 0 || log_n >= 64) {
            return null;
        }
        const r_u64 = r as u64;
        const p_u64 = p as u64;
        if (r_u64 * p_u64 >= 0x40000000) {
            return null;
        }
        const r128: u64 = r_u64 * 128;
        if (r128 / 128 != r_u64) {
            return null;
        }
        const shift: u6 = @intCast(log_n);
        const n_u64: u64 = @as(u64, 1) << shift;
        if (n_u64 > (0xFFFFFFFFFFFFFFFF / r128)) {
            return null;
        }
        if (p_u64 > (0xFFFFFFFFFFFFFFFF / r128)) {
            return null;
        }
        return Params {
            log_n: log_n,
            r: r,
            p: p,
            len: null,
        };
    }

    /// Create a new validated `Params` with an explicit PHC output length (`10..=64`).
    pub static fn newWithOutputLen(log_n: u8, r: u32, p: u32, out_len: usize): Params? {
        if (out_len < PHC_OUTPUT_MIN_LEN || out_len > PHC_OUTPUT_MAX_LEN) {
            return null;
        }
        if (base := Params.new(log_n, r, p)) {
            let ret = base;
            ret.len = out_len;
            return ret;
        }
        return null;
    }

    /// log₂ of the Scrypt parameter `N`, the CPU/memory cost factor.
    pub fn logN(): u8 {
        return _.log_n;
    }

    /// `N` parameter: `2^log_n`.
    pub fn n(): u64 {
        const shift: u6 = @intCast(_.log_n);
        return @as(u64, 1) << shift;
    }

    /// `r` parameter: block size factor.
    pub fn getR(): u32 {
        return _.r;
    }

    /// `p` parameter: parallelization factor.
    pub fn getP(): u32 {
        return _.p;
    }

    /// Effective PHC output length (defaults to `RECOMMENDED_LEN = 32`).
    pub fn outputLen(): usize {
        return _.len ?? RECOMMENDED_LEN;
    }

    /// Total scratch memory in bytes required by `scryptWithScratch`:
    /// `B (p * r * 128) + V (N * r * 128) + T (r * 128)`.
    pub fn scratchBytes(): usize {
        const r128: usize = (_.r as usize) * 128;
        const n_val: usize = _.n() as usize;
        const pr128: usize = (_.p as usize) * r128;
        const nr128: usize = n_val * r128;
        return pr128 + nr128 + r128;
    }
}

// ============================================================================
// 3. Salsa20/8 Core (RFC 7914 Section 3)
// ============================================================================

fn rotl32(x: u32, n: u5): u32 {
    const shift_right: u5 = @intCast(32 - @as(u32, n));
    return (x << n) | (x >> shift_right);
}

fn readU32Le(b: []const u8, off: usize): u32 {
    return @as(u32, b[off])
        | (@as(u32, b[off + 1]) << 8)
        | (@as(u32, b[off + 2]) << 16)
        | (@as(u32, b[off + 3]) << 24);
}

fn writeU32Le(out: []u8, off: usize, v: u32) {
    out[off] = @truncate(v);
    out[off + 1] = @truncate(v >> 8);
    out[off + 2] = @truncate(v >> 16);
    out[off + 3] = @truncate(v >> 24);
}

/// RFC 7914 Section 3 Salsa20/8 Core function operating in-place on 16 little-endian u32 words.
/// Performs 4 double-rounds (8 rounds total) and adds the original state back with wrapping addition.
pub fn salsa208Core(state: *[16]u32) {
    let x: [16]u32 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        x[i] = state.*[i];
        i += 1;
    }

    let round: usize = 0;
    while (round < 4) {
        // Odd round (columns)
        x[4] ^= rotl32(x[0] +% x[12], 7);
        x[8] ^= rotl32(x[4] +% x[0], 9);
        x[12] ^= rotl32(x[8] +% x[4], 13);
        x[0] ^= rotl32(x[12] +% x[8], 18);

        x[9] ^= rotl32(x[5] +% x[1], 7);
        x[13] ^= rotl32(x[9] +% x[5], 9);
        x[1] ^= rotl32(x[13] +% x[9], 13);
        x[5] ^= rotl32(x[1] +% x[13], 18);

        x[14] ^= rotl32(x[10] +% x[6], 7);
        x[2] ^= rotl32(x[14] +% x[10], 9);
        x[6] ^= rotl32(x[2] +% x[14], 13);
        x[10] ^= rotl32(x[6] +% x[2], 18);

        x[3] ^= rotl32(x[15] +% x[11], 7);
        x[7] ^= rotl32(x[3] +% x[15], 9);
        x[11] ^= rotl32(x[7] +% x[3], 13);
        x[15] ^= rotl32(x[11] +% x[7], 18);

        // Even round (rows)
        x[1] ^= rotl32(x[0] +% x[3], 7);
        x[2] ^= rotl32(x[1] +% x[0], 9);
        x[3] ^= rotl32(x[2] +% x[1], 13);
        x[0] ^= rotl32(x[3] +% x[2], 18);

        x[6] ^= rotl32(x[5] +% x[4], 7);
        x[7] ^= rotl32(x[6] +% x[5], 9);
        x[4] ^= rotl32(x[7] +% x[6], 13);
        x[5] ^= rotl32(x[4] +% x[7], 18);

        x[11] ^= rotl32(x[10] +% x[9], 7);
        x[8] ^= rotl32(x[11] +% x[10], 9);
        x[9] ^= rotl32(x[8] +% x[11], 13);
        x[10] ^= rotl32(x[9] +% x[8], 18);

        x[12] ^= rotl32(x[15] +% x[14], 7);
        x[13] ^= rotl32(x[12] +% x[15], 9);
        x[14] ^= rotl32(x[13] +% x[12], 13);
        x[15] ^= rotl32(x[14] +% x[13], 18);

        round += 1;
    }

    let j: usize = 0;
    while (j < 16) {
        state.*[j] +%= x[j];
        j += 1;
    }
}

// ============================================================================
// 4. BlockMix & ROMix (src/block_mix/soft.rs & src/romix.rs)
// ============================================================================

fn xorSlices(x: []const u8, y: []const u8, out: []u8) {
    let i: usize = 0;
    while (i < out.len) {
        out[i] = x[i] ^ y[i];
        i += 1;
    }
}

/// Execute the RFC 7914 Section 4 `BlockMix` operation.
///
/// - `input`: input block of length `128 * r` (must be a multiple of 128).
/// - `output`: output block of the same length as `input`.
pub fn scryptBlockMix(input: []const u8, output: []u8) {
    let x: [64]u8 = [0; 64];
    const last_off = input.len - 64;
    let k: usize = 0;
    while (k < 64) {
        x[k] = input[last_off + k];
        k += 1;
    }

    let t: [64]u8 = [0; 64];
    let state: [16]u32 = [0; 16];
    const num_chunks = input.len / 64;
    const half_len = input.len / 2;

    let i: usize = 0;
    while (i < num_chunks) {
        const chunk_off = i * 64;
        xorSlices(x[0..64], input[chunk_off..chunk_off + 64], t[0..64]);

        let w: usize = 0;
        while (w < 16) {
            state[w] = readU32Le(t[0..64], w * 4);
            w += 1;
        }

        salsa208Core(&state);

        let w2: usize = 0;
        while (w2 < 16) {
            writeU32Le(x[0..64], w2 * 4, state[w2]);
            w2 += 1;
        }

        const pos: usize = if ((i % 2) == 0) {
            (i / 2) * 64
        } else {
            (i / 2) * 64 + half_len
        };

        let c: usize = 0;
        while (c < 64) {
            output[pos + c] = x[c];
            c += 1;
        }

        i += 1;
    }
}

fn integerify(x: []const u8, n: usize): usize {
    const mask = n - 1;
    const v = readU32Le(x, x.len - 64);
    return (v as usize) & mask;
}

/// Execute the RFC 7914 Section 5 `ROMix` operation in-place.
///
/// - `b`: the `128 * r`-byte block to mix in-place
/// - `v`: temporary memory table of length `N * 128 * r`
/// - `t`: temporary scratch block of length `128 * r`
/// - `n`: cost factor `N = 2^log_n`
pub fn scryptRoMix(b: []u8, v: []u8, t: []u8, n: usize) {
    const block_len = b.len;

    // Step 1: Fill V[0..N] with sequential BlockMix states
    let i: usize = 0;
    while (i < n) {
        const v_off = i * block_len;
        let k: usize = 0;
        while (k < block_len) {
            v[v_off + k] = b[k];
            k += 1;
        }
        scryptBlockMix(v[v_off..v_off + block_len], b);
        i += 1;
    }

    // Step 2: Randomly index V using Integerify(X) mod N
    let step: usize = 0;
    while (step < n) {
        const j = integerify(b, n);
        const v_off = j * block_len;
        xorSlices(b, v[v_off..v_off + block_len], t);
        scryptBlockMix(t, b);
        step += 1;
    }
}
