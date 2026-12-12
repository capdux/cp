// Linux Netlink Connector (CnMsg, CbId) and Process Events Connector (ProcEvent)
// (mirrors neli/src/connector.rs).
const std = @import("std");
import { CnIdx, CnVal } from "./consts_nl.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";

/// Connector callback identifier (`struct cb_id`, 8 bytes).
pub struct CbId {
    idx: u32 = CnIdx.PROC;
    val: u32 = CnVal.PROC;

    pub static fn init(idx: u32, val: u32): CbId {
        return .{ .idx = idx, .val = val };
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU32Le(_.idx);
        try dst.appendU32Le(_.val);
    }

    pub static fn deserialize(r: *ByteReader): CbId! {
        const idx = try r.readU32Le();
        const val = try r.readU32Le();
        return .{ .idx = idx, .val = val };
    }

    pub fn eql(other: CbId): bool {
        return _.idx == other.idx && _.val == other.val;
    }
}

/// Connector message envelope (`struct cn_msg`, 20-byte header + data).
pub struct CnMsg {
    id: CbId = .{};
    seq: u32 = 0;
    ack: u32 = 0;
    len: u16 = 0;
    flags: u16 = 0;
    data: Buffer;

    pub static fn init(allocator: std.mem.Allocator, id: CbId, seq: u32, ack: u32, payload: []const u8): CnMsg! {
        if (payload.len > 0xFFFF) return NeliErr.InvalidLength;
        return .{
            .id = id,
            .seq = seq,
            .ack = ack,
            .len = @intCast(payload.len),
            .flags = 0,
            .data = try Buffer.fromSlice(allocator, payload),
        };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try _.id.serialize(dst);
        try dst.appendU32Le(_.seq);
        try dst.appendU32Le(_.ack);
        try dst.appendU16Le(@intCast(_.data.len()));
        try dst.appendU16Le(_.flags);
        try dst.appendSlice(_.data.asSlice());
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, bytes: []const u8): CnMsg! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < 20) return NeliErr.UnexpectedEof;
        const id = try CbId.deserialize(&r);
        const seq = try r.readU32Le();
        const ack = try r.readU32Le();
        const len = try r.readU16Le();
        const flags = try r.readU16Le();
        const data_bytes = try r.readBytes(@as(usize, len));
        return .{
            .id = id,
            .seq = seq,
            .ack = ack,
            .len = len,
            .flags = flags,
            .data = try Buffer.fromSlice(allocator, data_bytes),
        };
    }
}

/// Process connector multicast listen/ignore operation (`enum proc_cn_mcast_op`).
pub const ProcCnMcastOp = enum(u32) {
    listen = 1,
    ignore = 2,

    pub fn raw(): u32 {
        return @intFromEnum(_);
    }
};

/// Process event type bit flags (`PROC_EVENT_*`).
pub const ProcEventType = struct {
    pub const NONE: u32 = 0x0000_0000;
    pub const FORK: u32 = 0x0000_0001;
    pub const EXEC: u32 = 0x0000_0002;
    pub const UID: u32 = 0x0000_0004;
    pub const GID: u32 = 0x0000_0040;
    pub const SID: u32 = 0x0000_0080;
    pub const PTRACE: u32 = 0x0000_0100;
    pub const COMM: u32 = 0x0000_0200;
    pub const COREDUMP: u32 = 0x4000_0000;
    pub const EXIT: u32 = 0x8000_0000;
};

/// Process event union decoded from `CnMsg.data`.
pub const ProcEventData = union(enum) {
    ack: struct { err: u32 },
    fork: struct { parent_pid: i32, parent_tgid: i32, child_pid: i32, child_tgid: i32 },
    exec: struct { process_pid: i32, process_tgid: i32 },
    uid: struct { process_pid: i32, process_tgid: i32, ruid: u32, euid: u32 },
    gid: struct { process_pid: i32, process_tgid: i32, rgid: u32, egid: u32 },
    sid: struct { process_pid: i32, process_tgid: i32 },
    ptrace: struct { process_pid: i32, process_tgid: i32, tracer_pid: i32, tracer_tgid: i32 },
    comm: struct { process_pid: i32, process_tgid: i32, comm: [16]u8 },
    coredump: struct { process_pid: i32, process_tgid: i32 },
    exit: struct { process_pid: i32, process_tgid: i32, exit_code: u32, exit_signal: u32 },
    unknown: u32,
};

/// Full Linux `struct proc_event` (16-byte header: what, cpu, timestamp_ns + event body).
pub struct ProcEvent {
    what: u32;
    cpu: u32;
    timestamp_ns: u64;
    event_data: ProcEventData;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU32Le(_.what);
        try dst.appendU32Le(_.cpu);
        try dst.appendU64Le(_.timestamp_ns);
        switch (_.event_data) {
            .ack => |a| try dst.appendU32Le(a.err),
            .fork => |f| {
                try dst.appendI32Le(f.parent_pid);
                try dst.appendI32Le(f.parent_tgid);
                try dst.appendI32Le(f.child_pid);
                try dst.appendI32Le(f.child_tgid);
            },
            .exec => |e| {
                try dst.appendI32Le(e.process_pid);
                try dst.appendI32Le(e.process_tgid);
            },
            .uid => |u| {
                try dst.appendI32Le(u.process_pid);
                try dst.appendI32Le(u.process_tgid);
                try dst.appendU32Le(u.ruid);
                try dst.appendU32Le(u.euid);
            },
            .gid => |g| {
                try dst.appendI32Le(g.process_pid);
                try dst.appendI32Le(g.process_tgid);
                try dst.appendU32Le(g.rgid);
                try dst.appendU32Le(g.egid);
            },
            .sid => |s| {
                try dst.appendI32Le(s.process_pid);
                try dst.appendI32Le(s.process_tgid);
            },
            .ptrace => |p| {
                try dst.appendI32Le(p.process_pid);
                try dst.appendI32Le(p.process_tgid);
                try dst.appendI32Le(p.tracer_pid);
                try dst.appendI32Le(p.tracer_tgid);
            },
            .comm => |c| {
                try dst.appendI32Le(c.process_pid);
                try dst.appendI32Le(c.process_tgid);
                try dst.appendSlice(&c.comm);
            },
            .coredump => |cd| {
                try dst.appendI32Le(cd.process_pid);
                try dst.appendI32Le(cd.process_tgid);
            },
            .exit => |ex| {
                try dst.appendI32Le(ex.process_pid);
                try dst.appendI32Le(ex.process_tgid);
                try dst.appendU32Le(ex.exit_code);
                try dst.appendU32Le(ex.exit_signal);
            },
            .unknown => {},
        }
    }

    pub static fn deserialize(bytes: []const u8): ProcEvent! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < 16) return NeliErr.UnexpectedEof;
        const what = try r.readU32Le();
        const cpu = try r.readU32Le();
        const ts = try r.readU64Le();

        const data: ProcEventData = switch (what) {
            ProcEventType.NONE => .{ .ack = .{ .err = try r.readU32Le() } },
            ProcEventType.FORK => .{ .fork = .{
                .parent_pid = try r.readI32Le(),
                .parent_tgid = try r.readI32Le(),
                .child_pid = try r.readI32Le(),
                .child_tgid = try r.readI32Le(),
            } },
            ProcEventType.EXEC => .{ .exec = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
            } },
            ProcEventType.UID => .{ .uid = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
                .ruid = try r.readU32Le(),
                .euid = try r.readU32Le(),
            } },
            ProcEventType.GID => .{ .gid = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
                .rgid = try r.readU32Le(),
                .egid = try r.readU32Le(),
            } },
            ProcEventType.SID => .{ .sid = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
            } },
            ProcEventType.PTRACE => .{ .ptrace = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
                .tracer_pid = try r.readI32Le(),
                .tracer_tgid = try r.readI32Le(),
            } },
            ProcEventType.COMM => blk: {
                const pid = try r.readI32Le();
                const tgid = try r.readI32Le();
                const raw_comm = try r.readBytes(16);
                let arr: [16]u8 = undefined;
                @memcpy(&arr, raw_comm);
                break :blk .{ .comm = .{ .process_pid = pid, .process_tgid = tgid, .comm = arr } };
            },
            ProcEventType.COREDUMP => .{ .coredump = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
            } },
            ProcEventType.EXIT => .{ .exit = .{
                .process_pid = try r.readI32Le(),
                .process_tgid = try r.readI32Le(),
                .exit_code = try r.readU32Le(),
                .exit_signal = try r.readU32Le(),
            } },
            else => .{ .unknown = what },
        };

        return .{
            .what = what,
            .cpu = cpu,
            .timestamp_ns = ts,
            .event_data = data,
        };
    }
}
