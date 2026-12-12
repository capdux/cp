// Linux NETLINK_AUDIT status, control, and audit record codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// Linux Audit Netlink message types (`AUDIT_*` from `<linux/audit.h>`).
pub const AuditMsgType = struct {
    pub const GET: u16 = 1000;
    pub const SET: u16 = 1001;
    pub const LIST_RULES: u16 = 1013;
    pub const ADD_RULE: u16 = 1011;
    pub const DEL_RULE: u16 = 1012;
    pub const USER: u16 = 1005;
    pub const LOGIN: u16 = 1006;
    pub const WATCH_INS: u16 = 1007;
    pub const WATCH_REM: u16 = 1008;
    pub const WATCH_LIST: u16 = 1009;
    pub const SIGNAL_INFO: u16 = 1010;
    pub const GET_FEATURE: u16 = 1019;
    pub const SET_FEATURE: u16 = 1020;
    pub const SYSCALL: u16 = 1300;
    pub const PATH: u16 = 1302;
    pub const IPC: u16 = 1303;
    pub const SOCKETCALL: u16 = 1304;
    pub const CONFIG_CHANGE: u16 = 1305;
    pub const SOCKADDR: u16 = 1306;
    pub const CWD: u16 = 1307;
    pub const EXECVE: u16 = 1309;
    pub const PROCTITLE: u16 = 1327;
};

/// `audit_status.mask` bit flags (`AUDIT_STATUS_*`).
pub const AuditStatusMask = struct {
    pub const ENABLED: u32 = 0x0001;
    pub const FAILURE: u32 = 0x0002;
    pub const PID: u32 = 0x0004;
    pub const RATE_LIMIT: u32 = 0x0008;
    pub const BACKLOG_LIMIT: u32 = 0x0010;
    pub const BACKLOG_WAIT_TIME: u32 = 0x0020;
    pub const LOST: u32 = 0x0040;
};

/// Linux `struct audit_status` (44 bytes).
pub struct AuditStatus {
    mask: u32 = 0;
    enabled: u32 = 0;
    failure: u32 = 0;
    pid: u32 = 0;
    rate_limit: u32 = 0;
    backlog_limit: u32 = 0;
    lost: u32 = 0;
    backlog: u32 = 0;
    feature_bitmap: u32 = 0;
    backlog_wait_time: u32 = 0;
    backlog_wait_time_actual: u32 = 0;

    pub const WIRE_SIZE: usize = 44;

    pub static fn enableForPid(pid: u32): AuditStatus {
        return .{
            .mask = AuditStatusMask.ENABLED | AuditStatusMask.PID,
            .enabled = 1,
            .pid = pid,
        };
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU32Le(_.mask);
        try dst.appendU32Le(_.enabled);
        try dst.appendU32Le(_.failure);
        try dst.appendU32Le(_.pid);
        try dst.appendU32Le(_.rate_limit);
        try dst.appendU32Le(_.backlog_limit);
        try dst.appendU32Le(_.lost);
        try dst.appendU32Le(_.backlog);
        try dst.appendU32Le(_.feature_bitmap);
        try dst.appendU32Le(_.backlog_wait_time);
        try dst.appendU32Le(_.backlog_wait_time_actual);
    }

    pub fn toSetRequest(allocator: std.mem.Allocator, seq: u32): Nlmsghdr! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
        return Nlmsghdr.init(AuditMsgType.SET, flags, seq, 0, .{ .payload = buf });
    }

    pub static fn deserialize(bytes: []const u8): AuditStatus! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < 32) return NeliErr.UnexpectedEof;
        let out = AuditStatus{
            .mask = try r.readU32Le(),
            .enabled = try r.readU32Le(),
            .failure = try r.readU32Le(),
            .pid = try r.readU32Le(),
            .rate_limit = try r.readU32Le(),
            .backlog_limit = try r.readU32Le(),
            .lost = try r.readU32Le(),
            .backlog = try r.readU32Le(),
        };
        if (r.remaining() >= 4) out.feature_bitmap = try r.readU32Le();
        if (r.remaining() >= 4) out.backlog_wait_time = try r.readU32Le();
        if (r.remaining() >= 4) out.backlog_wait_time_actual = try r.readU32Le();
        return out;
    }
}

/// Build an `AUDIT_GET` request message.
pub fn buildAuditGetStatus(seq: u32): Nlmsghdr {
    const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
    return Nlmsghdr.init(AuditMsgType.GET, flags, seq, 0, .{ .empty = {} });
}

/// Parsed key=value field inside a Linux Audit text record (e.g. `audit(1700000000.123:45): pid=100 uid=0`).
pub struct AuditField {
    key: []const u8;
    value: []const u8;
}

/// Extract a key=value field from a textual Linux Audit event body.
pub fn findAuditField(record: []const u8, key: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < record.len) {
        while (pos < record.len && record[pos] == ' ') {
            pos += 1;
        }
        if (pos >= record.len) break;
        const start = pos;
        let in_quotes = false;
        while (pos < record.len) {
            if (record[pos] == '"') {
                in_quotes = !in_quotes;
            } else if (record[pos] == ' ' && !in_quotes) {
                break;
            }
            pos += 1;
        }
        const token = record[start..pos];
        if (eq := std.mem.indexOfScalar(u8, token, '=')) {
            if (std.mem.eql(u8, token[0..eq], key)) {
                let val = token[eq + 1..];
                if (val.len >= 2 && val[0] == '"' && val[val.len - 1] == '"') {
                    val = val[1..val.len - 1];
                }
                return val;
            }
        }
    }
    return null;
}
