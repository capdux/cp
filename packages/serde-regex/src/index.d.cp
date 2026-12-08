// Type definitions for CP

import { RegexLite } from "regex-lite";
import { isSpace } from "cap:ascii";
export error SerdeRegexError { InvalidRegex, InvalidJson, ExpectedString, ExpectedSequence, ExpectedMap, ExpectedColon, UnexpectedToken, UnterminatedString, InvalidEscape, OutOfMemory }

export class Regex {
    pattern: &[]u8,
    engine: RegexLite,
    fn new(pattern: &[]u8): !Regex;
    fn asStr(): &[]u8;
    fn isMatch(haystack: &[]u8): bool;
}

export class BytesRegex {
    pattern: &[]u8,
    engine: RegexLite,
    fn new(pattern: &[]u8): !BytesRegex;
    fn asStr(): &[]u8;
    fn isMatch(haystack: &[]u8): bool;
}

export class RegexSet {
    pats: &[]&[]u8,
    engines: []RegexLite,
    fn new(alloc: std.mem.Allocator, exprs: &[]&[]u8): !RegexSet;
    fn patterns(): &[]&[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isMatch(haystack: &[]u8): bool;
}

export class BytesRegexSet {
    pats: &[]&[]u8,
    engines: []RegexLite,
    fn new(alloc: std.mem.Allocator, exprs: &[]&[]u8): !BytesRegexSet;
    fn patterns(): &[]&[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isMatch(haystack: &[]u8): bool;
}

export fn Serde(comptime T: type): type;
export fn writeJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class JsonCursor {
    input: &[]u8,
    pos: usize,
    fn init(input: &[]u8): JsonCursor;
    fn skipWs(_: auto);
    fn peek(_: auto): u8?;
    fn tryConsumeNull(_: auto): bool;
    fn expectByte(_: auto, expected: u8): !void;
    fn expectEof(_: auto): !void;
    fn readString(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn readStringArray(alloc: std.mem.Allocator, cur: &mut JsonCursor): !&[]&[]u8;
export class RegexVecVisitor {
    fn expecting(): &[]u8;
    fn visitSeq(alloc: std.mem.Allocator, cur: &mut JsonCursor): !std.ArrayList(Regex);
}

export class BytesRegexVecVisitor {
    fn expecting(): &[]u8;
    fn visitSeq(alloc: std.mem.Allocator, cur: &mut JsonCursor): !std.ArrayList(BytesRegex);
}

export class RegexHashMapVisitor {
    fn expecting(): &[]u8;
    fn visitMap(alloc: std.mem.Allocator, cur: &mut JsonCursor): !std.StringHashMap(Regex);
}

export class BytesRegexHashMapVisitor {
    fn expecting(): &[]u8;
    fn visitMap(alloc: std.mem.Allocator, cur: &mut JsonCursor): !std.StringHashMap(BytesRegex);
}

export fn deserializeRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex;
export fn deserializeOptionRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex?;
export fn deserializeRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet;
export fn deserializeOptionRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet?;
export fn deserializeRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex);
export fn deserializeOptionRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex)?;
export fn deserializeRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex);
export fn deserializeOptionRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex)?;
export fn deserializeBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex;
export fn deserializeOptionBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex?;
export fn deserializeBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet;
export fn deserializeOptionBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet?;
export fn deserializeBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex);
export fn deserializeOptionBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex)?;
export fn deserializeBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex);
export fn deserializeOptionBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex)?;
export fn serializeRegex(alloc: std.mem.Allocator, re: Regex): ![]u8;
export fn serializeOptionRegex(alloc: std.mem.Allocator, opt: Regex?): ![]u8;
export fn serializeRegexSet(alloc: std.mem.Allocator, set: &RegexSet): ![]u8;
export fn serializeOptionRegexSet(alloc: std.mem.Allocator, opt: (&RegexSet)?): ![]u8;
export fn serializeRegexVec(alloc: std.mem.Allocator, items: &[]Regex): ![]u8;
export fn serializeOptionRegexVec(alloc: std.mem.Allocator, opt: (&[]Regex)?): ![]u8;
export fn serializeRegexMap(alloc: std.mem.Allocator, map: &std.StringHashMap(Regex)): ![]u8;
export fn serializeBytesRegex(alloc: std.mem.Allocator, re: BytesRegex): ![]u8;
export fn serializeOptionBytesRegex(alloc: std.mem.Allocator, opt: BytesRegex?): ![]u8;
export fn serializeBytesRegexSet(alloc: std.mem.Allocator, set: &BytesRegexSet): ![]u8;
export fn serializeOptionBytesRegexSet(alloc: std.mem.Allocator, opt: (&BytesRegexSet)?): ![]u8;
export fn serializeBytesRegexVec(alloc: std.mem.Allocator, items: &[]BytesRegex): ![]u8;
export fn serializeOptionBytesRegexVec(alloc: std.mem.Allocator, opt: (&[]BytesRegex)?): ![]u8;
export fn serializeBytesRegexMap(alloc: std.mem.Allocator, map: &std.StringHashMap(BytesRegex)): ![]u8;
export fn deserialize(comptime T: type, alloc: std.mem.Allocator, json_str: &[]u8): !T;
export fn serialize(alloc: std.mem.Allocator, value: auto): ![]u8;
