// Source: crates.io/byte-tools@0.3.1 (https://github.com/RustCrypto/utils, MIT OR Apache-2.0) | Upstream LOC: 29 -> CP LOC: 28 (96.6%)

/// Copy bytes from `src` to `dst`. Panics if `dst.len < src.len`.
pub fn copy(src: []const u8, dst: []u8) {
    if (dst.len < src.len) {
        @panic("byte-tools: dst.len must be >= src.len");
    }
    @memcpy(dst[0..src.len], src);
}

/// Zero all bytes in `dst`.
pub fn zero(dst: []u8) {
    @memset(dst, 0);
}

/// Sets all bytes in `dst` equal to `value`.
pub fn set(dst: []u8, value: u8) {
    @memset(dst, value);
}

/// Checked variant of `copy` returning `false` if `dst.len < src.len`.
pub fn copyChecked(src: []const u8, dst: []u8): bool {
    if (dst.len < src.len) {
        return false;
    }
    @memcpy(dst[0..src.len], src);
    return true;
}
