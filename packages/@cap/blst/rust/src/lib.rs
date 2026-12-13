use std::ptr;
use std::slice;

use blst::min_pk::{AggregateSignature, PublicKey, SecretKey, Signature};
use blst::BLST_ERROR;

#[no_mangle]
pub unsafe extern "C" fn cp_blst_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_blst_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "blst-0.3.17";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Generate a BLS12-381 keypair (min_pk: 32-byte SK, 48-byte compressed PK) from IKM (>= 32 bytes).
/// Returns 0 on success.
#[no_mangle]
pub unsafe extern "C" fn cp_blst_keygen(
    ikm_ptr: *const u8,
    ikm_len: usize,
    out_sk_ptr: *mut u8,
    out_pk_ptr: *mut u8,
) -> i32 {
    if ikm_ptr.is_null() || ikm_len < 32 || out_sk_ptr.is_null() || out_pk_ptr.is_null() {
        return 1;
    }
    let ikm = slice::from_raw_parts(ikm_ptr, ikm_len);
    let sk = match SecretKey::key_gen(ikm, &[]) {
        Ok(k) => k,
        Err(_) => return 2,
    };
    let pk = sk.sk_to_pk();
    let sk_bytes = sk.to_bytes();
    let pk_bytes = pk.to_bytes();
    ptr::copy_nonoverlapping(sk_bytes.as_ptr(), out_sk_ptr, 32);
    ptr::copy_nonoverlapping(pk_bytes.as_ptr(), out_pk_ptr, 48);
    0
}

/// Sign a message with a 32-byte BLS12-381 secret key and domain separation tag (DST).
/// Writes 96-byte compressed signature to `out_sig_ptr`. Returns 0 on success.
#[no_mangle]
pub unsafe extern "C" fn cp_blst_sign(
    sk_ptr: *const u8,
    msg_ptr: *const u8,
    msg_len: usize,
    dst_ptr: *const u8,
    dst_len: usize,
    out_sig_ptr: *mut u8,
) -> i32 {
    if sk_ptr.is_null() || out_sig_ptr.is_null() {
        return 1;
    }
    let sk_bytes = slice::from_raw_parts(sk_ptr, 32);
    let sk = match SecretKey::from_bytes(sk_bytes) {
        Ok(k) => k,
        Err(_) => return 2,
    };
    let msg = if msg_len == 0 || msg_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(msg_ptr, msg_len)
    };
    let dst = if dst_len == 0 || dst_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(dst_ptr, dst_len)
    };
    let sig = sk.sign(msg, dst, &[]);
    let sig_bytes = sig.to_bytes();
    ptr::copy_nonoverlapping(sig_bytes.as_ptr(), out_sig_ptr, 96);
    0
}

/// Verify a 96-byte BLS12-381 signature against a 48-byte public key, message, and DST.
/// Returns 0 if valid, non-zero otherwise.
#[no_mangle]
pub unsafe extern "C" fn cp_blst_verify(
    pk_ptr: *const u8,
    sig_ptr: *const u8,
    msg_ptr: *const u8,
    msg_len: usize,
    dst_ptr: *const u8,
    dst_len: usize,
) -> i32 {
    if pk_ptr.is_null() || sig_ptr.is_null() {
        return 1;
    }
    let pk = match PublicKey::from_bytes(slice::from_raw_parts(pk_ptr, 48)) {
        Ok(p) => p,
        Err(_) => return 2,
    };
    let sig = match Signature::from_bytes(slice::from_raw_parts(sig_ptr, 96)) {
        Ok(s) => s,
        Err(_) => return 3,
    };
    let msg = if msg_len == 0 || msg_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(msg_ptr, msg_len)
    };
    let dst = if dst_len == 0 || dst_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(dst_ptr, dst_len)
    };
    if sig.verify(true, msg, dst, &[], &pk, true) == BLST_ERROR::BLST_SUCCESS {
        0
    } else {
        4
    }
}

/// Aggregate `count` contiguous 96-byte BLS12-381 signatures into a single 96-byte aggregate signature.
/// Returns 0 on success.
#[no_mangle]
pub unsafe extern "C" fn cp_blst_aggregate_sigs(
    sigs_ptr: *const u8,
    count: usize,
    out_agg_sig_ptr: *mut u8,
) -> i32 {
    if sigs_ptr.is_null() || count == 0 || out_agg_sig_ptr.is_null() {
        return 1;
    }
    let raw = slice::from_raw_parts(sigs_ptr, count * 96);
    let mut parsed = Vec::with_capacity(count);
    for i in 0..count {
        match Signature::from_bytes(&raw[i * 96..(i + 1) * 96]) {
            Ok(s) => parsed.push(s),
            Err(_) => return 2,
        }
    }
    let refs: Vec<&Signature> = parsed.iter().collect();
    let agg = match AggregateSignature::aggregate(&refs, true) {
        Ok(a) => a,
        Err(_) => return 3,
    };
    let out_bytes = agg.to_signature().to_bytes();
    ptr::copy_nonoverlapping(out_bytes.as_ptr(), out_agg_sig_ptr, 96);
    0
}

/// Fast-aggregate-verify a 96-byte aggregate signature against `count` contiguous 48-byte public keys.
/// Returns 0 if valid, non-zero otherwise.
#[no_mangle]
pub unsafe extern "C" fn cp_blst_fast_aggregate_verify(
    pks_ptr: *const u8,
    count: usize,
    agg_sig_ptr: *const u8,
    msg_ptr: *const u8,
    msg_len: usize,
    dst_ptr: *const u8,
    dst_len: usize,
) -> i32 {
    if pks_ptr.is_null() || count == 0 || agg_sig_ptr.is_null() {
        return 1;
    }
    let raw_pks = slice::from_raw_parts(pks_ptr, count * 48);
    let mut parsed_pks = Vec::with_capacity(count);
    for i in 0..count {
        match PublicKey::from_bytes(&raw_pks[i * 48..(i + 1) * 48]) {
            Ok(p) => parsed_pks.push(p),
            Err(_) => return 2,
        }
    }
    let sig = match Signature::from_bytes(slice::from_raw_parts(agg_sig_ptr, 96)) {
        Ok(s) => s,
        Err(_) => return 3,
    };
    let msg = if msg_len == 0 || msg_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(msg_ptr, msg_len)
    };
    let dst = if dst_len == 0 || dst_ptr.is_null() {
        &[]
    } else {
        slice::from_raw_parts(dst_ptr, dst_len)
    };
    let pk_refs: Vec<&PublicKey> = parsed_pks.iter().collect();
    if sig.fast_aggregate_verify(true, msg, dst, &pk_refs) == BLST_ERROR::BLST_SUCCESS {
        0
    } else {
        4
    }
}
