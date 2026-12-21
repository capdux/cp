// Source: cp/lib/pgwire/codec.cp (PostgreSQL v3.0 Wire Protocol Binary Codec)

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import * as types from "./types.cp";

pub const PgError = types.PgError;
pub const PgTxStatus = types.PgTxStatus;
pub const PgKv = types.PgKv;
pub const PgColumnDesc = types.PgColumnDesc;
pub const PgFieldError = types.PgFieldError;
pub const PgAuthKind = types.PgAuthKind;
pub const PgFrontendMsg = types.PgFrontendMsg;
pub const PgBackendMsg = types.PgBackendMsg;

fn _byteSliceDummy(): []const u8 {
    return "";
}
const ByteSlice = @TypeOf(_byteSliceDummy());
fn _optBytesDummy(): ([]const u8)? {
    return null;
}
const OptBytes = @TypeOf(_optBytesDummy());

fn writeU16(list: *OwnedBytes, val: u16): !void {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(u16, &buf, val, .big);
    list.appendSlice(&buf) catch return error.OutOfMemory;
}

fn writeI16(list: *OwnedBytes, val: i16): !void {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(i16, &buf, val, .big);
    list.appendSlice(&buf) catch return error.OutOfMemory;
}

fn writeU32(list: *OwnedBytes, val: u32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, val, .big);
    list.appendSlice(&buf) catch return error.OutOfMemory;
}

fn writeI32(list: *OwnedBytes, val: i32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(i32, &buf, val, .big);
    list.appendSlice(&buf) catch return error.OutOfMemory;
}

fn writeCString(list: *OwnedBytes, s: []const u8): !void {
    list.appendSlice(s) catch return error.OutOfMemory;
    list.appendByte(0) catch return error.OutOfMemory;
}

fn patchLengthAt(list: *OwnedBytes, offset: usize, len_val: usize) {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, @intCast(len_val), .big);
    @memcpy(list.buf[offset .. offset + 4], &buf);
}

pub fn encodeFrontendMsg(alloc: std.mem.Allocator, msg: PgFrontendMsg): ![]u8 {
    let list = OwnedBytes.init(alloc);
    errdefer list.deinit();

    switch (msg) {
        .startup => |kvs| {
            try writeU32(&list, 0);
            try writeU32(&list, types.PG_PROTOCOL_VERSION_3_0);
            for (kv of kvs) {
                try writeCString(&list, kv.key);
                try writeCString(&list, kv.value);
            }
            list.appendByte(0) catch return error.OutOfMemory;
            patchLengthAt(&list, 0, list.length());
        },
        .ssl_request => {
            try writeU32(&list, 8);
            try writeU32(&list, types.PG_SSL_REQUEST_CODE);
        },
        .query => |sql| {
            list.appendByte('Q') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, sql);
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .parse => |p| {
            list.appendByte('P') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, p.statement);
            try writeCString(&list, p.query);
            try writeU16(&list, @intCast(p.param_types.len));
            for (oid of p.param_types) {
                try writeU32(&list, oid);
            }
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .bind => |b| {
            list.appendByte('B') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, b.portal);
            try writeCString(&list, b.statement);
            try writeU16(&list, @intCast(b.param_formats.len));
            for (fmt of b.param_formats) {
                try writeI16(&list, fmt);
            }
            try writeU16(&list, @intCast(b.params.len));
            for (param_opt of b.params) {
                if (param := param_opt) {
                    try writeI32(&list, @intCast(param.len));
                    list.appendSlice(param) catch return error.OutOfMemory;
                } else {
                    try writeI32(&list, -1);
                }
            }
            try writeU16(&list, @intCast(b.result_formats.len));
            for (fmt of b.result_formats) {
                try writeI16(&list, fmt);
            }
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .execute => |e| {
            list.appendByte('E') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, e.portal);
            try writeI32(&list, e.max_rows);
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .sync => {
            list.appendByte('S') catch return error.OutOfMemory;
            try writeU32(&list, 4);
        },
        .terminate => {
            list.appendByte('X') catch return error.OutOfMemory;
            try writeU32(&list, 4);
        },
        .password => |pw| {
            list.appendByte('p') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, pw);
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .unknown => |u| {
            list.appendByte(u.tag) catch return error.OutOfMemory;
            try writeU32(&list, @intCast(4 + u.payload.len));
            list.appendSlice(u.payload) catch return error.OutOfMemory;
        },
    }

    return list.toOwnedSlice() catch return error.OutOfMemory;
}

fn writeFieldError(list: *OwnedBytes, tag: u8, err_msg: PgFieldError): !void {
    list.appendByte(tag) catch return error.OutOfMemory;
    try writeU32(list, 0);
    if (err_msg.severity.len > 0) {
        list.appendByte('S') catch return error.OutOfMemory;
        try writeCString(list, err_msg.severity);
    }
    if (err_msg.code.len > 0) {
        list.appendByte('C') catch return error.OutOfMemory;
        try writeCString(list, err_msg.code);
    }
    if (err_msg.message.len > 0) {
        list.appendByte('M') catch return error.OutOfMemory;
        try writeCString(list, err_msg.message);
    }
    if (d := err_msg.detail) {
        list.appendByte('D') catch return error.OutOfMemory;
        try writeCString(list, d);
    }
    if (h := err_msg.hint) {
        list.appendByte('H') catch return error.OutOfMemory;
        try writeCString(list, h);
    }
    list.appendByte(0) catch return error.OutOfMemory;
    patchLengthAt(list, 1, list.length() - 1);
}

pub fn encodeBackendMsg(alloc: std.mem.Allocator, msg: PgBackendMsg): ![]u8 {
    let list = OwnedBytes.init(alloc);
    errdefer list.deinit();

    switch (msg) {
        .authentication => |auth| {
            list.appendByte('R') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            switch (auth) {
                .ok => try writeU32(&list, 0),
                .kerberos_v5 => try writeU32(&list, 2),
                .cleartext_password => try writeU32(&list, 3),
                .md5_password => |salt| {
                    try writeU32(&list, 5);
                    list.appendSlice(&salt) catch return error.OutOfMemory;
                },
                .scm_credential => try writeU32(&list, 6),
                .gss => try writeU32(&list, 7),
                .sspi => try writeU32(&list, 9),
                .sasl => |mechs| {
                    try writeU32(&list, 10);
                    for (m of mechs) {
                        try writeCString(&list, m);
                    }
                    list.appendByte(0) catch return error.OutOfMemory;
                },
                .sasl_continue => |data| {
                    try writeU32(&list, 11);
                    list.appendSlice(data) catch return error.OutOfMemory;
                },
                .sasl_final => |data| {
                    try writeU32(&list, 12);
                    list.appendSlice(data) catch return error.OutOfMemory;
                },
                .unknown => |code| try writeU32(&list, code),
            }
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .parameter_status => |ps| {
            list.appendByte('S') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, ps.name);
            try writeCString(&list, ps.value);
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .backend_key_data => |bk| {
            list.appendByte('K') catch return error.OutOfMemory;
            try writeU32(&list, 12);
            try writeI32(&list, bk.process_id);
            try writeI32(&list, bk.secret_key);
        },
        .ready_for_query => |status| {
            list.appendByte('Z') catch return error.OutOfMemory;
            try writeU32(&list, 5);
            list.appendByte(@intFromEnum(status)) catch return error.OutOfMemory;
        },
        .row_description => |cols| {
            list.appendByte('T') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeU16(&list, @intCast(cols.len));
            for (col of cols) {
                try writeCString(&list, col.name);
                try writeU32(&list, col.table_oid);
                try writeI16(&list, col.column_attr);
                try writeU32(&list, col.type_oid);
                try writeI16(&list, col.type_size);
                try writeI32(&list, col.type_modifier);
                try writeI16(&list, col.format_code);
            }
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .data_row => |row| {
            list.appendByte('D') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeU16(&list, @intCast(row.len));
            for (cell_opt of row) {
                if (cell := cell_opt) {
                    try writeI32(&list, @intCast(cell.len));
                    list.appendSlice(cell) catch return error.OutOfMemory;
                } else {
                    try writeI32(&list, -1);
                }
            }
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .command_complete => |tag| {
            list.appendByte('C') catch return error.OutOfMemory;
            try writeU32(&list, 0);
            try writeCString(&list, tag);
            patchLengthAt(&list, 1, list.length() - 1);
        },
        .empty_query_response => {
            list.appendByte('I') catch return error.OutOfMemory;
            try writeU32(&list, 4);
        },
        .parse_complete => {
            list.appendByte('1') catch return error.OutOfMemory;
            try writeU32(&list, 4);
        },
        .bind_complete => {
            list.appendByte('2') catch return error.OutOfMemory;
            try writeU32(&list, 4);
        },
        .error_response => |err_msg| {
            try writeFieldError(&list, 'E', err_msg);
        },
        .notice_response => |notice_msg| {
            try writeFieldError(&list, 'N', notice_msg);
        },
        .unknown => |u| {
            list.appendByte(u.tag) catch return error.OutOfMemory;
            try writeU32(&list, @intCast(4 + u.payload.len));
            list.appendSlice(u.payload) catch return error.OutOfMemory;
        },
    }

    return list.toOwnedSlice() catch return error.OutOfMemory;
}

struct Cursor {
    data: []const u8,
    pos: usize,

    fn remaining(): usize {
        return _.data.len - _.pos;
    }

    fn readU8(*_): !u8 {
        if (_.pos >= _.data.len) {
            return PgError.UnexpectedEof;
        }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    fn readU16(*_): !u16 {
        if (_.remaining() < 2) {
            return PgError.UnexpectedEof;
        }
        const v = std.mem.readInt(u16, _.data[_.pos..][0..2], .big);
        _.pos += 2;
        return v;
    }

    fn readI16(*_): !i16 {
        if (_.remaining() < 2) {
            return PgError.UnexpectedEof;
        }
        const v = std.mem.readInt(i16, _.data[_.pos..][0..2], .big);
        _.pos += 2;
        return v;
    }

    fn readU32(*_): !u32 {
        if (_.remaining() < 4) {
            return PgError.UnexpectedEof;
        }
        const v = std.mem.readInt(u32, _.data[_.pos..][0..4], .big);
        _.pos += 4;
        return v;
    }

    fn readI32(*_): !i32 {
        if (_.remaining() < 4) {
            return PgError.UnexpectedEof;
        }
        const v = std.mem.readInt(i32, _.data[_.pos..][0..4], .big);
        _.pos += 4;
        return v;
    }

    fn readBytes(*_, len: usize): ![]const u8 {
        if (_.remaining() < len) {
            return PgError.UnexpectedEof;
        }
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    fn readCString(*_): ![]const u8 {
        const start = _.pos;
        while (_.pos < _.data.len) {
            if (_.data[_.pos] == 0) {
                const slice = _.data[start.._.pos];
                _.pos += 1;
                return slice;
            }
            _.pos += 1;
        }
        return PgError.UnexpectedEof;
    }
}

pub fn decodeFrontendPayload(alloc: std.mem.Allocator, tag_opt: u8?, payload: []const u8): !PgFrontendMsg {
    let cur = Cursor{ .data = payload, .pos = 0 };

    if (tag_opt == null) {
        const code = try cur.readU32();
        if (code == types.PG_SSL_REQUEST_CODE) {
            if (cur.remaining() != 0) {
                return PgError.InvalidPacket;
            }
            return PgFrontendMsg.ssl_request;
        }
        if (code != types.PG_PROTOCOL_VERSION_3_0) {
            return PgError.InvalidPacket;
        }
        let kvs = ManagedVec<PgKv>.init(alloc);
        defer kvs.deinit();
        errdefer {
            for (kv of kvs.asSlice()) {
                unsafe {
                    alloc.free(kv.key);
                    alloc.free(kv.value);
                }
            }
        }
        while (cur.remaining() > 0) {
            const b = cur.data[cur.pos];
            if (b == 0) {
                cur.pos += 1;
                break;
            }
            const k_slice = try cur.readCString();
            const v_slice = try cur.readCString();
            const k_dup = unsafe { alloc.dupe(u8, k_slice) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(k_dup); } }
            const v_dup = unsafe { alloc.dupe(u8, v_slice) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(v_dup); } }
            kvs.push(PgKv{ .key = k_dup, .value = v_dup }) catch return error.OutOfMemory;
        }
        const out = unsafe { alloc.alloc(PgKv, kvs.length()) } catch return error.OutOfMemory;
        if (kvs.length() > 0) @memcpy(out, kvs.asSlice());
        return PgFrontendMsg{ .startup = out };
    }

    const tag = tag_opt.?;
    switch (tag) {
        'Q' => {
            const sql = try cur.readCString();
            return PgFrontendMsg{ .query = unsafe { alloc.dupe(u8, sql) } catch return error.OutOfMemory };
        },
        'P' => {
            const stmt_s = try cur.readCString();
            const query_s = try cur.readCString();
            const count = try cur.readU16();
            let oids = unsafe { alloc.alloc(u32, count) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(oids); } }
            let i: usize = 0;
            while (i < count) {
                oids[i] = try cur.readU32();
                i += 1;
            }
            const stmt_dup = unsafe { alloc.dupe(u8, stmt_s) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(stmt_dup); } }
            const query_dup = unsafe { alloc.dupe(u8, query_s) } catch return error.OutOfMemory;
            return PgFrontendMsg{
                .parse = .{
                    .statement = stmt_dup,
                    .query = query_dup,
                    .param_types = oids,
                },
            };
        },
        'B' => {
            const portal_s = try cur.readCString();
            const stmt_s = try cur.readCString();

            const pfmt_count = try cur.readU16();
            let pfmts = unsafe { alloc.alloc(i16, pfmt_count) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(pfmts); } }
            let i: usize = 0;
            while (i < pfmt_count) {
                pfmts[i] = try cur.readI16();
                i += 1;
            }

            const param_count = try cur.readU16();
            let params = unsafe { alloc.alloc(OptBytes, param_count) } catch return error.OutOfMemory;
            let filled_params: usize = 0;
            errdefer {
                let j: usize = 0;
                while (j < filled_params) {
                    if (p := params[j]) {
                        unsafe { alloc.free(p); }
                    }
                    j += 1;
                }
                unsafe { alloc.free(params); }
            }
            i = 0;
            while (i < param_count) {
                const len_i32 = try cur.readI32();
                if (len_i32 == -1) {
                    params[i] = null;
                } else if (len_i32 < -1) {
                    return PgError.InvalidPacket;
                } else {
                    const bytes = try cur.readBytes(@intCast(len_i32));
                    params[i] = unsafe { alloc.dupe(u8, bytes) } catch return error.OutOfMemory;
                }
                filled_params += 1;
                i += 1;
            }

            const rfmt_count = try cur.readU16();
            let rfmts = unsafe { alloc.alloc(i16, rfmt_count) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(rfmts); } }
            i = 0;
            while (i < rfmt_count) {
                rfmts[i] = try cur.readI16();
                i += 1;
            }

            const portal_dup = unsafe { alloc.dupe(u8, portal_s) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(portal_dup); } }
            const stmt_dup = unsafe { alloc.dupe(u8, stmt_s) } catch return error.OutOfMemory;

            return PgFrontendMsg{
                .bind = .{
                    .portal = portal_dup,
                    .statement = stmt_dup,
                    .param_formats = pfmts,
                    .params = params,
                    .result_formats = rfmts,
                },
            };
        },
        'E' => {
            const portal_s = try cur.readCString();
            const max_rows = try cur.readI32();
            return PgFrontendMsg{
                .execute = .{
                    .portal = unsafe { alloc.dupe(u8, portal_s) } catch return error.OutOfMemory,
                    .max_rows = max_rows,
                },
            };
        },
        'S' => {
            if (cur.remaining() != 0) {
                return PgError.InvalidPacket;
            }
            return PgFrontendMsg.sync;
        },
        'X' => {
            if (cur.remaining() != 0) {
                return PgError.InvalidPacket;
            }
            return PgFrontendMsg.terminate;
        },
        'p' => {
            const pw = try cur.readCString();
            return PgFrontendMsg{ .password = unsafe { alloc.dupe(u8, pw) } catch return error.OutOfMemory };
        },
        else => {
            return PgFrontendMsg{
                .unknown = .{
                    .tag = tag,
                    .payload = unsafe { alloc.dupe(u8, payload) } catch return error.OutOfMemory,
                },
            };
        },
    }
}

fn decodeFieldError(alloc: std.mem.Allocator, cur: *Cursor): !PgFieldError {
    let severity: []const u8 = "";
    let code: []const u8 = "";
    let message: []const u8 = "";
    let detail: ([]const u8)? = null;
    let hint: ([]const u8)? = null;

    errdefer {
        if (severity.len > 0) unsafe { alloc.free(severity); }
        if (code.len > 0) unsafe { alloc.free(code); }
        if (message.len > 0) unsafe { alloc.free(message); }
        if (d := detail) unsafe { alloc.free(d); }
        if (h := hint) unsafe { alloc.free(h); }
    }

    while (cur.remaining() > 0) {
        const field_type = try cur.readU8();
        if (field_type == 0) {
            break;
        }
        const val = try cur.readCString();
        switch (field_type) {
            'S' => {
                if (severity.len > 0) unsafe { alloc.free(severity); }
                severity = unsafe { alloc.dupe(u8, val) } catch return error.OutOfMemory;
            },
            'C' => {
                if (code.len > 0) unsafe { alloc.free(code); }
                code = unsafe { alloc.dupe(u8, val) } catch return error.OutOfMemory;
            },
            'M' => {
                if (message.len > 0) unsafe { alloc.free(message); }
                message = unsafe { alloc.dupe(u8, val) } catch return error.OutOfMemory;
            },
            'D' => {
                if (d := detail) unsafe { alloc.free(d); }
                detail = unsafe { alloc.dupe(u8, val) } catch return error.OutOfMemory;
            },
            'H' => {
                if (h := hint) unsafe { alloc.free(h); }
                hint = unsafe { alloc.dupe(u8, val) } catch return error.OutOfMemory;
            },
            else => {},
        }
    }

    return PgFieldError{
        .severity = severity,
        .code = code,
        .message = message,
        .detail = detail,
        .hint = hint,
    };
}

pub fn decodeBackendPayload(alloc: std.mem.Allocator, tag: u8, payload: []const u8): !PgBackendMsg {
    let cur = Cursor{ .data = payload, .pos = 0 };

    switch (tag) {
        'R' => {
            const auth_code = try cur.readU32();
            switch (auth_code) {
                0 => return PgBackendMsg{ .authentication = PgAuthKind.ok },
                2 => return PgBackendMsg{ .authentication = PgAuthKind.kerberos_v5 },
                3 => return PgBackendMsg{ .authentication = PgAuthKind.cleartext_password },
                5 => {
                    const salt_bytes = try cur.readBytes(4);
                    let salt: [4]u8 = undefined;
                    @memcpy(&salt, salt_bytes);
                    return PgBackendMsg{ .authentication = PgAuthKind{ .md5_password = salt } };
                },
                6 => return PgBackendMsg{ .authentication = PgAuthKind.scm_credential },
                7 => return PgBackendMsg{ .authentication = PgAuthKind.gss },
                9 => return PgBackendMsg{ .authentication = PgAuthKind.sspi },
                10 => {
                    let mechs = ManagedVec<ByteSlice>.init(alloc);
                    defer mechs.deinit();
                    errdefer {
                        for (m of mechs.asSlice()) {
                            unsafe { alloc.free(m); }
                        }
                    }
                    while (cur.remaining() > 0) {
                        if (cur.data[cur.pos] == 0) {
                            cur.pos += 1;
                            break;
                        }
                        const m = try cur.readCString();
                        const m_dup = unsafe { alloc.dupe(u8, m) } catch return error.OutOfMemory;
                        errdefer { unsafe { alloc.free(m_dup); } }
                        mechs.push(m_dup) catch return error.OutOfMemory;
                    }
                    const out = unsafe { alloc.alloc(ByteSlice, mechs.length()) } catch return error.OutOfMemory;
                    if (mechs.length() > 0) @memcpy(out, mechs.asSlice());
                    return PgBackendMsg{ .authentication = PgAuthKind{ .sasl = out } };
                },
                11 => {
                    const rest = cur.data[cur.pos..];
                    return PgBackendMsg{ .authentication = PgAuthKind{ .sasl_continue = unsafe { alloc.dupe(u8, rest) } catch return error.OutOfMemory } };
                },
                12 => {
                    const rest = cur.data[cur.pos..];
                    return PgBackendMsg{ .authentication = PgAuthKind{ .sasl_final = unsafe { alloc.dupe(u8, rest) } catch return error.OutOfMemory } };
                },
                else => return PgBackendMsg{ .authentication = PgAuthKind{ .unknown = auth_code } },
            }
        },
        'S' => {
            const name_s = try cur.readCString();
            const val_s = try cur.readCString();
            const name_dup = unsafe { alloc.dupe(u8, name_s) } catch return error.OutOfMemory;
            errdefer { unsafe { alloc.free(name_dup); } }
            const val_dup = unsafe { alloc.dupe(u8, val_s) } catch return error.OutOfMemory;
            return PgBackendMsg{
                .parameter_status = .{
                    .name = name_dup,
                    .value = val_dup,
                },
            };
        },
        'K' => {
            const pid = try cur.readI32();
            const secret = try cur.readI32();
            return PgBackendMsg{
                .backend_key_data = .{
                    .process_id = pid,
                    .secret_key = secret,
                },
            };
        },
        'Z' => {
            const b = try cur.readU8();
            const status = try PgTxStatus.fromByte(b);
            return PgBackendMsg{ .ready_for_query = status };
        },
        'T' => {
            const count = try cur.readU16();
            let cols = unsafe { alloc.alloc(PgColumnDesc, count) } catch return error.OutOfMemory;
            let filled: usize = 0;
            errdefer {
                let j: usize = 0;
                while (j < filled) {
                    unsafe { alloc.free(cols[j].name); }
                    j += 1;
                }
                unsafe { alloc.free(cols); }
            }
            let i: usize = 0;
            while (i < count) {
                const name_s = try cur.readCString();
                const table_oid = try cur.readU32();
                const column_attr = try cur.readI16();
                const type_oid = try cur.readU32();
                const type_size = try cur.readI16();
                const type_modifier = try cur.readI32();
                const format_code = try cur.readI16();
                cols[i] = PgColumnDesc{
                    .name = unsafe { alloc.dupe(u8, name_s) } catch return error.OutOfMemory,
                    .table_oid = table_oid,
                    .column_attr = column_attr,
                    .type_oid = type_oid,
                    .type_size = type_size,
                    .type_modifier = type_modifier,
                    .format_code = format_code,
                };
                filled += 1;
                i += 1;
            }
            return PgBackendMsg{ .row_description = cols };
        },
        'D' => {
            const count = try cur.readU16();
            let cells = unsafe { alloc.alloc(OptBytes, count) } catch return error.OutOfMemory;
            let filled: usize = 0;
            errdefer {
                let j: usize = 0;
                while (j < filled) {
                    if (c := cells[j]) {
                        unsafe { alloc.free(c); }
                    }
                    j += 1;
                }
                unsafe { alloc.free(cells); }
            }
            let i: usize = 0;
            while (i < count) {
                const len_i32 = try cur.readI32();
                if (len_i32 == -1) {
                    cells[i] = null;
                } else if (len_i32 < -1) {
                    return PgError.InvalidPacket;
                } else {
                    const bytes = try cur.readBytes(@intCast(len_i32));
                    cells[i] = unsafe { alloc.dupe(u8, bytes) } catch return error.OutOfMemory;
                }
                filled += 1;
                i += 1;
            }
            return PgBackendMsg{ .data_row = cells };
        },
        'C' => {
            const cmd = try cur.readCString();
            return PgBackendMsg{ .command_complete = unsafe { alloc.dupe(u8, cmd) } catch return error.OutOfMemory };
        },
        'I' => {
            return PgBackendMsg.empty_query_response;
        },
        '1' => {
            return PgBackendMsg.parse_complete;
        },
        '2' => {
            return PgBackendMsg.bind_complete;
        },
        'E' => {
            return PgBackendMsg{ .error_response = try decodeFieldError(alloc, &cur) };
        },
        'N' => {
            return PgBackendMsg{ .notice_response = try decodeFieldError(alloc, &cur) };
        },
        else => {
            return PgBackendMsg{
                .unknown = .{
                    .tag = tag,
                    .payload = unsafe { alloc.dupe(u8, payload) } catch return error.OutOfMemory,
                },
            };
        },
    }
}
