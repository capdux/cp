// Source: crates.io/des@0.9.0 (https://github.com/RustCrypto/block-ciphers, MIT OR Apache-2.0) | Upstream LOC: 832 -> CP LOC: 705 (84.7%)
//
// Pure CP implementation of the Data Encryption Standard (DES) and Triple DES (TDES/3DES) block ciphers.
// 1:1 port of `crates.io/des@0.9.0`.

export { SHIFTS, SBOXES } from "./consts.cp";
export { readBeU64, writeBeU64, ip, fp, genKeys, round } from "./utils.cp";
export { DES_BLOCK_SIZE, DES_KEY_SIZE, Des } from "./des.cp";
export {
    TDES3_KEY_SIZE,
    TDES2_KEY_SIZE,
    TdesEde3,
    TdesEee3,
    TdesEde2,
    TdesEee2,
} from "./tdes.cp";
export { WeakKeyError, WEAK_KEYS, weakKeyTest } from "./weakKey.cp";
