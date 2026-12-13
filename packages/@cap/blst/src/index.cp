// Source: crates.io/blst@0.3.17 (https://github.com/supranational/blst, Apache-2.0) | Class B Native Rust cdylib
// @cap/blst — Safe RAII CP wrapper over native Rust blst BLS12-381 signature & pairing library

const std = @import("std");
import {
    cp_blst_version,
    cp_blst_keygen,
    cp_blst_sign,
    cp_blst_verify,
    cp_blst_aggregate_sigs,
    cp_blst_fast_aggregate_verify,
} from "./_blst.cp";

pub err BlstError {
    InvalidInput,
    KeyGenFailed,
    SignFailed,
    AggregateFailed,
}

pub struct KeyPair {
    sk: [32]u8,
    pk: [48]u8,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_blst_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "blst";
}

/// Generate a BLS12-381 keypair (32-byte SK, 48-byte compressed PK) from IKM (>= 32 bytes).
pub fn keyGen(ikm: []const u8): KeyPair! {
    if (ikm.len < 32) {
        return BlstError.InvalidInput;
    }
    let kp = std.mem.zeroes(KeyPair);
    let rc: i32 = 0;
    unsafe {
        rc = cp_blst_keygen(ikm.ptr, ikm.len, &kp.sk, &kp.pk);
    }
    if (rc != 0) {
        return BlstError.KeyGenFailed;
    }
    return kp;
}

/// Sign a message with a 32-byte BLS12-381 secret key and domain separation tag (DST).
pub fn sign(sk: [32]u8, msg: []const u8, dst: []const u8): ([96]u8)! {
    let sig = std.mem.zeroes([96]u8);
    let rc: i32 = 0;
    unsafe {
        rc = cp_blst_sign(&sk, msg.ptr, msg.len, dst.ptr, dst.len, &sig);
    }
    if (rc != 0) {
        return BlstError.SignFailed;
    }
    return sig;
}

/// Verify a 96-byte BLS12-381 signature against a 48-byte public key, message, and DST.
pub fn verify(pk: [48]u8, sig: [96]u8, msg: []const u8, dst: []const u8): bool {
    let rc: i32 = 0;
    unsafe {
        rc = cp_blst_verify(&pk, &sig, msg.ptr, msg.len, dst.ptr, dst.len);
    }
    return rc == 0;
}

/// Aggregate contiguous 96-byte BLS12-381 signatures into a single 96-byte aggregate signature.
pub fn aggregateSigs(sigs_flat: []const u8, count: usize): ([96]u8)! {
    if (count == 0 or sigs_flat.len < count * 96) {
        return BlstError.InvalidInput;
    }
    let agg = std.mem.zeroes([96]u8);
    let rc: i32 = 0;
    unsafe {
        rc = cp_blst_aggregate_sigs(sigs_flat.ptr, count, &agg);
    }
    if (rc != 0) {
        return BlstError.AggregateFailed;
    }
    return agg;
}

/// Fast-aggregate-verify a 96-byte aggregate signature against `count` contiguous 48-byte public keys.
pub fn fastAggregateVerify(
    pks_flat: []const u8,
    count: usize,
    agg_sig: [96]u8,
    msg: []const u8,
    dst: []const u8,
): bool {
    if (count == 0 or pks_flat.len < count * 48) {
        return false;
    }
    let rc: i32 = 0;
    unsafe {
        rc = cp_blst_fast_aggregate_verify(
            pks_flat.ptr,
            count,
            &agg_sig,
            msg.ptr,
            msg.len,
            dst.ptr,
            dst.len,
        );
    }
    return rc == 0;
}
