// WGSL Lexer, numeric literal parser, template list disambiguation, and directive helpers.
// Ported from `naga-31.0.1/src/front/wgsl/parse/{lexer,number,directive,directive/enable_extension}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { isWgslReserved } from "./keywords.cp";
import { Capabilities } from "./valid_types.cp";
import {
    Number, Ident, DirectiveKind, EnableExtension, EnableExtensions,
    ImplementedEnableExtension, LanguageExtension,
} from "./front_wgsl_ast.cp";
import { Error as WgslError, ExpectedToken, NumberError } from "./front_wgsl_error.cp";

// ============================================================================
// Token & TokenSpan Definitions
// ============================================================================

/// Result of lexing a WGSL numeric literal.
pub enum NumberResult {
    Ok: Number,
    Err: NumberError,

    fn isOk(): bool {
        return switch (_) { .Ok => true, .Err => false };
    }

    fn eql(other: NumberResult): bool {
        return switch (_) {
            .Ok(a) => switch (other) { .Ok(b) => a.eql(b), .Err => false },
            .Err(a) => switch (other) { .Err(b) => a == b, .Ok => false },
        };
    }
}

/// A lexical token produced by the WGSL `Lexer`.
/// Mirrors `naga::front::wgsl::parse::lexer::Token`.
pub enum Token {
    Separator: u8,
    Paren: u8,
    Attribute,
    Number: NumberResult,
    Word: string,
    String: string,
    Operation: u8,
    LogicalOperation: u8,
    ShiftOperation: u8,
    AssignmentOperation: u8,
    IncrementOperation,
    DecrementOperation,
    Arrow,
    TemplateArgsStart,
    TemplateArgsEnd,
    Unknown: u21,
    Trivia,
    DocComment: string,
    ModuleDocComment: string,
    UnterminatedBlockComment: string,
    End,

    fn eql(other: Token): bool {
        return switch (_) {
            .Separator(a) => switch (other) { .Separator(b) => a == b, else => false },
            .Paren(a) => switch (other) { .Paren(b) => a == b, else => false },
            .Attribute => switch (other) { .Attribute => true, else => false },
            .Number(a) => switch (other) { .Number(b) => a.eql(b), else => false },
            .Word(a) => switch (other) { .Word(b) => std.mem.eql(u8, a, b), else => false },
            .String(a) => switch (other) { .String(b) => std.mem.eql(u8, a, b), else => false },
            .Operation(a) => switch (other) { .Operation(b) => a == b, else => false },
            .LogicalOperation(a) => switch (other) { .LogicalOperation(b) => a == b, else => false },
            .ShiftOperation(a) => switch (other) { .ShiftOperation(b) => a == b, else => false },
            .AssignmentOperation(a) => switch (other) { .AssignmentOperation(b) => a == b, else => false },
            .IncrementOperation => switch (other) { .IncrementOperation => true, else => false },
            .DecrementOperation => switch (other) { .DecrementOperation => true, else => false },
            .Arrow => switch (other) { .Arrow => true, else => false },
            .TemplateArgsStart => switch (other) { .TemplateArgsStart => true, else => false },
            .TemplateArgsEnd => switch (other) { .TemplateArgsEnd => true, else => false },
            .Unknown(a) => switch (other) { .Unknown(b) => a == b, else => false },
            .Trivia => switch (other) { .Trivia => true, else => false },
            .DocComment(a) => switch (other) { .DocComment(b) => std.mem.eql(u8, a, b), else => false },
            .ModuleDocComment(a) => switch (other) { .ModuleDocComment(b) => std.mem.eql(u8, a, b), else => false },
            .UnterminatedBlockComment(a) => switch (other) { .UnterminatedBlockComment(b) => std.mem.eql(u8, a, b), else => false },
            .End => switch (other) { .End => true, else => false },
        };
    }

    fn isEnd(): bool { return switch (_) { .End => true, else => false }; }
    fn isTrivia(): bool { return switch (_) { .Trivia => true, else => false }; }

    fn toExpected(): ExpectedToken {
        return switch (_) {
            .Separator(c) => .Separator(c),
            .Paren(c) => .Paren(c),
            .Attribute => .Attribute,
            .Number => .Number,
            .Word(w) => .Word(w),
            .String => .StringLiteral,
            .Operation(c) => .Operation(c),
            .LogicalOperation(c) => .LogicalOperation(c),
            .ShiftOperation(c) => .ShiftOperation(c),
            .AssignmentOperation(c) => .AssignmentOperation(c),
            .IncrementOperation => .IncrementOperation,
            .DecrementOperation => .DecrementOperation,
            .Arrow => .Arrow,
            .TemplateArgsStart => .TemplateArgsStart,
            .TemplateArgsEnd => .TemplateArgsEnd,
            .End => .End,
            else => .Identifier,
        };
    }
}

/// A `Token` paired with its byte `Span` in the original source.
pub struct TokenSpan {
    token: Token,
    span: Span,

    static fn new(token: Token, span: Span): TokenSpan {
        return TokenSpan{ token: token, span: span };
    }
}

struct BufferedToken { token_span: TokenSpan, rest: string }
struct UnclosedCandidate { index: usize, depth: usize }
struct ConsumeResult { token: Token, rest: string }

// ============================================================================
// Extension & Directive Helpers
// ============================================================================

/// Returns the enable-extension required by a numeric literal suffix, if any.
pub fn numberRequiresEnableExtension(num: Number): ImplementedEnableExtension? {
    return switch (num) {
        .F16 => .F16,
        .F64 => .F64,
        else => null,
    };
}

/// Maps an `ImplementedEnableExtension` to the validator `Capabilities` required to support it.
pub fn enableExtensionCapability(ext: ImplementedEnableExtension): Capabilities {
    return switch (ext) {
        .WgpuMeshShader => Capabilities.MESH_SHADER,
        .WgpuRayQueryVertexReturn => Capabilities.RAY_HIT_VERTEX_POSITION,
        .WgpuCooperativeMatrix => Capabilities.COOPERATIVE_MATRIX,
        .DualSourceBlending => Capabilities.DUAL_SOURCE_BLENDING,
        .F16 => Capabilities.SHADER_FLOAT16,
        .ClipDistances => Capabilities.CLIP_DISTANCES,
        .Subgroups => Capabilities.SUBGROUP,
        .PrimitiveIndex => Capabilities.PRIMITIVE_INDEX,
        .F64 => Capabilities.FLOAT64,
        .AtomicInt64 => Capabilities.SHADER_INT64_ATOMIC_MIN_MAX.unionWith(Capabilities.SHADER_INT64_ATOMIC_ALL_OPS),
        .DrawIndex => Capabilities.DRAW_INDEX,
        .WgpuPerVertex => Capabilities.PER_VERTEX,
        .WgpuRayQuery => Capabilities.RAY_QUERY,
        .WgpuRayTracingPipeline => Capabilities.RAY_TRACING_PIPELINE,
        .WgpuRayTracingInvocationReorder => Capabilities.RAY_TRACING_PIPELINE,
        .WgpuBindingArray => Capabilities.TEXTURE_AND_SAMPLER_BINDING_ARRAY
            .unionWith(Capabilities.BUFFER_BINDING_ARRAY)
            .unionWith(Capabilities.STORAGE_TEXTURE_BINDING_ARRAY)
            .unionWith(Capabilities.STORAGE_BUFFER_BINDING_ARRAY),
        .WgpuInt16 => Capabilities.ALL,
    };
}

// ============================================================================
// Numeric Literal Parsing (ported from number.rs)
// ============================================================================

enum IntKind: u8 { I32 = 0, U32 = 1, I64 = 2, U64 = 3 }
enum FloatKind: u8 { F16 = 0, F32 = 1, F64 = 2 }
enum NumSuffixKind { Int: IntKind, Float: FloatKind }

struct HexFloatFormat {
    mant_bits: u6,
    precision: u6,
    bias: i32,
    max_exp: i32,
    exp_bits: u6,
    min_norm_exp: i32,
}

const HEX_FLOAT_F32: HexFloatFormat = HexFloatFormat{
    mant_bits: 23, precision: 24, bias: 127, max_exp: 127, exp_bits: 8, min_norm_exp: -126,
};
const HEX_FLOAT_F64: HexFloatFormat = HexFloatFormat{
    mant_bits: 52, precision: 53, bias: 1023, max_exp: 1023, exp_bits: 11, min_norm_exp: -1022,
};

struct HexFloatParts { negative: bool, mant: u64, exp: i32 }
enum HexPartsResult { Ok: HexFloatParts, Err: NumberError }
enum HexBitsResult { Ok: u64, Err: NumberError }

fn isDecDigit(b: u8): bool { return b >= '0' && b <= '9'; }
fn isHexDigit(b: u8): bool { return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F'); }

fn hexDigitValue(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

fn consumeDecDigits(input: string, pos: *usize): usize {
    const start = pos.*;
    while (pos.* < input.len && isDecDigit(input[pos.*])) { pos.* += 1; }
    return pos.* - start;
}

fn consumeHexDigits(input: string, pos: *usize): usize {
    const start = pos.*;
    while (pos.* < input.len && isHexDigit(input[pos.*])) { pos.* += 1; }
    return pos.* - start;
}

fn consumeFloatSuffix(input: string, pos: *usize): FloatKind? {
    if (pos.* >= input.len) return null;
    const c = input[pos.*];
    if (c == 'h') { pos.* += 1; return .F16; }
    if (c == 'f') { pos.* += 1; return .F32; }
    if (c == 'l' && pos.* + 1 < input.len && input[pos.* + 1] == 'f') { pos.* += 2; return .F64; }
    return null;
}

fn consumeIntSuffix(input: string, pos: *usize): IntKind? {
    if (pos.* >= input.len) return null;
    const c = input[pos.*];
    if (c == 'i') { pos.* += 1; return .I32; }
    if (c == 'u') { pos.* += 1; return .U32; }
    if (c == 'l' && pos.* + 1 < input.len) {
        if (input[pos.* + 1] == 'i') { pos.* += 2; return .I64; }
        if (input[pos.* + 1] == 'u') { pos.* += 2; return .U64; }
    }
    return null;
}

fn consumeGeneralSuffix(input: string, pos: *usize): NumSuffixKind? {
    if (pos.* >= input.len) return null;
    const c = input[pos.*];
    if (c == 'i') { pos.* += 1; return .Int(.I32); }
    if (c == 'u') { pos.* += 1; return .Int(.U32); }
    if (c == 'h') { pos.* += 1; return .Float(.F16); }
    if (c == 'f') { pos.* += 1; return .Float(.F32); }
    if (c == 'l' && pos.* + 1 < input.len) {
        const next_c = input[pos.* + 1];
        if (next_c == 'i') { pos.* += 2; return .Int(.I64); }
        if (next_c == 'u') { pos.* += 2; return .Int(.U64); }
        if (next_c == 'f') { pos.* += 2; return .Float(.F64); }
    }
    return null;
}

fn checkedAddI32(a: i32, b: i32): i32? {
    const ov = @addWithOverflow(a, b);
    return if (ov[1] != 0) null else ov[0];
}

fn checkedSubI32(a: i32, b: i32): i32? {
    const ov = @subWithOverflow(a, b);
    return if (ov[1] != 0) null else ov[0];
}

fn checkedMulI32(a: i32, b: i32): i32? {
    const ov = @mulWithOverflow(a, b);
    return if (ov[1] != 0) null else ov[0];
}

/// Parses hexadecimal floating-point components (sign, mantissa, binary exponent).
fn parseHexFloatParts(int_digits: string, frac_digits: string, exp_str: string): HexPartsResult {
    if (int_digits.len == 0 && frac_digits.len == 0) return .Err(.Invalid);

    let acc: u128 = 0;
    let i: usize = 0;
    while (i < int_digits.len) {
        const d_opt = hexDigitValue(int_digits[i]);
        if (d_opt == null) return .Err(.Invalid);
        if ((acc >> 124) != 0) return .Err(.NotRepresentable);
        acc = (acc << 4) | u128(d_opt.?);
        i += 1;
    }

    let nfracs: i32 = 0;
    let j: usize = 0;
    while (j < frac_digits.len) {
        const d_opt = hexDigitValue(frac_digits[j]);
        if (d_opt == null) return .Err(.Invalid);
        if ((acc >> 124) != 0) return .Err(.NotRepresentable);
        acc = (acc << 4) | u128(d_opt.?);
        const nf = checkedAddI32(nfracs, 1);
        if (nf == null) return .Err(.NotRepresentable);
        nfracs = nf.?;
        j += 1;
    }

    let exponent: i32 = 0;
    if (exp_str.len > 0) {
        if (exp_str[0] != 'p' && exp_str[0] != 'P') return .Err(.Invalid);
        let ep: usize = 1;
        if (ep >= exp_str.len) return .Err(.Invalid);
        let neg_exp = false;
        if (exp_str[ep] == '+') { ep += 1; }
        else if (exp_str[ep] == '-') { neg_exp = true; ep += 1; }
        if (ep >= exp_str.len) return .Err(.Invalid);
        while (ep < exp_str.len) {
            const b = exp_str[ep];
            if (!isDecDigit(b)) return .Err(.Invalid);
            const digit = i32(b - '0');
            if (acc != 0) {
                const m = checkedMulI32(exponent, 10);
                if (m == null) return .Err(.NotRepresentable);
                const a = checkedAddI32(m.?, digit);
                if (a == null) return .Err(.NotRepresentable);
                exponent = a.?;
            }
            ep += 1;
        }
        if (neg_exp) exponent = -exponent;
    }

    if (acc == 0) return .Ok(HexFloatParts{ negative: false, mant: 0, exp: 0 });

    const exp_adj = checkedMulI32(nfracs, 4);
    if (exp_adj == null) return .Err(.NotRepresentable);
    const exp_sub = checkedSubI32(exponent, exp_adj.?);
    if (exp_sub == null) return .Err(.NotRepresentable);
    exponent = exp_sub.?;

    let mant: u128 = acc;
    let extra_shift: i32 = 0;
    while (mant > 0 && (mant & 0xF) == 0) {
        mant >>= 4;
        const es = checkedAddI32(extra_shift, 4);
        if (es == null) return .Err(.NotRepresentable);
        extra_shift = es.?;
    }
    if (mant > u128(std.math.maxInt(u64))) return .Err(.NotRepresentable);

    const final_exp = checkedAddI32(exponent, extra_shift);
    if (final_exp == null) return .Err(.NotRepresentable);
    return .Ok(HexFloatParts{ negative: false, mant: u64(mant), exp: final_exp.? });
}

fn convertHexFloat(negative: bool, mant: u64, exp: i32, fmt: HexFloatFormat): HexBitsResult {
    const sign_shift: u6 = fmt.mant_bits + fmt.exp_bits;
    const sign: u64 = (if (negative) u64(1) else u64(0)) << sign_shift;
    if (mant == 0) return .Ok(sign);

    const lz: u32 = u32(@clz(mant));
    const k: i32 = 63 - i32(lz);
    const normalexp_opt = checkedAddI32(exp, k);
    if (normalexp_opt == null) return .Err(.NotRepresentable);
    const normalexp = normalexp_opt.?;
    if (normalexp > fmt.max_exp) return .Err(.NotRepresentable);

    const shift: i32 = k - (i32(fmt.precision) - 1);
    let mant_field: u64 = 0;

    if (normalexp >= fmt.min_norm_exp) {
        if (shift > 0) {
            if (shift >= 64) return .Err(.NotRepresentable);
            const sh: u6 = u6(shift);
            if ((mant & ((u64(1) << sh) - 1)) != 0) return .Err(.NotRepresentable);
            mant_field = mant >> sh;
        } else {
            mant_field = mant << u6(-shift);
        }
        const mant_mask: u64 = (u64(1) << fmt.mant_bits) - 1;
        mant_field &= mant_mask;
        const expo_field: u64 = u64(normalexp + fmt.bias);
        return .Ok(sign | (expo_field << fmt.mant_bits) | mant_field);
    }

    const shift_sub: i32 = exp - (fmt.min_norm_exp - (i32(fmt.precision) - 1));
    if (shift_sub < 0) {
        const rs_i32 = -shift_sub;
        if (rs_i32 >= 64) return .Err(.NotRepresentable);
        const rs: u6 = u6(rs_i32);
        if ((mant & ((u64(1) << rs) - 1)) != 0) return .Err(.NotRepresentable);
        mant_field = mant >> rs;
    } else {
        if (shift_sub >= 64) return .Err(.NotRepresentable);
        mant_field = mant << u6(shift_sub);
        if ((mant_field >> fmt.mant_bits) != 0) return .Err(.NotRepresentable);
    }

    if (mant_field == 0) return .Err(.NotRepresentable);
    return .Ok(sign | (mant_field & ((u64(1) << fmt.mant_bits) - 1)));
}

fn parseHexFloat(int_digits: string, frac_digits: string, exp_str: string, kind: FloatKind?): NumberResult {
    const parts_res = parseHexFloatParts(int_digits, frac_digits, exp_str);
    let parts: HexFloatParts = HexFloatParts{ negative: false, mant: 0, exp: 0 };
    switch (parts_res) {
        .Ok(p) => { parts = p; },
        .Err(e) => return .Err(e),
    }

    if (kind == null) {
        const bits_res = convertHexFloat(parts.negative, parts.mant, parts.exp, HEX_FLOAT_F64);
        let res: NumberResult = .Err(.NotRepresentable);
        switch (bits_res) {
            .Ok(bits) => { const v: f64 = @bitCast(bits); res = .Ok(.AbstractFloat(v)); },
            .Err(e) => { res = .Err(e); },
        }
        return res;
    }

    let res: NumberResult = .Err(.NotRepresentable);
    switch (kind.?) {
        .F16 => { res = .Err(.NotRepresentable); },
        .F32 => {
            const bits_res = convertHexFloat(parts.negative, parts.mant, parts.exp, HEX_FLOAT_F32);
            switch (bits_res) {
                .Ok(bits) => { const b32: u32 = u32(bits); const v: f32 = @bitCast(b32); res = .Ok(.F32(v)); },
                .Err(e) => { res = .Err(e); },
            }
        },
        .F64 => {
            const bits_res = convertHexFloat(parts.negative, parts.mant, parts.exp, HEX_FLOAT_F64);
            switch (bits_res) {
                .Ok(bits) => { const v: f64 = @bitCast(bits); res = .Ok(.F64(v)); },
                .Err(e) => { res = .Err(e); },
            }
        },
    }
    return res;
}

fn parseDecFloat(input: string, kind: FloatKind?): NumberResult {
    if (kind == null) {
        const parsed = std.fmt.parseFloat(f64, input) catch return .Err(.Invalid);
        return if (std.math.isFinite(parsed)) .Ok(.AbstractFloat(parsed)) else .Err(.NotRepresentable);
    }
    let res: NumberResult = .Err(.Invalid);
    switch (kind.?) {
        .F32 => {
            const parsed = std.fmt.parseFloat(f32, input) catch return .Err(.Invalid);
            res = if (std.math.isFinite(parsed)) .Ok(.F32(parsed)) else .Err(.NotRepresentable);
        },
        .F64 => {
            const parsed = std.fmt.parseFloat(f64, input) catch return .Err(.Invalid);
            res = if (std.math.isFinite(parsed)) .Ok(.F64(parsed)) else .Err(.NotRepresentable);
        },
        .F16 => {
            const parsed = std.fmt.parseFloat(f16, input) catch return .Err(.Invalid);
            res = if (std.math.isFinite(parsed)) .Ok(.F16(parsed)) else .Err(.NotRepresentable);
        },
    }
    return res;
}

fn parseInt(digits: string, kind: IntKind?, radix: u8): NumberResult {
    if (kind == null) {
        const parsed = std.fmt.parseInt(i64, digits, radix) catch |e| {
            return if (e == error.Overflow) .Err(.NotRepresentable) else .Err(.Invalid);
        };
        return .Ok(.AbstractInt(parsed));
    }
    let res: NumberResult = .Err(.Invalid);
    switch (kind.?) {
        .I32 => {
            const parsed = std.fmt.parseInt(i32, digits, radix) catch |e| {
                return if (e == error.Overflow) .Err(.NotRepresentable) else .Err(.Invalid);
            };
            res = .Ok(.I32(parsed));
        },
        .U32 => {
            const parsed = std.fmt.parseInt(u32, digits, radix) catch |e| {
                return if (e == error.Overflow) .Err(.NotRepresentable) else .Err(.Invalid);
            };
            res = .Ok(.U32(parsed));
        },
        .I64 => {
            const parsed = std.fmt.parseInt(i64, digits, radix) catch |e| {
                return if (e == error.Overflow) .Err(.NotRepresentable) else .Err(.Invalid);
            };
            res = .Ok(.I64(parsed));
        },
        .U64 => {
            const parsed = std.fmt.parseInt(u64, digits, radix) catch |e| {
                return if (e == error.Overflow) .Err(.NotRepresentable) else .Err(.Invalid);
            };
            res = .Ok(.U64(parsed));
        },
    }
    return res;
}

/// Parses a WGSL numeric literal from the beginning of `input`.
/// Mirrors `naga::front::wgsl::parse::number::consume_number`.
pub fn consumeNumber(input: string): ConsumeResult {
    let pos: usize = 0;

    // Hexadecimal literal: 0x... or 0X...
    if (input.len >= 2 && input[0] == '0' && (input[1] == 'x' || input[1] == 'X')) {
        pos = 2;
        const int_start = pos;
        const int_count = consumeHexDigits(input, &pos);
        const int_digits = input[int_start..pos];

        if (pos < input.len && input[pos] == '.') {
            pos += 1;
            const frac_start = pos;
            const frac_count = consumeHexDigits(input, &pos);
            const frac_digits = input[frac_start..pos];
            if (int_count + frac_count == 0) {
                return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
            }
            if (pos < input.len && (input[pos] == 'p' || input[pos] == 'P')) {
                const exp_start = pos;
                pos += 1;
                if (pos < input.len && (input[pos] == '+' || input[pos] == '-')) pos += 1;
                if (consumeDecDigits(input, &pos) == 0) {
                    return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
                }
                const exp_str = input[exp_start..pos];
                const fkind = consumeFloatSuffix(input, &pos);
                return ConsumeResult{ token: .Number(parseHexFloat(int_digits, frac_digits, exp_str, fkind)), rest: input[pos..] };
            }
            return ConsumeResult{ token: .Number(parseHexFloat(int_digits, frac_digits, "", null)), rest: input[pos..] };
        }

        if (int_count == 0) return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };

        if (pos < input.len && (input[pos] == 'p' || input[pos] == 'P')) {
            const exp_start = pos;
            pos += 1;
            if (pos < input.len && (input[pos] == '+' || input[pos] == '-')) pos += 1;
            if (consumeDecDigits(input, &pos) == 0) {
                return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
            }
            const exp_str = input[exp_start..pos];
            const fkind = consumeFloatSuffix(input, &pos);
            return ConsumeResult{ token: .Number(parseHexFloat(int_digits, "", exp_str, fkind)), rest: input[pos..] };
        }

        const ikind = consumeIntSuffix(input, &pos);
        return ConsumeResult{ token: .Number(parseInt(int_digits, ikind, 16)), rest: input[pos..] };
    }

    // Decimal literal
    const is_first_zero = input.len > 0 && input[0] == '0';
    const consumed = consumeDecDigits(input, &pos);

    if (pos < input.len && input[pos] == '.') {
        pos += 1;
        const consumed_after = consumeDecDigits(input, &pos);
        if (consumed + consumed_after == 0) {
            return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
        }
        if (pos < input.len && (input[pos] == 'e' || input[pos] == 'E')) {
            pos += 1;
            if (pos < input.len && (input[pos] == '+' || input[pos] == '-')) pos += 1;
            if (consumeDecDigits(input, &pos) == 0) {
                return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
            }
        }
        const num_str = input[0..pos];
        const fkind = consumeFloatSuffix(input, &pos);
        return ConsumeResult{ token: .Number(parseDecFloat(num_str, fkind)), rest: input[pos..] };
    }

    if (consumed == 0) return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };

    if (pos < input.len && (input[pos] == 'e' || input[pos] == 'E')) {
        pos += 1;
        if (pos < input.len && (input[pos] == '+' || input[pos] == '-')) pos += 1;
        if (consumeDecDigits(input, &pos) == 0) {
            return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
        }
        const num_str = input[0..pos];
        const fkind = consumeFloatSuffix(input, &pos);
        return ConsumeResult{ token: .Number(parseDecFloat(num_str, fkind)), rest: input[pos..] };
    }

    if (consumed > 1 && is_first_zero) {
        return ConsumeResult{ token: .Number(.Err(.Invalid)), rest: input[pos..] };
    }

    const digits = input[0..pos];
    const suffix = consumeGeneralSuffix(input, &pos);
    let num_res: NumberResult = .Err(.Invalid);
    if (suffix == null) {
        num_res = parseInt(digits, null, 10);
    } else {
        switch (suffix.?) {
            .Int(ik) => { num_res = parseInt(digits, ik, 10); },
            .Float(fk) => { num_res = parseDecFloat(digits, fk); },
        }
    }
    return ConsumeResult{ token: .Number(num_res), rest: input[pos..] };
}

// ============================================================================
// Character Classification & UTF-8 Decoding
// ============================================================================

struct DecodedChar { cp: u21, len: usize }

fn decodeUtf8First(input: string): DecodedChar? {
    if (input.len == 0) return null;
    const b0 = input[0];
    if (b0 < 0x80) return DecodedChar{ cp: u21(b0), len: 1 };
    const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch return DecodedChar{ cp: 0xFFFD, len: 1 };
    if (usize(seq_len) > input.len) return DecodedChar{ cp: 0xFFFD, len: 1 };
    const cp = std.unicode.utf8Decode(input[0..usize(seq_len)]) catch return DecodedChar{ cp: 0xFFFD, len: 1 };
    return DecodedChar{ cp: cp, len: usize(seq_len) };
}

/// Returns whether a codepoint is a WGSL line-break / comment end.
pub fn isCommentEnd(c: u21): bool {
    return (c >= 0x000A && c <= 0x000D) || c == 0x0085 || c == 0x2028 || c == 0x2029;
}

/// Returns whether a codepoint is WGSL blankspace (Unicode Pattern_White_Space).
pub fn isBlankspace(c: u21): bool {
    return c == 0x0020 || (c >= 0x0009 && c <= 0x000D) || c == 0x0085
        || c == 0x200E || c == 0x200F || c == 0x2028 || c == 0x2029;
}

/// Returns whether a codepoint can start a WGSL identifier (`_` or XID_Start).
pub fn isWordStart(c: u21): bool {
    if (c < 0x80) return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (isBlankspace(c)) return false;
    return c >= 0x00AA && c != 0x00B5 && c != 0x00D7 && c != 0x00F7 && c <= 0xE01EF;
}

/// Returns whether a codepoint can continue a WGSL identifier (XID_Continue).
pub fn isWordPart(c: u21): bool {
    if (c < 0x80) return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (isBlankspace(c)) return false;
    return c >= 0x00AA && c != 0x00D7 && c != 0x00F7 && c <= 0xE01EF;
}

fn consumeBlankspace(input: string): string {
    let pos: usize = 0;
    while (pos < input.len) {
        const dc = decodeUtf8First(input[pos..]);
        if (dc == null || !isBlankspace(dc.?.cp)) break;
        pos += dc.?.len;
    }
    return input[pos..];
}

fn findStringLiteralEnd(input: string): usize? {
    let escaped = false;
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (escaped) { escaped = false; }
        else if (b == '\\') { escaped = true; }
        else if (b == '"') { return i; }
        i += 1;
    }
    return null;
}

// ============================================================================
// Single-Token Consumption & Template List Discovery
// ============================================================================

enum BlockCommentType: u8 { Normal = 0, Doc = 1, ModuleDoc = 2 }

/// Consumes a single raw token from the start of `input`.
fn consumeToken(input: string, waiting_for_template_end: bool, ignore_doc_comments: bool): ConsumeResult {
    const first_opt = decodeUtf8First(input);
    if (first_opt == null) return ConsumeResult{ token: .End, rest: "" };
    const first = first_opt.?;
    const cur = first.cp;
    const after_first = input[first.len..];

    if (cur == '"') {
        if (end_idx := findStringLiteralEnd(after_first)) {
            return ConsumeResult{ token: .String(after_first[0..end_idx]), rest: after_first[end_idx + 1..] };
        }
        return ConsumeResult{ token: .Unknown('"'), rest: after_first };
    }
    if (cur == ':' || cur == ';' || cur == ',') {
        return ConsumeResult{ token: .Separator(u8(cur)), rest: after_first };
    }
    if (cur == '.') {
        if (after_first.len > 0 && isDecDigit(after_first[0])) return consumeNumber(input);
        return ConsumeResult{ token: .Separator('.'), rest: after_first };
    }
    if (cur == '@') return ConsumeResult{ token: .Attribute, rest: after_first };
    if (cur == '(' || cur == ')' || cur == '{' || cur == '}' || cur == '[' || cur == ']') {
        return ConsumeResult{ token: .Paren(u8(cur)), rest: after_first };
    }
    if (cur == '<' || cur == '>') {
        const cur_b: u8 = u8(cur);
        if (cur_b == '>' && waiting_for_template_end) {
            return ConsumeResult{ token: .TemplateArgsEnd, rest: after_first };
        }
        if (after_first.len > 0) {
            const next_b = after_first[0];
            if (next_b == '=') return ConsumeResult{ token: .LogicalOperation(cur_b), rest: after_first[1..] };
            if (next_b == cur_b) {
                const after_second = after_first[1..];
                if (after_second.len > 0 && after_second[0] == '=') {
                    return ConsumeResult{ token: .AssignmentOperation(cur_b), rest: after_second[1..] };
                }
                return ConsumeResult{ token: .ShiftOperation(cur_b), rest: after_second };
            }
        }
        return ConsumeResult{ token: .Paren(cur_b), rest: after_first };
    }
    if (cur >= '0' && cur <= '9') return consumeNumber(input);

    if (cur == '/') {
        if (after_first.len > 0) {
            const next_b = after_first[0];
            if (next_b == '/') {
                let pos: usize = 2;
                let doc_end: usize = input.len;
                let rest_start: usize = input.len;
                while (pos < input.len) {
                    const dc = decodeUtf8First(input[pos..]);
                    if (dc == null) break;
                    if (isCommentEnd(dc.?.cp)) {
                        doc_end = pos;
                        rest_start = pos + dc.?.len;
                        break;
                    }
                    pos += dc.?.len;
                }
                if (!ignore_doc_comments && input.len >= 3) {
                    if (input[2] == '/') return ConsumeResult{ token: .DocComment(input[0..doc_end]), rest: input[rest_start..] };
                    if (input[2] == '!') return ConsumeResult{ token: .ModuleDocComment(input[0..doc_end]), rest: input[rest_start..] };
                }
                return ConsumeResult{ token: .Trivia, rest: input[rest_start..] };
            }
            if (next_b == '*') {
                let pos: usize = 2;
                let ctype: BlockCommentType = .Normal;
                if (!ignore_doc_comments && pos < input.len) {
                    if (input[pos] == '*') ctype = .Doc;
                    else if (input[pos] == '!') ctype = .ModuleDoc;
                }
                let depth: usize = 1;
                let prev: u8? = null;
                if (pos < input.len) { prev = input[pos]; pos += 1; }
                while (pos < input.len) {
                    const c = input[pos];
                    pos += 1;
                    if (prev != null && prev.? == '*' && c == '/') {
                        prev = null;
                        depth -= 1;
                        if (depth == 0) {
                            let tok: Token = .Trivia;
                            switch (ctype) {
                                .Doc => { tok = .DocComment(input[0..pos]); },
                                .ModuleDoc => { tok = .ModuleDocComment(input[0..pos]); },
                                .Normal => { tok = .Trivia; },
                            }
                            return ConsumeResult{ token: tok, rest: input[pos..] };
                        }
                    } else if (prev != null && prev.? == '/' && c == '*') {
                        prev = null;
                        depth += 1;
                    } else {
                        prev = c;
                    }
                }
                return ConsumeResult{ token: .UnterminatedBlockComment(input), rest: "" };
            }
            if (next_b == '=') return ConsumeResult{ token: .AssignmentOperation('/'), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation('/'), rest: after_first };
    }

    if (cur == '-') {
        if (after_first.len > 0) {
            if (after_first[0] == '>') return ConsumeResult{ token: .Arrow, rest: after_first[1..] };
            if (after_first[0] == '-') return ConsumeResult{ token: .DecrementOperation, rest: after_first[1..] };
            if (after_first[0] == '=') return ConsumeResult{ token: .AssignmentOperation('-'), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation('-'), rest: after_first };
    }
    if (cur == '+') {
        if (after_first.len > 0) {
            if (after_first[0] == '+') return ConsumeResult{ token: .IncrementOperation, rest: after_first[1..] };
            if (after_first[0] == '=') return ConsumeResult{ token: .AssignmentOperation('+'), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation('+'), rest: after_first };
    }
    if (cur == '*' || cur == '%' || cur == '^') {
        const cur_b: u8 = u8(cur);
        if (after_first.len > 0 && after_first[0] == '=') {
            return ConsumeResult{ token: .AssignmentOperation(cur_b), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation(cur_b), rest: after_first };
    }
    if (cur == '~') return ConsumeResult{ token: .Operation('~'), rest: after_first };
    if (cur == '=' || cur == '!') {
        const cur_b: u8 = u8(cur);
        if (after_first.len > 0 && after_first[0] == '=') {
            return ConsumeResult{ token: .LogicalOperation(cur_b), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation(cur_b), rest: after_first };
    }
    if (cur == '&' || cur == '|') {
        const cur_b: u8 = u8(cur);
        if (after_first.len > 0) {
            if (after_first[0] == cur_b) return ConsumeResult{ token: .LogicalOperation(cur_b), rest: after_first[1..] };
            if (after_first[0] == '=') return ConsumeResult{ token: .AssignmentOperation(cur_b), rest: after_first[1..] };
        }
        return ConsumeResult{ token: .Operation(cur_b), rest: after_first };
    }
    if (isBlankspace(cur)) return ConsumeResult{ token: .Trivia, rest: consumeBlankspace(input) };
    if (isWordStart(cur)) {
        let pos: usize = first.len;
        while (pos < input.len) {
            const dc = decodeUtf8First(input[pos..]);
            if (dc == null || !isWordPart(dc.?.cp)) break;
            pos += dc.?.len;
        }
        return ConsumeResult{ token: .Word(input[0..pos]), rest: input[pos..] };
    }
    return ConsumeResult{ token: .Unknown(cur), rest: after_first };
}

fn popPendingUntil(pending: *std.ArrayListUnmanaged(UnclosedCandidate), depth: usize) {
    while (pending.items.len > 0 && pending.items[pending.items.len - 1].depth >= depth) {
        * = pending.pop();
    }
}

/// Applies WGSL's template list discovery algorithm to refill `tokens` (stored in reverse order).
fn discoverTemplateLists(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayListUnmanaged(BufferedToken),
    source: string,
    start_input: string,
    ignore_doc_comments: bool,
): void! {
    let input = start_input;
    let looking_for_template_start = false;
    let pending = std.ArrayListUnmanaged(UnclosedCandidate).empty;
    defer pending.deinit(allocator);
    let depth: usize = 0;

    while (true) {
        const waiting_for_template_end = pending.items.len > 0 && pending.items[pending.items.len - 1].depth == depth;
        const cr = consumeToken(input, waiting_for_template_end, ignore_doc_comments);
        const span = Span.fromRange(source.len - input.len, source.len - cr.rest.len);

        try tokens.append(allocator, BufferedToken{
            token_span: TokenSpan.new(cr.token, span),
            rest: cr.rest,
        });
        input = cr.rest;

        let should_break = false;
        let should_continue = false;
        switch (cr.token) {
            .Word => { looking_for_template_start = true; should_continue = true; },
            .Trivia | .DocComment | .ModuleDocComment => { if (looking_for_template_start) should_continue = true; },
            .Paren(c) => {
                if (c == '<' && looking_for_template_start) {
                    try pending.append(allocator, UnclosedCandidate{ index: tokens.items.len - 1, depth: depth });
                } else if (c == '(' || c == '[') {
                    depth += 1;
                } else if (c == ')' || c == ']') {
                    popPendingUntil(&pending, depth);
                    if (depth > 0) depth -= 1;
                } else if (c == '{') {
                    pending.clearRetainingCapacity();
                    depth = 0;
                }
            },
            .TemplateArgsEnd => {
                if (candidate := pending.pop()) {
                    tokens.items[candidate.index].token_span.token = .TemplateArgsStart;
                }
            },
            .Operation(c) => {
                if (c == '=') { pending.clearRetainingCapacity(); depth = 0; }
            },
            .Separator(c) => {
                if (c == ':' || c == ';') { pending.clearRetainingCapacity(); depth = 0; }
            },
            .LogicalOperation(c) => {
                if (c == '&' || c == '|') popPendingUntil(&pending, depth);
            },
            .End => { should_break = true; },
            else => {},
        }

        if (should_break) break;
        if (should_continue) continue;
        looking_for_template_start = false;
        if (pending.items.len == 0) break;
    }

    std.mem.reverse(BufferedToken, tokens.items);
}

// ============================================================================
// Lexer
// ============================================================================

/// Result of `Lexer.nextIdentWithSpan`.
pub struct IdentSpan { word: string, span: Span }

/// WGSL streaming lexer with template list disambiguation, doc comment collection,
/// lookahead buffering, and rich error recording.
pub struct Lexer {
    allocator: std.mem.Allocator,
    input: string,
    source: string,
    last_end_offset: usize,
    tokens: std.ArrayListUnmanaged(BufferedToken),
    ignore_doc_comments: bool,
    enable_extensions: EnableExtensions,
    last_error: WgslError?,

    static fn init(allocator: std.mem.Allocator, source: string, ignore_doc_comments: bool): Lexer {
        return Lexer{
            allocator: allocator,
            input: source,
            source: source,
            last_end_offset: 0,
            tokens: std.ArrayListUnmanaged(BufferedToken).empty,
            ignore_doc_comments: ignore_doc_comments,
            enable_extensions: EnableExtensions.empty(),
            last_error: null,
        };
    }

    fn deinit(*_) { _.tokens.deinit(_.allocator); }

    fn fail(*_, err: WgslError): anyerror {
        _.last_error = err;
        return error.WgslParseError;
    }

    fn takeError(*_): WgslError? {
        const e = _.last_error;
        _.last_error = null;
        return e;
    }

    fn requireEnableExtension(*_, extension: ImplementedEnableExtension, span: Span): void! {
        if (!_.enable_extensions.contains(extension)) {
            return _.fail(.EnableExtensionNotEnabled { kind: .Implemented(extension), span: span });
        }
    }

    fn currentByteOffset(): usize { return _.source.len - _.input.len; }

    fn startByteOffset(*_): usize {
        if (_.tokens.items.len > 0) {
            return usize(_.tokens.items[_.tokens.items.len - 1].token_span.span.start);
        }
        while (true) {
            const cr = consumeToken(_.input, false, true);
            if (cr.token.isTrivia()) { _.input = cr.rest; }
            else { return _.currentByteOffset(); }
        }
    }

    fn accumulateModuleDocComments(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged(string)! {
        let docs = std.ArrayListUnmanaged(string).empty;
        errdefer docs.deinit(allocator);
        while (true) {
            _.input = consumeBlankspace(_.input);
            const cr = consumeToken(_.input, false, _.ignore_doc_comments);
            switch (cr.token) {
                .ModuleDocComment(doc) => { _.input = cr.rest; try docs.append(allocator, doc); },
                else => break,
            }
        }
        return docs;
    }

    fn accumulateDocComments(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged(string)! {
        let docs = std.ArrayListUnmanaged(string).empty;
        errdefer docs.deinit(allocator);
        while (true) {
            _.input = consumeBlankspace(_.input);
            const cr = consumeToken(_.input, false, _.ignore_doc_comments);
            switch (cr.token) {
                .DocComment(doc) => { _.input = cr.rest; try docs.append(allocator, doc); },
                else => break,
            }
        }
        return docs;
    }

    fn spanFrom(offset: usize): Span { return Span.fromRange(offset, _.last_end_offset); }
    fn spanWithStart(span: Span): Span { return span.until(Span.fromRange(0, _.last_end_offset)); }

    fn next(*_): TokenSpan! { return _.nextImpl(true); }
    fn nextWithUnignoredDocComments(*_): TokenSpan! { return _.nextImpl(false); }

    fn nextImpl(*_, ignore_doc_comments: bool): TokenSpan! {
        while (true) {
            if (_.tokens.items.len == 0) {
                try discoverTemplateLists(_.allocator, &_.tokens, _.source, _.input, ignore_doc_comments || _.ignore_doc_comments);
            }
            const popped = _.tokens.pop();
            if (popped == null) return TokenSpan.new(.End, Span.fromRange(_.source.len, _.source.len));
            const entry = popped.?;
            _.input = entry.rest;
            _.last_end_offset = _.currentByteOffset();
            if (!entry.token_span.token.isTrivia()) return entry.token_span;
        }
    }

    fn peek(*_): TokenSpan! {
        const saved_input = _.input;
        const saved_end = _.last_end_offset;
        const ts = try _.next();
        try _.tokens.append(_.allocator, BufferedToken{ token_span: ts, rest: _.input });
        _.input = saved_input;
        _.last_end_offset = saved_end;
        return ts;
    }

    fn nextIf(*_, what: Token): bool! {
        const saved_input = _.input;
        const saved_end = _.last_end_offset;
        const ts = try _.next();
        if (ts.token.eql(what)) return true;
        try _.tokens.append(_.allocator, BufferedToken{ token_span: ts, rest: _.input });
        _.input = saved_input;
        _.last_end_offset = saved_end;
        return false;
    }

    fn expectSpan(*_, expected: Token): Span! {
        const ts = try _.next();
        if (ts.token.eql(expected)) return ts.span;
        return _.fail(.Unexpected { span: ts.span, expected: expected.toExpected() });
    }

    fn expect(*_, expected: Token): void! { * = try _.expectSpan(expected); }

    fn nextIdentWithSpan(*_): IdentSpan! {
        const ts = try _.next();
        let word: string = "";
        switch (ts.token) {
            .Word(w) => { word = w; },
            else => return _.fail(.Unexpected { span: ts.span, expected: .Identifier }),
        }
        if (std.mem.eql(u8, word, "_")) return _.fail(.InvalidIdentifierUnderscore(ts.span));
        if (std.mem.startsWith(u8, word, "__")) return _.fail(.ReservedIdentifierPrefix(ts.span));
        return IdentSpan{ word: word, span: ts.span };
    }

    fn nextIdent(*_): Ident! {
        const is = try _.nextIdentWithSpan();
        if (isWgslReserved(is.word)) return _.fail(.ReservedKeyword(is.span));
        return Ident.new(is.word, is.span);
    }

    fn openArguments(*_): void! { try _.expect(.Paren('(')); }

    fn nextArgument(*_): bool! {
        const close_paren: Token = .Paren(')');
        if (try _.nextIf(.Separator(','))) return !(try _.nextIf(close_paren));
        try _.expect(close_paren);
        return false;
    }
}

// ============================================================================
// Directive Parsing Helpers (enable / requires)
// ============================================================================

/// Validates a single `enable` extension identifier against `capabilities` and records it in `enabled`.
pub fn applyEnableExtension(
    lexer: *Lexer,
    enabled: *EnableExtensions,
    ident: string,
    span: Span,
    capabilities: Capabilities,
): void! {
    const ext_opt = EnableExtension.fromIdent(ident);
    if (ext_opt == null) return lexer.fail(.UnknownEnableExtension { span: span, name: ident });
    const ext = ext_opt.?;
    let impl_ext: ImplementedEnableExtension = .F16;
    switch (ext) {
        .Implemented(e) => { impl_ext = e; },
        .Unimplemented(u) => return lexer.fail(.EnableExtensionNotYetImplemented { kind: u, span: span }),
    }
    if (!capabilities.intersects(enableExtensionCapability(impl_ext))) {
        return lexer.fail(.EnableExtensionNotSupported { kind: ext, span: span });
    }
    enabled.add(impl_ext);
}

/// Validates a single `requires` language extension identifier.
pub fn validateLanguageExtension(lexer: *Lexer, ident: string, span: Span): void! {
    const ext_opt = LanguageExtension.fromIdent(ident);
    if (ext_opt == null) return lexer.fail(.UnknownLanguageExtension { span: span, name: ident });
    switch (ext_opt.?) {
        .Implemented => {},
        .Unimplemented(u) => return lexer.fail(.LanguageExtensionNotYetImplemented { kind: u, span: span }),
    }
}
