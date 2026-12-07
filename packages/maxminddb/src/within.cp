// CIDR subtree iterator (`WithinIter`, `WithinOptions`, `WithinItem`) for
// walking every network block within a given IPv4 or IPv6 prefix.
// Ported from maxminddb-rust (src/within.rs).

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { Ipv4Addr, Ipv6Addr, IpAddr, Ipv4Net, Ipv6Net, IpNet } from "./ip.cp";
import { Value } from "./value.cp";
import { Reader } from "./reader.cp";

/// Options controlling `Reader.within` traversal behavior.
pub struct WithinOptions {
    /// If `true`, yield entries even for empty (no-data) tree leaves.
    pub include_empty_values: bool = false,
    /// If `true`, include aliased IPv4-in-IPv6 ranges (`::ffff:0:0/96`, `2002::/16`, etc.).
    pub include_aliased_networks: bool = false,

    pub static fn default(): WithinOptions {
        return WithinOptions {
            include_empty_values: false,
            include_aliased_networks: false,
        };
    }
}

/// Single CIDR block yielded by `WithinIter.next()`.
pub struct WithinItem {
    reader: *const Reader,
    pub network: IpNet,
    pub data_offset: usize?,

    pub fn hasData(): bool {
        return _.data_offset != null;
    }

    pub fn decode(alloc: std.mem.Allocator): MaxMindDbError!(Value?) {
        const off = _.data_offset orelse return null;
        const decoder = _.reader.dataDecoder();
        const res = try decoder.decodeValue(alloc, off);
        return res.value;
    }
}

struct StackFrame {
    node: u32,
    ip_bits: u128,
    depth: u8,
}

/// Depth-first iterator over all CIDR blocks inside a requested `IpNet`.
pub struct WithinIter {
    alloc: std.mem.Allocator,
    reader: *const Reader,
    is_v4: bool,
    options: WithinOptions,
    stack: std.ArrayList(StackFrame),

    pub static fn init(
        alloc: std.mem.Allocator,
        reader: *const Reader,
        cidr: IpNet,
        options: WithinOptions,
    ): MaxMindDbError!WithinIter {
        let iter = WithinIter {
            alloc: alloc,
            reader: reader,
            is_v4: cidr == .v4,
            options: options,
            stack: .empty,
        };
        errdefer iter.deinit();

        switch (cidr) {
            .v4 => |net4| {
                let node: u32 = if (reader.metadata.ip_version == 6) reader.ipv4_start_node else 0;
                if (reader.metadata.ip_version == 6 and reader.ipv4_start_depth < 96) {
                    try iter.stack.append(alloc, StackFrame {
                        node: node,
                        ip_bits: @as(u128, net4.addr.toU32()),
                        depth: net4.prefix_len,
                    });
                    return iter;
                }
                let depth: u8 = 0;
                while (depth < net4.prefix_len and node < reader.metadata.node_count) {
                    const bit = net4.addr.bitAt(depth);
                    node = try reader.readNodeBranch(node, bit);
                    depth += 1;
                }
                try iter.stack.append(alloc, StackFrame {
                    node: node,
                    ip_bits: @as(u128, net4.addr.toU32()),
                    depth: if (depth < net4.prefix_len) net4.prefix_len else depth,
                });
            },
            .v6 => |net6| {
                if (reader.metadata.ip_version != 6) {
                    return MaxMindDbError.InvalidInput;
                }
                let node: u32 = 0;
                let depth: u8 = 0;
                while (depth < net6.prefix_len and node < reader.metadata.node_count) {
                    const bit = net6.addr.bitAt(depth);
                    node = try reader.readNodeBranch(node, bit);
                    depth += 1;
                }
                try iter.stack.append(alloc, StackFrame {
                    node: node,
                    ip_bits: net6.addr.toU128(),
                    depth: if (depth < net6.prefix_len) net6.prefix_len else depth,
                });
            },
        }
        return iter;
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.alloc);
    }

    /// Advance to the next CIDR block in the subtree, or return `null` when done.
    pub fn next(*_): MaxMindDbError!(WithinItem?) {
        const max_bits: u8 = if (_.is_v4) 32 else 128;

        while (_.stack.items.len > 0) {
            const frame = _.stack.pop().?;

            if (frame.node == _.reader.metadata.node_count) {
                if (_.options.include_empty_values) {
                    const net = try _.buildNet(frame.ip_bits, frame.depth);
                    return WithinItem {
                        reader: _.reader,
                        network: net,
                        data_offset: null,
                    };
                }
                continue;
            }

            if (frame.node > _.reader.metadata.node_count) {
                const off = try _.reader.resolveDataPointer(frame.node);
                const net = try _.buildNet(frame.ip_bits, frame.depth);
                return WithinItem {
                    reader: _.reader,
                    network: net,
                    data_offset: off,
                };
            }

            if (frame.depth >= max_bits) {
                return MaxMindDbError.InvalidDatabase;
            }

            const rec = try _.reader.readNode(frame.node);
            const next_depth = frame.depth + 1;
            const bit_pos: u7 = @intCast(max_bits - next_depth);
            const right_bits: u128 = frame.ip_bits | (@as(u128, 1) << bit_pos);

            // Push right first so left is popped and visited first (lexicographic order).
            try _.stack.append(_.alloc, StackFrame {
                node: rec.right,
                ip_bits: right_bits,
                depth: next_depth,
            });
            try _.stack.append(_.alloc, StackFrame {
                node: rec.left,
                ip_bits: frame.ip_bits,
                depth: next_depth,
            });
        }
        return null;
    }

    fn buildNet(ip_bits: u128, prefix_len: u8): MaxMindDbError!IpNet {
        if (_.is_v4) {
            const v4 = Ipv4Addr.fromU32(@intCast(ip_bits & 0xffffffff));
            return IpNet { .v4 = try Ipv4Net.init(v4, prefix_len) };
        } else {
            const v6 = Ipv6Addr.fromU128(ip_bits);
            return IpNet { .v6 = try Ipv6Net.init(v6, prefix_len) };
        }
    }
}
