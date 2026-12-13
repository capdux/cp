// Type definitions for CP

export { EthernetProtocol } from "netlink-packet-core";
import { DefaultNla, NlaBuffer, NlasIterator, NetlinkDecodeErr, nlaAlign, emitU16Le, emitU32Le, parseU16Le, parseU32Le, parseI32Le, parseString } from "netlink-packet-core";
export class RouteWireBuf {
    allocator: std.mem.Allocator,
    data: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): RouteWireBuf;
    fn deinit(_: auto);
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16Le(_: auto, v: u16): !void;
    fn writeU16Be(_: auto, v: u16): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeI32Le(_: auto, v: i32): !void;
    fn writeU32Be(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
    fn writeNla(_: auto, kind: u16, payload: &[]u8): !void;
    fn writeNlaU8(_: auto, kind: u16, val: u8): !void;
    fn writeNlaU16(_: auto, kind: u16, val: u16): !void;
    fn writeNlaU32(_: auto, kind: u16, val: u32): !void;
    fn writeNlaI32(_: auto, kind: u16, val: i32): !void;
    fn writeNlaU64(_: auto, kind: u16, val: u64): !void;
    fn writeNlaString(_: auto, kind: u16, text: &[]u8): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class RawRouteNla {
    kind: u16,
    value: []u8,
    fn init(allocator: std.mem.Allocator, kind: u16, val: &[]u8): !RawRouteNla;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn alignedLen(): usize;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export fn parseRawNlas(allocator: std.mem.Allocator, payload: &[]u8): !std.ArrayListUnmanaged(RawRouteNla);
export fn freeRawNlas(allocator: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(RawRouteNla));
export fn findRawNla(list: &[]RawRouteNla, kind: u16): RawRouteNla?;
export fn readU16LeSafe(b: &[]u8): !u16;
export fn readU32LeSafe(b: &[]u8): !u32;
export fn readI32LeSafe(b: &[]u8): !i32;
export fn readU64LeSafe(b: &[]u8): !u64;
export fn readCStringSafe(b: &[]u8): &[]u8;
import { NlasIterator, nlaAlign } from "netlink-packet-core";
import { AddressFamily, RawRouteNla, RouteDecodeErr, RouteIpAddr, RouteWireBuf, readCStringSafe, readI32LeSafe, readU32LeSafe } from "./common.cp";
export class AddressCacheInfo {
    ifa_preferred: u32,
    ifa_valid: u32,
    cstamp: u32,
    tstamp: u32,
    fn parse(b: &[]u8): !AddressCacheInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class AddressHeader {
    family: AddressFamily,
    prefix_len: u8,
    flags: u8,
    scope: AddressScope,
    index: u32,
    fn parse(b: &[]u8): !AddressHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class AddressMessage {
    header: AddressHeader,
    attributes: std.ArrayListUnmanaged(AddressAttribute),
    fn init(): AddressMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !AddressMessage;
}

import { NlasIterator } from "netlink-packet-core";
import { AddressFamily, RawRouteNla, RouteDecodeErr, RouteIpAddr, RouteWireBuf, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class AddrLabelHeader {
    family: AddressFamily,
    prefix_len: u8,
    flags: u8,
    index: u32,
    fn parse(b: &[]u8): !AddrLabelHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class AddrLabelMessage {
    header: AddrLabelHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !AddrLabelMessage;
}

export class NsidHeader {
    family: AddressFamily,
    fn parse(b: &[]u8): !NsidHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class NsidMessage {
    header: NsidHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !NsidMessage;
}

export class PrefixHeader {
    family: AddressFamily,
    ifindex: i32,
    prefix_type: u8,
    prefix_len: u8,
    flags: u8,
    fn parse(b: &[]u8): !PrefixHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class PrefixMessage {
    header: PrefixHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !PrefixMessage;
}

export class NeighbourHeader {
    family: AddressFamily,
    ifindex: u32,
    state: u16,
    flags: u8,
    kind: u8,
    fn parse(b: &[]u8): !NeighbourHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class NeighbourMessage {
    header: NeighbourHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !NeighbourMessage;
}

export class NeighbourTableHeader {
    family: AddressFamily,
    fn parse(b: &[]u8): !NeighbourTableHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class NeighbourTableMessage {
    header: NeighbourTableHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !NeighbourTableMessage;
}

export class RuleHeader {
    family: AddressFamily,
    dst_len: u8,
    src_len: u8,
    tos: u8,
    table: u8,
    action: u8,
    flags: u32,
    fn parse(b: &[]u8): !RuleHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class RuleMessage {
    header: RuleHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !RuleMessage;
}

export class StatsHeader {
    family: AddressFamily,
    ifindex: u32,
    filter_mask: u32,
    fn parse(b: &[]u8): !StatsHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class StatsMessage {
    header: StatsHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !StatsMessage;
}

import { NetlinkHeader, NlasIterator } from "netlink-packet-core";
import { AddressFamily, RTM_DELACTION, RTM_DELADDR, RTM_DELADDRLABEL, RTM_DELCHAIN, RTM_DELLINK, RTM_DELLINKPROP, RTM_DELNEIGH, RTM_DELNSID, RTM_DELQDISC, RTM_DELROUTE, RTM_DELRULE, RTM_DELTCLASS, RTM_DELTFILTER, RTM_GETACTION, RTM_GETADDR, RTM_GETADDRLABEL, RTM_GETCHAIN, RTM_GETLINK, RTM_GETNEIGH, RTM_GETNEIGHTBL, RTM_GETNSID, RTM_GETQDISC, RTM_GETROUTE, RTM_GETRULE, RTM_GETSTATS, RTM_GETTCLASS, RTM_GETTFILTER, RTM_NEWACTION, RTM_NEWADDR, RTM_NEWADDRLABEL, RTM_NEWCHAIN, RTM_NEWLINK, RTM_NEWLINKPROP, RTM_NEWNEIGH, RTM_NEWNEIGHTBL, RTM_NEWNSID, RTM_NEWPREFIX, RTM_NEWQDISC, RTM_NEWROUTE, RTM_NEWRULE, RTM_NEWSTATS, RTM_NEWTCLASS, RTM_NEWTFILTER, RTM_SETLINK, RTM_SETNEIGHTBL, RawRouteNla, RouteDecodeErr, RouteWireBuf, freeRawNlas, parseRawNlas, readI32LeSafe, readU16LeSafe, readU32LeSafe } from "./common.cp";
import { AddressMessage } from "./address.cp";
import { AddrLabelMessage, NeighbourMessage, NeighbourTableMessage, NsidMessage, PrefixMessage, RuleMessage, StatsMessage } from "./sub_messages.cp";
export class LinkHeader {
    interface_family: AddressFamily,
    index: u32,
    link_layer_type: u16,
    flags: u32,
    change_mask: u32,
    fn parse(b: &[]u8): !LinkHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class LinkMessage {
    header: LinkHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn init(): LinkMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !LinkMessage;
}

export class RouteHeader {
    address_family: AddressFamily,
    destination_prefix_length: u8,
    source_prefix_length: u8,
    tos: u8,
    table: u8,
    protocol: u8,
    scope: u8,
    kind: u8,
    flags: u32,
    fn parse(b: &[]u8): !RouteHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class RouteMessage {
    header: RouteHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn init(): RouteMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !RouteMessage;
}

export class TcHandle {
    major: u16,
    minor: u16,
    fn fromRaw(raw: u32): TcHandle;
    fn toRaw(): u32;
}

export class TcHeader {
    family: AddressFamily,
    index: i32,
    handle: TcHandle,
    parent: TcHandle,
    info: u32,
    fn parse(b: &[]u8): !TcHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
}

export class TcMessage {
    header: TcHeader,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TcMessage;
}

export class TcActionMessage {
    family: AddressFamily,
    attributes: std.ArrayListUnmanaged(RawRouteNla),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(buf: &mut RouteWireBuf): !void;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TcActionMessage;
}

import { NLM_F_REQUEST, NLM_F_DUMP, NLM_F_ACK, NLM_F_CREATE, NLM_F_EXCL, NLM_F_REPLACE, NetlinkHeader, NetlinkMessage } from "netlink-packet-core";
import { AddressFamily, RawRouteNla, RouteDecodeErr, RouteIpAddr, RouteWireBuf } from "./common.cp";
import { AddressAttribute, AddressMessage, AddressScope, IFA_ADDRESS, IFA_LOCAL, IFA_LABEL } from "./address.cp";
import { LinkMessage, RouteMessage, RouteNetlinkMessage, TcMessage, TcHandle } from "./message.cp";
import { NeighbourMessage, NsidMessage, RuleMessage, StatsMessage } from "./sub_messages.cp";
export fn buildGetLinksPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket;
export fn buildGetAddressesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket;
export fn buildNewIpv4AddressPacket(allocator: std.mem.Allocator, ifindex: u32, ip: [4]u8, prefix_len: u8, label: &[]u8, seq: u32): !RouteNetlinkPacket;
export fn buildGetRoutesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket;
export fn buildGetNeighboursPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket;
export fn buildGetRulesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket;
export fn buildGetQdiscsPacket(ifindex: i32, seq: u32): RouteNetlinkPacket;
export fn buildGetStatsPacket(ifindex: u32, filter_mask: u32, seq: u32): RouteNetlinkPacket;
import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class LinkCoreCodecA {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): LinkCoreCodecA;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !LinkCoreCodecA;
    fn hasIflaAddress(): bool;
    fn getIflaAddress(): (&[]u8)?;
    fn setIflaAddress(_: auto, val: &[]u8): !void;
    fn hasIflaIfname(): bool;
    fn getIflaIfname(): (&[]u8)?;
    fn setIflaIfname(_: auto, val: &[]u8): !void;
    fn hasIflaMtu(): bool;
    fn getIflaMtu(): (&[]u8)?;
    fn setIflaMtu(_: auto, val: &[]u8): !void;
    fn hasIflaLink(): bool;
    fn getIflaLink(): (&[]u8)?;
    fn setIflaLink(_: auto, val: &[]u8): !void;
    fn hasIflaQdisc(): bool;
    fn getIflaQdisc(): (&[]u8)?;
    fn setIflaQdisc(_: auto, val: &[]u8): !void;
    fn hasIflaStats(): bool;
    fn getIflaStats(): (&[]u8)?;
    fn setIflaStats(_: auto, val: &[]u8): !void;
    fn hasIflaMaster(): bool;
    fn getIflaMaster(): (&[]u8)?;
    fn setIflaMaster(_: auto, val: &[]u8): !void;
    fn hasIflaWireless(): bool;
    fn getIflaWireless(): (&[]u8)?;
    fn setIflaWireless(_: auto, val: &[]u8): !void;
    fn hasIflaProtinfo(): bool;
    fn getIflaProtinfo(): (&[]u8)?;
    fn setIflaProtinfo(_: auto, val: &[]u8): !void;
    fn hasIflaTxqlen(): bool;
    fn getIflaTxqlen(): (&[]u8)?;
    fn setIflaTxqlen(_: auto, val: &[]u8): !void;
    fn hasIflaMap(): bool;
    fn getIflaMap(): (&[]u8)?;
    fn setIflaMap(_: auto, val: &[]u8): !void;
    fn hasIflaOperstate(): bool;
    fn getIflaOperstate(): (&[]u8)?;
    fn setIflaOperstate(_: auto, val: &[]u8): !void;
    fn hasIflaLinkmode(): bool;
    fn getIflaLinkmode(): (&[]u8)?;
    fn setIflaLinkmode(_: auto, val: &[]u8): !void;
    fn hasIflaLinkinfo(): bool;
    fn getIflaLinkinfo(): (&[]u8)?;
    fn setIflaLinkinfo(_: auto, val: &[]u8): !void;
    fn hasIflaNetNsPid(): bool;
    fn getIflaNetNsPid(): (&[]u8)?;
    fn setIflaNetNsPid(_: auto, val: &[]u8): !void;
    fn hasIflaIfalias(): bool;
    fn getIflaIfalias(): (&[]u8)?;
    fn setIflaIfalias(_: auto, val: &[]u8): !void;
    fn hasIflaStats64(): bool;
    fn getIflaStats64(): (&[]u8)?;
    fn setIflaStats64(_: auto, val: &[]u8): !void;
    fn hasIflaGroup(): bool;
    fn getIflaGroup(): (&[]u8)?;
    fn setIflaGroup(_: auto, val: &[]u8): !void;
    fn hasIflaNetNsFd(): bool;
    fn getIflaNetNsFd(): (&[]u8)?;
    fn setIflaNetNsFd(_: auto, val: &[]u8): !void;
    fn hasIflaExtMask(): bool;
    fn getIflaExtMask(): (&[]u8)?;
    fn setIflaExtMask(_: auto, val: &[]u8): !void;
    fn hasIflaPromiscuity(): bool;
    fn getIflaPromiscuity(): (&[]u8)?;
    fn setIflaPromiscuity(_: auto, val: &[]u8): !void;
    fn hasIflaNumTxQueues(): bool;
    fn getIflaNumTxQueues(): (&[]u8)?;
    fn setIflaNumTxQueues(_: auto, val: &[]u8): !void;
    fn hasIflaNumRxQueues(): bool;
    fn getIflaNumRxQueues(): (&[]u8)?;
    fn setIflaNumRxQueues(_: auto, val: &[]u8): !void;
    fn hasIflaCarrier(): bool;
    fn getIflaCarrier(): (&[]u8)?;
    fn setIflaCarrier(_: auto, val: &[]u8): !void;
    fn hasIflaCarrierChanges(): bool;
    fn getIflaCarrierChanges(): (&[]u8)?;
    fn setIflaCarrierChanges(_: auto, val: &[]u8): !void;
    fn hasIflaPhysSwitchId(): bool;
    fn getIflaPhysSwitchId(): (&[]u8)?;
    fn setIflaPhysSwitchId(_: auto, val: &[]u8): !void;
    fn hasIflaLinkNetnsid(): bool;
    fn getIflaLinkNetnsid(): (&[]u8)?;
    fn setIflaLinkNetnsid(_: auto, val: &[]u8): !void;
    fn hasIflaProtoDown(): bool;
    fn getIflaProtoDown(): (&[]u8)?;
    fn setIflaProtoDown(_: auto, val: &[]u8): !void;
    fn hasIflaGsoMaxSegs(): bool;
    fn getIflaGsoMaxSegs(): (&[]u8)?;
    fn setIflaGsoMaxSegs(_: auto, val: &[]u8): !void;
    fn hasIflaGsoMaxSize(): bool;
    fn getIflaGsoMaxSize(): (&[]u8)?;
    fn setIflaGsoMaxSize(_: auto, val: &[]u8): !void;
    fn hasIflaXdp(): bool;
    fn getIflaXdp(): (&[]u8)?;
    fn setIflaXdp(_: auto, val: &[]u8): !void;
    fn hasIflaEvent(): bool;
    fn getIflaEvent(): (&[]u8)?;
    fn setIflaEvent(_: auto, val: &[]u8): !void;
    fn hasIflaNewNetnsid(): bool;
    fn getIflaNewNetnsid(): (&[]u8)?;
    fn setIflaNewNetnsid(_: auto, val: &[]u8): !void;
    fn hasIflaIfNetnsid(): bool;
    fn getIflaIfNetnsid(): (&[]u8)?;
    fn setIflaIfNetnsid(_: auto, val: &[]u8): !void;
    fn hasIflaCarrierUpCount(): bool;
    fn getIflaCarrierUpCount(): (&[]u8)?;
    fn setIflaCarrierUpCount(_: auto, val: &[]u8): !void;
    fn hasIflaCarrierDownCount(): bool;
    fn getIflaCarrierDownCount(): (&[]u8)?;
    fn setIflaCarrierDownCount(_: auto, val: &[]u8): !void;
    fn hasIflaNewIfindex(): bool;
    fn getIflaNewIfindex(): (&[]u8)?;
    fn setIflaNewIfindex(_: auto, val: &[]u8): !void;
    fn hasIflaMinMtu(): bool;
    fn getIflaMinMtu(): (&[]u8)?;
    fn setIflaMinMtu(_: auto, val: &[]u8): !void;
    fn hasIflaMaxMtu(): bool;
    fn getIflaMaxMtu(): (&[]u8)?;
    fn setIflaMaxMtu(_: auto, val: &[]u8): !void;
    fn hasIflaPropList(): bool;
    fn getIflaPropList(): (&[]u8)?;
    fn setIflaPropList(_: auto, val: &[]u8): !void;
    fn hasIflaPermAddress(): bool;
    fn getIflaPermAddress(): (&[]u8)?;
    fn setIflaPermAddress(_: auto, val: &[]u8): !void;
    fn hasIflaProtoDownReason(): bool;
    fn getIflaProtoDownReason(): (&[]u8)?;
    fn setIflaProtoDownReason(_: auto, val: &[]u8): !void;
    fn hasIflaParentDevName(): bool;
    fn getIflaParentDevName(): (&[]u8)?;
    fn setIflaParentDevName(_: auto, val: &[]u8): !void;
    fn hasIflaParentDevBusName(): bool;
    fn getIflaParentDevBusName(): (&[]u8)?;
    fn setIflaParentDevBusName(_: auto, val: &[]u8): !void;
    fn hasIflaGroMaxSize(): bool;
    fn getIflaGroMaxSize(): (&[]u8)?;
    fn setIflaGroMaxSize(_: auto, val: &[]u8): !void;
    fn hasIflaTsoMaxSize(): bool;
    fn getIflaTsoMaxSize(): (&[]u8)?;
    fn setIflaTsoMaxSize(_: auto, val: &[]u8): !void;
    fn hasIflaTsoMaxSegs(): bool;
    fn getIflaTsoMaxSegs(): (&[]u8)?;
    fn setIflaTsoMaxSegs(_: auto, val: &[]u8): !void;
    fn hasIflaAllmulti(): bool;
    fn getIflaAllmulti(): (&[]u8)?;
    fn setIflaAllmulti(_: auto, val: &[]u8): !void;
    fn hasIflaDevlinkPort(): bool;
    fn getIflaDevlinkPort(): (&[]u8)?;
    fn setIflaDevlinkPort(_: auto, val: &[]u8): !void;
    fn hasIflaGsoIpv4MaxSize(): bool;
    fn getIflaGsoIpv4MaxSize(): (&[]u8)?;
    fn setIflaGsoIpv4MaxSize(_: auto, val: &[]u8): !void;
    fn hasIflaGroIpv4MaxSize(): bool;
    fn getIflaGroIpv4MaxSize(): (&[]u8)?;
    fn setIflaGroIpv4MaxSize(_: auto, val: &[]u8): !void;
    fn hasIflaDpllPin(): bool;
    fn getIflaDpllPin(): (&[]u8)?;
    fn setIflaDpllPin(_: auto, val: &[]u8): !void;
    fn hasIflaNetnsImmutable(): bool;
    fn getIflaNetnsImmutable(): (&[]u8)?;
    fn setIflaNetnsImmutable(_: auto, val: &[]u8): !void;
    fn hasDevlinkAttrBusName(): bool;
    fn getDevlinkAttrBusName(): (&[]u8)?;
    fn setDevlinkAttrBusName(_: auto, val: &[]u8): !void;
    fn hasDevlinkAttrDevName(): bool;
    fn getDevlinkAttrDevName(): (&[]u8)?;
    fn setDevlinkAttrDevName(_: auto, val: &[]u8): !void;
    fn hasIflaProtoDownReasonMask(): bool;
    fn getIflaProtoDownReasonMask(): (&[]u8)?;
    fn setIflaProtoDownReasonMask(_: auto, val: &[]u8): !void;
    fn hasIflaProtoDownReasonValue(): bool;
    fn getIflaProtoDownReasonValue(): (&[]u8)?;
    fn setIflaProtoDownReasonValue(_: auto, val: &[]u8): !void;
    fn hasDpllAPinId(): bool;
    fn getDpllAPinId(): (&[]u8)?;
    fn setDpllAPinId(_: auto, val: &[]u8): !void;
    fn hasArphrdNetrom(): bool;
    fn getArphrdNetrom(): (&[]u8)?;
    fn setArphrdNetrom(_: auto, val: &[]u8): !void;
    fn hasArphrdEther(): bool;
    fn getArphrdEther(): (&[]u8)?;
    fn setArphrdEther(_: auto, val: &[]u8): !void;
    fn hasArphrdEether(): bool;
    fn getArphrdEether(): (&[]u8)?;
    fn setArphrdEether(_: auto, val: &[]u8): !void;
    fn hasArphrdAx25(): bool;
    fn getArphrdAx25(): (&[]u8)?;
    fn setArphrdAx25(_: auto, val: &[]u8): !void;
    fn hasArphrdPronet(): bool;
    fn getArphrdPronet(): (&[]u8)?;
    fn setArphrdPronet(_: auto, val: &[]u8): !void;
    fn hasArphrdChaos(): bool;
    fn getArphrdChaos(): (&[]u8)?;
    fn setArphrdChaos(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee802(): bool;
    fn getArphrdIeee802(): (&[]u8)?;
    fn setArphrdIeee802(_: auto, val: &[]u8): !void;
    fn hasArphrdArcnet(): bool;
    fn getArphrdArcnet(): (&[]u8)?;
    fn setArphrdArcnet(_: auto, val: &[]u8): !void;
    fn hasArphrdAppletlk(): bool;
    fn getArphrdAppletlk(): (&[]u8)?;
    fn setArphrdAppletlk(_: auto, val: &[]u8): !void;
    fn hasArphrdDlci(): bool;
    fn getArphrdDlci(): (&[]u8)?;
    fn setArphrdDlci(_: auto, val: &[]u8): !void;
    fn hasArphrdAtm(): bool;
    fn getArphrdAtm(): (&[]u8)?;
    fn setArphrdAtm(_: auto, val: &[]u8): !void;
    fn hasArphrdMetricom(): bool;
    fn getArphrdMetricom(): (&[]u8)?;
    fn setArphrdMetricom(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee1394(): bool;
    fn getArphrdIeee1394(): (&[]u8)?;
    fn setArphrdIeee1394(_: auto, val: &[]u8): !void;
    fn hasArphrdEui64(): bool;
    fn getArphrdEui64(): (&[]u8)?;
    fn setArphrdEui64(_: auto, val: &[]u8): !void;
    fn hasArphrdInfiniband(): bool;
    fn getArphrdInfiniband(): (&[]u8)?;
    fn setArphrdInfiniband(_: auto, val: &[]u8): !void;
    fn hasArphrdSlip(): bool;
    fn getArphrdSlip(): (&[]u8)?;
    fn setArphrdSlip(_: auto, val: &[]u8): !void;
    fn hasArphrdCslip(): bool;
    fn getArphrdCslip(): (&[]u8)?;
    fn setArphrdCslip(_: auto, val: &[]u8): !void;
    fn hasArphrdSlip6(): bool;
    fn getArphrdSlip6(): (&[]u8)?;
    fn setArphrdSlip6(_: auto, val: &[]u8): !void;
    fn hasArphrdCslip6(): bool;
    fn getArphrdCslip6(): (&[]u8)?;
    fn setArphrdCslip6(_: auto, val: &[]u8): !void;
    fn hasArphrdRsrvd(): bool;
    fn getArphrdRsrvd(): (&[]u8)?;
    fn setArphrdRsrvd(_: auto, val: &[]u8): !void;
    fn hasArphrdAdapt(): bool;
    fn getArphrdAdapt(): (&[]u8)?;
    fn setArphrdAdapt(_: auto, val: &[]u8): !void;
    fn hasArphrdRose(): bool;
    fn getArphrdRose(): (&[]u8)?;
    fn setArphrdRose(_: auto, val: &[]u8): !void;
    fn hasArphrdX25(): bool;
    fn getArphrdX25(): (&[]u8)?;
    fn setArphrdX25(_: auto, val: &[]u8): !void;
    fn hasArphrdHwx25(): bool;
    fn getArphrdHwx25(): (&[]u8)?;
    fn setArphrdHwx25(_: auto, val: &[]u8): !void;
    fn hasArphrdPpp(): bool;
    fn getArphrdPpp(): (&[]u8)?;
    fn setArphrdPpp(_: auto, val: &[]u8): !void;
    fn hasArphrdCisco(): bool;
    fn getArphrdCisco(): (&[]u8)?;
    fn setArphrdCisco(_: auto, val: &[]u8): !void;
    fn hasArphrdLapb(): bool;
    fn getArphrdLapb(): (&[]u8)?;
    fn setArphrdLapb(_: auto, val: &[]u8): !void;
}

export class LinkStats32 {
    rx_packets: u32,
    tx_packets: u32,
    rx_bytes: u32,
    tx_bytes: u32,
    rx_errors: u32,
    tx_errors: u32,
    rx_dropped: u32,
    tx_dropped: u32,
    multicast: u32,
    collisions: u32,
    rx_length_errors: u32,
    rx_over_errors: u32,
    rx_crc_errors: u32,
    rx_frame_errors: u32,
    rx_fifo_errors: u32,
    rx_missed_errors: u32,
    tx_aborted_errors: u32,
    tx_carrier_errors: u32,
    tx_fifo_errors: u32,
    tx_heartbeat_errors: u32,
    tx_window_errors: u32,
    rx_compressed: u32,
    tx_compressed: u32,
    rx_nohandler: u32,
    fn parse(b: &[]u8): !LinkStats32;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class LinkCoreCodecB {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): LinkCoreCodecB;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !LinkCoreCodecB;
    fn hasArphrdDdcmp(): bool;
    fn getArphrdDdcmp(): (&[]u8)?;
    fn setArphrdDdcmp(_: auto, val: &[]u8): !void;
    fn hasArphrdRawhdlc(): bool;
    fn getArphrdRawhdlc(): (&[]u8)?;
    fn setArphrdRawhdlc(_: auto, val: &[]u8): !void;
    fn hasArphrdRawip(): bool;
    fn getArphrdRawip(): (&[]u8)?;
    fn setArphrdRawip(_: auto, val: &[]u8): !void;
    fn hasArphrdFrad(): bool;
    fn getArphrdFrad(): (&[]u8)?;
    fn setArphrdFrad(_: auto, val: &[]u8): !void;
    fn hasArphrdSkip(): bool;
    fn getArphrdSkip(): (&[]u8)?;
    fn setArphrdSkip(_: auto, val: &[]u8): !void;
    fn hasArphrdLoopback(): bool;
    fn getArphrdLoopback(): (&[]u8)?;
    fn setArphrdLoopback(_: auto, val: &[]u8): !void;
    fn hasArphrdLocaltlk(): bool;
    fn getArphrdLocaltlk(): (&[]u8)?;
    fn setArphrdLocaltlk(_: auto, val: &[]u8): !void;
    fn hasArphrdFddi(): bool;
    fn getArphrdFddi(): (&[]u8)?;
    fn setArphrdFddi(_: auto, val: &[]u8): !void;
    fn hasArphrdBif(): bool;
    fn getArphrdBif(): (&[]u8)?;
    fn setArphrdBif(_: auto, val: &[]u8): !void;
    fn hasArphrdSit(): bool;
    fn getArphrdSit(): (&[]u8)?;
    fn setArphrdSit(_: auto, val: &[]u8): !void;
    fn hasArphrdIpddp(): bool;
    fn getArphrdIpddp(): (&[]u8)?;
    fn setArphrdIpddp(_: auto, val: &[]u8): !void;
    fn hasArphrdPimreg(): bool;
    fn getArphrdPimreg(): (&[]u8)?;
    fn setArphrdPimreg(_: auto, val: &[]u8): !void;
    fn hasArphrdHippi(): bool;
    fn getArphrdHippi(): (&[]u8)?;
    fn setArphrdHippi(_: auto, val: &[]u8): !void;
    fn hasArphrdAsh(): bool;
    fn getArphrdAsh(): (&[]u8)?;
    fn setArphrdAsh(_: auto, val: &[]u8): !void;
    fn hasArphrdEconet(): bool;
    fn getArphrdEconet(): (&[]u8)?;
    fn setArphrdEconet(_: auto, val: &[]u8): !void;
    fn hasArphrdIrda(): bool;
    fn getArphrdIrda(): (&[]u8)?;
    fn setArphrdIrda(_: auto, val: &[]u8): !void;
    fn hasArphrdFcpp(): bool;
    fn getArphrdFcpp(): (&[]u8)?;
    fn setArphrdFcpp(_: auto, val: &[]u8): !void;
    fn hasArphrdFcal(): bool;
    fn getArphrdFcal(): (&[]u8)?;
    fn setArphrdFcal(_: auto, val: &[]u8): !void;
    fn hasArphrdFcpl(): bool;
    fn getArphrdFcpl(): (&[]u8)?;
    fn setArphrdFcpl(_: auto, val: &[]u8): !void;
    fn hasArphrdFcfabric(): bool;
    fn getArphrdFcfabric(): (&[]u8)?;
    fn setArphrdFcfabric(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee802Tr(): bool;
    fn getArphrdIeee802Tr(): (&[]u8)?;
    fn setArphrdIeee802Tr(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee80211(): bool;
    fn getArphrdIeee80211(): (&[]u8)?;
    fn setArphrdIeee80211(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee80211Prism(): bool;
    fn getArphrdIeee80211Prism(): (&[]u8)?;
    fn setArphrdIeee80211Prism(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee80211Radiotap(): bool;
    fn getArphrdIeee80211Radiotap(): (&[]u8)?;
    fn setArphrdIeee80211Radiotap(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee802154(): bool;
    fn getArphrdIeee802154(): (&[]u8)?;
    fn setArphrdIeee802154(_: auto, val: &[]u8): !void;
    fn hasArphrdIeee802154Monitor(): bool;
    fn getArphrdIeee802154Monitor(): (&[]u8)?;
    fn setArphrdIeee802154Monitor(_: auto, val: &[]u8): !void;
    fn hasArphrdPhonet(): bool;
    fn getArphrdPhonet(): (&[]u8)?;
    fn setArphrdPhonet(_: auto, val: &[]u8): !void;
    fn hasArphrdPhonetPipe(): bool;
    fn getArphrdPhonetPipe(): (&[]u8)?;
    fn setArphrdPhonetPipe(_: auto, val: &[]u8): !void;
    fn hasArphrdCaif(): bool;
    fn getArphrdCaif(): (&[]u8)?;
    fn setArphrdCaif(_: auto, val: &[]u8): !void;
    fn hasArphrdNetlink(): bool;
    fn getArphrdNetlink(): (&[]u8)?;
    fn setArphrdNetlink(_: auto, val: &[]u8): !void;
    fn hasArphrd6lowpan(): bool;
    fn getArphrd6lowpan(): (&[]u8)?;
    fn setArphrd6lowpan(_: auto, val: &[]u8): !void;
    fn hasArphrdVsockmon(): bool;
    fn getArphrdVsockmon(): (&[]u8)?;
    fn setArphrdVsockmon(_: auto, val: &[]u8): !void;
    fn hasArphrdVoid(): bool;
    fn getArphrdVoid(): (&[]u8)?;
    fn setArphrdVoid(_: auto, val: &[]u8): !void;
    fn hasArphrdNone(): bool;
    fn getArphrdNone(): (&[]u8)?;
    fn setArphrdNone(_: auto, val: &[]u8): !void;
    fn hasIflaAltIfname(): bool;
    fn getIflaAltIfname(): (&[]u8)?;
    fn setIflaAltIfname(_: auto, val: &[]u8): !void;
    fn hasEthP8021q(): bool;
    fn getEthP8021q(): (&[]u8)?;
    fn setEthP8021q(_: auto, val: &[]u8): !void;
    fn hasEthP8021ad(): bool;
    fn getEthP8021ad(): (&[]u8)?;
    fn setEthP8021ad(_: auto, val: &[]u8): !void;
    fn hasIwevassocreqie(): bool;
    fn getIwevassocreqie(): (&[]u8)?;
    fn setIwevassocreqie(_: auto, val: &[]u8): !void;
    fn hasIwevassocrespie(): bool;
    fn getIwevassocrespie(): (&[]u8)?;
    fn setIwevassocrespie(_: auto, val: &[]u8): !void;
    fn hasIflaAmtMode(): bool;
    fn getIflaAmtMode(): (&[]u8)?;
    fn setIflaAmtMode(_: auto, val: &[]u8): !void;
    fn hasIflaAmtRelayPort(): bool;
    fn getIflaAmtRelayPort(): (&[]u8)?;
    fn setIflaAmtRelayPort(_: auto, val: &[]u8): !void;
    fn hasIflaAmtGatewayPort(): bool;
    fn getIflaAmtGatewayPort(): (&[]u8)?;
    fn setIflaAmtGatewayPort(_: auto, val: &[]u8): !void;
    fn hasIflaAmtLink(): bool;
    fn getIflaAmtLink(): (&[]u8)?;
    fn setIflaAmtLink(_: auto, val: &[]u8): !void;
    fn hasIflaAmtLocalIp(): bool;
    fn getIflaAmtLocalIp(): (&[]u8)?;
    fn setIflaAmtLocalIp(_: auto, val: &[]u8): !void;
    fn hasIflaAmtRemoteIp(): bool;
    fn getIflaAmtRemoteIp(): (&[]u8)?;
    fn setIflaAmtRemoteIp(_: auto, val: &[]u8): !void;
    fn hasIflaAmtDiscoveryIp(): bool;
    fn getIflaAmtDiscoveryIp(): (&[]u8)?;
    fn setIflaAmtDiscoveryIp(_: auto, val: &[]u8): !void;
    fn hasIflaBatadvAlgoName(): bool;
    fn getIflaBatadvAlgoName(): (&[]u8)?;
    fn setIflaBatadvAlgoName(_: auto, val: &[]u8): !void;
    fn hasIflaDsaUnspec(): bool;
    fn getIflaDsaUnspec(): (&[]u8)?;
    fn setIflaDsaUnspec(_: auto, val: &[]u8): !void;
    fn hasIflaDsaConduit(): bool;
    fn getIflaDsaConduit(): (&[]u8)?;
    fn setIflaDsaConduit(_: auto, val: &[]u8): !void;
    fn hasIflaInfoData(): bool;
    fn getIflaInfoData(): (&[]u8)?;
    fn setIflaInfoData(_: auto, val: &[]u8): !void;
    fn hasIflaInfoKind(): bool;
    fn getIflaInfoKind(): (&[]u8)?;
    fn setIflaInfoKind(_: auto, val: &[]u8): !void;
    fn hasIflaInfoXstats(): bool;
    fn getIflaInfoXstats(): (&[]u8)?;
    fn setIflaInfoXstats(_: auto, val: &[]u8): !void;
    fn hasIflaRmnetMuxId(): bool;
    fn getIflaRmnetMuxId(): (&[]u8)?;
    fn setIflaRmnetMuxId(_: auto, val: &[]u8): !void;
    fn hasIflaRmnetFlags(): bool;
    fn getIflaRmnetFlags(): (&[]u8)?;
    fn setIflaRmnetFlags(_: auto, val: &[]u8): !void;
    fn hasVethInfoPeer(): bool;
    fn getVethInfoPeer(): (&[]u8)?;
    fn setVethInfoPeer(_: auto, val: &[]u8): !void;
    fn hasIflaWwanLinkId(): bool;
    fn getIflaWwanLinkId(): (&[]u8)?;
    fn setIflaWwanLinkId(_: auto, val: &[]u8): !void;
}

export class LinkStats64 {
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
    rx_nohandler: u64,
    fn parse(b: &[]u8): !LinkStats64;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class LinkMap {
    mem_start: u64,
    mem_end: u64,
    base_addr: u64,
    irq: u16,
    dma: u8,
    port: u8,
    fn parse(b: &[]u8): !LinkMap;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class BridgeInfoCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): BridgeInfoCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !BridgeInfoCodec;
    fn hasIflaBroadcast(): bool;
    fn getIflaBroadcast(): (&[]u8)?;
    fn setIflaBroadcast(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeFlags(): bool;
    fn getIflaBridgeFlags(): (&[]u8)?;
    fn setIflaBridgeFlags(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeMode(): bool;
    fn getIflaBridgeMode(): (&[]u8)?;
    fn setIflaBridgeMode(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeVlanInfo(): bool;
    fn getIflaBridgeVlanInfo(): (&[]u8)?;
    fn setIflaBridgeVlanInfo(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeVlanTunnelInfo(): bool;
    fn getIflaBridgeVlanTunnelInfo(): (&[]u8)?;
    fn setIflaBridgeVlanTunnelInfo(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoController(): bool;
    fn getBridgeVlanInfoController(): (&[]u8)?;
    fn setBridgeVlanInfoController(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoPvid(): bool;
    fn getBridgeVlanInfoPvid(): (&[]u8)?;
    fn setBridgeVlanInfoPvid(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoUntagged(): bool;
    fn getBridgeVlanInfoUntagged(): (&[]u8)?;
    fn setBridgeVlanInfoUntagged(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoRangeBegin(): bool;
    fn getBridgeVlanInfoRangeBegin(): (&[]u8)?;
    fn setBridgeVlanInfoRangeBegin(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoRangeEnd(): bool;
    fn getBridgeVlanInfoRangeEnd(): (&[]u8)?;
    fn setBridgeVlanInfoRangeEnd(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoBrentry(): bool;
    fn getBridgeVlanInfoBrentry(): (&[]u8)?;
    fn setBridgeVlanInfoBrentry(_: auto, val: &[]u8): !void;
    fn hasBridgeVlanInfoOnlyOpts(): bool;
    fn getBridgeVlanInfoOnlyOpts(): (&[]u8)?;
    fn setBridgeVlanInfoOnlyOpts(_: auto, val: &[]u8): !void;
    fn hasBridgeFlagsController(): bool;
    fn getBridgeFlagsController(): (&[]u8)?;
    fn setBridgeFlagsController(_: auto, val: &[]u8): !void;
    fn hasBridgeFlagsSelf(): bool;
    fn getBridgeFlagsSelf(): (&[]u8)?;
    fn setBridgeFlagsSelf(_: auto, val: &[]u8): !void;
    fn hasBridgeModeVeb(): bool;
    fn getBridgeModeVeb(): (&[]u8)?;
    fn setBridgeModeVeb(_: auto, val: &[]u8): !void;
    fn hasBridgeModeVepa(): bool;
    fn getBridgeModeVepa(): (&[]u8)?;
    fn setBridgeModeVepa(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeVlanTunnelId(): bool;
    fn getIflaBridgeVlanTunnelId(): (&[]u8)?;
    fn setIflaBridgeVlanTunnelId(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeVlanTunnelVid(): bool;
    fn getIflaBridgeVlanTunnelVid(): (&[]u8)?;
    fn setIflaBridgeVlanTunnelVid(_: auto, val: &[]u8): !void;
    fn hasIflaBridgeVlanTunnelFlags(): bool;
    fn getIflaBridgeVlanTunnelFlags(): (&[]u8)?;
    fn setIflaBridgeVlanTunnelFlags(_: auto, val: &[]u8): !void;
    fn hasIflaBrForwardDelay(): bool;
    fn getIflaBrForwardDelay(): (&[]u8)?;
    fn setIflaBrForwardDelay(_: auto, val: &[]u8): !void;
    fn hasIflaBrHelloTime(): bool;
    fn getIflaBrHelloTime(): (&[]u8)?;
    fn setIflaBrHelloTime(_: auto, val: &[]u8): !void;
    fn hasIflaBrMaxAge(): bool;
    fn getIflaBrMaxAge(): (&[]u8)?;
    fn setIflaBrMaxAge(_: auto, val: &[]u8): !void;
    fn hasIflaBrAgeingTime(): bool;
    fn getIflaBrAgeingTime(): (&[]u8)?;
    fn setIflaBrAgeingTime(_: auto, val: &[]u8): !void;
    fn hasIflaBrStpState(): bool;
    fn getIflaBrStpState(): (&[]u8)?;
    fn setIflaBrStpState(_: auto, val: &[]u8): !void;
    fn hasIflaBrPriority(): bool;
    fn getIflaBrPriority(): (&[]u8)?;
    fn setIflaBrPriority(_: auto, val: &[]u8): !void;
    fn hasIflaBrVlanFiltering(): bool;
    fn getIflaBrVlanFiltering(): (&[]u8)?;
    fn setIflaBrVlanFiltering(_: auto, val: &[]u8): !void;
    fn hasIflaBrVlanProtocol(): bool;
    fn getIflaBrVlanProtocol(): (&[]u8)?;
    fn setIflaBrVlanProtocol(_: auto, val: &[]u8): !void;
    fn hasIflaBrGroupFwdMask(): bool;
    fn getIflaBrGroupFwdMask(): (&[]u8)?;
    fn setIflaBrGroupFwdMask(_: auto, val: &[]u8): !void;
    fn hasIflaBrRootId(): bool;
    fn getIflaBrRootId(): (&[]u8)?;
    fn setIflaBrRootId(_: auto, val: &[]u8): !void;
    fn hasIflaBrBridgeId(): bool;
    fn getIflaBrBridgeId(): (&[]u8)?;
    fn setIflaBrBridgeId(_: auto, val: &[]u8): !void;
    fn hasIflaBrRootPort(): bool;
    fn getIflaBrRootPort(): (&[]u8)?;
    fn setIflaBrRootPort(_: auto, val: &[]u8): !void;
    fn hasIflaBrRootPathCost(): bool;
    fn getIflaBrRootPathCost(): (&[]u8)?;
    fn setIflaBrRootPathCost(_: auto, val: &[]u8): !void;
    fn hasIflaBrTopologyChange(): bool;
    fn getIflaBrTopologyChange(): (&[]u8)?;
    fn setIflaBrTopologyChange(_: auto, val: &[]u8): !void;
    fn hasIflaBrTopologyChangeDetected(): bool;
    fn getIflaBrTopologyChangeDetected(): (&[]u8)?;
    fn setIflaBrTopologyChangeDetected(_: auto, val: &[]u8): !void;
    fn hasIflaBrHelloTimer(): bool;
    fn getIflaBrHelloTimer(): (&[]u8)?;
    fn setIflaBrHelloTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrTcnTimer(): bool;
    fn getIflaBrTcnTimer(): (&[]u8)?;
    fn setIflaBrTcnTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrTopologyChangeTimer(): bool;
    fn getIflaBrTopologyChangeTimer(): (&[]u8)?;
    fn setIflaBrTopologyChangeTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrGcTimer(): bool;
    fn getIflaBrGcTimer(): (&[]u8)?;
    fn setIflaBrGcTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrGroupAddr(): bool;
    fn getIflaBrGroupAddr(): (&[]u8)?;
    fn setIflaBrGroupAddr(_: auto, val: &[]u8): !void;
    fn hasIflaBrFdbFlush(): bool;
    fn getIflaBrFdbFlush(): (&[]u8)?;
    fn setIflaBrFdbFlush(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastRouter(): bool;
    fn getIflaBrMcastRouter(): (&[]u8)?;
    fn setIflaBrMcastRouter(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastSnooping(): bool;
    fn getIflaBrMcastSnooping(): (&[]u8)?;
    fn setIflaBrMcastSnooping(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQueryUseIfaddr(): bool;
    fn getIflaBrMcastQueryUseIfaddr(): (&[]u8)?;
    fn setIflaBrMcastQueryUseIfaddr(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQuerier(): bool;
    fn getIflaBrMcastQuerier(): (&[]u8)?;
    fn setIflaBrMcastQuerier(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastHashElasticity(): bool;
    fn getIflaBrMcastHashElasticity(): (&[]u8)?;
    fn setIflaBrMcastHashElasticity(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastHashMax(): bool;
    fn getIflaBrMcastHashMax(): (&[]u8)?;
    fn setIflaBrMcastHashMax(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastLastMemberCnt(): bool;
    fn getIflaBrMcastLastMemberCnt(): (&[]u8)?;
    fn setIflaBrMcastLastMemberCnt(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastStartupQueryCnt(): bool;
    fn getIflaBrMcastStartupQueryCnt(): (&[]u8)?;
    fn setIflaBrMcastStartupQueryCnt(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastLastMemberIntvl(): bool;
    fn getIflaBrMcastLastMemberIntvl(): (&[]u8)?;
    fn setIflaBrMcastLastMemberIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastMembershipIntvl(): bool;
    fn getIflaBrMcastMembershipIntvl(): (&[]u8)?;
    fn setIflaBrMcastMembershipIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQuerierIntvl(): bool;
    fn getIflaBrMcastQuerierIntvl(): (&[]u8)?;
    fn setIflaBrMcastQuerierIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQueryIntvl(): bool;
    fn getIflaBrMcastQueryIntvl(): (&[]u8)?;
    fn setIflaBrMcastQueryIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQueryResponseIntvl(): bool;
    fn getIflaBrMcastQueryResponseIntvl(): (&[]u8)?;
    fn setIflaBrMcastQueryResponseIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastStartupQueryIntvl(): bool;
    fn getIflaBrMcastStartupQueryIntvl(): (&[]u8)?;
    fn setIflaBrMcastStartupQueryIntvl(_: auto, val: &[]u8): !void;
    fn hasIflaBrNfCallIptables(): bool;
    fn getIflaBrNfCallIptables(): (&[]u8)?;
    fn setIflaBrNfCallIptables(_: auto, val: &[]u8): !void;
    fn hasIflaBrNfCallIp6tables(): bool;
    fn getIflaBrNfCallIp6tables(): (&[]u8)?;
    fn setIflaBrNfCallIp6tables(_: auto, val: &[]u8): !void;
    fn hasIflaBrNfCallArptables(): bool;
    fn getIflaBrNfCallArptables(): (&[]u8)?;
    fn setIflaBrNfCallArptables(_: auto, val: &[]u8): !void;
    fn hasIflaBrVlanDefaultPvid(): bool;
    fn getIflaBrVlanDefaultPvid(): (&[]u8)?;
    fn setIflaBrVlanDefaultPvid(_: auto, val: &[]u8): !void;
    fn hasIflaBrVlanStatsEnabled(): bool;
    fn getIflaBrVlanStatsEnabled(): (&[]u8)?;
    fn setIflaBrVlanStatsEnabled(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastStatsEnabled(): bool;
    fn getIflaBrMcastStatsEnabled(): (&[]u8)?;
    fn setIflaBrMcastStatsEnabled(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastIgmpVersion(): bool;
    fn getIflaBrMcastIgmpVersion(): (&[]u8)?;
    fn setIflaBrMcastIgmpVersion(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastMldVersion(): bool;
    fn getIflaBrMcastMldVersion(): (&[]u8)?;
    fn setIflaBrMcastMldVersion(_: auto, val: &[]u8): !void;
    fn hasIflaBrVlanStatsPerPort(): bool;
    fn getIflaBrVlanStatsPerPort(): (&[]u8)?;
    fn setIflaBrVlanStatsPerPort(_: auto, val: &[]u8): !void;
    fn hasIflaBrMultiBoolopt(): bool;
    fn getIflaBrMultiBoolopt(): (&[]u8)?;
    fn setIflaBrMultiBoolopt(_: auto, val: &[]u8): !void;
    fn hasIflaBrMcastQuerierState(): bool;
    fn getIflaBrMcastQuerierState(): (&[]u8)?;
    fn setIflaBrMcastQuerierState(_: auto, val: &[]u8): !void;
    fn hasIflaBrFdbNLearned(): bool;
    fn getIflaBrFdbNLearned(): (&[]u8)?;
    fn setIflaBrFdbNLearned(_: auto, val: &[]u8): !void;
    fn hasIflaBrFdbMaxLearned(): bool;
    fn getIflaBrFdbMaxLearned(): (&[]u8)?;
    fn setIflaBrFdbMaxLearned(_: auto, val: &[]u8): !void;
    fn hasIflaBrStpMode(): bool;
    fn getIflaBrStpMode(): (&[]u8)?;
    fn setIflaBrStpMode(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpAddress(): bool;
    fn getBridgeQuerierIpAddress(): (&[]u8)?;
    fn setBridgeQuerierIpAddress(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpPort(): bool;
    fn getBridgeQuerierIpPort(): (&[]u8)?;
    fn setBridgeQuerierIpPort(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpOtherTimer(): bool;
    fn getBridgeQuerierIpOtherTimer(): (&[]u8)?;
    fn setBridgeQuerierIpOtherTimer(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpv6Address(): bool;
    fn getBridgeQuerierIpv6Address(): (&[]u8)?;
    fn setBridgeQuerierIpv6Address(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpv6Port(): bool;
    fn getBridgeQuerierIpv6Port(): (&[]u8)?;
    fn setBridgeQuerierIpv6Port(_: auto, val: &[]u8): !void;
    fn hasBridgeQuerierIpv6OtherTimer(): bool;
    fn getBridgeQuerierIpv6OtherTimer(): (&[]u8)?;
    fn setBridgeQuerierIpv6OtherTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrportState(): bool;
    fn getIflaBrportState(): (&[]u8)?;
    fn setIflaBrportState(_: auto, val: &[]u8): !void;
    fn hasIflaBrportPriority(): bool;
    fn getIflaBrportPriority(): (&[]u8)?;
    fn setIflaBrportPriority(_: auto, val: &[]u8): !void;
    fn hasIflaBrportCost(): bool;
    fn getIflaBrportCost(): (&[]u8)?;
    fn setIflaBrportCost(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMode(): bool;
    fn getIflaBrportMode(): (&[]u8)?;
    fn setIflaBrportMode(_: auto, val: &[]u8): !void;
    fn hasIflaBrportGuard(): bool;
    fn getIflaBrportGuard(): (&[]u8)?;
    fn setIflaBrportGuard(_: auto, val: &[]u8): !void;
    fn hasIflaBrportProtect(): bool;
    fn getIflaBrportProtect(): (&[]u8)?;
    fn setIflaBrportProtect(_: auto, val: &[]u8): !void;
    fn hasIflaBrportFastLeave(): bool;
    fn getIflaBrportFastLeave(): (&[]u8)?;
    fn setIflaBrportFastLeave(_: auto, val: &[]u8): !void;
    fn hasIflaBrportLearning(): bool;
    fn getIflaBrportLearning(): (&[]u8)?;
    fn setIflaBrportLearning(_: auto, val: &[]u8): !void;
    fn hasIflaBrportUnicastFlood(): bool;
    fn getIflaBrportUnicastFlood(): (&[]u8)?;
    fn setIflaBrportUnicastFlood(_: auto, val: &[]u8): !void;
    fn hasIflaBrportProxyarp(): bool;
    fn getIflaBrportProxyarp(): (&[]u8)?;
    fn setIflaBrportProxyarp(_: auto, val: &[]u8): !void;
    fn hasIflaBrportProxyarpWifi(): bool;
    fn getIflaBrportProxyarpWifi(): (&[]u8)?;
    fn setIflaBrportProxyarpWifi(_: auto, val: &[]u8): !void;
    fn hasIflaBrportRootId(): bool;
    fn getIflaBrportRootId(): (&[]u8)?;
    fn setIflaBrportRootId(_: auto, val: &[]u8): !void;
    fn hasIflaBrportBridgeId(): bool;
    fn getIflaBrportBridgeId(): (&[]u8)?;
    fn setIflaBrportBridgeId(_: auto, val: &[]u8): !void;
    fn hasIflaBrportDesignatedPort(): bool;
    fn getIflaBrportDesignatedPort(): (&[]u8)?;
    fn setIflaBrportDesignatedPort(_: auto, val: &[]u8): !void;
    fn hasIflaBrportDesignatedCost(): bool;
    fn getIflaBrportDesignatedCost(): (&[]u8)?;
    fn setIflaBrportDesignatedCost(_: auto, val: &[]u8): !void;
    fn hasIflaBrportId(): bool;
    fn getIflaBrportId(): (&[]u8)?;
    fn setIflaBrportId(_: auto, val: &[]u8): !void;
    fn hasIflaBrportNo(): bool;
    fn getIflaBrportNo(): (&[]u8)?;
    fn setIflaBrportNo(_: auto, val: &[]u8): !void;
    fn hasIflaBrportTopologyChangeAck(): bool;
    fn getIflaBrportTopologyChangeAck(): (&[]u8)?;
    fn setIflaBrportTopologyChangeAck(_: auto, val: &[]u8): !void;
    fn hasIflaBrportConfigPending(): bool;
    fn getIflaBrportConfigPending(): (&[]u8)?;
    fn setIflaBrportConfigPending(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMessageAgeTimer(): bool;
    fn getIflaBrportMessageAgeTimer(): (&[]u8)?;
    fn setIflaBrportMessageAgeTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrportForwardDelayTimer(): bool;
    fn getIflaBrportForwardDelayTimer(): (&[]u8)?;
    fn setIflaBrportForwardDelayTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrportHoldTimer(): bool;
    fn getIflaBrportHoldTimer(): (&[]u8)?;
    fn setIflaBrportHoldTimer(_: auto, val: &[]u8): !void;
    fn hasIflaBrportFlush(): bool;
    fn getIflaBrportFlush(): (&[]u8)?;
    fn setIflaBrportFlush(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMulticastRouter(): bool;
    fn getIflaBrportMulticastRouter(): (&[]u8)?;
    fn setIflaBrportMulticastRouter(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastFlood(): bool;
    fn getIflaBrportMcastFlood(): (&[]u8)?;
    fn setIflaBrportMcastFlood(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastToUcast(): bool;
    fn getIflaBrportMcastToUcast(): (&[]u8)?;
    fn setIflaBrportMcastToUcast(_: auto, val: &[]u8): !void;
    fn hasIflaBrportVlanTunnel(): bool;
    fn getIflaBrportVlanTunnel(): (&[]u8)?;
    fn setIflaBrportVlanTunnel(_: auto, val: &[]u8): !void;
    fn hasIflaBrportBcastFlood(): bool;
    fn getIflaBrportBcastFlood(): (&[]u8)?;
    fn setIflaBrportBcastFlood(_: auto, val: &[]u8): !void;
    fn hasIflaBrportGroupFwdMask(): bool;
    fn getIflaBrportGroupFwdMask(): (&[]u8)?;
    fn setIflaBrportGroupFwdMask(_: auto, val: &[]u8): !void;
    fn hasIflaBrportNeighSuppress(): bool;
    fn getIflaBrportNeighSuppress(): (&[]u8)?;
    fn setIflaBrportNeighSuppress(_: auto, val: &[]u8): !void;
    fn hasIflaBrportIsolated(): bool;
    fn getIflaBrportIsolated(): (&[]u8)?;
    fn setIflaBrportIsolated(_: auto, val: &[]u8): !void;
    fn hasIflaBrportBackupPort(): bool;
    fn getIflaBrportBackupPort(): (&[]u8)?;
    fn setIflaBrportBackupPort(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMrpRingOpen(): bool;
    fn getIflaBrportMrpRingOpen(): (&[]u8)?;
    fn setIflaBrportMrpRingOpen(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMrpInOpen(): bool;
    fn getIflaBrportMrpInOpen(): (&[]u8)?;
    fn setIflaBrportMrpInOpen(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastEhtHostsLimit(): bool;
    fn getIflaBrportMcastEhtHostsLimit(): (&[]u8)?;
    fn setIflaBrportMcastEhtHostsLimit(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastEhtHostsCnt(): bool;
    fn getIflaBrportMcastEhtHostsCnt(): (&[]u8)?;
    fn setIflaBrportMcastEhtHostsCnt(_: auto, val: &[]u8): !void;
    fn hasIflaBrportLocked(): bool;
    fn getIflaBrportLocked(): (&[]u8)?;
    fn setIflaBrportLocked(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMab(): bool;
    fn getIflaBrportMab(): (&[]u8)?;
    fn setIflaBrportMab(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastNGroups(): bool;
    fn getIflaBrportMcastNGroups(): (&[]u8)?;
    fn setIflaBrportMcastNGroups(_: auto, val: &[]u8): !void;
    fn hasIflaBrportMcastMaxGroups(): bool;
    fn getIflaBrportMcastMaxGroups(): (&[]u8)?;
    fn setIflaBrportMcastMaxGroups(_: auto, val: &[]u8): !void;
    fn hasIflaBrportNeighVlanSuppress(): bool;
    fn getIflaBrportNeighVlanSuppress(): (&[]u8)?;
    fn setIflaBrportNeighVlanSuppress(_: auto, val: &[]u8): !void;
    fn hasIflaBrportBackupNhid(): bool;
    fn getIflaBrportBackupNhid(): (&[]u8)?;
    fn setIflaBrportBackupNhid(_: auto, val: &[]u8): !void;
    fn hasIflaBrportNeighForwardGrat(): bool;
    fn getIflaBrportNeighForwardGrat(): (&[]u8)?;
    fn setIflaBrportNeighForwardGrat(_: auto, val: &[]u8): !void;
}

export class BridgeVlanInfo {
    flags: u16,
    vid: u16,
    fn parse(b: &[]u8): !BridgeVlanInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class BridgeMdbEntry {
    ifindex: u32,
    state: u8,
    flags: u8,
    vid: u16,
    fn parse(b: &[]u8): !BridgeMdbEntry;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class BondInfoCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): BondInfoCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !BondInfoCodec;
    fn hasIflaBondAdInfoAggregator(): bool;
    fn getIflaBondAdInfoAggregator(): (&[]u8)?;
    fn setIflaBondAdInfoAggregator(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdInfoNumPorts(): bool;
    fn getIflaBondAdInfoNumPorts(): (&[]u8)?;
    fn setIflaBondAdInfoNumPorts(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdInfoActorKey(): bool;
    fn getIflaBondAdInfoActorKey(): (&[]u8)?;
    fn setIflaBondAdInfoActorKey(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdInfoPartnerKey(): bool;
    fn getIflaBondAdInfoPartnerKey(): (&[]u8)?;
    fn setIflaBondAdInfoPartnerKey(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdInfoPartnerMac(): bool;
    fn getIflaBondAdInfoPartnerMac(): (&[]u8)?;
    fn setIflaBondAdInfoPartnerMac(_: auto, val: &[]u8): !void;
    fn hasIflaBondMode(): bool;
    fn getIflaBondMode(): (&[]u8)?;
    fn setIflaBondMode(_: auto, val: &[]u8): !void;
    fn hasIflaBondActivePort(): bool;
    fn getIflaBondActivePort(): (&[]u8)?;
    fn setIflaBondActivePort(_: auto, val: &[]u8): !void;
    fn hasIflaBondMiimon(): bool;
    fn getIflaBondMiimon(): (&[]u8)?;
    fn setIflaBondMiimon(_: auto, val: &[]u8): !void;
    fn hasIflaBondUpdelay(): bool;
    fn getIflaBondUpdelay(): (&[]u8)?;
    fn setIflaBondUpdelay(_: auto, val: &[]u8): !void;
    fn hasIflaBondDowndelay(): bool;
    fn getIflaBondDowndelay(): (&[]u8)?;
    fn setIflaBondDowndelay(_: auto, val: &[]u8): !void;
    fn hasIflaBondUseCarrier(): bool;
    fn getIflaBondUseCarrier(): (&[]u8)?;
    fn setIflaBondUseCarrier(_: auto, val: &[]u8): !void;
    fn hasIflaBondArpInterval(): bool;
    fn getIflaBondArpInterval(): (&[]u8)?;
    fn setIflaBondArpInterval(_: auto, val: &[]u8): !void;
    fn hasIflaBondArpIpTarget(): bool;
    fn getIflaBondArpIpTarget(): (&[]u8)?;
    fn setIflaBondArpIpTarget(_: auto, val: &[]u8): !void;
    fn hasIflaBondArpValidate(): bool;
    fn getIflaBondArpValidate(): (&[]u8)?;
    fn setIflaBondArpValidate(_: auto, val: &[]u8): !void;
    fn hasIflaBondArpAllTargets(): bool;
    fn getIflaBondArpAllTargets(): (&[]u8)?;
    fn setIflaBondArpAllTargets(_: auto, val: &[]u8): !void;
    fn hasIflaBondPrimary(): bool;
    fn getIflaBondPrimary(): (&[]u8)?;
    fn setIflaBondPrimary(_: auto, val: &[]u8): !void;
    fn hasIflaBondPrimaryReselect(): bool;
    fn getIflaBondPrimaryReselect(): (&[]u8)?;
    fn setIflaBondPrimaryReselect(_: auto, val: &[]u8): !void;
    fn hasIflaBondFailOverMac(): bool;
    fn getIflaBondFailOverMac(): (&[]u8)?;
    fn setIflaBondFailOverMac(_: auto, val: &[]u8): !void;
    fn hasIflaBondXmitHashPolicy(): bool;
    fn getIflaBondXmitHashPolicy(): (&[]u8)?;
    fn setIflaBondXmitHashPolicy(_: auto, val: &[]u8): !void;
    fn hasIflaBondResendIgmp(): bool;
    fn getIflaBondResendIgmp(): (&[]u8)?;
    fn setIflaBondResendIgmp(_: auto, val: &[]u8): !void;
    fn hasIflaBondNumPeerNotif(): bool;
    fn getIflaBondNumPeerNotif(): (&[]u8)?;
    fn setIflaBondNumPeerNotif(_: auto, val: &[]u8): !void;
    fn hasIflaBondAllPortsActive(): bool;
    fn getIflaBondAllPortsActive(): (&[]u8)?;
    fn setIflaBondAllPortsActive(_: auto, val: &[]u8): !void;
    fn hasIflaBondMinLinks(): bool;
    fn getIflaBondMinLinks(): (&[]u8)?;
    fn setIflaBondMinLinks(_: auto, val: &[]u8): !void;
    fn hasIflaBondLpInterval(): bool;
    fn getIflaBondLpInterval(): (&[]u8)?;
    fn setIflaBondLpInterval(_: auto, val: &[]u8): !void;
    fn hasIflaBondPacketsPerPort(): bool;
    fn getIflaBondPacketsPerPort(): (&[]u8)?;
    fn setIflaBondPacketsPerPort(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdLacpRate(): bool;
    fn getIflaBondAdLacpRate(): (&[]u8)?;
    fn setIflaBondAdLacpRate(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdSelect(): bool;
    fn getIflaBondAdSelect(): (&[]u8)?;
    fn setIflaBondAdSelect(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdInfo(): bool;
    fn getIflaBondAdInfo(): (&[]u8)?;
    fn setIflaBondAdInfo(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdActorSysPrio(): bool;
    fn getIflaBondAdActorSysPrio(): (&[]u8)?;
    fn setIflaBondAdActorSysPrio(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdUserPortKey(): bool;
    fn getIflaBondAdUserPortKey(): (&[]u8)?;
    fn setIflaBondAdUserPortKey(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdActorSystem(): bool;
    fn getIflaBondAdActorSystem(): (&[]u8)?;
    fn setIflaBondAdActorSystem(_: auto, val: &[]u8): !void;
    fn hasIflaBondTlbDynamicLb(): bool;
    fn getIflaBondTlbDynamicLb(): (&[]u8)?;
    fn setIflaBondTlbDynamicLb(_: auto, val: &[]u8): !void;
    fn hasIflaBondPeerNotifDelay(): bool;
    fn getIflaBondPeerNotifDelay(): (&[]u8)?;
    fn setIflaBondPeerNotifDelay(_: auto, val: &[]u8): !void;
    fn hasIflaBondAdLacpActive(): bool;
    fn getIflaBondAdLacpActive(): (&[]u8)?;
    fn setIflaBondAdLacpActive(_: auto, val: &[]u8): !void;
    fn hasIflaBondMissedMax(): bool;
    fn getIflaBondMissedMax(): (&[]u8)?;
    fn setIflaBondMissedMax(_: auto, val: &[]u8): !void;
    fn hasIflaBondNsIp6Target(): bool;
    fn getIflaBondNsIp6Target(): (&[]u8)?;
    fn setIflaBondNsIp6Target(_: auto, val: &[]u8): !void;
    fn hasIflaBondCoupledControl(): bool;
    fn getIflaBondCoupledControl(): (&[]u8)?;
    fn setIflaBondCoupledControl(_: auto, val: &[]u8): !void;
    fn hasIflaBondBroadcastNeigh(): bool;
    fn getIflaBondBroadcastNeigh(): (&[]u8)?;
    fn setIflaBondBroadcastNeigh(_: auto, val: &[]u8): !void;
    fn hasIflaBondLacpStrict(): bool;
    fn getIflaBondLacpStrict(): (&[]u8)?;
    fn setIflaBondLacpStrict(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortState(): bool;
    fn getIflaBondPortState(): (&[]u8)?;
    fn setIflaBondPortState(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortMiiStatus(): bool;
    fn getIflaBondPortMiiStatus(): (&[]u8)?;
    fn setIflaBondPortMiiStatus(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortLinkFailureCount(): bool;
    fn getIflaBondPortLinkFailureCount(): (&[]u8)?;
    fn setIflaBondPortLinkFailureCount(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortPermHwaddr(): bool;
    fn getIflaBondPortPermHwaddr(): (&[]u8)?;
    fn setIflaBondPortPermHwaddr(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortQueueId(): bool;
    fn getIflaBondPortQueueId(): (&[]u8)?;
    fn setIflaBondPortQueueId(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortAdAggregatorId(): bool;
    fn getIflaBondPortAdAggregatorId(): (&[]u8)?;
    fn setIflaBondPortAdAggregatorId(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortAdActorOperPortState(): bool;
    fn getIflaBondPortAdActorOperPortState(): (&[]u8)?;
    fn setIflaBondPortAdActorOperPortState(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortAdPartnerOperPortState(): bool;
    fn getIflaBondPortAdPartnerOperPortState(): (&[]u8)?;
    fn setIflaBondPortAdPartnerOperPortState(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortPrio(): bool;
    fn getIflaBondPortPrio(): (&[]u8)?;
    fn setIflaBondPortPrio(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortActorPortPrio(): bool;
    fn getIflaBondPortActorPortPrio(): (&[]u8)?;
    fn setIflaBondPortActorPortPrio(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortAdChurnActorState(): bool;
    fn getIflaBondPortAdChurnActorState(): (&[]u8)?;
    fn setIflaBondPortAdChurnActorState(_: auto, val: &[]u8): !void;
    fn hasIflaBondPortAdChurnPartnerState(): bool;
    fn getIflaBondPortAdChurnPartnerState(): (&[]u8)?;
    fn setIflaBondPortAdChurnPartnerState(_: auto, val: &[]u8): !void;
}

export class BondAdInfo {
    aggregator: u16,
    num_ports: u16,
    actor_key: u16,
    partner_key: u16,
    partner_mac_hi: u32,
    partner_mac_lo: u16,
    fn parse(b: &[]u8): !BondAdInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class VfInfoCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): VfInfoCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !VfInfoCodec;
    fn hasIflaNumVf(): bool;
    fn getIflaNumVf(): (&[]u8)?;
    fn setIflaNumVf(_: auto, val: &[]u8): !void;
    fn hasIflaVfinfoList(): bool;
    fn getIflaVfinfoList(): (&[]u8)?;
    fn setIflaVfinfoList(_: auto, val: &[]u8): !void;
    fn hasIflaVfPorts(): bool;
    fn getIflaVfPorts(): (&[]u8)?;
    fn setIflaVfPorts(_: auto, val: &[]u8): !void;
    fn hasIflaPortSelf(): bool;
    fn getIflaPortSelf(): (&[]u8)?;
    fn setIflaPortSelf(_: auto, val: &[]u8): !void;
    fn hasIflaPhysPortId(): bool;
    fn getIflaPhysPortId(): (&[]u8)?;
    fn setIflaPhysPortId(_: auto, val: &[]u8): !void;
    fn hasIflaPhysPortName(): bool;
    fn getIflaPhysPortName(): (&[]u8)?;
    fn setIflaPhysPortName(_: auto, val: &[]u8): !void;
    fn hasDevlinkAttrPortIndex(): bool;
    fn getDevlinkAttrPortIndex(): (&[]u8)?;
    fn setDevlinkAttrPortIndex(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfIgmpv2UnsolicitedReportInterval(): bool;
    fn getIpv4DevconfIgmpv2UnsolicitedReportInterval(): (&[]u8)?;
    fn setIpv4DevconfIgmpv2UnsolicitedReportInterval(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfIgmpv3UnsolicitedReportInterval(): bool;
    fn getIpv4DevconfIgmpv3UnsolicitedReportInterval(): (&[]u8)?;
    fn setIpv4DevconfIgmpv3UnsolicitedReportInterval(_: auto, val: &[]u8): !void;
    fn hasIflaBareudpSrcportMin(): bool;
    fn getIflaBareudpSrcportMin(): (&[]u8)?;
    fn setIflaBareudpSrcportMin(_: auto, val: &[]u8): !void;
    fn hasIflaInfoPortKind(): bool;
    fn getIflaInfoPortKind(): (&[]u8)?;
    fn setIflaInfoPortKind(_: auto, val: &[]u8): !void;
    fn hasIflaInfoPortData(): bool;
    fn getIflaInfoPortData(): (&[]u8)?;
    fn setIflaInfoPortData(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanPortRange(): bool;
    fn getIflaVxlanPortRange(): (&[]u8)?;
    fn setIflaVxlanPortRange(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsRxPackets(): bool;
    fn getIflaVfStatsRxPackets(): (&[]u8)?;
    fn setIflaVfStatsRxPackets(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsTxPackets(): bool;
    fn getIflaVfStatsTxPackets(): (&[]u8)?;
    fn setIflaVfStatsTxPackets(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsRxBytes(): bool;
    fn getIflaVfStatsRxBytes(): (&[]u8)?;
    fn setIflaVfStatsRxBytes(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsTxBytes(): bool;
    fn getIflaVfStatsTxBytes(): (&[]u8)?;
    fn setIflaVfStatsTxBytes(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsBroadcast(): bool;
    fn getIflaVfStatsBroadcast(): (&[]u8)?;
    fn setIflaVfStatsBroadcast(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsMulticast(): bool;
    fn getIflaVfStatsMulticast(): (&[]u8)?;
    fn setIflaVfStatsMulticast(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsRxDropped(): bool;
    fn getIflaVfStatsRxDropped(): (&[]u8)?;
    fn setIflaVfStatsRxDropped(_: auto, val: &[]u8): !void;
    fn hasIflaVfStatsTxDropped(): bool;
    fn getIflaVfStatsTxDropped(): (&[]u8)?;
    fn setIflaVfStatsTxDropped(_: auto, val: &[]u8): !void;
    fn hasIflaVfInfo(): bool;
    fn getIflaVfInfo(): (&[]u8)?;
    fn setIflaVfInfo(_: auto, val: &[]u8): !void;
    fn hasIflaVfMac(): bool;
    fn getIflaVfMac(): (&[]u8)?;
    fn setIflaVfMac(_: auto, val: &[]u8): !void;
    fn hasIflaVfVlan(): bool;
    fn getIflaVfVlan(): (&[]u8)?;
    fn setIflaVfVlan(_: auto, val: &[]u8): !void;
    fn hasIflaVfTxRate(): bool;
    fn getIflaVfTxRate(): (&[]u8)?;
    fn setIflaVfTxRate(_: auto, val: &[]u8): !void;
    fn hasIflaVfSpoofchk(): bool;
    fn getIflaVfSpoofchk(): (&[]u8)?;
    fn setIflaVfSpoofchk(_: auto, val: &[]u8): !void;
    fn hasIflaVfLinkState(): bool;
    fn getIflaVfLinkState(): (&[]u8)?;
    fn setIflaVfLinkState(_: auto, val: &[]u8): !void;
    fn hasIflaVfRate(): bool;
    fn getIflaVfRate(): (&[]u8)?;
    fn setIflaVfRate(_: auto, val: &[]u8): !void;
    fn hasIflaVfRssQueryEn(): bool;
    fn getIflaVfRssQueryEn(): (&[]u8)?;
    fn setIflaVfRssQueryEn(_: auto, val: &[]u8): !void;
    fn hasIflaVfStats(): bool;
    fn getIflaVfStats(): (&[]u8)?;
    fn setIflaVfStats(_: auto, val: &[]u8): !void;
    fn hasIflaVfTrust(): bool;
    fn getIflaVfTrust(): (&[]u8)?;
    fn setIflaVfTrust(_: auto, val: &[]u8): !void;
    fn hasIflaVfIbNodeGuid(): bool;
    fn getIflaVfIbNodeGuid(): (&[]u8)?;
    fn setIflaVfIbNodeGuid(_: auto, val: &[]u8): !void;
    fn hasIflaVfIbPortGuid(): bool;
    fn getIflaVfIbPortGuid(): (&[]u8)?;
    fn setIflaVfIbPortGuid(_: auto, val: &[]u8): !void;
    fn hasIflaVfVlanList(): bool;
    fn getIflaVfVlanList(): (&[]u8)?;
    fn setIflaVfVlanList(_: auto, val: &[]u8): !void;
    fn hasIflaVfBroadcast(): bool;
    fn getIflaVfBroadcast(): (&[]u8)?;
    fn setIflaVfBroadcast(_: auto, val: &[]u8): !void;
    fn hasIflaVfPort(): bool;
    fn getIflaVfPort(): (&[]u8)?;
    fn setIflaVfPort(_: auto, val: &[]u8): !void;
    fn hasIflaPortVf(): bool;
    fn getIflaPortVf(): (&[]u8)?;
    fn setIflaPortVf(_: auto, val: &[]u8): !void;
    fn hasIflaPortProfile(): bool;
    fn getIflaPortProfile(): (&[]u8)?;
    fn setIflaPortProfile(_: auto, val: &[]u8): !void;
    fn hasIflaPortInstanceUuid(): bool;
    fn getIflaPortInstanceUuid(): (&[]u8)?;
    fn setIflaPortInstanceUuid(_: auto, val: &[]u8): !void;
    fn hasIflaPortHostUuid(): bool;
    fn getIflaPortHostUuid(): (&[]u8)?;
    fn setIflaPortHostUuid(_: auto, val: &[]u8): !void;
    fn hasIflaPortRequest(): bool;
    fn getIflaPortRequest(): (&[]u8)?;
    fn setIflaPortRequest(_: auto, val: &[]u8): !void;
    fn hasIflaPortResponse(): bool;
    fn getIflaPortResponse(): (&[]u8)?;
    fn setIflaPortResponse(_: auto, val: &[]u8): !void;
    fn hasIflaVfVlanInfo(): bool;
    fn getIflaVfVlanInfo(): (&[]u8)?;
    fn setIflaVfVlanInfo(_: auto, val: &[]u8): !void;
}

export class VfVlanInfo {
    vf: u32,
    vlan: u32,
    qos: u32,
    fn parse(b: &[]u8): !VfVlanInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VfTxRate {
    vf: u32,
    rate: u32,
    fn parse(b: &[]u8): !VfTxRate;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VfRate {
    vf: u32,
    min_tx_rate: u32,
    max_tx_rate: u32,
    fn parse(b: &[]u8): !VfRate;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VfSpoofCheck {
    vf: u32,
    setting: u32,
    fn parse(b: &[]u8): !VfSpoofCheck;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VfLinkState {
    vf: u32,
    link_state: u32,
    fn parse(b: &[]u8): !VfLinkState;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VfTrust {
    vf: u32,
    setting: u32,
    fn parse(b: &[]u8): !VfTrust;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TunnelInfoCodecA {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TunnelInfoCodecA;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TunnelInfoCodecA;
    fn hasArphrdCan(): bool;
    fn getArphrdCan(): (&[]u8)?;
    fn setArphrdCan(_: auto, val: &[]u8): !void;
    fn hasArphrdTunnel(): bool;
    fn getArphrdTunnel(): (&[]u8)?;
    fn setArphrdTunnel(_: auto, val: &[]u8): !void;
    fn hasArphrdTunnel6(): bool;
    fn getArphrdTunnel6(): (&[]u8)?;
    fn setArphrdTunnel6(_: auto, val: &[]u8): !void;
    fn hasArphrdIpgre(): bool;
    fn getArphrdIpgre(): (&[]u8)?;
    fn setArphrdIpgre(_: auto, val: &[]u8): !void;
    fn hasArphrdIp6gre(): bool;
    fn getArphrdIp6gre(): (&[]u8)?;
    fn setArphrdIp6gre(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfNoxfrm(): bool;
    fn getIpv4DevconfNoxfrm(): (&[]u8)?;
    fn setIpv4DevconfNoxfrm(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfProxyArpPvlan(): bool;
    fn getIpv4DevconfProxyArpPvlan(): (&[]u8)?;
    fn setIpv4DevconfProxyArpPvlan(_: auto, val: &[]u8): !void;
    fn hasIflaAmtMaxTunnels(): bool;
    fn getIflaAmtMaxTunnels(): (&[]u8)?;
    fn setIflaAmtMaxTunnels(_: auto, val: &[]u8): !void;
    fn hasIflaBareudpPort(): bool;
    fn getIflaBareudpPort(): (&[]u8)?;
    fn setIflaBareudpPort(_: auto, val: &[]u8): !void;
    fn hasIflaBareudpEthertype(): bool;
    fn getIflaBareudpEthertype(): (&[]u8)?;
    fn setIflaBareudpEthertype(_: auto, val: &[]u8): !void;
    fn hasIflaBareudpMultiprotoMode(): bool;
    fn getIflaBareudpMultiprotoMode(): (&[]u8)?;
    fn setIflaBareudpMultiprotoMode(_: auto, val: &[]u8): !void;
    fn hasIflaCanBittiming(): bool;
    fn getIflaCanBittiming(): (&[]u8)?;
    fn setIflaCanBittiming(_: auto, val: &[]u8): !void;
    fn hasIflaCanBittimingConst(): bool;
    fn getIflaCanBittimingConst(): (&[]u8)?;
    fn setIflaCanBittimingConst(_: auto, val: &[]u8): !void;
    fn hasIflaCanClock(): bool;
    fn getIflaCanClock(): (&[]u8)?;
    fn setIflaCanClock(_: auto, val: &[]u8): !void;
    fn hasIflaCanState(): bool;
    fn getIflaCanState(): (&[]u8)?;
    fn setIflaCanState(_: auto, val: &[]u8): !void;
    fn hasIflaCanCtrlmode(): bool;
    fn getIflaCanCtrlmode(): (&[]u8)?;
    fn setIflaCanCtrlmode(_: auto, val: &[]u8): !void;
    fn hasIflaCanRestartMs(): bool;
    fn getIflaCanRestartMs(): (&[]u8)?;
    fn setIflaCanRestartMs(_: auto, val: &[]u8): !void;
    fn hasIflaCanRestart(): bool;
    fn getIflaCanRestart(): (&[]u8)?;
    fn setIflaCanRestart(_: auto, val: &[]u8): !void;
    fn hasIflaCanBerrCounter(): bool;
    fn getIflaCanBerrCounter(): (&[]u8)?;
    fn setIflaCanBerrCounter(_: auto, val: &[]u8): !void;
    fn hasIflaCanDataBittiming(): bool;
    fn getIflaCanDataBittiming(): (&[]u8)?;
    fn setIflaCanDataBittiming(_: auto, val: &[]u8): !void;
    fn hasIflaCanDataBittimingConst(): bool;
    fn getIflaCanDataBittimingConst(): (&[]u8)?;
    fn setIflaCanDataBittimingConst(_: auto, val: &[]u8): !void;
    fn hasIflaCanTermination(): bool;
    fn getIflaCanTermination(): (&[]u8)?;
    fn setIflaCanTermination(_: auto, val: &[]u8): !void;
    fn hasIflaCanBitrateMax(): bool;
    fn getIflaCanBitrateMax(): (&[]u8)?;
    fn setIflaCanBitrateMax(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdc(): bool;
    fn getIflaCanTdc(): (&[]u8)?;
    fn setIflaCanTdc(_: auto, val: &[]u8): !void;
    fn hasIflaCanCtrlmodeExt(): bool;
    fn getIflaCanCtrlmodeExt(): (&[]u8)?;
    fn setIflaCanCtrlmodeExt(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcvMin(): bool;
    fn getIflaCanTdcTdcvMin(): (&[]u8)?;
    fn setIflaCanTdcTdcvMin(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcvMax(): bool;
    fn getIflaCanTdcTdcvMax(): (&[]u8)?;
    fn setIflaCanTdcTdcvMax(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcoMin(): bool;
    fn getIflaCanTdcTdcoMin(): (&[]u8)?;
    fn setIflaCanTdcTdcoMin(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcoMax(): bool;
    fn getIflaCanTdcTdcoMax(): (&[]u8)?;
    fn setIflaCanTdcTdcoMax(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcfMin(): bool;
    fn getIflaCanTdcTdcfMin(): (&[]u8)?;
    fn setIflaCanTdcTdcfMin(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcfMax(): bool;
    fn getIflaCanTdcTdcfMax(): (&[]u8)?;
    fn setIflaCanTdcTdcfMax(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcv(): bool;
    fn getIflaCanTdcTdcv(): (&[]u8)?;
    fn setIflaCanTdcTdcv(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdco(): bool;
    fn getIflaCanTdcTdco(): (&[]u8)?;
    fn setIflaCanTdcTdco(_: auto, val: &[]u8): !void;
    fn hasIflaCanTdcTdcf(): bool;
    fn getIflaCanTdcTdcf(): (&[]u8)?;
    fn setIflaCanTdcTdcf(_: auto, val: &[]u8): !void;
    fn hasIflaCanCtrlmodeSupported(): bool;
    fn getIflaCanCtrlmodeSupported(): (&[]u8)?;
    fn setIflaCanCtrlmodeSupported(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveId(): bool;
    fn getIflaGeneveId(): (&[]u8)?;
    fn setIflaGeneveId(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveRemote(): bool;
    fn getIflaGeneveRemote(): (&[]u8)?;
    fn setIflaGeneveRemote(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveTtl(): bool;
    fn getIflaGeneveTtl(): (&[]u8)?;
    fn setIflaGeneveTtl(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveTos(): bool;
    fn getIflaGeneveTos(): (&[]u8)?;
    fn setIflaGeneveTos(_: auto, val: &[]u8): !void;
    fn hasIflaGenevePort(): bool;
    fn getIflaGenevePort(): (&[]u8)?;
    fn setIflaGenevePort(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveCollectMetadata(): bool;
    fn getIflaGeneveCollectMetadata(): (&[]u8)?;
    fn setIflaGeneveCollectMetadata(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveRemote6(): bool;
    fn getIflaGeneveRemote6(): (&[]u8)?;
    fn setIflaGeneveRemote6(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveUdpCsum(): bool;
    fn getIflaGeneveUdpCsum(): (&[]u8)?;
    fn setIflaGeneveUdpCsum(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveUdpZeroCsum6Tx(): bool;
    fn getIflaGeneveUdpZeroCsum6Tx(): (&[]u8)?;
    fn setIflaGeneveUdpZeroCsum6Tx(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveUdpZeroCsum6Rx(): bool;
    fn getIflaGeneveUdpZeroCsum6Rx(): (&[]u8)?;
    fn setIflaGeneveUdpZeroCsum6Rx(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveLabel(): bool;
    fn getIflaGeneveLabel(): (&[]u8)?;
    fn setIflaGeneveLabel(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveTtlInherit(): bool;
    fn getIflaGeneveTtlInherit(): (&[]u8)?;
    fn setIflaGeneveTtlInherit(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveDf(): bool;
    fn getIflaGeneveDf(): (&[]u8)?;
    fn setIflaGeneveDf(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveInnerProtoInherit(): bool;
    fn getIflaGeneveInnerProtoInherit(): (&[]u8)?;
    fn setIflaGeneveInnerProtoInherit(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveLocal(): bool;
    fn getIflaGeneveLocal(): (&[]u8)?;
    fn setIflaGeneveLocal(_: auto, val: &[]u8): !void;
    fn hasIflaGeneveLocal6(): bool;
    fn getIflaGeneveLocal6(): (&[]u8)?;
    fn setIflaGeneveLocal6(_: auto, val: &[]u8): !void;
    fn hasIflaGtpFd0(): bool;
    fn getIflaGtpFd0(): (&[]u8)?;
    fn setIflaGtpFd0(_: auto, val: &[]u8): !void;
    fn hasIflaGtpFd1(): bool;
    fn getIflaGtpFd1(): (&[]u8)?;
    fn setIflaGtpFd1(_: auto, val: &[]u8): !void;
    fn hasIflaGtpPdpHashsize(): bool;
    fn getIflaGtpPdpHashsize(): (&[]u8)?;
    fn setIflaGtpPdpHashsize(_: auto, val: &[]u8): !void;
    fn hasIflaGtpRole(): bool;
    fn getIflaGtpRole(): (&[]u8)?;
    fn setIflaGtpRole(_: auto, val: &[]u8): !void;
    fn hasIflaGtpCreateSockets(): bool;
    fn getIflaGtpCreateSockets(): (&[]u8)?;
    fn setIflaGtpCreateSockets(_: auto, val: &[]u8): !void;
    fn hasIflaGtpRestartCount(): bool;
    fn getIflaGtpRestartCount(): (&[]u8)?;
    fn setIflaGtpRestartCount(_: auto, val: &[]u8): !void;
    fn hasIflaGtpLocal(): bool;
    fn getIflaGtpLocal(): (&[]u8)?;
    fn setIflaGtpLocal(_: auto, val: &[]u8): !void;
    fn hasIflaGtpLocal6(): bool;
    fn getIflaGtpLocal6(): (&[]u8)?;
    fn setIflaGtpLocal6(_: auto, val: &[]u8): !void;
    fn hasIflaHsrPort1(): bool;
    fn getIflaHsrPort1(): (&[]u8)?;
    fn setIflaHsrPort1(_: auto, val: &[]u8): !void;
    fn hasIflaHsrPort2(): bool;
    fn getIflaHsrPort2(): (&[]u8)?;
    fn setIflaHsrPort2(_: auto, val: &[]u8): !void;
    fn hasIflaHsrMulticastSpec(): bool;
    fn getIflaHsrMulticastSpec(): (&[]u8)?;
    fn setIflaHsrMulticastSpec(_: auto, val: &[]u8): !void;
    fn hasIflaHsrSupervisionAddr(): bool;
    fn getIflaHsrSupervisionAddr(): (&[]u8)?;
    fn setIflaHsrSupervisionAddr(_: auto, val: &[]u8): !void;
    fn hasIflaHsrSeqNr(): bool;
    fn getIflaHsrSeqNr(): (&[]u8)?;
    fn setIflaHsrSeqNr(_: auto, val: &[]u8): !void;
    fn hasIflaHsrVersion(): bool;
    fn getIflaHsrVersion(): (&[]u8)?;
    fn setIflaHsrVersion(_: auto, val: &[]u8): !void;
    fn hasIflaHsrProtocol(): bool;
    fn getIflaHsrProtocol(): (&[]u8)?;
    fn setIflaHsrProtocol(_: auto, val: &[]u8): !void;
    fn hasIflaHsrInterlink(): bool;
    fn getIflaHsrInterlink(): (&[]u8)?;
    fn setIflaHsrInterlink(_: auto, val: &[]u8): !void;
}

export class VlanFlags {
    flags: u32,
    mask: u32,
    fn parse(b: &[]u8): !VlanFlags;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class VlanQosMapping {
    from_prio: u32,
    to_prio: u32,
    fn parse(b: &[]u8): !VlanQosMapping;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TunnelInfoCodecB {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TunnelInfoCodecB;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TunnelInfoCodecB;
    fn hasIflaIpoibPkey(): bool;
    fn getIflaIpoibPkey(): (&[]u8)?;
    fn setIflaIpoibPkey(_: auto, val: &[]u8): !void;
    fn hasIflaIpoibMode(): bool;
    fn getIflaIpoibMode(): (&[]u8)?;
    fn setIflaIpoibMode(_: auto, val: &[]u8): !void;
    fn hasIflaIpoibUmcast(): bool;
    fn getIflaIpoibUmcast(): (&[]u8)?;
    fn setIflaIpoibUmcast(_: auto, val: &[]u8): !void;
    fn hasIpoibModeDatagram(): bool;
    fn getIpoibModeDatagram(): (&[]u8)?;
    fn setIpoibModeDatagram(_: auto, val: &[]u8): !void;
    fn hasIpoibModeConnected(): bool;
    fn getIpoibModeConnected(): (&[]u8)?;
    fn setIpoibModeConnected(_: auto, val: &[]u8): !void;
    fn hasIflaIptunLink(): bool;
    fn getIflaIptunLink(): (&[]u8)?;
    fn setIflaIptunLink(_: auto, val: &[]u8): !void;
    fn hasIflaIptunLocal(): bool;
    fn getIflaIptunLocal(): (&[]u8)?;
    fn setIflaIptunLocal(_: auto, val: &[]u8): !void;
    fn hasIflaIptunRemote(): bool;
    fn getIflaIptunRemote(): (&[]u8)?;
    fn setIflaIptunRemote(_: auto, val: &[]u8): !void;
    fn hasIflaIptunTtl(): bool;
    fn getIflaIptunTtl(): (&[]u8)?;
    fn setIflaIptunTtl(_: auto, val: &[]u8): !void;
    fn hasIflaIptunTos(): bool;
    fn getIflaIptunTos(): (&[]u8)?;
    fn setIflaIptunTos(_: auto, val: &[]u8): !void;
    fn hasIflaIptunEncapLimit(): bool;
    fn getIflaIptunEncapLimit(): (&[]u8)?;
    fn setIflaIptunEncapLimit(_: auto, val: &[]u8): !void;
    fn hasIflaIptunFlowinfo(): bool;
    fn getIflaIptunFlowinfo(): (&[]u8)?;
    fn setIflaIptunFlowinfo(_: auto, val: &[]u8): !void;
    fn hasIflaIptunFlags(): bool;
    fn getIflaIptunFlags(): (&[]u8)?;
    fn setIflaIptunFlags(_: auto, val: &[]u8): !void;
    fn hasIflaIptunProto(): bool;
    fn getIflaIptunProto(): (&[]u8)?;
    fn setIflaIptunProto(_: auto, val: &[]u8): !void;
    fn hasIflaIptunPmtudisc(): bool;
    fn getIflaIptunPmtudisc(): (&[]u8)?;
    fn setIflaIptunPmtudisc(_: auto, val: &[]u8): !void;
    fn hasIflaIptun6rdPrefix(): bool;
    fn getIflaIptun6rdPrefix(): (&[]u8)?;
    fn setIflaIptun6rdPrefix(_: auto, val: &[]u8): !void;
    fn hasIflaIptun6rdRelayPrefix(): bool;
    fn getIflaIptun6rdRelayPrefix(): (&[]u8)?;
    fn setIflaIptun6rdRelayPrefix(_: auto, val: &[]u8): !void;
    fn hasIflaIptun6rdPrefixlen(): bool;
    fn getIflaIptun6rdPrefixlen(): (&[]u8)?;
    fn setIflaIptun6rdPrefixlen(_: auto, val: &[]u8): !void;
    fn hasIflaIptun6rdRelayPrefixlen(): bool;
    fn getIflaIptun6rdRelayPrefixlen(): (&[]u8)?;
    fn setIflaIptun6rdRelayPrefixlen(_: auto, val: &[]u8): !void;
    fn hasIflaIptunEncapType(): bool;
    fn getIflaIptunEncapType(): (&[]u8)?;
    fn setIflaIptunEncapType(_: auto, val: &[]u8): !void;
    fn hasIflaIptunEncapFlags(): bool;
    fn getIflaIptunEncapFlags(): (&[]u8)?;
    fn setIflaIptunEncapFlags(_: auto, val: &[]u8): !void;
    fn hasIflaIptunEncapSport(): bool;
    fn getIflaIptunEncapSport(): (&[]u8)?;
    fn setIflaIptunEncapSport(_: auto, val: &[]u8): !void;
    fn hasIflaIptunEncapDport(): bool;
    fn getIflaIptunEncapDport(): (&[]u8)?;
    fn setIflaIptunEncapDport(_: auto, val: &[]u8): !void;
    fn hasIflaIptunCollectMetadata(): bool;
    fn getIflaIptunCollectMetadata(): (&[]u8)?;
    fn setIflaIptunCollectMetadata(_: auto, val: &[]u8): !void;
    fn hasIflaIptunFwmark(): bool;
    fn getIflaIptunFwmark(): (&[]u8)?;
    fn setIflaIptunFwmark(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapNone(): bool;
    fn getTunnelEncapNone(): (&[]u8)?;
    fn setTunnelEncapNone(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapFou(): bool;
    fn getTunnelEncapFou(): (&[]u8)?;
    fn setTunnelEncapFou(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapGue(): bool;
    fn getTunnelEncapGue(): (&[]u8)?;
    fn setTunnelEncapGue(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapMpls(): bool;
    fn getTunnelEncapMpls(): (&[]u8)?;
    fn setTunnelEncapMpls(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapFlagCsum(): bool;
    fn getTunnelEncapFlagCsum(): (&[]u8)?;
    fn setTunnelEncapFlagCsum(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapFlagCsum6(): bool;
    fn getTunnelEncapFlagCsum6(): (&[]u8)?;
    fn setTunnelEncapFlagCsum6(_: auto, val: &[]u8): !void;
    fn hasTunnelEncapFlagRemcsum(): bool;
    fn getTunnelEncapFlagRemcsum(): (&[]u8)?;
    fn setTunnelEncapFlagRemcsum(_: auto, val: &[]u8): !void;
    fn hasIflaIpvlanMode(): bool;
    fn getIflaIpvlanMode(): (&[]u8)?;
    fn setIflaIpvlanMode(_: auto, val: &[]u8): !void;
    fn hasIflaIpvlanFlags(): bool;
    fn getIflaIpvlanFlags(): (&[]u8)?;
    fn setIflaIpvlanFlags(_: auto, val: &[]u8): !void;
    fn hasIpvlanModeL2(): bool;
    fn getIpvlanModeL2(): (&[]u8)?;
    fn setIpvlanModeL2(_: auto, val: &[]u8): !void;
    fn hasIpvlanModeL3(): bool;
    fn getIpvlanModeL3(): (&[]u8)?;
    fn setIpvlanModeL3(_: auto, val: &[]u8): !void;
    fn hasIpvlanModeL3s(): bool;
    fn getIpvlanModeL3s(): (&[]u8)?;
    fn setIpvlanModeL3s(_: auto, val: &[]u8): !void;
    fn hasIpvlanFPrivate(): bool;
    fn getIpvlanFPrivate(): (&[]u8)?;
    fn setIpvlanFPrivate(_: auto, val: &[]u8): !void;
    fn hasIpvlanFVepa(): bool;
    fn getIpvlanFVepa(): (&[]u8)?;
    fn setIpvlanFVepa(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanMode(): bool;
    fn getIflaMacvlanMode(): (&[]u8)?;
    fn setIflaMacvlanMode(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanFlags(): bool;
    fn getIflaMacvlanFlags(): (&[]u8)?;
    fn setIflaMacvlanFlags(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanMacaddrMode(): bool;
    fn getIflaMacvlanMacaddrMode(): (&[]u8)?;
    fn setIflaMacvlanMacaddrMode(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanMacaddr(): bool;
    fn getIflaMacvlanMacaddr(): (&[]u8)?;
    fn setIflaMacvlanMacaddr(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanMacaddrData(): bool;
    fn getIflaMacvlanMacaddrData(): (&[]u8)?;
    fn setIflaMacvlanMacaddrData(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanMacaddrCount(): bool;
    fn getIflaMacvlanMacaddrCount(): (&[]u8)?;
    fn setIflaMacvlanMacaddrCount(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanBcQueueLen(): bool;
    fn getIflaMacvlanBcQueueLen(): (&[]u8)?;
    fn setIflaMacvlanBcQueueLen(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanBcQueueLenUsed(): bool;
    fn getIflaMacvlanBcQueueLenUsed(): (&[]u8)?;
    fn setIflaMacvlanBcQueueLenUsed(_: auto, val: &[]u8): !void;
    fn hasIflaMacvlanBcCutoff(): bool;
    fn getIflaMacvlanBcCutoff(): (&[]u8)?;
    fn setIflaMacvlanBcCutoff(_: auto, val: &[]u8): !void;
    fn hasMacvlanFlagNopromisc(): bool;
    fn getMacvlanFlagNopromisc(): (&[]u8)?;
    fn setMacvlanFlagNopromisc(_: auto, val: &[]u8): !void;
    fn hasMacvlanFlagNodst(): bool;
    fn getMacvlanFlagNodst(): (&[]u8)?;
    fn setMacvlanFlagNodst(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecSci(): bool;
    fn getIflaMacsecSci(): (&[]u8)?;
    fn setIflaMacsecSci(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecPort(): bool;
    fn getIflaMacsecPort(): (&[]u8)?;
    fn setIflaMacsecPort(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecIcvLen(): bool;
    fn getIflaMacsecIcvLen(): (&[]u8)?;
    fn setIflaMacsecIcvLen(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecCipherSuite(): bool;
    fn getIflaMacsecCipherSuite(): (&[]u8)?;
    fn setIflaMacsecCipherSuite(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecWindow(): bool;
    fn getIflaMacsecWindow(): (&[]u8)?;
    fn setIflaMacsecWindow(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecEncodingSa(): bool;
    fn getIflaMacsecEncodingSa(): (&[]u8)?;
    fn setIflaMacsecEncodingSa(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecEncrypt(): bool;
    fn getIflaMacsecEncrypt(): (&[]u8)?;
    fn setIflaMacsecEncrypt(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecProtect(): bool;
    fn getIflaMacsecProtect(): (&[]u8)?;
    fn setIflaMacsecProtect(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecIncSci(): bool;
    fn getIflaMacsecIncSci(): (&[]u8)?;
    fn setIflaMacsecIncSci(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecEs(): bool;
    fn getIflaMacsecEs(): (&[]u8)?;
    fn setIflaMacsecEs(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecScb(): bool;
    fn getIflaMacsecScb(): (&[]u8)?;
    fn setIflaMacsecScb(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecReplayProtect(): bool;
    fn getIflaMacsecReplayProtect(): (&[]u8)?;
    fn setIflaMacsecReplayProtect(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecValidation(): bool;
    fn getIflaMacsecValidation(): (&[]u8)?;
    fn setIflaMacsecValidation(_: auto, val: &[]u8): !void;
    fn hasIflaMacsecOffload(): bool;
    fn getIflaMacsecOffload(): (&[]u8)?;
    fn setIflaMacsecOffload(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitPeerInfo(): bool;
    fn getIflaNetkitPeerInfo(): (&[]u8)?;
    fn setIflaNetkitPeerInfo(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitPrimary(): bool;
    fn getIflaNetkitPrimary(): (&[]u8)?;
    fn setIflaNetkitPrimary(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitPolicy(): bool;
    fn getIflaNetkitPolicy(): (&[]u8)?;
    fn setIflaNetkitPolicy(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitPeerPolicy(): bool;
    fn getIflaNetkitPeerPolicy(): (&[]u8)?;
    fn setIflaNetkitPeerPolicy(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitMode(): bool;
    fn getIflaNetkitMode(): (&[]u8)?;
    fn setIflaNetkitMode(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitScrub(): bool;
    fn getIflaNetkitScrub(): (&[]u8)?;
    fn setIflaNetkitScrub(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitPeerScrub(): bool;
    fn getIflaNetkitPeerScrub(): (&[]u8)?;
    fn setIflaNetkitPeerScrub(_: auto, val: &[]u8): !void;
    fn hasIflaNetkitHeadroom(): bool;
    fn getIflaNetkitHeadroom(): (&[]u8)?;
    fn setIflaNetkitHeadroom(_: auto, val: &[]u8): !void;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TunnelInfoCodecC {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TunnelInfoCodecC;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TunnelInfoCodecC;
    fn hasIflaNetkitTailroom(): bool;
    fn getIflaNetkitTailroom(): (&[]u8)?;
    fn setIflaNetkitTailroom(_: auto, val: &[]u8): !void;
    fn hasIflaVlanId(): bool;
    fn getIflaVlanId(): (&[]u8)?;
    fn setIflaVlanId(_: auto, val: &[]u8): !void;
    fn hasIflaVlanFlags(): bool;
    fn getIflaVlanFlags(): (&[]u8)?;
    fn setIflaVlanFlags(_: auto, val: &[]u8): !void;
    fn hasIflaVlanEgressQos(): bool;
    fn getIflaVlanEgressQos(): (&[]u8)?;
    fn setIflaVlanEgressQos(_: auto, val: &[]u8): !void;
    fn hasIflaVlanIngressQos(): bool;
    fn getIflaVlanIngressQos(): (&[]u8)?;
    fn setIflaVlanIngressQos(_: auto, val: &[]u8): !void;
    fn hasIflaVlanProtocol(): bool;
    fn getIflaVlanProtocol(): (&[]u8)?;
    fn setIflaVlanProtocol(_: auto, val: &[]u8): !void;
    fn hasIflaVlanQosMapping(): bool;
    fn getIflaVlanQosMapping(): (&[]u8)?;
    fn setIflaVlanQosMapping(_: auto, val: &[]u8): !void;
    fn hasIflaVrfTable(): bool;
    fn getIflaVrfTable(): (&[]u8)?;
    fn setIflaVrfTable(_: auto, val: &[]u8): !void;
    fn hasIflaVtiLink(): bool;
    fn getIflaVtiLink(): (&[]u8)?;
    fn setIflaVtiLink(_: auto, val: &[]u8): !void;
    fn hasIflaVtiIkey(): bool;
    fn getIflaVtiIkey(): (&[]u8)?;
    fn setIflaVtiIkey(_: auto, val: &[]u8): !void;
    fn hasIflaVtiOkey(): bool;
    fn getIflaVtiOkey(): (&[]u8)?;
    fn setIflaVtiOkey(_: auto, val: &[]u8): !void;
    fn hasIflaVtiLocal(): bool;
    fn getIflaVtiLocal(): (&[]u8)?;
    fn setIflaVtiLocal(_: auto, val: &[]u8): !void;
    fn hasIflaVtiRemote(): bool;
    fn getIflaVtiRemote(): (&[]u8)?;
    fn setIflaVtiRemote(_: auto, val: &[]u8): !void;
    fn hasIflaVtiFwmark(): bool;
    fn getIflaVtiFwmark(): (&[]u8)?;
    fn setIflaVtiFwmark(_: auto, val: &[]u8): !void;
    fn hasVxcanInfoPeer(): bool;
    fn getVxcanInfoPeer(): (&[]u8)?;
    fn setVxcanInfoPeer(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanId(): bool;
    fn getIflaVxlanId(): (&[]u8)?;
    fn setIflaVxlanId(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanGroup(): bool;
    fn getIflaVxlanGroup(): (&[]u8)?;
    fn setIflaVxlanGroup(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLink(): bool;
    fn getIflaVxlanLink(): (&[]u8)?;
    fn setIflaVxlanLink(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLocal(): bool;
    fn getIflaVxlanLocal(): (&[]u8)?;
    fn setIflaVxlanLocal(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanTtl(): bool;
    fn getIflaVxlanTtl(): (&[]u8)?;
    fn setIflaVxlanTtl(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanTos(): bool;
    fn getIflaVxlanTos(): (&[]u8)?;
    fn setIflaVxlanTos(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLearning(): bool;
    fn getIflaVxlanLearning(): (&[]u8)?;
    fn setIflaVxlanLearning(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanAgeing(): bool;
    fn getIflaVxlanAgeing(): (&[]u8)?;
    fn setIflaVxlanAgeing(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLimit(): bool;
    fn getIflaVxlanLimit(): (&[]u8)?;
    fn setIflaVxlanLimit(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanProxy(): bool;
    fn getIflaVxlanProxy(): (&[]u8)?;
    fn setIflaVxlanProxy(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanRsc(): bool;
    fn getIflaVxlanRsc(): (&[]u8)?;
    fn setIflaVxlanRsc(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanL2miss(): bool;
    fn getIflaVxlanL2miss(): (&[]u8)?;
    fn setIflaVxlanL2miss(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanL3miss(): bool;
    fn getIflaVxlanL3miss(): (&[]u8)?;
    fn setIflaVxlanL3miss(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanPort(): bool;
    fn getIflaVxlanPort(): (&[]u8)?;
    fn setIflaVxlanPort(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanGroup6(): bool;
    fn getIflaVxlanGroup6(): (&[]u8)?;
    fn setIflaVxlanGroup6(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLocal6(): bool;
    fn getIflaVxlanLocal6(): (&[]u8)?;
    fn setIflaVxlanLocal6(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanUdpCsum(): bool;
    fn getIflaVxlanUdpCsum(): (&[]u8)?;
    fn setIflaVxlanUdpCsum(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanUdpZeroCsum6Tx(): bool;
    fn getIflaVxlanUdpZeroCsum6Tx(): (&[]u8)?;
    fn setIflaVxlanUdpZeroCsum6Tx(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanUdpZeroCsum6Rx(): bool;
    fn getIflaVxlanUdpZeroCsum6Rx(): (&[]u8)?;
    fn setIflaVxlanUdpZeroCsum6Rx(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanRemcsumTx(): bool;
    fn getIflaVxlanRemcsumTx(): (&[]u8)?;
    fn setIflaVxlanRemcsumTx(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanRemcsumRx(): bool;
    fn getIflaVxlanRemcsumRx(): (&[]u8)?;
    fn setIflaVxlanRemcsumRx(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanGbp(): bool;
    fn getIflaVxlanGbp(): (&[]u8)?;
    fn setIflaVxlanGbp(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanRemcsumNopartial(): bool;
    fn getIflaVxlanRemcsumNopartial(): (&[]u8)?;
    fn setIflaVxlanRemcsumNopartial(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanCollectMetadata(): bool;
    fn getIflaVxlanCollectMetadata(): (&[]u8)?;
    fn setIflaVxlanCollectMetadata(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLabel(): bool;
    fn getIflaVxlanLabel(): (&[]u8)?;
    fn setIflaVxlanLabel(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanGpe(): bool;
    fn getIflaVxlanGpe(): (&[]u8)?;
    fn setIflaVxlanGpe(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanTtlInherit(): bool;
    fn getIflaVxlanTtlInherit(): (&[]u8)?;
    fn setIflaVxlanTtlInherit(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanDf(): bool;
    fn getIflaVxlanDf(): (&[]u8)?;
    fn setIflaVxlanDf(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanVnifilter(): bool;
    fn getIflaVxlanVnifilter(): (&[]u8)?;
    fn setIflaVxlanVnifilter(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLocalbypass(): bool;
    fn getIflaVxlanLocalbypass(): (&[]u8)?;
    fn setIflaVxlanLocalbypass(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanLabelPolicy(): bool;
    fn getIflaVxlanLabelPolicy(): (&[]u8)?;
    fn setIflaVxlanLabelPolicy(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanReservedBits(): bool;
    fn getIflaVxlanReservedBits(): (&[]u8)?;
    fn setIflaVxlanReservedBits(_: auto, val: &[]u8): !void;
    fn hasIflaVxlanMcRoute(): bool;
    fn getIflaVxlanMcRoute(): (&[]u8)?;
    fn setIflaVxlanMcRoute(_: auto, val: &[]u8): !void;
    fn hasIflaXfrmLink(): bool;
    fn getIflaXfrmLink(): (&[]u8)?;
    fn setIflaXfrmLink(_: auto, val: &[]u8): !void;
    fn hasIflaXfrmIfId(): bool;
    fn getIflaXfrmIfId(): (&[]u8)?;
    fn setIflaXfrmIfId(_: auto, val: &[]u8): !void;
    fn hasGreCsum(): bool;
    fn getGreCsum(): (&[]u8)?;
    fn setGreCsum(_: auto, val: &[]u8): !void;
    fn hasGreRouting(): bool;
    fn getGreRouting(): (&[]u8)?;
    fn setGreRouting(_: auto, val: &[]u8): !void;
    fn hasGreKey(): bool;
    fn getGreKey(): (&[]u8)?;
    fn setGreKey(_: auto, val: &[]u8): !void;
    fn hasGreSeq(): bool;
    fn getGreSeq(): (&[]u8)?;
    fn setGreSeq(_: auto, val: &[]u8): !void;
    fn hasGreStrict(): bool;
    fn getGreStrict(): (&[]u8)?;
    fn setGreStrict(_: auto, val: &[]u8): !void;
    fn hasGreRec(): bool;
    fn getGreRec(): (&[]u8)?;
    fn setGreRec(_: auto, val: &[]u8): !void;
    fn hasGreAck(): bool;
    fn getGreAck(): (&[]u8)?;
    fn setGreAck(_: auto, val: &[]u8): !void;
    fn hasGreFlags(): bool;
    fn getGreFlags(): (&[]u8)?;
    fn setGreFlags(_: auto, val: &[]u8): !void;
    fn hasGreVersion(): bool;
    fn getGreVersion(): (&[]u8)?;
    fn setGreVersion(_: auto, val: &[]u8): !void;
    fn hasIflaGreLink(): bool;
    fn getIflaGreLink(): (&[]u8)?;
    fn setIflaGreLink(_: auto, val: &[]u8): !void;
    fn hasIflaGreIflags(): bool;
    fn getIflaGreIflags(): (&[]u8)?;
    fn setIflaGreIflags(_: auto, val: &[]u8): !void;
    fn hasIflaGreOflags(): bool;
    fn getIflaGreOflags(): (&[]u8)?;
    fn setIflaGreOflags(_: auto, val: &[]u8): !void;
    fn hasIflaGreIkey(): bool;
    fn getIflaGreIkey(): (&[]u8)?;
    fn setIflaGreIkey(_: auto, val: &[]u8): !void;
    fn hasIflaGreOkey(): bool;
    fn getIflaGreOkey(): (&[]u8)?;
    fn setIflaGreOkey(_: auto, val: &[]u8): !void;
    fn hasIflaGreLocal(): bool;
    fn getIflaGreLocal(): (&[]u8)?;
    fn setIflaGreLocal(_: auto, val: &[]u8): !void;
    fn hasIflaGreRemote(): bool;
    fn getIflaGreRemote(): (&[]u8)?;
    fn setIflaGreRemote(_: auto, val: &[]u8): !void;
    fn hasIflaGreTtl(): bool;
    fn getIflaGreTtl(): (&[]u8)?;
    fn setIflaGreTtl(_: auto, val: &[]u8): !void;
    fn hasIflaGreTos(): bool;
    fn getIflaGreTos(): (&[]u8)?;
    fn setIflaGreTos(_: auto, val: &[]u8): !void;
    fn hasIflaGrePmtudisc(): bool;
    fn getIflaGrePmtudisc(): (&[]u8)?;
    fn setIflaGrePmtudisc(_: auto, val: &[]u8): !void;
    fn hasIflaGreEncapLimit(): bool;
    fn getIflaGreEncapLimit(): (&[]u8)?;
    fn setIflaGreEncapLimit(_: auto, val: &[]u8): !void;
    fn hasIflaGreFlowinfo(): bool;
    fn getIflaGreFlowinfo(): (&[]u8)?;
    fn setIflaGreFlowinfo(_: auto, val: &[]u8): !void;
    fn hasIflaGreEncapType(): bool;
    fn getIflaGreEncapType(): (&[]u8)?;
    fn setIflaGreEncapType(_: auto, val: &[]u8): !void;
    fn hasIflaGreEncapFlags(): bool;
    fn getIflaGreEncapFlags(): (&[]u8)?;
    fn setIflaGreEncapFlags(_: auto, val: &[]u8): !void;
    fn hasIflaGreEncapSport(): bool;
    fn getIflaGreEncapSport(): (&[]u8)?;
    fn setIflaGreEncapSport(_: auto, val: &[]u8): !void;
    fn hasIflaGreEncapDport(): bool;
    fn getIflaGreEncapDport(): (&[]u8)?;
    fn setIflaGreEncapDport(_: auto, val: &[]u8): !void;
    fn hasIflaGreCollectMetadata(): bool;
    fn getIflaGreCollectMetadata(): (&[]u8)?;
    fn setIflaGreCollectMetadata(_: auto, val: &[]u8): !void;
    fn hasIflaGreFwmark(): bool;
    fn getIflaGreFwmark(): (&[]u8)?;
    fn setIflaGreFwmark(_: auto, val: &[]u8): !void;
    fn hasIflaGreErspanIndex(): bool;
    fn getIflaGreErspanIndex(): (&[]u8)?;
    fn setIflaGreErspanIndex(_: auto, val: &[]u8): !void;
    fn hasIflaGreErspanVer(): bool;
    fn getIflaGreErspanVer(): (&[]u8)?;
    fn setIflaGreErspanVer(_: auto, val: &[]u8): !void;
    fn hasIflaGreErspanDir(): bool;
    fn getIflaGreErspanDir(): (&[]u8)?;
    fn setIflaGreErspanDir(_: auto, val: &[]u8): !void;
    fn hasIflaGreErspanHwid(): bool;
    fn getIflaGreErspanHwid(): (&[]u8)?;
    fn setIflaGreErspanHwid(_: auto, val: &[]u8): !void;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class AfSpecCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): AfSpecCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !AfSpecCodec;
    fn hasIflaAfSpec(): bool;
    fn getIflaAfSpec(): (&[]u8)?;
    fn setIflaAfSpec(_: auto, val: &[]u8): !void;
    fn hasArphrdMctp(): bool;
    fn getArphrdMctp(): (&[]u8)?;
    fn setArphrdMctp(_: auto, val: &[]u8): !void;
    fn hasIflaInetConf(): bool;
    fn getIflaInetConf(): (&[]u8)?;
    fn setIflaInetConf(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfForwarding(): bool;
    fn getIpv4DevconfForwarding(): (&[]u8)?;
    fn setIpv4DevconfForwarding(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfMcForwarding(): bool;
    fn getIpv4DevconfMcForwarding(): (&[]u8)?;
    fn setIpv4DevconfMcForwarding(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfProxyArp(): bool;
    fn getIpv4DevconfProxyArp(): (&[]u8)?;
    fn setIpv4DevconfProxyArp(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfAcceptRedirects(): bool;
    fn getIpv4DevconfAcceptRedirects(): (&[]u8)?;
    fn setIpv4DevconfAcceptRedirects(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfSecureRedirects(): bool;
    fn getIpv4DevconfSecureRedirects(): (&[]u8)?;
    fn setIpv4DevconfSecureRedirects(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfSendRedirects(): bool;
    fn getIpv4DevconfSendRedirects(): (&[]u8)?;
    fn setIpv4DevconfSendRedirects(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfSharedMedia(): bool;
    fn getIpv4DevconfSharedMedia(): (&[]u8)?;
    fn setIpv4DevconfSharedMedia(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfRpFilter(): bool;
    fn getIpv4DevconfRpFilter(): (&[]u8)?;
    fn setIpv4DevconfRpFilter(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfAcceptSourceRoute(): bool;
    fn getIpv4DevconfAcceptSourceRoute(): (&[]u8)?;
    fn setIpv4DevconfAcceptSourceRoute(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfBootpRelay(): bool;
    fn getIpv4DevconfBootpRelay(): (&[]u8)?;
    fn setIpv4DevconfBootpRelay(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfLogMartians(): bool;
    fn getIpv4DevconfLogMartians(): (&[]u8)?;
    fn setIpv4DevconfLogMartians(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfTag(): bool;
    fn getIpv4DevconfTag(): (&[]u8)?;
    fn setIpv4DevconfTag(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpfilter(): bool;
    fn getIpv4DevconfArpfilter(): (&[]u8)?;
    fn setIpv4DevconfArpfilter(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfMediumId(): bool;
    fn getIpv4DevconfMediumId(): (&[]u8)?;
    fn setIpv4DevconfMediumId(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfNopolicy(): bool;
    fn getIpv4DevconfNopolicy(): (&[]u8)?;
    fn setIpv4DevconfNopolicy(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfForceIgmpVersion(): bool;
    fn getIpv4DevconfForceIgmpVersion(): (&[]u8)?;
    fn setIpv4DevconfForceIgmpVersion(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpAnnounce(): bool;
    fn getIpv4DevconfArpAnnounce(): (&[]u8)?;
    fn setIpv4DevconfArpAnnounce(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpIgnore(): bool;
    fn getIpv4DevconfArpIgnore(): (&[]u8)?;
    fn setIpv4DevconfArpIgnore(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfPromoteSecondaries(): bool;
    fn getIpv4DevconfPromoteSecondaries(): (&[]u8)?;
    fn setIpv4DevconfPromoteSecondaries(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpAccept(): bool;
    fn getIpv4DevconfArpAccept(): (&[]u8)?;
    fn setIpv4DevconfArpAccept(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpNotify(): bool;
    fn getIpv4DevconfArpNotify(): (&[]u8)?;
    fn setIpv4DevconfArpNotify(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfAcceptLocal(): bool;
    fn getIpv4DevconfAcceptLocal(): (&[]u8)?;
    fn setIpv4DevconfAcceptLocal(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfSrcVmark(): bool;
    fn getIpv4DevconfSrcVmark(): (&[]u8)?;
    fn setIpv4DevconfSrcVmark(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfRouteLocalnet(): bool;
    fn getIpv4DevconfRouteLocalnet(): (&[]u8)?;
    fn setIpv4DevconfRouteLocalnet(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfIgnoreRoutesWithLinkdown(): bool;
    fn getIpv4DevconfIgnoreRoutesWithLinkdown(): (&[]u8)?;
    fn setIpv4DevconfIgnoreRoutesWithLinkdown(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfDropUnicastInL2Multicast(): bool;
    fn getIpv4DevconfDropUnicastInL2Multicast(): (&[]u8)?;
    fn setIpv4DevconfDropUnicastInL2Multicast(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfDropGratuitousArp(): bool;
    fn getIpv4DevconfDropGratuitousArp(): (&[]u8)?;
    fn setIpv4DevconfDropGratuitousArp(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfBcForwarding(): bool;
    fn getIpv4DevconfBcForwarding(): (&[]u8)?;
    fn setIpv4DevconfBcForwarding(_: auto, val: &[]u8): !void;
    fn hasIpv4DevconfArpEvictNocarrier(): bool;
    fn getIpv4DevconfArpEvictNocarrier(): (&[]u8)?;
    fn setIpv4DevconfArpEvictNocarrier(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Flags(): bool;
    fn getIflaInet6Flags(): (&[]u8)?;
    fn setIflaInet6Flags(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Conf(): bool;
    fn getIflaInet6Conf(): (&[]u8)?;
    fn setIflaInet6Conf(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Stats(): bool;
    fn getIflaInet6Stats(): (&[]u8)?;
    fn setIflaInet6Stats(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Cacheinfo(): bool;
    fn getIflaInet6Cacheinfo(): (&[]u8)?;
    fn setIflaInet6Cacheinfo(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Icmp6stats(): bool;
    fn getIflaInet6Icmp6stats(): (&[]u8)?;
    fn setIflaInet6Icmp6stats(_: auto, val: &[]u8): !void;
    fn hasIflaInet6Token(): bool;
    fn getIflaInet6Token(): (&[]u8)?;
    fn setIflaInet6Token(_: auto, val: &[]u8): !void;
    fn hasIflaInet6AddrGenMode(): bool;
    fn getIflaInet6AddrGenMode(): (&[]u8)?;
    fn setIflaInet6AddrGenMode(_: auto, val: &[]u8): !void;
    fn hasIflaInet6RaMtu(): bool;
    fn getIflaInet6RaMtu(): (&[]u8)?;
    fn setIflaInet6RaMtu(_: auto, val: &[]u8): !void;
    fn hasIflaMctpNet(): bool;
    fn getIflaMctpNet(): (&[]u8)?;
    fn setIflaMctpNet(_: auto, val: &[]u8): !void;
    fn hasIflaMctpPhysBinding(): bool;
    fn getIflaMctpPhysBinding(): (&[]u8)?;
    fn setIflaMctpPhysBinding(_: auto, val: &[]u8): !void;
}

export class Inet6CacheInfo {
    max_reasm_len: u32,
    tstamp: u32,
    reachable_time: u32,
    retrans_time: u32,
    fn parse(b: &[]u8): !Inet6CacheInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class InetDevConf {
    forwarding: i32,
    mc_forwarding: i32,
    proxy_arp: i32,
    accept_redirects: i32,
    secure_redirects: i32,
    send_redirects: i32,
    shared_media: i32,
    rp_filter: i32,
    accept_source_route: i32,
    bootp_relay: i32,
    log_martians: i32,
    tag: i32,
    arpfilter: i32,
    medium_id: i32,
    noxfrm: i32,
    nopolicy: i32,
    force_igmp_version: i32,
    arp_announce: i32,
    arp_ignore: i32,
    promote_secondaries: i32,
    arp_accept: i32,
    arp_notify: i32,
    accept_local: i32,
    src_vmark: i32,
    proxy_arp_pvlan: i32,
    route_localnet: i32,
    igmpv2_unsolicited_report_interval: i32,
    igmpv3_unsolicited_report_interval: i32,
    ignore_routes_with_linkdown: i32,
    drop_unicast_in_l2_multicast: i32,
    drop_gratuitous_arp: i32,
    bc_forwarding: i32,
    fn parse(b: &[]u8): !InetDevConf;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class Inet6DevConf {
    forwarding: i32,
    hoplimit: i32,
    mtu6: i32,
    accept_ra: i32,
    accept_redirects: i32,
    autoconf: i32,
    dad_transmits: i32,
    rtr_solicits: i32,
    rtr_solicit_interval: i32,
    rtr_solicit_delay: i32,
    use_tempaddr: i32,
    temp_valid_lft: i32,
    temp_prefered_lft: i32,
    regen_max_retry: i32,
    max_desync_factor: i32,
    max_addresses: i32,
    force_mld_version: i32,
    accept_ra_defrtr: i32,
    accept_ra_pinfo: i32,
    accept_ra_rtr_pref: i32,
    rtr_probe_interval: i32,
    accept_ra_rt_info_max_plen: i32,
    proxy_ndp: i32,
    optimistic_dad: i32,
    accept_source_route: i32,
    mc_forwarding: i32,
    disable_ipv6: i32,
    accept_dad: i32,
    force_tllao: i32,
    ndisc_notify: i32,
    mldv1_unsolicited_report_interval: i32,
    mldv2_unsolicited_report_interval: i32,
    suppress_frag_ndisc: i32,
    accept_ra_from_local: i32,
    use_optimistic: i32,
    accept_ra_mtu: i32,
    stable_secret: i32,
    use_oif_addrs_only: i32,
    accept_ra_min_hop_limit: i32,
    ignore_routes_with_linkdown: i32,
    drop_unicast_in_l2_multicast: i32,
    drop_unsolicited_na: i32,
    keep_addr_on_down: i32,
    rtr_solicit_max_interval: i32,
    seg6_enabled: i32,
    seg6_require_hmac: i32,
    enhanced_dad: i32,
    addr_gen_mode: i32,
    disable_policy: i32,
    accept_ra_rt_info_min_plen: i32,
    ndisc_tclass: i32,
    rpl_seg_enabled: i32,
    ra_defrtr_metric: i32,
    ioam6_enabled: i32,
    ioam6_id: i32,
    ioam6_id_wide: i32,
    ndisc_evict_nocarrier: i32,
    fn parse(b: &[]u8): !Inet6DevConf;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class Inet6Stats {
    num: u64,
    in_pkts: u64,
    in_octets: u64,
    in_delivers: u64,
    out_forw_datagrams: u64,
    out_pkts: u64,
    out_octets: u64,
    in_hdr_errors: u64,
    in_too_big_errors: u64,
    in_no_routes: u64,
    in_addr_errors: u64,
    in_unknown_protos: u64,
    in_truncated_pkts: u64,
    in_discards: u64,
    out_discards: u64,
    out_no_routes: u64,
    reasm_timeout: u64,
    reasm_reqds: u64,
    reasm_oks: u64,
    reasm_fails: u64,
    frag_oks: u64,
    frag_fails: u64,
    frag_creates: u64,
    in_mcast_pkts: u64,
    out_mcast_pkts: u64,
    in_bcast_pkts: u64,
    out_bcast_pkts: u64,
    in_mcast_octets: u64,
    out_mcast_octets: u64,
    in_bcast_octets: u64,
    out_bcast_octets: u64,
    in_csum_errors: u64,
    in_no_ect_pkts: u64,
    in_ect1_pkts: u64,
    in_ect0_pkts: u64,
    in_ce_pkts: u64,
    reasm_overlaps: u64,
    fn parse(b: &[]u8): !Inet6Stats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class Inet6IcmpStats {
    num: u64,
    in_msgs: u64,
    in_errors: u64,
    out_msgs: u64,
    out_errors: u64,
    csum_errors: u64,
    fn parse(b: &[]u8): !Inet6IcmpStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class LinkXdpInfo {
    fd: i32,
    attached: u8,
    pad0: u8,
    pad1: u16,
    flags: u32,
    prog_id: u32,
    drv_prog_id: u32,
    skb_prog_id: u32,
    hw_prog_id: u32,
    fn parse(b: &[]u8): !LinkXdpInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class LinkFlags {
    bits: u32,
    fn empty(): LinkFlags;
    fn fromBits(raw: u32): LinkFlags;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): LinkFlags;
    fn without(mask: u32): LinkFlags;
    fn isEmpty(): bool;
    fn eql(other: LinkFlags): bool;
    fn isUp(): bool;
    fn isBroadcast(): bool;
    fn isDebug(): bool;
    fn isLoopback(): bool;
    fn isPointopoint(): bool;
    fn isNotrailers(): bool;
    fn isRunning(): bool;
    fn isNoarp(): bool;
    fn isPromisc(): bool;
    fn isAllmulti(): bool;
    fn isController(): bool;
    fn isPort(): bool;
    fn isMulticast(): bool;
    fn isPortsel(): bool;
    fn isAutomedia(): bool;
    fn isDynamic(): bool;
    fn isLowerUp(): bool;
    fn isDormant(): bool;
    fn isEcho(): bool;
}

export class IpVlanFlagsSet {
    bits: u16,
    fn empty(): IpVlanFlagsSet;
    fn fromBits(raw: u16): IpVlanFlagsSet;
    fn rawBits(): u16;
    fn contains(mask: u16): bool;
    fn with(mask: u16): IpVlanFlagsSet;
    fn without(mask: u16): IpVlanFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: IpVlanFlagsSet): bool;
    fn isPrivate(): bool;
    fn isVepa(): bool;
}

export class VlanFlagsSet {
    bits: u32,
    fn empty(): VlanFlagsSet;
    fn fromBits(raw: u32): VlanFlagsSet;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): VlanFlagsSet;
    fn without(mask: u32): VlanFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: VlanFlagsSet): bool;
    fn isReorderHdr(): bool;
    fn isGvrp(): bool;
    fn isLooseBinding(): bool;
    fn isMvrp(): bool;
    fn isBridgeBinding(): bool;
}

export class BridgeVlanFlagsSet {
    bits: u16,
    fn empty(): BridgeVlanFlagsSet;
    fn fromBits(raw: u16): BridgeVlanFlagsSet;
    fn rawBits(): u16;
    fn contains(mask: u16): bool;
    fn with(mask: u16): BridgeVlanFlagsSet;
    fn without(mask: u16): BridgeVlanFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: BridgeVlanFlagsSet): bool;
    fn isMaster(): bool;
    fn isPvid(): bool;
    fn isUntagged(): bool;
    fn isRangeBegin(): bool;
    fn isRangeEnd(): bool;
    fn isBcastFlood(): bool;
    fn isGlobalMcastSnoop(): bool;
    fn isTunnelInfo(): bool;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class RouteAttrCodecA {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): RouteAttrCodecA;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !RouteAttrCodecA;
    fn hasRtaDst(): bool;
    fn getRtaDst(): (&[]u8)?;
    fn setRtaDst(_: auto, val: &[]u8): !void;
    fn hasRtaSrc(): bool;
    fn getRtaSrc(): (&[]u8)?;
    fn setRtaSrc(_: auto, val: &[]u8): !void;
    fn hasRtaIif(): bool;
    fn getRtaIif(): (&[]u8)?;
    fn setRtaIif(_: auto, val: &[]u8): !void;
    fn hasRtaOif(): bool;
    fn getRtaOif(): (&[]u8)?;
    fn setRtaOif(_: auto, val: &[]u8): !void;
    fn hasRtaGateway(): bool;
    fn getRtaGateway(): (&[]u8)?;
    fn setRtaGateway(_: auto, val: &[]u8): !void;
    fn hasRtaPriority(): bool;
    fn getRtaPriority(): (&[]u8)?;
    fn setRtaPriority(_: auto, val: &[]u8): !void;
    fn hasRtaPrefsrc(): bool;
    fn getRtaPrefsrc(): (&[]u8)?;
    fn setRtaPrefsrc(_: auto, val: &[]u8): !void;
    fn hasRtaMetrics(): bool;
    fn getRtaMetrics(): (&[]u8)?;
    fn setRtaMetrics(_: auto, val: &[]u8): !void;
    fn hasRtaMultipath(): bool;
    fn getRtaMultipath(): (&[]u8)?;
    fn setRtaMultipath(_: auto, val: &[]u8): !void;
    fn hasRtaFlow(): bool;
    fn getRtaFlow(): (&[]u8)?;
    fn setRtaFlow(_: auto, val: &[]u8): !void;
    fn hasRtaCacheinfo(): bool;
    fn getRtaCacheinfo(): (&[]u8)?;
    fn setRtaCacheinfo(_: auto, val: &[]u8): !void;
    fn hasRtaTable(): bool;
    fn getRtaTable(): (&[]u8)?;
    fn setRtaTable(_: auto, val: &[]u8): !void;
    fn hasRtaMark(): bool;
    fn getRtaMark(): (&[]u8)?;
    fn setRtaMark(_: auto, val: &[]u8): !void;
    fn hasRtaMfcStats(): bool;
    fn getRtaMfcStats(): (&[]u8)?;
    fn setRtaMfcStats(_: auto, val: &[]u8): !void;
    fn hasRtaVia(): bool;
    fn getRtaVia(): (&[]u8)?;
    fn setRtaVia(_: auto, val: &[]u8): !void;
    fn hasRtaNewdst(): bool;
    fn getRtaNewdst(): (&[]u8)?;
    fn setRtaNewdst(_: auto, val: &[]u8): !void;
    fn hasRtaPref(): bool;
    fn getRtaPref(): (&[]u8)?;
    fn setRtaPref(_: auto, val: &[]u8): !void;
    fn hasRtaEncapType(): bool;
    fn getRtaEncapType(): (&[]u8)?;
    fn setRtaEncapType(_: auto, val: &[]u8): !void;
    fn hasRtaEncap(): bool;
    fn getRtaEncap(): (&[]u8)?;
    fn setRtaEncap(_: auto, val: &[]u8): !void;
    fn hasRtaExpires(): bool;
    fn getRtaExpires(): (&[]u8)?;
    fn setRtaExpires(_: auto, val: &[]u8): !void;
    fn hasRtaUid(): bool;
    fn getRtaUid(): (&[]u8)?;
    fn setRtaUid(_: auto, val: &[]u8): !void;
    fn hasRtaTtlPropagate(): bool;
    fn getRtaTtlPropagate(): (&[]u8)?;
    fn setRtaTtlPropagate(_: auto, val: &[]u8): !void;
    fn hasRtaIpProto(): bool;
    fn getRtaIpProto(): (&[]u8)?;
    fn setRtaIpProto(_: auto, val: &[]u8): !void;
    fn hasRtaSport(): bool;
    fn getRtaSport(): (&[]u8)?;
    fn setRtaSport(_: auto, val: &[]u8): !void;
    fn hasRtaDport(): bool;
    fn getRtaDport(): (&[]u8)?;
    fn setRtaDport(_: auto, val: &[]u8): !void;
    fn hasRtaNhId(): bool;
    fn getRtaNhId(): (&[]u8)?;
    fn setRtaNhId(_: auto, val: &[]u8): !void;
    fn hasRtaFlowlabel(): bool;
    fn getRtaFlowlabel(): (&[]u8)?;
    fn setRtaFlowlabel(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelUnspec(): bool;
    fn getIoam6IptunnelUnspec(): (&[]u8)?;
    fn setIoam6IptunnelUnspec(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelMode(): bool;
    fn getIoam6IptunnelMode(): (&[]u8)?;
    fn setIoam6IptunnelMode(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelDst(): bool;
    fn getIoam6IptunnelDst(): (&[]u8)?;
    fn setIoam6IptunnelDst(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelTrace(): bool;
    fn getIoam6IptunnelTrace(): (&[]u8)?;
    fn setIoam6IptunnelTrace(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelFreqK(): bool;
    fn getIoam6IptunnelFreqK(): (&[]u8)?;
    fn setIoam6IptunnelFreqK(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelFreqN(): bool;
    fn getIoam6IptunnelFreqN(): (&[]u8)?;
    fn setIoam6IptunnelFreqN(_: auto, val: &[]u8): !void;
    fn hasIoam6IptunnelSrc(): bool;
    fn getIoam6IptunnelSrc(): (&[]u8)?;
    fn setIoam6IptunnelSrc(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapNone(): bool;
    fn getLwtunnelEncapNone(): (&[]u8)?;
    fn setLwtunnelEncapNone(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapMpls(): bool;
    fn getLwtunnelEncapMpls(): (&[]u8)?;
    fn setLwtunnelEncapMpls(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapIp(): bool;
    fn getLwtunnelEncapIp(): (&[]u8)?;
    fn setLwtunnelEncapIp(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapIla(): bool;
    fn getLwtunnelEncapIla(): (&[]u8)?;
    fn setLwtunnelEncapIla(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapIp6(): bool;
    fn getLwtunnelEncapIp6(): (&[]u8)?;
    fn setLwtunnelEncapIp6(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapSeg6(): bool;
    fn getLwtunnelEncapSeg6(): (&[]u8)?;
    fn setLwtunnelEncapSeg6(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapBpf(): bool;
    fn getLwtunnelEncapBpf(): (&[]u8)?;
    fn setLwtunnelEncapBpf(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapSeg6Local(): bool;
    fn getLwtunnelEncapSeg6Local(): (&[]u8)?;
    fn setLwtunnelEncapSeg6Local(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapRpl(): bool;
    fn getLwtunnelEncapRpl(): (&[]u8)?;
    fn setLwtunnelEncapRpl(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapIoam6(): bool;
    fn getLwtunnelEncapIoam6(): (&[]u8)?;
    fn setLwtunnelEncapIoam6(_: auto, val: &[]u8): !void;
    fn hasLwtunnelEncapXfrm(): bool;
    fn getLwtunnelEncapXfrm(): (&[]u8)?;
    fn setLwtunnelEncapXfrm(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpUnspec(): bool;
    fn getLwtunnelIpUnspec(): (&[]u8)?;
    fn setLwtunnelIpUnspec(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpId(): bool;
    fn getLwtunnelIpId(): (&[]u8)?;
    fn setLwtunnelIpId(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpDst(): bool;
    fn getLwtunnelIpDst(): (&[]u8)?;
    fn setLwtunnelIpDst(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpSrc(): bool;
    fn getLwtunnelIpSrc(): (&[]u8)?;
    fn setLwtunnelIpSrc(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpTtl(): bool;
    fn getLwtunnelIpTtl(): (&[]u8)?;
    fn setLwtunnelIpTtl(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpTos(): bool;
    fn getLwtunnelIpTos(): (&[]u8)?;
    fn setLwtunnelIpTos(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpFlags(): bool;
    fn getLwtunnelIpFlags(): (&[]u8)?;
    fn setLwtunnelIpFlags(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Unspec(): bool;
    fn getLwtunnelIp6Unspec(): (&[]u8)?;
    fn setLwtunnelIp6Unspec(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Id(): bool;
    fn getLwtunnelIp6Id(): (&[]u8)?;
    fn setLwtunnelIp6Id(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Dst(): bool;
    fn getLwtunnelIp6Dst(): (&[]u8)?;
    fn setLwtunnelIp6Dst(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Src(): bool;
    fn getLwtunnelIp6Src(): (&[]u8)?;
    fn setLwtunnelIp6Src(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Hoplimit(): bool;
    fn getLwtunnelIp6Hoplimit(): (&[]u8)?;
    fn setLwtunnelIp6Hoplimit(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Tc(): bool;
    fn getLwtunnelIp6Tc(): (&[]u8)?;
    fn setLwtunnelIp6Tc(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIp6Flags(): bool;
    fn getLwtunnelIp6Flags(): (&[]u8)?;
    fn setLwtunnelIp6Flags(_: auto, val: &[]u8): !void;
    fn hasIpTunnelCsumBit(): bool;
    fn getIpTunnelCsumBit(): (&[]u8)?;
    fn setIpTunnelCsumBit(_: auto, val: &[]u8): !void;
    fn hasIpTunnelKeyBit(): bool;
    fn getIpTunnelKeyBit(): (&[]u8)?;
    fn setIpTunnelKeyBit(_: auto, val: &[]u8): !void;
}

export class RouteCacheInfo {
    clntref: u32,
    last_use: u32,
    expires: u32,
    error_cnt: u32,
    used: u32,
    id: u32,
    ts: u32,
    tsage: u32,
    fn parse(b: &[]u8): !RouteCacheInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class RouteMfcStats {
    packets: u64,
    bytes: u64,
    wrong_if: u64,
    fn parse(b: &[]u8): !RouteMfcStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class RouteAttrCodecB {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): RouteAttrCodecB;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !RouteAttrCodecB;
    fn hasIpTunnelSeqBit(): bool;
    fn getIpTunnelSeqBit(): (&[]u8)?;
    fn setIpTunnelSeqBit(_: auto, val: &[]u8): !void;
    fn hasLwtXfrmUnspec(): bool;
    fn getLwtXfrmUnspec(): (&[]u8)?;
    fn setLwtXfrmUnspec(_: auto, val: &[]u8): !void;
    fn hasLwtXfrmIfId(): bool;
    fn getLwtXfrmIfId(): (&[]u8)?;
    fn setLwtXfrmIfId(_: auto, val: &[]u8): !void;
    fn hasLwtXfrmLink(): bool;
    fn getLwtXfrmLink(): (&[]u8)?;
    fn setLwtXfrmLink(_: auto, val: &[]u8): !void;
    fn hasRtaxLock(): bool;
    fn getRtaxLock(): (&[]u8)?;
    fn setRtaxLock(_: auto, val: &[]u8): !void;
    fn hasRtaxMtu(): bool;
    fn getRtaxMtu(): (&[]u8)?;
    fn setRtaxMtu(_: auto, val: &[]u8): !void;
    fn hasRtaxWindow(): bool;
    fn getRtaxWindow(): (&[]u8)?;
    fn setRtaxWindow(_: auto, val: &[]u8): !void;
    fn hasRtaxRtt(): bool;
    fn getRtaxRtt(): (&[]u8)?;
    fn setRtaxRtt(_: auto, val: &[]u8): !void;
    fn hasRtaxRttvar(): bool;
    fn getRtaxRttvar(): (&[]u8)?;
    fn setRtaxRttvar(_: auto, val: &[]u8): !void;
    fn hasRtaxSsthresh(): bool;
    fn getRtaxSsthresh(): (&[]u8)?;
    fn setRtaxSsthresh(_: auto, val: &[]u8): !void;
    fn hasRtaxCwnd(): bool;
    fn getRtaxCwnd(): (&[]u8)?;
    fn setRtaxCwnd(_: auto, val: &[]u8): !void;
    fn hasRtaxAdvmss(): bool;
    fn getRtaxAdvmss(): (&[]u8)?;
    fn setRtaxAdvmss(_: auto, val: &[]u8): !void;
    fn hasRtaxReordering(): bool;
    fn getRtaxReordering(): (&[]u8)?;
    fn setRtaxReordering(_: auto, val: &[]u8): !void;
    fn hasRtaxHoplimit(): bool;
    fn getRtaxHoplimit(): (&[]u8)?;
    fn setRtaxHoplimit(_: auto, val: &[]u8): !void;
    fn hasRtaxInitcwnd(): bool;
    fn getRtaxInitcwnd(): (&[]u8)?;
    fn setRtaxInitcwnd(_: auto, val: &[]u8): !void;
    fn hasRtaxFeatures(): bool;
    fn getRtaxFeatures(): (&[]u8)?;
    fn setRtaxFeatures(_: auto, val: &[]u8): !void;
    fn hasRtaxRtoMin(): bool;
    fn getRtaxRtoMin(): (&[]u8)?;
    fn setRtaxRtoMin(_: auto, val: &[]u8): !void;
    fn hasRtaxInitrwnd(): bool;
    fn getRtaxInitrwnd(): (&[]u8)?;
    fn setRtaxInitrwnd(_: auto, val: &[]u8): !void;
    fn hasRtaxQuickack(): bool;
    fn getRtaxQuickack(): (&[]u8)?;
    fn setRtaxQuickack(_: auto, val: &[]u8): !void;
    fn hasRtaxCcAlgo(): bool;
    fn getRtaxCcAlgo(): (&[]u8)?;
    fn setRtaxCcAlgo(_: auto, val: &[]u8): !void;
    fn hasRtaxFastopenNoCookie(): bool;
    fn getRtaxFastopenNoCookie(): (&[]u8)?;
    fn setRtaxFastopenNoCookie(_: auto, val: &[]u8): !void;
    fn hasMplsIptunnelDst(): bool;
    fn getMplsIptunnelDst(): (&[]u8)?;
    fn setMplsIptunnelDst(_: auto, val: &[]u8): !void;
    fn hasMplsIptunnelTtl(): bool;
    fn getMplsIptunnelTtl(): (&[]u8)?;
    fn setMplsIptunnelTtl(_: auto, val: &[]u8): !void;
    fn hasRplIptunnelUnspec(): bool;
    fn getRplIptunnelUnspec(): (&[]u8)?;
    fn setRplIptunnelUnspec(_: auto, val: &[]u8): !void;
    fn hasRplIptunnelSrh(): bool;
    fn getRplIptunnelSrh(): (&[]u8)?;
    fn setRplIptunnelSrh(_: auto, val: &[]u8): !void;
    fn hasSeg6IptunnelSrh(): bool;
    fn getSeg6IptunnelSrh(): (&[]u8)?;
    fn setSeg6IptunnelSrh(_: auto, val: &[]u8): !void;
    fn hasSeg6IptunnelSrc(): bool;
    fn getSeg6IptunnelSrc(): (&[]u8)?;
    fn setSeg6IptunnelSrc(_: auto, val: &[]u8): !void;
    fn hasSeg6IptunnelTable(): bool;
    fn getSeg6IptunnelTable(): (&[]u8)?;
    fn setSeg6IptunnelTable(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalUnspec(): bool;
    fn getSeg6LocalUnspec(): (&[]u8)?;
    fn setSeg6LocalUnspec(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalAction(): bool;
    fn getSeg6LocalAction(): (&[]u8)?;
    fn setSeg6LocalAction(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalSrh(): bool;
    fn getSeg6LocalSrh(): (&[]u8)?;
    fn setSeg6LocalSrh(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalTable(): bool;
    fn getSeg6LocalTable(): (&[]u8)?;
    fn setSeg6LocalTable(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalNh4(): bool;
    fn getSeg6LocalNh4(): (&[]u8)?;
    fn setSeg6LocalNh4(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalNh6(): bool;
    fn getSeg6LocalNh6(): (&[]u8)?;
    fn setSeg6LocalNh6(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalIif(): bool;
    fn getSeg6LocalIif(): (&[]u8)?;
    fn setSeg6LocalIif(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalOif(): bool;
    fn getSeg6LocalOif(): (&[]u8)?;
    fn setSeg6LocalOif(_: auto, val: &[]u8): !void;
    fn hasSeg6LocalVrftable(): bool;
    fn getSeg6LocalVrftable(): (&[]u8)?;
    fn setSeg6LocalVrftable(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOpts(): bool;
    fn getLwtunnelIpOpts(): (&[]u8)?;
    fn setLwtunnelIpOpts(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptsGeneve(): bool;
    fn getLwtunnelIpOptsGeneve(): (&[]u8)?;
    fn setLwtunnelIpOptsGeneve(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptsVxlan(): bool;
    fn getLwtunnelIpOptsVxlan(): (&[]u8)?;
    fn setLwtunnelIpOptsVxlan(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptsErspan(): bool;
    fn getLwtunnelIpOptsErspan(): (&[]u8)?;
    fn setLwtunnelIpOptsErspan(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptGeneveClass(): bool;
    fn getLwtunnelIpOptGeneveClass(): (&[]u8)?;
    fn setLwtunnelIpOptGeneveClass(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptGeneveType(): bool;
    fn getLwtunnelIpOptGeneveType(): (&[]u8)?;
    fn setLwtunnelIpOptGeneveType(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptGeneveData(): bool;
    fn getLwtunnelIpOptGeneveData(): (&[]u8)?;
    fn setLwtunnelIpOptGeneveData(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptVxlanGbp(): bool;
    fn getLwtunnelIpOptVxlanGbp(): (&[]u8)?;
    fn setLwtunnelIpOptVxlanGbp(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptErspanVer(): bool;
    fn getLwtunnelIpOptErspanVer(): (&[]u8)?;
    fn setLwtunnelIpOptErspanVer(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptErspanIndex(): bool;
    fn getLwtunnelIpOptErspanIndex(): (&[]u8)?;
    fn setLwtunnelIpOptErspanIndex(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptErspanDir(): bool;
    fn getLwtunnelIpOptErspanDir(): (&[]u8)?;
    fn setLwtunnelIpOptErspanDir(_: auto, val: &[]u8): !void;
    fn hasLwtunnelIpOptErspanHwid(): bool;
    fn getLwtunnelIpOptErspanHwid(): (&[]u8)?;
    fn setLwtunnelIpOptErspanHwid(_: auto, val: &[]u8): !void;
}

export class RouteNextHopHdr {
    len: u16,
    flags: u8,
    hops: u8,
    ifindex: i32,
    fn parse(b: &[]u8): !RouteNextHopHdr;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class RouteMetricsRecord {
    lock: u32,
    mtu: u32,
    window: u32,
    rtt: u32,
    rttvar: u32,
    ssthresh: u32,
    cwnd: u32,
    advmss: u32,
    reordering: u32,
    hoplimit: u32,
    initcwnd: u32,
    features: u32,
    rto_min: u32,
    initrwnd: u32,
    quickack: u32,
    fastopen_no_cookie: u32,
    fn parse(b: &[]u8): !RouteMetricsRecord;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class MplsLabelEntry {
    raw_be: u32,
    fn parse(b: &[]u8): !MplsLabelEntry;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class StatsBridgeSpanningTree {
    rx_bpdu: u64,
    tx_bpdu: u64,
    rx_tcn: u64,
    tx_tcn: u64,
    transition_blk: u64,
    transition_fwd: u64,
    fn parse(b: &[]u8): !StatsBridgeSpanningTree;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class StatsBridgeMcast {
    igmp_v1_rx: u64,
    igmp_v2_rx: u64,
    igmp_v3_rx: u64,
    igmp_v1_tx: u64,
    igmp_v2_tx: u64,
    igmp_v3_tx: u64,
    igmp_v1_reports_rx: u64,
    igmp_v2_reports_rx: u64,
    igmp_v3_reports_rx: u64,
    igmp_v1_reports_tx: u64,
    igmp_v2_reports_tx: u64,
    igmp_v3_reports_tx: u64,
    igmp_leaves_rx: u64,
    igmp_leaves_tx: u64,
    igmp_parse_errors: u64,
    mld_v1_rx: u64,
    mld_v2_rx: u64,
    mld_v1_tx: u64,
    mld_v2_tx: u64,
    mld_v1_reports_rx: u64,
    mld_v2_reports_rx: u64,
    mld_v1_reports_tx: u64,
    mld_v2_reports_tx: u64,
    mld_leaves_rx: u64,
    mld_leaves_tx: u64,
    mld_parse_errors: u64,
    fn parse(b: &[]u8): !StatsBridgeMcast;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class NeighbourTableConfig {
    key_len: u16,
    entry_size: u16,
    entries: u32,
    last_flush: u32,
    last_rand: u32,
    hash_rnd: u32,
    hash_mask: u32,
    hash_chain_gc: u32,
    proxy_qlen: u32,
    fn parse(b: &[]u8): !NeighbourTableConfig;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class PrefixCacheInfo {
    preferred_time: u32,
    valid_time: u32,
    fn parse(b: &[]u8): !PrefixCacheInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class StatsLinkOffloadCpuHit {
    rx_packets: u64,
    tx_packets: u64,
    rx_bytes: u64,
    tx_bytes: u64,
    rx_errors: u64,
    tx_errors: u64,
    rx_dropped: u64,
    tx_dropped: u64,
    fn parse(b: &[]u8): !StatsLinkOffloadCpuHit;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class RouteFlagsSet {
    bits: u32,
    fn empty(): RouteFlagsSet;
    fn fromBits(raw: u32): RouteFlagsSet;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): RouteFlagsSet;
    fn without(mask: u32): RouteFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: RouteFlagsSet): bool;
    fn isNotify(): bool;
    fn isCloned(): bool;
    fn isEqualize(): bool;
    fn isPrefix(): bool;
    fn isLookupTable(): bool;
    fn isFibMatch(): bool;
    fn isOffload(): bool;
    fn isTrap(): bool;
    fn isOffloadFailed(): bool;
}

export class RouteNextHopFlagsSet {
    bits: u8,
    fn empty(): RouteNextHopFlagsSet;
    fn fromBits(raw: u8): RouteNextHopFlagsSet;
    fn rawBits(): u8;
    fn contains(mask: u8): bool;
    fn with(mask: u8): RouteNextHopFlagsSet;
    fn without(mask: u8): RouteNextHopFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: RouteNextHopFlagsSet): bool;
    fn isDead(): bool;
    fn isPervasive(): bool;
    fn isOnlink(): bool;
    fn isOffload(): bool;
    fn isLinkdown(): bool;
    fn isUnresolved(): bool;
    fn isTrap(): bool;
}

export class NeighbourStateSet {
    bits: u16,
    fn empty(): NeighbourStateSet;
    fn fromBits(raw: u16): NeighbourStateSet;
    fn rawBits(): u16;
    fn contains(mask: u16): bool;
    fn with(mask: u16): NeighbourStateSet;
    fn without(mask: u16): NeighbourStateSet;
    fn isEmpty(): bool;
    fn eql(other: NeighbourStateSet): bool;
    fn isIncomplete(): bool;
    fn isReachable(): bool;
    fn isStale(): bool;
    fn isDelay(): bool;
    fn isProbe(): bool;
    fn isFailed(): bool;
    fn isNoarp(): bool;
    fn isPermanent(): bool;
}

export class NeighbourFlagsSet {
    bits: u8,
    fn empty(): NeighbourFlagsSet;
    fn fromBits(raw: u8): NeighbourFlagsSet;
    fn rawBits(): u8;
    fn contains(mask: u8): bool;
    fn with(mask: u8): NeighbourFlagsSet;
    fn without(mask: u8): NeighbourFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: NeighbourFlagsSet): bool;
    fn isUse(): bool;
    fn isSelf(): bool;
    fn isMaster(): bool;
    fn isProxy(): bool;
    fn isExtLearned(): bool;
    fn isOffloaded(): bool;
    fn isSticky(): bool;
    fn isRouter(): bool;
}

export class NeighbourFlagsExtSet {
    bits: u32,
    fn empty(): NeighbourFlagsExtSet;
    fn fromBits(raw: u32): NeighbourFlagsExtSet;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): NeighbourFlagsExtSet;
    fn without(mask: u32): NeighbourFlagsExtSet;
    fn isEmpty(): bool;
    fn eql(other: NeighbourFlagsExtSet): bool;
    fn isManaged(): bool;
    fn isLocked(): bool;
}

export class RuleFlagsSet {
    bits: u32,
    fn empty(): RuleFlagsSet;
    fn fromBits(raw: u32): RuleFlagsSet;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): RuleFlagsSet;
    fn without(mask: u32): RuleFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: RuleFlagsSet): bool;
    fn isPermanent(): bool;
    fn isInvert(): bool;
    fn isUnresolved(): bool;
    fn isIifDetached(): bool;
    fn isOifDetached(): bool;
    fn isFindSaddr(): bool;
}

export class StatsFilterMask {
    bits: u32,
    fn empty(): StatsFilterMask;
    fn fromBits(raw: u32): StatsFilterMask;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): StatsFilterMask;
    fn without(mask: u32): StatsFilterMask;
    fn isEmpty(): bool;
    fn eql(other: StatsFilterMask): bool;
    fn isLink64(): bool;
    fn isLinkXstats(): bool;
    fn isLinkXstatsSlave(): bool;
    fn isLinkOffloadXstats(): bool;
    fn isAfSpec(): bool;
}

export class PrefixFlagsSet {
    bits: u8,
    fn empty(): PrefixFlagsSet;
    fn fromBits(raw: u8): PrefixFlagsSet;
    fn rawBits(): u8;
    fn contains(mask: u8): bool;
    fn with(mask: u8): PrefixFlagsSet;
    fn without(mask: u8): PrefixFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: PrefixFlagsSet): bool;
    fn isOnlink(): bool;
    fn isAutoconf(): bool;
}

export class AddressFlagsSet {
    bits: u32,
    fn empty(): AddressFlagsSet;
    fn fromBits(raw: u32): AddressFlagsSet;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): AddressFlagsSet;
    fn without(mask: u32): AddressFlagsSet;
    fn isEmpty(): bool;
    fn eql(other: AddressFlagsSet): bool;
    fn isSecondary(): bool;
    fn isNodad(): bool;
    fn isOptimistic(): bool;
    fn isDadfailed(): bool;
    fn isHomeaddress(): bool;
    fn isDeprecated(): bool;
    fn isTentative(): bool;
    fn isPermanent(): bool;
    fn isManagetempaddr(): bool;
    fn isNoprefixroute(): bool;
    fn isMcautojoin(): bool;
    fn isStablePrivacy(): bool;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TcAttrCodecA {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TcAttrCodecA;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TcAttrCodecA;
    fn hasTcaKind(): bool;
    fn getTcaKind(): (&[]u8)?;
    fn setTcaKind(_: auto, val: &[]u8): !void;
    fn hasTcaOptions(): bool;
    fn getTcaOptions(): (&[]u8)?;
    fn setTcaOptions(_: auto, val: &[]u8): !void;
    fn hasTcaStats(): bool;
    fn getTcaStats(): (&[]u8)?;
    fn setTcaStats(_: auto, val: &[]u8): !void;
    fn hasTcaXstats(): bool;
    fn getTcaXstats(): (&[]u8)?;
    fn setTcaXstats(_: auto, val: &[]u8): !void;
    fn hasTcaRate(): bool;
    fn getTcaRate(): (&[]u8)?;
    fn setTcaRate(_: auto, val: &[]u8): !void;
    fn hasTcaFcnt(): bool;
    fn getTcaFcnt(): (&[]u8)?;
    fn setTcaFcnt(_: auto, val: &[]u8): !void;
    fn hasTcaStats2(): bool;
    fn getTcaStats2(): (&[]u8)?;
    fn setTcaStats2(_: auto, val: &[]u8): !void;
    fn hasTcaStab(): bool;
    fn getTcaStab(): (&[]u8)?;
    fn setTcaStab(_: auto, val: &[]u8): !void;
    fn hasTcaDumpInvisible(): bool;
    fn getTcaDumpInvisible(): (&[]u8)?;
    fn setTcaDumpInvisible(_: auto, val: &[]u8): !void;
    fn hasTcaChain(): bool;
    fn getTcaChain(): (&[]u8)?;
    fn setTcaChain(_: auto, val: &[]u8): !void;
    fn hasTcaHwOffload(): bool;
    fn getTcaHwOffload(): (&[]u8)?;
    fn setTcaHwOffload(_: auto, val: &[]u8): !void;
    fn hasMinPriority(): bool;
    fn getMinPriority(): (&[]u8)?;
    fn setMinPriority(_: auto, val: &[]u8): !void;
    fn hasMinIngress(): bool;
    fn getMinIngress(): (&[]u8)?;
    fn setMinIngress(_: auto, val: &[]u8): !void;
    fn hasMinEgress(): bool;
    fn getMinEgress(): (&[]u8)?;
    fn setMinEgress(_: auto, val: &[]u8): !void;
    fn hasTcaActTab(): bool;
    fn getTcaActTab(): (&[]u8)?;
    fn setTcaActTab(_: auto, val: &[]u8): !void;
    fn hasTcaActKind(): bool;
    fn getTcaActKind(): (&[]u8)?;
    fn setTcaActKind(_: auto, val: &[]u8): !void;
    fn hasTcaActOptions(): bool;
    fn getTcaActOptions(): (&[]u8)?;
    fn setTcaActOptions(_: auto, val: &[]u8): !void;
    fn hasTcaActIndex(): bool;
    fn getTcaActIndex(): (&[]u8)?;
    fn setTcaActIndex(_: auto, val: &[]u8): !void;
    fn hasTcaActStats(): bool;
    fn getTcaActStats(): (&[]u8)?;
    fn setTcaActStats(_: auto, val: &[]u8): !void;
    fn hasTcaActCookie(): bool;
    fn getTcaActCookie(): (&[]u8)?;
    fn setTcaActCookie(_: auto, val: &[]u8): !void;
    fn hasTcaActInHwCount(): bool;
    fn getTcaActInHwCount(): (&[]u8)?;
    fn setTcaActInHwCount(_: auto, val: &[]u8): !void;
    fn hasTcaRootFlags(): bool;
    fn getTcaRootFlags(): (&[]u8)?;
    fn setTcaRootFlags(_: auto, val: &[]u8): !void;
    fn hasTcaRootCount(): bool;
    fn getTcaRootCount(): (&[]u8)?;
    fn setTcaRootCount(_: auto, val: &[]u8): !void;
    fn hasTcaRootTimeDelta(): bool;
    fn getTcaRootTimeDelta(): (&[]u8)?;
    fn setTcaRootTimeDelta(_: auto, val: &[]u8): !void;
    fn hasTcaRootExtWarnMsg(): bool;
    fn getTcaRootExtWarnMsg(): (&[]u8)?;
    fn setTcaRootExtWarnMsg(_: auto, val: &[]u8): !void;
    fn hasTcaMirredTm(): bool;
    fn getTcaMirredTm(): (&[]u8)?;
    fn setTcaMirredTm(_: auto, val: &[]u8): !void;
    fn hasTcaMirredParms(): bool;
    fn getTcaMirredParms(): (&[]u8)?;
    fn setTcaMirredParms(_: auto, val: &[]u8): !void;
    fn hasTcaNatParms(): bool;
    fn getTcaNatParms(): (&[]u8)?;
    fn setTcaNatParms(_: auto, val: &[]u8): !void;
    fn hasTcaNatTm(): bool;
    fn getTcaNatTm(): (&[]u8)?;
    fn setTcaNatTm(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyTm(): bool;
    fn getTcaTunnelKeyTm(): (&[]u8)?;
    fn setTcaTunnelKeyTm(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyParms(): bool;
    fn getTcaTunnelKeyParms(): (&[]u8)?;
    fn setTcaTunnelKeyParms(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncIpv4Src(): bool;
    fn getTcaTunnelKeyEncIpv4Src(): (&[]u8)?;
    fn setTcaTunnelKeyEncIpv4Src(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncIpv4Dst(): bool;
    fn getTcaTunnelKeyEncIpv4Dst(): (&[]u8)?;
    fn setTcaTunnelKeyEncIpv4Dst(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncIpv6Src(): bool;
    fn getTcaTunnelKeyEncIpv6Src(): (&[]u8)?;
    fn setTcaTunnelKeyEncIpv6Src(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncIpv6Dst(): bool;
    fn getTcaTunnelKeyEncIpv6Dst(): (&[]u8)?;
    fn setTcaTunnelKeyEncIpv6Dst(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncKeyId(): bool;
    fn getTcaTunnelKeyEncKeyId(): (&[]u8)?;
    fn setTcaTunnelKeyEncKeyId(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncDstPort(): bool;
    fn getTcaTunnelKeyEncDstPort(): (&[]u8)?;
    fn setTcaTunnelKeyEncDstPort(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyNoCsum(): bool;
    fn getTcaTunnelKeyNoCsum(): (&[]u8)?;
    fn setTcaTunnelKeyNoCsum(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncTos(): bool;
    fn getTcaTunnelKeyEncTos(): (&[]u8)?;
    fn setTcaTunnelKeyEncTos(_: auto, val: &[]u8): !void;
    fn hasTcaTunnelKeyEncTtl(): bool;
    fn getTcaTunnelKeyEncTtl(): (&[]u8)?;
    fn setTcaTunnelKeyEncTtl(_: auto, val: &[]u8): !void;
    fn hasTcaBpfClassid(): bool;
    fn getTcaBpfClassid(): (&[]u8)?;
    fn setTcaBpfClassid(_: auto, val: &[]u8): !void;
    fn hasTcaBpfFd(): bool;
    fn getTcaBpfFd(): (&[]u8)?;
    fn setTcaBpfFd(_: auto, val: &[]u8): !void;
    fn hasTcaBpfName(): bool;
    fn getTcaBpfName(): (&[]u8)?;
    fn setTcaBpfName(_: auto, val: &[]u8): !void;
    fn hasTcaBpfFlags(): bool;
    fn getTcaBpfFlags(): (&[]u8)?;
    fn setTcaBpfFlags(_: auto, val: &[]u8): !void;
    fn hasTcaBpfFlagsGen(): bool;
    fn getTcaBpfFlagsGen(): (&[]u8)?;
    fn setTcaBpfFlagsGen(_: auto, val: &[]u8): !void;
    fn hasTcaBpfTag(): bool;
    fn getTcaBpfTag(): (&[]u8)?;
    fn setTcaBpfTag(_: auto, val: &[]u8): !void;
    fn hasTcaBpfId(): bool;
    fn getTcaBpfId(): (&[]u8)?;
    fn setTcaBpfId(_: auto, val: &[]u8): !void;
    fn hasTcaU32Classid(): bool;
    fn getTcaU32Classid(): (&[]u8)?;
    fn setTcaU32Classid(_: auto, val: &[]u8): !void;
    fn hasTcaU32Hash(): bool;
    fn getTcaU32Hash(): (&[]u8)?;
    fn setTcaU32Hash(_: auto, val: &[]u8): !void;
    fn hasTcaU32Link(): bool;
    fn getTcaU32Link(): (&[]u8)?;
    fn setTcaU32Link(_: auto, val: &[]u8): !void;
    fn hasTcaU32Divisor(): bool;
    fn getTcaU32Divisor(): (&[]u8)?;
    fn setTcaU32Divisor(_: auto, val: &[]u8): !void;
}

export class TcStatsBasic {
    bytes: u64,
    packets: u32,
    fn parse(b: &[]u8): !TcStatsBasic;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcStatsQueue {
    qlen: u32,
    backlog: u32,
    drops: u32,
    requeues: u32,
    overlimits: u32,
    fn parse(b: &[]u8): !TcStatsQueue;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcStatsRateEst {
    bps: u32,
    pps: u32,
    fn parse(b: &[]u8): !TcStatsRateEst;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TcAttrCodecB {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TcAttrCodecB;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TcAttrCodecB;
    fn hasTcaU32Sel(): bool;
    fn getTcaU32Sel(): (&[]u8)?;
    fn setTcaU32Sel(_: auto, val: &[]u8): !void;
    fn hasTcaU32Police(): bool;
    fn getTcaU32Police(): (&[]u8)?;
    fn setTcaU32Police(_: auto, val: &[]u8): !void;
    fn hasTcaU32Act(): bool;
    fn getTcaU32Act(): (&[]u8)?;
    fn setTcaU32Act(_: auto, val: &[]u8): !void;
    fn hasTcaU32Indev(): bool;
    fn getTcaU32Indev(): (&[]u8)?;
    fn setTcaU32Indev(_: auto, val: &[]u8): !void;
    fn hasTcaU32Pcnt(): bool;
    fn getTcaU32Pcnt(): (&[]u8)?;
    fn setTcaU32Pcnt(_: auto, val: &[]u8): !void;
    fn hasTcaU32Mark(): bool;
    fn getTcaU32Mark(): (&[]u8)?;
    fn setTcaU32Mark(_: auto, val: &[]u8): !void;
    fn hasTcaU32Flags(): bool;
    fn getTcaU32Flags(): (&[]u8)?;
    fn setTcaU32Flags(_: auto, val: &[]u8): !void;
    fn hasTcaMatchallClassid(): bool;
    fn getTcaMatchallClassid(): (&[]u8)?;
    fn setTcaMatchallClassid(_: auto, val: &[]u8): !void;
    fn hasTcaMatchallAct(): bool;
    fn getTcaMatchallAct(): (&[]u8)?;
    fn setTcaMatchallAct(_: auto, val: &[]u8): !void;
    fn hasTcaMatchallFlags(): bool;
    fn getTcaMatchallFlags(): (&[]u8)?;
    fn setTcaMatchallFlags(_: auto, val: &[]u8): !void;
    fn hasTcaMatchallPcnt(): bool;
    fn getTcaMatchallPcnt(): (&[]u8)?;
    fn setTcaMatchallPcnt(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerClassid(): bool;
    fn getTcaFlowerClassid(): (&[]u8)?;
    fn setTcaFlowerClassid(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerIndev(): bool;
    fn getTcaFlowerIndev(): (&[]u8)?;
    fn setTcaFlowerIndev(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerAct(): bool;
    fn getTcaFlowerAct(): (&[]u8)?;
    fn setTcaFlowerAct(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEthDst(): bool;
    fn getTcaFlowerKeyEthDst(): (&[]u8)?;
    fn setTcaFlowerKeyEthDst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEthDstMask(): bool;
    fn getTcaFlowerKeyEthDstMask(): (&[]u8)?;
    fn setTcaFlowerKeyEthDstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEthSrc(): bool;
    fn getTcaFlowerKeyEthSrc(): (&[]u8)?;
    fn setTcaFlowerKeyEthSrc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEthSrcMask(): bool;
    fn getTcaFlowerKeyEthSrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyEthSrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEthType(): bool;
    fn getTcaFlowerKeyEthType(): (&[]u8)?;
    fn setTcaFlowerKeyEthType(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpProto(): bool;
    fn getTcaFlowerKeyIpProto(): (&[]u8)?;
    fn setTcaFlowerKeyIpProto(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv4Src(): bool;
    fn getTcaFlowerKeyIpv4Src(): (&[]u8)?;
    fn setTcaFlowerKeyIpv4Src(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv4SrcMask(): bool;
    fn getTcaFlowerKeyIpv4SrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpv4SrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv4Dst(): bool;
    fn getTcaFlowerKeyIpv4Dst(): (&[]u8)?;
    fn setTcaFlowerKeyIpv4Dst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv4DstMask(): bool;
    fn getTcaFlowerKeyIpv4DstMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpv4DstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv6Src(): bool;
    fn getTcaFlowerKeyIpv6Src(): (&[]u8)?;
    fn setTcaFlowerKeyIpv6Src(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv6SrcMask(): bool;
    fn getTcaFlowerKeyIpv6SrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpv6SrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv6Dst(): bool;
    fn getTcaFlowerKeyIpv6Dst(): (&[]u8)?;
    fn setTcaFlowerKeyIpv6Dst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpv6DstMask(): bool;
    fn getTcaFlowerKeyIpv6DstMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpv6DstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpSrc(): bool;
    fn getTcaFlowerKeyTcpSrc(): (&[]u8)?;
    fn setTcaFlowerKeyTcpSrc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpDst(): bool;
    fn getTcaFlowerKeyTcpDst(): (&[]u8)?;
    fn setTcaFlowerKeyTcpDst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyUdpSrc(): bool;
    fn getTcaFlowerKeyUdpSrc(): (&[]u8)?;
    fn setTcaFlowerKeyUdpSrc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyUdpDst(): bool;
    fn getTcaFlowerKeyUdpDst(): (&[]u8)?;
    fn setTcaFlowerKeyUdpDst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerFlags(): bool;
    fn getTcaFlowerFlags(): (&[]u8)?;
    fn setTcaFlowerFlags(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyVlanId(): bool;
    fn getTcaFlowerKeyVlanId(): (&[]u8)?;
    fn setTcaFlowerKeyVlanId(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyVlanPrio(): bool;
    fn getTcaFlowerKeyVlanPrio(): (&[]u8)?;
    fn setTcaFlowerKeyVlanPrio(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyVlanEthType(): bool;
    fn getTcaFlowerKeyVlanEthType(): (&[]u8)?;
    fn setTcaFlowerKeyVlanEthType(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncKeyId(): bool;
    fn getTcaFlowerKeyEncKeyId(): (&[]u8)?;
    fn setTcaFlowerKeyEncKeyId(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv4Src(): bool;
    fn getTcaFlowerKeyEncIpv4Src(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv4Src(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv4SrcMask(): bool;
    fn getTcaFlowerKeyEncIpv4SrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv4SrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv4Dst(): bool;
    fn getTcaFlowerKeyEncIpv4Dst(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv4Dst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv4DstMask(): bool;
    fn getTcaFlowerKeyEncIpv4DstMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv4DstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv6Src(): bool;
    fn getTcaFlowerKeyEncIpv6Src(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv6Src(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv6SrcMask(): bool;
    fn getTcaFlowerKeyEncIpv6SrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv6SrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv6Dst(): bool;
    fn getTcaFlowerKeyEncIpv6Dst(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv6Dst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpv6DstMask(): bool;
    fn getTcaFlowerKeyEncIpv6DstMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpv6DstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpSrcMask(): bool;
    fn getTcaFlowerKeyTcpSrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyTcpSrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpDstMask(): bool;
    fn getTcaFlowerKeyTcpDstMask(): (&[]u8)?;
    fn setTcaFlowerKeyTcpDstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyUdpSrcMask(): bool;
    fn getTcaFlowerKeyUdpSrcMask(): (&[]u8)?;
    fn setTcaFlowerKeyUdpSrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyUdpDstMask(): bool;
    fn getTcaFlowerKeyUdpDstMask(): (&[]u8)?;
    fn setTcaFlowerKeyUdpDstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeySctpSrcMask(): bool;
    fn getTcaFlowerKeySctpSrcMask(): (&[]u8)?;
    fn setTcaFlowerKeySctpSrcMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeySctpDstMask(): bool;
    fn getTcaFlowerKeySctpDstMask(): (&[]u8)?;
    fn setTcaFlowerKeySctpDstMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeySctpSrc(): bool;
    fn getTcaFlowerKeySctpSrc(): (&[]u8)?;
    fn setTcaFlowerKeySctpSrc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeySctpDst(): bool;
    fn getTcaFlowerKeySctpDst(): (&[]u8)?;
    fn setTcaFlowerKeySctpDst(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncUdpSrcPort(): bool;
    fn getTcaFlowerKeyEncUdpSrcPort(): (&[]u8)?;
    fn setTcaFlowerKeyEncUdpSrcPort(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncUdpSrcPortMask(): bool;
    fn getTcaFlowerKeyEncUdpSrcPortMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncUdpSrcPortMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncUdpDstPort(): bool;
    fn getTcaFlowerKeyEncUdpDstPort(): (&[]u8)?;
    fn setTcaFlowerKeyEncUdpDstPort(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncUdpDstPortMask(): bool;
    fn getTcaFlowerKeyEncUdpDstPortMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncUdpDstPortMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyFlags(): bool;
    fn getTcaFlowerKeyFlags(): (&[]u8)?;
    fn setTcaFlowerKeyFlags(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyFlagsMask(): bool;
    fn getTcaFlowerKeyFlagsMask(): (&[]u8)?;
    fn setTcaFlowerKeyFlagsMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv4Code(): bool;
    fn getTcaFlowerKeyIcmpv4Code(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv4Code(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv4CodeMask(): bool;
    fn getTcaFlowerKeyIcmpv4CodeMask(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv4CodeMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv4Type(): bool;
    fn getTcaFlowerKeyIcmpv4Type(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv4Type(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv4TypeMask(): bool;
    fn getTcaFlowerKeyIcmpv4TypeMask(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv4TypeMask(_: auto, val: &[]u8): !void;
}

export class TcStatsLegacy {
    bytes: u64,
    packets: u32,
    drops: u32,
    overlimits: u32,
    bps: u32,
    pps: u32,
    qlen: u32,
    backlog: u32,
    fn parse(b: &[]u8): !TcStatsLegacy;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcU32Key {
    mask: u32,
    val: u32,
    off: i32,
    offmask: i32,
    fn parse(b: &[]u8): !TcU32Key;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TcAttrCodecC {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): TcAttrCodecC;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !TcAttrCodecC;
    fn hasTcaFlowerKeyIcmpv6Code(): bool;
    fn getTcaFlowerKeyIcmpv6Code(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv6Code(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv6CodeMask(): bool;
    fn getTcaFlowerKeyIcmpv6CodeMask(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv6CodeMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv6Type(): bool;
    fn getTcaFlowerKeyIcmpv6Type(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv6Type(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIcmpv6TypeMask(): bool;
    fn getTcaFlowerKeyIcmpv6TypeMask(): (&[]u8)?;
    fn setTcaFlowerKeyIcmpv6TypeMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpSip(): bool;
    fn getTcaFlowerKeyArpSip(): (&[]u8)?;
    fn setTcaFlowerKeyArpSip(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpSipMask(): bool;
    fn getTcaFlowerKeyArpSipMask(): (&[]u8)?;
    fn setTcaFlowerKeyArpSipMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpTip(): bool;
    fn getTcaFlowerKeyArpTip(): (&[]u8)?;
    fn setTcaFlowerKeyArpTip(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpTipMask(): bool;
    fn getTcaFlowerKeyArpTipMask(): (&[]u8)?;
    fn setTcaFlowerKeyArpTipMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpOp(): bool;
    fn getTcaFlowerKeyArpOp(): (&[]u8)?;
    fn setTcaFlowerKeyArpOp(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpOpMask(): bool;
    fn getTcaFlowerKeyArpOpMask(): (&[]u8)?;
    fn setTcaFlowerKeyArpOpMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpSha(): bool;
    fn getTcaFlowerKeyArpSha(): (&[]u8)?;
    fn setTcaFlowerKeyArpSha(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpShaMask(): bool;
    fn getTcaFlowerKeyArpShaMask(): (&[]u8)?;
    fn setTcaFlowerKeyArpShaMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpTha(): bool;
    fn getTcaFlowerKeyArpTha(): (&[]u8)?;
    fn setTcaFlowerKeyArpTha(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyArpThaMask(): bool;
    fn getTcaFlowerKeyArpThaMask(): (&[]u8)?;
    fn setTcaFlowerKeyArpThaMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsTtl(): bool;
    fn getTcaFlowerKeyMplsTtl(): (&[]u8)?;
    fn setTcaFlowerKeyMplsTtl(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsBos(): bool;
    fn getTcaFlowerKeyMplsBos(): (&[]u8)?;
    fn setTcaFlowerKeyMplsBos(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsTc(): bool;
    fn getTcaFlowerKeyMplsTc(): (&[]u8)?;
    fn setTcaFlowerKeyMplsTc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsLabel(): bool;
    fn getTcaFlowerKeyMplsLabel(): (&[]u8)?;
    fn setTcaFlowerKeyMplsLabel(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpFlags(): bool;
    fn getTcaFlowerKeyTcpFlags(): (&[]u8)?;
    fn setTcaFlowerKeyTcpFlags(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyTcpFlagsMask(): bool;
    fn getTcaFlowerKeyTcpFlagsMask(): (&[]u8)?;
    fn setTcaFlowerKeyTcpFlagsMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpTos(): bool;
    fn getTcaFlowerKeyIpTos(): (&[]u8)?;
    fn setTcaFlowerKeyIpTos(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpTosMask(): bool;
    fn getTcaFlowerKeyIpTosMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpTosMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpTtl(): bool;
    fn getTcaFlowerKeyIpTtl(): (&[]u8)?;
    fn setTcaFlowerKeyIpTtl(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyIpTtlMask(): bool;
    fn getTcaFlowerKeyIpTtlMask(): (&[]u8)?;
    fn setTcaFlowerKeyIpTtlMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCvlanId(): bool;
    fn getTcaFlowerKeyCvlanId(): (&[]u8)?;
    fn setTcaFlowerKeyCvlanId(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCvlanPrio(): bool;
    fn getTcaFlowerKeyCvlanPrio(): (&[]u8)?;
    fn setTcaFlowerKeyCvlanPrio(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCvlanEthType(): bool;
    fn getTcaFlowerKeyCvlanEthType(): (&[]u8)?;
    fn setTcaFlowerKeyCvlanEthType(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpTos(): bool;
    fn getTcaFlowerKeyEncIpTos(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpTos(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpTosMask(): bool;
    fn getTcaFlowerKeyEncIpTosMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpTosMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpTtl(): bool;
    fn getTcaFlowerKeyEncIpTtl(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpTtl(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyEncIpTtlMask(): bool;
    fn getTcaFlowerKeyEncIpTtlMask(): (&[]u8)?;
    fn setTcaFlowerKeyEncIpTtlMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerInHwCount(): bool;
    fn getTcaFlowerInHwCount(): (&[]u8)?;
    fn setTcaFlowerInHwCount(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyPortSrcMin(): bool;
    fn getTcaFlowerKeyPortSrcMin(): (&[]u8)?;
    fn setTcaFlowerKeyPortSrcMin(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyPortSrcMax(): bool;
    fn getTcaFlowerKeyPortSrcMax(): (&[]u8)?;
    fn setTcaFlowerKeyPortSrcMax(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyPortDstMin(): bool;
    fn getTcaFlowerKeyPortDstMin(): (&[]u8)?;
    fn setTcaFlowerKeyPortDstMin(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyPortDstMax(): bool;
    fn getTcaFlowerKeyPortDstMax(): (&[]u8)?;
    fn setTcaFlowerKeyPortDstMax(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtState(): bool;
    fn getTcaFlowerKeyCtState(): (&[]u8)?;
    fn setTcaFlowerKeyCtState(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtStateMask(): bool;
    fn getTcaFlowerKeyCtStateMask(): (&[]u8)?;
    fn setTcaFlowerKeyCtStateMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtZone(): bool;
    fn getTcaFlowerKeyCtZone(): (&[]u8)?;
    fn setTcaFlowerKeyCtZone(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtZoneMask(): bool;
    fn getTcaFlowerKeyCtZoneMask(): (&[]u8)?;
    fn setTcaFlowerKeyCtZoneMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtMark(): bool;
    fn getTcaFlowerKeyCtMark(): (&[]u8)?;
    fn setTcaFlowerKeyCtMark(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtMarkMask(): bool;
    fn getTcaFlowerKeyCtMarkMask(): (&[]u8)?;
    fn setTcaFlowerKeyCtMarkMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtLabels(): bool;
    fn getTcaFlowerKeyCtLabels(): (&[]u8)?;
    fn setTcaFlowerKeyCtLabels(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyCtLabelsMask(): bool;
    fn getTcaFlowerKeyCtLabelsMask(): (&[]u8)?;
    fn setTcaFlowerKeyCtLabelsMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOpts(): bool;
    fn getTcaFlowerKeyMplsOpts(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOpts(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyHash(): bool;
    fn getTcaFlowerKeyHash(): (&[]u8)?;
    fn setTcaFlowerKeyHash(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyHashMask(): bool;
    fn getTcaFlowerKeyHashMask(): (&[]u8)?;
    fn setTcaFlowerKeyHashMask(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLse(): bool;
    fn getTcaFlowerKeyMplsOptLse(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLse(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLseDepth(): bool;
    fn getTcaFlowerKeyMplsOptLseDepth(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLseDepth(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLseTtl(): bool;
    fn getTcaFlowerKeyMplsOptLseTtl(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLseTtl(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLseBos(): bool;
    fn getTcaFlowerKeyMplsOptLseBos(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLseBos(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLseTc(): bool;
    fn getTcaFlowerKeyMplsOptLseTc(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLseTc(_: auto, val: &[]u8): !void;
    fn hasTcaFlowerKeyMplsOptLseLabel(): bool;
    fn getTcaFlowerKeyMplsOptLseLabel(): (&[]u8)?;
    fn setTcaFlowerKeyMplsOptLseLabel(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelTarget(): bool;
    fn getTcaFqCodelTarget(): (&[]u8)?;
    fn setTcaFqCodelTarget(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelLimit(): bool;
    fn getTcaFqCodelLimit(): (&[]u8)?;
    fn setTcaFqCodelLimit(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelInterval(): bool;
    fn getTcaFqCodelInterval(): (&[]u8)?;
    fn setTcaFqCodelInterval(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelEcn(): bool;
    fn getTcaFqCodelEcn(): (&[]u8)?;
    fn setTcaFqCodelEcn(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelFlows(): bool;
    fn getTcaFqCodelFlows(): (&[]u8)?;
    fn setTcaFqCodelFlows(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelQuantum(): bool;
    fn getTcaFqCodelQuantum(): (&[]u8)?;
    fn setTcaFqCodelQuantum(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelCeThreshold(): bool;
    fn getTcaFqCodelCeThreshold(): (&[]u8)?;
    fn setTcaFqCodelCeThreshold(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelDropBatchSize(): bool;
    fn getTcaFqCodelDropBatchSize(): (&[]u8)?;
    fn setTcaFqCodelDropBatchSize(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelMemoryLimit(): bool;
    fn getTcaFqCodelMemoryLimit(): (&[]u8)?;
    fn setTcaFqCodelMemoryLimit(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelCeThresholdSelector(): bool;
    fn getTcaFqCodelCeThresholdSelector(): (&[]u8)?;
    fn setTcaFqCodelCeThresholdSelector(_: auto, val: &[]u8): !void;
    fn hasTcaFqCodelCeThresholdMask(): bool;
    fn getTcaFqCodelCeThresholdMask(): (&[]u8)?;
    fn setTcaFqCodelCeThresholdMask(_: auto, val: &[]u8): !void;
    fn hasTcaStatsBasic(): bool;
    fn getTcaStatsBasic(): (&[]u8)?;
    fn setTcaStatsBasic(_: auto, val: &[]u8): !void;
    fn hasTcaStatsQueue(): bool;
    fn getTcaStatsQueue(): (&[]u8)?;
    fn setTcaStatsQueue(_: auto, val: &[]u8): !void;
    fn hasTcaStatsApp(): bool;
    fn getTcaStatsApp(): (&[]u8)?;
    fn setTcaStatsApp(_: auto, val: &[]u8): !void;
    fn hasTcaStatsBasicHw(): bool;
    fn getTcaStatsBasicHw(): (&[]u8)?;
    fn setTcaStatsBasicHw(_: auto, val: &[]u8): !void;
}

export class TcActionGeneric {
    index: u32,
    capab: u32,
    action: i32,
    refcnt: i32,
    bindcnt: i32,
    fn parse(b: &[]u8): !TcActionGeneric;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class TcRateSpec {
    cell_log: u8,
    linklayer: u8,
    overhead: u16,
    cell_align: u16,
    mpu: u16,
    rate: u32,
    fn parse(b: &[]u8): !TcRateSpec;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcFqCodelQdStats {
    maxpacket: u32,
    drop_overlimit: u32,
    ecn_mark: u32,
    new_flow_count: u32,
    new_flows_len: u32,
    old_flows_len: u32,
    ce_mark: u32,
    memory_usage: u32,
    drop_overmemory: u32,
    fn parse(b: &[]u8): !TcFqCodelQdStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcFqCodelClStats {
    deficit: i32,
    ldelay: u32,
    count: u32,
    lastcount: u32,
    dropping: u32,
    drop_next: i32,
    fn parse(b: &[]u8): !TcFqCodelClStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcHtbGlob {
    version: u32,
    rate2quantum: u32,
    defcls: u32,
    debug: u32,
    direct_pkts: u32,
    fn parse(b: &[]u8): !TcHtbGlob;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcHtbXstats {
    lends: u32,
    borrows: u32,
    giants: u32,
    tokens: i32,
    ctokens: i32,
    fn parse(b: &[]u8): !TcHtbXstats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcTbfQopt {
    rate_cell_log: u8,
    rate_linklayer: u8,
    rate_overhead: u16,
    rate_cell_align: u16,
    rate_mpu: u16,
    rate_bps: u32,
    peak_cell_log: u8,
    peak_linklayer: u8,
    peak_overhead: u16,
    peak_cell_align: u16,
    peak_mpu: u16,
    peak_bps: u32,
    limit: u32,
    buffer: u32,
    mtu: u32,
    fn parse(b: &[]u8): !TcTbfQopt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNetemQopt {
    latency: u32,
    limit: u32,
    loss: u32,
    gap: u32,
    duplicate: u32,
    jitter: u32,
    fn parse(b: &[]u8): !TcNetemQopt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNetemCorr {
    delay_corr: u32,
    loss_corr: u32,
    dup_corr: u32,
    fn parse(b: &[]u8): !TcNetemCorr;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNetemReorder {
    probability: u32,
    correlation: u32,
    fn parse(b: &[]u8): !TcNetemReorder;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNetemCorrupt {
    probability: u32,
    correlation: u32,
    fn parse(b: &[]u8): !TcNetemCorrupt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNetemRate {
    rate: u32,
    packet_overhead: i32,
    cell_size: u32,
    cell_overhead: i32,
    fn parse(b: &[]u8): !TcNetemRate;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcMirredOpt {
    index: u32,
    capab: u32,
    action: i32,
    refcnt: i32,
    bindcnt: i32,
    eaction: i32,
    ifindex: u32,
    fn parse(b: &[]u8): !TcMirredOpt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcNatOpt {
    index: u32,
    capab: u32,
    action: i32,
    refcnt: i32,
    bindcnt: i32,
    old_addr: u32,
    new_addr: u32,
    mask: u32,
    flags: u32,
    fn parse(b: &[]u8): !TcNatOpt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcTunnelKeyOpt {
    index: u32,
    capab: u32,
    action: i32,
    refcnt: i32,
    bindcnt: i32,
    t_action: i32,
    fn parse(b: &[]u8): !TcTunnelKeyOpt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcPeditKey {
    mask: u32,
    val: u32,
    off: u32,
    at: u32,
    offmask: u32,
    shift: u32,
    fn parse(b: &[]u8): !TcPeditKey;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcU32SelHeader {
    flags: u8,
    offshift: u8,
    nkeys: u8,
    offmask_hi: u8,
    off: u16,
    offoff: u16,
    hoff: u16,
    hmask_lo: u16,
    hmask_hi: u16,
    fn parse(b: &[]u8): !TcU32SelHeader;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcSfqQopt {
    quantum: u32,
    perturb_period: i32,
    limit: u32,
    divisor: u32,
    flows: u32,
    fn parse(b: &[]u8): !TcSfqQopt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcRedQopt {
    limit: u32,
    qth_min: u32,
    qth_max: u32,
    wlog: u8,
    plog: u8,
    scell_log: u8,
    flags: u8,
    fn parse(b: &[]u8): !TcRedQopt;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcCodelXstats {
    maxpacket: u32,
    count: u32,
    lastcount: u32,
    ldelay: u32,
    drop_next: i32,
    drop_overlimit: u32,
    ecn_mark: u32,
    dropping: u32,
    ce_mark: u32,
    fn parse(b: &[]u8): !TcCodelXstats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class TcCakeTinStats {
    threshold_rate: u32,
    target_us: u32,
    interval_us: u32,
    peak_delay_us: u32,
    avg_delay_us: u32,
    base_delay_us: u32,
    sent_packets: u32,
    sent_bytes: u64,
    way_indirect_hits: u32,
    way_misses: u32,
    way_collisions: u32,
    drops: u32,
    ecn_marks: u32,
    fn parse(b: &[]u8): !TcCakeTinStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

import { RawRouteNla, RouteDecodeErr, RouteWireBuf, findRawNla, freeRawNlas, parseRawNlas, readCStringSafe, readI32LeSafe, readU16LeSafe, readU32LeSafe, readU64LeSafe } from "./common.cp";
export class RuleAttrCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): RuleAttrCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !RuleAttrCodec;
    fn hasFraDst(): bool;
    fn getFraDst(): (&[]u8)?;
    fn setFraDst(_: auto, val: &[]u8): !void;
    fn hasFraSrc(): bool;
    fn getFraSrc(): (&[]u8)?;
    fn setFraSrc(_: auto, val: &[]u8): !void;
    fn hasFraIifname(): bool;
    fn getFraIifname(): (&[]u8)?;
    fn setFraIifname(_: auto, val: &[]u8): !void;
    fn hasFraGoto(): bool;
    fn getFraGoto(): (&[]u8)?;
    fn setFraGoto(_: auto, val: &[]u8): !void;
    fn hasFraPriority(): bool;
    fn getFraPriority(): (&[]u8)?;
    fn setFraPriority(_: auto, val: &[]u8): !void;
    fn hasFraFwmark(): bool;
    fn getFraFwmark(): (&[]u8)?;
    fn setFraFwmark(_: auto, val: &[]u8): !void;
    fn hasFraFlow(): bool;
    fn getFraFlow(): (&[]u8)?;
    fn setFraFlow(_: auto, val: &[]u8): !void;
    fn hasFraTunId(): bool;
    fn getFraTunId(): (&[]u8)?;
    fn setFraTunId(_: auto, val: &[]u8): !void;
    fn hasFraSuppressIfgroup(): bool;
    fn getFraSuppressIfgroup(): (&[]u8)?;
    fn setFraSuppressIfgroup(_: auto, val: &[]u8): !void;
    fn hasFraSuppressPrefixlen(): bool;
    fn getFraSuppressPrefixlen(): (&[]u8)?;
    fn setFraSuppressPrefixlen(_: auto, val: &[]u8): !void;
    fn hasFraTable(): bool;
    fn getFraTable(): (&[]u8)?;
    fn setFraTable(_: auto, val: &[]u8): !void;
    fn hasFraFwmask(): bool;
    fn getFraFwmask(): (&[]u8)?;
    fn setFraFwmask(_: auto, val: &[]u8): !void;
    fn hasFraOifname(): bool;
    fn getFraOifname(): (&[]u8)?;
    fn setFraOifname(_: auto, val: &[]u8): !void;
    fn hasFraL3mdev(): bool;
    fn getFraL3mdev(): (&[]u8)?;
    fn setFraL3mdev(_: auto, val: &[]u8): !void;
    fn hasFraUidRange(): bool;
    fn getFraUidRange(): (&[]u8)?;
    fn setFraUidRange(_: auto, val: &[]u8): !void;
    fn hasFraProtocol(): bool;
    fn getFraProtocol(): (&[]u8)?;
    fn setFraProtocol(_: auto, val: &[]u8): !void;
    fn hasFraIpProto(): bool;
    fn getFraIpProto(): (&[]u8)?;
    fn setFraIpProto(_: auto, val: &[]u8): !void;
    fn hasFraSportRange(): bool;
    fn getFraSportRange(): (&[]u8)?;
    fn setFraSportRange(_: auto, val: &[]u8): !void;
    fn hasFraDportRange(): bool;
    fn getFraDportRange(): (&[]u8)?;
    fn setFraDportRange(_: auto, val: &[]u8): !void;
}

export class RulePortRange {
    start: u16,
    end: u16,
    fn parse(b: &[]u8): !RulePortRange;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class RuleUidRange {
    start: u32,
    end: u32,
    fn parse(b: &[]u8): !RuleUidRange;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class NeighbourAttrCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): NeighbourAttrCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !NeighbourAttrCodec;
    fn hasNdaDst(): bool;
    fn getNdaDst(): (&[]u8)?;
    fn setNdaDst(_: auto, val: &[]u8): !void;
    fn hasNdaLladdr(): bool;
    fn getNdaLladdr(): (&[]u8)?;
    fn setNdaLladdr(_: auto, val: &[]u8): !void;
    fn hasNdaCacheinfo(): bool;
    fn getNdaCacheinfo(): (&[]u8)?;
    fn setNdaCacheinfo(_: auto, val: &[]u8): !void;
    fn hasNdaProbes(): bool;
    fn getNdaProbes(): (&[]u8)?;
    fn setNdaProbes(_: auto, val: &[]u8): !void;
    fn hasNdaVlan(): bool;
    fn getNdaVlan(): (&[]u8)?;
    fn setNdaVlan(_: auto, val: &[]u8): !void;
    fn hasNdaPort(): bool;
    fn getNdaPort(): (&[]u8)?;
    fn setNdaPort(_: auto, val: &[]u8): !void;
    fn hasNdaVni(): bool;
    fn getNdaVni(): (&[]u8)?;
    fn setNdaVni(_: auto, val: &[]u8): !void;
    fn hasNdaIfindex(): bool;
    fn getNdaIfindex(): (&[]u8)?;
    fn setNdaIfindex(_: auto, val: &[]u8): !void;
    fn hasNdaController(): bool;
    fn getNdaController(): (&[]u8)?;
    fn setNdaController(_: auto, val: &[]u8): !void;
    fn hasNdaLinkNetnsid(): bool;
    fn getNdaLinkNetnsid(): (&[]u8)?;
    fn setNdaLinkNetnsid(_: auto, val: &[]u8): !void;
    fn hasNdaSrcVni(): bool;
    fn getNdaSrcVni(): (&[]u8)?;
    fn setNdaSrcVni(_: auto, val: &[]u8): !void;
    fn hasNdaProtocol(): bool;
    fn getNdaProtocol(): (&[]u8)?;
    fn setNdaProtocol(_: auto, val: &[]u8): !void;
    fn hasNdaFlagsExt(): bool;
    fn getNdaFlagsExt(): (&[]u8)?;
    fn setNdaFlagsExt(_: auto, val: &[]u8): !void;
    fn hasNudIncomplete(): bool;
    fn getNudIncomplete(): (&[]u8)?;
    fn setNudIncomplete(_: auto, val: &[]u8): !void;
    fn hasNudReachable(): bool;
    fn getNudReachable(): (&[]u8)?;
    fn setNudReachable(_: auto, val: &[]u8): !void;
    fn hasNudStale(): bool;
    fn getNudStale(): (&[]u8)?;
    fn setNudStale(_: auto, val: &[]u8): !void;
    fn hasNudDelay(): bool;
    fn getNudDelay(): (&[]u8)?;
    fn setNudDelay(_: auto, val: &[]u8): !void;
    fn hasNudProbe(): bool;
    fn getNudProbe(): (&[]u8)?;
    fn setNudProbe(_: auto, val: &[]u8): !void;
    fn hasNudFailed(): bool;
    fn getNudFailed(): (&[]u8)?;
    fn setNudFailed(_: auto, val: &[]u8): !void;
    fn hasNudNoarp(): bool;
    fn getNudNoarp(): (&[]u8)?;
    fn setNudNoarp(_: auto, val: &[]u8): !void;
    fn hasNudPermanent(): bool;
    fn getNudPermanent(): (&[]u8)?;
    fn setNudPermanent(_: auto, val: &[]u8): !void;
    fn hasNudNone(): bool;
    fn getNudNone(): (&[]u8)?;
    fn setNudNone(_: auto, val: &[]u8): !void;
}

export class NeighbourCacheInfo {
    confirmed: u32,
    used: u32,
    updated: u32,
    refcnt: u32,
    fn parse(b: &[]u8): !NeighbourCacheInfo;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class NeighbourTableAttrCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): NeighbourTableAttrCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !NeighbourTableAttrCodec;
    fn hasNdtaName(): bool;
    fn getNdtaName(): (&[]u8)?;
    fn setNdtaName(_: auto, val: &[]u8): !void;
    fn hasNdtaThresh1(): bool;
    fn getNdtaThresh1(): (&[]u8)?;
    fn setNdtaThresh1(_: auto, val: &[]u8): !void;
    fn hasNdtaThresh2(): bool;
    fn getNdtaThresh2(): (&[]u8)?;
    fn setNdtaThresh2(_: auto, val: &[]u8): !void;
    fn hasNdtaThresh3(): bool;
    fn getNdtaThresh3(): (&[]u8)?;
    fn setNdtaThresh3(_: auto, val: &[]u8): !void;
    fn hasNdtaConfig(): bool;
    fn getNdtaConfig(): (&[]u8)?;
    fn setNdtaConfig(_: auto, val: &[]u8): !void;
    fn hasNdtaParms(): bool;
    fn getNdtaParms(): (&[]u8)?;
    fn setNdtaParms(_: auto, val: &[]u8): !void;
    fn hasNdtaStats(): bool;
    fn getNdtaStats(): (&[]u8)?;
    fn setNdtaStats(_: auto, val: &[]u8): !void;
    fn hasNdtaGcInterval(): bool;
    fn getNdtaGcInterval(): (&[]u8)?;
    fn setNdtaGcInterval(_: auto, val: &[]u8): !void;
    fn hasNdtpaIfindex(): bool;
    fn getNdtpaIfindex(): (&[]u8)?;
    fn setNdtpaIfindex(_: auto, val: &[]u8): !void;
    fn hasNdtpaRefcnt(): bool;
    fn getNdtpaRefcnt(): (&[]u8)?;
    fn setNdtpaRefcnt(_: auto, val: &[]u8): !void;
    fn hasNdtpaReachableTime(): bool;
    fn getNdtpaReachableTime(): (&[]u8)?;
    fn setNdtpaReachableTime(_: auto, val: &[]u8): !void;
    fn hasNdtpaBaseReachableTime(): bool;
    fn getNdtpaBaseReachableTime(): (&[]u8)?;
    fn setNdtpaBaseReachableTime(_: auto, val: &[]u8): !void;
    fn hasNdtpaRetransTime(): bool;
    fn getNdtpaRetransTime(): (&[]u8)?;
    fn setNdtpaRetransTime(_: auto, val: &[]u8): !void;
    fn hasNdtpaGcStaletime(): bool;
    fn getNdtpaGcStaletime(): (&[]u8)?;
    fn setNdtpaGcStaletime(_: auto, val: &[]u8): !void;
    fn hasNdtpaDelayProbeTime(): bool;
    fn getNdtpaDelayProbeTime(): (&[]u8)?;
    fn setNdtpaDelayProbeTime(_: auto, val: &[]u8): !void;
    fn hasNdtpaQueueLen(): bool;
    fn getNdtpaQueueLen(): (&[]u8)?;
    fn setNdtpaQueueLen(_: auto, val: &[]u8): !void;
    fn hasNdtpaAppProbes(): bool;
    fn getNdtpaAppProbes(): (&[]u8)?;
    fn setNdtpaAppProbes(_: auto, val: &[]u8): !void;
    fn hasNdtpaUcastProbes(): bool;
    fn getNdtpaUcastProbes(): (&[]u8)?;
    fn setNdtpaUcastProbes(_: auto, val: &[]u8): !void;
    fn hasNdtpaMcastProbes(): bool;
    fn getNdtpaMcastProbes(): (&[]u8)?;
    fn setNdtpaMcastProbes(_: auto, val: &[]u8): !void;
    fn hasNdtpaAnycastDelay(): bool;
    fn getNdtpaAnycastDelay(): (&[]u8)?;
    fn setNdtpaAnycastDelay(_: auto, val: &[]u8): !void;
    fn hasNdtpaProxyDelay(): bool;
    fn getNdtpaProxyDelay(): (&[]u8)?;
    fn setNdtpaProxyDelay(_: auto, val: &[]u8): !void;
    fn hasNdtpaProxyQlen(): bool;
    fn getNdtpaProxyQlen(): (&[]u8)?;
    fn setNdtpaProxyQlen(_: auto, val: &[]u8): !void;
    fn hasNdtpaLocktime(): bool;
    fn getNdtpaLocktime(): (&[]u8)?;
    fn setNdtpaLocktime(_: auto, val: &[]u8): !void;
    fn hasNdtpaQueueLenbytes(): bool;
    fn getNdtpaQueueLenbytes(): (&[]u8)?;
    fn setNdtpaQueueLenbytes(_: auto, val: &[]u8): !void;
    fn hasNdtpaMcastReprobes(): bool;
    fn getNdtpaMcastReprobes(): (&[]u8)?;
    fn setNdtpaMcastReprobes(_: auto, val: &[]u8): !void;
    fn hasNdtpaIntervalProbeTimeMs(): bool;
    fn getNdtpaIntervalProbeTimeMs(): (&[]u8)?;
    fn setNdtpaIntervalProbeTimeMs(_: auto, val: &[]u8): !void;
}

export class NeighbourTableStats {
    allocs: u64,
    destroys: u64,
    hash_grows: u64,
    res_failed: u64,
    lookups: u64,
    hits: u64,
    rcv_probes_mcast: u64,
    rcv_probes_ucast: u64,
    periodic_gc_runs: u64,
    forced_gc_runs: u64,
    table_fulls: u64,
    fn parse(b: &[]u8): !NeighbourTableStats;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
}

export class StatsAttrCodec {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(RawRouteNla),
    fn init(allocator: std.mem.Allocator): StatsAttrCodec;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(kind: u16): RawRouteNla?;
    fn has(kind: u16): bool;
    fn setRaw(_: auto, kind: u16, value: &[]u8): !void;
    fn setU8(_: auto, kind: u16, val: u8): !void;
    fn setU16(_: auto, kind: u16, val: u16): !void;
    fn setU32(_: auto, kind: u16, val: u32): !void;
    fn setU64(_: auto, kind: u16, val: u64): !void;
    fn setString(_: auto, kind: u16, text: &[]u8): !void;
    fn getU8(kind: u16): u8?;
    fn getU16(kind: u16): u16?;
    fn getU32(kind: u16): u32?;
    fn getU64(kind: u16): u64?;
    fn getString(kind: u16): (&[]u8)?;
    fn emit(buf: &mut RouteWireBuf): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, payload: &[]u8): !StatsAttrCodec;
    fn hasAfMpls(): bool;
    fn getAfMpls(): (&[]u8)?;
    fn setAfMpls(_: auto, val: &[]u8): !void;
    fn hasMplsStatsLink(): bool;
    fn getMplsStatsLink(): (&[]u8)?;
    fn setMplsStatsLink(_: auto, val: &[]u8): !void;
    fn hasIflaStatsLink64(): bool;
    fn getIflaStatsLink64(): (&[]u8)?;
    fn setIflaStatsLink64(_: auto, val: &[]u8): !void;
    fn hasIflaStatsLinkXstats(): bool;
    fn getIflaStatsLinkXstats(): (&[]u8)?;
    fn setIflaStatsLinkXstats(_: auto, val: &[]u8): !void;
    fn hasIflaStatsLinkXstatsSlave(): bool;
    fn getIflaStatsLinkXstatsSlave(): (&[]u8)?;
    fn setIflaStatsLinkXstatsSlave(_: auto, val: &[]u8): !void;
    fn hasIflaStatsLinkOffloadXstats(): bool;
    fn getIflaStatsLinkOffloadXstats(): (&[]u8)?;
    fn setIflaStatsLinkOffloadXstats(_: auto, val: &[]u8): !void;
    fn hasIflaStatsAfSpec(): bool;
    fn getIflaStatsAfSpec(): (&[]u8)?;
    fn setIflaStatsAfSpec(_: auto, val: &[]u8): !void;
    fn hasBondXstats3ad(): bool;
    fn getBondXstats3ad(): (&[]u8)?;
    fn setBondXstats3ad(_: auto, val: &[]u8): !void;
    fn hasBond3adStatLacpduRx(): bool;
    fn getBond3adStatLacpduRx(): (&[]u8)?;
    fn setBond3adStatLacpduRx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatLacpduTx(): bool;
    fn getBond3adStatLacpduTx(): (&[]u8)?;
    fn setBond3adStatLacpduTx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatLacpduUnknownRx(): bool;
    fn getBond3adStatLacpduUnknownRx(): (&[]u8)?;
    fn setBond3adStatLacpduUnknownRx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatLacpduIllegalRx(): bool;
    fn getBond3adStatLacpduIllegalRx(): (&[]u8)?;
    fn setBond3adStatLacpduIllegalRx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatMarkerRx(): bool;
    fn getBond3adStatMarkerRx(): (&[]u8)?;
    fn setBond3adStatMarkerRx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatMarkerTx(): bool;
    fn getBond3adStatMarkerTx(): (&[]u8)?;
    fn setBond3adStatMarkerTx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatMarkerRespRx(): bool;
    fn getBond3adStatMarkerRespRx(): (&[]u8)?;
    fn setBond3adStatMarkerRespRx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatMarkerRespTx(): bool;
    fn getBond3adStatMarkerRespTx(): (&[]u8)?;
    fn setBond3adStatMarkerRespTx(_: auto, val: &[]u8): !void;
    fn hasBond3adStatMarkerUnknownRx(): bool;
    fn getBond3adStatMarkerUnknownRx(): (&[]u8)?;
    fn setBond3adStatMarkerUnknownRx(_: auto, val: &[]u8): !void;
    fn hasBridgeXstatsVlan(): bool;
    fn getBridgeXstatsVlan(): (&[]u8)?;
    fn setBridgeXstatsVlan(_: auto, val: &[]u8): !void;
    fn hasBridgeXstatsMcast(): bool;
    fn getBridgeXstatsMcast(): (&[]u8)?;
    fn setBridgeXstatsMcast(_: auto, val: &[]u8): !void;
    fn hasBridgeXstatsStp(): bool;
    fn getBridgeXstatsStp(): (&[]u8)?;
    fn setBridgeXstatsStp(_: auto, val: &[]u8): !void;
    fn hasIflaOffloadXstatsCpuHit(): bool;
    fn getIflaOffloadXstatsCpuHit(): (&[]u8)?;
    fn setIflaOffloadXstatsCpuHit(_: auto, val: &[]u8): !void;
    fn hasIflaOffloadXstatsHwSInfo(): bool;
    fn getIflaOffloadXstatsHwSInfo(): (&[]u8)?;
    fn setIflaOffloadXstatsHwSInfo(_: auto, val: &[]u8): !void;
    fn hasIflaOffloadXstatsL3Stats(): bool;
    fn getIflaOffloadXstatsL3Stats(): (&[]u8)?;
    fn setIflaOffloadXstatsL3Stats(_: auto, val: &[]u8): !void;
    fn hasIflaOffloadXstatsHwSInfoRequest(): bool;
    fn getIflaOffloadXstatsHwSInfoRequest(): (&[]u8)?;
    fn setIflaOffloadXstatsHwSInfoRequest(_: auto, val: &[]u8): !void;
    fn hasIflaOffloadXstatsHwSInfoUsed(): bool;
    fn getIflaOffloadXstatsHwSInfoUsed(): (&[]u8)?;
    fn setIflaOffloadXstatsHwSInfoUsed(_: auto, val: &[]u8): !void;
    fn hasLinkXstatsTypeBridge(): bool;
    fn getLinkXstatsTypeBridge(): (&[]u8)?;
    fn setLinkXstatsTypeBridge(_: auto, val: &[]u8): !void;
    fn hasLinkXstatsTypeBond(): bool;
    fn getLinkXstatsTypeBond(): (&[]u8)?;
    fn setLinkXstatsTypeBond(_: auto, val: &[]u8): !void;
}

import { AddressFamily, RTM_DELADDR, RTM_DELLINK, RTM_DELNEIGH, RTM_DELROUTE, RTM_GETADDR, RTM_GETLINK, RTM_GETNEIGH, RTM_GETROUTE, RTM_NEWADDR, RTM_NEWLINK, RTM_NEWNEIGH, RTM_NEWROUTE, RTM_SETLINK, RouteDecodeErr, RouteIpAddr, findRawNla, readCStringSafe, readU32LeSafe } from "./common.cp";
import { AddressMessage } from "./address.cp";
import { LinkMessage, RouteMessage, RouteNetlinkMessage, TcMessage } from "./message.cp";
import { LinkFlags, LinkLayerType } from "./link_flags_and_layers.cp";
import { RouteProtocolKind, RouteScopeKind, RouteTypeKind } from "./route_and_tc_enums.cp";
export fn rtmMessageTypeName(msg_type: u16): &[]u8;
export class Ipv4RouteEntry {
    dst_ip: [4]u8,
    prefix_len: u8,
    gateway: [4]u8,
    has_gateway: bool,
    oif: u32,
    metric: u32,
    table: u32,
    protocol: RouteProtocolKind,
    scope: RouteScopeKind,
    kind: RouteTypeKind,
    fn dstU32(): u32;
    fn maskU32(): u32;
    fn matchesIp(ip: [4]u8): bool;
    fn isDefault(): bool;
    fn fromRouteMessage(msg: &RouteMessage): !Ipv4RouteEntry;
}

export class Ipv4RoutingTable {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(Ipv4RouteEntry),
    fn init(allocator: std.mem.Allocator): Ipv4RoutingTable;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn addRoute(_: auto, entry: Ipv4RouteEntry): !void;
    fn ingestMessage(_: auto, msg: &RouteMessage): !void;
    fn lookup(dst_ip: [4]u8, table_id: u32): Ipv4RouteEntry?;
    fn removeByOif(_: auto, oif: u32): usize;
    fn clear(_: auto);
}

export class LinkSummary {
    allocator: std.mem.Allocator,
    index: u32,
    name: []u8,
    mtu: u32,
    flags: LinkFlags,
    layer_type: LinkLayerType,
    mac: [6]u8,
    has_mac: bool,
    fn deinit(_: auto);
    fn fromLinkMessage(allocator: std.mem.Allocator, msg: &LinkMessage): !LinkSummary;
    fn isUp(): bool;
    fn isLoopback(): bool;
}

export fn formatRouteMessageSummaryAlloc(allocator: std.mem.Allocator, msg: &RouteNetlinkMessage): ![]u8;
export fn routeMessageAttrCount(msg: &RouteNetlinkMessage): usize;
export fn isLinkMessage(msg: &RouteNetlinkMessage): bool;
export fn isAddressMessage(msg: &RouteNetlinkMessage): bool;
export fn isRouteMessage(msg: &RouteNetlinkMessage): bool;
export fn isTcMessage(msg: &RouteNetlinkMessage): bool;
export fn formatIpv4Alloc(allocator: std.mem.Allocator, ip: [4]u8): ![]u8;
export fn formatRouteIpAlloc(allocator: std.mem.Allocator, ip: RouteIpAddr): ![]u8;
export fn parseIpv4Bytes(text: &[]u8): ![4]u8;
export class Ipv4Cidr {
    ip: [4]u8,
    prefix_len: u8,
}

export fn parseIpv4Cidr(text: &[]u8): !Ipv4Cidr;
export fn makeStaticIpv4Route(cidr: &[]u8, gateway: (&[]u8)?, oif: u32, metric: u32): !Ipv4RouteEntry;
export fn isIpv4Loopback(ip: [4]u8): bool;
export fn isIpv4Private(ip: [4]u8): bool;
export fn isIpv4LinkLocal(ip: [4]u8): bool;
export fn isIpv4Multicast(ip: [4]u8): bool;
export fn isMacBroadcast(mac: [6]u8): bool;
export fn isMacMulticast(mac: [6]u8): bool;
export fn isMacLocallyAdministered(mac: [6]u8): bool;
export fn isMacZero(mac: [6]u8): bool;
export fn ipv4MaskToPrefixLen(mask: [4]u8): u8?;
export fn prefixLenToIpv4Mask(prefix_len: u8): ![4]u8;
