// Type definitions for CP

import { readFileSync as fsReadFileSync, writeFileSync as fsWriteFileSync } from "cap:fs";
import { writeU16BE, writeU32BE, writeU64BE } from "cap:bin";
import { PlistValue, DictEntry, parseBuffer as bplistParseBuffer } from "bplist-parser";
export enum PlistFormat {
    Xml,
    Binary
}

export fn detectFormat(data: &[]u8): PlistFormat?;
export fn skipWs(src: &[]u8, start: usize): usize;
export fn unescapeXml(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn appendEscapedXml(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class XmlCursor {
    allocator: std.mem.Allocator,
    src: &[]u8,
    pos: usize,
    fn skipPrelude(_: auto);
    fn readTagText(_: auto, close_tag: &[]u8): !&[]u8;
    fn parseValue(_: auto): !PlistValue;
}

export fn parseXml(allocator: std.mem.Allocator, xml: &[]u8): !PlistValue;
export fn parse(allocator: std.mem.Allocator, data: &[]u8): !PlistValue;
export fn writeXmlValue(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: PlistValue, depth: usize): !void;
export fn stringify(allocator: std.mem.Allocator, value: PlistValue): ![]u8;
export fn appendBplistLen(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), marker: u8, n: usize): !void;
export fn encodeBplistObj(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), offsets: &mut std.ArrayList(u32), val: PlistValue): !u16;
export fn createBinary(allocator: std.mem.Allocator, value: PlistValue): ![]u8;
export fn readFileSync(allocator: std.mem.Allocator, file_path: &[]u8): !PlistValue;
export fn writeFileSync(allocator: std.mem.Allocator, file_path: &[]u8, value: PlistValue): !void;
export fn writeBinaryFileSync(allocator: std.mem.Allocator, file_path: &[]u8, value: PlistValue): !void;
