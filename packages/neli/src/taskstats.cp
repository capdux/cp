// Linux Taskstats Generic Netlink ("TASKSTATS") protocol constants and accounting record codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { Genlmsghdr } from "./genl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

pub const TASKSTATS_GENL_NAME: []const u8 = "TASKSTATS";
pub const TASKSTATS_GENL_VERSION: u8 = 1;

/// Taskstats Generic Netlink commands (`TASKSTATS_CMD_*`).
pub const TaskstatsCmd = struct {
    pub const UNSPEC: u8 = 0;
    pub const GET: u8 = 1;
    pub const NEW: u8 = 2;
};

/// Taskstats Generic Netlink command attributes (`TASKSTATS_CMD_ATTR_*`).
pub const TaskstatsCmdAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const PID: u16 = 1;
    pub const TGID: u16 = 2;
    pub const REGISTER_CPUMASK: u16 = 3;
    pub const DEREGISTER_CPUMASK: u16 = 4;
};

/// Taskstats response attributes (`TASKSTATS_TYPE_*`).
pub const TaskstatsType = struct {
    pub const UNSPEC: u16 = 0;
    pub const PID: u16 = 1;
    pub const TGID: u16 = 2;
    pub const STATS: u16 = 3;
    pub const AGGR_PID: u16 = 4;
    pub const AGGR_TGID: u16 = 5;
    pub const NULL: u16 = 6;
};

/// Core delay & CPU accounting summary matching the leading fields of Linux `struct taskstats`.
pub struct TaskstatsSummary {
    version: u16 = 0;
    ac_exitcode: u32 = 0;
    ac_flag: u8 = 0;
    ac_nice: u8 = 0;
    cpu_count: u64 = 0;
    cpu_delay_total: u64 = 0;
    blkio_count: u64 = 0;
    blkio_delay_total: u64 = 0;
    swapin_count: u64 = 0;
    swapin_delay_total: u64 = 0;
    cpu_run_real_total: u64 = 0;
    cpu_run_virtual_total: u64 = 0;

    pub const WIRE_SIZE: usize = 72;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU16Le(_.version);
        try dst.appendU16Le(0); // pad
        try dst.appendU32Le(_.ac_exitcode);
        try dst.appendByte(_.ac_flag);
        try dst.appendByte(_.ac_nice);
        try dst.appendU16Le(0);
        try dst.appendU32Le(0); // align to 8 bytes (offset 16)
        try dst.appendU64Le(_.cpu_count);
        try dst.appendU64Le(_.cpu_delay_total);
        try dst.appendU64Le(_.blkio_count);
        try dst.appendU64Le(_.blkio_delay_total);
        try dst.appendU64Le(_.swapin_count);
        try dst.appendU64Le(_.swapin_delay_total);
        try dst.appendU64Le(_.cpu_run_real_total);
        try dst.appendU64Le(_.cpu_run_virtual_total);
    }

    pub static fn deserialize(bytes: []const u8): TaskstatsSummary! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const ver = try r.readU16Le();
        try r.skip(2);
        const exitcode = try r.readU32Le();
        const flag = try r.readU8();
        const nice = try r.readU8();
        try r.skip(6);
        return .{
            .version = ver,
            .ac_exitcode = exitcode,
            .ac_flag = flag,
            .ac_nice = nice,
            .cpu_count = try r.readU64Le(),
            .cpu_delay_total = try r.readU64Le(),
            .blkio_count = try r.readU64Le(),
            .blkio_delay_total = try r.readU64Le(),
            .swapin_count = try r.readU64Le(),
            .swapin_delay_total = try r.readU64Le(),
            .cpu_run_real_total = try r.readU64Le(),
            .cpu_run_virtual_total = try r.readU64Le(),
        };
    }

    pub fn avgCpuDelayNs(): u64 {
        if (_.cpu_count == 0) return 0;
        return _.cpu_delay_total / _.cpu_count;
    }

    pub fn avgBlkioDelayNs(): u64 {
        if (_.blkio_count == 0) return 0;
        return _.blkio_delay_total / _.blkio_count;
    }
}

/// Build a `TASKSTATS_CMD_GET` request querying per-PID statistics.
pub fn buildTaskstatsGetPidReq(allocator: std.mem.Allocator, family_id: u16, pid: u32, seq: u32): Nlmsghdr! {
    let genl = Genlmsghdr.init(allocator, TaskstatsCmd.GET, TASKSTATS_GENL_VERSION);
    defer genl.deinit();
    try genl.attrs.pushU32(TaskstatsCmdAttr.PID, pid);
    const body = try genl.toBytes(allocator);
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
    return Nlmsghdr.init(family_id, flags, seq, 0, .{ .payload = body });
}
