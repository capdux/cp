// Source: crates.io/scrypt@0.12.0 (https://github.com/RustCrypto/password-hashes, MIT OR Apache-2.0) | Upstream LOC: 1110 -> CP LOC: 1290 (116.2%)
//
// Scrypt password-based key derivation function (RFC 7914) and password hash
// string codecs (PHC `$scrypt$` and Modular Crypt Format `$7$`).
//
// Submodules:
// - `pbkdf2.cp`: Pure-CP SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256, constant-time compare
// - `core.cp`:   `ScryptError`, `Params`, `salsa208Core`, `scryptBlockMix`, `scryptRoMix`
// - `phc.cp`:    PHC `$scrypt$ln=...,r=...,p=...$<salt>$<hash>` parser & formatter
// - `mcf.cp`:    MCF `$7$<params+salt>$<hash>` parser & crypt-Base64 codec

import {
    ScryptError,
    scryptErrorMessage,
    Params,
    PHC_OUTPUT_MIN_LEN,
    PHC_OUTPUT_MAX_LEN,
    RECOMMENDED_LOG_N,
    RECOMMENDED_R,
    RECOMMENDED_P,
    RECOMMENDED_LEN,
    salsa208Core,
    scryptBlockMix,
    scryptRoMix,
} from "./core.cp";
import { Sha256, HmacSha256, sha256, hmacSha256, pbkdf2HmacSha256, ctEqual } from "./pbkdf2.cp";
import { PHC_ALG_ID, PhcPasswordHash, encodeB64NoPad, decodeB64NoPad } from "./phc.cp";
import {
    MCF_ID,
    MCF_ENCODED_U32_LEN,
    MCF_PARAMS_LEN,
    ITOA64,
    encode64U32,
    decode64U32,
    encodeMcfParams,
    encodeCryptB64,
    decodeCryptB64,
    McfParamsAndSalt,
    decodeMcfParamsAndSalt,
    McfPasswordHash,
} from "./mcf.cp";

export {
    ScryptError,
    scryptErrorMessage,
    Params,
    PHC_OUTPUT_MIN_LEN,
    PHC_OUTPUT_MAX_LEN,
    RECOMMENDED_LOG_N,
    RECOMMENDED_R,
    RECOMMENDED_P,
    RECOMMENDED_LEN,
    salsa208Core,
    scryptBlockMix,
    scryptRoMix,
    Sha256,
    HmacSha256,
    sha256,
    hmacSha256,
    pbkdf2HmacSha256,
    ctEqual,
    PHC_ALG_ID,
    PhcPasswordHash,
    encodeB64NoPad,
    decodeB64NoPad,
    MCF_ID,
    MCF_ENCODED_U32_LEN,
    MCF_PARAMS_LEN,
    ITOA64,
    encode64U32,
    decode64U32,
    encodeMcfParams,
    encodeCryptB64,
    decodeCryptB64,
    McfParamsAndSalt,
    decodeMcfParamsAndSalt,
    McfPasswordHash,
};

/// Execute the RFC 7914 scrypt key derivation function using a caller-provided
/// scratch buffer of at least `params.scratchBytes()` bytes (zero heap allocation).
pub fn scryptWithScratch(
    password: []const u8,
    salt: []const u8,
    params: Params,
    output: []u8,
    scratch: []u8,
): ScryptError {
    if (output.len == 0 || (output.len / 32) > 0xFFFFFFFF) {
        return ScryptError.InvalidOutputLen;
    }

    const n: usize = params.n() as usize;
    const r128: usize = (params.r as usize) * 128;
    const pr128: usize = (params.p as usize) * r128;
    const nr128: usize = n * r128;
    const needed = pr128 + nr128 + r128;
    if (scratch.len < needed) {
        return ScryptError.ScratchTooSmall;
    }

    const b = scratch[0..pr128];
    const v = scratch[pr128..pr128 + nr128];
    const t = scratch[pr128 + nr128..needed];

    // Step 1: B = PBKDF2-HMAC-SHA256(P, S, 1, p * 128 * r)
    pbkdf2HmacSha256(password, salt, 1, b);

    // Step 2: For i = 0..p-1: B_i = ROMix(B_i, N)
    let i: usize = 0;
    while (i < (params.p as usize)) {
        const off = i * r128;
        scryptRoMix(b[off..off + r128], v, t, n);
        i += 1;
    }

    // Step 3: DK = PBKDF2-HMAC-SHA256(P, B, 1, dkLen)
    pbkdf2HmacSha256(password, b, 1, output);
    return ScryptError.None;
}

/// Execute the RFC 7914 scrypt key derivation function using a custom allocator.
pub fn scryptWithAllocator(
    allocator: std.mem.Allocator,
    password: []const u8,
    salt: []const u8,
    params: Params,
    output: []u8,
): ScryptError {
    if (output.len == 0 || (output.len / 32) > 0xFFFFFFFF) {
        return ScryptError.InvalidOutputLen;
    }
    const needed = params.scratchBytes();
    const scratch = unsafe { allocator.alloc(u8, needed) } catch return ScryptError.OutOfMemory;
    defer { unsafe { allocator.free(scratch); } }
    return scryptWithScratch(password, salt, params, output, scratch);
}

/// The scrypt key derivation function (matches Rust `scrypt::scrypt`).
///
/// Allocates working memory (`B`, `V`, `T`) via `std.heap.page_allocator` and
/// releases it deterministically via `defer`.
pub fn scrypt(
    password: []const u8,
    salt: []const u8,
    params: Params,
    output: []u8,
): ScryptError {
    return scryptWithAllocator(std.heap.page_allocator, password, salt, params, output);
}

/// Result of password hashing into a caller-supplied string buffer.
pub struct HashStringResult {
    pub text: string = "";
    pub err: ScryptError = ScryptError.None;

    pub fn isOk(): bool {
        return _.err == ScryptError.None;
    }
}

/// High-level `Scrypt` password hasher & verifier supporting both PHC (`$scrypt$`)
/// and Modular Crypt Format (`$7$`), mirroring upstream `scrypt::Scrypt`.
pub struct Scrypt {
    pub params: Params = Params.recommended();

    /// Initialize `Scrypt` with `Params.recommended()`.
    pub static fn new(): Scrypt {
        return Scrypt { params: Params.recommended() };
    }

    /// Initialize `Scrypt` with custom `Params`.
    pub static fn newWithParams(params: Params): Scrypt {
        return Scrypt { params: params };
    }

    /// Derive a raw key into `out` using this instance's parameters (`Kdf::derive_key`).
    pub fn deriveKey(password: []const u8, salt: []const u8, out: []u8): ScryptError {
        return scrypt(password, salt, _.params, out);
    }

    /// Hash `password` with raw `salt` into a PHC string (`$scrypt$...`) written to `out`.
    pub fn hashPasswordPhc(password: []const u8, salt: []const u8, out: []u8): HashStringResult {
        if (salt.len > 64) {
            return HashStringResult { text: "", err: ScryptError.EncodingInvalid };
        }
        const dk_len = _.params.outputLen();
        if (dk_len < PHC_OUTPUT_MIN_LEN || dk_len > PHC_OUTPUT_MAX_LEN) {
            return HashStringResult { text: "", err: ScryptError.OutputSize };
        }

        let phc = PhcPasswordHash {};
        phc.params = _.params;
        phc.salt_len = salt.len;
        let i: usize = 0;
        while (i < salt.len) {
            phc.salt_buf[i] = salt[i];
            i += 1;
        }
        phc.hash_len = dk_len;

        const err = scrypt(password, salt, _.params, phc.hash_buf[0..dk_len]);
        if (err != ScryptError.None) {
            return HashStringResult { text: "", err: err };
        }

        if (formatted := phc.format(out)) {
            return HashStringResult { text: formatted, err: ScryptError.None };
        }
        return HashStringResult { text: "", err: ScryptError.OutputSize };
    }

    /// Verify `password` against a PHC string (`$scrypt$...`) in constant time.
    pub fn verifyPasswordPhc(password: []const u8, phc_str: string): ScryptError {
        const parsed = PhcPasswordHash.parse(phc_str);
        if (!parsed.isOk()) {
            return parsed.err;
        }
        let actual: [64]u8 = [0; 64];
        const dk_len = parsed.hash_len;
        const err = scrypt(password, parsed.saltBytes(), parsed.params, actual[0..dk_len]);
        if (err != ScryptError.None) {
            return err;
        }
        if (!parsed.verifyDigest(actual[0..dk_len])) {
            return ScryptError.PasswordInvalid;
        }
        return ScryptError.None;
    }

    /// Hash `password` with raw `salt` into an MCF string (`$7$...`) written to `out`.
    pub fn hashPasswordMcf(password: []const u8, salt: []const u8, out: []u8): HashStringResult {
        // "$7$" + 11-byte params + crypt-b64(salt) + "$" + crypt-b64(32-byte hash)
        if (out.len < 64) {
            return HashStringResult { text: "", err: ScryptError.OutputSize };
        }
        out[0] = '$';
        out[1] = '7';
        out[2] = '$';
        let pos: usize = 3;

        const _p_enc_opt = encodeMcfParams(_.params, out[pos..]);
        if (_p_enc_opt == null) {
            return HashStringResult { text: "", err: ScryptError.EncodingInvalid };
        }
        const p_enc = _p_enc_opt.?;
        pos += p_enc.len;

        const salt_start = pos;
        const _salt_enc_opt = encodeCryptB64(salt, out[pos..]);
        if (_salt_enc_opt == null) {
            return HashStringResult { text: "", err: ScryptError.OutputSize };
        }
        const salt_enc = _salt_enc_opt.?;
        pos += salt_enc.len;

        // Per MCF spec & upstream mcf.rs, scrypt hashes using the Base64-encoded salt bytes
        const salt_for_kdf = out[salt_start..pos];
        let dk: [32]u8 = [0; 32];
        const err = scrypt(password, salt_for_kdf, _.params, dk[0..32]);
        if (err != ScryptError.None) {
            return HashStringResult { text: "", err: err };
        }

        if (pos >= out.len) {
            return HashStringResult { text: "", err: ScryptError.OutputSize };
        }
        out[pos] = '$';
        pos += 1;

        const _hash_enc_opt = encodeCryptB64(dk[0..32], out[pos..]);
        if (_hash_enc_opt == null) {
            return HashStringResult { text: "", err: ScryptError.OutputSize };
        }
        const hash_enc = _hash_enc_opt.?;
        pos += hash_enc.len;

        return HashStringResult { text: out[0..pos], err: ScryptError.None };
    }

    /// Verify `password` against an MCF string (`$7$...`) in constant time.
    pub fn verifyPasswordMcf(password: []const u8, mcf_str: string): ScryptError {
        const parsed = McfPasswordHash.parse(mcf_str);
        if (!parsed.isOk()) {
            return parsed.err;
        }
        let actual: [64]u8 = [0; 64];
        const dk_len = parsed.hash_len;
        const err = scrypt(password, parsed.salt_field, parsed.params, actual[0..dk_len]);
        if (err != ScryptError.None) {
            return err;
        }
        if (!ctEqual(actual[0..dk_len], parsed.hashBytes())) {
            return ScryptError.PasswordInvalid;
        }
        return ScryptError.None;
    }
}
