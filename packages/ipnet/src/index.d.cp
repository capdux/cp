// Type definitions for CP

export class Ipv4Addr {
    bits: u32,
    fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn fromBits(bits: u32): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn localhost(): Ipv4Addr;
    fn broadcastAddr(): Ipv4Addr;
    fn toBits(): u32;
    fn octets(): [4]u8;
    fn cmp(other: Ipv4Addr): i8;
}

export class Ipv6Addr {
    bits: u128,
    fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn fromBits(bits: u128): Ipv6Addr;
    fn fromOctets(o: [16]u8): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn localhost(): Ipv6Addr;
    fn toBits(): u128;
    fn segments(): [8]u16;
    fn octets(): [16]u8;
    fn cmp(other: Ipv6Addr): i8;
}

export enum IpAddrKind {
    V4,
    V6
}

export class IpAddr {
    kind: IpAddrKind,
    v4: Ipv4Addr,
    v6: Ipv6Addr,
    fn fromV4(addr: Ipv4Addr): IpAddr;
    fn fromV6(addr: Ipv6Addr): IpAddr;
    fn isIpv4(): bool;
    fn isIpv6(): bool;
}

export fn saturatingAddU32(a: u32, b: u32): u32;
export fn saturatingSubU32(a: u32, b: u32): u32;
export fn saturatingAddU128(a: u128, b: u128): u128;
export fn saturatingSubU128(a: u128, b: u128): u128;
export trait IpAdd {
    fn saturatingAdd(rhs: Rhs): Out;
}

export trait IpSub {
    fn saturatingSub(rhs: Rhs): Out;
}

export trait IpBitAnd {
    fn bitand(rhs: Rhs): Self;
}

export trait IpBitOr {
    fn bitor(rhs: Rhs): Self;
}

export trait IpStep {
    fn replaceOne(_: auto): Self;
    fn replaceZero(_: auto): Self;
    fn addOne(): Self;
    fn subOne(): Self;
}

export class RangeSizeHint {
    lower: usize,
    upper: usize?,
}

export class Ipv4AddrRange {
    start: Ipv4Addr,
    end: Ipv4Addr,
    fn new(start: Ipv4Addr, end: Ipv4Addr): Ipv4AddrRange;
    fn fromBits(start: u32, end: u32): Ipv4AddrRange;
    fn countU64(): u64;
    fn next(_: auto): Ipv4Addr?;
    fn nextBack(_: auto): Ipv4Addr?;
    fn nth(_: auto, n: usize): Ipv4Addr?;
    fn nthBack(_: auto, n: usize): Ipv4Addr?;
    fn last(): Ipv4Addr?;
    fn minAddr(): Ipv4Addr?;
    fn maxAddr(): Ipv4Addr?;
    fn sizeHint(): RangeSizeHint;
}

export class Ipv6AddrRange {
    start: Ipv6Addr,
    end: Ipv6Addr,
    fn new(start: Ipv6Addr, end: Ipv6Addr): Ipv6AddrRange;
    fn fromBits(start: u128, end: u128): Ipv6AddrRange;
    fn canCountU128(): bool;
    fn countU128(): u128;
    fn next(_: auto): Ipv6Addr?;
    fn nextBack(_: auto): Ipv6Addr?;
    fn nth(_: auto, n: usize): Ipv6Addr?;
    fn nthBack(_: auto, n: usize): Ipv6Addr?;
    fn last(): Ipv6Addr?;
    fn minAddr(): Ipv6Addr?;
    fn maxAddr(): Ipv6Addr?;
    fn sizeHint(): RangeSizeHint;
}

export class IpAddrRange {
    kind: IpAddrKind,
    v4: Ipv4AddrRange,
    v6: Ipv6AddrRange,
    fn fromV4(range: Ipv4AddrRange): IpAddrRange;
    fn fromV6(range: Ipv6AddrRange): IpAddrRange;
    fn next(_: auto): IpAddr?;
    fn nextBack(_: auto): IpAddr?;
    fn last(): IpAddr?;
    fn nth(_: auto, n: usize): IpAddr?;
    fn sizeHint(): RangeSizeHint;
}

export trait IpDisplay {
    fn fmtDisplay(): string;
}

export class PrefixLenError {
    code: u8,
    fn init(): PrefixLenError;
    fn withValue(prefix_len: u8): PrefixLenError;
}

export fn leadingOnesU32(val: u32): u32;
export fn leadingZerosU32(val: u32): u32;
export fn trailingZerosU32(val: u32): u32;
export fn trailingOnesU32(val: u32): u32;
export fn leadingOnesU128(val: u128): u32;
export fn leadingZerosU128(val: u128): u32;
export fn trailingZerosU128(val: u128): u32;
export fn trailingOnesU128(val: u128): u32;
export fn ipv4NetmaskFromPrefix(prefix_len: u8): u32;
export fn ipv6NetmaskFromPrefix(prefix_len: u8): u128;
export fn ipv4MaskToPrefixU32(mask: u32): u8?;
export fn ipv6MaskToPrefixU128(mask: u128): u8?;
export fn ipv4MaskToPrefix(mask: Ipv4Addr): u8?;
export fn ipv6MaskToPrefix(mask: Ipv6Addr): u8?;
export fn ipMaskToPrefix(mask: IpAddr): u8?;
export class AddrParseError {
    offset: usize,
    fn init(): AddrParseError;
    fn at(offset: usize): AddrParseError;
}

export class ParsedIpv4Cidr {
    addr: u32,
    prefix_len: u8,
}

export class ParsedIpv6Cidr {
    addr: u128,
    prefix_len: u8,
}

export class ReadGroupsResult {
    count: usize,
    has_ipv4: bool,
}

export class Parser {
    s: string,
    pos: usize,
    fn new(s: string): Parser;
    fn isEof(): bool;
    fn readChar(_: auto): u8?;
    fn readGivenChar(_: auto, c: u8): u8?;
    fn readDigit(_: auto, radix: u8): u8?;
    fn readNumber(_: auto, radix: u8, max_digits: u32, upto: u32, reject_leading_zero: bool): u32?;
    fn readIpv4Addr(_: auto): Ipv4Addr?;
    fn readGroups(_: auto, groups: &mut [8]u16, limit: usize): ReadGroupsResult;
    fn readIpv6Addr(_: auto): Ipv6Addr?;
    fn readIpv4NetRaw(_: auto): ParsedIpv4Cidr?;
    fn readIpv6NetRaw(_: auto): ParsedIpv6Cidr?;
}

export fn parseIpv4(s: string): u32?;
export fn parseIpv6(s: string): u128?;
export fn parseIpAddr(s: string): IpAddr?;
export fn parseIpv4CidrRaw(s: string): ParsedIpv4Cidr?;
export fn parseIpv6CidrRaw(s: string): ParsedIpv6Cidr?;
export fn ipnWriteU8Dec(v: u8, out: []u8, pos: usize): usize;
export fn ipnWriteU16Hex(v: u16, out: []u8, pos: usize): usize;
export fn formatIpv4(ip: u32, out: []u8): usize;
export fn formatIpv6(ip: u128, out: []u8): usize;
export fn formatIpAddr(ip: IpAddr, out: []u8): usize;
export class Ipv4Net {
    addr: u32,
    prefix_len: u8,
    fn new(addr: u32, prefix_len: u8): Ipv4Net?;
    fn newAssert(addr: Ipv4Addr, prefix_len: u8): Ipv4Net;
    fn withNetmask(addr: Ipv4Addr, mask: Ipv4Addr): Ipv4Net?;
    fn fromAddr(addr: Ipv4Addr): Ipv4Net;
    fn defaultNet(): Ipv4Net;
    fn parse(cidr: string): Ipv4Net?;
    fn addrV4(): Ipv4Addr;
    fn prefixLen(): u8;
    fn maxPrefixLen(): u8;
    fn netmask(): u32;
    fn hostmask(): u32;
    fn network(): u32;
    fn broadcast(): u32;
    fn trunc(): Ipv4Net;
    fn containsIp(ip: u32): bool;
    fn containsNet(other: Ipv4Net): bool;
    fn supernet(): Ipv4Net?;
    fn isSibling(other: Ipv4Net): bool;
    fn subnets(new_prefix_len: u8): Ipv4Subnets?;
    fn hosts(): Ipv4AddrRange;
    fn hostCount(): u64;
    fn formatCidr(out: []u8): usize;
}

export class Ipv6Net {
    addr: u128,
    prefix_len: u8,
    fn new(addr: u128, prefix_len: u8): Ipv6Net?;
    fn newAssert(addr: Ipv6Addr, prefix_len: u8): Ipv6Net;
    fn withNetmask(addr: Ipv6Addr, mask: Ipv6Addr): Ipv6Net?;
    fn fromAddr(addr: Ipv6Addr): Ipv6Net;
    fn defaultNet(): Ipv6Net;
    fn parse(cidr: string): Ipv6Net?;
    fn addrV6(): Ipv6Addr;
    fn prefixLen(): u8;
    fn maxPrefixLen(): u8;
    fn netmask(): u128;
    fn hostmask(): u128;
    fn network(): u128;
    fn broadcast(): u128;
    fn trunc(): Ipv6Net;
    fn containsIp(ip: u128): bool;
    fn containsNet(other: Ipv6Net): bool;
    fn supernet(): Ipv6Net?;
    fn isSibling(other: Ipv6Net): bool;
    fn subnets(new_prefix_len: u8): Ipv6Subnets?;
    fn hosts(): Ipv6AddrRange;
    fn formatCidr(out: []u8): usize;
}

export enum IpNetKind {
    V4,
    V6
}

export class IpNet {
    kind: IpNetKind,
    v4: Ipv4Net,
    v6: Ipv6Net,
    fn fromV4(net: Ipv4Net): IpNet;
    fn fromV6(net: Ipv6Net): IpNet;
    fn new(ip: IpAddr, prefix_len: u8): IpNet?;
    fn withNetmask(ip: IpAddr, mask: IpAddr): IpNet?;
    fn parse(cidr: string): IpNet?;
    fn defaultNet(): IpNet;
    fn isV4(): bool;
    fn isV6(): bool;
    fn trunc(): IpNet;
    fn addr(): IpAddr;
    fn prefixLen(): u8;
    fn maxPrefixLen(): u8;
    fn netmask(): IpAddr;
    fn hostmask(): IpAddr;
    fn network(): IpAddr;
    fn broadcast(): IpAddr;
    fn supernet(): IpNet?;
    fn isSibling(other: IpNet): bool;
    fn subnets(new_prefix_len: u8): IpSubnets?;
    fn hosts(): IpAddrRange;
    fn formatCidr(out: []u8): usize;
}

export trait Contains {
    fn contains(other: T): bool;
}

export fn nextIpv4Subnet(start: Ipv4Addr, end: Ipv4Addr, min_prefix_len: u8): Ipv4Net;
export fn nextIpv6Subnet(start: Ipv6Addr, end: Ipv6Addr, min_prefix_len: u8): Ipv6Net;
export class Ipv4Subnets {
    start: Ipv4Addr,
    end: Ipv4Addr,
    min_prefix_len: u8,
    done: bool,
    fn new(start: Ipv4Addr, end: Ipv4Addr, min_prefix_len: u8): Ipv4Subnets;
    fn next(_: auto): Ipv4Net?;
}

export class Ipv6Subnets {
    start: Ipv6Addr,
    end: Ipv6Addr,
    min_prefix_len: u8,
    done: bool,
    fn new(start: Ipv6Addr, end: Ipv6Addr, min_prefix_len: u8): Ipv6Subnets;
    fn next(_: auto): Ipv6Net?;
}

export class IpSubnets {
    kind: IpNetKind,
    v4: Ipv4Subnets,
    v6: Ipv6Subnets,
    fn fromV4(it: Ipv4Subnets): IpSubnets;
    fn fromV6(it: Ipv6Subnets): IpSubnets;
    fn next(_: auto): IpNet?;
}

export fn aggregateIpv4Nets(input: &[]Ipv4Net, out: []Ipv4Net): usize;
export fn aggregateIpv6Nets(input: &[]Ipv6Net, out: []Ipv6Net): usize;
export fn makeIpNetList(cidrs: &[]string, out: []IpNet): usize;
export fn verifyIpv4Subnets(start: Ipv4Addr, end: Ipv4Addr, min_prefix_len: u8, expected: &[]Ipv4Net): bool;
export fn verifyIpv6Subnets(start: Ipv6Addr, end: Ipv6Addr, min_prefix_len: u8, expected: &[]Ipv6Net): bool;
export fn serializeIpv4NetCompact(net: Ipv4Net): [5]u8;
export fn deserializeIpv4NetCompact(b: [5]u8): Ipv4Net?;
export fn serializeIpv6NetCompact(net: Ipv6Net): [17]u8;
export fn deserializeIpv6NetCompact(b: [17]u8): Ipv6Net?;
export fn serializeIpNetCompact(net: IpNet, out: []u8): usize?;
export fn deserializeIpNetCompact(data: &[]u8): IpNet?;
export class JsonSchemaSpec {
    name: string,
    title: string,
    description: string,
    max_length: u32,
    pattern: string,
    example_a: string,
    example_b: string,
    is_one_of: bool,
}

export trait JsonSchema {
    fn schemaName(): string;
    fn jsonSchema(): JsonSchemaSpec;
}

