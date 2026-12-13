// @cap/blst — Low-level C-ABI declarations for Rust-compiled libcp_blst.so
// License: Apache-2.0 (Upstream: supranational/blst)

pub @c {
    fn cp_blst_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_blst_keygen(
        ikm_ptr: [*]const u8!,
        ikm_len: usize,
        out_sk_ptr: [*]u8!,
        out_pk_ptr: [*]u8!
    ): i32;

    fn cp_blst_sign(
        sk_ptr: [*]const u8!,
        msg_ptr: [*]const u8!,
        msg_len: usize,
        dst_ptr: [*]const u8!,
        dst_len: usize,
        out_sig_ptr: [*]u8!
    ): i32;

    fn cp_blst_verify(
        pk_ptr: [*]const u8!,
        sig_ptr: [*]const u8!,
        msg_ptr: [*]const u8!,
        msg_len: usize,
        dst_ptr: [*]const u8!,
        dst_len: usize
    ): i32;

    fn cp_blst_aggregate_sigs(
        sigs_ptr: [*]const u8!,
        count: usize,
        out_agg_sig_ptr: [*]u8!
    ): i32;

    fn cp_blst_fast_aggregate_verify(
        pks_ptr: [*]const u8!,
        count: usize,
        agg_sig_ptr: [*]const u8!,
        msg_ptr: [*]const u8!,
        msg_len: usize,
        dst_ptr: [*]const u8!,
        dst_len: usize
    ): i32;

    fn cp_blst_free(ptr: ([*]u8)?, len: usize);
}
