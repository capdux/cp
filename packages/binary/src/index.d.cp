// Type definitions for CP

import { readU16BE, readU16LE, readU32BE, readU32LE, readU64BE, readU64LE, indexOfBytes } from "cap:bin";
import { VarValue, Vars } from "./vars.cp";
export fn decodeLEu(bytes: &[]u8): u64;
export fn decodeBEu(bytes: &[]u8): u64;
export fn decodeLEs(bytes: &[]u8): i64;
export fn decodeBEs(bytes: &[]u8): i64;
export class BinaryParser {
    alloc: std.mem.Allocator,
    data: &[]u8,
    offset: usize,
    root_vars: &mut Vars,
    vars: &mut Vars,
    last_err: anyerror?,
    fn init(alloc: std.mem.Allocator, data: &[]u8): !BinaryParser;
    fn deinit(_: auto);
    fn setVar(_: auto, name: &[]u8, val: VarValue);
    fn readUnsigned(_: auto, name: &[]u8, bytes: usize, big_endian: bool): &mut BinaryParser;
    fn readSigned(_: auto, name: &[]u8, bytes: usize, big_endian: bool): &mut BinaryParser;
    fn word8(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8u(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8le(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8lu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8be(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8bu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8s(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8ls(_: auto, name: &[]u8): &mut BinaryParser;
    fn word8bs(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16le(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16lu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16ls(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16be(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16bu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word16bs(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32le(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32lu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32ls(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32be(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32bu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word32bs(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64le(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64lu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64ls(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64be(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64bu(_: auto, name: &[]u8): &mut BinaryParser;
    fn word64bs(_: auto, name: &[]u8): &mut BinaryParser;
    fn buffer(_: auto, name: &[]u8, size: usize): &mut BinaryParser;
    fn bufferByVar(_: auto, name: &[]u8, size_var: &[]u8): &mut BinaryParser;
    fn skip(_: auto, bytes: usize): &mut BinaryParser;
    fn skipByVar(_: auto, size_var: &[]u8): &mut BinaryParser;
    fn scan(_: auto, name: &[]u8, search: &[]u8): &mut BinaryParser;
    fn tap(_: auto, cb: TapFn, ctx: usize): &mut BinaryParser;
    fn into(_: auto, key: &[]u8, cb: TapFn, ctx: usize): &mut BinaryParser;
    fn peek(_: auto, cb: TapFn, ctx: usize): &mut BinaryParser;
    fn loop(_: auto, cb: LoopFn, ctx: usize): &mut BinaryParser;
    fn flush(_: auto): &mut BinaryParser;
    fn eof(): bool;
    fn remaining(): usize;
}

export class BinaryStream {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    ended: bool,
    fn init(alloc: std.mem.Allocator): BinaryStream;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !void;
    fn end(_: auto);
    fn length(): usize;
    fn toParser(): !BinaryParser;
}

export fn parse(alloc: std.mem.Allocator, data: &[]u8): !BinaryParser;
export fn stream(alloc: std.mem.Allocator): BinaryStream;
