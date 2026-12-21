// MaxMind DB binary search tree reader (`Reader`, `LookupResult`, `NodeRecord`),
// supporting 24/28/32-bit record sizes, IPv4 & IPv6 lookups, IPv4-in-IPv6
// prefix caching, CIDR network calculation, and full database verification.
// Ported from maxminddb-rust (src/reader.rs & src/result.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { MaxMindDbError } from "./error.cp";
import { Ipv4Addr, Ipv6Addr, IpAddr, Ipv4Net, Ipv6Net, IpNet } from "./ip.cp";
import { Value, PathSegment } from "./value.cp";
import { Decoder, VerificationState } from "./decoder.cp";
import {
    Metadata,
    DATA_SECTION_SEPARATOR_SIZE,
    findMetadataStart,
    decodeMetadata,
} from "./metadata.cp";
import { WithinOptions, WithinIter } from "./within.cp";

/// Left and right child records of a single binary search tree node.
pub struct NodeRecord {
    pub left: u32,
    pub right: u32,
}

/// Result of looking up an IP address in a `Reader`.
///
/// Mirrors upstream `LookupResult`: holds the resolved data-section offset (if
/// any), the queried IP, and the exact CIDR prefix length matched in the tree.
pub struct LookupResult {
    reader: *const Reader,
    pub ip: IpAddr,
    pub prefix_len: u8,
    pub data_offset: usize?,

    /// Returns `true` if a data record was found for this IP address.
    pub fn hasData(): bool {
        return _.data_offset != null;
    }

    /// Returns the data-section-relative offset of the record, or `null` if not found.
    pub fn offset(): usize? {
        return _.data_offset;
    }

    /// Returns the matching CIDR network (`IpNet`) for this lookup.
    pub fn network(): MaxMindDbError!IpNet {
        return switch (_.ip) {
            .v4 => |a| IpNet { .v4 = try Ipv4Net.init(a, _.prefix_len) },
            .v6 => |a| IpNet { .v6 = try Ipv6Net.init(a, _.prefix_len) },
        };
    }

    /// Decode the full `Value` for this lookup, or `null` if the IP had no data.
    pub fn decode(alloc: std.mem.Allocator): MaxMindDbError!(Value?) {
        const off = _.data_offset orelse return null;
        const decoder = _.reader.dataDecoder();
        const res = try decoder.decodeValue(alloc, off);
        return res.value;
    }

    /// Decode only the nested field at `path` (skipping siblings), or `null` if
    /// the IP had no data or the path does not exist.
    pub fn decodePath(alloc: std.mem.Allocator, path: []const PathSegment): MaxMindDbError!(Value?) {
        const off = _.data_offset orelse return null;
        const decoder = _.reader.dataDecoder();
        return try decoder.decodePath(alloc, off, path);
    }
}

/// MaxMind DB (`.mmdb`) reader operating over an in-memory buffer (borrowed or owned).
pub struct Reader {
    alloc: std.mem.Allocator,
    buf: []const u8,
    owned_buf: ([]u8)?,
    pub metadata: Metadata,
    pub metadata_marker_offset: usize,
    pub data_section_start: usize,
    pub data_section_end: usize,
    pub ipv4_start_node: u32,
    pub ipv4_start_depth: u8,

    /// Open a `Reader` over a borrowed `.mmdb` byte slice. The caller must keep
    /// `buf` alive for the lifetime of the `Reader`.
    pub static fn fromBuffer(alloc: std.mem.Allocator, buf: []const u8): MaxMindDbError!Reader {
        const meta_loc = try findMetadataStart(buf);
        let meta = try decodeMetadata(alloc, buf, meta_loc.value_offset);
        errdefer meta.deinit(alloc);
        try meta.validate(buf.len, meta_loc.marker_offset);

        const data_start = meta.dataSectionStart();
        let reader = Reader {
            alloc: alloc,
            buf: buf,
            owned_buf: null,
            metadata: meta,
            metadata_marker_offset: meta_loc.marker_offset,
            data_section_start: data_start,
            data_section_end: meta_loc.marker_offset,
            ipv4_start_node: 0,
            ipv4_start_depth: 0,
        };

        if (reader.metadata.ip_version == 6) {
            const v4_info = try reader.findIpv4StartNode();
            reader.ipv4_start_node = v4_info.node;
            reader.ipv4_start_depth = v4_info.depth;
        }
        return reader;
    }

    /// Read a `.mmdb` file from disk into memory and open a `Reader` owning the buffer.
    pub static fn fromFile(alloc: std.mem.Allocator, path: []const u8): MaxMindDbError!Reader {
        const file_bytes = readWholeFile(alloc, path) catch return MaxMindDbError.IoError;
        errdefer { unsafe { alloc.free(file_bytes); } }

        let reader = try Reader.fromBuffer(alloc, file_bytes);
        reader.owned_buf = file_bytes;
        return reader;
    }

    pub fn deinit(*_) {
        _.metadata.deinit(_.alloc);
        if (owned := _.owned_buf) {
            unsafe { _.alloc.free(owned); }
            _.owned_buf = null;
        }
    }

    /// Return a `Decoder` positioned over the database's data section.
    pub fn dataDecoder(): Decoder {
        return Decoder.init(_.buf[_.data_section_start.._.data_section_end], 0);
    }

    /// Read the left and right child pointers of search-tree node `node_num`.
    pub fn readNode(node_num: u32): MaxMindDbError!NodeRecord {
        if (node_num >= _.metadata.node_count) {
            return MaxMindDbError.InvalidDatabase;
        }
        const node_size = _.metadata.nodeByteSize();
        const base = @as(usize, node_num) * node_size;
        if (base + node_size > _.data_section_start) {
            return MaxMindDbError.InvalidDatabase;
        }
        const slice = _.buf[base..base + node_size];

        if (_.metadata.record_size == 24) {
            const left: u32 = (@as(u32, slice[0]) << 16) |
                (@as(u32, slice[1]) << 8) |
                @as(u32, slice[2]);
            const right: u32 = (@as(u32, slice[3]) << 16) |
                (@as(u32, slice[4]) << 8) |
                @as(u32, slice[5]);
            return NodeRecord { left: left, right: right };
        } else if (_.metadata.record_size == 28) {
            const middle = slice[3];
            const left: u32 = (@as(u32, middle >> 4) << 24) |
                (@as(u32, slice[0]) << 16) |
                (@as(u32, slice[1]) << 8) |
                @as(u32, slice[2]);
            const right: u32 = (@as(u32, middle & 0x0f) << 24) |
                (@as(u32, slice[4]) << 16) |
                (@as(u32, slice[5]) << 8) |
                @as(u32, slice[6]);
            return NodeRecord { left: left, right: right };
        } else if (_.metadata.record_size == 32) {
            const left: u32 = (@as(u32, slice[0]) << 24) |
                (@as(u32, slice[1]) << 16) |
                (@as(u32, slice[2]) << 8) |
                @as(u32, slice[3]);
            const right: u32 = (@as(u32, slice[4]) << 24) |
                (@as(u32, slice[5]) << 16) |
                (@as(u32, slice[6]) << 8) |
                @as(u32, slice[7]);
            return NodeRecord { left: left, right: right };
        }
        return MaxMindDbError.UnsupportedFormat;
    }

    /// Read a single branch (`bit == 0` -> left, `bit == 1` -> right) of `node_num`.
    pub fn readNodeBranch(node_num: u32, bit: u1): MaxMindDbError!u32 {
        const rec = try _.readNode(node_num);
        return if (bit == 0) rec.left else rec.right;
    }

    /// Translate a leaf pointer value (`record > node_count`) into a
    /// data-section-relative byte offset.
    pub fn resolveDataPointer(record: u32): MaxMindDbError!usize {
        const min_ptr: u64 = @as(u64, _.metadata.node_count) + DATA_SECTION_SEPARATOR_SIZE;
        if (@as(u64, record) < min_ptr) {
            return MaxMindDbError.InvalidDatabase;
        }
        const rel: usize = @intCast(@as(u64, record) - min_ptr);
        if (rel >= (_.data_section_end - _.data_section_start)) {
            return MaxMindDbError.InvalidDatabase;
        }
        return rel;
    }

    /// Traverse the 96 leading zero bits of an IPv6 tree once at open time to
    /// cache the starting node for IPv4 lookups.
    fn findIpv4StartNode(): MaxMindDbError!struct { node: u32, depth: u8 } {
        let node: u32 = 0;
        let depth: u8 = 0;
        while (depth < 96 and node < _.metadata.node_count) {
            node = try _.readNodeBranch(node, 0);
            depth += 1;
        }
        return .{ .node = node, .depth = depth };
    }

    /// Look up an `IpAddr` (IPv4 or IPv6) in the database.
    pub fn lookup(*_, ip: IpAddr): MaxMindDbError!LookupResult {
        return switch (ip) {
            .v4 => |v4| try _.lookupIpv4(v4),
            .v6 => |v6| try _.lookupIpv6(v6),
        };
    }

    /// Parse `ip_str` and look it up in the database.
    pub fn lookupStr(*_, ip_str: []const u8): MaxMindDbError!LookupResult {
        const ip = try IpAddr.parse(ip_str);
        return try _.lookup(ip);
    }

    /// Look up an `Ipv4Addr` in either an IPv4 or IPv6 database.
    pub fn lookupIpv4(*_, ip: Ipv4Addr): MaxMindDbError!LookupResult {
        let node: u32 = if (_.metadata.ip_version == 6) _.ipv4_start_node else 0;
        let bit_count: u8 = 0;

        if (_.metadata.ip_version == 6 and _.ipv4_start_depth < 96) {
            // Tree terminated before reaching bit 96 (all IPv4 addresses share one record)
            const data_off: usize? = if (node > _.metadata.node_count)
                try _.resolveDataPointer(node)
            else
                null;
            return LookupResult {
                reader: _,
                ip: IpAddr { .v4 = ip },
                prefix_len: 0,
                data_offset: data_off,
            };
        }

        while (bit_count < 32 and node < _.metadata.node_count) {
            const bit = ip.bitAt(bit_count);
            node = try _.readNodeBranch(node, bit);
            bit_count += 1;
        }

        const data_off: usize? = if (node == _.metadata.node_count)
            null
        else if (node > _.metadata.node_count)
            try _.resolveDataPointer(node)
        else
            return MaxMindDbError.InvalidDatabase;

        return LookupResult {
            reader: _,
            ip: IpAddr { .v4 = ip },
            prefix_len: bit_count,
            data_offset: data_off,
        };
    }

    /// Look up an `Ipv6Addr` in an IPv6 database (returns `InvalidInput` on IPv4-only DBs).
    pub fn lookupIpv6(*_, ip: Ipv6Addr): MaxMindDbError!LookupResult {
        if (_.metadata.ip_version != 6) {
            return MaxMindDbError.InvalidInput;
        }
        let node: u32 = 0;
        let bit_count: u8 = 0;

        while (bit_count < 128 and node < _.metadata.node_count) {
            const bit = ip.bitAt(bit_count);
            node = try _.readNodeBranch(node, bit);
            bit_count += 1;
        }

        const data_off: usize? = if (node == _.metadata.node_count)
            null
        else if (node > _.metadata.node_count)
            try _.resolveDataPointer(node)
        else
            return MaxMindDbError.InvalidDatabase;

        return LookupResult {
            reader: _,
            ip: IpAddr { .v6 = ip },
            prefix_len: bit_count,
            data_offset: data_off,
        };
    }

    /// Create an iterator over all CIDR networks contained within `cidr`.
    pub fn within(*_, alloc: std.mem.Allocator, cidr: IpNet, options: WithinOptions): MaxMindDbError!WithinIter {
        return try WithinIter.init(alloc, _, cidr, options);
    }

    /// Verify structural integrity of the entire search tree, separator, and
    /// every reachable record in the data section.
    pub fn verify(alloc: std.mem.Allocator): MaxMindDbError!void {
        // 1. Verify the 16-byte all-zero data section separator
        const sep_start = _.metadata.searchTreeSize();
        for (i of 0..DATA_SECTION_SEPARATOR_SIZE) {
            if (_.buf[sep_start + i] != 0) {
                return MaxMindDbError.InvalidDatabase;
            }
        }

        // 2. Verify all tree nodes and every referenced data-section value
        let vstate = VerificationState.init(alloc, _.data_section_end - _.data_section_start);
        defer vstate.deinit();
        const decoder = _.dataDecoder();

        let node_idx: u32 = 0;
        while (node_idx < _.metadata.node_count) {
            const rec = try _.readNode(node_idx);
            try _.verifyBranch(rec.left, &decoder, &vstate);
            try _.verifyBranch(rec.right, &decoder, &vstate);
            node_idx += 1;
        }
    }

    fn verifyBranch(branch: u32, decoder: *const Decoder, vstate: *VerificationState): MaxMindDbError!void {
        if (branch <= _.metadata.node_count) {
            return;
        }
        const off = try _.resolveDataPointer(branch);
        if (!vstate.isValidated(off)) {
            try vstate.enter(off);
            * = try decoder.verifyValue(off, vstate);
            try vstate.leave(off);
        }
    }
}

/// Read an entire file from disk using POSIX syscalls (`open`/`read`/`close`).
fn readWholeFile(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let path_buf: [std.fs.max_path_bytes]u8 = undefined;
    if (path.len >= path_buf.len) {
        return error.NameTooLong;
    }
    @memcpy(path_buf[0..path.len], path);
    path_buf[path.len] = 0;
    const path_z: [*:0]const u8 = path_buf[0..path.len :0].ptr;

    const fd = std.c.open(path_z, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) {
        return error.OpenFailed;
    }
    defer {
        * = std.c.close(fd);
    }

    let out = OwnedBytes.init(alloc);
    let chunk: [16384]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &chunk, chunk.len);
        if (n < 0) {
            return error.ReadFailed;
        }
        if (n == 0) {
            break;
        }
        try out.appendSlice(chunk[0..@as(usize, @intCast(n))]);
    }
    return try out.toOwnedSlice();
}
