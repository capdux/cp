// Source: crates.io/ryu-js@1.0.4 (https://github.com/boa-dev/ryu-js, Apache-2.0 OR BSL-1.0) | Upstream LOC: 3992 -> CP LOC: 3384 (84.8%)
//
// ECMAScript-compliant pure CP implementation of Ryū, an algorithm to quickly
// convert floating point numbers to decimal strings (`Number::toString` and `Number.prototype.toFixed`),
// plus Ryū string-to-float parsing (`s2d`, `s2f`) and compact power-of-5 table helpers.
// Ported 1:1 from `ryu-js@1.0.4`.

export {
    NAN_STR,
    INFINITY_STR,
    NEG_INFINITY_STR,
    BUFFER_SIZE,
    isNonfiniteF32,
    formatNonfiniteF32,
    isNonfiniteF64,
    formatNonfiniteF64,
    Buffer,
} from "./buffer.cp";

export {
    format64,
    format32,
} from "./pretty.cp";

export {
    MAX_BUFFER_SIZE,
    Cursor,
    format64ToFixed,
} from "./to_fixed.cp";

export {
    decimalLength9,
    log2Pow5,
    pow5bits,
    ceilLog2Pow5,
    log10Pow2,
    log10Pow5,
} from "./common.cp";

export {
    DIGIT_TABLE,
} from "./digit_table.cp";

export {
    Pow5Pair,
    DOUBLE_POW5_INV_TABLE_SIZE,
    DOUBLE_POW5_TABLE_SIZE,
    DOUBLE_POW5_INV_SPLIT,
    DOUBLE_POW5_SPLIT,
} from "./d2s_full_table.cp";

export {
    DOUBLE_POW5_INV_SPLIT2,
    POW5_INV_OFFSETS,
    DOUBLE_POW5_SPLIT2,
    POW5_OFFSETS,
    DOUBLE_POW5_TABLE,
    computePow5,
    computeInvPow5,
} from "./d2s_small_table.cp";

export {
    div5,
    div10,
    div100,
    pow5Factor,
    multipleOfPowerOf5,
    multipleOfPowerOf2,
    mulShift64,
    mulShiftAll64,
} from "./d2s_intrinsics.cp";

export {
    DOUBLE_MANTISSA_BITS,
    DOUBLE_EXPONENT_BITS,
    DOUBLE_BIAS,
    DOUBLE_POW5_INV_BITCOUNT,
    DOUBLE_POW5_BITCOUNT,
    decimalLength17,
    FloatingDecimal64,
    d2d,
} from "./d2s.cp";

export {
    FLOAT_POW5_INV_BITCOUNT,
    FLOAT_POW5_BITCOUNT,
    multipleOfPowerOf5_32,
    multipleOfPowerOf2_32,
    mulPow5InvDivPow2,
    mulPow5DivPow2,
} from "./f2s_intrinsics.cp";

export {
    FLOAT_MANTISSA_BITS,
    FLOAT_EXPONENT_BITS,
    FLOAT_BIAS,
    FloatingDecimal32,
    f2d,
} from "./f2s.cp";

export {
    writeExponent3,
    writeExponent2,
} from "./pretty_exponent.cp";

export {
    writeMantissaLong,
    writeMantissa,
} from "./pretty_mantissa.cp";

export {
    TABLE_SIZE,
    POW10_OFFSET,
    POW10_SPLIT,
    TABLE_SIZE_2,
    ADDITIONAL_BITS_2,
    POW10_OFFSET_2,
    MIN_BLOCK_2,
    POW10_SPLIT_2,
} from "./d2fixed_full_table.cp";

export {
    ParseError,
    parseErrorMessage,
} from "./parse.cp";

export {
    ParseF64Result,
    s2d,
} from "./s2d.cp";

export {
    ParseF32Result,
    s2f,
} from "./s2f.cp";
