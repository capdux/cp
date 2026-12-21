// Source: npm/netmask@2.1.2 (https://github.com/rs/node-netmask, MIT) | Upstream LOC: 444 -> CP LOC: 469 (105.6%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const MAX_IPV6: u128 = (@as(u128, 0xFFFFFFFFFFFFFFFF) << 64) | @as(u128, 0xFFFFFFFFFFFFFFFF);

pub fn long2ip(allocator: std.mem.Allocator, longVal: u32) -> ![]u8 {
    return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{
        (longVal >> 24) & 0xff, (longVal >> 16) & 0xff, (longVal >> 8) & 0xff, longVal & 0xff,
    });
}

struct ParsedNum { val: u64, consumed: usize }

fn parseNum(s: []const u8) -> !ParsedNum {
    let n: u64 = 0;
    let base: u64 = 10;
    let dmax: u8 = '9';
    let i: usize = 0;
    if (s.len > 1 && s[0] == '0') {
        if (s[1] == 'x' || s[1] == 'X') { i += 2; base = 16; }
        else if (s[1] >= '0' && s[1] <= '9') { i += 1; base = 8; dmax = '7'; }
    }
    const start = i;
    while (i < s.len) {
        const ch = s[i];
        if (ch >= '0' && ch <= dmax) { n = n * base + @as(u64, ch - '0'); }
        else if (base == 16 && ch >= 'a' && ch <= 'f') { n = n * base + @as(u64, 10 + (ch - 'a')); }
        else if (base == 16 && ch >= 'A' && ch <= 'F') { n = n * base + @as(u64, 10 + (ch - 'A')); }
        else { break; }
        if (n > 0xFFFFFFFF) { return error.OctetTooLarge; }
        i += 1;
    }
    if (i == start) { return error.EmptyOctet; }
    return ParsedNum{ .val = n, .consumed = i };
}

pub fn ip2long(ip: []const u8) -> !u32 {
    let parts: [4]u64 = [0; 4];
    let count: usize = 0;
    let rest = ip;
    let i: usize = 0;
    while (i <= 3 && rest.len > 0) {
        if (i > 0) {
            if (rest[0] != '.') { return error.InvalidIP; }
            rest = rest[1..];
        }
        const parsed = parseNum(rest) catch return error.InvalidIP;
        rest = rest[parsed.consumed..];
        parts[count] = parsed.val;
        count += 1;
        i += 1;
    }
    if (rest.len != 0) { return error.InvalidIP; }
    if (count == 1 && parts[0] <= 0xFFFFFFFF) { return @as(u32, @intCast(parts[0])); }
    if (count == 2 && parts[0] <= 0xFF && parts[1] <= 0xFFFFFF) { return @as(u32, @intCast((parts[0] << 24) | parts[1])); }
    if (count == 3 && parts[0] <= 0xFF && parts[1] <= 0xFF && parts[2] <= 0xFFFF) { return @as(u32, @intCast((parts[0] << 24) | (parts[1] << 16) | parts[2])); }
    if (count == 4 && parts[0] <= 0xFF && parts[1] <= 0xFF && parts[2] <= 0xFF && parts[3] <= 0xFF) {
        return @as(u32, @intCast((parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3]));
    }
    return error.InvalidIP;
}

fn parseHexGroup(g: []const u8) -> !u16 {
    if (g.len == 0 || g.len > 4) { return error.InvalidIPv6; }
    return std.fmt.parseInt(u16, g, 16) catch return error.InvalidIPv6;
}

fn parseHexGroups(s: []const u8, out: *[8]u16) -> !usize {
    if (s.len == 0) { return 0; }
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, s, ':');
    while (part := it.next()) {
        if (count >= 8) { return error.InvalidIPv6; }
        out.*[count] = try parseHexGroup(part);
        count += 1;
    }
    return count;
}

fn parseIPv6Pure(ip: []const u8) -> !u128 {
    let groups: [8]u16 = [0; 8];
    if (dcIdx := std.mem.indexOf(u8, ip, "::")) {
        const right = ip[dcIdx + 2 ..];
        if (std.mem.indexOf(u8, right, "::") != null) { return error.InvalidIPv6; }
        let leftVals: [8]u16 = [0; 8];
        let rightVals: [8]u16 = [0; 8];
        const leftCount = try parseHexGroups(ip[0..dcIdx], &leftVals);
        const rightCount = try parseHexGroups(right, &rightVals);
        if (leftCount + rightCount > 8) { return error.InvalidIPv6; }
        const missing = 8 - leftCount - rightCount;
        let li: usize = 0;
        while (li < leftCount) { groups[li] = leftVals[li]; li += 1; }
        let ri: usize = 0;
        while (ri < rightCount) { groups[leftCount + missing + ri] = rightVals[ri]; ri += 1; }
    } else {
        if ((try parseHexGroups(ip, &groups)) != 8) { return error.InvalidIPv6; }
    }
    let result: u128 = 0;
    let i: usize = 0;
    while (i < 8) { result = (result << 16) | @as(u128, groups[i]); i += 1; }
    return result;
}

pub fn ip6bigint(ipInput: []const u8) -> !u128 {
    let ip = ipInput;
    if (zoneIdx := std.mem.indexOfScalar(u8, ip, '%')) { ip = ip[0..zoneIdx]; }
    if (lastColon := std.mem.lastIndexOfScalar(u8, ip, ':')) {
        const tail = ip[lastColon + 1 ..];
        if (std.mem.indexOfScalar(u8, tail, '.') != null) {
            const ipv4Long = try ip2long(tail);
            let prefixBuf: [64]u8 = [0; 64];
            const prefixLen = lastColon + 1;
            if (prefixLen + 3 > prefixBuf.len) { return error.InvalidIPv6; }
            @memcpy(prefixBuf[0..prefixLen], ip[0..prefixLen]);
            prefixBuf[prefixLen] = '0';
            prefixBuf[prefixLen + 1] = ':';
            prefixBuf[prefixLen + 2] = '0';
            const prefixVal = try parseIPv6Pure(prefixBuf[0 .. prefixLen + 3]);
            return (prefixVal & (~@as(u128, 0xffffffff))) | @as(u128, ipv4Long);
        }
    }
    return try parseIPv6Pure(ip);
}

pub fn bigint2ip6(allocator: std.mem.Allocator, nInput: u128) -> ![]u8 {
    let n = nInput;
    let groups: [8]u16 = [0; 8];
    let idx: usize = 8;
    while (idx > 0) { idx -= 1; groups[idx] = @as(u16, @intCast(n & 0xffff)); n >>= 16; }

    let bestStart: usize = 0;
    let bestLen: usize = 0;
    let curStart: usize = 0;
    let curLen: usize = 0;
    let i: usize = 0;
    while (i < 8) {
        if (groups[i] == 0) {
            if (curLen == 0) { curStart = i; }
            curLen += 1;
            if (curLen > bestLen && curLen >= 2) { bestStart = curStart; bestLen = curLen; }
        } else {
            curLen = 0;
        }
        i += 1;
    }

    let out = OwnedBytes.init(allocator);
    let segBuf: [4]u8 = undefined;
    i = 0;
    while (i < 8) {
        if (bestLen >= 2 && i == bestStart) {
            try out.appendSlice("::");
            i += bestLen;
            continue;
        }
        if (i > 0 && !(bestLen >= 2 && i == bestStart + bestLen)) { try out.appendByte(':'); }
        const seg = std.fmt.bufPrint(&segBuf, "{x}", .{groups[i]}) catch unreachable;
        try out.appendSlice(seg);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn ipv4MaskFromBits(bits: u32) -> u32 {
    if (bits == 0) { return 0; }
    if (bits >= 32) { return 0xFFFFFFFF; }
    return @as(u32, 0xFFFFFFFF) << @as(u5, @intCast(32 - bits));
}

fn ipv6MaskFromBits(bits: u32) -> u128 {
    if (bits == 0) { return 0; }
    if (bits >= 128) { return MAX_IPV6; }
    const shift: u7 = @as(u7, @intCast(128 - bits));
    return (MAX_IPV6 >> shift) << shift;
}

pub type ForEachCallback = fn([]const u8, u64, usize) -> void;

pub struct Netmask4Impl {
    pub maskLong: u32,
    pub bitmask: u32,
    pub netLong: u32,
    pub size: u64,
    pub base: []u8,
    pub mask: []u8,
    pub hostmask: []u8,
    pub first: []u8,
    pub last: []u8,
    pub broadcast: ([]u8)?,

    pub static fn init(allocator: std.mem.Allocator, netInput: []const u8, maskOpt: ([]const u8)?) -> !Netmask4Impl {
        if (netInput.len == 0) { return error.MissingNetParameter; }
        let net = netInput;
        let maskStr: ([]const u8)? = maskOpt;
        if (maskStr == null) {
            if (slashIdx := std.mem.indexOfScalar(u8, net, '/')) {
                maskStr = net[slashIdx + 1 ..];
                net = net[0..slashIdx];
            }
        }

        let bitmask: u32 = 32;
        let maskLong: u32 = 0xFFFFFFFF;
        if (ms := maskStr) {
            if (ms.len == 0) {
                bitmask = 32;
                maskLong = 0xFFFFFFFF;
            } else if (std.mem.indexOfScalar(u8, ms, '.') != null) {
                maskLong = ip2long(ms) catch return error.InvalidMask;
                let found = false;
                let i: i32 = 32;
                while (i >= 0) {
                    const ui: u32 = @as(u32, @intCast(i));
                    if (maskLong == ipv4MaskFromBits(ui)) { bitmask = ui; found = true; break; }
                    i -= 1;
                }
                if (!found) { return error.InvalidMask; }
            } else {
                const parsedBits = std.fmt.parseInt(i32, ms, 10) catch return error.InvalidMask;
                if (parsedBits < 0 || parsedBits > 32) { return error.InvalidMask; }
                bitmask = @as(u32, @intCast(parsedBits));
                maskLong = ipv4MaskFromBits(bitmask);
            }
        }

        const parsedNet = ip2long(net) catch return error.InvalidNetAddress;
        const netLong: u32 = parsedNet & maskLong;
        const size: u64 = @as(u64, 1) << @as(u6, @intCast(32 - bitmask));

        const base = try long2ip(allocator, netLong);
        errdefer { unsafe { allocator.free(base); } }
        const mask = try long2ip(allocator, maskLong);
        errdefer { unsafe { allocator.free(mask); } }
        const hostmask = try long2ip(allocator, ~maskLong);
        errdefer { unsafe { allocator.free(hostmask); } }
        const first = if (bitmask <= 30) try long2ip(allocator, netLong +% 1) else try unsafe { allocator.dupe(u8, base) };
        errdefer { unsafe { allocator.free(first); } }
        const lastLong: u32 = @as(u32, @truncate(@as(u64, netLong) + size - (if (bitmask <= 30) @as(u64, 2) else @as(u64, 1))));
        const last = try long2ip(allocator, lastLong);
        errdefer { unsafe { allocator.free(last); } }
        const broadcast: ([]u8)? = if (bitmask <= 30) try long2ip(allocator, @as(u32, @truncate(@as(u64, netLong) + size - 1))) else null;

        return Netmask4Impl{
            .maskLong = maskLong, .bitmask = bitmask, .netLong = netLong, .size = size,
            .base = base, .mask = mask, .hostmask = hostmask, .first = first, .last = last, .broadcast = broadcast,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.base); }
        unsafe { allocator.free(_.mask); }
        unsafe { allocator.free(_.hostmask); }
        unsafe { allocator.free(_.first); }
        unsafe { allocator.free(_.last); }
        if (b := _.broadcast) { unsafe { allocator.free(b); } }
    }

    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        if (std.mem.indexOfScalar(u8, ip, '/') != null || std.mem.count(u8, ip, ".") != 3) {
            let sub = try Netmask4Impl.init(allocator, ip, null);
            defer sub.deinit(allocator);
            return try _.containsBlock(&sub);
        }
        return ((try ip2long(ip)) & _.maskLong) == (_.netLong & _.maskLong);
    }

    pub fn containsBlock(other: *const Netmask4Impl) -> !bool {
        const endIp: []const u8 = if (other.broadcast != null) other.broadcast.? else other.last;
        return (((try ip2long(other.base)) & _.maskLong) == (_.netLong & _.maskLong))
            && (((try ip2long(endIp)) & _.maskLong) == (_.netLong & _.maskLong));
    }

    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask4Impl {
        const nextVal: i64 = @as(i64, @intCast(_.netLong)) + @as(i64, @intCast(_.size)) * count;
        const nextIp = try long2ip(allocator, @as(u32, @truncate(@as(u64, @bitCast(nextVal)))));
        defer { unsafe { allocator.free(nextIp); } }
        return try Netmask4Impl.init(allocator, nextIp, _.mask);
    }

    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        let cur: u64 = @as(u64, try ip2long(_.first));
        const end: u64 = @as(u64, try ip2long(_.last));
        let index: usize = 0;
        while (cur <= end) {
            const ipStr = try long2ip(allocator, @as(u32, @truncate(cur)));
            defer { unsafe { allocator.free(ipStr); } }
            cb(ipStr, cur, index);
            index += 1;
            cur += 1;
        }
    }

    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}/{d}", .{ _.base, _.bitmask });
    }
}

pub struct Netmask6Impl {
    pub bitmask: u32,
    pub maskBigint: u128,
    pub netBigint: u128,
    pub size: f64,
    pub base: []u8,
    pub mask: []u8,
    pub hostmask: []u8,
    pub first: []u8,
    pub last: []u8,
    pub broadcast: ([]u8)?,

    pub static fn init(allocator: std.mem.Allocator, netInput: []const u8, maskOpt: ([]const u8)?) -> !Netmask6Impl {
        if (netInput.len == 0) { return error.MissingNetParameter; }
        let net = netInput;
        let prefixLen: i32 = 128;
        if (ms := maskOpt) {
            if (ms.len > 0) { prefixLen = std.fmt.parseInt(i32, ms, 10) catch return error.InvalidMask; }
        } else if (slashIdx := std.mem.indexOfScalar(u8, net, '/')) {
            prefixLen = std.fmt.parseInt(i32, net[slashIdx + 1 ..], 10) catch return error.InvalidMask;
            net = net[0..slashIdx];
        }
        if (prefixLen < 0 || prefixLen > 128) { return error.InvalidMask; }

        const bitmask: u32 = @as(u32, @intCast(prefixLen));
        const maskBigint = ipv6MaskFromBits(bitmask);
        const netBigint = (ip6bigint(net) catch return error.InvalidNetAddress) & maskBigint;
        const hostBits: u32 = 128 - bitmask;
        const size: f64 = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(hostBits)));

        const base = try bigint2ip6(allocator, netBigint);
        errdefer { unsafe { allocator.free(base); } }
        const mask = try bigint2ip6(allocator, maskBigint);
        errdefer { unsafe { allocator.free(mask); } }
        const hostmask = try bigint2ip6(allocator, (~maskBigint) & MAX_IPV6);
        errdefer { unsafe { allocator.free(hostmask); } }
        const first = try unsafe { allocator.dupe(u8, base) };
        errdefer { unsafe { allocator.free(first); } }
        const lastAddr: u128 = if (hostBits == 128) MAX_IPV6 else netBigint + ((@as(u128, 1) << @as(u7, @intCast(hostBits))) - 1);
        const last = try bigint2ip6(allocator, lastAddr);

        return Netmask6Impl{
            .bitmask = bitmask, .maskBigint = maskBigint, .netBigint = netBigint, .size = size,
            .base = base, .mask = mask, .hostmask = hostmask, .first = first, .last = last, .broadcast = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.base); }
        unsafe { allocator.free(_.mask); }
        unsafe { allocator.free(_.hostmask); }
        unsafe { allocator.free(_.first); }
        unsafe { allocator.free(_.last); }
    }

    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        if (std.mem.indexOfScalar(u8, ip, '/') != null) {
            let sub = try Netmask6Impl.init(allocator, ip, null);
            defer sub.deinit(allocator);
            return try _.containsBlock(&sub);
        }
        return ((try ip6bigint(ip)) & _.maskBigint) == _.netBigint;
    }

    pub fn containsBlock(other: *const Netmask6Impl) -> !bool {
        return (((try ip6bigint(other.base)) & _.maskBigint) == _.netBigint)
            && (((try ip6bigint(other.last)) & _.maskBigint) == _.netBigint);
    }

    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask6Impl {
        const hostBits: u32 = 128 - _.bitmask;
        const step: u128 = if (hostBits == 128) 0 else (@as(u128, 1) << @as(u7, @intCast(hostBits)));
        const nextBase: u128 = if (count >= 0) _.netBigint +% (step *% @as(u128, @intCast(count)))
            else _.netBigint -% (step *% @as(u128, @intCast(-count)));
        const nextStr = try bigint2ip6(allocator, nextBase);
        defer { unsafe { allocator.free(nextStr); } }
        let bitsBuf: [4]u8 = undefined;
        const bitsStr = std.fmt.bufPrint(&bitsBuf, "{d}", .{_.bitmask}) catch unreachable;
        return try Netmask6Impl.init(allocator, nextStr, bitsStr);
    }

    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        const hostBits: u32 = 128 - _.bitmask;
        const lastAddr: u128 = if (hostBits == 128) MAX_IPV6 else _.netBigint + ((@as(u128, 1) << @as(u7, @intCast(hostBits))) - 1);
        let addr: u128 = _.netBigint;
        let index: usize = 0;
        while (true) {
            const ipStr = try bigint2ip6(allocator, addr);
            defer { unsafe { allocator.free(ipStr); } }
            cb(ipStr, @as(u64, @truncate(addr)), index);
            if (addr == lastAddr) { break; }
            index += 1;
            addr += 1;
        }
    }

    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}/{d}", .{ _.base, _.bitmask });
    }
}

pub struct Netmask {
    pub isIPv6: bool,
    pub base: []const u8,
    pub mask: []const u8,
    pub hostmask: []const u8,
    pub bitmask: u32,
    pub maskLong: u32,
    pub netLong: u32,
    pub size: f64,
    pub first: []const u8,
    pub last: []const u8,
    pub broadcast: ([]const u8)?,
    impl4: (Netmask4Impl)?,
    impl6: (Netmask6Impl)?,

    static fn fromV4(v4: Netmask4Impl) -> Netmask {
        return Netmask{
            .isIPv6 = false, .base = v4.base, .mask = v4.mask, .hostmask = v4.hostmask,
            .bitmask = v4.bitmask, .maskLong = v4.maskLong, .netLong = v4.netLong,
            .size = @as(f64, @floatFromInt(v4.size)), .first = v4.first, .last = v4.last,
            .broadcast = if (v4.broadcast != null) v4.broadcast.? else null, .impl4 = v4, .impl6 = null,
        };
    }

    static fn fromV6(v6: Netmask6Impl) -> Netmask {
        return Netmask{
            .isIPv6 = true, .base = v6.base, .mask = v6.mask, .hostmask = v6.hostmask,
            .bitmask = v6.bitmask, .maskLong = 0, .netLong = 0, .size = v6.size,
            .first = v6.first, .last = v6.last, .broadcast = null, .impl4 = null, .impl6 = v6,
        };
    }

    pub static fn init(allocator: std.mem.Allocator, net: []const u8, maskOpt: ([]const u8)?) -> !Netmask {
        if (net.len == 0) { return error.MissingNetParameter; }
        const slashOpt = std.mem.indexOfScalar(u8, net, '/');
        const addrPart = if (slashOpt != null) net[0..slashOpt.?] else net;
        if (std.mem.indexOfScalar(u8, addrPart, ':') != null) {
            return Netmask.fromV6(try Netmask6Impl.init(allocator, net, maskOpt));
        }
        return Netmask.fromV4(try Netmask4Impl.init(allocator, net, maskOpt));
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.impl4 != null) { _.impl4.?.deinit(allocator); }
        if (_.impl6 != null) { _.impl6.?.deinit(allocator); }
    }

    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        return if (_.isIPv6) try _.impl6.?.contains(allocator, ip) else try _.impl4.?.contains(allocator, ip);
    }

    pub fn containsNetmask(other: *const Netmask) -> !bool {
        if (_.isIPv6 != other.isIPv6) { return false; }
        return if (_.isIPv6) try _.impl6.?.containsBlock(&other.impl6.?) else try _.impl4.?.containsBlock(&other.impl4.?);
    }

    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask {
        return if (_.isIPv6) Netmask.fromV6(try _.impl6.?.next(allocator, count))
            else Netmask.fromV4(try _.impl4.?.next(allocator, count));
    }

    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        if (_.isIPv6) { try _.impl6.?.forEach(allocator, cb); }
        else { try _.impl4.?.forEach(allocator, cb); }
    }

    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        return if (_.isIPv6) try _.impl6.?.toString(allocator) else try _.impl4.?.toString(allocator);
    }
}
