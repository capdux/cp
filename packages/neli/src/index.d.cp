// Type definitions for CP

export fn nlmsgAlign(len: usize): usize;
export fn nlaAlign(len: usize): usize;
export fn alignPadding(len: usize): usize;
import { NLMSG_ALIGNTO, alignPadding, nlmsgAlign } from "./consts_nl.cp";
export class Buffer {
    allocator: std.mem.Allocator,
    data: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): Buffer;
    fn fromSlice(allocator: std.mem.Allocator, bytes: &[]u8): !Buffer;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Buffer;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn clear(_: auto);
    fn appendSlice(_: auto, bytes: &[]u8): !void;
    fn appendByte(_: auto, b: u8): !void;
    fn appendU16Le(_: auto, v: u16): !void;
    fn appendU32Le(_: auto, v: u32): !void;
    fn appendI32Le(_: auto, v: i32): !void;
    fn appendU64Le(_: auto, v: u64): !void;
    fn appendU16Be(_: auto, v: u16): !void;
    fn appendU32Be(_: auto, v: u32): !void;
    fn appendCString(_: auto, s: &[]u8): !void;
    fn padToAlign(_: auto): !void;
    fn eqlSlice(other: &[]u8): bool;
}

export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn position(): usize;
    fn remainingSlice(): &[]u8;
    fn readBytes(_: auto, n: usize): !&[]u8;
    fn readU8(_: auto): !u8;
    fn readU16Le(_: auto): !u16;
    fn readU32Le(_: auto): !u32;
    fn readI32Le(_: auto): !i32;
    fn readU64Le(_: auto): !u64;
    fn readU16Be(_: auto): !u16;
    fn readU32Be(_: auto): !u32;
    fn skip(_: auto, n: usize): !void;
    fn skipAlignPadding(_: auto, unaligned_len: usize);
}

export fn parseCStringSlice(raw: &[]u8): &[]u8;
export class Groups {
    allocator: std.mem.Allocator,
    groups: std.ArrayListUnmanaged(u32),
    fn empty(allocator: std.mem.Allocator): Groups;
    fn fromBitmask(allocator: std.mem.Allocator, bitmask: u32): !Groups;
    fn deinit(_: auto);
    fn addGroup(_: auto, group_id: u32): !void;
    fn removeGroup(_: auto, group_id: u32): bool;
    fn contains(group_id: u32): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBitmask(): u32;
    fn asSlice(): &[]u32;
}

export class NlmFFlags {
    bits: u16,
    fn empty(): NlmFFlags;
    fn fromBits(bits: u16): NlmFFlags;
    fn rawBits(): u16;
    fn set(_: auto, mask: u16);
    fn clear(_: auto, mask: u16);
    fn contains(mask: u16): bool;
    fn with(mask: u16): NlmFFlags;
    fn eql(other: NlmFFlags): bool;
}

import { NLA_HDRLEN, NlaFlags, alignPadding, nlaAlign } from "./consts_nl.cp";
import { Buffer, ByteReader, NeliErr, parseCStringSlice } from "./types.cp";
export class AttrHeader {
    nla_len: u16,
    nla_type: u16,
    fn init(attr_type: u16, payload_len: usize, is_nested: bool, is_net_byteorder: bool): !AttrHeader;
    fn attrType(): u16;
    fn isNested(): bool;
    fn isNetByteorder(): bool;
    fn payloadLen(): usize;
    fn alignedTotalLen(): usize;
}

export class Nlattr {
    nla_type: u16,
    is_nested: bool,
    is_net_byteorder: bool,
    payload: Buffer,
    fn initBytes(allocator: std.mem.Allocator, attr_type: u16, bytes: &[]u8): !Nlattr;
    fn initFlag(allocator: std.mem.Allocator, attr_type: u16): !Nlattr;
    fn initU8(allocator: std.mem.Allocator, attr_type: u16, val: u8): !Nlattr;
    fn initU16(allocator: std.mem.Allocator, attr_type: u16, val: u16): !Nlattr;
    fn initU32(allocator: std.mem.Allocator, attr_type: u16, val: u32): !Nlattr;
    fn initI32(allocator: std.mem.Allocator, attr_type: u16, val: i32): !Nlattr;
    fn initU64(allocator: std.mem.Allocator, attr_type: u16, val: u64): !Nlattr;
    fn initString(allocator: std.mem.Allocator, attr_type: u16, text: &[]u8): !Nlattr;
    fn initNested(allocator: std.mem.Allocator, attr_type: u16, children: &[]Nlattr): !Nlattr;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Nlattr;
    fn attrType(): u16;
    fn payloadBytes(): &[]u8;
    fn unalignedLen(): usize;
    fn alignedLen(): usize;
    fn getPayloadAsU8(): !u8;
    fn getPayloadAsU16(): !u16;
    fn getPayloadAsU32(): !u32;
    fn getPayloadAsI32(): !i32;
    fn getPayloadAsU64(): !u64;
    fn getPayloadAsString(): &[]u8;
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader): !Nlattr;
}

export class AttrList {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(Nlattr),
    fn init(allocator: std.mem.Allocator): AttrList;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, attr: Nlattr): !void;
    fn pushU16(_: auto, attr_type: u16, val: u16): !void;
    fn pushU32(_: auto, attr_type: u16, val: u32): !void;
    fn pushString(_: auto, attr_type: u16, text: &[]u8): !void;
    fn pushBytes(_: auto, attr_type: u16, bytes: &[]u8): !void;
    fn find(attr_type: u16): Nlattr?;
    fn getU16(attr_type: u16): !u16?;
    fn getU32(attr_type: u16): !u32?;
    fn getString(attr_type: u16): (&[]u8)?;
    fn getNested(allocator: std.mem.Allocator, attr_type: u16): !AttrList?;
    fn serializeAll(dst: &mut Buffer): !void;
    fn parseAll(allocator: std.mem.Allocator, bytes: &[]u8): !AttrList;
}

import { NLMSG_HDRLEN, NlmF, NlmsgerrAttr } from "./consts_nl.cp";
import { AttrList } from "./attr.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";
export class ExtAckInfo {
    allocator: std.mem.Allocator,
    msg: ([]u8)?,
    offset: u32?,
    cookie: ([]u8)?,
    miss_type: u32?,
    miss_nest: u32?,
    fn empty(allocator: std.mem.Allocator): ExtAckInfo;
    fn deinit(_: auto);
    fn message(): (&[]u8)?;
    fn parse(allocator: std.mem.Allocator, tlv_bytes: &[]u8): !ExtAckInfo;
}

export class Nlmsgerr {
    allocator: std.mem.Allocator,
    error_code: i32,
    orig_header_bytes: Buffer,
    ext_ack: ExtAckInfo,
    fn initAck(allocator: std.mem.Allocator, orig_hdr: &[]u8): !Nlmsgerr;
    fn initError(allocator: std.mem.Allocator, err_code: i32, orig_hdr: &[]u8): !Nlmsgerr;
    fn deinit(_: auto);
    fn isAck(): bool;
    fn rawErrno(): i32;
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8, nl_flags: u16): !Nlmsgerr;
}

export class DiagnosticError {
    err: NeliErr,
    errno_val: i32?,
    detail: &[]u8,
    fn init(e: NeliErr, detail: &[]u8): DiagnosticError;
    fn fromKernelError(code: i32, detail: &[]u8): DiagnosticError;
}

import { NLMSG_HDRLEN, NlmF, Nlmsg, nlmsgAlign } from "./consts_nl.cp";
import { Nlmsgerr } from "./err.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class Nlmsghdr {
    nl_len: u32,
    nl_type: u16,
    nl_flags: NlmFFlags,
    nl_seq: u32,
    nl_pid: u32,
    nl_payload: NlPayload,
    fn init(nl_type: u16, nl_flags: NlmFFlags, nl_seq: u32, nl_pid: u32, nl_payload: NlPayload): Nlmsghdr;
    fn deinit(_: auto);
    fn payloadLen(): usize;
    fn recomputeLen(_: auto);
    fn isMultipart(): bool;
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader): !Nlmsghdr;
}

export fn parseAllMessages(allocator: std.mem.Allocator, datagram: &[]u8): !std.ArrayListUnmanaged(Nlmsghdr);
import { CtrlAttr, CtrlAttrMcastGrp, CtrlCmd, GENL_HDRLEN, GenlId, NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class Genlmsghdr {
    cmd: u8,
    version: u8,
    reserved: u16,
    attrs: AttrList,
    fn init(allocator: std.mem.Allocator, cmd: u8, version: u8): Genlmsghdr;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Genlmsghdr;
}

export class GenlMcastGroup {
    name: []u8,
    id: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class GenlFamilyInfo {
    allocator: std.mem.Allocator,
    family_id: u16,
    family_name: []u8,
    version: u32,
    hdrsize: u32,
    maxattr: u32,
    mcast_groups: std.ArrayListUnmanaged(GenlMcastGroup),
    fn deinit(_: auto);
    fn findMcastGroup(name: &[]u8): u32?;
}

export fn buildGetFamilyRequest(allocator: std.mem.Allocator, family_name: &[]u8, seq: u32): !Nlmsghdr;
export fn buildNewFamilyResponse(allocator: std.mem.Allocator, family_id: u16, family_name: &[]u8, version: u32, groups: &[]struct { name: []const u8, id: u32 }, seq: u32): !Nlmsghdr;
export fn parseNewFamilyResponse(allocator: std.mem.Allocator, payload: &[]u8): !GenlFamilyInfo;
import { CtrlAttr, CtrlAttrMcastGrp, CtrlAttrOp, CtrlCmd, GenlId } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { GenlFamilyInfo, GenlMcastGroup, Genlmsghdr, buildNewFamilyResponse } from "./genl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";
export class GenlOpSpec {
    id: u32,
    flags: u32,
    fn requiresAdmin(): bool;
    fn supportsDo(): bool;
    fn supportsDump(): bool;
}

export class RegisteredFamily {
    allocator: std.mem.Allocator,
    id: u16,
    name: []u8,
    version: u32,
    hdrsize: u32,
    maxattr: u32,
    ops: std.ArrayListUnmanaged(GenlOpSpec),
    mcast_groups: std.ArrayListUnmanaged(GenlMcastGroup),
    fn init(allocator: std.mem.Allocator, id: u16, name: &[]u8, version: u32): !RegisteredFamily;
    fn deinit(_: auto);
    fn addOp(_: auto, op_id: u32, flags: u32): !void;
    fn addMcastGroup(_: auto, group_name: &[]u8, group_id: u32): !void;
    fn findMcastGroupId(group_name: &[]u8): u32?;
    fn toNewFamilyMsg(allocator: std.mem.Allocator, seq: u32): !Nlmsghdr;
}

export class GenlFamilyRegistry {
    allocator: std.mem.Allocator,
    families: std.ArrayListUnmanaged(RegisteredFamily),
    next_id: u16,
    next_mcast_id: u32,
    fn init(allocator: std.mem.Allocator): GenlFamilyRegistry;
    fn deinit(_: auto);
    fn registerFamily(_: auto, name: &[]u8, version: u32): !&mut RegisteredFamily;
    fn allocMcastGroupId(_: auto): u32;
    fn findByName(name: &[]u8): RegisteredFamily?;
    fn findById(id: u16): RegisteredFamily?;
    fn handleGetFamilyRequest(allocator: std.mem.Allocator, req: &Nlmsghdr): !Nlmsghdr;
}

import { AttrList, Rtattr } from "./attr.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";
export class Rtgenmsg {
    rtgen_family: u8,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(payload: &[]u8): !Rtgenmsg;
}

export class Ifinfomsg {
    ifi_family: u8,
    ifi_pad: u8,
    ifi_type: u16,
    ifi_index: i32,
    ifi_flags: u32,
    ifi_change: u32,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator): Ifinfomsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Ifinfomsg;
}

export class Ifaddrmsg {
    ifa_family: u8,
    ifa_prefixlen: u8,
    ifa_flags: u8,
    ifa_scope: u8,
    ifa_index: u32,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator): Ifaddrmsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Ifaddrmsg;
}

export class Rtmsg {
    rtm_family: u8,
    rtm_dst_len: u8,
    rtm_src_len: u8,
    rtm_tos: u8,
    rtm_table: u8,
    rtm_protocol: u8,
    rtm_scope: u8,
    rtm_type: u8,
    rtm_flags: u32,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator): Rtmsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Rtmsg;
}

export class Ndmsg {
    ndm_family: u8,
    ndm_pad1: u8,
    ndm_pad2: u16,
    ndm_ifindex: i32,
    ndm_state: u16,
    ndm_flags: u8,
    ndm_type: u8,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator): Ndmsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Ndmsg;
}

export class Tcmsg {
    tcm_family: u8,
    tcm_pad1: u8,
    tcm_pad2: u16,
    tcm_ifindex: i32,
    tcm_handle: u32,
    tcm_parent: u32,
    tcm_info: u32,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator): Tcmsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Tcmsg;
}

import { Arphrd, Ifa, IfaF, Iff, Ifla, Nda, Nud, RtAddrFamily, RtScope, RtTable, Rta, Rtm, Rtn, Rtprot, Tca } from "./consts_rtnl.cp";
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Ifaddrmsg, Ifinfomsg, Ndmsg, Rtmsg, Tcmsg } from "./rtnl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class RtnlLinkStats64 {
    rx_packets: u64,
    tx_packets: u64,
    rx_bytes: u64,
    tx_bytes: u64,
    rx_errors: u64,
    tx_errors: u64,
    rx_dropped: u64,
    tx_dropped: u64,
    multicast: u64,
    collisions: u64,
    rx_length_errors: u64,
    rx_over_errors: u64,
    rx_crc_errors: u64,
    rx_frame_errors: u64,
    rx_fifo_errors: u64,
    rx_missed_errors: u64,
    tx_aborted_errors: u64,
    tx_carrier_errors: u64,
    tx_fifo_errors: u64,
    tx_heartbeat_errors: u64,
    tx_window_errors: u64,
    rx_compressed: u64,
    tx_compressed: u64,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(bytes: &[]u8): !RtnlLinkStats64;
    fn totalErrors(): u64;
    fn totalDropped(): u64;
}

export class IfaCacheInfo {
    ifa_prefered: u32,
    ifa_valid: u32,
    cstamp: u32,
    tstamp: u32,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(bytes: &[]u8): !IfaCacheInfo;
    fn isPermanent(): bool;
}

export class NdaCacheInfo {
    ndm_confirmed: u32,
    ndm_used: u32,
    ndm_updated: u32,
    ndm_refcnt: u32,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(bytes: &[]u8): !NdaCacheInfo;
}

export class RtNexthop {
    rtnh_len: u16,
    rtnh_flags: u8,
    rtnh_hops: u8,
    rtnh_ifindex: i32,
    rtattrs: AttrList,
    fn init(allocator: std.mem.Allocator, ifindex: i32, hops: u8, flags: u8): RtNexthop;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader): !RtNexthop;
}

export class LinkRequestBuilder {
    allocator: std.mem.Allocator,
    msg: Ifinfomsg,
    fn init(allocator: std.mem.Allocator): LinkRequestBuilder;
    fn deinit(_: auto);
    fn setIndex(_: auto, ifindex: i32): &mut LinkRequestBuilder;
    fn setUp(_: auto, up: bool): &mut LinkRequestBuilder;
    fn setName(_: auto, name: &[]u8): !void;
    fn setMtu(_: auto, mtu: u32): !void;
    fn setMacAddress(_: auto, mac: [6]u8): !void;
    fn setMaster(_: auto, master_ifindex: u32): !void;
    fn buildGetDump(seq: u32): !Nlmsghdr;
    fn buildSetLink(seq: u32): !Nlmsghdr;
}

export class RouteRequestBuilder {
    allocator: std.mem.Allocator,
    msg: Rtmsg,
    fn initV4(allocator: std.mem.Allocator): RouteRequestBuilder;
    fn initV6(allocator: std.mem.Allocator): RouteRequestBuilder;
    fn deinit(_: auto);
    fn setDstV4(_: auto, ip: [4]u8, prefix_len: u8): !void;
    fn setGatewayV4(_: auto, gw: [4]u8): !void;
    fn setOif(_: auto, ifindex: u32): !void;
    fn setPriority(_: auto, metric: u32): !void;
    fn setTable(_: auto, table_id: u32): !void;
    fn buildAddRoute(seq: u32): !Nlmsghdr;
    fn buildGetDump(seq: u32): !Nlmsghdr;
}

export class AddrRequestBuilder {
    allocator: std.mem.Allocator,
    msg: Ifaddrmsg,
    fn initV4(allocator: std.mem.Allocator, ifindex: u32, ip: [4]u8, prefix_len: u8): !AddrRequestBuilder;
    fn deinit(_: auto);
    fn setLabel(_: auto, label: &[]u8): !void;
    fn setBroadcastV4(_: auto, bcast: [4]u8): !void;
    fn buildAdd(seq: u32): !Nlmsghdr;
}

import { Ifa, Iff, Ifla, RtAddrFamily, Rta, Rtm } from "./consts_rtnl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Ifaddrmsg, Ifinfomsg, Rtmsg } from "./rtnl.cp";
import { NeliErr } from "./types.cp";
export class CachedLink {
    allocator: std.mem.Allocator,
    ifindex: i32,
    name: []u8,
    mtu: u32,
    flags: u32,
    mac: [6]u8,
    has_mac: bool,
    fn deinit(_: auto);
    fn isUp(): bool;
    fn isRunning(): bool;
    fn isLoopback(): bool;
}

export class CachedAddr {
    ifindex: u32,
    family: u8,
    prefix_len: u8,
    scope: u8,
    addr_bytes: [16]u8,
    addr_len: u8,
    fn isV4(): bool;
    fn isV6(): bool;
    fn eqlKey(other: CachedAddr): bool;
}

export class CachedRoute {
    family: u8,
    dst_len: u8,
    table: u32,
    protocol: u8,
    scope: u8,
    route_type: u8,
    dst_bytes: [16]u8,
    dst_bytes_len: u8,
    gw_bytes: [16]u8,
    gw_bytes_len: u8,
    oif: u32?,
    priority: u32?,
    fn isDefaultRoute(): bool;
}

export class RtnlStateCache {
    allocator: std.mem.Allocator,
    links: std.ArrayListUnmanaged(CachedLink),
    addrs: std.ArrayListUnmanaged(CachedAddr),
    routes: std.ArrayListUnmanaged(CachedRoute),
    events_applied: u64,
    fn init(allocator: std.mem.Allocator): RtnlStateCache;
    fn deinit(_: auto);
    fn linkCount(): usize;
    fn addrCount(): usize;
    fn routeCount(): usize;
    fn findLinkByIndex(ifindex: i32): CachedLink?;
    fn findLinkByName(name: &[]u8): CachedLink?;
    fn applyMessage(_: auto, msg: &Nlmsghdr): !void;
}

import { NlmF } from "./consts_nl.cp";
import { Rtm } from "./consts_rtnl.cp";
import { AttrList } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class FibRuleHdr {
    family: u8,
    dst_len: u8,
    src_len: u8,
    tos: u8,
    table: u8,
    res1: u8,
    res2: u8,
    action: u8,
    flags: u32,
    attrs: AttrList,
    fn init(allocator: std.mem.Allocator, family: u8): FibRuleHdr;
    fn deinit(_: auto);
    fn isInverted(): bool;
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, bytes: &[]u8): !FibRuleHdr;
    fn buildNewRule(allocator: std.mem.Allocator, seq: u32): !Nlmsghdr;
    fn buildGetDump(allocator: std.mem.Allocator, seq: u32): !Nlmsghdr;
}

import { NlmF } from "./consts_nl.cp";
import { Rtm } from "./consts_rtnl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class NetnsMessage {
    family: u8,
    attrs: AttrList,
    fn init(allocator: std.mem.Allocator): NetnsMessage;
    fn deinit(_: auto);
    fn setNsid(_: auto, nsid: i32): !void;
    fn setPid(_: auto, pid: u32): !void;
    fn setFd(_: auto, fd: u32): !void;
    fn getNsid(): !i32?;
    fn getPid(): !u32?;
    fn getFd(): !u32?;
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !NetnsMessage;
    fn buildGetByPid(allocator: std.mem.Allocator, pid: u32, seq: u32): !Nlmsghdr;
    fn buildSetForPid(allocator: std.mem.Allocator, pid: u32, nsid: i32, seq: u32): !Nlmsghdr;
}

import { CnIdx, CnVal } from "./consts_nl.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";
export class CbId {
    idx: u32,
    val: u32,
    fn init(idx: u32, val: u32): CbId;
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(r: &mut ByteReader): !CbId;
    fn eql(other: CbId): bool;
}

export class CnMsg {
    id: CbId,
    seq: u32,
    ack: u32,
    len: u16,
    flags: u16,
    data: Buffer,
    fn init(allocator: std.mem.Allocator, id: CbId, seq: u32, ack: u32, payload: &[]u8): !CnMsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, bytes: &[]u8): !CnMsg;
}

export class ProcEvent {
    what: u32,
    cpu: u32,
    timestamp_ns: u64,
    event_data: ProcEventData,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(bytes: &[]u8): !ProcEvent;
}

import { NlmF, NfnlMsg, NfnlSubsys } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class Nfgenmsg {
    nfgen_family: u8,
    version: u8,
    res_id: u16,
    attrs: AttrList,
    fn init(allocator: std.mem.Allocator, family: u8, res_id: u16): Nfgenmsg;
    fn deinit(_: auto);
    fn serialize(dst: &mut Buffer): !void;
    fn toBytes(allocator: std.mem.Allocator): !Buffer;
    fn deserialize(allocator: std.mem.Allocator, payload: &[]u8): !Nfgenmsg;
}

export fn makeNfnlType(subsys: u8, msg_type: u8): u16;
export fn splitNfnlType(nl_type: u16): struct { subsys: u8, msg_type: u8 };
export class NfnlBatch {
    allocator: std.mem.Allocator,
    subsys_id: u8,
    messages: std.ArrayListUnmanaged(Nlmsghdr),
    next_seq: u32,
    fn init(allocator: std.mem.Allocator, subsys_id: u8, start_seq: u32): NfnlBatch;
    fn deinit(_: auto);
    fn addMessage(_: auto, msg_type: u8, flags: NlmFFlags, nf: &Nfgenmsg): !void;
    fn len(): usize;
    fn serializeFramed(allocator: std.mem.Allocator): !Buffer;
}

import { NlmF } from "./consts_nl.cp";
import { Nl80211Attr, Nl80211Cmd, Nl80211IfType } from "./consts_nl80211.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";
export fn freqMhzToChannel(freq_mhz: u32): u32?;
export fn channelToFreqMhz(band: u8, channel: u32): u32?;
export class WlanInterfaceInfo {
    allocator: std.mem.Allocator,
    wiphy: u32,
    ifindex: u32,
    ifname: []u8,
    iftype: u32,
    mac: [6]u8,
    has_mac: bool,
    freq_mhz: u32?,
    ssid: ([]u8)?,
    fn deinit(_: auto);
    fn channel(): u32?;
    fn parse(allocator: std.mem.Allocator, genl_payload: &[]u8): !WlanInterfaceInfo;
}

export fn buildGetInterfacesDump(allocator: std.mem.Allocator, nl80211_family_id: u16, seq: u32): !Nlmsghdr;
export fn buildGetWiphyDump(allocator: std.mem.Allocator, nl80211_family_id: u16, seq: u32): !Nlmsghdr;
export fn buildTriggerScanRequest(allocator: std.mem.Allocator, nl80211_family_id: u16, ifindex: u32, ssids: &[]&[]u8, seq: u32): !Nlmsghdr;
export fn buildNewInterfaceEvent(allocator: std.mem.Allocator, nl80211_family_id: u16, wiphy: u32, ifindex: u32, ifname: &[]u8, iftype: Nl80211IfType, freq_mhz: u32, mac: [6]u8, seq: u32): !Nlmsghdr;
import { NlmF } from "./consts_nl.cp";
import { AttrList } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class InetDiagSockId {
    sport: u16,
    dport: u16,
    src: [16]u8,
    dst: [16]u8,
    ifindex: u32,
    cookie: [2]u32,
    fn serialize(dst_buf: &mut Buffer): !void;
    fn deserialize(r: &mut ByteReader): !InetDiagSockId;
}

export class InetDiagReqV2 {
    sdiag_family: u8,
    sdiag_protocol: u8,
    idiag_ext: u8,
    pad: u8,
    idiag_states: u32,
    id: InetDiagSockId,
    fn tcpV4All(): InetDiagReqV2;
    fn udpV4All(): InetDiagReqV2;
    fn serialize(dst_buf: &mut Buffer): !void;
    fn toNlmsghdr(allocator: std.mem.Allocator, seq: u32): !Nlmsghdr;
    fn deserialize(bytes: &[]u8): !InetDiagReqV2;
}

export class InetDiagMsg {
    idiag_family: u8,
    idiag_state: u8,
    idiag_timer: u8,
    idiag_retrans: u8,
    id: InetDiagSockId,
    idiag_expires: u32,
    idiag_rqueue: u32,
    idiag_wqueue: u32,
    idiag_uid: u32,
    idiag_inode: u32,
    attrs: AttrList,
    fn init(allocator: std.mem.Allocator): InetDiagMsg;
    fn deinit(_: auto);
    fn serialize(dst_buf: &mut Buffer): !void;
    fn deserialize(allocator: std.mem.Allocator, bytes: &[]u8): !InetDiagMsg;
    fn stateName(): &[]u8;
}

import { NlmF } from "./consts_nl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class AuditStatus {
    mask: u32,
    enabled: u32,
    failure: u32,
    pid: u32,
    rate_limit: u32,
    backlog_limit: u32,
    lost: u32,
    backlog: u32,
    feature_bitmap: u32,
    backlog_wait_time: u32,
    backlog_wait_time_actual: u32,
    fn enableForPid(pid: u32): AuditStatus;
    fn serialize(dst: &mut Buffer): !void;
    fn toSetRequest(allocator: std.mem.Allocator, seq: u32): !Nlmsghdr;
    fn deserialize(bytes: &[]u8): !AuditStatus;
}

export fn buildAuditGetStatus(seq: u32): Nlmsghdr;
export class AuditField {
    key: &[]u8,
    value: &[]u8,
}

export fn findAuditField(record: &[]u8, key: &[]u8): (&[]u8)?;
import { Buffer, NeliErr } from "./types.cp";
export class UeventProp {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class KobjectUevent {
    allocator: std.mem.Allocator,
    header: []u8,
    action: UeventAction,
    devpath: []u8,
    subsystem: []u8,
    seqnum: u64,
    props: std.ArrayListUnmanaged(UeventProp),
    fn init(allocator: std.mem.Allocator, action: UeventAction, devpath: &[]u8, subsystem: &[]u8, seqnum: u64): !KobjectUevent;
    fn deinit(_: auto);
    fn setProp(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getProp(key: &[]u8): (&[]u8)?;
    fn serialize(allocator: std.mem.Allocator): !Buffer;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !KobjectUevent;
}

import { Buffer, ByteReader, NeliErr } from "./types.cp";
export class XfrmId {
    daddr: [16]u8,
    spi: u32,
    proto: u8,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(r: &mut ByteReader): !XfrmId;
}

export class XfrmSelector {
    daddr: [16]u8,
    saddr: [16]u8,
    dport: u16,
    dport_mask: u16,
    sport: u16,
    sport_mask: u16,
    family: u16,
    prefixlen_d: u8,
    prefixlen_s: u8,
    proto: u8,
    pad: u8,
    ifindex: i32,
    user: u32,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(r: &mut ByteReader): !XfrmSelector;
}

export class XfrmLifetimeCfg {
    soft_byte_limit: u64,
    hard_byte_limit: u64,
    soft_packet_limit: u64,
    hard_packet_limit: u64,
    soft_add_expires_seconds: u64,
    hard_add_expires_seconds: u64,
    soft_use_expires_seconds: u64,
    hard_use_expires_seconds: u64,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(r: &mut ByteReader): !XfrmLifetimeCfg;
}

import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";
export class WgPeerSummary {
    public_key: [32]u8,
    has_public_key: bool,
    keepalive_secs: u16,
    rx_bytes: u64,
    tx_bytes: u64,
    protocol_version: u32,
}

export class WgDeviceSummary {
    allocator: std.mem.Allocator,
    ifindex: u32,
    ifname: []u8,
    listen_port: u16,
    fwmark: u32,
    public_key: [32]u8,
    has_public_key: bool,
    peers: std.ArrayListUnmanaged(WgPeerSummary),
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, genl_payload: &[]u8): !WgDeviceSummary;
}

export fn buildWgGetDeviceRequest(allocator: std.mem.Allocator, wg_family_id: u16, ifname: &[]u8, seq: u32): !Nlmsghdr;
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";
export class EthtoolLinkState {
    allocator: std.mem.Allocator,
    dev_index: u32,
    dev_name: []u8,
    link_up: bool,
    sqi: u32?,
    ext_state: u8?,
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, genl_payload: &[]u8): !EthtoolLinkState;
}

export fn buildEthtoolGetLinkStateReq(allocator: std.mem.Allocator, ethtool_family_id: u16, dev_name: &[]u8, seq: u32): !Nlmsghdr;
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";
export class TaskstatsSummary {
    version: u16,
    ac_exitcode: u32,
    ac_flag: u8,
    ac_nice: u8,
    cpu_count: u64,
    cpu_delay_total: u64,
    blkio_count: u64,
    blkio_delay_total: u64,
    swapin_count: u64,
    swapin_delay_total: u64,
    cpu_run_real_total: u64,
    cpu_run_virtual_total: u64,
    fn serialize(dst: &mut Buffer): !void;
    fn deserialize(bytes: &[]u8): !TaskstatsSummary;
    fn avgCpuDelayNs(): u64;
    fn avgBlkioDelayNs(): u64;
}

export fn buildTaskstatsGetPidReq(allocator: std.mem.Allocator, family_id: u16, pid: u32, seq: u32): !Nlmsghdr;
import { NlmF } from "./consts_nl.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, NeliErr, NlmFFlags } from "./types.cp";
export class DevlinkPortInfo {
    allocator: std.mem.Allocator,
    bus_name: []u8,
    dev_name: []u8,
    port_index: u32,
    port_type: u16,
    netdev_ifindex: u32?,
    netdev_name: ([]u8)?,
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, genl_payload: &[]u8): !DevlinkPortInfo;
}

export fn buildDevlinkGetDump(allocator: std.mem.Allocator, devlink_family_id: u16, seq: u32): !Nlmsghdr;
export fn buildDevlinkPortGetReq(allocator: std.mem.Allocator, devlink_family_id: u16, bus_name: &[]u8, dev_name: &[]u8, seq: u32): !Nlmsghdr;
import { NlFamily } from "./consts_nl.cp";
import { Nlmsghdr, parseAllMessages } from "./nl.cp";
import { Buffer, Groups, NeliErr } from "./types.cp";
export class NlSocketConfig {
    ext_ack: bool,
    cap_ack: bool,
    strict_chk: bool,
    no_enobufs: bool,
    pktinfo: bool,
    nonblocking: bool,
    recv_buf_size: usize,
    fn defaultConfig(): NlSocketConfig;
    fn strict(): NlSocketConfig;
}

export class RawNlDatagram {
    bytes: Buffer,
    peer_pid: u32,
    mcast_group: u32,
    fn deinit(_: auto);
}

export class NlSocket {
    allocator: std.mem.Allocator,
    family: NlFamily,
    pid: u32,
    groups: Groups,
    config: NlSocketConfig,
    rx_queue: std.ArrayListUnmanaged(RawNlDatagram),
    rx_head: usize,
    tx_queue: std.ArrayListUnmanaged(RawNlDatagram),
    tx_head: usize,
    closed: bool,
    fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): !NlSocket;
    fn deinit(_: auto);
    fn protocolFamily(): NlFamily;
    fn localPid(): u32;
    fn close(_: auto);
    fn isClosed(): bool;
    fn enableExtAck(_: auto, enable: bool);
    fn enableCapAck(_: auto, enable: bool);
    fn enableStrictChecking(_: auto, enable: bool);
    fn setNonblocking(_: auto, enable: bool);
    fn addMcastMembership(_: auto, group_id: u32): !void;
    fn dropMcastMembership(_: auto, group_id: u32): bool;
    fn isSubscribed(group_id: u32): bool;
    fn sendMsg(_: auto, msg: &Nlmsghdr): !usize;
    fn injectIncomingMsg(_: auto, msg: &Nlmsghdr, peer_pid: u32, mcast_group: u32): !void;
    fn injectIncomingRaw(_: auto, bytes: &[]u8, peer_pid: u32, mcast_group: u32): !void;
    fn popOutgoingRaw(_: auto): RawNlDatagram?;
    fn recvAll(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Nlmsghdr)?;
    fn pendingRxCount(): usize;
    fn pendingTxCount(): usize;
}

import { NlFamily, NlmF } from "./consts_nl.cp";
import { GenlFamilyInfo, buildGetFamilyRequest, parseNewFamilyResponse } from "./genl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { NlSocket } from "./socket.cp";
import { Buffer, Groups, NeliErr, NlmFFlags } from "./types.cp";
export class RouterReceiver {
    allocator: std.mem.Allocator,
    seq: u32,
    messages: std.ArrayListUnmanaged(Nlmsghdr),
    head: usize,
    completed: bool,
    fn init(allocator: std.mem.Allocator, seq: u32): RouterReceiver;
    fn deinit(_: auto);
    fn push(_: auto, msg: Nlmsghdr): !void;
    fn next(_: auto): Nlmsghdr?;
    fn remaining(): usize;
    fn isCompleted(): bool;
}

export class NlRouter {
    allocator: std.mem.Allocator,
    socket: NlSocket,
    next_seq: u32,
    pending: std.AutoHashMapUnmanaged(u32, *RouterReceiver),
    multicast_queue: std.ArrayListUnmanaged(Nlmsghdr),
    multicast_head: usize,
    ack_enabled: bool,
    fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): !NlRouter;
    fn deinit(_: auto);
    fn socketMut(_: auto): &mut NlSocket;
    fn socketRef(_: auto): &NlSocket;
    fn setAckEnabled(_: auto, enable: bool);
    fn addMcastMembership(_: auto, group_id: u32): !void;
    fn dropMcastMembership(_: auto, group_id: u32): bool;
    fn allocSeq(_: auto): u32;
    fn send(_: auto, nl_type: u16, flags: NlmFFlags, payload: NlPayload): !&mut RouterReceiver;
    fn destroyReceiver(_: auto, rx: &mut RouterReceiver);
    fn dispatchIncoming(_: auto): !usize;
    fn nextMulticast(_: auto): Nlmsghdr?;
    fn pendingCount(): usize;
    fn multicastCount(): usize;
    fn resolveGenlFamilyFromRx(_: auto, rx: &mut RouterReceiver): !GenlFamilyInfo;
    fn requestGenlFamily(_: auto, family_name: &[]u8): !&mut RouterReceiver;
}

import { NlFamily, NlmF } from "./consts_nl.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { NlRouter, RouterReceiver } from "./router.cp";
import { Buffer, Groups, NeliErr, NlmFFlags } from "./types.cp";
export class MulticastFilter {
    allocator: std.mem.Allocator,
    allowed_types: std.ArrayListUnmanaged(u16),
    allow_all: bool,
    fn allowAll(allocator: std.mem.Allocator): MulticastFilter;
    fn onlyTypes(allocator: std.mem.Allocator, types: &[]u16): !MulticastFilter;
    fn deinit(_: auto);
    fn matches(nl_type: u16): bool;
}

export class CapturedFrame {
    direction_tx: bool,
    nl_type: u16,
    nl_seq: u32,
    raw_bytes: Buffer,
    fn deinit(_: auto);
}

export class PacketRecorder {
    allocator: std.mem.Allocator,
    frames: std.ArrayListUnmanaged(CapturedFrame),
    max_frames: usize,
    fn init(allocator: std.mem.Allocator, max_frames: usize): PacketRecorder;
    fn deinit(_: auto);
    fn recordMsg(_: auto, direction_tx: bool, msg: &Nlmsghdr): !void;
    fn len(): usize;
    fn clear(_: auto);
}

export class AsyncNlRouter {
    inner: NlRouter,
    filter: MulticastFilter,
    total_sent: u64,
    total_received: u64,
    filtered_out: u64,
    fn connect(allocator: std.mem.Allocator, family: NlFamily, pid: u32?, groups: Groups): !AsyncNlRouter;
    fn deinit(_: auto);
    fn setMulticastFilter(_: auto, filter: MulticastFilter);
    fn routerMut(_: auto): &mut NlRouter;
    fn sendAsync(_: auto, nl_type: u16, flags: NlmFFlags, payload: NlPayload): !&mut RouterReceiver;
    fn pollDispatch(_: auto): !usize;
    fn pollMulticast(_: auto): Nlmsghdr?;
}

import { NLMSG_HDRLEN, NLA_HDRLEN, Nlmsg, nlaAlign, nlmsgAlign } from "./consts_nl.cp";
import { Nlmsghdr } from "./nl.cp";
import { ByteReader, NeliErr } from "./types.cp";
export fn formatMacAlloc(allocator: std.mem.Allocator, mac: [6]u8): ![]u8;
export fn parseMac(text: &[]u8): ![6]u8;
export fn formatIpv4BytesAlloc(allocator: std.mem.Allocator, ip: [4]u8): ![]u8;
export fn hexDumpAlloc(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export class WireValidationReport {
    message_count: usize,
    total_bytes_consumed: usize,
    has_trailing_bytes: bool,
    is_valid: bool,
}

export fn validateNetlinkDatagram(datagram: &[]u8): WireValidationReport;
export fn validateAttrStream(bytes: &[]u8): !usize;
export fn formatNlmsghdrSummaryAlloc(allocator: std.mem.Allocator, msg: &Nlmsghdr): ![]u8;
