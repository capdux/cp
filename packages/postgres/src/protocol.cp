// packages/postgres/src/protocol.cp
// Pure-CP port of `postgres@4.2.0` `src/protocol.js`: PostgreSQL v3.0 frontend/backend wire framing.

const std = @import("std");
import { readU16BE, readU32BE, writeU16BE, writeU32BE } from "cap:bin";
import { WireFormat } from "./types.cp";

pub const PROTOCOL_VERSION_3_0: u32 = 196608; // (3 << 16) | 0
pub const SSL_REQUEST_CODE: u32 = 80877103;
pub const CANCEL_REQUEST_CODE: u32 = 80877102;
pub const GSSENC_REQUEST_CODE: u32 = 80877104;

// Frontend message type bytes
pub const FE_BIND: u8 = 'B';
pub const FE_CLOSE: u8 = 'C';
pub const FE_COPY_DATA: u8 = 'd';
pub const FE_COPY_DONE: u8 = 'c';
pub const FE_COPY_FAIL: u8 = 'f';
pub const FE_DESCRIBE: u8 = 'D';
pub const FE_EXECUTE: u8 = 'E';
pub const FE_FLUSH: u8 = 'H';
pub const FE_PARSE: u8 = 'P';
pub const FE_PASSWORD: u8 = 'p';
pub const FE_QUERY: u8 = 'Q';
pub const FE_SYNC: u8 = 'S';
pub const FE_TERMINATE: u8 = 'X';

// Backend message type bytes
pub const BE_AUTH: u8 = 'R';
pub const BE_BACKEND_KEY_DATA: u8 = 'K';
pub const BE_BIND_COMPLETE: u8 = '2';
pub const BE_CLOSE_COMPLETE: u8 = '3';
pub const BE_COMMAND_COMPLETE: u8 = 'C';
pub const BE_COPY_DATA: u8 = 'd';
pub const BE_COPY_DONE: u8 = 'c';
pub const BE_COPY_IN_RESPONSE: u8 = 'G';
pub const BE_COPY_OUT_RESPONSE: u8 = 'H';
pub const BE_DATA_ROW: u8 = 'D';
pub const BE_EMPTY_QUERY: u8 = 'I';
pub const BE_ERROR_RESPONSE: u8 = 'E';
pub const BE_NO_DATA: u8 = 'n';
pub const BE_NOTICE_RESPONSE: u8 = 'N';
pub const BE_NOTIFICATION: u8 = 'A';
pub const BE_PARAM_DESCRIPTION: u8 = 't';
pub const BE_PARAM_STATUS: u8 = 'S';
pub const BE_PARSE_COMPLETE: u8 = '1';
pub const BE_PORTAL_SUSPENDED: u8 = 's';
pub const BE_READY_FOR_QUERY: u8 = 'Z';
pub const BE_ROW_DESCRIPTION: u8 = 'T';

/// Big-endian PostgreSQL wire message writer (`Out` / `Writer` in `src/protocol.js`).
pub struct WireWriter {
    pub buf: std.ArrayListUnmanaged(u8);
    pub msgStart: usize;
    pub hasTag: bool;

    pub static fn init(): WireWriter {
        return WireWriter{
            buf: .empty,
            msgStart: 0,
            hasTag: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.msgStart = 0;
        _.hasTag = false;
    }

    pub fn beginTagged(*_, alloc: std.mem.Allocator, tag: u8): void! {
        _.msgStart = _.buf.items.len;
        _.hasTag = true;
        try _.buf.append(alloc, tag);
        try _.buf.appendSlice(alloc, "\x00\x00\x00\x00");
    }

    pub fn beginUntagged(*_, alloc: std.mem.Allocator): void! {
        _.msgStart = _.buf.items.len;
        _.hasTag = false;
        try _.buf.appendSlice(alloc, "\x00\x00\x00\x00");
    }

    pub fn finishMessage(*_) {
        const lenOffset = if (_.hasTag) _.msgStart + 1 else _.msgStart;
        const msgLen: u32 = u32(_.buf.items.len - lenOffset);
        writeU32BE(_.buf.items, lenOffset, msgLen);
    }

    pub fn writeU8(*_, alloc: std.mem.Allocator, v: u8): void! {
        try _.buf.append(alloc, v);
    }

    pub fn writeU16(*_, alloc: std.mem.Allocator, v: u16): void! {
        let tmp: [2]u8 = undefined;
        writeU16BE(&tmp, 0, v);
        try _.buf.appendSlice(alloc, &tmp);
    }

    pub fn writeI16(*_, alloc: std.mem.Allocator, v: i16): void! {
        const u: u16 = @bitCast(v);
        try _.writeU16(alloc, u);
    }

    pub fn writeU32(*_, alloc: std.mem.Allocator, v: u32): void! {
        let tmp: [4]u8 = undefined;
        writeU32BE(&tmp, 0, v);
        try _.buf.appendSlice(alloc, &tmp);
    }

    pub fn writeI32(*_, alloc: std.mem.Allocator, v: i32): void! {
        const u: u32 = @bitCast(v);
        try _.writeU32(alloc, u);
    }

    pub fn writeCString(*_, alloc: std.mem.Allocator, s: string): void! {
        try _.buf.appendSlice(alloc, s);
        try _.buf.append(alloc, 0);
    }

    pub fn writeBytes(*_, alloc: std.mem.Allocator, b: []const u8): void! {
        try _.buf.appendSlice(alloc, b);
    }

    /// Key-value parameter pair for StartupMessage.
    pub fn writeStartup(*_, alloc: std.mem.Allocator, user: string, database: string, appName: string): void! {
        try _.beginUntagged(alloc);
        try _.writeU32(alloc, PROTOCOL_VERSION_3_0);
        try _.writeCString(alloc, "user");
        try _.writeCString(alloc, user);
        if (database.len > 0) {
            try _.writeCString(alloc, "database");
            try _.writeCString(alloc, database);
        }
        if (appName.len > 0) {
            try _.writeCString(alloc, "application_name");
            try _.writeCString(alloc, appName);
        }
        try _.writeCString(alloc, "client_encoding");
        try _.writeCString(alloc, "UTF8");
        try _.writeU8(alloc, 0);
        _.finishMessage();
    }

    pub fn writeSslRequest(*_, alloc: std.mem.Allocator): void! {
        try _.beginUntagged(alloc);
        try _.writeU32(alloc, SSL_REQUEST_CODE);
        _.finishMessage();
    }

    pub fn writeCancelRequest(*_, alloc: std.mem.Allocator, pid: i32, secretKey: i32): void! {
        try _.beginUntagged(alloc);
        try _.writeU32(alloc, CANCEL_REQUEST_CODE);
        try _.writeI32(alloc, pid);
        try _.writeI32(alloc, secretKey);
        _.finishMessage();
    }

    pub fn writeQuery(*_, alloc: std.mem.Allocator, sql: string): void! {
        try _.beginTagged(alloc, FE_QUERY);
        try _.writeCString(alloc, sql);
        _.finishMessage();
    }

    pub fn writeParse(*_, alloc: std.mem.Allocator, stmtName: string, sql: string, paramOids: []const u32): void! {
        try _.beginTagged(alloc, FE_PARSE);
        try _.writeCString(alloc, stmtName);
        try _.writeCString(alloc, sql);
        try _.writeU16(alloc, u16(paramOids.len));
        let i: usize = 0;
        while (i < paramOids.len) {
            try _.writeU32(alloc, paramOids[i]);
            i += 1;
        }
        _.finishMessage();
    }

    pub fn writeBind(
        *_,
        alloc: std.mem.Allocator,
        portalName: string,
        stmtName: string,
        paramFormats: []const u16,
        params: []const ([]const u8)?,
        resultFormats: []const u16,
    ): void! {
        try _.beginTagged(alloc, FE_BIND);
        try _.writeCString(alloc, portalName);
        try _.writeCString(alloc, stmtName);
        try _.writeU16(alloc, u16(paramFormats.len));
        let i: usize = 0;
        while (i < paramFormats.len) {
            try _.writeU16(alloc, paramFormats[i]);
            i += 1;
        }
        try _.writeU16(alloc, u16(params.len));
        i = 0;
        while (i < params.len) {
            if (p := params[i]) {
                try _.writeI32(alloc, i32(p.len));
                try _.writeBytes(alloc, p);
            } else {
                try _.writeI32(alloc, -1);
            }
            i += 1;
        }
        try _.writeU16(alloc, u16(resultFormats.len));
        i = 0;
        while (i < resultFormats.len) {
            try _.writeU16(alloc, resultFormats[i]);
            i += 1;
        }
        _.finishMessage();
    }

    pub fn writeDescribe(*_, alloc: std.mem.Allocator, targetKind: u8, name: string): void! {
        try _.beginTagged(alloc, FE_DESCRIBE);
        try _.writeU8(alloc, targetKind); // 'S' statement or 'P' portal
        try _.writeCString(alloc, name);
        _.finishMessage();
    }

    pub fn writeExecute(*_, alloc: std.mem.Allocator, portalName: string, maxRows: u32): void! {
        try _.beginTagged(alloc, FE_EXECUTE);
        try _.writeCString(alloc, portalName);
        try _.writeU32(alloc, maxRows);
        _.finishMessage();
    }

    pub fn writeClose(*_, alloc: std.mem.Allocator, targetKind: u8, name: string): void! {
        try _.beginTagged(alloc, FE_CLOSE);
        try _.writeU8(alloc, targetKind);
        try _.writeCString(alloc, name);
        _.finishMessage();
    }

    pub fn writeSync(*_, alloc: std.mem.Allocator): void! {
        try _.beginTagged(alloc, FE_SYNC);
        _.finishMessage();
    }

    pub fn writeFlush(*_, alloc: std.mem.Allocator): void! {
        try _.beginTagged(alloc, FE_FLUSH);
        _.finishMessage();
    }

    pub fn writeTerminate(*_, alloc: std.mem.Allocator): void! {
        try _.beginTagged(alloc, FE_TERMINATE);
        _.finishMessage();
    }

    pub fn writePassword(*_, alloc: std.mem.Allocator, passwordOrHash: string): void! {
        try _.beginTagged(alloc, FE_PASSWORD);
        try _.writeCString(alloc, passwordOrHash);
        _.finishMessage();
    }

    pub fn writeSaslInitialResponse(*_, alloc: std.mem.Allocator, mechanism: string, initialData: []const u8): void! {
        try _.beginTagged(alloc, FE_PASSWORD);
        try _.writeCString(alloc, mechanism);
        try _.writeI32(alloc, i32(initialData.len));
        try _.writeBytes(alloc, initialData);
        _.finishMessage();
    }

    pub fn writeSaslResponse(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        try _.beginTagged(alloc, FE_PASSWORD);
        try _.writeBytes(alloc, data);
        _.finishMessage();
    }

    pub fn writeCopyData(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        try _.beginTagged(alloc, FE_COPY_DATA);
        try _.writeBytes(alloc, chunk);
        _.finishMessage();
    }

    pub fn writeCopyDone(*_, alloc: std.mem.Allocator): void! {
        try _.beginTagged(alloc, FE_COPY_DONE);
        _.finishMessage();
    }

    pub fn writeCopyFail(*_, alloc: std.mem.Allocator, reason: string): void! {
        try _.beginTagged(alloc, FE_COPY_FAIL);
        try _.writeCString(alloc, reason);
        _.finishMessage();
    }
}

/// Decoded raw backend wire frame (tag + body payload).
pub struct BackendFrame {
    pub tag: u8 = 0;
    pub payload: []const u8 = "";
    pub bytesConsumed: usize = 0;
}

/// Parse the next complete PostgreSQL backend message frame from a byte stream.
/// Returns `null` if more bytes are needed.
pub fn readBackendFrame(data: []const u8): BackendFrame? {
    if (data.len < 5) return null;
    const tag = data[0];
    const msgLen = usize((readU32BE(data, 1) ?? 0));
    if (msgLen < 4) return null;
    const totalLen = 1 + msgLen;
    if (data.len < totalLen) return null;
    return BackendFrame{
        tag: tag,
        payload: data[5..totalLen],
        bytesConsumed: totalLen,
    };
}

/// Column metadata decoded from `RowDescription` ('T').
pub struct ColumnMeta {
    pub name: string = "";
    pub tableOid: u32 = 0;
    pub columnAttr: i16 = 0;
    pub typeOid: u32 = 0;
    pub typeSize: i16 = 0;
    pub typeMod: i32 = 0;
    pub format: WireFormat = WireFormat.Text;
}

/// Parse `RowDescription` ('T') payload into column metadata list.
pub fn parseRowDescription(alloc: std.mem.Allocator, payload: []const u8): std.ArrayListUnmanaged(ColumnMeta)! {
    let cols: std.ArrayListUnmanaged(ColumnMeta) = .empty;
    errdefer cols.deinit(alloc);
    if (payload.len < 2) return cols;
    const count = usize((readU16BE(payload, 0) ?? 0));
    let pos: usize = 2;
    let i: usize = 0;
    while (i < count && pos < payload.len) {
        const nameStart = pos;
        while (pos < payload.len && payload[pos] != 0) pos += 1;
        const name = payload[nameStart..pos];
        if (pos >= payload.len) break;
        pos += 1; // NUL
        if (pos + 18 > payload.len) break;
        const tableOid = (readU32BE(payload, pos) ?? 0);
        const colAttr: i16 = @bitCast((readU16BE(payload, pos + 4) ?? 0));
        const typeOid = (readU32BE(payload, pos + 6) ?? 0);
        const typeSize: i16 = @bitCast((readU16BE(payload, pos + 10) ?? 0));
        const typeMod: i32 = @bitCast((readU32BE(payload, pos + 12) ?? 0));
        const fmtCode = (readU16BE(payload, pos + 16) ?? 0);
        pos += 18;
        try cols.append(alloc, ColumnMeta{
            name: name,
            tableOid: tableOid,
            columnAttr: colAttr,
            typeOid: typeOid,
            typeSize: typeSize,
            typeMod: typeMod,
            format: if (fmtCode == 1) WireFormat.Binary else WireFormat.Text,
        });
        i += 1;
    }
    return cols;
}

/// Parse `DataRow` ('D') payload into optional raw byte slices (`null` = SQL NULL).
pub fn parseDataRow(alloc: std.mem.Allocator, payload: []const u8): std.ArrayListUnmanaged(([]const u8)?)! {
    let cells: std.ArrayListUnmanaged(([]const u8)?) = .empty;
    errdefer cells.deinit(alloc);
    if (payload.len < 2) return cells;
    const count = usize((readU16BE(payload, 0) ?? 0));
    let pos: usize = 2;
    let i: usize = 0;
    while (i < count && pos + 4 <= payload.len) {
        const lenSigned: i32 = @bitCast((readU32BE(payload, pos) ?? 0));
        pos += 4;
        if (lenSigned < 0) {
            try cells.append(alloc, null);
        } else {
            const cellLen = usize(lenSigned);
            if (pos + cellLen > payload.len) break;
            try cells.append(alloc, payload[pos .. pos + cellLen]);
            pos += cellLen;
        }
        i += 1;
    }
    return cells;
}

/// Parsed `ParameterStatus` ('S') pair.
pub struct ParamStatus {
    pub name: string = "";
    pub value: string = "";
}

pub fn parseParameterStatus(payload: []const u8): ParamStatus {
    const nul1 = std.mem.indexOfScalar(u8, payload, 0) orelse return ParamStatus{};
    const name = payload[0..nul1];
    const rest = payload[nul1 + 1 ..];
    const nul2 = std.mem.indexOfScalar(u8, rest, 0) orelse rest.len;
    return ParamStatus{ name: name, value: rest[0..nul2] };
}

/// Parsed `BackendKeyData` ('K') process ID & secret cancel key.
pub struct BackendKeyData {
    pub processId: i32 = 0;
    pub secretKey: i32 = 0;
}

pub fn parseBackendKeyData(payload: []const u8): BackendKeyData {
    if (payload.len < 8) return BackendKeyData{};
    const pid: i32 = @bitCast((readU32BE(payload, 0) ?? 0));
    const key: i32 = @bitCast((readU32BE(payload, 4) ?? 0));
    return BackendKeyData{ processId: pid, secretKey: key };
}

/// Parsed `NotificationResponse` ('A') for LISTEN/NOTIFY.
pub struct NotificationMsg {
    pub processId: i32 = 0;
    pub channel: string = "";
    pub payload: string = "";
}

pub fn parseNotificationResponse(payload: []const u8): NotificationMsg {
    if (payload.len < 6) return NotificationMsg{};
    const pid: i32 = @bitCast((readU32BE(payload, 0) ?? 0));
    const rest1 = payload[4..];
    const nul1 = std.mem.indexOfScalar(u8, rest1, 0) orelse return NotificationMsg{ processId: pid };
    const channel = rest1[0..nul1];
    const rest2 = rest1[nul1 + 1 ..];
    const nul2 = std.mem.indexOfScalar(u8, rest2, 0) orelse rest2.len;
    return NotificationMsg{ processId: pid, channel: channel, payload: rest2[0..nul2] };
}

/// Parse `CommandComplete` ('C') tag and affected row count (`INSERT 0 1`, `SELECT 42`, `UPDATE 3`).
pub struct CommandTag {
    pub command: string = "";
    pub rowCount: usize = 0;
}

pub fn parseCommandComplete(payload: []const u8): CommandTag {
    const nul = std.mem.indexOfScalar(u8, payload, 0) orelse payload.len;
    const tag = payload[0..nul];
    let cmd = tag;
    if (sp := std.mem.indexOfScalar(u8, tag, ' ')) {
        cmd = tag[0..sp];
    }
    let count: usize = 0;
    if (lastSp := std.mem.lastIndexOfScalar(u8, tag, ' ')) {
        count = std.fmt.parseInt(usize, tag[lastSp + 1 ..], 10) catch 0;
    }
    return CommandTag{ command: cmd, rowCount: count };
}

/// Transaction state reported by `ReadyForQuery` ('Z').
pub enum TxIndicator {
    Idle = 'I',
    InTransaction = 'T',
    FailedTransaction = 'E',
}

pub fn parseReadyForQuery(payload: []const u8): TxIndicator {
    if (payload.len == 0) return TxIndicator.Idle;
    return switch (payload[0]) {
        'T' => TxIndicator.InTransaction,
        'E' => TxIndicator.FailedTransaction,
        else => TxIndicator.Idle,
    };
}
