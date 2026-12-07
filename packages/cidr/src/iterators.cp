// Double-ended address, Inet, and subnet iterators for IPv4 & IPv6
// Mirrors crates.io/cidr@0.3.2 src/inet_iterator.rs
const std = @import("std");
import {
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    v4PrefixMask,
    v4HostMask,
    v6PrefixMask,
    v6HostMask,
} from "./address.cp";

/// Double-ended iterator over raw `Ipv4Addr` hosts within a network `[start..=end]`.
pub struct Ipv4AddressIterator {
    cur: u32,
    end: u32,
    done: bool,

    pub static fn init(first: Ipv4Addr, last: Ipv4Addr) -> Ipv4AddressIterator {
        const s = first.toBits();
        const e = last.toBits();
        return Ipv4AddressIterator {
            cur: s,
            end: e,
            done: s > e,
        };
    }

    pub static fn empty() -> Ipv4AddressIterator {
        return Ipv4AddressIterator {
            cur: 0,
            end: 0,
            done: true,
        };
    }

    pub fn isEmpty() -> bool {
        return _.done;
    }

    /// Number of remaining addresses in this iterator (exact `u64`, handles `/0` = 2^32).
    pub fn remaining() -> u64 {
        if (_.done) return 0;
        return @as(u64, _.end) - @as(u64, _.cur) + 1;
    }

    /// Yield the next address from the front.
    pub fn next(*_) -> Ipv4Addr? {
        if (_.done) return null;
        const val = _.cur;
        if (_.cur == _.end) {
            _.done = true;
        } else {
            _.cur += 1;
        }
        return Ipv4Addr.fromBits(val);
    }

    /// Yield the next address from the back (double-ended).
    pub fn nextBack(*_) -> Ipv4Addr? {
        if (_.done) return null;
        const val = _.end;
        if (_.end == _.cur) {
            _.done = true;
        } else {
            _.end -= 1;
        }
        return Ipv4Addr.fromBits(val);
    }

    /// Skip `n` addresses and return the `n`-th (0-indexed) address in O(1).
    pub fn nth(*_, n: u64) -> Ipv4Addr? {
        if (_.done or n >= _.remaining()) {
            _.done = true;
            return null;
        }
        const target: u32 = @intCast(@as(u64, _.cur) + n);
        if (target == _.end) {
            _.done = true;
        } else {
            _.cur = target + 1;
        }
        return Ipv4Addr.fromBits(target);
    }
}

/// Double-ended iterator over raw `Ipv6Addr` hosts within a network `[start..=end]`.
pub struct Ipv6AddressIterator {
    cur: u128,
    end: u128,
    done: bool,

    pub static fn init(first: Ipv6Addr, last: Ipv6Addr) -> Ipv6AddressIterator {
        const s = first.toBits();
        const e = last.toBits();
        return Ipv6AddressIterator {
            cur: s,
            end: e,
            done: s > e,
        };
    }

    pub static fn empty() -> Ipv6AddressIterator {
        return Ipv6AddressIterator {
            cur: 0,
            end: 0,
            done: true,
        };
    }

    pub fn isEmpty() -> bool {
        return _.done;
    }

    /// Exact remaining count if it fits in `u128` (returns `null` for full `/0` = 2^128).
    pub fn remaining() -> u128? {
        if (_.done) return 0;
        const diff = _.end - _.cur;
        if (diff == std.math.maxInt(u128)) return null;
        return diff + 1;
    }

    /// Yield the next IPv6 address from the front.
    pub fn next(*_) -> Ipv6Addr? {
        if (_.done) return null;
        const val = _.cur;
        if (_.cur == _.end) {
            _.done = true;
        } else {
            _.cur += 1;
        }
        return Ipv6Addr.fromBits(val);
    }

    /// Yield the next IPv6 address from the back (double-ended).
    pub fn nextBack(*_) -> Ipv6Addr? {
        if (_.done) return null;
        const val = _.end;
        if (_.end == _.cur) {
            _.done = true;
        } else {
            _.end -= 1;
        }
        return Ipv6Addr.fromBits(val);
    }

    /// Skip `n` addresses and return the `n`-th (0-indexed) address in O(1).
    pub fn nth(*_, n: u128) -> Ipv6Addr? {
        if (_.done) return null;
        const diff = _.end - _.cur;
        if (n > diff) {
            _.done = true;
            return null;
        }
        const target = _.cur + n;
        if (target == _.end) {
            _.done = true;
        } else {
            _.cur = target + 1;
        }
        return Ipv6Addr.fromBits(target);
    }
}

/// Combined IPv4/IPv6 double-ended address iterator (mirrors `InetAddressIterator<IpAddr>`).
pub const IpAddressIterator = union(enum) {
    V4: Ipv4AddressIterator,
    V6: Ipv6AddressIterator,

    pub fn isEmpty() -> bool {
        return switch (_.*) {
            .V4 => |it| it.isEmpty(),
            .V6 => |it| it.isEmpty(),
        };
    }

    pub fn next(*_) -> IpAddr? {
        return switch (_.*) {
            .V4 => |*it| blk: {
                if (a := it.next()) break :blk IpAddr { .V4 = a };
                break :blk null;
            },
            .V6 => |*it| blk: {
                if (a := it.next()) break :blk IpAddr { .V6 = a };
                break :blk null;
            },
        };
    }

    pub fn nextBack(*_) -> IpAddr? {
        return switch (_.*) {
            .V4 => |*it| blk: {
                if (a := it.nextBack()) break :blk IpAddr { .V4 = a };
                break :blk null;
            },
            .V6 => |*it| blk: {
                if (a := it.nextBack()) break :blk IpAddr { .V6 = a };
                break :blk null;
            },
        };
    }
};

/// Generic `InetIterator` yielding `(addr, network_length)` pairs for IPv4.
pub struct Ipv4HostEntry {
    address: Ipv4Addr,
    network_length: u8,
}

pub struct Ipv4InetIterator {
    addrs: Ipv4AddressIterator,
    network_length: u8,

    pub static fn init(first: Ipv4Addr, last: Ipv4Addr, network_length: u8) -> Ipv4InetIterator {
        return Ipv4InetIterator {
            addrs: Ipv4AddressIterator.init(first, last),
            network_length: network_length,
        };
    }

    pub fn isEmpty() -> bool {
        return _.addrs.isEmpty();
    }

    pub fn remaining() -> u64 {
        return _.addrs.remaining();
    }

    pub fn addresses() -> Ipv4AddressIterator {
        return _.addrs;
    }

    pub fn next(*_) -> Ipv4HostEntry? {
        if (a := _.addrs.next()) {
            return Ipv4HostEntry {
                address: a,
                network_length: _.network_length,
            };
        }
        return null;
    }

    pub fn nextBack(*_) -> Ipv4HostEntry? {
        if (a := _.addrs.nextBack()) {
            return Ipv4HostEntry {
                address: a,
                network_length: _.network_length,
            };
        }
        return null;
    }
}

/// Generic `InetIterator` yielding `(addr, network_length)` pairs for IPv6.
pub struct Ipv6HostEntry {
    address: Ipv6Addr,
    network_length: u8,
}

pub struct Ipv6InetIterator {
    addrs: Ipv6AddressIterator,
    network_length: u8,

    pub static fn init(first: Ipv6Addr, last: Ipv6Addr, network_length: u8) -> Ipv6InetIterator {
        return Ipv6InetIterator {
            addrs: Ipv6AddressIterator.init(first, last),
            network_length: network_length,
        };
    }

    pub fn isEmpty() -> bool {
        return _.addrs.isEmpty();
    }

    pub fn remaining() -> u128? {
        return _.addrs.remaining();
    }

    pub fn addresses() -> Ipv6AddressIterator {
        return _.addrs;
    }

    pub fn next(*_) -> Ipv6HostEntry? {
        if (a := _.addrs.next()) {
            return Ipv6HostEntry {
                address: a,
                network_length: _.network_length,
            };
        }
        return null;
    }

    pub fn nextBack(*_) -> Ipv6HostEntry? {
        if (a := _.addrs.nextBack()) {
            return Ipv6HostEntry {
                address: a,
                network_length: _.network_length,
            };
        }
        return null;
    }
}

/// Subnet entry yielded by subnet iterators.
pub struct Ipv4SubnetEntry {
    first_address: Ipv4Addr,
    network_length: u8,
}

/// Iterator over all `/sub_prefix` subnets contained inside an IPv4 CIDR block.
pub struct Ipv4SubnetIterator {
    cur: u32,
    end: u32,
    step: u64,
    sub_prefix: u8,
    done: bool,

    pub static fn init(first: Ipv4Addr, last: Ipv4Addr, sub_prefix: u8) -> Ipv4SubnetIterator {
        const s = first.toBits();
        const e = last.toBits();
        if (sub_prefix > 32 or s > e) {
            return Ipv4SubnetIterator {
                cur: 0,
                end: 0,
                step: 1,
                sub_prefix: sub_prefix,
                done: true,
            };
        }
        const host_bits: u6 = @intCast(32 - sub_prefix);
        const step_val: u64 = @as(u64, 1) << host_bits;
        return Ipv4SubnetIterator {
            cur: s & v4PrefixMask(sub_prefix),
            end: e & v4PrefixMask(sub_prefix),
            step: step_val,
            sub_prefix: sub_prefix,
            done: false,
        };
    }

    pub fn next(*_) -> Ipv4SubnetEntry? {
        if (_.done) return null;
        const val = _.cur;
        if (_.cur == _.end) {
            _.done = true;
        } else {
            const next_val = @as(u64, _.cur) + _.step;
            if (next_val > @as(u64, _.end)) {
                _.done = true;
            } else {
                _.cur = @intCast(next_val);
            }
        }
        return Ipv4SubnetEntry {
            first_address: Ipv4Addr.fromBits(val),
            network_length: _.sub_prefix,
        };
    }

    pub fn remaining() -> u64 {
        if (_.done) return 0;
        return ((@as(u64, _.end) - @as(u64, _.cur)) / _.step) + 1;
    }
}

/// Subnet entry yielded by IPv6 subnet iterator.
pub struct Ipv6SubnetEntry {
    first_address: Ipv6Addr,
    network_length: u8,
}

/// Iterator over all `/sub_prefix` subnets contained inside an IPv6 CIDR block.
pub struct Ipv6SubnetIterator {
    cur: u128,
    end: u128,
    step: u128,
    sub_prefix: u8,
    done: bool,

    pub static fn init(first: Ipv6Addr, last: Ipv6Addr, sub_prefix: u8) -> Ipv6SubnetIterator {
        const s = first.toBits();
        const e = last.toBits();
        if (sub_prefix > 128 or s > e) {
            return Ipv6SubnetIterator {
                cur: 0,
                end: 0,
                step: 1,
                sub_prefix: sub_prefix,
                done: true,
            };
        }
        if (sub_prefix == 0) {
            return Ipv6SubnetIterator {
                cur: 0,
                end: 0,
                step: 0,
                sub_prefix: 0,
                done: false,
            };
        }
        const host_bits: u7 = @intCast(128 - sub_prefix);
        const step_val: u128 = @as(u128, 1) << host_bits;
        return Ipv6SubnetIterator {
            cur: s & v6PrefixMask(sub_prefix),
            end: e & v6PrefixMask(sub_prefix),
            step: step_val,
            sub_prefix: sub_prefix,
            done: false,
        };
    }

    pub fn next(*_) -> Ipv6SubnetEntry? {
        if (_.done) return null;
        const val = _.cur;
        if (_.cur == _.end or _.step == 0) {
            _.done = true;
        } else {
            const res = @addWithOverflow(_.cur, _.step);
            if (res[1] != 0 or res[0] > _.end) {
                _.done = true;
            } else {
                _.cur = res[0];
            }
        }
        return Ipv6SubnetEntry {
            first_address: Ipv6Addr.fromBits(val),
            network_length: _.sub_prefix,
        };
    }
}
