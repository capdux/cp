// Type definitions for CP

import { MonostateErr } from "./format.cp";
export fn utf8LeadByteLen(first: u8): !usize;
export fn utf8CodepointCount(s: &[]u8): !usize;
export fn isPrintableAscii(s: &[]u8): bool;
export fn isTagIdent(s: &[]u8): bool;
export fn AlphabetByte(comptime B: u8): type;
export fn comptimeConcat(comptime A: &[]u8, comptime B: &[]u8): &[]u8;
export fn matchesUnescapedStr(raw_slice: &[]u8, expected: &[]u8): bool;
export enum MonostateErr {
    InvalidType,
    InvalidValue,
    InvalidCharLength,
    InvalidUtf8,
    OutOfRange,
    MissingField,
    ExpectedObject,
    BufferTooSmall,
    OutOfMemory
}

export class FormatBuf {
    buf: [128]u8,
    pos: usize,
    fn init(): FormatBuf;
    fn len(): usize;
    fn remaining(): usize;
    fn clear(_: auto);
    fn writeByte(_: auto, b: u8): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
    fn asSlice(_: auto): &[]u8;
    fn toOwnedSlice(allocator: std.mem.Allocator): ![]u8;
}

export fn formatUnsignedRadix(allocator: std.mem.Allocator, val: u128, radix: u8, uppercase: bool, prefix: &[]u8): ![]u8;
export fn formatSignedDec(allocator: std.mem.Allocator, val: i128): ![]u8;
export fn formatSignedRadix(allocator: std.mem.Allocator, val: i128, bits: u8, radix: u8, uppercase: bool, prefix: &[]u8): ![]u8;
export fn formatUnsignedExp(allocator: std.mem.Allocator, val: u128, uppercase: bool): ![]u8;
export fn formatSignedExp(allocator: std.mem.Allocator, val: i128, uppercase: bool): ![]u8;
export fn writeJsonQuotedStr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn formatDebugChar(allocator: std.mem.Allocator, cp: u21): ![]u8;
export fn encodeCharUtf8(allocator: std.mem.Allocator, cp: u21): ![]u8;
export fn decodeSingleCharUtf8(s: &[]u8): !u21;
import { JsonValue } from "cap:json";
import { MonostateErr } from "./format.cp";
export enum Ordering {
    Less = -1,
    Equal = 0,
    Greater = 1
}

export class MonostateHasher {
    state: u64,
    fn init(): MonostateHasher;
    fn writeByte(_: auto, b: u8);
    fn writeBytes(_: auto, bytes: &[]u8);
    fn writeBool(_: auto, v: bool);
    fn writeU64(_: auto, v: u64);
    fn writeU128(_: auto, v: u128);
    fn writeI128(_: auto, v: i128);
    fn finish(): u64;
}

export fn hashBool(v: bool): u64;
export fn hashU128(v: u128): u64;
export fn hashI128(v: i128): u64;
export fn hashStr(s: &[]u8): u64;
export fn cmpBool(a: bool, b: bool): Ordering;
export fn cmpU128(a: u128, b: u128): Ordering;
export fn cmpI128(a: i128, b: i128): Ordering;
export fn cmpStr(a: &[]u8, b: &[]u8): Ordering;
export fn matchJsonUnsigned(jv: JsonValue, expected: u128): !void;
export fn matchJsonSigned(jv: JsonValue, expected: i128): !void;
export fn matchRawUnsignedJson(src: &[]u8, expected: u128): !void;
export fn matchRawSignedJson(src: &[]u8, expected: i128): !void;
import { JSON, JsonValue } from "cap:json";
import { MonostateErr, formatDebugChar, encodeCharUtf8, decodeSingleCharUtf8, writeJsonQuotedStr } from "./format.cp";
import { Ordering, hashBool, hashU128, cmpBool, cmpU128 } from "./hash_cmp.cp";
export fn MustBeBool(comptime V: bool): type;
export fn MustBeChar(comptime V: u21): type;
import { JSON, JsonValue } from "cap:json";
import { MonostateErr, formatUnsignedRadix, formatUnsignedExp } from "./format.cp";
import { Ordering, hashU128, cmpU128, matchJsonUnsigned, matchRawUnsignedJson } from "./hash_cmp.cp";
export fn MustBeUnsignedImpl(comptime T: type, comptime V: T, comptime label: &[]u8): type;
export fn MustBeU8(comptime V: u8): type;
export fn MustBeU16(comptime V: u16): type;
export fn MustBeU32(comptime V: u32): type;
export fn MustBeU64(comptime V: u64): type;
export fn MustBeU128(comptime V: u128): type;
export fn MustBePosInt(comptime V: u128): type;
import { JSON, JsonValue } from "cap:json";
import { MonostateErr, formatSignedDec, formatSignedRadix, formatSignedExp } from "./format.cp";
import { Ordering, hashI128, cmpI128, matchJsonSigned, matchRawSignedJson } from "./hash_cmp.cp";
export fn MustBeSignedImpl(comptime T: type, comptime V: T, comptime bits: u8, comptime label: &[]u8): type;
export fn MustBeI8(comptime V: i8): type;
export fn MustBeI16(comptime V: i16): type;
export fn MustBeI32(comptime V: i32): type;
export fn MustBeI64(comptime V: i64): type;
export fn MustBeI128(comptime V: i128): type;
export fn MustBeNegInt(comptime V: i128): type;
export fn MustBeInt(comptime V: i128): type;
import { JSON, JsonValue } from "cap:json";
import { MonostateErr, writeJsonQuotedStr } from "./format.cp";
import { Ordering, hashStr, cmpStr } from "./hash_cmp.cp";
import { MustBeBool, MustBeChar } from "./bool_char.cp";
import { MustBeU8, MustBeU16, MustBeU32, MustBeU64, MustBeU128, MustBePosInt } from "./unsigned.cp";
import { MustBeI8, MustBeI16, MustBeI32, MustBeI64, MustBeI128, MustBeNegInt, MustBeInt } from "./signed.cp";
export fn ConstStr(comptime S: &[]u8): type;
export fn MustBeStr(comptime V: &[]u8): type;
export fn MustBe(comptime V: auto): type;
export fn validateJsonField(comptime MarkerType: type, obj: JsonValue, field_name: &[]u8): !MarkerType;
export fn matchJsonField(comptime MarkerType: type, obj: JsonValue, field_name: &[]u8): bool;
export fn matchJsonObjectTag(comptime MarkerType: type, allocator: std.mem.Allocator, json_src: &[]u8, field_name: &[]u8): !bool;
import { JsonValue } from "cap:json";
import { MonostateErr, formatUnsignedRadix, formatSignedDec, formatDebugChar, decodeSingleCharUtf8, writeJsonQuotedStr } from "./format.cp";
export class ValidationReport {
    ok: bool,
    err_kind: MonostateErr?,
    detail: ([]u8)?,
    fn success(): ValidationReport;
    fn failure(allocator: std.mem.Allocator, kind: MonostateErr, found: Unexpected, expected_desc: &[]u8): !ValidationReport;
    fn isOk(): bool;
    fn message(): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BoolVisitor {
    expected: bool,
    fn init(expected: bool): BoolVisitor;
    fn expecting(): &[]u8;
    fn visitBool(v: bool): !void;
    fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): !ValidationReport;
}

export class CharVisitor {
    expected: u21,
    fn init(expected: u21): CharVisitor;
    fn visitChar(v: u21): !void;
    fn visitStr(s: &[]u8): !void;
    fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): !ValidationReport;
}

export class UnsignedVisitor {
    expected: u128,
    type_name: &[]u8,
    fn init(expected: u128, type_name: &[]u8): UnsignedVisitor;
    fn visitI64(v: i64): !void;
    fn visitI128(v: i128): !void;
    fn visitU64(v: u64): !void;
    fn visitU128(v: u128): !void;
    fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): !ValidationReport;
}

export class SignedVisitor {
    expected: i128,
    type_name: &[]u8,
    fn init(expected: i128, type_name: &[]u8): SignedVisitor;
    fn visitI64(v: i64): !void;
    fn visitI128(v: i128): !void;
    fn visitU64(v: u64): !void;
    fn visitU128(v: u128): !void;
    fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): !ValidationReport;
}

export class StrVisitor {
    expected: &[]u8,
    fn init(expected: &[]u8): StrVisitor;
    fn visitStr(s: &[]u8): !void;
    fn visitBytes(b: &[]u8): !void;
    fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): !ValidationReport;
}

import { JSON, JsonValue } from "cap:json";
import { MonostateErr, formatUnsignedRadix, formatSignedDec, formatSignedRadix, formatUnsignedExp, formatSignedExp, formatDebugChar, encodeCharUtf8, writeJsonQuotedStr } from "./format.cp";
import { Ordering, hashBool, hashU128, hashI128, hashStr, cmpBool, cmpU128, cmpI128, cmpStr } from "./hash_cmp.cp";
import { ValidationReport, BoolVisitor, CharVisitor, UnsignedVisitor, SignedVisitor, StrVisitor } from "./visitor.cp";
export class FieldConstraint {
    key: &[]u8,
    expected: MonostateValue,
    fn init(key: &[]u8, expected: MonostateValue): FieldConstraint;
}

export class VariantRule {
    name: &[]u8,
    constraints: &[]FieldConstraint,
    fn init(name: &[]u8, constraints: &[]FieldConstraint): VariantRule;
    fn matchesObject(allocator: std.mem.Allocator, obj: JsonValue): !bool;
}

export fn discriminateObject(allocator: std.mem.Allocator, obj: JsonValue, rules: &[]VariantRule): !(&[]u8)?;
export fn discriminateJson(allocator: std.mem.Allocator, json_src: &[]u8, rules: &[]VariantRule): !(&[]u8)?;
