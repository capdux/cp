// Source: crates.io/fast-float2@0.2.4 (https://github.com/Alexhuszagh/fast-float-rust, MIT OR Apache-2.0) | Upstream LOC: 2168 -> CP LOC: 2244 (103.5%)
//
// Super-fast decimal number parser from ASCII strings/bytes into IEEE-754 f32 and f64.
// Implements Clinger's fast path, Daniel Lemire's Eisel-Lemire algorithm with 128-bit
// power-of-5 tables, and exact arbitrary-precision decimal fallback rounding.

import { AsciiStr, AdjustedMantissa, is8Digits } from "./common.cp";
import {
    FloatSpec,
    F32_SPEC,
    F64_SPEC,
    f32FromU64Bits,
    f64FromU64Bits,
} from "./float.cp";
import { computeFloat, fullMultiplication } from "./binary.cp";
import { Decimal, parseDecimal } from "./decimal.cp";
import {
    INT_POW10,
    Number,
    ParsedNumber,
    parseNumber,
    parseInfNanF32,
    parseInfNanF64,
} from "./number.cp";
import { parseLongMantissa } from "./simple.cp";
import {
    SMALLEST_POWER_OF_FIVE,
    LARGEST_POWER_OF_FIVE,
    N_POWERS_OF_FIVE,
    Pow5Pair,
    POWER_OF_FIVE_128,
} from "./table.cp";

export {
    AsciiStr,
    AdjustedMantissa,
    is8Digits,
    FloatSpec,
    F32_SPEC,
    F64_SPEC,
    computeFloat,
    fullMultiplication,
    Decimal,
    parseDecimal,
    INT_POW10,
    Number,
    ParsedNumber,
    parseNumber,
    parseLongMantissa,
    SMALLEST_POWER_OF_FIVE,
    LARGEST_POWER_OF_FIVE,
    N_POWERS_OF_FIVE,
    Pow5Pair,
    POWER_OF_FIVE_128,
};

/// Opaque error type for fast-float2 parsing functions.
pub struct ParseFloatError {
    pub code: u8,

    pub static fn invalid(): ParseFloatError {
        return ParseFloatError { code: 1 };
    }

    pub fn description(): []const u8 {
        return "error while parsing a float";
    }
}

/// Result of parsing a full f32 from ASCII bytes.
pub struct ParseF32Result {
    pub ok: bool,
    pub value: f32,
    pub err: ParseFloatError,

    pub static fn success(v: f32): ParseF32Result {
        return ParseF32Result {
            ok: true,
            value: v,
            err: ParseFloatError { code: 0 },
        };
    }

    pub static fn fail(): ParseF32Result {
        return ParseF32Result {
            ok: false,
            value: 0.0,
            err: ParseFloatError.invalid(),
        };
    }
}

/// Result of parsing a full f64 from ASCII bytes.
pub struct ParseF64Result {
    pub ok: bool,
    pub value: f64,
    pub err: ParseFloatError,

    pub static fn success(v: f64): ParseF64Result {
        return ParseF64Result {
            ok: true,
            value: v,
            err: ParseFloatError { code: 0 },
        };
    }

    pub static fn fail(): ParseF64Result {
        return ParseF64Result {
            ok: false,
            value: 0.0,
            err: ParseFloatError.invalid(),
        };
    }
}

/// Result of parsing a partial f32 prefix from ASCII bytes.
pub struct ParsePartialF32Result {
    pub ok: bool,
    pub value: f32,
    pub consumed: usize,
    pub err: ParseFloatError,

    pub static fn success(v: f32, n: usize): ParsePartialF32Result {
        return ParsePartialF32Result {
            ok: true,
            value: v,
            consumed: n,
            err: ParseFloatError { code: 0 },
        };
    }

    pub static fn fail(): ParsePartialF32Result {
        return ParsePartialF32Result {
            ok: false,
            value: 0.0,
            consumed: 0,
            err: ParseFloatError.invalid(),
        };
    }
}

/// Result of parsing a partial f64 prefix from ASCII bytes.
pub struct ParsePartialF64Result {
    pub ok: bool,
    pub value: f64,
    pub consumed: usize,
    pub err: ParseFloatError,

    pub static fn success(v: f64, n: usize): ParsePartialF64Result {
        return ParsePartialF64Result {
            ok: true,
            value: v,
            consumed: n,
            err: ParseFloatError { code: 0 },
        };
    }

    pub static fn fail(): ParsePartialF64Result {
        return ParsePartialF64Result {
            ok: false,
            value: 0.0,
            consumed: 0,
            err: ParseFloatError.invalid(),
        };
    }
}

/// Parse the longest valid decimal / inf / nan prefix into f32.
pub fn parsePartialF32(s: []const u8): ParsePartialF32Result {
    const parsed_opt = parseNumber(s);
    if (parsed_opt == null) {
        if (sp := parseInfNanF32(s)) {
            return ParsePartialF32Result.success(sp.value, sp.consumed);
        }
        return ParsePartialF32Result.fail();
    }
    const parsed = parsed_opt.?;
    const num = parsed.number;
    const consumed = parsed.consumed;

    if (fast := num.tryFastPathF32()) {
        return ParsePartialF32Result.success(fast, consumed);
    }

    let am = computeFloat(F32_SPEC, num.exponent, num.mantissa);
    if (num.many_digits && !am.eql(computeFloat(F32_SPEC, num.exponent, num.mantissa + 1))) {
        am.power2 = -1;
    }
    if (am.power2 < 0) {
        am = parseLongMantissa(F32_SPEC, s);
    }

    let word: u64 = am.mantissa;
    word |= @as(u64, @intCast(am.power2)) << @as(u6, @intCast(F32_SPEC.mantissa_explicit_bits));
    if (num.negative) {
        word |= @as(u64, 1) << @as(u6, @intCast(F32_SPEC.sign_index));
    }
    return ParsePartialF32Result.success(f32FromU64Bits(word), consumed);
}

/// Parse the longest valid decimal / inf / nan prefix into f64.
pub fn parsePartialF64(s: []const u8): ParsePartialF64Result {
    const parsed_opt = parseNumber(s);
    if (parsed_opt == null) {
        if (sp := parseInfNanF64(s)) {
            return ParsePartialF64Result.success(sp.value, sp.consumed);
        }
        return ParsePartialF64Result.fail();
    }
    const parsed = parsed_opt.?;
    const num = parsed.number;
    const consumed = parsed.consumed;

    if (fast := num.tryFastPathF64()) {
        return ParsePartialF64Result.success(fast, consumed);
    }

    let am = computeFloat(F64_SPEC, num.exponent, num.mantissa);
    if (num.many_digits && !am.eql(computeFloat(F64_SPEC, num.exponent, num.mantissa + 1))) {
        am.power2 = -1;
    }
    if (am.power2 < 0) {
        am = parseLongMantissa(F64_SPEC, s);
    }

    let word: u64 = am.mantissa;
    word |= @as(u64, @intCast(am.power2)) << @as(u6, @intCast(F64_SPEC.mantissa_explicit_bits));
    if (num.negative) {
        word |= @as(u64, 1) << @as(u6, @intCast(F64_SPEC.sign_index));
    }
    return ParsePartialF64Result.success(f64FromU64Bits(word), consumed);
}

/// Parse an entire ASCII string/byte slice into f32.
pub fn parseF32(s: []const u8): ParseF32Result {
    const res = parsePartialF32(s);
    if (res.ok && res.consumed == s.len) {
        return ParseF32Result.success(res.value);
    }
    return ParseF32Result.fail();
}

/// Parse an entire ASCII string/byte slice into f64.
pub fn parseF64(s: []const u8): ParseF64Result {
    const res = parsePartialF64(s);
    if (res.ok && res.consumed == s.len) {
        return ParseF64Result.success(res.value);
    }
    return ParseF64Result.fail();
}

/// Default full-string float parser (f64).
pub fn parse(s: []const u8): ParseF64Result {
    return parseF64(s);
}

/// Default partial-prefix float parser (f64).
pub fn parsePartial(s: []const u8): ParsePartialF64Result {
    return parsePartialF64(s);
}
