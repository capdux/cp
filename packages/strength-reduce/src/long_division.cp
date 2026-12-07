// Multi-precision long division helpers for computing 128-bit and 256-bit reciprocals.
// Ported 1:1 from Rust `strength_reduce` 0.2.4 (`src/long_division.rs`).
import { longMultiply } from "./long_multiplication.cp";

const U32_MAX_U64: u64 = 0xFFFFFFFF;
const U64_MAX_U64: u64 = 0xFFFFFFFFFFFFFFFF;
const U64_MAX_U128: u128 = 0xFFFFFFFFFFFFFFFF;

/// Pair of 128-bit limbs `(hi, lo)` representing a 256-bit quotient.
pub struct U256Pair {
    pub hi: u128,
    pub lo: u128,
}

/// Internal strength-reduced `u64` divisor used by `longDivision` and `divide256MaxBy128`.
struct InternalReducedU64 {
    pub multiplier: u128,
    pub divisor: u64,

    pub static fn init(divisor: u64): InternalReducedU64 {
        if (divisor == 0) {
            @panic("divisor must be greater than 0");
        }
        if ((divisor & (divisor - 1)) == 0) {
            return InternalReducedU64 { multiplier: 0, divisor: divisor };
        }
        const q = divide128MaxBy64(divisor);
        return InternalReducedU64 { multiplier: q + 1, divisor: divisor };
    }

    pub fn div(numerator: u64): u64 {
        if (_.multiplier == 0) {
            return numerator >> @as(u6, @intCast(@ctz(_.divisor)));
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi = num128 * (_.multiplier >> 64);
        const multiplied_lo = (num128 * @as(u128, @as(u64, @truncate(_.multiplier)))) >> 64;
        return @as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64));
    }

    pub fn divRem(numerator: u64): [2]u64 {
        if (_.multiplier == 0) {
            const q = numerator >> @as(u6, @intCast(@ctz(_.divisor)));
            const r = numerator & (_.divisor - 1);
            return [q, r];
        }
        const num128: u128 = @as(u128, numerator);
        const multiplied_hi = num128 * (_.multiplier >> 64);
        const multiplied_lo = (num128 * @as(u128, @as(u64, @truncate(_.multiplier)))) >> 64;
        const q = @as(u64, @truncate((multiplied_hi + multiplied_lo) >> 64));
        const r = numerator - q * _.divisor;
        return [q, r];
    }
}

/// Divides a 128-bit number by a 64-bit divisor, returning the quotient as a 64-bit number.
/// Assumes that the divisor and numerator have both already been bit-shifted so that
/// `@clz(divisor) == 0`.
fn divide128By64Preshifted(numerator_hi: u64, numerator_lo_in: u64, divisor: u64): u64 {
    const numerator_mid: u128 = @as(u128, numerator_lo_in >> 32);
    const numerator_lo: u128 = @as(u128, @as(u32, @truncate(numerator_lo_in)));
    const divisor_full_128: u128 = @as(u128, divisor);
    const divisor_hi: u64 = divisor >> 32;

    // Shift both numerator and divisor right by 32 to approximate quotient_hi with a 64/32 division.
    const full_upper_numerator: u128 = (@as(u128, numerator_hi) << 32) | numerator_mid;
    const raw_q_hi = numerator_hi / divisor_hi;
    let quotient_hi: u64 = if (raw_q_hi < U32_MAX_U64) raw_q_hi else U32_MAX_U64;
    let product_hi: u128 = @as(u128, quotient_hi) * divisor_full_128;

    // Decrement quotient_hi until quotient_hi * divisor <= full_upper_numerator.
    while (product_hi > full_upper_numerator) {
        quotient_hi -= 1;
        product_hi -= divisor_full_128;
    }
    const remainder_hi = full_upper_numerator - product_hi;

    // Repeat the process using the lower half of the numerator.
    const full_lower_numerator: u128 = (remainder_hi << 32) | numerator_lo;
    const raw_q_lo = @as(u64, @truncate(remainder_hi)) / divisor_hi;
    let quotient_lo: u64 = if (raw_q_lo < U32_MAX_U64) raw_q_lo else U32_MAX_U64;
    let product_lo: u128 = @as(u128, quotient_lo) * divisor_full_128;

    while (product_lo > full_lower_numerator) {
        quotient_lo -= 1;
        product_lo -= divisor_full_128;
    }

    return (quotient_hi << 32) | quotient_lo;
}

/// Divides a 128-bit number by a 64-bit divisor using a strength-reduced upper 32-bit divisor.
/// Assumes both divisor and numerator have been pre-shifted to maximize bits in `divisor_hi`.
fn divide128By64PreshiftedReduced(
    numerator_hi: u64,
    numerator_lo_in: u64,
    divisor_hi: InternalReducedU64,
    divisor_full: u64,
): u64 {
    const numerator_mid: u128 = @as(u128, numerator_lo_in >> 32);
    const numerator_lo: u128 = @as(u128, @as(u32, @truncate(numerator_lo_in)));
    const divisor_full_128: u128 = @as(u128, divisor_full);

    const full_upper_numerator: u128 = (@as(u128, numerator_hi) << 32) | numerator_mid;
    const raw_q_hi = divisor_hi.div(numerator_hi);
    let quotient_hi: u64 = if (raw_q_hi < U32_MAX_U64) raw_q_hi else U32_MAX_U64;
    let product_hi: u128 = @as(u128, quotient_hi) * divisor_full_128;

    while (product_hi > full_upper_numerator) {
        quotient_hi -= 1;
        product_hi -= divisor_full_128;
    }
    const full_upper_remainder = full_upper_numerator - product_hi;

    const full_lower_numerator: u128 = (full_upper_remainder << 32) | numerator_lo;
    const raw_q_lo = divisor_hi.div(@as(u64, @truncate(full_upper_remainder)));
    let quotient_lo: u64 = if (raw_q_lo < U32_MAX_U64) raw_q_lo else U32_MAX_U64;
    let product_lo: u128 = @as(u128, quotient_lo) * divisor_full_128;

    while (product_lo > full_lower_numerator) {
        quotient_lo -= 1;
        product_lo -= divisor_full_128;
    }

    return (quotient_hi << 32) | quotient_lo;
}

/// Divides a 128-bit number by a 128-bit divisor.
pub fn divide128(numerator: u128, divisor: u128): u128 {
    if (divisor <= U64_MAX_U128) {
        const divisor64: u64 = @as(u64, @truncate(divisor));
        const upper_numerator: u64 = @as(u64, @truncate(numerator >> 64));
        if (divisor64 > upper_numerator) {
            return @as(u128, divide128By64Helper(numerator, divisor64));
        } else {
            const upper_quotient = upper_numerator / divisor64;
            const upper_remainder = upper_numerator - upper_quotient * divisor64;

            const intermediate_numerator: u128 = (@as(u128, upper_remainder) << 64) | @as(u128, @as(u64, @truncate(numerator)));
            const lower_quotient = divide128By64Helper(intermediate_numerator, divisor64);

            return (@as(u128, upper_quotient) << 64) | @as(u128, lower_quotient);
        }
    } else {
        const shift_size: u8 = @as(u8, @intCast(@clz(divisor)));
        const shifted_divisor: u128 = divisor << @as(u7, @intCast(shift_size));
        const shifted_numerator: u128 = numerator >> 1;

        const upper_quotient = divide128By64Helper(shifted_numerator, @as(u64, @truncate(shifted_divisor >> 64)));
        let quotient: u64 = upper_quotient >> @as(u6, @intCast(63 - shift_size));
        if (quotient > 0) {
            quotient -= 1;
        }

        const remainder = numerator - @as(u128, quotient) * divisor;
        if (remainder >= divisor) {
            quotient += 1;
        }
        return @as(u128, quotient);
    }
}

/// Divides a 128-bit number by a 64-bit divisor, returning the quotient as a 64-bit number.
/// Panics if the upper 64 bits of `numerator` are not strictly less than `divisor`.
pub fn divide128By64Helper(numerator: u128, divisor: u64): u64 {
    if (divisor <= @as(u64, @truncate(numerator >> 64))) {
        @panic("The numerator is too large for the denominator; the quotient might not fit inside a u64.");
    }

    if (divisor <= U32_MAX_U64) {
        return divide128By32Helper(numerator, @as(u32, @truncate(divisor)));
    }

    const shift_size: u8 = @as(u8, @intCast(@clz(divisor)));
    const shifted_divisor: u64 = divisor << @as(u6, @intCast(shift_size));
    const shifted_numerator: u128 = numerator << @as(u7, @intCast(shift_size));
    const divisor_hi: u64 = shifted_divisor >> 32;
    const divisor_lo: u64 = @as(u64, @as(u32, @truncate(shifted_divisor)));

    // Split the numerator into 3 chunks: top 64-bits, next 32-bits, lowest 32-bits.
    const numerator_hi: u64 = @as(u64, @truncate(shifted_numerator >> 64));
    const numerator_mid: u64 = @as(u64, @as(u32, @truncate(shifted_numerator >> 32)));
    const numerator_lo: u64 = @as(u64, @as(u32, @truncate(shifted_numerator)));

    // Step 1a: divide the upper part of the middle numerator by the upper part of the divisor.
    const raw_q_hi = numerator_hi / divisor_hi;
    let quotient_hi: u64 = if (raw_q_hi < U32_MAX_U64) raw_q_hi else U32_MAX_U64;
    let partial_remainder_hi: u64 = numerator_hi - quotient_hi * divisor_hi;

    // Step 1b: decrement quotient_hi until it accounts for divisor_lo and numerator_mid.
    while (partial_remainder_hi <= U32_MAX_U64 and quotient_hi * divisor_lo > ((partial_remainder_hi << 32) | numerator_mid)) {
        quotient_hi -= 1;
        partial_remainder_hi += divisor_hi;
    }

    // Step 2a: compute full remainder and divide upper part of lower numerator by divisor_hi.
    const full_remainder_hi: u64 = ((partial_remainder_hi << 32) | numerator_mid) -% (quotient_hi * divisor_lo);
    const raw_q_lo = full_remainder_hi / divisor_hi;
    let quotient_lo: u64 = if (raw_q_lo < U32_MAX_U64) raw_q_lo else U32_MAX_U64;
    let partial_remainder_lo: u64 = full_remainder_hi - quotient_lo * divisor_hi;

    // Step 2b: decrement quotient_lo until it accounts for the full divisor.
    while (partial_remainder_lo <= U32_MAX_U64 and quotient_lo * divisor_lo > ((partial_remainder_lo << 32) | numerator_lo)) {
        quotient_lo -= 1;
        partial_remainder_lo += divisor_hi;
    }

    return (quotient_hi << 32) | quotient_lo;
}

/// Same as `divide128By64Helper`, optimized for divisors that fit in a `u32`.
fn divide128By32Helper(numerator: u128, divisor: u32): u64 {
    if (@as(u64, divisor) <= @as(u64, @truncate(numerator >> 64))) {
        @panic("The numerator is too large for the denominator; the quotient might not fit inside a u64.");
    }

    const shift_size: u8 = @as(u8, @intCast(@clz(divisor)));
    const shifted_divisor: u64 = @as(u64, divisor << @as(u5, @intCast(shift_size)));
    const shifted_numerator: u128 = numerator << @as(u7, @intCast(shift_size + 32));

    const numerator_hi: u64 = @as(u64, @truncate(shifted_numerator >> 64));
    const numerator_mid: u64 = @as(u64, @as(u32, @truncate(shifted_numerator >> 32)));

    const quotient_hi = numerator_hi / shifted_divisor;
    const remainder_hi = numerator_hi - quotient_hi * shifted_divisor;

    const final_numerator = (remainder_hi << 32) | numerator_mid;
    const quotient_lo = final_numerator / shifted_divisor;

    return (quotient_hi << 32) | quotient_lo;
}

/// Multi-limb division of `numerator_slice` by a strength-reduced 64-bit divisor into `quotient`.
fn longDivision(numerator_slice: []const u64, reduced_divisor: InternalReducedU64, quotient: []u64) {
    let remainder: u64 = 0;
    let idx: usize = numerator_slice.len;
    while (idx > 0) {
        idx -= 1;
        const numerator_element = numerator_slice[idx];
        if (remainder > 0) {
            // Do one division for (remainder << 32) | upper half, then a second for lower half.
            const upper_numerator = (remainder << 32) | (numerator_element >> 32);
            const upper_pair = reduced_divisor.divRem(upper_numerator);
            const upper_quotient = upper_pair[0];
            const upper_remainder = upper_pair[1];

            const lower_numerator = (upper_remainder << 32) | @as(u64, @as(u32, @truncate(numerator_element)));
            const lower_pair = reduced_divisor.divRem(lower_numerator);
            const lower_quotient = lower_pair[0];
            const lower_remainder = lower_pair[1];

            quotient[idx] = (upper_quotient << 32) | lower_quotient;
            remainder = lower_remainder;
        } else {
            // Remainder is zero, so a single division suffices.
            const digit_pair = reduced_divisor.divRem(numerator_element);
            quotient[idx] = digit_pair[0];
            remainder = digit_pair[1];
        }
    }
}

/// Trim trailing zero limbs from a little-endian slice of `u64`.
fn normalizeSlice(input: []u64): []u64 {
    let end: usize = input.len;
    while (end > 0 and input[end - 1] == 0) {
        end -= 1;
    }
    return input[0..end];
}

/// Return `true` if little-endian limb slice `a` is strictly greater than `b`.
fn isSliceGreater(a: []const u64, b: []const u64): bool {
    if (a.len > b.len) {
        return true;
    }
    if (b.len > a.len) {
        return false;
    }
    let idx: usize = a.len;
    while (idx > 0) {
        idx -= 1;
        if (a[idx] < b[idx]) {
            return false;
        }
        if (a[idx] > b[idx]) {
            return true;
        }
    }
    return false;
}

/// Subtract little-endian limb slice `b` from `a`, storing the result in `a`.
fn subAssign(a: []u64, b: []const u64) {
    let borrow: i128 = 0;
    let i: usize = 0;
    while (i < b.len) {
        borrow += @as(i128, a[i]);
        borrow -= @as(i128, b[i]);
        a[i] = @as(u64, @truncate(@as(u128, @bitCast(borrow))));
        borrow >>= 64;
        i += 1;
    }

    while (borrow != 0) {
        if (i >= a.len) {
            @panic("borrow underflow during subAssign");
        }
        borrow += @as(i128, a[i]);
        a[i] = @as(u64, @truncate(@as(u128, @bitCast(borrow))));
        borrow >>= 64;
        i += 1;
    }
}

/// Compute `u128::MAX / divisor` for a 64-bit `divisor`.
pub fn divide128MaxBy64(divisor: u64): u128 {
    const quotient_hi = U64_MAX_U64 / divisor;
    const remainder_hi = U64_MAX_U64 - quotient_hi * divisor;

    const leading_zeros: u8 = @as(u8, @intCast(@clz(divisor)));
    let quotient_lo: u64 = 0;
    if (leading_zeros >= 32) {
        const numerator_mid = (remainder_hi << 32) | U32_MAX_U64;
        const quotient_mid = numerator_mid / divisor;
        const remainder_mid = numerator_mid - quotient_mid * divisor;

        const numerator_lo = (remainder_mid << 32) | U32_MAX_U64;
        const q_lo = numerator_lo / divisor;
        quotient_lo = (quotient_mid << 32) | q_lo;
    } else {
        const numerator_hi: u64 = if (leading_zeros > 0)
            (remainder_hi << @as(u6, @intCast(leading_zeros))) | (U64_MAX_U64 >> @as(u6, @intCast(64 - leading_zeros)))
        else
            remainder_hi;
        const numerator_lo: u64 = U64_MAX_U64 << @as(u6, @intCast(leading_zeros));
        quotient_lo = divide128By64Preshifted(numerator_hi, numerator_lo, divisor << @as(u6, @intCast(leading_zeros)));
    }
    return (@as(u128, quotient_hi) << 64) | @as(u128, quotient_lo);
}

/// Compute `u256::MAX / divisor` for a 32-bit `divisor`, returning `(hi, lo)`.
fn divide256MaxBy32(divisor: u32): U256Pair {
    const reduced_divisor = InternalReducedU64.init(@as(u64, divisor));
    const numerator_chunks: [4]u64 = [U64_MAX_U64, U64_MAX_U64, U64_MAX_U64, U64_MAX_U64];
    let quotient_chunks: [4]u64 = [0, 0, 0, 0];
    longDivision(&numerator_chunks, reduced_divisor, &quotient_chunks);

    const quotient_lo: u128 = @as(u128, quotient_chunks[0]) | (@as(u128, quotient_chunks[1]) << 64);
    const quotient_hi: u128 = @as(u128, quotient_chunks[2]) | (@as(u128, quotient_chunks[3]) << 64);
    return U256Pair { hi: quotient_hi, lo: quotient_lo };
}

/// Compute `u256::MAX / divisor` for a 128-bit `divisor`, returning `(hi, lo)`.
pub fn divide256MaxBy128(divisor: u128): U256Pair {
    const leading_zeros: u8 = @as(u8, @intCast(@clz(divisor)));

    // If the divisor fits inside a u32, use the faster specialized algorithm.
    if (leading_zeros >= 96) {
        return divide256MaxBy32(@as(u32, @truncate(divisor)));
    }

    const empty_divisor_chunks: usize = @as(usize, @intCast(leading_zeros / 64));
    const shift_amount: u8 = leading_zeros % 64;

    const divisor_shifted: u128 = divisor << @as(u7, @intCast(shift_amount));
    const divisor_chunks: [2]u64 = [
        @as(u64, @truncate(divisor_shifted)),
        @as(u64, @truncate(divisor_shifted >> 64)),
    ];
    const divisor_slice = divisor_chunks[0..(2 - empty_divisor_chunks)];

    const divisor_hi: u64 = divisor_slice[divisor_slice.len - 1];
    const reduced_divisor_hi = InternalReducedU64.init(divisor_hi >> 32);

    let numerator_chunks: [5]u64 = [U64_MAX_U64, U64_MAX_U64, U64_MAX_U64, U64_MAX_U64, U64_MAX_U64];
    let numerator_max_idx: usize = 4;
    if (shift_amount > 0) {
        numerator_chunks[4] >>= @as(u6, @intCast(64 - shift_amount));
        numerator_chunks[0] <<= @as(u6, @intCast(shift_amount));
        numerator_max_idx = 5;
    }

    const num_quotient_chunks: usize = 3 + empty_divisor_chunks;
    let quotient_chunks: [4]u64 = [0, 0, 0, 0];
    let q_iter: usize = num_quotient_chunks;
    while (q_iter > 0) {
        q_iter -= 1;
        const quotient_idx = q_iter;
        let numerator_slice = numerator_chunks[0..numerator_max_idx];
        const numerator_start_idx = quotient_idx + divisor_slice.len - 1;
        if (numerator_start_idx >= numerator_slice.len) {
            continue;
        }

        const numerator_hi: u64 = if (numerator_slice.len - numerator_start_idx > 1)
            numerator_slice[numerator_start_idx + 1]
        else
            0;
        const numerator_lo: u64 = numerator_slice[numerator_start_idx];
        let sub_quotient = divide128By64PreshiftedReduced(numerator_hi, numerator_lo, reduced_divisor_hi, divisor_hi);

        let tmp_product: [3]u64 = [0, 0, 0];
        longMultiply(divisor_slice, sub_quotient, &tmp_product);
        let sub_product = normalizeSlice(&tmp_product);

        while (isSliceGreater(sub_product, numerator_slice[quotient_idx..])) {
            subAssign(sub_product, divisor_slice);
            sub_quotient -= 1;
        }

        quotient_chunks[quotient_idx] = sub_quotient;
        subAssign(numerator_slice[quotient_idx..], sub_product);

        while (numerator_max_idx > 0 and numerator_chunks[numerator_max_idx - 1] == 0) {
            numerator_max_idx -= 1;
        }
    }

    const quotient_lo: u128 = @as(u128, quotient_chunks[0]) | (@as(u128, quotient_chunks[1]) << 64);
    const quotient_hi: u128 = @as(u128, quotient_chunks[2]) | (@as(u128, quotient_chunks[3]) << 64);
    return U256Pair { hi: quotient_hi, lo: quotient_lo };
}
