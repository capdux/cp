// Type definitions for CP

export fn nlmsgAlign(length: usize): usize;
export fn nlaAlign(length: usize): usize;
export class NetlinkFlags {
    bits: u16,
    fn empty(): NetlinkFlags;
    fn fromBits(raw_bits: u16): NetlinkFlags;
    fn raw(): u16;
    fn contains(mask: u16): bool;
    fn insert(_: auto, mask: u16);
    fn remove(_: auto, mask: u16);
    fn isRequest(): bool;
    fn isMultipart(): bool;
    fn isAck(): bool;
    fn isEcho(): bool;
    fn isDump(): bool;
    fn isDumpIntr(): bool;
    fn isDumpFiltered(): bool;
    fn isCreate(): bool;
    fn isExcl(): bool;
    fn isReplace(): bool;
    fn isAppend(): bool;
    fn isCapped(): bool;
    fn isAckTlvs(): bool;
}

import { readU16LE, readU16BE, readU32LE, readU32BE, readU64LE, readU64BE, writeU16LE, writeU16BE, writeU32LE, writeU32BE, writeU64LE, writeU64BE } from "cap:bin";
export enum NetlinkDecodeErr {
    InvalidBufferLength,
    InvalidMacAddress,
    InvalidIpAddress,
    InvalidNumber,
    InvalidUtf8,
    NlaBufferTooSmall,
    NlaLengthMismatch,
    NlaInvalidLength,
    BufferTooSmall,
    InvalidHeaderLength,
    UnsupportedMessageType,
    OutOfMemory
}

export enum IpAddrKind {
    V4 = 4,
    V6 = 6
}

export class IpAddr {
    kind: IpAddrKind,
    v4: [4]u8,
    v6: [16]u8,
    fn fromV4(bytes: [4]u8): IpAddr;
    fn fromV6(bytes: [16]u8): IpAddr;
    fn isV4(): bool;
    fn isV6(): bool;
    fn eql(other: IpAddr): bool;
    fn byteLen(): usize;
    fn emit(buf: []u8): !void;
}

export fn parseMac(payload: &[]u8): ![6]u8;
export fn parse_mac(payload: &[]u8): ![6]u8;
export fn parseIpv4(payload: &[]u8): ![4]u8;
export fn parseIpv6(payload: &[]u8): ![16]u8;
export fn parse_ipv6(payload: &[]u8): ![16]u8;
export fn parseIp(payload: &[]u8): !IpAddr;
export fn parse_ip(payload: &[]u8): !IpAddr;
export fn parseString(allocator: std.mem.Allocator, payload: &[]u8): ![]u8;
export fn parse_string(allocator: std.mem.Allocator, payload: &[]u8): ![]u8;
export fn parseStringSlice(payload: &[]u8): !&[]u8;
export fn parseU8(payload: &[]u8): !u8;
export fn parse_u8(payload: &[]u8): !u8;
export fn parseI8(payload: &[]u8): !i8;
export fn parse_i8(payload: &[]u8): !i8;
export fn parseU16Le(payload: &[]u8): !u16;
export fn parseU16Be(payload: &[]u8): !u16;
export fn parseU16(payload: &[]u8): !u16;
export fn emitU16Le(buf: []u8, value: u16): !void;
export fn emitU16Be(buf: []u8, value: u16): !void;
export fn emitU16(buf: []u8, value: u16): !void;
export fn parseU32Le(payload: &[]u8): !u32;
export fn parseU32Be(payload: &[]u8): !u32;
export fn parseU32(payload: &[]u8): !u32;
export fn emitU32Le(buf: []u8, value: u32): !void;
export fn emitU32Be(buf: []u8, value: u32): !void;
export fn emitU32(buf: []u8, value: u32): !void;
export fn parseU64Le(payload: &[]u8): !u64;
export fn parseU64Be(payload: &[]u8): !u64;
export fn parseU64(payload: &[]u8): !u64;
export fn emitU64Le(buf: []u8, value: u64): !void;
export fn emitU64Be(buf: []u8, value: u64): !void;
export fn emitU64(buf: []u8, value: u64): !void;
export fn parseU128Le(payload: &[]u8): !u128;
export fn parseU128Be(payload: &[]u8): !u128;
export fn parseU128(payload: &[]u8): !u128;
export fn emitU128Le(buf: []u8, value: u128): !void;
export fn emitU128Be(buf: []u8, value: u128): !void;
export fn emitU128(buf: []u8, value: u128): !void;
export fn parseI16Le(payload: &[]u8): !i16;
export fn parseI16Be(payload: &[]u8): !i16;
export fn parseI16(payload: &[]u8): !i16;
export fn emitI16Le(buf: []u8, value: i16): !void;
export fn emitI16Be(buf: []u8, value: i16): !void;
export fn emitI16(buf: []u8, value: i16): !void;
export fn parseI32Le(payload: &[]u8): !i32;
export fn parseI32Be(payload: &[]u8): !i32;
export fn parseI32(payload: &[]u8): !i32;
export fn emitI32Le(buf: []u8, value: i32): !void;
export fn emitI32Be(buf: []u8, value: i32): !void;
export fn emitI32(buf: []u8, value: i32): !void;
export fn parseI64Le(payload: &[]u8): !i64;
export fn parseI64Be(payload: &[]u8): !i64;
export fn parseI64(payload: &[]u8): !i64;
export fn emitI64Le(buf: []u8, value: i64): !void;
export fn emitI64Be(buf: []u8, value: i64): !void;
export fn emitI64(buf: []u8, value: i64): !void;
export fn parseI128Le(payload: &[]u8): !i128;
export fn parseI128Be(payload: &[]u8): !i128;
export fn parseI128(payload: &[]u8): !i128;
export fn emitI128Le(buf: []u8, value: i128): !void;
export fn emitI128Be(buf: []u8, value: i128): !void;
export fn emitI128(buf: []u8, value: i128): !void;
export class EthernetProtocol {
    code: u16,
    fn fromU16(raw: u16): EthernetProtocol;
    fn value(): u16;
    fn eql(other: EthernetProtocol): bool;
    fn name(): (&[]u8)?;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

import { NetlinkDecodeErr, parseI32, emitI32 } from "./parsers.cp";
export class DecodeDiagnostic {
    msg: &[]u8,
    owned: bool,
    fn fromSlice(allocator: std.mem.Allocator, text: &[]u8): !DecodeDiagnostic;
    fn fromStatic(text: &[]u8): DecodeDiagnostic;
    fn message(): &[]u8;
    fn context(allocator: std.mem.Allocator, prefix: &[]u8): !DecodeDiagnostic;
    fn invalidBuffer(allocator: std.mem.Allocator, name: &[]u8, received: usize, minimum_length: usize): !DecodeDiagnostic;
    fn invalidMacAddress(allocator: std.mem.Allocator, received: usize): !DecodeDiagnostic;
    fn invalidIpAddress(allocator: std.mem.Allocator, received: usize): !DecodeDiagnostic;
    fn invalidNumber(allocator: std.mem.Allocator, expected: usize, received: usize): !DecodeDiagnostic;
    fn nlaBufferTooSmall(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): !DecodeDiagnostic;
    fn nlaLengthMismatch(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): !DecodeDiagnostic;
    fn nlaInvalidLength(allocator: std.mem.Allocator, buffer_len: usize, nla_len: usize): !DecodeDiagnostic;
    fn bufferTooSmall(allocator: std.mem.Allocator, buffer_len: usize, value_len: usize): !DecodeDiagnostic;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ErrorBuffer {
    buffer: &[]u8,
    fn init(buf: &[]u8): ErrorBuffer;
    fn initChecked(buf: &[]u8): !ErrorBuffer;
    fn new_checked(buf: &[]u8): !ErrorBuffer;
    fn checkBufferLength(): !void;
    fn intoInner(): &[]u8;
    fn code(): i32?;
    fn rawCode(): i32;
    fn payload(): &[]u8;
}

export class ErrorBufferMut {
    buffer: []u8,
    fn init(buf: []u8): ErrorBufferMut;
    fn initChecked(buf: []u8): !ErrorBufferMut;
    fn setCode(_: auto, value: i32);
    fn set_code(_: auto, value: i32);
    fn code(): i32?;
    fn payloadMut(_: auto): []u8;
    fn payload_mut(_: auto): []u8;
}

export class ErrorMessage {
    code: i32?,
    header: []u8,
    owned: bool,
    fn initAck(allocator: std.mem.Allocator, orig_header: &[]u8): !ErrorMessage;
    fn initNack(allocator: std.mem.Allocator, err_code: i32, orig_header: &[]u8): !ErrorMessage;
    fn rawCode(): i32;
    fn raw_code(): i32;
    fn isAck(): bool;
    fn isNack(): bool;
    fn absErrno(): u32;
    fn bufferLen(): usize;
    fn buffer_len(): usize;
    fn emit(buf: []u8): !void;
    fn parse(allocator: std.mem.Allocator, eb: ErrorBuffer): !ErrorMessage;
    fn parseBytes(allocator: std.mem.Allocator, bytes: &[]u8): !ErrorMessage;
    fn eql(other: ErrorMessage): bool;
    fn clone(allocator: std.mem.Allocator): !ErrorMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { NetlinkDecodeErr, parseI32, emitI32 } from "./parsers.cp";
export class DoneBuffer {
    buffer: &[]u8,
    fn init(buf: &[]u8): DoneBuffer;
    fn initChecked(buf: &[]u8): !DoneBuffer;
    fn new_checked(buf: &[]u8): !DoneBuffer;
    fn checkBufferLength(): !void;
    fn intoInner(): &[]u8;
    fn code(): i32;
    fn extendedAck(): &[]u8;
    fn extended_ack(): &[]u8;
}

export class DoneBufferMut {
    buffer: []u8,
    fn init(buf: []u8): DoneBufferMut;
    fn initChecked(buf: []u8): !DoneBufferMut;
    fn code(): i32;
    fn setCode(_: auto, value: i32);
    fn set_code(_: auto, value: i32);
    fn extendedAckMut(_: auto): []u8;
    fn extended_ack_mut(_: auto): []u8;
}

export class DoneMessage {
    code: i32,
    extended_ack: []u8,
    owned: bool,
    fn init(allocator: std.mem.Allocator, err_code: i32, ack_bytes: &[]u8): !DoneMessage;
    fn default(): DoneMessage;
    fn bufferLen(): usize;
    fn buffer_len(): usize;
    fn emit(buf: []u8): !void;
    fn parse(allocator: std.mem.Allocator, db: DoneBuffer): !DoneMessage;
    fn parseBytes(allocator: std.mem.Allocator, bytes: &[]u8): !DoneMessage;
    fn eql(other: DoneMessage): bool;
    fn clone(allocator: std.mem.Allocator): !DoneMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { NLA_F_NESTED, NLA_F_NET_BYTEORDER, NLA_TYPE_MASK, NLA_ALIGNTO, NLA_HEADER_SIZE, nlaAlign } from "./constants.cp";
import { NetlinkDecodeErr, parseU16, emitU16 } from "./parsers.cp";
export class NlaBuffer {
    buffer: &[]u8,
    fn init(buf: &[]u8): NlaBuffer;
    fn initChecked(buf: &[]u8): !NlaBuffer;
    fn new_checked(buf: &[]u8): !NlaBuffer;
    fn checkBufferLength(): !void;
    fn intoInner(): &[]u8;
    fn kind(): u16;
    fn rawKind(): u16;
    fn nestedFlag(): bool;
    fn nested_flag(): bool;
    fn networkByteOrderFlag(): bool;
    fn network_byte_order_flag(): bool;
    fn length(): u16;
    fn alignedLength(): usize;
    fn valueLength(): usize;
    fn value_length(): usize;
    fn value(): &[]u8;
}

export class NlaBufferMut {
    buffer: []u8,
    fn init(buf: []u8): NlaBufferMut;
    fn kind(): u16;
    fn rawKind(): u16;
    fn length(): u16;
    fn setKind(_: auto, attr_kind: u16);
    fn set_kind(_: auto, attr_kind: u16);
    fn setNestedFlag(_: auto);
    fn set_nested_flag(_: auto);
    fn setNetworkByteOrderFlag(_: auto);
    fn set_network_byte_order_flag(_: auto);
    fn setLength(_: auto, attr_len: u16);
    fn set_length(_: auto, attr_len: u16);
    fn valueLength(): usize;
    fn valueMut(_: auto): []u8;
    fn value_mut(_: auto): []u8;
}

export class DefaultNla {
    kind_val: u16,
    value_bytes: []u8,
    owned: bool,
    fn init(allocator: std.mem.Allocator, attr_kind: u16, val: &[]u8): !DefaultNla;
    fn kind(): u16;
    fn baseKind(): u16;
    fn value(): &[]u8;
    fn valueLen(): usize;
    fn value_len(): usize;
    fn isNested(): bool;
    fn is_nested(): bool;
    fn isNetworkByteOrder(): bool;
    fn is_network_byteorder(): bool;
    fn bufferLen(): usize;
    fn buffer_len(): usize;
    fn emit(buf: []u8): !void;
    fn parse(allocator: std.mem.Allocator, nb: NlaBuffer): !DefaultNla;
    fn eql(other: DefaultNla): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn nlaSliceBufferLen(nlas: &[]DefaultNla): usize;
export fn emitNlaSlice(nlas: &[]DefaultNla, buf: []u8): !void;
export class NlasIterator {
    position: usize,
    buffer: &[]u8,
    fn init(buf: &[]u8): NlasIterator;
    fn next(_: auto): !NlaBuffer?;
    fn remaining(): &[]u8;
}

import { NETLINK_HEADER_LEN, NLMSG_ALIGNTO, nlmsgAlign, NetlinkFlags } from "./constants.cp";
import { NetlinkDecodeErr, parseU16, parseU32, emitU16, emitU32 } from "./parsers.cp";
export class NetlinkBuffer {
    buffer: &[]u8,
    fn init(buf: &[]u8): NetlinkBuffer;
    fn initChecked(buf: &[]u8): !NetlinkBuffer;
    fn new_checked(buf: &[]u8): !NetlinkBuffer;
    fn checkBufferLength(): !void;
    fn intoInner(): &[]u8;
    fn length(): u32;
    fn messageType(): u16;
    fn message_type(): u16;
    fn flags(): u16;
    fn flagsSet(): NetlinkFlags;
    fn sequenceNumber(): u32;
    fn sequence_number(): u32;
    fn portNumber(): u32;
    fn port_number(): u32;
    fn payloadLength(): usize;
    fn payload_length(): usize;
    fn payload(): &[]u8;
}

export class NetlinkBufferMut {
    buffer: []u8,
    fn init(buf: []u8): NetlinkBufferMut;
    fn initChecked(buf: []u8): !NetlinkBufferMut;
    fn length(): u32;
    fn setLength(_: auto, value: u32);
    fn set_length(_: auto, value: u32);
    fn setMessageType(_: auto, value: u16);
    fn set_message_type(_: auto, value: u16);
    fn setFlags(_: auto, value: u16);
    fn set_flags(_: auto, value: u16);
    fn setSequenceNumber(_: auto, value: u32);
    fn set_sequence_number(_: auto, value: u32);
    fn setPortNumber(_: auto, value: u32);
    fn set_port_number(_: auto, value: u32);
    fn payloadMut(_: auto): []u8;
    fn payload_mut(_: auto): []u8;
}

export class NetlinkHeader {
    length: u32,
    message_type: u16,
    flags: u16,
    sequence_number: u32,
    port_number: u32,
    fn default(): NetlinkHeader;
    fn init(msg_len: u32, msg_type: u16, hdr_flags: u16, seq: u32, port: u32): NetlinkHeader;
    fn bufferLen(): usize;
    fn buffer_len(): usize;
    fn emit(buf: []u8): !void;
    fn parse(nb: NetlinkBuffer): NetlinkHeader;
    fn parseBytes(bytes: &[]u8): !NetlinkHeader;
    fn hasFlag(mask: u16): bool;
    fn setFlag(_: auto, mask: u16);
    fn clearFlag(_: auto, mask: u16);
    fn eql(other: NetlinkHeader): bool;
}

export class NetlinkPacketIterator {
    buffer: &[]u8,
    offset: usize,
    fn init(buf: &[]u8): NetlinkPacketIterator;
    fn next(_: auto): !NetlinkBuffer?;
    fn remaining(): &[]u8;
}

import { NLMSG_NOOP, NLMSG_ERROR, NLMSG_DONE, NLMSG_OVERRUN, NETLINK_HEADER_LEN } from "./constants.cp";
import { NetlinkDecodeErr } from "./parsers.cp";
import { ErrorBuffer, ErrorMessage } from "./decode_error.cp";
import { DoneBuffer, DoneMessage } from "./done.cp";
import { NetlinkBuffer, NetlinkHeader } from "./buffer.cp";
export class RawInnerMessage {
    msg_type: u16,
    data: []u8,
    owned: bool,
    fn init(allocator: std.mem.Allocator, msg_type: u16, bytes: &[]u8): !RawInnerMessage;
    fn messageType(): u16;
    fn bufferLen(): usize;
    fn serialize(buf: []u8): !void;
    fn deserialize(allocator: std.mem.Allocator, header: NetlinkHeader, payload: &[]u8): !RawInnerMessage;
    fn eql(other: RawInnerMessage): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn NetlinkPayload(comptime I: type): type;
export fn NetlinkMessage(comptime I: type): type;
