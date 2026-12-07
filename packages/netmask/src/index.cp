// Source: npm/netmask@2.1.2 (https://github.com/rs/node-netmask, MIT) | Upstream LOC: 444 -> CP LOC: 882 (198.6%)

const std = @import("std");

/// Maximum 128-bit IPv6 integer value (`(1 << 128) - 1`).
pub const MAX_IPV6: u128 = (@as(u128, 0xFFFFFFFFFFFFFFFF) << 64) | @as(u128, 0xFFFFFFFFFFFFFFFF);

/// Convert a 32-bit unsigned IPv4 integer into dotted-quad notation (e.g. `"192.168.1.1"`).
/// Mirrors `long2ip(long)` from `netmask@2.1.2`.
pub fn long2ip(allocator: std.mem.Allocator, longVal: u32) -> ![]u8 {
    const a: u32 = (longVal >> 24) & 0xff;
    const b: u32 = (longVal >> 16) & 0xff;
    const c: u32 = (longVal >> 8) & 0xff;
    const d: u32 = longVal & 0xff;
    return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{ a, b, c, d });
}

struct ParsedNum {
    val: u64,
    consumed: usize,
}

/// Parse a decimal, octal (`0...`), or hexadecimal (`0x...`) IPv4 octet/part.
fn parseNum(s: []const u8) -> !ParsedNum {
    let n: u64 = 0;
    let base: u64 = 10;
    let dmax: u8 = '9';
    let i: usize = 0;

    if (s.len > 1 && s[0] == '0') {
        if (s[1] == 'x' || s[1] == 'X') {
            i += 2;
            base = 16;
        } else if (s[1] >= '0' && s[1] <= '9') {
            i += 1;
            base = 8;
            dmax = '7';
        }
    }

    const start = i;
    while (i < s.len) {
        const ch = s[i];
        if (ch >= '0' && ch <= dmax) {
            n = n * base + @as(u64, ch - '0');
        } else if (base == 16) {
            if (ch >= 'a' && ch <= 'f') {
                n = n * base + @as(u64, 10 + (ch - 'a'));
            } else if (ch >= 'A' && ch <= 'F') {
                n = n * base + @as(u64, 10 + (ch - 'A'));
            } else {
                break;
            }
        } else {
            break;
        }

        if (n > 0xFFFFFFFF) {
            return error.OctetTooLarge;
        }
        i += 1;
    }

    if (i == start) {
        return error.EmptyOctet;
    }

    return ParsedNum{
        .val = n,
        .consumed = i,
    };
}

/// Parse an IPv4 address string (1 to 4 parts, decimal/octal/hex) into an unsigned 32-bit integer.
/// Mirrors `ip2long(ip)` from `netmask@2.1.2`.
pub fn ip2long(ip: []const u8) -> !u32 {
    let parts: [4]u64 = [0; 4];
    let count: usize = 0;
    let rest = ip;

    let i: usize = 0;
    while (i <= 3) {
        if (rest.len == 0) {
            break;
        }
        if (i > 0) {
            if (rest[0] != '.') {
                return error.InvalidIP;
            }
            rest = rest[1..];
        }
        const parsed = parseNum(rest) catch {
            return error.InvalidIP;
        };
        rest = rest[parsed.consumed..];
        parts[count] = parsed.val;
        count += 1;
        i += 1;
    }

    if (rest.len != 0) {
        return error.InvalidIP;
    }

    if (count == 1) {
        if (parts[0] > 0xFFFFFFFF) {
            return error.InvalidIP;
        }
        return @as(u32, @intCast(parts[0]));
    }
    if (count == 2) {
        if (parts[0] > 0xFF || parts[1] > 0xFFFFFF) {
            return error.InvalidIP;
        }
        return @as(u32, @intCast((parts[0] << 24) | parts[1]));
    }
    if (count == 3) {
        if (parts[0] > 0xFF || parts[1] > 0xFF || parts[2] > 0xFFFF) {
            return error.InvalidIP;
        }
        return @as(u32, @intCast((parts[0] << 24) | (parts[1] << 16) | parts[2]));
    }
    if (count == 4) {
        if (parts[0] > 0xFF || parts[1] > 0xFF || parts[2] > 0xFF || parts[3] > 0xFF) {
            return error.InvalidIP;
        }
        return @as(u32, @intCast((parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3]));
    }
    return error.InvalidIP;
}

fn parseHexGroup(g: []const u8) -> !u16 {
    if (g.len == 0 || g.len > 4) {
        return error.InvalidIPv6;
    }
    let val: u32 = 0;
    let i: usize = 0;
    while (i < g.len) {
        const ch = g[i];
        let digit: u32 = 0;
        if (ch >= '0' && ch <= '9') {
            digit = @as(u32, ch - '0');
        } else if (ch >= 'a' && ch <= 'f') {
            digit = @as(u32, 10 + (ch - 'a'));
        } else if (ch >= 'A' && ch <= 'F') {
            digit = @as(u32, 10 + (ch - 'A'));
        } else {
            return error.InvalidIPv6;
        }
        val = (val << 4) | digit;
        i += 1;
    }
    if (val > 0xffff) {
        return error.InvalidIPv6;
    }
    return @as(u16, @intCast(val));
}

fn parseIPv6Pure(ip: []const u8) -> !u128 {
    let groups: [8]u16 = [0; 8];

    const doubleColon = std.mem.indexOf(u8, ip, "::");
    if (dcIdx := doubleColon) {
        const left = ip[0..dcIdx];
        const right = ip[dcIdx + 2 ..];

        // Reject second "::"
        if (std.mem.indexOf(u8, right, "::") != null) {
            return error.InvalidIPv6;
        }

        let leftVals: [8]u16 = [0; 8];
        let leftCount: usize = 0;
        if (left.len > 0) {
            let it = std.mem.splitScalar(u8, left, ':');
            while (part := it.next()) {
                if (leftCount >= 8) {
                    return error.InvalidIPv6;
                }
                leftVals[leftCount] = try parseHexGroup(part);
                leftCount += 1;
            }
        }

        let rightVals: [8]u16 = [0; 8];
        let rightCount: usize = 0;
        if (right.len > 0) {
            let it = std.mem.splitScalar(u8, right, ':');
            while (part := it.next()) {
                if (rightCount >= 8) {
                    return error.InvalidIPv6;
                }
                rightVals[rightCount] = try parseHexGroup(part);
                rightCount += 1;
            }
        }

        if (leftCount + rightCount > 8) {
            return error.InvalidIPv6;
        }

        const missing = 8 - leftCount - rightCount;
        let idx: usize = 0;
        let li: usize = 0;
        while (li < leftCount) {
            groups[idx] = leftVals[li];
            idx += 1;
            li += 1;
        }
        idx += missing;
        let ri: usize = 0;
        while (ri < rightCount) {
            groups[idx] = rightVals[ri];
            idx += 1;
            ri += 1;
        }
    } else {
        let count: usize = 0;
        let it = std.mem.splitScalar(u8, ip, ':');
        while (part := it.next()) {
            if (count >= 8) {
                return error.InvalidIPv6;
            }
            groups[count] = try parseHexGroup(part);
            count += 1;
        }
        if (count != 8) {
            return error.InvalidIPv6;
        }
    }

    let result: u128 = 0;
    let i: usize = 0;
    while (i < 8) {
        result = (result << 16) | @as(u128, groups[i]);
        i += 1;
    }
    return result;
}

/// Parse an IPv6 address string (including optional zone ID `%eth0` and IPv4-mapped `::ffff:192.168.1.1`)
/// into a 128-bit unsigned integer. Mirrors `ip6bigint(ip)` from `netmask@2.1.2`.
pub fn ip6bigint(ipInput: []const u8) -> !u128 {
    let ip = ipInput;
    // Strip zone ID (e.g. %eth0)
    if (zoneIdx := std.mem.indexOfScalar(u8, ip, '%')) {
        ip = ip[0..zoneIdx];
    }

    // Handle mixed IPv4-mapped (e.g. ::ffff:192.168.1.1)
    if (lastColon := std.mem.lastIndexOfScalar(u8, ip, ':')) {
        const tail = ip[lastColon + 1 ..];
        if (std.mem.indexOfScalar(u8, tail, '.') != null) {
            const ipv4Long = try ip2long(tail);
            // Replace trailing IPv4 part with "0:0" and parse prefix
            let prefixBuf: [64]u8 = [0; 64];
            const prefixLen = lastColon + 1;
            if (prefixLen + 3 > prefixBuf.len) {
                return error.InvalidIPv6;
            }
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

/// Format a 128-bit unsigned integer as a canonical RFC 5952 compressed IPv6 string.
/// Mirrors `bigint2ip6(n)` from `netmask@2.1.2`.
pub fn bigint2ip6(allocator: std.mem.Allocator, nInput: u128) -> ![]u8 {
    let n = nInput;
    let groups: [8]u16 = [0; 8];
    let idx: usize = 8;
    while (idx > 0) {
        idx -= 1;
        groups[idx] = @as(u16, @intCast(n & 0xffff));
        n >>= 16;
    }

    // RFC 5952: find longest run of consecutive zero groups (length >= 2)
    let bestStart: i32 = -1;
    let bestLen: usize = 0;
    let curStart: i32 = -1;
    let curLen: usize = 0;

    let i: usize = 0;
    while (i < 8) {
        if (groups[i] == 0) {
            if (curStart == -1) {
                curStart = @as(i32, @intCast(i));
                curLen = 1;
            } else {
                curLen += 1;
            }
        } else {
            if (curLen > bestLen && curLen >= 2) {
                bestStart = curStart;
                bestLen = curLen;
            }
            curStart = -1;
            curLen = 0;
        }
        i += 1;
    }
    if (curLen > bestLen && curLen >= 2) {
        bestStart = curStart;
        bestLen = curLen;
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    if (bestStart != -1 && @as(usize, @intCast(bestStart)) + bestLen == 8 && bestStart > 0) {
        const bStart: usize = @as(usize, @intCast(bestStart));
        let k: usize = 0;
        while (k < bStart) {
            if (k > 0) {
                try out.append(allocator, ':');
            }
            const seg = try std.fmt.allocPrint(allocator, "{x}", .{groups[k]});
            defer allocator.free(seg);
            try out.appendSlice(allocator, seg);
            k += 1;
        }
        try out.appendSlice(allocator, "::");
    } else if (bestStart == 0) {
        try out.appendSlice(allocator, "::");
        let k: usize = bestLen;
        while (k < 8) {
            if (k > bestLen) {
                try out.append(allocator, ':');
            }
            const seg = try std.fmt.allocPrint(allocator, "{x}", .{groups[k]});
            defer allocator.free(seg);
            try out.appendSlice(allocator, seg);
            k += 1;
        }
    } else if (bestStart > 0) {
        const bStart: usize = @as(usize, @intCast(bestStart));
        let k: usize = 0;
        while (k < bStart) {
            if (k > 0) {
                try out.append(allocator, ':');
            }
            const seg = try std.fmt.allocPrint(allocator, "{x}", .{groups[k]});
            defer allocator.free(seg);
            try out.appendSlice(allocator, seg);
            k += 1;
        }
        try out.appendSlice(allocator, "::");
        let m: usize = bStart + bestLen;
        while (m < 8) {
            if (m > bStart + bestLen) {
                try out.append(allocator, ':');
            }
            const seg = try std.fmt.allocPrint(allocator, "{x}", .{groups[m]});
            defer allocator.free(seg);
            try out.appendSlice(allocator, seg);
            m += 1;
        }
    } else {
        let k: usize = 0;
        while (k < 8) {
            if (k > 0) {
                try out.append(allocator, ':');
            }
            const seg = try std.fmt.allocPrint(allocator, "{x}", .{groups[k]});
            defer allocator.free(seg);
            try out.appendSlice(allocator, seg);
            k += 1;
        }
    }

    return try out.toOwnedSlice(allocator);
}

fn countDots(s: []const u8) -> usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '.') {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn ipv4MaskFromBits(bits: u32) -> u32 {
    if (bits == 0) {
        return 0;
    }
    if (bits >= 32) {
        return 0xFFFFFFFF;
    }
    const shift: u5 = @as(u5, @intCast(32 - bits));
    return @as(u32, 0xFFFFFFFF) << shift;
}

fn ipv6MaskFromBits(bits: u32) -> u128 {
    if (bits == 0) {
        return 0;
    }
    if (bits >= 128) {
        return MAX_IPV6;
    }
    const shift: u7 = @as(u7, @intCast(128 - bits));
    return (MAX_IPV6 >> shift) << shift;
}

/// Callback type for `forEach` iteration over IPv4 or IPv6 block addresses.
pub type ForEachCallback = fn([]const u8, u64, usize) -> void;

/// IPv4 network block implementation.
/// Mirrors `Netmask4Impl` from `netmask@2.1.2`.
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
        if (netInput.len == 0) {
            return error.MissingNetParameter;
        }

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
                maskLong = ip2long(ms) catch {
                    return error.InvalidMask;
                };
                let found = false;
                let i: i32 = 32;
                while (i >= 0) {
                    const ui: u32 = @as(u32, @intCast(i));
                    if (maskLong == ipv4MaskFromBits(ui)) {
                        bitmask = ui;
                        found = true;
                        break;
                    }
                    i -= 1;
                }
                if (!found) {
                    return error.InvalidMask;
                }
            } else {
                const parsedBits = std.fmt.parseInt(i32, ms, 10) catch {
                    return error.InvalidMask;
                };
                if (parsedBits < 0 || parsedBits > 32) {
                    return error.InvalidMask;
                }
                bitmask = @as(u32, @intCast(parsedBits));
                maskLong = ipv4MaskFromBits(bitmask);
            }
        }

        const parsedNet = ip2long(net) catch {
            return error.InvalidNetAddress;
        };
        const netLong: u32 = parsedNet & maskLong;
        const size: u64 = @as(u64, 1) << @as(u6, @intCast(32 - bitmask));

        const base = try long2ip(allocator, netLong);
        errdefer allocator.free(base);
        const mask = try long2ip(allocator, maskLong);
        errdefer allocator.free(mask);
        const hostmask = try long2ip(allocator, ~maskLong);
        errdefer allocator.free(hostmask);

        const first = if (bitmask <= 30)
            try long2ip(allocator, netLong +% 1)
        else
            try allocator.dupe(u8, base);
        errdefer allocator.free(first);

        const lastLong: u32 = if (bitmask <= 30)
            @as(u32, @truncate(@as(u64, netLong) + size - 2))
        else
            @as(u32, @truncate(@as(u64, netLong) + size - 1));
        const last = try long2ip(allocator, lastLong);
        errdefer allocator.free(last);

        let broadcast: ([]u8)? = null;
        if (bitmask <= 30) {
            const bcastLong: u32 = @as(u32, @truncate(@as(u64, netLong) + size - 1));
            broadcast = try long2ip(allocator, bcastLong);
        }

        return Netmask4Impl{
            .maskLong = maskLong,
            .bitmask = bitmask,
            .netLong = netLong,
            .size = size,
            .base = base,
            .mask = mask,
            .hostmask = hostmask,
            .first = first,
            .last = last,
            .broadcast = broadcast,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.base);
        allocator.free(_.mask);
        allocator.free(_.hostmask);
        allocator.free(_.first);
        allocator.free(_.last);
        if (b := _.broadcast) {
            allocator.free(b);
        }
    }

    /// Returns true if `ip` (plain IPv4, shorthand IPv4, or CIDR block) is contained in this block.
    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        const hasSlash = std.mem.indexOfScalar(u8, ip, '/') != null;
        if (hasSlash || countDots(ip) != 3) {
            let sub = try Netmask4Impl.init(allocator, ip, null);
            defer sub.deinit(allocator);
            return try _.containsBlock(&sub);
        }
        const addr = try ip2long(ip);
        return (addr & _.maskLong) == (_.netLong & _.maskLong);
    }

    /// Returns true if another `Netmask4Impl` block is completely contained within this block.
    pub fn containsBlock(other: *const Netmask4Impl) -> !bool {
        const endIp: []const u8 = if (other.broadcast != null) other.broadcast.? else other.last;
        const baseOk = ((try ip2long(other.base)) & _.maskLong) == (_.netLong & _.maskLong);
        const endOk = ((try ip2long(endIp)) & _.maskLong) == (_.netLong & _.maskLong);
        return baseOk && endOk;
    }

    /// Returns the next adjacent network block of the same size (shifted by `count` blocks).
    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask4Impl {
        const offset: i64 = @as(i64, @intCast(_.size)) * count;
        const nextVal: i64 = @as(i64, @intCast(_.netLong)) + offset;
        const nextIp = try long2ip(allocator, @as(u32, @truncate(@as(u64, @bitCast(nextVal)))));
        defer allocator.free(nextIp);
        return try Netmask4Impl.init(allocator, nextIp, _.mask);
    }

    /// Iterate over every usable host IP from `first` through `last`.
    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        let cur: u64 = @as(u64, try ip2long(_.first));
        const end: u64 = @as(u64, try ip2long(_.last));
        let index: usize = 0;
        while (cur <= end) {
            const ipStr = try long2ip(allocator, @as(u32, @truncate(cur)));
            defer allocator.free(ipStr);
            cb(ipStr, cur, index);
            index += 1;
            cur += 1;
        }
    }

    /// Format as CIDR notation `"<base>/<bitmask>"`.
    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}/{d}", .{ _.base, _.bitmask });
    }
}

/// IPv6 network block implementation.
/// Mirrors `Netmask6Impl` from `netmask@2.1.2`.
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
        if (netInput.len == 0) {
            return error.MissingNetParameter;
        }

        let net = netInput;
        let prefixLen: i32 = 128;

        if (ms := maskOpt) {
            if (ms.len > 0) {
                prefixLen = std.fmt.parseInt(i32, ms, 10) catch {
                    return error.InvalidMask;
                };
            }
        } else {
            if (slashIdx := std.mem.indexOfScalar(u8, net, '/')) {
                prefixLen = std.fmt.parseInt(i32, net[slashIdx + 1 ..], 10) catch {
                    return error.InvalidMask;
                };
                net = net[0..slashIdx];
            } else {
                prefixLen = 128;
            }
        }

        if (prefixLen < 0 || prefixLen > 128) {
            return error.InvalidMask;
        }

        const bitmask: u32 = @as(u32, @intCast(prefixLen));
        const maskBigint = ipv6MaskFromBits(bitmask);
        const parsedNet = ip6bigint(net) catch {
            return error.InvalidNetAddress;
        };
        const netBigint = parsedNet & maskBigint;

        const hostBits: u32 = 128 - bitmask;
        const size: f64 = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(hostBits)));

        const base = try bigint2ip6(allocator, netBigint);
        errdefer allocator.free(base);
        const mask = try bigint2ip6(allocator, maskBigint);
        errdefer allocator.free(mask);
        const hostmask = try bigint2ip6(allocator, (~maskBigint) & MAX_IPV6);
        errdefer allocator.free(hostmask);
        const first = try allocator.dupe(u8, base);
        errdefer allocator.free(first);

        const lastAddr: u128 = if (hostBits == 128)
            MAX_IPV6
        else
            netBigint + ((@as(u128, 1) << @as(u7, @intCast(hostBits))) - 1);
        const last = try bigint2ip6(allocator, lastAddr);

        return Netmask6Impl{
            .bitmask = bitmask,
            .maskBigint = maskBigint,
            .netBigint = netBigint,
            .size = size,
            .base = base,
            .mask = mask,
            .hostmask = hostmask,
            .first = first,
            .last = last,
            .broadcast = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.base);
        allocator.free(_.mask);
        allocator.free(_.hostmask);
        allocator.free(_.first);
        allocator.free(_.last);
    }

    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        if (std.mem.indexOfScalar(u8, ip, '/') != null) {
            let sub = try Netmask6Impl.init(allocator, ip, null);
            defer sub.deinit(allocator);
            return try _.containsBlock(&sub);
        }
        const addr = try ip6bigint(ip);
        return (addr & _.maskBigint) == _.netBigint;
    }

    pub fn containsBlock(other: *const Netmask6Impl) -> !bool {
        const baseAddr = try ip6bigint(other.base);
        const lastAddr = try ip6bigint(other.last);
        return ((baseAddr & _.maskBigint) == _.netBigint) && ((lastAddr & _.maskBigint) == _.netBigint);
    }

    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask6Impl {
        const hostBits: u32 = 128 - _.bitmask;
        const step: u128 = if (hostBits == 128) 0 else (@as(u128, 1) << @as(u7, @intCast(hostBits)));
        let nextBase: u128 = _.netBigint;
        if (count >= 0) {
            nextBase = nextBase +% (step *% @as(u128, @intCast(count)));
        } else {
            nextBase = nextBase -% (step *% @as(u128, @intCast(-count)));
        }
        const nextStr = try bigint2ip6(allocator, nextBase);
        defer allocator.free(nextStr);
        const bitsStr = try std.fmt.allocPrint(allocator, "{d}", .{_.bitmask});
        defer allocator.free(bitsStr);
        return try Netmask6Impl.init(allocator, nextStr, bitsStr);
    }

    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        const hostBits: u32 = 128 - _.bitmask;
        const lastAddr: u128 = if (hostBits == 128)
            MAX_IPV6
        else
            _.netBigint + ((@as(u128, 1) << @as(u7, @intCast(hostBits))) - 1);
        let addr: u128 = _.netBigint;
        let index: usize = 0;
        while (true) {
            const ipStr = try bigint2ip6(allocator, addr);
            defer allocator.free(ipStr);
            cb(ipStr, @as(u64, @truncate(addr)), index);
            if (addr == lastAddr) {
                break;
            }
            index += 1;
            addr += 1;
        }
    }

    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}/{d}", .{ _.base, _.bitmask });
    }
}

/// Unified IPv4/IPv6 network block class.
/// Mirrors `Netmask` from `netmask@2.1.2`.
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

    /// Construct a `Netmask` from an IPv4 or IPv6 CIDR/address string and optional mask string.
    pub static fn init(allocator: std.mem.Allocator, net: []const u8, maskOpt: ([]const u8)?) -> !Netmask {
        if (net.len == 0) {
            return error.MissingNetParameter;
        }
        const slashOpt = std.mem.indexOfScalar(u8, net, '/');
        const addrPart = if (slashOpt != null) net[0..slashOpt.?] else net;
        if (std.mem.indexOfScalar(u8, addrPart, ':') != null) {
            const v6 = try Netmask6Impl.init(allocator, net, maskOpt);
            return Netmask{
                .isIPv6 = true,
                .base = v6.base,
                .mask = v6.mask,
                .hostmask = v6.hostmask,
                .bitmask = v6.bitmask,
                .maskLong = 0,
                .netLong = 0,
                .size = v6.size,
                .first = v6.first,
                .last = v6.last,
                .broadcast = null,
                .impl4 = null,
                .impl6 = v6,
            };
        } else {
            const v4 = try Netmask4Impl.init(allocator, net, maskOpt);
            const bcastSlice: ([]const u8)? = if (v4.broadcast != null) v4.broadcast.? else null;
            return Netmask{
                .isIPv6 = false,
                .base = v4.base,
                .mask = v4.mask,
                .hostmask = v4.hostmask,
                .bitmask = v4.bitmask,
                .maskLong = v4.maskLong,
                .netLong = v4.netLong,
                .size = @as(f64, @floatFromInt(v4.size)),
                .first = v4.first,
                .last = v4.last,
                .broadcast = bcastSlice,
                .impl4 = v4,
                .impl6 = null,
            };
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.impl4 != null) {
            _.impl4.?.deinit(allocator);
        }
        if (_.impl6 != null) {
            _.impl6.?.deinit(allocator);
        }
    }

    /// Check whether an IP string or CIDR string is contained in this network block.
    pub fn contains(allocator: std.mem.Allocator, ip: []const u8) -> !bool {
        if (_.isIPv6) {
            return try _.impl6.?.contains(allocator, ip);
        }
        return try _.impl4.?.contains(allocator, ip);
    }

    /// Check whether another `Netmask` block is completely contained in this block.
    pub fn containsNetmask(other: *const Netmask) -> !bool {
        if (_.isIPv6 != other.isIPv6) {
            return false;
        }
        if (_.isIPv6) {
            return try _.impl6.?.containsBlock(&other.impl6.?);
        }
        return try _.impl4.?.containsBlock(&other.impl4.?);
    }

    /// Return the next network block of the same size (offset by `count`, default 1).
    pub fn next(allocator: std.mem.Allocator, count: i64) -> !Netmask {
        if (_.isIPv6) {
            const nxt = try _.impl6.?.next(allocator, count);
            return Netmask{
                .isIPv6 = true,
                .base = nxt.base,
                .mask = nxt.mask,
                .hostmask = nxt.hostmask,
                .bitmask = nxt.bitmask,
                .maskLong = 0,
                .netLong = 0,
                .size = nxt.size,
                .first = nxt.first,
                .last = nxt.last,
                .broadcast = null,
                .impl4 = null,
                .impl6 = nxt,
            };
        }
        const nxt = try _.impl4.?.next(allocator, count);
        const bcastSlice: ([]const u8)? = if (nxt.broadcast != null) nxt.broadcast.? else null;
        return Netmask{
            .isIPv6 = false,
            .base = nxt.base,
            .mask = nxt.mask,
            .hostmask = nxt.hostmask,
            .bitmask = nxt.bitmask,
            .maskLong = nxt.maskLong,
            .netLong = nxt.netLong,
            .size = @as(f64, @floatFromInt(nxt.size)),
            .first = nxt.first,
            .last = nxt.last,
            .broadcast = bcastSlice,
            .impl4 = nxt,
            .impl6 = null,
        };
    }

    /// Iterate over every usable host address in this block.
    pub fn forEach(allocator: std.mem.Allocator, cb: ForEachCallback) -> !void {
        if (_.isIPv6) {
            try _.impl6.?.forEach(allocator, cb);
        } else {
            try _.impl4.?.forEach(allocator, cb);
        }
    }

    /// Return CIDR string representation (`"<base>/<bitmask>"`).
    pub fn toString(allocator: std.mem.Allocator) -> ![]u8 {
        if (_.isIPv6) {
            return try _.impl6.?.toString(allocator);
        }
        return try _.impl4.?.toString(allocator);
    }
}
