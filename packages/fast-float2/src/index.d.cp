// Type definitions for CP

import { AsciiStr, AdjustedMantissa, is8Digits } from "./common.cp";
import { FloatSpec, F32_SPEC, F64_SPEC, f32FromU64Bits, f64FromU64Bits } from "./float.cp";
import { computeFloat, fullMultiplication } from "./binary.cp";
import { Decimal, parseDecimal } from "./decimal.cp";
import { INT_POW10, Number, ParsedNumber, parseNumber, parseInfNanF32, parseInfNanF64 } from "./number.cp";
import { parseLongMantissa } from "./simple.cp";
import { SMALLEST_POWER_OF_FIVE, LARGEST_POWER_OF_FIVE, N_POWERS_OF_FIVE, Pow5Pair, POWER_OF_FIVE_128 } from "./table.cp";
export class ParseFloatError {
    code: u8,
    fn invalid(): ParseFloatError;
    fn description(): &[]u8;
}

export class ParseF32Result {
    ok: bool,
    value: f32,
    err: ParseFloatError,
    fn success(v: f32): ParseF32Result;
    fn fail(): ParseF32Result;
}

export class ParseF64Result {
    ok: bool,
    value: f64,
    err: ParseFloatError,
    fn success(v: f64): ParseF64Result;
    fn fail(): ParseF64Result;
}

export class ParsePartialF32Result {
    ok: bool,
    value: f32,
    consumed: usize,
    err: ParseFloatError,
    fn success(v: f32, n: usize): ParsePartialF32Result;
    fn fail(): ParsePartialF32Result;
}

export class ParsePartialF64Result {
    ok: bool,
    value: f64,
    consumed: usize,
    err: ParseFloatError,
    fn success(v: f64, n: usize): ParsePartialF64Result;
    fn fail(): ParsePartialF64Result;
}

export fn parsePartialF32(s: &[]u8): ParsePartialF32Result;
export fn parsePartialF64(s: &[]u8): ParsePartialF64Result;
export fn parseF32(s: &[]u8): ParseF32Result;
export fn parseF64(s: &[]u8): ParseF64Result;
export fn parse(s: &[]u8): ParseF64Result;
export fn parsePartial(s: &[]u8): ParsePartialF64Result;
