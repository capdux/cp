// Type definitions for CP

export fn long2ip(allocator: std.mem.Allocator, longVal: u32): ![]u8;
export class ParsedNum {
    val: u64,
    consumed: usize,
}

export fn parseNum(s: &[]u8): !ParsedNum;
export fn ip2long(ip: &[]u8): !u32;
export fn parseHexGroup(g: &[]u8): !u16;
export fn parseIPv6Pure(ip: &[]u8): !u128;
export fn ip6bigint(ipInput: &[]u8): !u128;
export fn bigint2ip6(allocator: std.mem.Allocator, nInput: u128): ![]u8;
export fn countDots(s: &[]u8): usize;
export fn ipv4MaskFromBits(bits: u32): u32;
export fn ipv6MaskFromBits(bits: u32): u128;
export class Netmask4Impl {
    maskLong: u32,
    bitmask: u32,
    netLong: u32,
    size: u64,
    base: []u8,
    mask: []u8,
    hostmask: []u8,
    first: []u8,
    last: []u8,
    broadcast: ([]u8)?,
    fn init(allocator: std.mem.Allocator, netInput: &[]u8, maskOpt: (&[]u8)?): !Netmask4Impl;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn contains(allocator: std.mem.Allocator, ip: &[]u8): !bool;
    fn containsBlock(other: &Netmask4Impl): !bool;
    fn next(allocator: std.mem.Allocator, count: i64): !Netmask4Impl;
    fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback): !void;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class Netmask6Impl {
    bitmask: u32,
    maskBigint: u128,
    netBigint: u128,
    size: f64,
    base: []u8,
    mask: []u8,
    hostmask: []u8,
    first: []u8,
    last: []u8,
    broadcast: ([]u8)?,
    fn init(allocator: std.mem.Allocator, netInput: &[]u8, maskOpt: (&[]u8)?): !Netmask6Impl;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn contains(allocator: std.mem.Allocator, ip: &[]u8): !bool;
    fn containsBlock(other: &Netmask6Impl): !bool;
    fn next(allocator: std.mem.Allocator, count: i64): !Netmask6Impl;
    fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback): !void;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class Netmask {
    isIPv6: bool,
    base: &[]u8,
    mask: &[]u8,
    hostmask: &[]u8,
    bitmask: u32,
    maskLong: u32,
    netLong: u32,
    size: f64,
    first: &[]u8,
    last: &[]u8,
    broadcast: (&[]u8)?,
    impl4: Netmask4Impl?,
    impl6: Netmask6Impl?,
    fn init(allocator: std.mem.Allocator, net: &[]u8, maskOpt: (&[]u8)?): !Netmask;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn contains(allocator: std.mem.Allocator, ip: &[]u8): !bool;
    fn containsNetmask(other: &Netmask): !bool;
    fn next(allocator: std.mem.Allocator, count: i64): !Netmask;
    fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback): !void;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

