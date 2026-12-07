// Ethereum Virtual Machine (EVM) 256-bit opcode semantics, Wei/Gwei/Ether denomination
// conversions, and RLP minimal big-endian integer encoding/decoding.

const std = @import("std");
import { SerdeError, FormatError } from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";
import { addMod256, mulMod256 } from "./divmod_knuth.cp";
import { formatU256Dec } from "./fmt.cp";

// ============================================================================
// Ethereum denomination constants
// ============================================================================

/// 1 Wei = 10^0 Wei.
pub const WEI_PER_WEI: U256 = U256.ONE;

/// 1 Kwei (Babbage) = 10^3 Wei.
pub const WEI_PER_KWEI: U256 = U256.new(1_000);

/// 1 Mwei (Lovelace) = 10^6 Wei.
pub const WEI_PER_MWEI: U256 = U256.new(1_000_000);

/// 1 Gwei (Shannon) = 10^9 Wei.
pub const WEI_PER_GWEI: U256 = U256.new(1_000_000_000);

/// 1 Szabo (Microether) = 10^12 Wei.
pub const WEI_PER_SZABO: U256 = U256.new(1_000_000_000_000);

/// 1 Finney (Milliether) = 10^15 Wei.
pub const WEI_PER_FINNEY: U256 = U256.new(1_000_000_000_000_000);

/// 1 Ether = 10^18 Wei.
pub const WEI_PER_ETHER: U256 = U256.new(1_000_000_000_000_000_000);

/// Convert whole Gwei into Wei (`gwei * 10^9`), returning `null` on overflow.
pub fn gweiToWei(gwei: U256): U256? {
    return gwei.checkedMul(WEI_PER_GWEI);
}

/// Convert whole Ether into Wei (`eth * 10^18`), returning `null` on overflow.
pub fn etherToWei(eth: U256): U256? {
    return eth.checkedMul(WEI_PER_ETHER);
}

/// Convert Wei to whole Gwei (truncated) and remainder Wei.
pub fn weiToGwei(wei: U256): struct { gwei: U256, rem_wei: U256 } {
    const dm = wei.wrappingDivRem(WEI_PER_GWEI);
    return .{ .gwei = dm.quot, .rem_wei = dm.rem };
}

/// Convert Wei to whole Ether (truncated) and remainder Wei.
pub fn weiToEther(wei: U256): struct { ether: U256, rem_wei: U256 } {
    const dm = wei.wrappingDivRem(WEI_PER_ETHER);
    return .{ .ether = dm.quot, .rem_wei = dm.rem };
}

/// Format a Wei amount as a fixed-point Ether decimal string (e.g. `"1.5"`, `"0.000000000000000001"`).
pub fn formatWeiAsEther(wei: U256, dst: []u8): FormatError![]const u8 {
    const parts = weiToEther(wei);
    let int_buf: [80]u8 = undefined;
    const int_str = try formatU256Dec(parts.ether, &int_buf);

    if (parts.rem_wei.isZero()) {
        if (int_str.len > dst.len) {
            return FormatError.BufferTooSmall;
        }
        @memcpy(dst[0..int_str.len], int_str);
        return dst[0..int_str.len];
    }

    let frac_buf: [18]u8 = undefined;
    let rem64: u64 = parts.rem_wei.asU64();
    let idx: usize = 18;
    while (idx > 0) {
        idx -= 1;
        frac_buf[idx] = @intCast('0' + (rem64 % 10));
        rem64 /= 10;
    }
    let frac_len: usize = 18;
    while (frac_len > 1 && frac_buf[frac_len - 1] == '0') {
        frac_len -= 1;
    }

    const total = int_str.len + 1 + frac_len;
    if (total > dst.len) {
        return FormatError.BufferTooSmall;
    }
    @memcpy(dst[0..int_str.len], int_str);
    dst[int_str.len] = '.';
    @memcpy(dst[int_str.len + 1 .. total], frac_buf[0..frac_len]);
    return dst[0..total];
}

// ============================================================================
// EVM 256-bit arithmetic & comparison opcodes (Yellow Paper Appendix H)
// ============================================================================

/// EVM `ADD` (0x01): `(a + b) mod 2^256`.
pub fn evmAdd(a: U256, b: U256): U256 {
    return a.wrappingAdd(b);
}

/// EVM `MUL` (0x02): `(a * b) mod 2^256`.
pub fn evmMul(a: U256, b: U256): U256 {
    return a.wrappingMul(b);
}

/// EVM `SUB` (0x03): `(a - b) mod 2^256`.
pub fn evmSub(a: U256, b: U256): U256 {
    return a.wrappingSub(b);
}

/// EVM `DIV` (0x04): `floor(a / b)`, or `0` if `b == 0`.
pub fn evmDiv(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    return a.wrappingDiv(b);
}

/// EVM `SDIV` (0x05): signed truncated division, `0` if `b == 0`, `I256::MIN` if `MIN / -1`.
pub fn evmSdiv(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    const ai = I256.fromU256Bits(a);
    const bi = I256.fromU256Bits(b);
    return ai.wrappingDiv(bi).asU256();
}

/// EVM `MOD` (0x06): `a mod b`, or `0` if `b == 0`.
pub fn evmMod(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    return a.wrappingRem(b);
}

/// EVM `SMOD` (0x07): signed remainder with sign of dividend, or `0` if `b == 0`.
pub fn evmSmod(a: U256, b: U256): U256 {
    if (b.isZero()) {
        return U256.ZERO;
    }
    const ai = I256.fromU256Bits(a);
    const bi = I256.fromU256Bits(b);
    return ai.wrappingRem(bi).asU256();
}

/// EVM `ADDMOD` (0x08): `(a + b) mod n`, or `0` if `n == 0`.
pub fn evmAddMod(a: U256, b: U256, n: U256): U256 {
    return addMod256(a, b, n);
}

/// EVM `MULMOD` (0x09): `(a * b) mod n`, or `0` if `n == 0`.
pub fn evmMulMod(a: U256, b: U256, n: U256): U256 {
    return mulMod256(a, b, n);
}

/// EVM `EXP` (0x0A): `(base^exp) mod 2^256`.
pub fn evmExp(base: U256, exp: U256): U256 {
    let result = U256.ONE;
    let b = base;
    let e = exp;
    while (!e.isZero()) {
        if ((e.asU8() & 1) == 1) {
            result = result.wrappingMul(b);
        }
        e = e.wrappingShr(1);
        if (!e.isZero()) {
            b = b.wrappingMul(b);
        }
    }
    return result;
}

/// EVM `SIGNEXTEND` (0x0B): sign-extend `x` from `(byte_idx + 1)` bytes to 256 bits.
pub fn evmSignExtend(byte_idx: U256, x: U256): U256 {
    const idx = byte_idx.tryIntoU32() catch return x;
    if (idx >= 31) {
        return x;
    }
    const sign_bit_pos: u32 = idx * 8 + 7;
    const sign_mask = U256.ONE.wrappingShl(sign_bit_pos);
    const value_mask = sign_mask.wrappingSub(U256.ONE);
    if (!x.bitAnd(sign_mask).isZero()) {
        return x.bitOr(value_mask.bitNot());
    }
    return x.bitAnd(value_mask);
}

/// EVM `LT` (0x10): `1` if `a < b`, else `0`.
pub fn evmLt(a: U256, b: U256): U256 {
    return if (a.lt(b)) U256.ONE else U256.ZERO;
}

/// EVM `GT` (0x11): `1` if `a > b`, else `0`.
pub fn evmGt(a: U256, b: U256): U256 {
    return if (a.gt(b)) U256.ONE else U256.ZERO;
}

/// EVM `SLT` (0x12): `1` if signed `a < b`, else `0`.
pub fn evmSlt(a: U256, b: U256): U256 {
    return if (I256.fromU256Bits(a).lt(I256.fromU256Bits(b))) U256.ONE else U256.ZERO;
}

/// EVM `SGT` (0x13): `1` if signed `a > b`, else `0`.
pub fn evmSgt(a: U256, b: U256): U256 {
    return if (I256.fromU256Bits(a).gt(I256.fromU256Bits(b))) U256.ONE else U256.ZERO;
}

/// EVM `EQ` (0x14): `1` if `a == b`, else `0`.
pub fn evmEq(a: U256, b: U256): U256 {
    return if (a.eql(b)) U256.ONE else U256.ZERO;
}

/// EVM `ISZERO` (0x15): `1` if `a == 0`, else `0`.
pub fn evmIsZero(a: U256): U256 {
    return if (a.isZero()) U256.ONE else U256.ZERO;
}

/// EVM `BYTE` (0x1A): extract big-endian byte `i` (`0` = MSB, `31` = LSB), or `0` if `i >= 32`.
pub fn evmByte(i: U256, x: U256): U256 {
    const idx = i.tryIntoU32() catch return U256.ZERO;
    if (idx >= 32) {
        return U256.ZERO;
    }
    const bytes = x.toBeBytes();
    return U256.fromU8(bytes[idx]);
}

/// EVM `SHL` (0x1B): logical left shift `value << shift`, returning `0` if `shift >= 256`.
pub fn evmShl(shift: U256, value: U256): U256 {
    const s = shift.tryIntoU32() catch return U256.ZERO;
    if (s >= 256) {
        return U256.ZERO;
    }
    return value.wrappingShl(s);
}

/// EVM `SHR` (0x1C): logical right shift `value >> shift`, returning `0` if `shift >= 256`.
pub fn evmShr(shift: U256, value: U256): U256 {
    const s = shift.tryIntoU32() catch return U256.ZERO;
    if (s >= 256) {
        return U256.ZERO;
    }
    return value.wrappingShr(s);
}

/// EVM `SAR` (0x1D): arithmetic right shift of signed `value` by `shift`.
/// If `shift >= 256`, returns `U256::MAX` for negative values and `0` for non-negative values.
pub fn evmSar(shift: U256, value: U256): U256 {
    const vi = I256.fromU256Bits(value);
    const s = shift.tryIntoU32() catch {
        return if (vi.isNegative()) U256.MAX else U256.ZERO;
    };
    if (s >= 256) {
        return if (vi.isNegative()) U256.MAX else U256.ZERO;
    }
    return vi.wrappingShr(s).asU256();
}

// ============================================================================
// Minimal big-endian (RLP scalar payload) encoding & decoding
// ============================================================================

/// Encode `U256` as minimal big-endian bytes with no leading zero bytes (`0` encodes as empty slice).
pub fn toMinimalBeBytes(v: U256, dst: []u8): SerdeError![]const u8 {
    if (v.isZero()) {
        return dst[0..0];
    }
    const full = v.toBeBytes();
    let start: usize = 0;
    while (start < 32 && full[start] == 0) {
        start += 1;
    }
    const len = 32 - start;
    if (len > dst.len) {
        return SerdeError.BufferTooSmall;
    }
    @memcpy(dst[0..len], full[start..32]);
    return dst[0..len];
}

/// Decode a `U256` from minimal big-endian bytes (length `0..=32`, rejecting leading zero bytes).
pub fn fromMinimalBeBytes(src: []const u8): SerdeError!U256 {
    if (src.len == 0) {
        return U256.ZERO;
    }
    if (src.len > 32) {
        return SerdeError.InvalidLength;
    }
    if (src[0] == 0) {
        return SerdeError.InvalidPrefix;
    }
    let full: [32]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const off = 32 - src.len;
    @memcpy(full[off..32], src);
    return U256.fromBeBytes(full);
}

/// Decode a `U256` from arbitrary big-endian bytes of length `0..=32` (leading zeros permitted).
pub fn fromBeBytesVar(src: []const u8): SerdeError!U256 {
    if (src.len == 0) {
        return U256.ZERO;
    }
    if (src.len > 32) {
        return SerdeError.InvalidLength;
    }
    let full: [32]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                       0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const off = 32 - src.len;
    @memcpy(full[off..32], src);
    return U256.fromBeBytes(full);
}
