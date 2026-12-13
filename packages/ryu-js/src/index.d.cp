// Type definitions for CP

export fn isNonfiniteF32(f: f32): bool;
export fn formatNonfiniteF32(f: f32): &[]u8;
export fn isNonfiniteF64(f: f64): bool;
export fn formatNonfiniteF64(f: f64): &[]u8;
export class Buffer {
    bytes: [132]u8,
    fn new(): Buffer;
    fn defaultValue(): Buffer;
    fn formatF64(_: auto, f: f64): &[]u8;
    fn formatFiniteF64(_: auto, f: f64): &[]u8;
    fn formatF32(_: auto, f: f32): &[]u8;
    fn formatFiniteF32(_: auto, f: f32): &[]u8;
    fn format(_: auto, comptime F: type, f: F): &[]u8;
    fn formatFinite(_: auto, comptime F: type, f: F): &[]u8;
    fn formatToFixed(_: auto, f: f64, fraction_digits: u8): &[]u8;
}

export fn format64(f: f64, result: []u8): usize;
export fn format32(f: f32, result: []u8): usize;
export class Cursor {
    buffer: []u8,
    pos: usize,
    fn new(buf: []u8): Cursor;
    fn index(): usize;
    fn appendByte(_: auto, c: u8);
    fn appendBytes(_: auto, c: u8, count: usize);
    fn appendNineDigits(_: auto, initial_digits: u32);
    fn appendNDigits(_: auto, initial_digits: u32);
    fn appendCDigits(_: auto, count: u32, initial_digits: u32);
    fn get(i: usize): u8;
    fn set(_: auto, i: usize, c: u8);
}

export fn format64ToFixed(f: f64, fraction_digits: u8, out_buf: []u8): usize;
export fn decimalLength9(v: u32): u32;
export fn log2Pow5(e: i32): i32;
export fn pow5bits(e: i32): i32;
export fn ceilLog2Pow5(e: i32): i32;
export fn log10Pow2(e: i32): u32;
export fn log10Pow5(e: i32): u32;
export class Pow5Pair {
    lo: u64,
    hi: u64,
}

export fn computePow5(i: u32): Pow5Pair;
export fn computeInvPow5(i: u32): Pow5Pair;
export fn div5(x: u64): u64;
export fn div10(x: u64): u64;
export fn div100(x: u64): u64;
export fn pow5Factor(initial_value: u64): u32;
export fn multipleOfPowerOf5(value: u64, p: u32): bool;
export fn multipleOfPowerOf2(value: u64, p: u32): bool;
export fn mulShift64(m: u64, mul: Pow5Pair, j: u32): u64;
export fn mulShiftAll64(m: u64, mul: Pow5Pair, j: u32, vp_out: &mut u64, vm_out: &mut u64, mm_shift: u32): u64;
export fn decimalLength17(v: u64): u32;
export class FloatingDecimal64 {
    mantissa: u64,
    exponent: i32,
}

export fn d2d(ieee_mantissa: u64, ieee_exponent: u32): FloatingDecimal64;
export fn multipleOfPowerOf5_32(value: u32, p: u32): bool;
export fn multipleOfPowerOf2_32(value: u32, p: u32): bool;
export fn mulPow5InvDivPow2(m: u32, q: u32, j: i32): u32;
export fn mulPow5DivPow2(m: u32, idx: u32, j: i32): u32;
export class FloatingDecimal32 {
    mantissa: u32,
    exponent: i32,
}

export fn f2d(ieee_mantissa: u32, ieee_exponent: u32): FloatingDecimal32;
export fn writeExponent3(initial_k: i64, result: []u8, pos: usize): usize;
export fn writeExponent2(initial_k: i64, result: []u8, pos: usize): usize;
export fn writeMantissaLong(initial_output: u64, result: []u8, end_pos: usize);
export fn writeMantissa(initial_output: u32, result: []u8, end_pos: usize);
export enum ParseError {
    InputTooShort = 0,
    InputTooLong = 1,
    MalformedInput = 2
}

export fn parseErrorMessage(err_code: ParseError): &[]u8;
export class ParseF64Result {
    ok: bool,
    value: f64,
    err_kind: ParseError,
    fn success(v: f64): ParseF64Result;
    fn failure(e: ParseError): ParseF64Result;
}

export fn s2d(buffer: &[]u8): ParseF64Result;
export class ParseF32Result {
    ok: bool,
    value: f32,
    err_kind: ParseError,
    fn success(v: f32): ParseF32Result;
    fn failure(e: ParseError): ParseF32Result;
}

export fn s2f(buffer: &[]u8): ParseF32Result;
