// RFC 6979 HMAC-SHA256 DRBG for deterministic secp256k1 ECDSA nonces.

const HmacSha256 = std.crypto.auth.hmac.sha2.HmacSha256;

/// Deterministic Random Bit Generator per NIST SP 800-90A / RFC 6979 using HMAC-SHA256.
pub struct HmacDrbgSha256 {
    pub k: [32]u8,
    pub v: [32]u8,

    /// Initialize DRBG with `entropy` (secret key bytes) and `nonce` (message hash bytes).
    pub static fn new(entropy: []const u8, nonce: []const u8): HmacDrbgSha256 {
        let drbg = HmacDrbgSha256 {
            k: [0x00; 32],
            v: [0x01; 32],
        };
        drbg.update(entropy, nonce, null);
        return drbg;
    }

    /// Initialize DRBG with `entropy`, `nonce`, and optional additional data.
    pub static fn newWithExtra(
        entropy: []const u8,
        nonce: []const u8,
        extra: []const u8,
    ): HmacDrbgSha256 {
        let drbg = HmacDrbgSha256 {
            k: [0x00; 32],
            v: [0x01; 32],
        };
        drbg.update(entropy, nonce, extra);
        return drbg;
    }

    /// Update internal `(K, V)` state with up to 3 input slices.
    pub fn update(*_, d1: ([]const u8)?, d2: ([]const u8)?, d3: ([]const u8)?) {
        let h1 = HmacSha256.init(&_.k);
        h1.update(&_.v);
        let z0: [1]u8 = [0x00];
        h1.update(&z0);
        let has_data: bool = false;
        if (s1 := d1) {
            if (s1.len > 0) {
                h1.update(s1);
                has_data = true;
            }
        }
        if (s2 := d2) {
            if (s2.len > 0) {
                h1.update(s2);
                has_data = true;
            }
        }
        if (s3 := d3) {
            if (s3.len > 0) {
                h1.update(s3);
                has_data = true;
            }
        }
        let next_k: [32]u8 = [0; 32];
        h1.final(&next_k);
        _.k = next_k;

        let hv1 = HmacSha256.init(&_.k);
        hv1.update(&_.v);
        let next_v: [32]u8 = [0; 32];
        hv1.final(&next_v);
        _.v = next_v;

        if (!has_data) {
            return;
        }

        let h2 = HmacSha256.init(&_.k);
        h2.update(&_.v);
        let z1: [1]u8 = [0x01];
        h2.update(&z1);
        if (s1 := d1) {
            if (s1.len > 0) { h2.update(s1); }
        }
        if (s2 := d2) {
            if (s2.len > 0) { h2.update(s2); }
        }
        if (s3 := d3) {
            if (s3.len > 0) { h2.update(s3); }
        }
        h2.final(&next_k);
        _.k = next_k;

        let hv2 = HmacSha256.init(&_.k);
        hv2.update(&_.v);
        hv2.final(&next_v);
        _.v = next_v;
    }

    /// Generate the next 32 deterministic bytes into `out` and reseed state.
    pub fn generate(*_, out: *[32]u8) {
        let hv = HmacSha256.init(&_.k);
        hv.update(&_.v);
        let next_v: [32]u8 = [0; 32];
        hv.final(&next_v);
        _.v = next_v;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            out[i] = _.v[i];
        }
        _.update(null, null, null);
    }

    /// Generate a 32-byte block directly as a value.
    pub fn nextBlock(*_): [32]u8 {
        let out: [32]u8 = [0; 32];
        _.generate(&out);
        return out;
    }

    /// Wipe internal key material from memory.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            _.k[i] = 0;
            _.v[i] = 0;
        }
    }
}
