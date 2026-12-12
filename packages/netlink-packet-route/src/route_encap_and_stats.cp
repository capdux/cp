// RTNetlink Route metrics, MPLS/LWT encap, Bridge/Mcast Xstats, and NeighbourTableConfig.
const std = @import("std");
import {
    RawRouteNla,
    RouteDecodeErr,
    RouteWireBuf,
    findRawNla,
    freeRawNlas,
    parseRawNlas,
    readCStringSafe,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
    readU64LeSafe,
} from "./common.cp";

/// Fixed-layout RTNetlink binary structure (64 bytes).
pub struct RouteMetricsRecord {
    lock: u32 = 0;
    mtu: u32 = 0;
    window: u32 = 0;
    rtt: u32 = 0;
    rttvar: u32 = 0;
    ssthresh: u32 = 0;
    cwnd: u32 = 0;
    advmss: u32 = 0;
    reordering: u32 = 0;
    hoplimit: u32 = 0;
    initcwnd: u32 = 0;
    features: u32 = 0;
    rto_min: u32 = 0;
    initrwnd: u32 = 0;
    quickack: u32 = 0;
    fastopen_no_cookie: u32 = 0;

    pub const WIRE_LEN: usize = 64;

    pub static fn parse(b: []const u8): RouteMetricsRecord! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .lock = try readU32LeSafe(b[0..4]),
            .mtu = try readU32LeSafe(b[4..8]),
            .window = try readU32LeSafe(b[8..12]),
            .rtt = try readU32LeSafe(b[12..16]),
            .rttvar = try readU32LeSafe(b[16..20]),
            .ssthresh = try readU32LeSafe(b[20..24]),
            .cwnd = try readU32LeSafe(b[24..28]),
            .advmss = try readU32LeSafe(b[28..32]),
            .reordering = try readU32LeSafe(b[32..36]),
            .hoplimit = try readU32LeSafe(b[36..40]),
            .initcwnd = try readU32LeSafe(b[40..44]),
            .features = try readU32LeSafe(b[44..48]),
            .rto_min = try readU32LeSafe(b[48..52]),
            .initrwnd = try readU32LeSafe(b[52..56]),
            .quickack = try readU32LeSafe(b[56..60]),
            .fastopen_no_cookie = try readU32LeSafe(b[60..64]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.lock);
        try buf.writeU32Le(_.mtu);
        try buf.writeU32Le(_.window);
        try buf.writeU32Le(_.rtt);
        try buf.writeU32Le(_.rttvar);
        try buf.writeU32Le(_.ssthresh);
        try buf.writeU32Le(_.cwnd);
        try buf.writeU32Le(_.advmss);
        try buf.writeU32Le(_.reordering);
        try buf.writeU32Le(_.hoplimit);
        try buf.writeU32Le(_.initcwnd);
        try buf.writeU32Le(_.features);
        try buf.writeU32Le(_.rto_min);
        try buf.writeU32Le(_.initrwnd);
        try buf.writeU32Le(_.quickack);
        try buf.writeU32Le(_.fastopen_no_cookie);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (4 bytes).
pub struct MplsLabelEntry {
    raw_be: u32 = 0;

    pub const WIRE_LEN: usize = 4;

    pub static fn parse(b: []const u8): MplsLabelEntry! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .raw_be = try readU32LeSafe(b[0..4]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.raw_be);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (48 bytes).
pub struct StatsBridgeSpanningTree {
    rx_bpdu: u64 = 0;
    tx_bpdu: u64 = 0;
    rx_tcn: u64 = 0;
    tx_tcn: u64 = 0;
    transition_blk: u64 = 0;
    transition_fwd: u64 = 0;

    pub const WIRE_LEN: usize = 48;

    pub static fn parse(b: []const u8): StatsBridgeSpanningTree! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rx_bpdu = try readU64LeSafe(b[0..8]),
            .tx_bpdu = try readU64LeSafe(b[8..16]),
            .rx_tcn = try readU64LeSafe(b[16..24]),
            .tx_tcn = try readU64LeSafe(b[24..32]),
            .transition_blk = try readU64LeSafe(b[32..40]),
            .transition_fwd = try readU64LeSafe(b[40..48]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.rx_bpdu);
        try buf.writeU64Le(_.tx_bpdu);
        try buf.writeU64Le(_.rx_tcn);
        try buf.writeU64Le(_.tx_tcn);
        try buf.writeU64Le(_.transition_blk);
        try buf.writeU64Le(_.transition_fwd);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (208 bytes).
pub struct StatsBridgeMcast {
    igmp_v1_rx: u64 = 0;
    igmp_v2_rx: u64 = 0;
    igmp_v3_rx: u64 = 0;
    igmp_v1_tx: u64 = 0;
    igmp_v2_tx: u64 = 0;
    igmp_v3_tx: u64 = 0;
    igmp_v1_reports_rx: u64 = 0;
    igmp_v2_reports_rx: u64 = 0;
    igmp_v3_reports_rx: u64 = 0;
    igmp_v1_reports_tx: u64 = 0;
    igmp_v2_reports_tx: u64 = 0;
    igmp_v3_reports_tx: u64 = 0;
    igmp_leaves_rx: u64 = 0;
    igmp_leaves_tx: u64 = 0;
    igmp_parse_errors: u64 = 0;
    mld_v1_rx: u64 = 0;
    mld_v2_rx: u64 = 0;
    mld_v1_tx: u64 = 0;
    mld_v2_tx: u64 = 0;
    mld_v1_reports_rx: u64 = 0;
    mld_v2_reports_rx: u64 = 0;
    mld_v1_reports_tx: u64 = 0;
    mld_v2_reports_tx: u64 = 0;
    mld_leaves_rx: u64 = 0;
    mld_leaves_tx: u64 = 0;
    mld_parse_errors: u64 = 0;

    pub const WIRE_LEN: usize = 208;

    pub static fn parse(b: []const u8): StatsBridgeMcast! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .igmp_v1_rx = try readU64LeSafe(b[0..8]),
            .igmp_v2_rx = try readU64LeSafe(b[8..16]),
            .igmp_v3_rx = try readU64LeSafe(b[16..24]),
            .igmp_v1_tx = try readU64LeSafe(b[24..32]),
            .igmp_v2_tx = try readU64LeSafe(b[32..40]),
            .igmp_v3_tx = try readU64LeSafe(b[40..48]),
            .igmp_v1_reports_rx = try readU64LeSafe(b[48..56]),
            .igmp_v2_reports_rx = try readU64LeSafe(b[56..64]),
            .igmp_v3_reports_rx = try readU64LeSafe(b[64..72]),
            .igmp_v1_reports_tx = try readU64LeSafe(b[72..80]),
            .igmp_v2_reports_tx = try readU64LeSafe(b[80..88]),
            .igmp_v3_reports_tx = try readU64LeSafe(b[88..96]),
            .igmp_leaves_rx = try readU64LeSafe(b[96..104]),
            .igmp_leaves_tx = try readU64LeSafe(b[104..112]),
            .igmp_parse_errors = try readU64LeSafe(b[112..120]),
            .mld_v1_rx = try readU64LeSafe(b[120..128]),
            .mld_v2_rx = try readU64LeSafe(b[128..136]),
            .mld_v1_tx = try readU64LeSafe(b[136..144]),
            .mld_v2_tx = try readU64LeSafe(b[144..152]),
            .mld_v1_reports_rx = try readU64LeSafe(b[152..160]),
            .mld_v2_reports_rx = try readU64LeSafe(b[160..168]),
            .mld_v1_reports_tx = try readU64LeSafe(b[168..176]),
            .mld_v2_reports_tx = try readU64LeSafe(b[176..184]),
            .mld_leaves_rx = try readU64LeSafe(b[184..192]),
            .mld_leaves_tx = try readU64LeSafe(b[192..200]),
            .mld_parse_errors = try readU64LeSafe(b[200..208]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.igmp_v1_rx);
        try buf.writeU64Le(_.igmp_v2_rx);
        try buf.writeU64Le(_.igmp_v3_rx);
        try buf.writeU64Le(_.igmp_v1_tx);
        try buf.writeU64Le(_.igmp_v2_tx);
        try buf.writeU64Le(_.igmp_v3_tx);
        try buf.writeU64Le(_.igmp_v1_reports_rx);
        try buf.writeU64Le(_.igmp_v2_reports_rx);
        try buf.writeU64Le(_.igmp_v3_reports_rx);
        try buf.writeU64Le(_.igmp_v1_reports_tx);
        try buf.writeU64Le(_.igmp_v2_reports_tx);
        try buf.writeU64Le(_.igmp_v3_reports_tx);
        try buf.writeU64Le(_.igmp_leaves_rx);
        try buf.writeU64Le(_.igmp_leaves_tx);
        try buf.writeU64Le(_.igmp_parse_errors);
        try buf.writeU64Le(_.mld_v1_rx);
        try buf.writeU64Le(_.mld_v2_rx);
        try buf.writeU64Le(_.mld_v1_tx);
        try buf.writeU64Le(_.mld_v2_tx);
        try buf.writeU64Le(_.mld_v1_reports_rx);
        try buf.writeU64Le(_.mld_v2_reports_rx);
        try buf.writeU64Le(_.mld_v1_reports_tx);
        try buf.writeU64Le(_.mld_v2_reports_tx);
        try buf.writeU64Le(_.mld_leaves_rx);
        try buf.writeU64Le(_.mld_leaves_tx);
        try buf.writeU64Le(_.mld_parse_errors);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (32 bytes).
pub struct NeighbourTableConfig {
    key_len: u16 = 0;
    entry_size: u16 = 0;
    entries: u32 = 0;
    last_flush: u32 = 0;
    last_rand: u32 = 0;
    hash_rnd: u32 = 0;
    hash_mask: u32 = 0;
    hash_chain_gc: u32 = 0;
    proxy_qlen: u32 = 0;

    pub const WIRE_LEN: usize = 32;

    pub static fn parse(b: []const u8): NeighbourTableConfig! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .key_len = try readU16LeSafe(b[0..2]),
            .entry_size = try readU16LeSafe(b[2..4]),
            .entries = try readU32LeSafe(b[4..8]),
            .last_flush = try readU32LeSafe(b[8..12]),
            .last_rand = try readU32LeSafe(b[12..16]),
            .hash_rnd = try readU32LeSafe(b[16..20]),
            .hash_mask = try readU32LeSafe(b[20..24]),
            .hash_chain_gc = try readU32LeSafe(b[24..28]),
            .proxy_qlen = try readU32LeSafe(b[28..32]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU16Le(_.key_len);
        try buf.writeU16Le(_.entry_size);
        try buf.writeU32Le(_.entries);
        try buf.writeU32Le(_.last_flush);
        try buf.writeU32Le(_.last_rand);
        try buf.writeU32Le(_.hash_rnd);
        try buf.writeU32Le(_.hash_mask);
        try buf.writeU32Le(_.hash_chain_gc);
        try buf.writeU32Le(_.proxy_qlen);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct PrefixCacheInfo {
    preferred_time: u32 = 0;
    valid_time: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): PrefixCacheInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .preferred_time = try readU32LeSafe(b[0..4]),
            .valid_time = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.preferred_time);
        try buf.writeU32Le(_.valid_time);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (64 bytes).
pub struct StatsLinkOffloadCpuHit {
    rx_packets: u64 = 0;
    tx_packets: u64 = 0;
    rx_bytes: u64 = 0;
    tx_bytes: u64 = 0;
    rx_errors: u64 = 0;
    tx_errors: u64 = 0;
    rx_dropped: u64 = 0;
    tx_dropped: u64 = 0;

    pub const WIRE_LEN: usize = 64;

    pub static fn parse(b: []const u8): StatsLinkOffloadCpuHit! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rx_packets = try readU64LeSafe(b[0..8]),
            .tx_packets = try readU64LeSafe(b[8..16]),
            .rx_bytes = try readU64LeSafe(b[16..24]),
            .tx_bytes = try readU64LeSafe(b[24..32]),
            .rx_errors = try readU64LeSafe(b[32..40]),
            .tx_errors = try readU64LeSafe(b[40..48]),
            .rx_dropped = try readU64LeSafe(b[48..56]),
            .tx_dropped = try readU64LeSafe(b[56..64]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU64Le(_.rx_packets);
        try buf.writeU64Le(_.tx_packets);
        try buf.writeU64Le(_.rx_bytes);
        try buf.writeU64Le(_.tx_bytes);
        try buf.writeU64Le(_.rx_errors);
        try buf.writeU64Le(_.tx_errors);
        try buf.writeU64Le(_.rx_dropped);
        try buf.writeU64Le(_.tx_dropped);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
