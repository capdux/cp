// Type definitions for CP

export class AsciiChar {
    value: u8,
    fn new(c: u8): AsciiChar;
    fn tryNew(c: u8): AsciiChar?;
    fn asByte(): u8;
    fn eql(other: AsciiChar): bool;
    fn isNull(): bool;
    fn isDigit(): bool;
    fn isHexDigit(): bool;
    fn twoDigits(d: u32): [2]AsciiChar;
    fn twoHexDigits(d: u32): [2]AsciiChar;
}

export fn isAsciiStr(src: &[]u8): bool;
export class AsciiStr {
    bytes: &[]u8,
    fn empty(): AsciiStr;
    fn fromBytes(src: &[]u8): AsciiStr;
    fn tryFromBytes(src: &[]u8): AsciiStr?;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn at(index: usize): AsciiChar;
    fn eql(other: AsciiStr): bool;
}

export fn newSized8(src: &[]u8): [8]AsciiChar;
export class EscapeTable {
    entries: [29][2]u8,
    fn init(): EscapeTable;
}

export fn getEscaped(byte: u8): [2]u8?;
export fn writeEscapedStr(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;
export fn writeEscapedChar(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;
export fn escapedHtmlLen(src: &[]u8): usize;
export fn needsHtmlEscape(src: &[]u8): bool;
import { writeEscapedStr, writeEscapedChar } from "./html.cp";
export enum EscaperKind {
    Html,
    Text
}

export class Html {
    fn writeEscaped(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;
    fn escapeToString(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
}

export class Text {
    fn writeEscaped(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;
    fn escapeToString(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
}

export class Escaped {
    src: &[]u8,
    kind: EscaperKind,
    fn writeTo(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn raw(): &[]u8;
}

export fn escape(src: &[]u8, kind: EscaperKind): Escaped;
export fn escapeHtml(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;
export fn escapeHtmlToString(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn escapeHtmlChar(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;
