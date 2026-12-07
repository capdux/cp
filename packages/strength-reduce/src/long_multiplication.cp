// Multi-precision long multiplication helpers for 256-bit x 128-bit strength reduction.
// Ported 1:1 from Rust `strength_reduce` 0.2.4 (`src/long_multiplication.rs`).

/// Multiply the 256-bit number `(a_hi, a_lo)` by the 128-bit number `b` and return the
/// uppermost 128 bits of the 384-bit product.
///
/// Adapted from `num-bigint`'s long multiplication algorithm using fixed-size arrays.
pub fn multiply256By128Upperbits(a_hi: u128, a_lo: u128, b: u128): u128 {
    // Break `a` and `b` into little-endian 64-bit chunks
    const a_chunks: [4]u64 = [
        @as(u64, @truncate(a_lo)),
        @as(u64, @truncate(a_lo >> 64)),
        @as(u64, @truncate(a_hi)),
        @as(u64, @truncate(a_hi >> 64)),
    ];
    const b_chunks: [2]u64 = [
        @as(u64, @truncate(b)),
        @as(u64, @truncate(b >> 64)),
    ];

    // Multiply `b` by `a`, one 64-bit chunk of `b` at a time
    let product: [6]u64 = [0, 0, 0, 0, 0, 0];
    let b_index: usize = 0;
    while (b_index < 2) {
        multiply256By64Helper(product[b_index..], &a_chunks, b_chunks[b_index]);
        b_index += 1;
    }

    // The last 2 elements of the array hold the upper 128 bits of the product
    return (@as(u128, product[5]) << 64) | @as(u128, product[4]);
}

/// Multiply a 4-limb (256-bit) little-endian slice `a` by 64-bit digit `b`, accumulating into `product`.
fn multiply256By64Helper(product: []u64, a: *const [4]u64, b: u64) {
    if (b == 0) {
        return;
    }

    let carry: u128 = 0;
    let i: usize = 0;
    // Multiply each digit in `a` by `b`, adding them into `product` with carry propagation.
    while (i < 4) {
        carry += @as(u128, product[i]);
        carry += @as(u128, a.*[i]) * @as(u128, b);
        product[i] = @as(u64, @truncate(carry));
        carry >>= 64;
        i += 1;
    }

    // Finish carrying through the remaining limbs of `product`.
    while (carry != 0) {
        if (i >= product.len) {
            @panic("carry overflow during multiplication!");
        }
        carry += @as(u128, product[i]);
        product[i] = @as(u64, @truncate(carry));
        carry >>= 64;
        i += 1;
    }
}

/// Compute `product += a * b` for little-endian 64-bit limb slice `a` and scalar `b`.
pub fn longMultiply(a: []const u64, b: u64, product: []u64) {
    if (b == 0) {
        return;
    }

    let carry: u128 = 0;
    let i: usize = 0;
    // Multiply each digit in `a` by `b`, accumulating into `product`.
    while (i < a.len) {
        carry += @as(u128, product[i]);
        carry += @as(u128, a[i]) * @as(u128, b);
        product[i] = @as(u64, @truncate(carry));
        carry >>= 64;
        i += 1;
    }

    // Propagate any remaining carry through the upper limbs of `product`.
    while (carry != 0) {
        if (i >= product.len) {
            @panic("carry overflow during multiplication!");
        }
        carry += @as(u128, product[i]);
        product[i] = @as(u64, @truncate(carry));
        carry >>= 64;
        i += 1;
    }
}
