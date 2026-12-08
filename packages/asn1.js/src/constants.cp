// asn1.js/src/constants.cp — ASN.1 DER tag classes, universal tags, and string character validators
const std = @import("std");
import { strEq, isDigit, isAlpha } from "cap:ascii";

pub err Asn1Error {
    UnexpectedEof,
    InvalidTag,
    InvalidLength,
    IndefiniteLengthPrimitive,
    LengthOverflow,
    TagMismatch,
    InvalidBoolean,
    InvalidInteger,
    InvalidBitString,
    InvalidOid,
    InvalidString,
    InvalidTime,
    PemSectionNotFound,
    InvalidBase64,
    SchemaMismatch,
    MissingRequiredField,
    OutOfMemory,
}

pub enum TagClass {
    Universal = 0,
    Application = 1,
    Context = 2,
    Private = 3,
}

pub fn tagClassToName(cls: TagClass): []const u8 {
    return match (cls) {
        .Universal => "universal",
        .Application => "application",
        .Context => "context",
        .Private => "private",
    };
}

pub fn tagClassFromName(name: []const u8): TagClass? {
    if (strEq(name, "universal")) { return TagClass.Universal; }
    if (strEq(name, "application")) { return TagClass.Application; }
    if (strEq(name, "context")) { return TagClass.Context; }
    if (strEq(name, "private")) { return TagClass.Private; }
    return null;
}

pub fn tagClassFromBits(bits: u8): TagClass {
    return match (bits & 0x03) {
        0 => TagClass.Universal,
        1 => TagClass.Application,
        2 => TagClass.Context,
        else => TagClass.Private,
    };
}

pub enum DerTag {
    End = 0x00,
    Bool = 0x01,
    Int = 0x02,
    BitStr = 0x03,
    OctStr = 0x04,
    Null = 0x05,
    ObjId = 0x06,
    ObjDesc = 0x07,
    External = 0x08,
    Real = 0x09,
    Enum = 0x0a,
    Embed = 0x0b,
    Utf8Str = 0x0c,
    RelativeOid = 0x0d,
    Seq = 0x10,
    Set = 0x11,
    NumStr = 0x12,
    PrintStr = 0x13,
    T61Str = 0x14,
    VideoStr = 0x15,
    Ia5Str = 0x16,
    UtcTime = 0x17,
    GenTime = 0x18,
    GraphStr = 0x19,
    Iso646Str = 0x1a,
    GenStr = 0x1b,
    UniStr = 0x1c,
    CharStr = 0x1d,
    BmpStr = 0x1e,
}

pub fn derTagToName(tag_num: u32): ([]const u8)? {
    return match (tag_num) {
        0x00 => "end",
        0x01 => "bool",
        0x02 => "int",
        0x03 => "bitstr",
        0x04 => "octstr",
        0x05 => "null_",
        0x06 => "objid",
        0x07 => "objDesc",
        0x08 => "external",
        0x09 => "real",
        0x0a => "enum",
        0x0b => "embed",
        0x0c => "utf8str",
        0x0d => "relativeOid",
        0x10 => "seq",
        0x11 => "set",
        0x12 => "numstr",
        0x13 => "printstr",
        0x14 => "t61str",
        0x15 => "videostr",
        0x16 => "ia5str",
        0x17 => "utctime",
        0x18 => "gentime",
        0x19 => "graphstr",
        0x1a => "iso646str",
        0x1b => "genstr",
        0x1c => "unistr",
        0x1d => "charstr",
        0x1e => "bmpstr",
        else => null,
    };
}

pub fn derTagFromName(name: []const u8): u32? {
    if (strEq(name, "end")) { return 0x00; }
    if (strEq(name, "bool")) { return 0x01; }
    if (strEq(name, "int")) { return 0x02; }
    if (strEq(name, "bitstr")) { return 0x03; }
    if (strEq(name, "octstr")) { return 0x04; }
    if (strEq(name, "null_")) { return 0x05; }
    if (strEq(name, "objid")) { return 0x06; }
    if (strEq(name, "objDesc")) { return 0x07; }
    if (strEq(name, "external")) { return 0x08; }
    if (strEq(name, "real")) { return 0x09; }
    if (strEq(name, "enum")) { return 0x0a; }
    if (strEq(name, "embed")) { return 0x0b; }
    if (strEq(name, "utf8str")) { return 0x0c; }
    if (strEq(name, "relativeOid")) { return 0x0d; }
    if (strEq(name, "seq") || strEq(name, "seqof")) { return 0x10; }
    if (strEq(name, "set") || strEq(name, "setof")) { return 0x11; }
    if (strEq(name, "numstr")) { return 0x12; }
    if (strEq(name, "printstr")) { return 0x13; }
    if (strEq(name, "t61str")) { return 0x14; }
    if (strEq(name, "videostr")) { return 0x15; }
    if (strEq(name, "ia5str")) { return 0x16; }
    if (strEq(name, "utctime")) { return 0x17; }
    if (strEq(name, "gentime")) { return 0x18; }
    if (strEq(name, "graphstr")) { return 0x19; }
    if (strEq(name, "iso646str")) { return 0x1a; }
    if (strEq(name, "genstr")) { return 0x1b; }
    if (strEq(name, "unistr")) { return 0x1c; }
    if (strEq(name, "charstr")) { return 0x1d; }
    if (strEq(name, "bmpstr")) { return 0x1e; }
    return null;
}

/// Validate ASN.1 NumericString: digits `0-9` and space only.
pub fn isNumstr(s: []const u8): bool {
    for (ch of s) {
        if (!isDigit(ch) && ch != ' ') { return false; }
    }
    return true;
}

/// Validate ASN.1 PrintableString: `[A-Za-z0-9 '()+,-./:=?]`.
pub fn isPrintstr(s: []const u8): bool {
    for (ch of s) {
        if (isAlpha(ch) || isDigit(ch)) { continue; }
        if (ch == ' ' || ch == '\'' || ch == '(' || ch == ')' || ch == '+' ||
            ch == ',' || ch == '-' || ch == '.' || ch == '/' || ch == ':' ||
            ch == '=' || ch == '?') {
            continue;
        }
        return false;
    }
    return true;
}

/// Validate ASN.1 IA5String (7-bit ASCII).
pub fn isIa5str(s: []const u8): bool {
    for (ch of s) {
        if (ch > 0x7f) { return false; }
    }
    return true;
}
