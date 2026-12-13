// Type definitions for CP

export class Ipv4Addr {
    octets_val: [4]u8,
    fn localhost(): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn broadcast(): Ipv4Addr;
    fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn fromOctets(bytes: [4]u8): Ipv4Addr;
    fn fromBits(bits: u32): Ipv4Addr;
    fn toBits(): u32;
    fn octets(): [4]u8;
    fn isUnspecified(): bool;
    fn isLoopback(): bool;
    fn isPrivate(): bool;
    fn isLinkLocal(): bool;
    fn isGlobal(): bool;
    fn isShared(): bool;
    fn isIetfProtocolAssignment(): bool;
    fn isBenchmarking(): bool;
    fn isReserved(): bool;
    fn isMulticast(): bool;
    fn isBroadcast(): bool;
    fn isDocumentation(): bool;
    fn isThisNetwork(): bool;
    fn isUnicast(): bool;
    fn toIpv6CompatibleOctets(): [16]u8;
    fn toIpv6MappedOctets(): [16]u8;
    fn toIpv6CompatibleSegments(): [8]u16;
    fn toIpv6MappedSegments(): [8]u16;
    fn networkAddr(prefix_len: u8): Ipv4Addr;
    fn broadcastAddr(prefix_len: u8): Ipv4Addr;
    fn containsInCidr(prefix_len: u8, other: Ipv4Addr): bool;
    fn bitAnd(other: Ipv4Addr): Ipv4Addr;
    fn bitOr(other: Ipv4Addr): Ipv4Addr;
    fn bitNot(): Ipv4Addr;
    fn cmp(other: Ipv4Addr): i32;
    fn eql(other: Ipv4Addr): bool;
    fn hash(): u64;
    fn format(buf: []u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn readFromSlice(data: &[]u8, offset: usize): Ipv4Addr?;
    fn writeToSlice(out: []u8, offset: usize): bool;
}

export enum Ipv6MulticastScope {
    InterfaceLocal,
    LinkLocal,
    RealmLocal,
    AdminLocal,
    SiteLocal,
    OrganizationLocal,
    Global
}

export class Ipv6Addr {
    octets_val: [16]u8,
    fn localhost(): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn init(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn fromOctets(bytes: [16]u8): Ipv6Addr;
    fn fromSegments(segs: [8]u16): Ipv6Addr;
    fn fromBits(bits: u128): Ipv6Addr;
    fn toBits(): u128;
    fn segments(): [8]u16;
    fn octets(): [16]u8;
    fn isUnspecified(): bool;
    fn isLoopback(): bool;
    fn isGlobal(): bool;
    fn isUniqueLocal(): bool;
    fn isUnicast(): bool;
    fn isUnicastLinkLocal(): bool;
    fn isUnicastSiteLocal(): bool;
    fn isDocumentation(): bool;
    fn isUnicastGlobal(): bool;
    fn multicastScope(): Ipv6MulticastScope?;
    fn isMulticast(): bool;
    fn isBenchmarking(): bool;
    fn toIpv4Mapped(): Ipv4Addr?;
    fn toIpv4(): Ipv4Addr?;
    fn networkAddr(prefix_len: u8): Ipv6Addr;
    fn containsInCidr(prefix_len: u8, other: Ipv6Addr): bool;
    fn bitAnd(other: Ipv6Addr): Ipv6Addr;
    fn bitOr(other: Ipv6Addr): Ipv6Addr;
    fn bitNot(): Ipv6Addr;
    fn cmp(other: Ipv6Addr): i32;
    fn eql(other: Ipv6Addr): bool;
    fn hash(): u64;
    fn format(buf: []u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn readFromSlice(data: &[]u8, offset: usize): Ipv6Addr?;
    fn writeToSlice(out: []u8, offset: usize): bool;
}

export fn ipv4ToIpv6Compatible(v4: Ipv4Addr): Ipv6Addr;
export fn ipv4ToIpv6Mapped(v4: Ipv4Addr): Ipv6Addr;
export enum IpAddr {
    V4,
    V6
}

export class SocketAddrV4 {
    ip_val: Ipv4Addr,
    port_val: u16,
    fn init(ip_addr: Ipv4Addr, port_num: u16): SocketAddrV4;
    fn ip(): Ipv4Addr;
    fn setIp(_: auto, new_ip: Ipv4Addr);
    fn port(): u16;
    fn setPort(_: auto, new_port: u16);
    fn cmp(other: SocketAddrV4): i32;
    fn eql(other: SocketAddrV4): bool;
    fn hash(): u64;
    fn format(buf: []u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class SocketAddrV6 {
    ip_val: Ipv6Addr,
    port_val: u16,
    flowinfo_val: u32,
    scope_id_val: u32,
    fn init(ip_addr: Ipv6Addr, port_num: u16, flow: u32, scope: u32): SocketAddrV6;
    fn ip(): Ipv6Addr;
    fn setIp(_: auto, new_ip: Ipv6Addr);
    fn port(): u16;
    fn setPort(_: auto, new_port: u16);
    fn flowinfo(): u32;
    fn setFlowinfo(_: auto, new_flowinfo: u32);
    fn scopeId(): u32;
    fn setScopeId(_: auto, new_scope_id: u32);
    fn cmp(other: SocketAddrV6): i32;
    fn eql(other: SocketAddrV6): bool;
    fn hash(): u64;
    fn format(buf: []u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export enum SocketAddr {
    V4,
    V6
}

export class SocketAddrIter {
    items: &[]SocketAddr,
    idx: usize,
    fn fromSlice(slice: &[]SocketAddr): SocketAddrIter;
    fn next(_: auto): SocketAddr?;
    fn remaining(): usize;
}

export error AddrParseError { InvalidIpAddress, InvalidIpv4Address, InvalidIpv6Address, InvalidSocketAddress, InvalidSocketAddressV4, InvalidSocketAddressV6 }

export enum AddrKind {
    Ip,
    Ipv4,
    Ipv6,
    Socket,
    SocketV4,
    SocketV6
}

export class IpParser {
    state: &[]u8,
    fn init(input: &[]u8): IpParser;
    fn isEof(): bool;
    fn peekChar(): u8?;
    fn readChar(_: auto): u8?;
    fn readGivenChar(_: auto, target: u8): bool;
    fn readNumber(_: auto, radix: u32, max_digits: usize, allow_zero_prefix: bool, max_val: u32): u32?;
    fn readIpv4Addr(_: auto): Ipv4Addr?;
    fn readIpv6Addr(_: auto): Ipv6Addr?;
    fn readGroups(_: auto, groups: &mut [8]u16, limit: usize): GroupReadResult;
    fn readPort(_: auto): u16?;
    fn readScopeId(_: auto): u32?;
    fn readSocketAddrV4(_: auto): SocketAddrV4?;
    fn readSocketAddrV6(_: auto): SocketAddrV6?;
}

export fn parseIpv4Addr(input: &[]u8): Ipv4Addr ! AddrParseError;
export fn parseIpv6Addr(input: &[]u8): Ipv6Addr ! AddrParseError;
export fn parseIpAddr(input: &[]u8): IpAddr ! AddrParseError;
export fn parseSocketAddrV4(input: &[]u8): SocketAddrV4 ! AddrParseError;
export fn parseSocketAddrV6(input: &[]u8): SocketAddrV6 ! AddrParseError;
export fn parseSocketAddr(input: &[]u8): SocketAddr ! AddrParseError;
export error CodecError { BufferTooSmall, InvalidTag, InvalidSyntax }

export class SerDisplay {
    buf: [64]u8,
    len: usize,
    fn init(): SerDisplay;
    fn asStr(_: auto): &[]u8;
    fn clear(_: auto);
    fn writeSlice(_: auto, data: &[]u8): bool;
}

export fn serializeIpv4Human(addr: Ipv4Addr, out: []u8): &[]u8 ! CodecError;
export fn serializeIpv4Binary(addr: Ipv4Addr, out: []u8): usize ! CodecError;
export fn deserializeIpv4Human(input: &[]u8): Ipv4Addr ! CodecError;
export fn deserializeIpv4Binary(input: &[]u8): Ipv4Addr ! CodecError;
export fn serializeIpv6Human(addr: Ipv6Addr, out: []u8): &[]u8 ! CodecError;
export fn serializeIpv6Binary(addr: Ipv6Addr, out: []u8): usize ! CodecError;
export fn deserializeIpv6Human(input: &[]u8): Ipv6Addr ! CodecError;
export fn deserializeIpv6Binary(input: &[]u8): Ipv6Addr ! CodecError;
export fn serializeIpHuman(addr: IpAddr, out: []u8): &[]u8 ! CodecError;
export fn serializeIpBinary(addr: IpAddr, out: []u8): usize ! CodecError;
export fn deserializeIpHuman(input: &[]u8): IpAddr ! CodecError;
export fn deserializeIpBinary(input: &[]u8): IpAddr ! CodecError;
export fn serializeSocketV4Human(addr: SocketAddrV4, out: []u8): &[]u8 ! CodecError;
export fn serializeSocketV4Binary(addr: SocketAddrV4, out: []u8): usize ! CodecError;
export fn deserializeSocketV4Human(input: &[]u8): SocketAddrV4 ! CodecError;
export fn deserializeSocketV4Binary(input: &[]u8): SocketAddrV4 ! CodecError;
export fn serializeSocketV6Human(addr: SocketAddrV6, out: []u8): &[]u8 ! CodecError;
export fn serializeSocketV6Binary(addr: SocketAddrV6, out: []u8): usize ! CodecError;
export fn deserializeSocketV6Human(input: &[]u8): SocketAddrV6 ! CodecError;
export fn deserializeSocketV6Binary(input: &[]u8): SocketAddrV6 ! CodecError;
export fn serializeSocketHuman(addr: SocketAddr, out: []u8): &[]u8 ! CodecError;
export fn serializeSocketBinary(addr: SocketAddr, out: []u8): usize ! CodecError;
export fn deserializeSocketHuman(input: &[]u8): SocketAddr ! CodecError;
export fn deserializeSocketBinary(input: &[]u8): SocketAddr ! CodecError;
export error PrefixLenError { PrefixTooLong, InvalidCidrSyntax }

export class Ipv4Net {
    addr_val: Ipv4Addr,
    prefix_len_val: u8,
    fn init(ip_addr: Ipv4Addr, prefix_len: u8): Ipv4Net ! PrefixLenError;
    fn initTrunc(ip_addr: Ipv4Addr, prefix_len: u8): Ipv4Net ! PrefixLenError;
    fn fromAddr(ip_addr: Ipv4Addr): Ipv4Net;
    fn parse(input: &[]u8): Ipv4Net ! PrefixLenError;
    fn addr(): Ipv4Addr;
    fn prefixLen(): u8;
    fn maxPrefixLen(): u8;
    fn trunc(): Ipv4Net;
    fn network(): Ipv4Addr;
    fn broadcast(): Ipv4Addr;
    fn netmask(): Ipv4Addr;
    fn hostmask(): Ipv4Addr;
    fn totalAddresses(): u64;
    fn firstHost(): Ipv4Addr;
    fn lastHost(): Ipv4Addr;
    fn contains(ip: Ipv4Addr): bool;
    fn containsNet(other: Ipv4Net): bool;
    fn overlaps(other: Ipv4Net): bool;
    fn supernet(): Ipv4Net?;
    fn splitHalves(): [2]Ipv4Net?;
    fn canAggregateWith(other: Ipv4Net): bool;
    fn aggregateWith(other: Ipv4Net): Ipv4Net?;
    fn hosts(): Ipv4HostIter;
    fn cmp(other: Ipv4Net): i32;
    fn eql(other: Ipv4Net): bool;
    fn format(buf: []u8): &[]u8;
}

export class Ipv4HostIter {
    cur: u64,
    end: u64,
    fn init(start_bits: u32, end_bits: u32): Ipv4HostIter;
    fn next(_: auto): Ipv4Addr?;
    fn remaining(): u64;
}

export class Ipv6Net {
    addr_val: Ipv6Addr,
    prefix_len_val: u8,
    fn init(ip_addr: Ipv6Addr, prefix_len: u8): Ipv6Net ! PrefixLenError;
    fn initTrunc(ip_addr: Ipv6Addr, prefix_len: u8): Ipv6Net ! PrefixLenError;
    fn fromAddr(ip_addr: Ipv6Addr): Ipv6Net;
    fn parse(input: &[]u8): Ipv6Net ! PrefixLenError;
    fn addr(): Ipv6Addr;
    fn prefixLen(): u8;
    fn maxPrefixLen(): u8;
    fn trunc(): Ipv6Net;
    fn network(): Ipv6Addr;
    fn netmask(): Ipv6Addr;
    fn hostmask(): Ipv6Addr;
    fn lastAddr(): Ipv6Addr;
    fn contains(ip: Ipv6Addr): bool;
    fn containsNet(other: Ipv6Net): bool;
    fn overlaps(other: Ipv6Net): bool;
    fn supernet(): Ipv6Net?;
    fn splitHalves(): [2]Ipv6Net?;
    fn cmp(other: Ipv6Net): i32;
    fn eql(other: Ipv6Net): bool;
    fn format(buf: []u8): &[]u8;
}

export enum IpNet {
    V4,
    V6
}

export enum AddressScope {
    Unspecified,
    ThisNetwork,
    Loopback,
    Private,
    Shared,
    LinkLocal,
    SiteLocal,
    IetfProtocol,
    Documentation,
    Benchmarking,
    Multicast,
    Broadcast,
    Reserved,
    Ipv4Mapped,
    Global
}

export class SpecialPurposeInfo {
    scope: AddressScope,
    source_allowed: bool,
    destination_allowed: bool,
    forwardable: bool,
    globally_reachable: bool,
    rfc: string,
}

export fn classifyIpv4(addr: Ipv4Addr): SpecialPurposeInfo;
export fn classifyIpv6(addr: Ipv6Addr): SpecialPurposeInfo;
export fn classifyIp(addr: IpAddr): SpecialPurposeInfo;
export fn formatIpv4Ptr(addr: Ipv4Addr, buf: []u8): &[]u8;
export fn formatIpv6Ptr(addr: Ipv6Addr, buf: []u8): &[]u8;
export fn formatIpPtr(addr: IpAddr, buf: []u8): &[]u8;
export fn ipv4Next(addr: Ipv4Addr): Ipv4Addr?;
export fn ipv4Prev(addr: Ipv4Addr): Ipv4Addr?;
export fn ipv4SaturatingAdd(addr: Ipv4Addr, delta: u32): Ipv4Addr;
export fn ipv4SaturatingSub(addr: Ipv4Addr, delta: u32): Ipv4Addr;
export fn ipv6Next(addr: Ipv6Addr): Ipv6Addr?;
export fn ipv6Prev(addr: Ipv6Addr): Ipv6Addr?;
export fn resolveSocketAddrStr(input: &[]u8): SocketAddr?;
export fn resolveIpPort(ip: IpAddr, port: u16): SocketAddr;
export fn resolveIpv4Port(ip: Ipv4Addr, port: u16): SocketAddr;
export fn resolveIpv6Port(ip: Ipv6Addr, port: u16): SocketAddr;
export class Ipv4AddrRange {
    start_val: Ipv4Addr,
    end_val: Ipv4Addr,
    fn init(a: Ipv4Addr, b: Ipv4Addr): Ipv4AddrRange;
    fn fromNet(net: Ipv4Net): Ipv4AddrRange;
    fn start(): Ipv4Addr;
    fn end(): Ipv4Addr;
    fn count(): u64;
    fn contains(ip: Ipv4Addr): bool;
    fn containsRange(other: Ipv4AddrRange): bool;
    fn overlaps(other: Ipv4AddrRange): bool;
    fn intersect(other: Ipv4AddrRange): Ipv4AddrRange?;
    fn boundingUnion(other: Ipv4AddrRange): Ipv4AddrRange;
    fn eql(other: Ipv4AddrRange): bool;
    fn format(buf: []u8): &[]u8;
}

export class Ipv6AddrRange {
    start_val: Ipv6Addr,
    end_val: Ipv6Addr,
    fn init(a: Ipv6Addr, b: Ipv6Addr): Ipv6AddrRange;
    fn fromNet(net: Ipv6Net): Ipv6AddrRange;
    fn start(): Ipv6Addr;
    fn end(): Ipv6Addr;
    fn contains(ip: Ipv6Addr): bool;
    fn containsRange(other: Ipv6AddrRange): bool;
    fn overlaps(other: Ipv6AddrRange): bool;
    fn intersect(other: Ipv6AddrRange): Ipv6AddrRange?;
    fn boundingUnion(other: Ipv6AddrRange): Ipv6AddrRange;
    fn eql(other: Ipv6AddrRange): bool;
    fn format(buf: []u8): &[]u8;
}

