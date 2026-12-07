// Source: crates.io/byte-tools@0.3.1 (https://github.com/RustCrypto/utils, MIT OR Apache-2.0) | Upstream LOC: 29 -> CP LOC: 47 (162%)

/// Bytes related utility functions.
///
/// Direct 1:1 port of RustCrypto's `byte-tools` crate (`no_std` byte slice operations).

/// Copy bytes from `src` to `dst`.
///
/// Panics if `dst.len < src.len`.
pub fn copy(src: []const u8, dst: []u8) {
    if (dst.len < src.len) {
        @panic("byte-tools: dst.len must be >= src.len");
    }
    let i: usize = 0;
    while (i < src.len) {
        dst[i] = src[i];
        i += 1;
    }
}

/// Zero all bytes in `dst`.
pub fn zero(dst: []u8) {
    let i: usize = 0;
    while (i < dst.len) {
        dst[i] = 0;
        i += 1;
    }
}

/// Sets all bytes in `dst` equal to `value`.
pub fn set(dst: []u8, value: u8) {
    let i: usize = 0;
    while (i < dst.len) {
        dst[i] = value;
        i += 1;
    }
}

/// Checked variant of `copy` that returns `false` if `dst.len < src.len` instead of panicking.
pub fn copyChecked(src: []const u8, dst: []u8): bool {
    if (dst.len < src.len) {
        return false;
    }
    copy(src, dst);
    return true;
}
