// typetag/src/error.cp — Error types, unexpected value diagnostics, and string formatting utilities.
// Ported from crates.io/typetag@0.2.23 (`src/is_serialize_str.rs`, `src/de.rs`, `src/content.rs`).

import { CpVec } from "cap:col";

pub enum ErrorKind {
    Custom,
    UnknownVariant,
    DuplicateTag,
    MissingField,
    DuplicateField,
    InvalidType,
    InvalidValue,
    InvalidLength,
    UnexpectedTag,
    UnsupportedOperation,
    SyntaxError,
    EndOfInput,
}

pub enum UnexpectedKind {
    Bool,
    Unsigned,
    Signed,
    Float,
    Char,
    Str,
    Bytes,
    Unit,
    Option,
    NewtypeStruct,
    Seq,
    Map,
    Enum,
    UnitVariant,
    NewtypeVariant,
    TupleVariant,
    StructVariant,
    Other,
    NonStr,
}

pub struct Unexpected {
    kind: UnexpectedKind = UnexpectedKind.Other;
    bool_val: bool = false;
    u64_val: u64 = 0;
    i64_val: i64 = 0;
    f64_val: f64 = 0.0;
    char_val: u32 = 0;
    str_val: []const u8 = "";

    pub static fn fromBool(v: bool): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Bool, bool_val: v };
    }

    pub static fn fromUnsigned(v: u64): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Unsigned, u64_val: v };
    }

    pub static fn fromSigned(v: i64): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Signed, i64_val: v };
    }

    pub static fn fromFloat(v: f64): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Float, f64_val: v };
    }

    pub static fn fromChar(v: u32): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Char, char_val: v };
    }

    pub static fn fromStr(s: []const u8): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Str, str_val: s };
    }

    pub static fn fromBytes(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Bytes };
    }

    pub static fn fromUnit(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Unit };
    }

    pub static fn fromOption(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Option };
    }

    pub static fn fromNewtypeStruct(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.NewtypeStruct };
    }

    pub static fn fromSeq(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Seq };
    }

    pub static fn fromMap(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Map };
    }

    pub static fn fromEnum(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Enum };
    }

    pub static fn fromUnitVariant(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.UnitVariant };
    }

    pub static fn fromNewtypeVariant(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.NewtypeVariant };
    }

    pub static fn fromTupleVariant(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.TupleVariant };
    }

    pub static fn fromStructVariant(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.StructVariant };
    }

    pub static fn fromOther(desc: []const u8): Unexpected {
        return Unexpected{ kind: UnexpectedKind.Other, str_val: desc };
    }

    pub static fn fromNonStr(): Unexpected {
        return Unexpected{ kind: UnexpectedKind.NonStr };
    }

    pub fn isNonStr(): bool {
        return _.kind == UnexpectedKind.NonStr;
    }

    pub fn isStr(): bool {
        return _.kind == UnexpectedKind.Str;
    }

    pub fn kindName(): []const u8 {
        match (_.kind) {
            UnexpectedKind.Bool => return "boolean",
            UnexpectedKind.Unsigned => return "unsigned integer",
            UnexpectedKind.Signed => return "signed integer",
            UnexpectedKind.Float => return "floating point",
            UnexpectedKind.Char => return "character",
            UnexpectedKind.Str => return "string",
            UnexpectedKind.Bytes => return "byte array",
            UnexpectedKind.Unit => return "unit value",
            UnexpectedKind.Option => return "option value",
            UnexpectedKind.NewtypeStruct => return "newtype struct",
            UnexpectedKind.Seq => return "sequence",
            UnexpectedKind.Map => return "map",
            UnexpectedKind.Enum => return "enum",
            UnexpectedKind.UnitVariant => return "unit variant",
            UnexpectedKind.NewtypeVariant => return "newtype variant",
            UnexpectedKind.TupleVariant => return "tuple variant",
            UnexpectedKind.StructVariant => return "struct variant",
            UnexpectedKind.Other => return _.str_val,
            UnexpectedKind.NonStr => return "non-string",
        }
    }
}

pub struct TypetagError {
    kind: ErrorKind = ErrorKind.Custom;
    message: []const u8 = "";
    field: []const u8 = "";
    expected: []const u8 = "";
    unexpected: Unexpected = Unexpected{};
    has_unexpected: bool = false;

    pub static fn custom(msg: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.Custom,
            message: msg,
        };
    }

    pub static fn unknownVariant(variant: []const u8, expected_name: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.UnknownVariant,
            message: "unknown variant",
            field: variant,
            expected: expected_name,
        };
    }

    pub static fn duplicateTag(tag_name: []const u8, trait_name: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.DuplicateTag,
            message: "non-unique tag",
            field: tag_name,
            expected: trait_name,
        };
    }

    pub static fn missingField(field_name: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.MissingField,
            message: "missing field",
            field: field_name,
        };
    }

    pub static fn duplicateField(field_name: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.DuplicateField,
            message: "duplicate field",
            field: field_name,
        };
    }

    pub static fn invalidType(unexp: Unexpected, expected_desc: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.InvalidType,
            message: "invalid type",
            expected: expected_desc,
            unexpected: unexp,
            has_unexpected: true,
        };
    }

    pub static fn invalidValue(unexp: Unexpected, expected_desc: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.InvalidValue,
            message: "invalid value",
            expected: expected_desc,
            unexpected: unexp,
            has_unexpected: true,
        };
    }

    pub static fn invalidLength(expected_desc: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.InvalidLength,
            message: "invalid length",
            expected: expected_desc,
        };
    }

    pub static fn unexpectedTag(found: []const u8, expected_tag: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.UnexpectedTag,
            message: "unexpected tag value",
            field: found,
            expected: expected_tag,
        };
    }

    pub static fn unsupported(msg: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.UnsupportedOperation,
            message: msg,
        };
    }

    pub static fn syntaxError(msg: []const u8): TypetagError {
        return TypetagError{
            kind: ErrorKind.SyntaxError,
            message: msg,
        };
    }

    pub static fn endOfInput(): TypetagError {
        return TypetagError{
            kind: ErrorKind.EndOfInput,
            message: "unexpected end of input",
        };
    }

    pub fn isUnknownVariant(): bool {
        return _.kind == ErrorKind.UnknownVariant;
    }

    pub fn isDuplicateTag(): bool {
        return _.kind == ErrorKind.DuplicateTag;
    }

    pub fn isMissingField(): bool {
        return _.kind == ErrorKind.MissingField;
    }

    pub fn isDuplicateField(): bool {
        return _.kind == ErrorKind.DuplicateField;
    }

    pub fn isInvalidType(): bool {
        return _.kind == ErrorKind.InvalidType;
    }

    pub fn isInvalidValue(): bool {
        return _.kind == ErrorKind.InvalidValue;
    }

    pub fn isCustom(): bool {
        return _.kind == ErrorKind.Custom;
    }

    pub fn formatInto(buf: *CpVec<u8>) {
        appendBytes(buf, _.message);
        if (_.field.len > 0) {
            appendBytes(buf, ": `");
            appendBytes(buf, _.field);
            appendBytes(buf, "`");
        }
        if (_.has_unexpected) {
            appendBytes(buf, " (got ");
            appendBytes(buf, _.unexpected.kindName());
            appendBytes(buf, ")");
        }
        if (_.expected.len > 0) {
            appendBytes(buf, ", expected ");
            appendBytes(buf, _.expected);
        }
    }
}

pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

pub fn bytesCmp(a: []const u8, b: []const u8): i32 {
    let min_len = a.len;
    if (b.len < min_len) {
        min_len = b.len;
    }
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (a[i] > b[i]) {
            return 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

pub fn appendBytes(buf: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        buf.push(s[i]);
        i += 1;
    }
}

pub fn appendU64(buf: *CpVec<u8>, val: u64) {
    if (val == 0) {
        buf.push('0');
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = u8((v % 10) + 48);
        v = v / 10;
        n += 1;
    }
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        buf.push(tmp[i]);
    }
}

pub fn appendI64(buf: *CpVec<u8>, val: i64) {
    if (val < 0) {
        buf.push('-');
        if (val == -9223372036854775808) {
            appendBytes(buf, "9223372036854775808");
            return;
        }
        appendU64(buf, u64(-val));
        return;
    }
    appendU64(buf, u64(val));
}

pub fn appendJsonEscapedStr(buf: *CpVec<u8>, s: []const u8) {
    buf.push('"');
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            buf.push('\\');
            buf.push('"');
        } else if (c == '\\') {
            buf.push('\\');
            buf.push('\\');
        } else if (c == '\n') {
            buf.push('\\');
            buf.push('n');
        } else if (c == '\r') {
            buf.push('\\');
            buf.push('r');
        } else if (c == '\t') {
            buf.push('\\');
            buf.push('t');
        } else if (c == 0x08) {
            buf.push('\\');
            buf.push('b');
        } else if (c == 0x0C) {
            buf.push('\\');
            buf.push('f');
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            appendBytes(buf, "\\u00");
            buf.push(hex[usize((c >> 4) & 0xF)]);
            buf.push(hex[usize(c & 0xF)]);
        } else {
            buf.push(c);
        }
        i += 1;
    }
    buf.push('"');
}

pub fn appendF64(buf: *CpVec<u8>, val: f64) {
    if (val != val) {
        appendBytes(buf, "null");
        return;
    }
    if (val < 0.0) {
        buf.push('-');
        appendPositiveF64(buf, -val);
        return;
    }
    appendPositiveF64(buf, val);
}

fn appendPositiveF64(buf: *CpVec<u8>, val: f64) {
    const int_part = u64(val);
    appendU64(buf, int_part);
    let frac = val - f64(int_part);
    buf.push('.');
    if (frac <= 0.0000001) {
        buf.push('0');
        return;
    }
    let digits: [8]u8 = [0; 8];
    let last_nonzero: usize = 0;
    let i: usize = 0;
    while (i < 6) {
        frac = frac * 10.0;
        let d = u8(frac);
        if (d > 9) {
            d = 9;
        }
        digits[i] = d + 48;
        if (d != 0) {
            last_nonzero = i;
        }
        frac = frac - f64(d);
        i += 1;
    }
    let j: usize = 0;
    while (j <= last_nonzero) {
        buf.push(digits[j]);
        j += 1;
    }
}
