// Source: crates.io/hmac-sha256@1.1.15 (https://github.com/jedisct1/rust-hmac-sha256, ISC) | Upstream LOC: 921 -> CP LOC: 796 (86.4%)
// Lightweight SHA-256, HMAC-SHA256, and HKDF-SHA256 library backed by CP's native `cap:crypto`.
//
// Exports:
// - `Hash`         : Streaming & one-shot SHA-256 with constant-time verification
// - `HMAC`         : Streaming & one-shot HMAC-SHA256 (RFC 2104 / RFC 4231)
// - `HKDF`         : RFC 5869 HKDF-SHA256 Extract & Expand key derivation
// - `WrappedHash`  : Digest-trait compatible wrapper (reset, chainUpdate, finalizeIntoReset)
// - `HkdfError`    : Checked HKDF error type
// - `verify`, `encodeHex`, `decodeHex`, `verifyHex` : Constant-time & hex utilities

export {
    SHA256_BLOCK_SIZE,
    SHA256_DIGEST_SIZE,
    SHA256_HEX_SIZE,
    Hash,
} from "./hash.cp";

export {
    HMAC,
} from "./hmac.cp";

export {
    HKDF_MAX_OUTPUT_LEN,
    HkdfError,
    HKDF,
} from "./hkdf.cp";

export {
    verify,
    encodeHex,
    decodeHex,
    verifyHex,
    WrappedHash,
} from "./digest.cp";

export {
    SHA256_IV,
    SHA256_K,
    loadBe,
    storeBe,
    BlockState,
} from "./state.cp";
