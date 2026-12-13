// Type definitions for CP

import { cp_blst_version, cp_blst_keygen, cp_blst_sign, cp_blst_verify, cp_blst_aggregate_sigs, cp_blst_fast_aggregate_verify } from "./_blst.cp";
export error BlstError { InvalidInput, KeyGenFailed, SignFailed, AggregateFailed }

export class KeyPair {
    sk: [32]u8,
    pk: [48]u8,
}

export fn version(): &[]u8;
export fn keyGen(ikm: &[]u8): !KeyPair;
export fn sign(sk: [32]u8, msg: &[]u8, dst: &[]u8): ![96]u8;
export fn verify(pk: [48]u8, sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;
export fn aggregateSigs(sigs_flat: &[]u8, count: usize): ![96]u8;
export fn fastAggregateVerify(pks_flat: &[]u8, count: usize, agg_sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;
