// PostScript Type 1 (PFA / PFB) & CID-keyed Type 1 (CIDFontType 0) parser,
// eexec / CharString decryptors, PostScript lexical tokenizer,
// Type 1 CharString evaluator, and CIDMap/FDArray reader.
//
// Ported from `read_fonts::ps::{type1, type1::cid}` (crates.io/read-fonts@0.47.0).

const std = @import("std");
import { FontData, Cursor, ReadError, Limits } from "../font_data.cp";
import {
    Fixed,
    F2Dot14,
    GlyphId,
    GlyphId16,
    BoundingBoxF32,
    PointF32,
    MatrixF32,
    readBeU16,
    readBeU32,
} from "../../../font-types/src/index.cp";
import {
    PsError,
    PredefinedEncoding,
    predefinedEncodingName,
    BlueValuesArray,
    StemSnapArray,
    DEFAULT_CFF_FONT_MATRIX,
} from "./cff_core.cp";
import {
    CharStringCommand,
    CharStringCommandKind,
    CharStringSink,
} from "./charstring.cp";

const EMPTY_BYTES: []const u8 = "";

// ============================================================================
// PFB (Printer Font Binary) Section Parser
// ============================================================================

/// Kind of segment in an Adobe PFB container.
pub enum PfbSectionKind {
    Ascii,
    Binary,
    Eof,
}

/// A single decoded PFB segment.
pub struct PfbSection {
    pub kind: PfbSectionKind;
    pub data: []const u8;
    pub offset: usize;
}

/// Streaming parser for Adobe Printer Font Binary (`.pfb`) containers.
///
/// Each segment begins with `0x80`, followed by a 1-byte type (`1` = ASCII,
/// `2` = Binary, `3` = EOF). For types `1` and `2`, a 4-byte little-endian
/// length follows immediately before the segment payload.
pub struct PfbParser {
    pub bytes: []const u8;
    pub pos: usize;
    pub reachedEof: bool;

    pub static fn new(bytes: []const u8): PfbParser {
        return PfbParser {
            bytes: bytes,
            pos: 0,
            reachedEof: false,
        };
    }

    /// Returns `true` if `bytes` begins with a valid PFB `0x80` segment marker.
    pub static fn isPfb(bytes: []const u8): bool {
        return bytes.len >= 6 && bytes[0] == 0x80 && (bytes[1] == 1 || bytes[1] == 2);
    }

    /// Reads the next `PfbSection`, or `null` once EOF has been reached.
    pub fn next(*_): PfbSection?! {
        if (_.reachedEof || _.pos >= _.bytes.len) {
            return null;
        }
        if (_.pos + 2 > _.bytes.len) {
            return PsError.InvalidPfb;
        }
        if (_.bytes[_.pos] != 0x80) {
            return PsError.InvalidPfb;
        }
        const segType = _.bytes[_.pos + 1];
        if (segType == 3) {
            _.pos += 2;
            _.reachedEof = true;
            return PfbSection {
                kind: PfbSectionKind.Eof,
                data: EMPTY_BYTES,
                offset: _.pos,
            };
        }
        if (segType != 1 && segType != 2) {
            return PsError.InvalidPfb;
        }
        if (_.pos + 6 > _.bytes.len) {
            return PsError.InvalidPfb;
        }
        const segLen: usize = @as(usize, _.bytes[_.pos + 2])
            | (@as(usize, _.bytes[_.pos + 3]) << 8)
            | (@as(usize, _.bytes[_.pos + 4]) << 16)
            | (@as(usize, _.bytes[_.pos + 5]) << 24);
        const payloadStart = _.pos + 6;
        if (segLen > _.bytes.len - payloadStart) {
            return PsError.InvalidPfb;
        }
        const payloadEnd = payloadStart + segLen;
        _.pos = payloadEnd;
        const kind = if (segType == 1) PfbSectionKind.Ascii else PfbSectionKind.Binary;
        return PfbSection {
            kind: kind,
            data: _.bytes[payloadStart..payloadEnd],
            offset: payloadStart,
        };
    }
}

// ============================================================================
// Adobe Type 1 Ciphers: EexecDecryptor (r=55665) & CharStringDecryptor (r=4330)
// ============================================================================

/// Standard Adobe Type 1 cipher constants.
pub const TYPE1_C1: u16 = 52845;
pub const TYPE1_C2: u16 = 22719;
pub const EEXEC_INITIAL_KEY: u16 = 55665;
pub const CHARSTRING_INITIAL_KEY: u16 = 4330;

fn hexNibble(b: u8): u8? {
    if (b >= '0' && b <= '9') { return b - '0'; }
    if (b >= 'A' && b <= 'F') { return b - 'A' + 10; }
    if (b >= 'a' && b <= 'f') { return b - 'a' + 10; }
    return null;
}

fn isPsWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == 0x0C || b == 0x00;
}

/// Adobe Type 1 `eexec` stream decryptor (`r = 55665, c1 = 52845, c2 = 22719`).
pub struct EexecDecryptor {
    pub state: u16;
    pub skipRemaining: usize;

    pub static fn init(skipBytes: usize): EexecDecryptor {
        return EexecDecryptor {
            state: EEXEC_INITIAL_KEY,
            skipRemaining: skipBytes,
        };
    }

    pub static fn defaultInit(): EexecDecryptor {
        return EexecDecryptor.init(4);
    }

    /// Encrypts a single plaintext byte and updates the 16-bit cipher state.
    pub fn encryptByte(*_, plainByte: u8): u8 {
        const cipher: u8 = plainByte ^ @as(u8, @intCast(_.state >> 8));
        _.state = (@as(u16, cipher) +% _.state) *% TYPE1_C1 +% TYPE1_C2;
        return cipher;
    }

    /// Decrypts a single ciphertext byte and updates the 16-bit cipher state.
    pub fn decryptByte(*_, cipherByte: u8): u8 {
        const plain: u8 = cipherByte ^ @as(u8, @intCast(_.state >> 8));
        _.state = (@as(u16, cipherByte) +% _.state) *% TYPE1_C1 +% TYPE1_C2;
        return plain;
    }

    /// Detects whether an `eexec` payload is ASCII-hex encoded (PFA) vs raw binary (PFB).
    ///
    /// Per the Type 1 spec, if the first 4 non-whitespace bytes are all valid hex digits,
    /// the eexec stream is ASCII-hex encoded.
    pub static fn isAsciiHex(input: []const u8): bool {
        let count: usize = 0;
        let i: usize = 0;
        while (i < input.len && count < 4) {
            const b = input[i];
            if (isPsWhitespace(b)) {
                i += 1;
                continue;
            }
            if (hexNibble(b) == null) {
                return false;
            }
            count += 1;
            i += 1;
        }
        return count == 4;
    }

    /// Decrypts an entire binary or ASCII-hex `eexec` stream into a newly allocated buffer.
    pub fn decryptAll(*_, allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        if (EexecDecryptor.isAsciiHex(input)) {
            let haveHigh = false;
            let highNib: u8 = 0;
            let i: usize = 0;
            while (i < input.len) {
                const b = input[i];
                i += 1;
                if (isPsWhitespace(b)) { continue; }
                const nib = hexNibble(b) orelse break;
                if (!haveHigh) {
                    highNib = nib;
                    haveHigh = true;
                } else {
                    const cipherByte: u8 = (highNib << 4) | nib;
                    haveHigh = false;
                    const plain = _.decryptByte(cipherByte);
                    if (_.skipRemaining > 0) {
                        _.skipRemaining -= 1;
                    } else {
                        out.append(allocator, plain) catch return PsError.OutOfMemory;
                    }
                }
            }
        } else {
            let i: usize = 0;
            while (i < input.len) {
                const plain = _.decryptByte(input[i]);
                if (_.skipRemaining > 0) {
                    _.skipRemaining -= 1;
                } else {
                    out.append(allocator, plain) catch return PsError.OutOfMemory;
                }
                i += 1;
            }
        }

        return out.toOwnedSlice(allocator) catch return PsError.OutOfMemory;
    }

    /// Decrypts `input` into a caller-supplied buffer `dst`, returning the number of plaintext bytes written.
    pub fn decryptInto(*_, input: []const u8, dst: *[]u8): usize {
        let written: usize = 0;
        let i: usize = 0;
        while (i < input.len) {
            const plain = _.decryptByte(input[i]);
            if (_.skipRemaining > 0) {
                _.skipRemaining -= 1;
            } else if (written < dst.*.len) {
                dst.*[written] = plain;
                written += 1;
            }
            i += 1;
        }
        return written;
    }
}

/// Adobe Type 1 CharString / Subr decryptor (`r = 4330, c1 = 52845, c2 = 22719`).
pub struct CharStringDecryptor {
    pub state: u16;
    pub lenIV: i32;

    pub static fn init(lenIV: i32): CharStringDecryptor {
        return CharStringDecryptor {
            state: CHARSTRING_INITIAL_KEY,
            lenIV: lenIV,
        };
    }

    pub static fn defaultInit(): CharStringDecryptor {
        return CharStringDecryptor.init(4);
    }

    pub fn decryptByte(*_, cipherByte: u8): u8 {
        const plain: u8 = cipherByte ^ @as(u8, @intCast(_.state >> 8));
        _.state = (@as(u16, cipherByte) +% _.state) *% TYPE1_C1 +% TYPE1_C2;
        return plain;
    }

    /// Decrypts a Type 1 CharString or Subr into a caller-provided slice `dst`.
    ///
    /// If `lenIV < 0`, the charstring is unencrypted and copied verbatim.
    pub fn decryptInto(*_, input: []const u8, dst: *[]u8): usize {
        if (_.lenIV < 0) {
            const n = if (input.len < dst.*.len) input.len else dst.*.len;
            let i: usize = 0;
            while (i < n) {
                dst.*[i] = input[i];
                i += 1;
            }
            return n;
        }
        let skip: usize = @intCast(_.lenIV);
        let written: usize = 0;
        let i: usize = 0;
        while (i < input.len) {
            const plain = _.decryptByte(input[i]);
            if (skip > 0) {
                skip -= 1;
            } else if (written < dst.*.len) {
                dst.*[written] = plain;
                written += 1;
            }
            i += 1;
        }
        return written;
    }

    /// Decrypts a Type 1 CharString or Subr into an owned allocation.
    pub fn decryptAll(*_, allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
        if (_.lenIV < 0) {
            let buf = allocator.alloc(u8, input.len) catch return PsError.OutOfMemory;
            let i: usize = 0;
            while (i < input.len) {
                buf[i] = input[i];
                i += 1;
            }
            return buf;
        }
        const skip: usize = @intCast(_.lenIV);
        if (skip >= input.len) {
            return allocator.alloc(u8, 0) catch return PsError.OutOfMemory;
        }
        const outLen = input.len - skip;
        let buf = allocator.alloc(u8, outLen) catch return PsError.OutOfMemory;
        * = _.decryptInto(input, &buf);
        return buf;
    }
}

// ============================================================================
// PostScript Lexical Tokenizer (PsTokenizer)
// ============================================================================

/// Kind of lexical token emitted by `PsTokenizer`.
pub enum PsTokenKind {
    LiteralName,
    Keyword,
    Integer,
    Real,
    String,
    HexString,
    ArrayStart,
    ArrayEnd,
    ProcStart,
    ProcEnd,
    DictStart,
    DictEnd,
}

/// A single lexical token from a PostScript Type 1 / CID text stream.
pub struct PsToken {
    pub kind: PsTokenKind;
    pub text: []const u8;
    pub intVal: i64;
    pub floatVal: f64;
    pub offset: usize;
}

fn isPsDelimiter(b: u8): bool {
    return isPsWhitespace(b)
        || b == '(' || b == ')' || b == '<' || b == '>'
        || b == '[' || b == ']' || b == '{' || b == '}'
        || b == '/' || b == '%';
}

fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}

fn parsePsAsciiNumber(tok: []const u8, outInt: *i64, outFloat: *f64): PsTokenKind? {
    if (tok.len == 0) { return null; }
    let i: usize = 0;
    let neg = false;
    if (tok[0] == '+' || tok[0] == '-') {
        neg = (tok[0] == '-');
        i = 1;
        if (i >= tok.len) { return null; }
    }
    let intPart: i64 = 0;
    let fracPart: f64 = 0.0;
    let fracDiv: f64 = 1.0;
    let hasDigits = false;
    let hasDot = false;
    let hasExp = false;
    let expNeg = false;
    let expVal: i32 = 0;

    while (i < tok.len) {
        const ch = tok[i];
        if (ch >= '0' && ch <= '9') {
            hasDigits = true;
            const d: i64 = @as(i64, ch - '0');
            if (hasExp) {
                if (expVal < 1000) { expVal = expVal * 10 + @as(i32, @intCast(d)); }
            } else if (hasDot) {
                fracDiv *= 10.0;
                fracPart += @as(f64, @floatFromInt(d)) / fracDiv;
            } else {
                if (intPart < 900000000000000000) {
                    intPart = intPart * 10 + d;
                }
            }
            i += 1;
        } else if (ch == '.' && !hasDot && !hasExp) {
            hasDot = true;
            i += 1;
        } else if ((ch == 'e' || ch == 'E') && hasDigits && !hasExp) {
            hasExp = true;
            i += 1;
            if (i < tok.len && (tok[i] == '+' || tok[i] == '-')) {
                expNeg = (tok[i] == '-');
                i += 1;
            }
            if (i >= tok.len || tok[i] < '0' || tok[i] > '9') {
                return null;
            }
        } else {
            return null;
        }
    }

    if (!hasDigits) { return null; }
    if (!hasDot && !hasExp) {
        const signedVal = if (neg) -intPart else intPart;
        outInt.* = signedVal;
        outFloat.* = @floatFromInt(signedVal);
        return PsTokenKind.Integer;
    }

    let val: f64 = @as(f64, @floatFromInt(intPart)) + fracPart;
    if (hasExp) {
        let e = expVal;
        if (expNeg) {
            while (e > 0) {
                val /= 10.0;
                e -= 1;
            }
        } else {
            while (e > 0) {
                val *= 10.0;
                e -= 1;
            }
        }
    }
    if (neg) { val = -val; }
    outInt.* = @intFromFloat(val);
    outFloat.* = val;
    return PsTokenKind.Real;
}

/// Lexical scanner for PostScript Type 1 & CIDFont ASCII streams.
pub struct PsTokenizer {
    pub bytes: []const u8;
    pub pos: usize;

    pub static fn new(bytes: []const u8): PsTokenizer {
        return PsTokenizer { bytes: bytes, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.bytes.len) { return 0; }
        return _.bytes.len - _.pos;
    }

    /// Skips whitespace and `% ... \n` PostScript comments.
    pub fn skipWhitespaceAndComments(*_) {
        while (_.pos < _.bytes.len) {
            const b = _.bytes[_.pos];
            if (isPsWhitespace(b)) {
                _.pos += 1;
                continue;
            }
            if (b == '%') {
                _.pos += 1;
                while (_.pos < _.bytes.len && _.bytes[_.pos] != '\n' && _.bytes[_.pos] != '\r') {
                    _.pos += 1;
                }
                continue;
            }
            break;
        }
    }

    /// Reads exactly `count` raw binary bytes (after a single delimiter byte, used for `RD` / `-|`).
    pub fn readBinaryChunk(*_, count: usize): ([]const u8)! {
        if (_.pos < _.bytes.len && isPsWhitespace(_.bytes[_.pos])) {
            _.pos += 1;
        }
        if (count > _.remaining()) {
            return PsError.UnexpectedEof;
        }
        const slice = _.bytes[_.pos..(_.pos + count)];
        _.pos += count;
        return slice;
    }

    /// Scans the next PostScript token, or returns `null` at EOF.
    pub fn nextToken(*_): PsToken? {
        _.skipWhitespaceAndComments();
        if (_.pos >= _.bytes.len) { return null; }
        const start = _.pos;
        const b = _.bytes[_.pos];

        if (b == '[') {
            _.pos += 1;
            return PsToken { kind: PsTokenKind.ArrayStart, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == ']') {
            _.pos += 1;
            return PsToken { kind: PsTokenKind.ArrayEnd, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '{') {
            _.pos += 1;
            return PsToken { kind: PsTokenKind.ProcStart, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '}') {
            _.pos += 1;
            return PsToken { kind: PsTokenKind.ProcEnd, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '<') {
            if (_.pos + 1 < _.bytes.len && _.bytes[_.pos + 1] == '<') {
                _.pos += 2;
                return PsToken { kind: PsTokenKind.DictStart, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
            }
            _.pos += 1;
            const hexStart = _.pos;
            while (_.pos < _.bytes.len && _.bytes[_.pos] != '>') {
                _.pos += 1;
            }
            const hexEnd = _.pos;
            if (_.pos < _.bytes.len) { _.pos += 1; }
            return PsToken { kind: PsTokenKind.HexString, text: _.bytes[hexStart..hexEnd], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '>' && _.pos + 1 < _.bytes.len && _.bytes[_.pos + 1] == '>') {
            _.pos += 2;
            return PsToken { kind: PsTokenKind.DictEnd, text: _.bytes[start.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '(') {
            _.pos += 1;
            const strStart = _.pos;
            let depth: usize = 1;
            while (_.pos < _.bytes.len && depth > 0) {
                const c = _.bytes[_.pos];
                if (c == '\\' && _.pos + 1 < _.bytes.len) {
                    _.pos += 2;
                    continue;
                }
                if (c == '(') { depth += 1; }
                else if (c == ')') { depth -= 1; }
                _.pos += 1;
            }
            const strEnd = if (_.pos > strStart && _.bytes[_.pos - 1] == ')') _.pos - 1 else _.pos;
            return PsToken { kind: PsTokenKind.String, text: _.bytes[strStart..strEnd], intVal: 0, floatVal: 0.0, offset: start };
        }
        if (b == '/') {
            _.pos += 1;
            const nameStart = _.pos;
            while (_.pos < _.bytes.len && !isPsDelimiter(_.bytes[_.pos])) {
                _.pos += 1;
            }
            return PsToken { kind: PsTokenKind.LiteralName, text: _.bytes[nameStart.._.pos], intVal: 0, floatVal: 0.0, offset: start };
        }

        // Keyword or number
        while (_.pos < _.bytes.len && !isPsDelimiter(_.bytes[_.pos])) {
            _.pos += 1;
        }
        const word = _.bytes[start.._.pos];
        let iv: i64 = 0;
        let fv: f64 = 0.0;
        if (numKind := parsePsAsciiNumber(word, &iv, &fv)) {
            return PsToken { kind: numKind, text: word, intVal: iv, floatVal: fv, offset: start };
        }
        return PsToken { kind: PsTokenKind.Keyword, text: word, intVal: 0, floatVal: 0.0, offset: start };
    }
}

// ============================================================================
// Type 1 Encoding
// ============================================================================

/// Kind of Type 1 font encoding.
pub enum Type1EncodingKind {
    Standard,
    IsoLatin1,
    Expert,
    Custom,
}

/// Type 1 256-entry character code -> glyph name encoding table.
pub struct Type1Encoding {
    pub kind: Type1EncodingKind;
    pub names: [256][]const u8;

    pub static fn standard(): Type1Encoding {
        return Type1Encoding {
            kind: Type1EncodingKind.Standard,
            names: [".notdef"; 256],
        };
    }

    pub static fn isoLatin1(): Type1Encoding {
        return Type1Encoding {
            kind: Type1EncodingKind.IsoLatin1,
            names: [".notdef"; 256],
        };
    }

    pub static fn expert(): Type1Encoding {
        return Type1Encoding {
            kind: Type1EncodingKind.Expert,
            names: [".notdef"; 256],
        };
    }

    pub static fn custom(): Type1Encoding {
        return Type1Encoding {
            kind: Type1EncodingKind.Custom,
            names: [".notdef"; 256],
        };
    }

    pub fn set(*_, code: u8, glyphName: []const u8) {
        _.kind = Type1EncodingKind.Custom;
        _.names[@as(usize, code)] = glyphName;
    }

    pub fn nameForCode(code: u8): []const u8 {
        switch (_.kind) {
            Type1EncodingKind.Standard => {
                return predefinedEncodingName(PredefinedEncoding.Standard, code);
            }
            Type1EncodingKind.IsoLatin1 => {
                return predefinedEncodingName(PredefinedEncoding.IsoLatin1, code);
            }
            Type1EncodingKind.Expert => {
                return predefinedEncodingName(PredefinedEncoding.Expert, code);
            }
            Type1EncodingKind.Custom => {
                return _.names[@as(usize, code)];
            }
        }
    }
}

// ============================================================================
// Type 1 CharString Operators & Evaluator
// ============================================================================

/// Complete Adobe Type 1 CharString operator enumeration (Black Book, Ch. 6).
pub enum Type1Operator {
    Hstem,
    Vstem,
    Vmoveto,
    Rlineto,
    Hlineto,
    Vlineto,
    Rrcurveto,
    Closepath,
    Callsubr,
    Return,
    Hsbw,
    Endchar,
    Rmoveto,
    Hmoveto,
    Vhcurveto,
    Hvcurveto,
    // 2-byte escaped (12 <b1>) operators
    Dotsection,
    Vstem3,
    Hstem3,
    Seac,
    Sbw,
    Div,
    Callothersubr,
    Pop,
    Setcurrentpoint,
}

pub fn type1OpFromByte(b0: u8): Type1Operator? {
    if (b0 == 1) { return Type1Operator.Hstem; }
    if (b0 == 3) { return Type1Operator.Vstem; }
    if (b0 == 4) { return Type1Operator.Vmoveto; }
    if (b0 == 5) { return Type1Operator.Rlineto; }
    if (b0 == 6) { return Type1Operator.Hlineto; }
    if (b0 == 7) { return Type1Operator.Vlineto; }
    if (b0 == 8) { return Type1Operator.Rrcurveto; }
    if (b0 == 9) { return Type1Operator.Closepath; }
    if (b0 == 10) { return Type1Operator.Callsubr; }
    if (b0 == 11) { return Type1Operator.Return; }
    if (b0 == 13) { return Type1Operator.Hsbw; }
    if (b0 == 14) { return Type1Operator.Endchar; }
    if (b0 == 21) { return Type1Operator.Rmoveto; }
    if (b0 == 22) { return Type1Operator.Hmoveto; }
    if (b0 == 30) { return Type1Operator.Vhcurveto; }
    if (b0 == 31) { return Type1Operator.Hvcurveto; }
    return null;
}

pub fn type1OpFromEscapedByte(b1: u8): Type1Operator? {
    if (b1 == 0) { return Type1Operator.Dotsection; }
    if (b1 == 1) { return Type1Operator.Vstem3; }
    if (b1 == 2) { return Type1Operator.Hstem3; }
    if (b1 == 6) { return Type1Operator.Seac; }
    if (b1 == 7) { return Type1Operator.Sbw; }
    if (b1 == 12) { return Type1Operator.Div; }
    if (b1 == 16) { return Type1Operator.Callothersubr; }
    if (b1 == 17) { return Type1Operator.Pop; }
    if (b1 == 33) { return Type1Operator.Setcurrentpoint; }
    return null;
}

/// Metrics returned by evaluating a `Type1CharString`.
pub struct Type1EvalMetrics {
    pub lsbX: Fixed;
    pub lsbY: Fixed;
    pub widthX: Fixed;
    pub widthY: Fixed;
    pub hasSeac: bool;
    pub seacBaseChar: u8;
    pub seacAccentChar: u8;
    pub seacAdx: Fixed;
    pub seacAdy: Fixed;
}

/// Decrypted Type 1 CharString bytecode and interpreter.
pub struct Type1CharString {
    pub bytes: []const u8;

    pub static fn new(decryptedBytes: []const u8): Type1CharString {
        return Type1CharString { bytes: decryptedBytes };
    }

    /// Evaluates this decrypted Type 1 CharString against optional decrypted `subrs`,
    /// emitting outline commands into `sink`.
    pub fn evaluate(subrs: []const []const u8, sink: *CharStringSink): Type1EvalMetrics! {
        let stack: [48]Fixed = [Fixed.ZERO; 48];
        let sp: usize = 0;
        let psStack: [24]Fixed = [Fixed.ZERO; 24];
        let psSp: usize = 0;

        let framesBytes: [12][]const u8 = [EMPTY_BYTES; 12];
        let framesPos: [12]usize = [0; 12];
        let frameDepth: usize = 1;
        framesBytes[0] = _.bytes;
        framesPos[0] = 0;

        let curX = Fixed.ZERO;
        let curY = Fixed.ZERO;
        let isOpen = false;
        let inFlex = false;
        let flexPointsX: [7]Fixed = [Fixed.ZERO; 7];
        let flexPointsY: [7]Fixed = [Fixed.ZERO; 7];
        let flexCount: usize = 0;

        let metrics = Type1EvalMetrics {
            lsbX: Fixed.ZERO,
            lsbY: Fixed.ZERO,
            widthX: Fixed.ZERO,
            widthY: Fixed.ZERO,
            hasSeac: false,
            seacBaseChar: 0,
            seacAccentChar: 0,
            seacAdx: Fixed.ZERO,
            seacAdy: Fixed.ZERO,
        };

        let finished = false;
        while (frameDepth > 0 && !finished) {
            const top = frameDepth - 1;
            if (framesPos[top] >= framesBytes[top].len) {
                frameDepth -= 1;
                continue;
            }
            const b0 = framesBytes[top][framesPos[top]];
            framesPos[top] += 1;

            if (b0 >= 32 && b0 <= 246) {
                if (sp >= 48) { return PsError.StackOverflow; }
                stack[sp] = Fixed.fromI32(@as(i32, b0) - 139);
                sp += 1;
                continue;
            }
            if (b0 >= 247 && b0 <= 250) {
                if (framesPos[top] >= framesBytes[top].len) { return PsError.UnexpectedEof; }
                const b1 = framesBytes[top][framesPos[top]];
                framesPos[top] += 1;
                if (sp >= 48) { return PsError.StackOverflow; }
                stack[sp] = Fixed.fromI32((@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108);
                sp += 1;
                continue;
            }
            if (b0 >= 251 && b0 <= 254) {
                if (framesPos[top] >= framesBytes[top].len) { return PsError.UnexpectedEof; }
                const b1 = framesBytes[top][framesPos[top]];
                framesPos[top] += 1;
                if (sp >= 48) { return PsError.StackOverflow; }
                stack[sp] = Fixed.fromI32(-(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108);
                sp += 1;
                continue;
            }
            if (b0 == 255) {
                if (framesPos[top] + 4 > framesBytes[top].len) { return PsError.UnexpectedEof; }
                const raw = readBeU32(framesBytes[top][framesPos[top]..(framesPos[top] + 4)]);
                framesPos[top] += 4;
                const signed: i32 = @bitCast(raw);
                if (sp >= 48) { return PsError.StackOverflow; }
                stack[sp] = Fixed.fromI32(signed);
                sp += 1;
                continue;
            }

            let op: Type1Operator = Type1Operator.Endchar;
            if (b0 == 12) {
                if (framesPos[top] >= framesBytes[top].len) { return PsError.UnexpectedEof; }
                const b1 = framesBytes[top][framesPos[top]];
                framesPos[top] += 1;
                op = type1OpFromEscapedByte(b1) orelse return PsError.InvalidOperator;
            } else {
                op = type1OpFromByte(b0) orelse return PsError.InvalidOperator;
            }

            switch (op) {
                Type1Operator.Hstem,
                Type1Operator.Vstem,
                Type1Operator.Hstem3,
                Type1Operator.Vstem3,
                Type1Operator.Dotsection => {
                    sp = 0;
                }
                Type1Operator.Hsbw => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    metrics.lsbX = stack[0];
                    metrics.lsbY = Fixed.ZERO;
                    metrics.widthX = stack[1];
                    metrics.widthY = Fixed.ZERO;
                    curX = stack[0];
                    curY = Fixed.ZERO;
                    sp = 0;
                }
                Type1Operator.Sbw => {
                    if (sp < 4) { return PsError.StackUnderflow; }
                    metrics.lsbX = stack[0];
                    metrics.lsbY = stack[1];
                    metrics.widthX = stack[2];
                    metrics.widthY = stack[3];
                    curX = stack[0];
                    curY = stack[1];
                    sp = 0;
                }
                Type1Operator.Rmoveto => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    curX = curX.wrappingAdd(stack[0]);
                    curY = curY.wrappingAdd(stack[1]);
                    if (inFlex) {
                        if (flexCount < 7) {
                            flexPointsX[flexCount] = curX;
                            flexPointsY[flexCount] = curY;
                            flexCount += 1;
                        }
                    } else {
                        if (isOpen) { try sink.close(); }
                        isOpen = true;
                        try sink.moveTo(curX, curY);
                    }
                    sp = 0;
                }
                Type1Operator.Hmoveto => {
                    if (sp < 1) { return PsError.StackUnderflow; }
                    curX = curX.wrappingAdd(stack[0]);
                    if (inFlex) {
                        if (flexCount < 7) {
                            flexPointsX[flexCount] = curX;
                            flexPointsY[flexCount] = curY;
                            flexCount += 1;
                        }
                    } else {
                        if (isOpen) { try sink.close(); }
                        isOpen = true;
                        try sink.moveTo(curX, curY);
                    }
                    sp = 0;
                }
                Type1Operator.Vmoveto => {
                    if (sp < 1) { return PsError.StackUnderflow; }
                    curY = curY.wrappingAdd(stack[0]);
                    if (inFlex) {
                        if (flexCount < 7) {
                            flexPointsX[flexCount] = curX;
                            flexPointsY[flexCount] = curY;
                            flexCount += 1;
                        }
                    } else {
                        if (isOpen) { try sink.close(); }
                        isOpen = true;
                        try sink.moveTo(curX, curY);
                    }
                    sp = 0;
                }
                Type1Operator.Rlineto => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    curX = curX.wrappingAdd(stack[0]);
                    curY = curY.wrappingAdd(stack[1]);
                    isOpen = true;
                    try sink.lineTo(curX, curY);
                    sp = 0;
                }
                Type1Operator.Hlineto => {
                    if (sp < 1) { return PsError.StackUnderflow; }
                    curX = curX.wrappingAdd(stack[0]);
                    isOpen = true;
                    try sink.lineTo(curX, curY);
                    sp = 0;
                }
                Type1Operator.Vlineto => {
                    if (sp < 1) { return PsError.StackUnderflow; }
                    curY = curY.wrappingAdd(stack[0]);
                    isOpen = true;
                    try sink.lineTo(curX, curY);
                    sp = 0;
                }
                Type1Operator.Rrcurveto => {
                    if (sp < 6) { return PsError.StackUnderflow; }
                    const cx0 = curX.wrappingAdd(stack[0]);
                    const cy0 = curY.wrappingAdd(stack[1]);
                    const cx1 = cx0.wrappingAdd(stack[2]);
                    const cy1 = cy0.wrappingAdd(stack[3]);
                    curX = cx1.wrappingAdd(stack[4]);
                    curY = cy1.wrappingAdd(stack[5]);
                    isOpen = true;
                    try sink.curveTo(cx0, cy0, cx1, cy1, curX, curY);
                    sp = 0;
                }
                Type1Operator.Hvcurveto => {
                    if (sp < 4) { return PsError.StackUnderflow; }
                    const cx0 = curX.wrappingAdd(stack[0]);
                    const cy0 = curY;
                    const cx1 = cx0.wrappingAdd(stack[1]);
                    const cy1 = cy0.wrappingAdd(stack[2]);
                    curX = cx1;
                    curY = cy1.wrappingAdd(stack[3]);
                    isOpen = true;
                    try sink.curveTo(cx0, cy0, cx1, cy1, curX, curY);
                    sp = 0;
                }
                Type1Operator.Vhcurveto => {
                    if (sp < 4) { return PsError.StackUnderflow; }
                    const cx0 = curX;
                    const cy0 = curY.wrappingAdd(stack[0]);
                    const cx1 = cx0.wrappingAdd(stack[1]);
                    const cy1 = cy0.wrappingAdd(stack[2]);
                    curX = cx1.wrappingAdd(stack[3]);
                    curY = cy1;
                    isOpen = true;
                    try sink.curveTo(cx0, cy0, cx1, cy1, curX, curY);
                    sp = 0;
                }
                Type1Operator.Closepath => {
                    if (isOpen) {
                        try sink.close();
                        isOpen = false;
                    }
                    sp = 0;
                }
                Type1Operator.Callsubr => {
                    if (sp < 1) { return PsError.StackUnderflow; }
                    sp -= 1;
                    const idxI32 = stack[sp].toI32();
                    if (idxI32 < 0 || @as(usize, @intCast(idxI32)) >= subrs.len) {
                        return PsError.InvalidSubrIndex;
                    }
                    if (frameDepth >= 12) { return PsError.SubrNestingLimit; }
                    const slot: usize = @intCast(idxI32);
                    framesBytes[frameDepth] = subrs[slot];
                    framesPos[frameDepth] = 0;
                    frameDepth += 1;
                }
                Type1Operator.Return => {
                    if (frameDepth > 0) { frameDepth -= 1; }
                }
                Type1Operator.Div => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    const num2 = stack[sp - 1];
                    const num1 = stack[sp - 2];
                    sp -= 1;
                    stack[sp - 1] = if (num2.toBits() == 0) Fixed.ZERO else num1.div(num2);
                }
                Type1Operator.Callothersubr => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    const otherIdx = stack[sp - 1].toI32();
                    const nArgs = stack[sp - 2].toI32();
                    sp -= 2;
                    if (nArgs < 0 || @as(usize, @intCast(nArgs)) > sp) {
                        return PsError.StackUnderflow;
                    }
                    const argCount: usize = @intCast(nArgs);
                    if (otherIdx == 1) {
                        // Start flex
                        inFlex = true;
                        flexCount = 0;
                    } else if (otherIdx == 0 && argCount == 3) {
                        // End flex: emit 2 cubic curves from flexPoints[1..7]
                        inFlex = false;
                        if (flexCount >= 7) {
                            try sink.curveTo(
                                flexPointsX[1], flexPointsY[1],
                                flexPointsX[2], flexPointsY[2],
                                flexPointsX[3], flexPointsY[3],
                            );
                            try sink.curveTo(
                                flexPointsX[4], flexPointsY[4],
                                flexPointsX[5], flexPointsY[5],
                                flexPointsX[6], flexPointsY[6],
                            );
                            curX = flexPointsX[6];
                            curY = flexPointsY[6];
                            isOpen = true;
                        }
                    }
                    // Push arguments onto PostScript stack in reverse order for subsequent `pop`
                    let k: usize = 0;
                    while (k < argCount) {
                        sp -= 1;
                        if (psSp < 24) {
                            psStack[psSp] = stack[sp];
                            psSp += 1;
                        }
                        k += 1;
                    }
                }
                Type1Operator.Pop => {
                    if (psSp == 0) { return PsError.StackUnderflow; }
                    psSp -= 1;
                    if (sp >= 48) { return PsError.StackOverflow; }
                    stack[sp] = psStack[psSp];
                    sp += 1;
                }
                Type1Operator.Setcurrentpoint => {
                    if (sp < 2) { return PsError.StackUnderflow; }
                    curX = stack[0];
                    curY = stack[1];
                    sp = 0;
                }
                Type1Operator.Seac => {
                    if (sp < 5) { return PsError.StackUnderflow; }
                    metrics.hasSeac = true;
                    metrics.seacAdx = stack[1];
                    metrics.seacAdy = stack[2];
                    metrics.seacBaseChar = @intCast(stack[3].toI32() & 0xFF);
                    metrics.seacAccentChar = @intCast(stack[4].toI32() & 0xFF);
                    sp = 0;
                    finished = true;
                }
                Type1Operator.Endchar => {
                    if (isOpen) {
                        try sink.close();
                        isOpen = false;
                    }
                    sp = 0;
                    finished = true;
                }
            }
        }
        return metrics;
    }
}

// ============================================================================
// Type 1 Dictionary & Font Parser
// ============================================================================

/// Parsed Type 1 Font dictionary + FontInfo + Private dictionary metadata.
pub struct Type1Dict {
    pub fontName: []const u8;
    pub fullName: []const u8;
    pub familyName: []const u8;
    pub weight: []const u8;
    pub version: []const u8;
    pub notice: []const u8;
    pub isFixedPitch: bool;
    pub italicAngle: f32;
    pub underlinePosition: f32;
    pub underlineThickness: f32;
    pub paintType: i32;
    pub fontType: i32;
    pub fontMatrix: MatrixF32;
    pub fontBbox: BoundingBoxF32;
    pub uniqueId: i32?;
    pub strokeWidth: f32;
    pub lenIV: i32;
    pub blueValues: BlueValuesArray;
    pub otherBlues: BlueValuesArray;
    pub familyBlues: BlueValuesArray;
    pub familyOtherBlues: BlueValuesArray;
    pub blueScale: f32;
    pub blueShift: f32;
    pub blueFuzz: f32;
    pub stdHw: f32?;
    pub stdVw: f32?;
    pub stemSnapH: StemSnapArray;
    pub stemSnapV: StemSnapArray;
    pub forceBold: bool;
    pub languageGroup: i32;

    pub static fn defaultDict(): Type1Dict {
        return Type1Dict {
            fontName: EMPTY_BYTES,
            fullName: EMPTY_BYTES,
            familyName: EMPTY_BYTES,
            weight: EMPTY_BYTES,
            version: EMPTY_BYTES,
            notice: EMPTY_BYTES,
            isFixedPitch: false,
            italicAngle: 0.0,
            underlinePosition: -100.0,
            underlineThickness: 50.0,
            paintType: 0,
            fontType: 1,
            fontMatrix: DEFAULT_CFF_FONT_MATRIX,
            fontBbox: BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            uniqueId: null,
            strokeWidth: 0.0,
            lenIV: 4,
            blueValues: BlueValuesArray.empty(),
            otherBlues: BlueValuesArray.empty(),
            familyBlues: BlueValuesArray.empty(),
            familyOtherBlues: BlueValuesArray.empty(),
            blueScale: 0.039625,
            blueShift: 7.0,
            blueFuzz: 1.0,
            stdHw: null,
            stdVw: null,
            stemSnapH: StemSnapArray.empty(),
            stemSnapV: StemSnapArray.empty(),
            forceBold: false,
            languageGroup: 0,
        };
    }

    /// Parses key/value pairs from a PostScript ASCII header or decrypted Private dict.
    pub fn parseStream(*_, bytes: []const u8) {
        let tok = PsTokenizer.new(bytes);
        while (t := tok.nextToken()) {
            if (t.kind != PsTokenKind.LiteralName) { continue; }
            const key = t.text;
            if (bytesEql(key, "FontName")) {
                if (v := tok.nextToken()) { _.fontName = v.text; }
            } else if (bytesEql(key, "FullName")) {
                if (v := tok.nextToken()) { _.fullName = v.text; }
            } else if (bytesEql(key, "FamilyName")) {
                if (v := tok.nextToken()) { _.familyName = v.text; }
            } else if (bytesEql(key, "Weight")) {
                if (v := tok.nextToken()) { _.weight = v.text; }
            } else if (bytesEql(key, "version")) {
                if (v := tok.nextToken()) { _.version = v.text; }
            } else if (bytesEql(key, "Notice")) {
                if (v := tok.nextToken()) { _.notice = v.text; }
            } else if (bytesEql(key, "isFixedPitch")) {
                if (v := tok.nextToken()) { _.isFixedPitch = bytesEql(v.text, "true"); }
            } else if (bytesEql(key, "ItalicAngle")) {
                if (v := tok.nextToken()) { _.italicAngle = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "UnderlinePosition")) {
                if (v := tok.nextToken()) { _.underlinePosition = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "UnderlineThickness")) {
                if (v := tok.nextToken()) { _.underlineThickness = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "PaintType")) {
                if (v := tok.nextToken()) { _.paintType = @intCast(v.intVal); }
            } else if (bytesEql(key, "FontType")) {
                if (v := tok.nextToken()) { _.fontType = @intCast(v.intVal); }
            } else if (bytesEql(key, "UniqueID")) {
                if (v := tok.nextToken()) { _.uniqueId = @intCast(v.intVal); }
            } else if (bytesEql(key, "StrokeWidth")) {
                if (v := tok.nextToken()) { _.strokeWidth = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "lenIV")) {
                if (v := tok.nextToken()) { _.lenIV = @intCast(v.intVal); }
            } else if (bytesEql(key, "BlueScale")) {
                if (v := tok.nextToken()) { _.blueScale = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "BlueShift")) {
                if (v := tok.nextToken()) { _.blueShift = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "BlueFuzz")) {
                if (v := tok.nextToken()) { _.blueFuzz = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "ForceBold")) {
                if (v := tok.nextToken()) { _.forceBold = bytesEql(v.text, "true"); }
            } else if (bytesEql(key, "LanguageGroup")) {
                if (v := tok.nextToken()) { _.languageGroup = @intCast(v.intVal); }
            } else if (bytesEql(key, "FontMatrix")) {
                let elems: [6]f32 = [0.001, 0.0, 0.0, 0.001, 0.0, 0.0];
                let elemSlice: []f32 = &elems;
                if (readFloatArray(&tok, &elemSlice) == 6) {
                    _.fontMatrix = MatrixF32.fromElements(elems);
                }
            } else if (bytesEql(key, "FontBBox")) {
                let bb: [4]f32 = [0.0, 0.0, 0.0, 0.0];
                let bbSlice: []f32 = &bb;
                if (readFloatArray(&tok, &bbSlice) == 4) {
                    _.fontBbox = BoundingBoxF32.new(bb[0], bb[1], bb[2], bb[3]);
                }
            } else if (bytesEql(key, "BlueValues")) {
                _.blueValues = readBlueArray(&tok);
            } else if (bytesEql(key, "OtherBlues")) {
                _.otherBlues = readBlueArray(&tok);
            } else if (bytesEql(key, "FamilyBlues")) {
                _.familyBlues = readBlueArray(&tok);
            } else if (bytesEql(key, "FamilyOtherBlues")) {
                _.familyOtherBlues = readBlueArray(&tok);
            } else if (bytesEql(key, "StdHW")) {
                let tmp: [1]f32 = [0.0];
                let tmpSlice: []f32 = &tmp;
                if (readFloatArray(&tok, &tmpSlice) == 1) { _.stdHw = tmp[0]; }
            } else if (bytesEql(key, "StdVW")) {
                let tmp: [1]f32 = [0.0];
                let tmpSlice: []f32 = &tmp;
                if (readFloatArray(&tok, &tmpSlice) == 1) { _.stdVw = tmp[0]; }
            } else if (bytesEql(key, "StemSnapH")) {
                _.stemSnapH = readStemArray(&tok);
            } else if (bytesEql(key, "StemSnapV")) {
                _.stemSnapV = readStemArray(&tok);
            }
        }
    }
}

fn readFloatArray(tok: *PsTokenizer, out: *[]f32): usize {
    const open = tok.nextToken() orelse return 0;
    if (open.kind != PsTokenKind.ArrayStart && open.kind != PsTokenKind.ProcStart) {
        return 0;
    }
    let count: usize = 0;
    while (v := tok.nextToken()) {
        if (v.kind == PsTokenKind.ArrayEnd || v.kind == PsTokenKind.ProcEnd) {
            break;
        }
        if (count < out.*.len && (v.kind == PsTokenKind.Integer || v.kind == PsTokenKind.Real)) {
            out.*[count] = @floatCast(v.floatVal);
            count += 1;
        }
    }
    return count;
}

fn readBlueArray(tok: *PsTokenizer): BlueValuesArray {
    let arr = BlueValuesArray.empty();
    const open = tok.nextToken() orelse return arr;
    if (open.kind != PsTokenKind.ArrayStart && open.kind != PsTokenKind.ProcStart) {
        return arr;
    }
    while (v := tok.nextToken()) {
        if (v.kind == PsTokenKind.ArrayEnd || v.kind == PsTokenKind.ProcEnd) {
            break;
        }
        if (arr.len < 14 && (v.kind == PsTokenKind.Integer || v.kind == PsTokenKind.Real)) {
            arr.values[arr.len] = Fixed.fromF64(v.floatVal);
            arr.len += 1;
        }
    }
    return arr;
}

fn readStemArray(tok: *PsTokenizer): StemSnapArray {
    let arr = StemSnapArray.empty();
    const open = tok.nextToken() orelse return arr;
    if (open.kind != PsTokenKind.ArrayStart && open.kind != PsTokenKind.ProcStart) {
        return arr;
    }
    while (v := tok.nextToken()) {
        if (v.kind == PsTokenKind.ArrayEnd || v.kind == PsTokenKind.ProcEnd) {
            break;
        }
        if (arr.len < 12 && (v.kind == PsTokenKind.Integer || v.kind == PsTokenKind.Real)) {
            arr.values[arr.len] = Fixed.fromF64(v.floatVal);
            arr.len += 1;
        }
    }
    return arr;
}

/// Named CharString entry stored in a parsed `Type1Font`.
pub struct Type1GlyphEntry {
    pub name: []const u8;
    pub encryptedData: []const u8;
}

/// Parsed Adobe PostScript Type 1 font (PFB or PFA).
pub struct Type1Font {
    pub dict: Type1Dict;
    pub encoding: Type1Encoding;
    pub asciiHeader: []const u8;
    pub decryptedPrivate: []u8;
    pub subrs: std.ArrayListUnmanaged([]const u8);
    pub glyphs: std.ArrayListUnmanaged(Type1GlyphEntry);
    pub allocator: std.mem.Allocator;

    /// Parses a Type 1 font from raw `.pfb` or `.pfa` bytes.
    pub static fn parse(allocator: std.mem.Allocator, rawBytes: []const u8): Type1Font! {
        let asciiSlice: []const u8 = EMPTY_BYTES;
        let eexecSlice: []const u8 = EMPTY_BYTES;

        if (PfbParser.isPfb(rawBytes)) {
            let parser = PfbParser.new(rawBytes);
            while (sec := try parser.next()) {
                if (sec.kind == PfbSectionKind.Ascii && asciiSlice.len == 0) {
                    asciiSlice = sec.data;
                } else if (sec.kind == PfbSectionKind.Binary && eexecSlice.len == 0) {
                    eexecSlice = sec.data;
                } else if (sec.kind == PfbSectionKind.Eof) {
                    break;
                }
            }
        } else {
            // PFA: split around "eexec" keyword
            if (eexecPos := findSubslice(rawBytes, "eexec")) {
                asciiSlice = rawBytes[0..eexecPos];
                let start = eexecPos + 5;
                while (start < rawBytes.len && isPsWhitespace(rawBytes[start])) {
                    start += 1;
                }
                eexecSlice = rawBytes[start..rawBytes.len];
            } else {
                asciiSlice = rawBytes;
            }
        }

        let dict = Type1Dict.defaultDict();
        dict.parseStream(asciiSlice);
        const enc = parseType1Encoding(asciiSlice);

        let privBuf: []u8 = allocator.alloc(u8, 0) catch return PsError.OutOfMemory;
        if (eexecSlice.len > 0) {
            allocator.free(privBuf);
            let eexecCipher = EexecDecryptor.defaultInit();
            privBuf = try eexecCipher.decryptAll(allocator, eexecSlice);
            dict.parseStream(privBuf);
        }

        let subrs = std.ArrayListUnmanaged([]const u8).empty;
        errdefer subrs.deinit(allocator);
        let glyphs = std.ArrayListUnmanaged(Type1GlyphEntry).empty;
        errdefer glyphs.deinit(allocator);

        if (privBuf.len > 0) {
            try parsePrivateSubrsAndCharstrings(allocator, privBuf, &subrs, &glyphs);
        }

        return Type1Font {
            dict: dict,
            encoding: enc,
            asciiHeader: asciiSlice,
            decryptedPrivate: privBuf,
            subrs: subrs,
            glyphs: glyphs,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.subrs.deinit(_.allocator);
        _.glyphs.deinit(_.allocator);
        _.allocator.free(_.decryptedPrivate);
    }

    pub fn glyphCount(): usize {
        return _.glyphs.items.len;
    }

    pub fn subrCount(): usize {
        return _.subrs.items.len;
    }

    /// Finds the encrypted CharString slice for `glyphName`.
    pub fn findGlyph(glyphName: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.glyphs.items.len) {
            if (bytesEql(_.glyphs.items[i].name, glyphName)) {
                return _.glyphs.items[i].encryptedData;
            }
            i += 1;
        }
        return null;
    }

    /// Decrypts the CharString for `glyphName` using this font's `lenIV`.
    pub fn decryptGlyph(allocator: std.mem.Allocator, glyphName: []const u8): ([]u8)! {
        const encData = _.findGlyph(glyphName) orelse return PsError.GlyphNotFound;
        let csCipher = CharStringDecryptor.init(_.dict.lenIV);
        return csCipher.decryptAll(allocator, encData);
    }
}

fn findSubslice(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > haystack.len) { return null; }
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) {
        if (bytesEql(haystack[i..(i + needle.len)], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn parseType1Encoding(asciiBytes: []const u8): Type1Encoding {
    let enc = Type1Encoding.standard();
    let tok = PsTokenizer.new(asciiBytes);
    while (t := tok.nextToken()) {
        if (t.kind != PsTokenKind.LiteralName || !bytesEql(t.text, "Encoding")) {
            continue;
        }
        const nextTok = tok.nextToken() orelse break;
        if (nextTok.kind == PsTokenKind.Keyword) {
            if (bytesEql(nextTok.text, "StandardEncoding")) {
                return Type1Encoding.standard();
            }
            if (bytesEql(nextTok.text, "ISOLatin1Encoding")) {
                return Type1Encoding.isoLatin1();
            }
            if (bytesEql(nextTok.text, "ExpertEncoding")) {
                return Type1Encoding.expert();
            }
        }
        // Custom encoding: scan `dup <code> /<name> put` entries until `def` / `readonly`
        enc = Type1Encoding.custom();
        while (et := tok.nextToken()) {
            if (et.kind == PsTokenKind.Keyword && (bytesEql(et.text, "def") || bytesEql(et.text, "readonly"))) {
                break;
            }
            if (et.kind == PsTokenKind.Keyword && bytesEql(et.text, "dup")) {
                const codeTok = tok.nextToken() orelse break;
                const nameTok = tok.nextToken() orelse break;
                if (codeTok.kind == PsTokenKind.Integer && nameTok.kind == PsTokenKind.LiteralName) {
                    if (codeTok.intVal >= 0 && codeTok.intVal <= 255) {
                        enc.set(@intCast(codeTok.intVal), nameTok.text);
                    }
                }
            }
        }
        break;
    }
    return enc;
}

fn parsePrivateSubrsAndCharstrings(
    allocator: std.mem.Allocator,
    privBytes: []const u8,
    subrs: *std.ArrayListUnmanaged([]const u8),
    glyphs: *std.ArrayListUnmanaged(Type1GlyphEntry),
): void! {
    let tok = PsTokenizer.new(privBytes);
    while (t := tok.nextToken()) {
        if (t.kind != PsTokenKind.LiteralName) { continue; }
        if (bytesEql(t.text, "Subrs")) {
            const countTok = tok.nextToken() orelse break;
            if (countTok.kind != PsTokenKind.Integer || countTok.intVal < 0) { continue; }
            const expectedCount: usize = @intCast(countTok.intVal);
            let i: usize = 0;
            while (i < expectedCount) {
                subrs.append(allocator, EMPTY_BYTES) catch return PsError.OutOfMemory;
                i += 1;
            }
            while (st := tok.nextToken()) {
                if (st.kind == PsTokenKind.Keyword && bytesEql(st.text, "ND")) { break; }
                if (st.kind == PsTokenKind.Keyword && bytesEql(st.text, "|-")) { break; }
                if (st.kind == PsTokenKind.Keyword && bytesEql(st.text, "def")) { break; }
                if (st.kind == PsTokenKind.Keyword && bytesEql(st.text, "dup")) {
                    const idxTok = tok.nextToken() orelse break;
                    const lenTok = tok.nextToken() orelse break;
                    const rdTok = tok.nextToken() orelse break;
                    * = rdTok;
                    if (idxTok.kind == PsTokenKind.Integer && lenTok.kind == PsTokenKind.Integer && lenTok.intVal >= 0) {
                        const binLen: usize = @intCast(lenTok.intVal);
                        const chunk = try tok.readBinaryChunk(binLen);
                        if (idxTok.intVal >= 0 && @as(usize, @intCast(idxTok.intVal)) < subrs.items.len) {
                            const slot: usize = @intCast(idxTok.intVal);
                            subrs.items[slot] = chunk;
                        }
                    }
                }
            }
        } else if (bytesEql(t.text, "CharStrings")) {
            // Skip `<count> dict dup begin`
            while (ct := tok.nextToken()) {
                if (ct.kind == PsTokenKind.Keyword && bytesEql(ct.text, "begin")) { break; }
            }
            while (gt := tok.nextToken()) {
                if (gt.kind == PsTokenKind.Keyword && bytesEql(gt.text, "end")) { break; }
                if (gt.kind == PsTokenKind.LiteralName) {
                    const lenTok = tok.nextToken() orelse break;
                    const rdTok = tok.nextToken() orelse break;
                    * = rdTok;
                    if (lenTok.kind == PsTokenKind.Integer && lenTok.intVal >= 0) {
                        const binLen: usize = @intCast(lenTok.intVal);
                        const chunk = try tok.readBinaryChunk(binLen);
                        glyphs.append(allocator, Type1GlyphEntry {
                            name: gt.text,
                            encryptedData: chunk,
                        }) catch return PsError.OutOfMemory;
                    }
                }
            }
        }
    }
}

// ============================================================================
// CID-Keyed PostScript Type 1 Fonts (CIDFontType 0)
// ============================================================================

/// A single FDArray Font Dictionary inside a PostScript CIDFontType 0 font.
pub struct CidFontDict {
    pub fontName: []const u8;
    pub fontMatrix: MatrixF32;
    pub paintType: i32;
    pub lenIV: i32;
    pub subrMapOffset: usize;
    pub sdBytes: u8;
    pub subrCount: usize;
    pub privateDict: Type1Dict;

    pub static fn defaultDict(): CidFontDict {
        return CidFontDict {
            fontName: EMPTY_BYTES,
            fontMatrix: DEFAULT_CFF_FONT_MATRIX,
            paintType: 0,
            lenIV: 4,
            subrMapOffset: 0,
            sdBytes: 0,
            subrCount: 0,
            privateDict: Type1Dict.defaultDict(),
        };
    }
}

/// Decoded CIDMap entry locating a CID's FontDict index and encrypted CharString slice.
pub struct CidGlyphLocation {
    pub fdIndex: u16;
    pub charstringOffset: usize;
    pub charstringLen: usize;
}

/// Parsed PostScript CID-keyed Type 1 font (CIDFontType 0).
pub struct CidFont {
    pub cidFontName: []const u8;
    pub cidFontType: i32;
    pub cidFontVersion: f32;
    pub cidCount: u32;
    pub uidBase: i32?;
    pub fdBytes: u8;
    pub gdBytes: u8;
    pub cidMapOffset: usize;
    pub fontBbox: BoundingBoxF32;
    pub registry: []const u8;
    pub ordering: []const u8;
    pub supplement: i32;
    pub fontDicts: std.ArrayListUnmanaged(CidFontDict);
    pub binaryData: []const u8;
    pub allocator: std.mem.Allocator;

    /// Parses a CIDFontType 0 stream (ASCII header + `StartData` binary section).
    pub static fn parse(allocator: std.mem.Allocator, rawBytes: []const u8): CidFont! {
        let headerBytes = rawBytes;
        let binBytes: []const u8 = EMPTY_BYTES;

        if (sdPos := findSubslice(rawBytes, "StartData")) {
            headerBytes = rawBytes[0..sdPos];
            let binStart = sdPos + 9;
            if (binStart < rawBytes.len && (rawBytes[binStart] == ' ' || rawBytes[binStart] == '\n' || rawBytes[binStart] == '\r')) {
                binStart += 1;
            }
            binBytes = rawBytes[binStart..rawBytes.len];
        }

        let font = CidFont {
            cidFontName: EMPTY_BYTES,
            cidFontType: 0,
            cidFontVersion: 0.0,
            cidCount: 0,
            uidBase: null,
            fdBytes: 1,
            gdBytes: 3,
            cidMapOffset: 0,
            fontBbox: BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            registry: EMPTY_BYTES,
            ordering: EMPTY_BYTES,
            supplement: 0,
            fontDicts: std.ArrayListUnmanaged(CidFontDict).empty,
            binaryData: binBytes,
            allocator: allocator,
        };
        errdefer font.fontDicts.deinit(allocator);

        let tok = PsTokenizer.new(headerBytes);
        while (t := tok.nextToken()) {
            if (t.kind != PsTokenKind.LiteralName) { continue; }
            const key = t.text;
            if (bytesEql(key, "CIDFontName")) {
                if (v := tok.nextToken()) { font.cidFontName = v.text; }
            } else if (bytesEql(key, "CIDFontType")) {
                if (v := tok.nextToken()) { font.cidFontType = @intCast(v.intVal); }
            } else if (bytesEql(key, "CIDFontVersion")) {
                if (v := tok.nextToken()) { font.cidFontVersion = @floatCast(v.floatVal); }
            } else if (bytesEql(key, "CIDCount")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0) { font.cidCount = @intCast(v.intVal); }
                }
            } else if (bytesEql(key, "UIDBase")) {
                if (v := tok.nextToken()) { font.uidBase = @intCast(v.intVal); }
            } else if (bytesEql(key, "FDBytes")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0 && v.intVal <= 4) { font.fdBytes = @intCast(v.intVal); }
                }
            } else if (bytesEql(key, "GDBytes")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0 && v.intVal <= 4) { font.gdBytes = @intCast(v.intVal); }
                }
            } else if (bytesEql(key, "CIDMapOffset")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0) { font.cidMapOffset = @intCast(v.intVal); }
                }
            } else if (bytesEql(key, "Registry")) {
                if (v := tok.nextToken()) { font.registry = v.text; }
            } else if (bytesEql(key, "Ordering")) {
                if (v := tok.nextToken()) { font.ordering = v.text; }
            } else if (bytesEql(key, "Supplement")) {
                if (v := tok.nextToken()) { font.supplement = @intCast(v.intVal); }
            } else if (bytesEql(key, "FontBBox")) {
                let bb: [4]f32 = [0.0, 0.0, 0.0, 0.0];
                let bbSlice: []f32 = &bb;
                if (readFloatArray(&tok, &bbSlice) == 4) {
                    font.fontBbox = BoundingBoxF32.new(bb[0], bb[1], bb[2], bb[3]);
                }
            } else if (bytesEql(key, "FDArray")) {
                try parseCidFdArray(allocator, &tok, &font.fontDicts);
            }
        }

        return font;
    }

    pub fn deinit(*_) {
        _.fontDicts.deinit(_.allocator);
    }

    /// Looks up the FD index and CharString byte range for `cid` in the binary CIDMap.
    pub fn locateCid(cid: u32): CidGlyphLocation! {
        if (cid >= _.cidCount) { return PsError.GlyphNotFound; }
        const entrySize = @as(usize, _.fdBytes) + @as(usize, _.gdBytes);
        if (entrySize == 0) { return PsError.InvalidType1; }
        const off0 = _.cidMapOffset + @as(usize, cid) * entrySize;
        const off1 = off0 + entrySize;
        if (off1 + entrySize > _.binaryData.len) { return PsError.OutOfBounds; }

        const fdIdx = readBeUint(_.binaryData[off0..(off0 + @as(usize, _.fdBytes))]);
        const csStart = readBeUint(_.binaryData[(off0 + @as(usize, _.fdBytes))..off1]);
        const csEnd = readBeUint(_.binaryData[(off1 + @as(usize, _.fdBytes))..(off1 + entrySize)]);
        if (csEnd < csStart || csEnd > _.binaryData.len) { return PsError.OutOfBounds; }

        return CidGlyphLocation {
            fdIndex: @intCast(fdIdx),
            charstringOffset: csStart,
            charstringLen: csEnd - csStart,
        };
    }

    /// Returns the encrypted CharString slice for `cid`.
    pub fn encryptedCharstring(cid: u32): ([]const u8)! {
        const loc = try _.locateCid(cid);
        return _.binaryData[loc.charstringOffset..(loc.charstringOffset + loc.charstringLen)];
    }
}

fn readBeUint(slice: []const u8): usize {
    let val: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        val = (val << 8) | @as(usize, slice[i]);
        i += 1;
    }
    return val;
}

fn parseCidFdArray(
    allocator: std.mem.Allocator,
    tok: *PsTokenizer,
    outDicts: *std.ArrayListUnmanaged(CidFontDict),
): void! {
    let cur = CidFontDict.defaultDict();
    let inDict = false;
    while (t := tok.nextToken()) {
        if (t.kind == PsTokenKind.Keyword && bytesEql(t.text, "def")) {
            if (inDict) {
                outDicts.append(allocator, cur) catch return PsError.OutOfMemory;
                cur = CidFontDict.defaultDict();
                inDict = false;
            }
            break;
        }
        if (t.kind == PsTokenKind.Keyword && bytesEql(t.text, "begin")) {
            if (inDict) {
                outDicts.append(allocator, cur) catch return PsError.OutOfMemory;
                cur = CidFontDict.defaultDict();
            }
            inDict = true;
            continue;
        }
        if (t.kind == PsTokenKind.LiteralName) {
            inDict = true;
            if (bytesEql(t.text, "FontName")) {
                if (v := tok.nextToken()) { cur.fontName = v.text; }
            } else if (bytesEql(t.text, "PaintType")) {
                if (v := tok.nextToken()) { cur.paintType = @intCast(v.intVal); }
            } else if (bytesEql(t.text, "lenIV")) {
                if (v := tok.nextToken()) { cur.lenIV = @intCast(v.intVal); }
            } else if (bytesEql(t.text, "SubrMapOffset")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0) { cur.subrMapOffset = @intCast(v.intVal); }
                }
            } else if (bytesEql(t.text, "SDBytes")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0 && v.intVal <= 4) { cur.sdBytes = @intCast(v.intVal); }
                }
            } else if (bytesEql(t.text, "SubrCount")) {
                if (v := tok.nextToken()) {
                    if (v.intVal >= 0) { cur.subrCount = @intCast(v.intVal); }
                }
            } else if (bytesEql(t.text, "FontMatrix")) {
                let elems: [6]f32 = [0.001, 0.0, 0.0, 0.001, 0.0, 0.0];
                let elemSlice: []f32 = &elems;
                if (readFloatArray(tok, &elemSlice) == 6) {
                    cur.fontMatrix = MatrixF32.fromElements(elems);
                }
            }
        }
    }
}
