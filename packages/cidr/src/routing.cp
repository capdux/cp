// CIDR range decomposition, prefix aggregation, exclusion, and longest-prefix match
const std = @import("std");
import { Ipv4Addr, Ipv6Addr, v4HostMask, v6HostMask } from "./address.cp";
import { CidrError } from "./errors.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";
import { v4CidrAreSiblings, v6CidrAreSiblings } from "./bitstring.cp";

/// Decompose an inclusive IPv4 address range `[start..=end]` into the minimal exact
/// sequence of non-overlapping `Ipv4Cidr` blocks covering `[start..=end]`.
pub fn ipv4RangeToCidrs(alloc: std.mem.Allocator, start: Ipv4Addr, end: Ipv4Addr) -> CidrError![]Ipv4Cidr {
    let out: std.ArrayListUnmanaged(Ipv4Cidr) = .empty;
    errdefer out.deinit(alloc);

    let lo: u64 = start.toBits();
    const hi: u64 = end.toBits();
    if (lo > hi) {
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    while (lo <= hi) {
        // Max trailing zero bits of lo (alignment constraint)
        const max_align: u8 = if (lo == 0) 32 else @intCast(@ctz(@as(u32, @intCast(lo))));
        // Max block size that fits in (hi - lo + 1)
        const remaining: u64 = hi - lo + 1;
        const max_fit: u8 = @intCast(63 - @clz(remaining));
        const host_bits: u8 = if (max_align < max_fit) max_align else max_fit;
        const prefix_len: u8 = 32 - host_bits;

        const block = Ipv4Cidr.newUnchecked(Ipv4Addr.fromBits(@intCast(lo)), prefix_len);
        out.append(alloc, block) catch return CidrError.OutOfMemory;

        const step: u64 = @as(u64, 1) << @intCast(host_bits);
        lo += step;
    }

    return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

/// Decompose an inclusive IPv6 address range `[start..=end]` into the minimal exact
/// sequence of non-overlapping `Ipv6Cidr` blocks covering `[start..=end]`.
pub fn ipv6RangeToCidrs(alloc: std.mem.Allocator, start: Ipv6Addr, end: Ipv6Addr) -> CidrError![]Ipv6Cidr {
    let out: std.ArrayListUnmanaged(Ipv6Cidr) = .empty;
    errdefer out.deinit(alloc);

    let lo: u128 = start.toBits();
    const hi: u128 = end.toBits();
    if (lo > hi) {
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    if (lo == 0 and hi == std.math.maxInt(u128)) {
        out.append(alloc, Ipv6Cidr.ANY) catch return CidrError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    while (true) {
        const max_align: u8 = if (lo == 0) 128 else @intCast(@ctz(lo));
        const diff: u128 = hi - lo;
        const max_fit: u8 = if (diff == std.math.maxInt(u128))
            128
        else
            @intCast(127 - @clz(diff + 1));
        const host_bits: u8 = if (max_align < max_fit) max_align else max_fit;
        const prefix_len: u8 = 128 - host_bits;

        const block = Ipv6Cidr.newUnchecked(Ipv6Addr.fromBits(lo), prefix_len);
        out.append(alloc, block) catch return CidrError.OutOfMemory;

        if (host_bits == 128) break;
        const step: u128 = @as(u128, 1) << @intCast(host_bits);
        const add_res = @addWithOverflow(lo, step);
        if (add_res[1] != 0 or add_res[0] > hi) break;
        lo = add_res[0];
    }

    return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

fn v4CidrLessThan(_: void, a: Ipv4Cidr, b: Ipv4Cidr) -> bool {
    return a.order(b) == .lt;
}

fn v6CidrLessThan(_: void, a: Ipv6Cidr, b: Ipv6Cidr) -> bool {
    return a.order(b) == .lt;
}

/// Sort, deduplicate, and merge overlapping or adjacent sibling `Ipv4Cidr` blocks
/// into the minimal canonical sorted cover.
pub fn aggregateIpv4Cidrs(alloc: std.mem.Allocator, cidrs: []const Ipv4Cidr) -> CidrError![]Ipv4Cidr {
    if (cidrs.len == 0) {
        return unsafe { alloc.alloc(Ipv4Cidr, 0) } catch return CidrError.OutOfMemory;
    }

    let sorted = unsafe { alloc.dupe(Ipv4Cidr, cidrs) } catch return CidrError.OutOfMemory;
    defer { unsafe { alloc.free(sorted); } }
    std.mem.sort(Ipv4Cidr, sorted, {}, v4CidrLessThan);

    let stack: std.ArrayListUnmanaged(Ipv4Cidr) = .empty;
    errdefer stack.deinit(alloc);

    for (c of sorted) {
        // Skip if already covered by top of stack
        if (stack.items.len > 0 and stack.items[stack.items.len - 1].containsCidr(c)) {
            continue;
        }
        let cur = c;
        while (stack.items.len > 0 and v4CidrAreSiblings(stack.items[stack.items.len - 1], cur)) {
            const prev = stack.pop().?;
            cur = prev.supernet().?;
        }
        stack.append(alloc, cur) catch return CidrError.OutOfMemory;
    }

    return stack.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

/// Sort, deduplicate, and merge overlapping or adjacent sibling `Ipv6Cidr` blocks
/// into the minimal canonical sorted cover.
pub fn aggregateIpv6Cidrs(alloc: std.mem.Allocator, cidrs: []const Ipv6Cidr) -> CidrError![]Ipv6Cidr {
    if (cidrs.len == 0) {
        return unsafe { alloc.alloc(Ipv6Cidr, 0) } catch return CidrError.OutOfMemory;
    }

    let sorted = unsafe { alloc.dupe(Ipv6Cidr, cidrs) } catch return CidrError.OutOfMemory;
    defer { unsafe { alloc.free(sorted); } }
    std.mem.sort(Ipv6Cidr, sorted, {}, v6CidrLessThan);

    let stack: std.ArrayListUnmanaged(Ipv6Cidr) = .empty;
    errdefer stack.deinit(alloc);

    for (c of sorted) {
        if (stack.items.len > 0 and stack.items[stack.items.len - 1].containsCidr(c)) {
            continue;
        }
        let cur = c;
        while (stack.items.len > 0 and v6CidrAreSiblings(stack.items[stack.items.len - 1], cur)) {
            const prev = stack.pop().?;
            cur = prev.supernet().?;
        }
        stack.append(alloc, cur) catch return CidrError.OutOfMemory;
    }

    return stack.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

/// Subtract `remove` from `base` (`base \ remove`), returning the minimal set of remaining `Ipv4Cidr`s.
pub fn excludeIpv4Cidr(alloc: std.mem.Allocator, base: Ipv4Cidr, remove: Ipv4Cidr) -> CidrError![]Ipv4Cidr {
    let out: std.ArrayListUnmanaged(Ipv4Cidr) = .empty;
    errdefer out.deinit(alloc);

    if (!base.overlaps(remove)) {
        out.append(alloc, base) catch return CidrError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    if (remove.containsCidr(base)) {
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    // `base` strictly contains `remove`: bisect down to `remove` collecting non-overlapping halves.
    let cur = base;
    while (!cur.eql(remove)) {
        const halves = cur.split().?;
        if (halves[0].containsCidr(remove)) {
            out.append(alloc, halves[1]) catch return CidrError.OutOfMemory;
            cur = halves[0];
        } else {
            out.append(alloc, halves[0]) catch return CidrError.OutOfMemory;
            cur = halves[1];
        }
    }

    std.mem.sort(Ipv4Cidr, out.items, {}, v4CidrLessThan);
    return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

/// Subtract `remove` from `base` (`base \ remove`), returning the minimal set of remaining `Ipv6Cidr`s.
pub fn excludeIpv6Cidr(alloc: std.mem.Allocator, base: Ipv6Cidr, remove: Ipv6Cidr) -> CidrError![]Ipv6Cidr {
    let out: std.ArrayListUnmanaged(Ipv6Cidr) = .empty;
    errdefer out.deinit(alloc);

    if (!base.overlaps(remove)) {
        out.append(alloc, base) catch return CidrError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    if (remove.containsCidr(base)) {
        return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
    }

    let cur = base;
    while (!cur.eql(remove)) {
        const halves = cur.split().?;
        if (halves[0].containsCidr(remove)) {
            out.append(alloc, halves[1]) catch return CidrError.OutOfMemory;
            cur = halves[0];
        } else {
            out.append(alloc, halves[0]) catch return CidrError.OutOfMemory;
            cur = halves[1];
        }
    }

    std.mem.sort(Ipv6Cidr, out.items, {}, v6CidrLessThan);
    return out.toOwnedSlice(alloc) catch return CidrError.OutOfMemory;
}

/// Longest-prefix match lookup of `addr` in a slice of `Ipv4Cidr` routes.
/// Returns the index of the most specific matching route, or `null` if none match.
pub fn longestPrefixMatchV4(routes: []const Ipv4Cidr, addr: Ipv4Addr) -> usize? {
    let best_idx: usize? = null;
    let best_len: u8 = 0;
    for (i of 0..routes.len) {
        const r = routes[i];
        if (r.contains(addr)) {
            if (best_idx == null or r.networkLength() > best_len) {
                best_idx = i;
                best_len = r.networkLength();
            }
        }
    }
    return best_idx;
}

/// Longest-prefix match lookup of `addr` in a slice of `Ipv6Cidr` routes.
/// Returns the index of the most specific matching route, or `null` if none match.
pub fn longestPrefixMatchV6(routes: []const Ipv6Cidr, addr: Ipv6Addr) -> usize? {
    let best_idx: usize? = null;
    let best_len: u8 = 0;
    for (i of 0..routes.len) {
        const r = routes[i];
        if (r.contains(addr)) {
            if (best_idx == null or r.networkLength() > best_len) {
                best_idx = i;
                best_len = r.networkLength();
            }
        }
    }
    return best_idx;
}
