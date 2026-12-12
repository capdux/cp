// RTNetlink Traffic Control Qdisc, Filter, and Action fixed binary structures.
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

/// Fixed-layout RTNetlink binary structure (12 bytes).
pub struct TcRateSpec {
    cell_log: u8 = 0;
    linklayer: u8 = 0;
    overhead: u16 = 0;
    cell_align: u16 = 0;
    mpu: u16 = 0;
    rate: u32 = 0;

    pub const WIRE_LEN: usize = 12;

    pub static fn parse(b: []const u8): TcRateSpec! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .cell_log = b[0],
            .linklayer = b[1],
            .overhead = try readU16LeSafe(b[2..4]),
            .cell_align = try readU16LeSafe(b[4..6]),
            .mpu = try readU16LeSafe(b[6..8]),
            .rate = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.cell_log);
        try buf.writeU8(_.linklayer);
        try buf.writeU16Le(_.overhead);
        try buf.writeU16Le(_.cell_align);
        try buf.writeU16Le(_.mpu);
        try buf.writeU32Le(_.rate);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (36 bytes).
pub struct TcFqCodelQdStats {
    maxpacket: u32 = 0;
    drop_overlimit: u32 = 0;
    ecn_mark: u32 = 0;
    new_flow_count: u32 = 0;
    new_flows_len: u32 = 0;
    old_flows_len: u32 = 0;
    ce_mark: u32 = 0;
    memory_usage: u32 = 0;
    drop_overmemory: u32 = 0;

    pub const WIRE_LEN: usize = 36;

    pub static fn parse(b: []const u8): TcFqCodelQdStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .maxpacket = try readU32LeSafe(b[0..4]),
            .drop_overlimit = try readU32LeSafe(b[4..8]),
            .ecn_mark = try readU32LeSafe(b[8..12]),
            .new_flow_count = try readU32LeSafe(b[12..16]),
            .new_flows_len = try readU32LeSafe(b[16..20]),
            .old_flows_len = try readU32LeSafe(b[20..24]),
            .ce_mark = try readU32LeSafe(b[24..28]),
            .memory_usage = try readU32LeSafe(b[28..32]),
            .drop_overmemory = try readU32LeSafe(b[32..36]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.maxpacket);
        try buf.writeU32Le(_.drop_overlimit);
        try buf.writeU32Le(_.ecn_mark);
        try buf.writeU32Le(_.new_flow_count);
        try buf.writeU32Le(_.new_flows_len);
        try buf.writeU32Le(_.old_flows_len);
        try buf.writeU32Le(_.ce_mark);
        try buf.writeU32Le(_.memory_usage);
        try buf.writeU32Le(_.drop_overmemory);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (24 bytes).
pub struct TcFqCodelClStats {
    deficit: i32 = 0;
    ldelay: u32 = 0;
    count: u32 = 0;
    lastcount: u32 = 0;
    dropping: u32 = 0;
    drop_next: i32 = 0;

    pub const WIRE_LEN: usize = 24;

    pub static fn parse(b: []const u8): TcFqCodelClStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .deficit = try readI32LeSafe(b[0..4]),
            .ldelay = try readU32LeSafe(b[4..8]),
            .count = try readU32LeSafe(b[8..12]),
            .lastcount = try readU32LeSafe(b[12..16]),
            .dropping = try readU32LeSafe(b[16..20]),
            .drop_next = try readI32LeSafe(b[20..24]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeI32Le(_.deficit);
        try buf.writeU32Le(_.ldelay);
        try buf.writeU32Le(_.count);
        try buf.writeU32Le(_.lastcount);
        try buf.writeU32Le(_.dropping);
        try buf.writeI32Le(_.drop_next);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (20 bytes).
pub struct TcHtbGlob {
    version: u32 = 0;
    rate2quantum: u32 = 0;
    defcls: u32 = 0;
    debug: u32 = 0;
    direct_pkts: u32 = 0;

    pub const WIRE_LEN: usize = 20;

    pub static fn parse(b: []const u8): TcHtbGlob! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .version = try readU32LeSafe(b[0..4]),
            .rate2quantum = try readU32LeSafe(b[4..8]),
            .defcls = try readU32LeSafe(b[8..12]),
            .debug = try readU32LeSafe(b[12..16]),
            .direct_pkts = try readU32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.version);
        try buf.writeU32Le(_.rate2quantum);
        try buf.writeU32Le(_.defcls);
        try buf.writeU32Le(_.debug);
        try buf.writeU32Le(_.direct_pkts);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (20 bytes).
pub struct TcHtbXstats {
    lends: u32 = 0;
    borrows: u32 = 0;
    giants: u32 = 0;
    tokens: i32 = 0;
    ctokens: i32 = 0;

    pub const WIRE_LEN: usize = 20;

    pub static fn parse(b: []const u8): TcHtbXstats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .lends = try readU32LeSafe(b[0..4]),
            .borrows = try readU32LeSafe(b[4..8]),
            .giants = try readU32LeSafe(b[8..12]),
            .tokens = try readI32LeSafe(b[12..16]),
            .ctokens = try readI32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.lends);
        try buf.writeU32Le(_.borrows);
        try buf.writeU32Le(_.giants);
        try buf.writeI32Le(_.tokens);
        try buf.writeI32Le(_.ctokens);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (36 bytes).
pub struct TcTbfQopt {
    rate_cell_log: u8 = 0;
    rate_linklayer: u8 = 0;
    rate_overhead: u16 = 0;
    rate_cell_align: u16 = 0;
    rate_mpu: u16 = 0;
    rate_bps: u32 = 0;
    peak_cell_log: u8 = 0;
    peak_linklayer: u8 = 0;
    peak_overhead: u16 = 0;
    peak_cell_align: u16 = 0;
    peak_mpu: u16 = 0;
    peak_bps: u32 = 0;
    limit: u32 = 0;
    buffer: u32 = 0;
    mtu: u32 = 0;

    pub const WIRE_LEN: usize = 36;

    pub static fn parse(b: []const u8): TcTbfQopt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rate_cell_log = b[0],
            .rate_linklayer = b[1],
            .rate_overhead = try readU16LeSafe(b[2..4]),
            .rate_cell_align = try readU16LeSafe(b[4..6]),
            .rate_mpu = try readU16LeSafe(b[6..8]),
            .rate_bps = try readU32LeSafe(b[8..12]),
            .peak_cell_log = b[12],
            .peak_linklayer = b[13],
            .peak_overhead = try readU16LeSafe(b[14..16]),
            .peak_cell_align = try readU16LeSafe(b[16..18]),
            .peak_mpu = try readU16LeSafe(b[18..20]),
            .peak_bps = try readU32LeSafe(b[20..24]),
            .limit = try readU32LeSafe(b[24..28]),
            .buffer = try readU32LeSafe(b[28..32]),
            .mtu = try readU32LeSafe(b[32..36]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.rate_cell_log);
        try buf.writeU8(_.rate_linklayer);
        try buf.writeU16Le(_.rate_overhead);
        try buf.writeU16Le(_.rate_cell_align);
        try buf.writeU16Le(_.rate_mpu);
        try buf.writeU32Le(_.rate_bps);
        try buf.writeU8(_.peak_cell_log);
        try buf.writeU8(_.peak_linklayer);
        try buf.writeU16Le(_.peak_overhead);
        try buf.writeU16Le(_.peak_cell_align);
        try buf.writeU16Le(_.peak_mpu);
        try buf.writeU32Le(_.peak_bps);
        try buf.writeU32Le(_.limit);
        try buf.writeU32Le(_.buffer);
        try buf.writeU32Le(_.mtu);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (24 bytes).
pub struct TcNetemQopt {
    latency: u32 = 0;
    limit: u32 = 0;
    loss: u32 = 0;
    gap: u32 = 0;
    duplicate: u32 = 0;
    jitter: u32 = 0;

    pub const WIRE_LEN: usize = 24;

    pub static fn parse(b: []const u8): TcNetemQopt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .latency = try readU32LeSafe(b[0..4]),
            .limit = try readU32LeSafe(b[4..8]),
            .loss = try readU32LeSafe(b[8..12]),
            .gap = try readU32LeSafe(b[12..16]),
            .duplicate = try readU32LeSafe(b[16..20]),
            .jitter = try readU32LeSafe(b[20..24]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.latency);
        try buf.writeU32Le(_.limit);
        try buf.writeU32Le(_.loss);
        try buf.writeU32Le(_.gap);
        try buf.writeU32Le(_.duplicate);
        try buf.writeU32Le(_.jitter);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (12 bytes).
pub struct TcNetemCorr {
    delay_corr: u32 = 0;
    loss_corr: u32 = 0;
    dup_corr: u32 = 0;

    pub const WIRE_LEN: usize = 12;

    pub static fn parse(b: []const u8): TcNetemCorr! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .delay_corr = try readU32LeSafe(b[0..4]),
            .loss_corr = try readU32LeSafe(b[4..8]),
            .dup_corr = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.delay_corr);
        try buf.writeU32Le(_.loss_corr);
        try buf.writeU32Le(_.dup_corr);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct TcNetemReorder {
    probability: u32 = 0;
    correlation: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): TcNetemReorder! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .probability = try readU32LeSafe(b[0..4]),
            .correlation = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.probability);
        try buf.writeU32Le(_.correlation);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct TcNetemCorrupt {
    probability: u32 = 0;
    correlation: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): TcNetemCorrupt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .probability = try readU32LeSafe(b[0..4]),
            .correlation = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.probability);
        try buf.writeU32Le(_.correlation);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (16 bytes).
pub struct TcNetemRate {
    rate: u32 = 0;
    packet_overhead: i32 = 0;
    cell_size: u32 = 0;
    cell_overhead: i32 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): TcNetemRate! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .rate = try readU32LeSafe(b[0..4]),
            .packet_overhead = try readI32LeSafe(b[4..8]),
            .cell_size = try readU32LeSafe(b[8..12]),
            .cell_overhead = try readI32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.rate);
        try buf.writeI32Le(_.packet_overhead);
        try buf.writeU32Le(_.cell_size);
        try buf.writeI32Le(_.cell_overhead);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (28 bytes).
pub struct TcMirredOpt {
    index: u32 = 0;
    capab: u32 = 0;
    action: i32 = 0;
    refcnt: i32 = 0;
    bindcnt: i32 = 0;
    eaction: i32 = 0;
    ifindex: u32 = 0;

    pub const WIRE_LEN: usize = 28;

    pub static fn parse(b: []const u8): TcMirredOpt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .index = try readU32LeSafe(b[0..4]),
            .capab = try readU32LeSafe(b[4..8]),
            .action = try readI32LeSafe(b[8..12]),
            .refcnt = try readI32LeSafe(b[12..16]),
            .bindcnt = try readI32LeSafe(b[16..20]),
            .eaction = try readI32LeSafe(b[20..24]),
            .ifindex = try readU32LeSafe(b[24..28]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.index);
        try buf.writeU32Le(_.capab);
        try buf.writeI32Le(_.action);
        try buf.writeI32Le(_.refcnt);
        try buf.writeI32Le(_.bindcnt);
        try buf.writeI32Le(_.eaction);
        try buf.writeU32Le(_.ifindex);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (36 bytes).
pub struct TcNatOpt {
    index: u32 = 0;
    capab: u32 = 0;
    action: i32 = 0;
    refcnt: i32 = 0;
    bindcnt: i32 = 0;
    old_addr: u32 = 0;
    new_addr: u32 = 0;
    mask: u32 = 0;
    flags: u32 = 0;

    pub const WIRE_LEN: usize = 36;

    pub static fn parse(b: []const u8): TcNatOpt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .index = try readU32LeSafe(b[0..4]),
            .capab = try readU32LeSafe(b[4..8]),
            .action = try readI32LeSafe(b[8..12]),
            .refcnt = try readI32LeSafe(b[12..16]),
            .bindcnt = try readI32LeSafe(b[16..20]),
            .old_addr = try readU32LeSafe(b[20..24]),
            .new_addr = try readU32LeSafe(b[24..28]),
            .mask = try readU32LeSafe(b[28..32]),
            .flags = try readU32LeSafe(b[32..36]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.index);
        try buf.writeU32Le(_.capab);
        try buf.writeI32Le(_.action);
        try buf.writeI32Le(_.refcnt);
        try buf.writeI32Le(_.bindcnt);
        try buf.writeU32Le(_.old_addr);
        try buf.writeU32Le(_.new_addr);
        try buf.writeU32Le(_.mask);
        try buf.writeU32Le(_.flags);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (24 bytes).
pub struct TcTunnelKeyOpt {
    index: u32 = 0;
    capab: u32 = 0;
    action: i32 = 0;
    refcnt: i32 = 0;
    bindcnt: i32 = 0;
    t_action: i32 = 0;

    pub const WIRE_LEN: usize = 24;

    pub static fn parse(b: []const u8): TcTunnelKeyOpt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .index = try readU32LeSafe(b[0..4]),
            .capab = try readU32LeSafe(b[4..8]),
            .action = try readI32LeSafe(b[8..12]),
            .refcnt = try readI32LeSafe(b[12..16]),
            .bindcnt = try readI32LeSafe(b[16..20]),
            .t_action = try readI32LeSafe(b[20..24]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.index);
        try buf.writeU32Le(_.capab);
        try buf.writeI32Le(_.action);
        try buf.writeI32Le(_.refcnt);
        try buf.writeI32Le(_.bindcnt);
        try buf.writeI32Le(_.t_action);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (24 bytes).
pub struct TcPeditKey {
    mask: u32 = 0;
    val: u32 = 0;
    off: u32 = 0;
    at: u32 = 0;
    offmask: u32 = 0;
    shift: u32 = 0;

    pub const WIRE_LEN: usize = 24;

    pub static fn parse(b: []const u8): TcPeditKey! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .mask = try readU32LeSafe(b[0..4]),
            .val = try readU32LeSafe(b[4..8]),
            .off = try readU32LeSafe(b[8..12]),
            .at = try readU32LeSafe(b[12..16]),
            .offmask = try readU32LeSafe(b[16..20]),
            .shift = try readU32LeSafe(b[20..24]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.mask);
        try buf.writeU32Le(_.val);
        try buf.writeU32Le(_.off);
        try buf.writeU32Le(_.at);
        try buf.writeU32Le(_.offmask);
        try buf.writeU32Le(_.shift);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (14 bytes).
pub struct TcU32SelHeader {
    flags: u8 = 0;
    offshift: u8 = 0;
    nkeys: u8 = 0;
    offmask_hi: u8 = 0;
    off: u16 = 0;
    offoff: u16 = 0;
    hoff: u16 = 0;
    hmask_lo: u16 = 0;
    hmask_hi: u16 = 0;

    pub const WIRE_LEN: usize = 14;

    pub static fn parse(b: []const u8): TcU32SelHeader! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .flags = b[0],
            .offshift = b[1],
            .nkeys = b[2],
            .offmask_hi = b[3],
            .off = try readU16LeSafe(b[4..6]),
            .offoff = try readU16LeSafe(b[6..8]),
            .hoff = try readU16LeSafe(b[8..10]),
            .hmask_lo = try readU16LeSafe(b[10..12]),
            .hmask_hi = try readU16LeSafe(b[12..14]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.flags);
        try buf.writeU8(_.offshift);
        try buf.writeU8(_.nkeys);
        try buf.writeU8(_.offmask_hi);
        try buf.writeU16Le(_.off);
        try buf.writeU16Le(_.offoff);
        try buf.writeU16Le(_.hoff);
        try buf.writeU16Le(_.hmask_lo);
        try buf.writeU16Le(_.hmask_hi);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (20 bytes).
pub struct TcSfqQopt {
    quantum: u32 = 0;
    perturb_period: i32 = 0;
    limit: u32 = 0;
    divisor: u32 = 0;
    flows: u32 = 0;

    pub const WIRE_LEN: usize = 20;

    pub static fn parse(b: []const u8): TcSfqQopt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .quantum = try readU32LeSafe(b[0..4]),
            .perturb_period = try readI32LeSafe(b[4..8]),
            .limit = try readU32LeSafe(b[8..12]),
            .divisor = try readU32LeSafe(b[12..16]),
            .flows = try readU32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.quantum);
        try buf.writeI32Le(_.perturb_period);
        try buf.writeU32Le(_.limit);
        try buf.writeU32Le(_.divisor);
        try buf.writeU32Le(_.flows);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (16 bytes).
pub struct TcRedQopt {
    limit: u32 = 0;
    qth_min: u32 = 0;
    qth_max: u32 = 0;
    wlog: u8 = 0;
    plog: u8 = 0;
    scell_log: u8 = 0;
    flags: u8 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): TcRedQopt! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .limit = try readU32LeSafe(b[0..4]),
            .qth_min = try readU32LeSafe(b[4..8]),
            .qth_max = try readU32LeSafe(b[8..12]),
            .wlog = b[12],
            .plog = b[13],
            .scell_log = b[14],
            .flags = b[15],
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.limit);
        try buf.writeU32Le(_.qth_min);
        try buf.writeU32Le(_.qth_max);
        try buf.writeU8(_.wlog);
        try buf.writeU8(_.plog);
        try buf.writeU8(_.scell_log);
        try buf.writeU8(_.flags);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (36 bytes).
pub struct TcCodelXstats {
    maxpacket: u32 = 0;
    count: u32 = 0;
    lastcount: u32 = 0;
    ldelay: u32 = 0;
    drop_next: i32 = 0;
    drop_overlimit: u32 = 0;
    ecn_mark: u32 = 0;
    dropping: u32 = 0;
    ce_mark: u32 = 0;

    pub const WIRE_LEN: usize = 36;

    pub static fn parse(b: []const u8): TcCodelXstats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .maxpacket = try readU32LeSafe(b[0..4]),
            .count = try readU32LeSafe(b[4..8]),
            .lastcount = try readU32LeSafe(b[8..12]),
            .ldelay = try readU32LeSafe(b[12..16]),
            .drop_next = try readI32LeSafe(b[16..20]),
            .drop_overlimit = try readU32LeSafe(b[20..24]),
            .ecn_mark = try readU32LeSafe(b[24..28]),
            .dropping = try readU32LeSafe(b[28..32]),
            .ce_mark = try readU32LeSafe(b[32..36]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.maxpacket);
        try buf.writeU32Le(_.count);
        try buf.writeU32Le(_.lastcount);
        try buf.writeU32Le(_.ldelay);
        try buf.writeI32Le(_.drop_next);
        try buf.writeU32Le(_.drop_overlimit);
        try buf.writeU32Le(_.ecn_mark);
        try buf.writeU32Le(_.dropping);
        try buf.writeU32Le(_.ce_mark);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (56 bytes).
pub struct TcCakeTinStats {
    threshold_rate: u32 = 0;
    target_us: u32 = 0;
    interval_us: u32 = 0;
    peak_delay_us: u32 = 0;
    avg_delay_us: u32 = 0;
    base_delay_us: u32 = 0;
    sent_packets: u32 = 0;
    sent_bytes: u64 = 0;
    way_indirect_hits: u32 = 0;
    way_misses: u32 = 0;
    way_collisions: u32 = 0;
    drops: u32 = 0;
    ecn_marks: u32 = 0;

    pub const WIRE_LEN: usize = 56;

    pub static fn parse(b: []const u8): TcCakeTinStats! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .threshold_rate = try readU32LeSafe(b[0..4]),
            .target_us = try readU32LeSafe(b[4..8]),
            .interval_us = try readU32LeSafe(b[8..12]),
            .peak_delay_us = try readU32LeSafe(b[12..16]),
            .avg_delay_us = try readU32LeSafe(b[16..20]),
            .base_delay_us = try readU32LeSafe(b[20..24]),
            .sent_packets = try readU32LeSafe(b[24..28]),
            .sent_bytes = try readU64LeSafe(b[28..36]),
            .way_indirect_hits = try readU32LeSafe(b[36..40]),
            .way_misses = try readU32LeSafe(b[40..44]),
            .way_collisions = try readU32LeSafe(b[44..48]),
            .drops = try readU32LeSafe(b[48..52]),
            .ecn_marks = try readU32LeSafe(b[52..56]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.threshold_rate);
        try buf.writeU32Le(_.target_us);
        try buf.writeU32Le(_.interval_us);
        try buf.writeU32Le(_.peak_delay_us);
        try buf.writeU32Le(_.avg_delay_us);
        try buf.writeU32Le(_.base_delay_us);
        try buf.writeU32Le(_.sent_packets);
        try buf.writeU64Le(_.sent_bytes);
        try buf.writeU32Le(_.way_indirect_hits);
        try buf.writeU32Le(_.way_misses);
        try buf.writeU32Le(_.way_collisions);
        try buf.writeU32Le(_.drops);
        try buf.writeU32Le(_.ecn_marks);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
