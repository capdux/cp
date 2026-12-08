// packages/chumsky/src/number.cp — Binary & textual numeric parsers (chumsky::number)
// Faithful port of chumsky@0.14.2 src/number.rs with big/little/native endianness and ASCII numeric literals.

const std = @import("std");
import { isDigit, isHexDigit } from "cap:ascii";
import { RichPattern } from "./error.cp";
import { ParseValue } from "./extra.cp";
import { InputRef } from "./input.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    OptParseValue,
    BinaryEndian,
    BinaryNumKind,
    isDigitInRadix,
} from "./parser_core.cp";

/// Marker label for binary number expectation (`chumsky::number::ExpectedNumber`).
pub struct ExpectedNumber {
    kind: BinaryNumKind = .U32,
    endian: BinaryEndian = .Big,

    static fn init(kind: BinaryNumKind, endian: BinaryEndian): ExpectedNumber {
        return ExpectedNumber{ kind: kind, endian: endian };
    }

    fn byteWidth(): usize {
        return switch (_.kind) {
            .U8, .I8 => 1,
            .U16, .I16 => 2,
            .U32, .I32, .F32 => 4,
            .U64, .I64, .F64 => 8,
        };
    }

    fn toRichPattern(): RichPattern {
        return RichPattern.label("number");
    }
}

/// Binary number parser descriptor (`chumsky::number::Number`).
pub struct NumberParser {
    parser: Parser,
    endian: BinaryEndian,
    kind: BinaryNumKind,

    static fn init(engine: *ParserEngine, endian: BinaryEndian, kind: BinaryNumKind): NumberParser! {
        const id = try engine.addNode(ParserNode{
            kind: .BinaryNumber,
            name: "number",
            endian: endian,
            num_kind: kind,
        });
        return NumberParser{
            parser: engine.parserOf(id),
            endian: endian,
            kind: kind,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn byteWidth(): usize {
        return ExpectedNumber.init(_.kind, _.endian).byteWidth();
    }
}

/// Generic binary number parser constructor (`chumsky::number::int` / `number`).
pub fn binaryNumber(engine: *ParserEngine, endian: BinaryEndian, kind: BinaryNumKind): Parser! {
    const np = try NumberParser.init(engine, endian, kind);
    return np.asParser();
}

// --- Big-endian binary number parsers ---

pub fn beU8(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .U8); }
pub fn beI8(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .I8); }
pub fn beU16(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .U16); }
pub fn beI16(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .I16); }
pub fn beU32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .U32); }
pub fn beI32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .I32); }
pub fn beU64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .U64); }
pub fn beI64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .I64); }
pub fn beF32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .F32); }
pub fn beF64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Big, .F64); }

// --- Little-endian binary number parsers ---

pub fn leU8(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .U8); }
pub fn leI8(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .I8); }
pub fn leU16(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .U16); }
pub fn leI16(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .I16); }
pub fn leU32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .U32); }
pub fn leI32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .I32); }
pub fn leU64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .U64); }
pub fn leI64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .I64); }
pub fn leF32(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .F32); }
pub fn leF64(engine: *ParserEngine): Parser! { return binaryNumber(engine, .Little, .F64); }

// --- Textual signed integer & floating-point literal parsers ---

/// Parse a signed base-10 integer literal (`-?[0-9]+`) returning `ParseValue.Int`.
pub fn signedInt(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "signed_int",
        custom_cb: evalSignedInt,
    });
    return engine.parserOf(id);
}

fn evalSignedInt(inp: *InputRef): OptParseValue ! anyerror {
    const cp = try inp.save();
    const start_c = inp.cursor;
    if (b := inp.peekByte()) {
        if (b == '-' || b == '+') {
            * = try inp.nextByte();
        }
    }
    let digits_seen: usize = 0;
    while (b := inp.peekByte()) {
        if (isDigit(b)) {
            * = try inp.nextByte();
            digits_seen += 1;
        } else {
            break;
        }
    }
    if (digits_seen == 0) {
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.label("signed integer"));
        return OptParseValue.none();
    }
    if (inp.mode == .Check) return OptParseValue.some(.Unit);
    const slice = inp.sliceSince(start_c);
    const val = std.fmt.parseInt(i64, slice, 10) catch {
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.label("signed integer"));
        return OptParseValue.none();
    };
    return OptParseValue.some(.Int(val));
}

/// Parse an IEEE-754 decimal floating-point literal (`-?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?`) returning `ParseValue.Float`.
pub fn floatLiteral(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "float_literal",
        custom_cb: evalFloatLiteral,
    });
    return engine.parserOf(id);
}

fn evalFloatLiteral(inp: *InputRef): OptParseValue ! anyerror {
    const cp = try inp.save();
    const start_c = inp.cursor;
    if (b := inp.peekByte()) {
        if (b == '-' || b == '+') {
            * = try inp.nextByte();
        }
    }
    let int_digits: usize = 0;
    while (b := inp.peekByte()) {
        if (isDigit(b)) {
            * = try inp.nextByte();
            int_digits += 1;
        } else {
            break;
        }
    }
    if (int_digits == 0) {
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.label("float"));
        return OptParseValue.none();
    }
    // Optional fractional part
    if (b := inp.peekByte()) {
        if (b == '.') {
            const dot_cp = try inp.save();
            * = try inp.nextByte();
            let frac_digits: usize = 0;
            while (b2 := inp.peekByte()) {
                if (isDigit(b2)) {
                    * = try inp.nextByte();
                    frac_digits += 1;
                } else {
                    break;
                }
            }
            if (frac_digits == 0) {
                try inp.rewind(dot_cp);
            }
        }
    }
    // Optional exponent part
    if (b := inp.peekByte()) {
        if (b == 'e' || b == 'E') {
            const exp_cp = try inp.save();
            * = try inp.nextByte();
            if (sb := inp.peekByte()) {
                if (sb == '+' || sb == '-') {
                    * = try inp.nextByte();
                }
            }
            let exp_digits: usize = 0;
            while (b2 := inp.peekByte()) {
                if (isDigit(b2)) {
                    * = try inp.nextByte();
                    exp_digits += 1;
                } else {
                    break;
                }
            }
            if (exp_digits == 0) {
                try inp.rewind(exp_cp);
            }
        }
    }
    if (inp.mode == .Check) return OptParseValue.some(.Unit);
    const slice = inp.sliceSince(start_c);
    const val = std.fmt.parseFloat(f64, slice) catch {
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.label("float"));
        return OptParseValue.none();
    };
    return OptParseValue.some(.Float(val));
}

/// Parse a `0x...` hexadecimal integer literal returning `ParseValue.UInt`.
pub fn hexLiteral(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "hex_literal",
        custom_cb: evalHexLiteral,
    });
    return engine.parserOf(id);
}

fn evalHexLiteral(inp: *InputRef): OptParseValue ! anyerror {
    const cp = try inp.save();
    const rem = inp.remaining();
    if (rem.len < 3 || rem[0] != '0' || (rem[1] != 'x' && rem[1] != 'X')) {
        try inp.addExpectedError(RichPattern.label("hex integer"));
        return OptParseValue.none();
    }
    inp.skip(2);
    const digits_start = inp.cursor;
    let count: usize = 0;
    while (b := inp.peekByte()) {
        if (isHexDigit(b)) {
            * = try inp.nextByte();
            count += 1;
        } else {
            break;
        }
    }
    if (count == 0) {
        try inp.rewind(cp);
        try inp.addExpectedError(RichPattern.label("hex digit"));
        return OptParseValue.none();
    }
    if (inp.mode == .Check) return OptParseValue.some(.Unit);
    const val = std.fmt.parseInt(u64, inp.sliceSince(digits_start), 16) catch {
        try inp.rewind(cp);
        return OptParseValue.none();
    };
    return OptParseValue.some(.UInt(val));
}
