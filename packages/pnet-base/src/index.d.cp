// Type definitions for CP

export fn parseMacAddrErrDescription(err: ParseMacAddrErr): &[]u8;
export class MacAddr {
    a: u8,
    b: u8,
    c: u8,
    d: u8,
    e: u8,
    f: u8,
    fn new(a: u8, b: u8, c: u8, d: u8, e: u8, f: u8): MacAddr;
    fn zero(): MacAddr;
    fn default(): MacAddr;
    fn broadcast(): MacAddr;
    fn fromOctets(addr: EtherAddr): MacAddr;
    fn fromSlice(bytes: &[]u8): MacAddr ! ParseMacAddrErr;
    fn fromStr(s: &[]u8): MacAddr ! ParseMacAddrErr;
    fn isZero(): bool;
    fn isUniversal(): bool;
    fn isLocal(): bool;
    fn isUnicast(): bool;
    fn isMulticast(): bool;
    fn isBroadcast(): bool;
    fn octets(): EtherAddr;
    fn eql(other: MacAddr): bool;
    fn eqlOctets(other: EtherAddr): bool;
    fn cmp(other: MacAddr): std.math.Order;
    fn toU64(): u64;
    fn formatBuf(buf: &mut [17]u8): &[]u8;
    fn toString(alloc: std.mem.Allocator): []u8 ! std.mem.Allocator.Error;
    fn writeTo(writer: auto): !void;
}

export fn parseHexByte(seg: &[]u8): u8 ! ParseMacAddrErr;
