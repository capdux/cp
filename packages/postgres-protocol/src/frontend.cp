// Frontend (client -> server) PostgreSQL v3.0 wire message serializers.
// 1:1 port of crates.io/postgres-protocol@0.6.13 src/message/frontend.rs.
const std = @import("std");
import {
    Oid,
    IsNull,
    ByteBuf,
    fromUsizeI16,
    fromUsizeI32,
} from "./buf.cp";

/// Parameter entry for `startupMessage`.
pub struct StartupParam {
    pub key: []const u8,
    pub value: []const u8,
}

/// Optional binary/text parameter value for `bind`.
pub struct BindParam {
    pub data: ([]const u8)?,

    pub static fn some(bytes: []const u8): BindParam {
        return BindParam { data: bytes };
    }

    pub static fn nullVal(): BindParam {
        return BindParam { data: null };
    }
}

/// Serializes a `Bind` message (`'B'`).
///
/// Format: `'B' | i32 len | cstr portal | cstr statement | i16 n_param_formats | i16... |
///          i16 n_params | (i32 -1 | i32 len + bytes)... | i16 n_result_formats | i16...`
pub fn bind(
    portal: []const u8,
    statement: []const u8,
    param_formats: []const i16,
    params: []const BindParam,
    result_formats: []const i16,
    buf: *ByteBuf,
): !void {
    try buf.putU8('B');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(portal);
    try buf.putCstr(statement);

    try buf.putI16(try fromUsizeI16(param_formats.len));
    for (i of 0..param_formats.len) {
        try buf.putI16(param_formats[i]);
    }

    try buf.putI16(try fromUsizeI16(params.len));
    for (i of 0..params.len) {
        const p_base = try buf.beginLengthPrefixed();
        if (bytes := params[i].data) {
            try buf.putSlice(bytes);
            try buf.finishNullable(p_base, IsNull.No);
        } else {
            try buf.finishNullable(p_base, IsNull.Yes);
        }
    }

    try buf.putI16(try fromUsizeI16(result_formats.len));
    for (i of 0..result_formats.len) {
        try buf.putI16(result_formats[i]);
    }

    try buf.finishMessageLength(base);
}

/// Serializes a `CancelRequest` message (no type byte; code 80877102).
pub fn cancelRequest(process_id: i32, secret_key: i32, buf: *ByteBuf): !void {
    try buf.putI32(16);
    try buf.putI32(80877102);
    try buf.putI32(process_id);
    try buf.putI32(secret_key);
}

/// Serializes a `Close` message (`'C'`). `variant` is `'S'` (statement) or `'P'` (portal).
pub fn close(variant: u8, name: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('C');
    const base = try buf.beginLengthPrefixed();
    try buf.putU8(variant);
    try buf.putCstr(name);
    try buf.finishMessageLength(base);
}

/// A framed `CopyData` message (`'d'`) ready to be written to the wire.
/// Mirrors `postgres_protocol::message::frontend::CopyData`.
pub struct CopyData {
    pub header: [5]u8,
    pub payload: []const u8,

    pub static fn new(payload: []const u8): !CopyData {
        const total = try fromUsizeI32(payload.len + 4);
        let hdr: [5]u8 = undefined;
        hdr[0] = 'd';
        std.mem.writeInt(i32, hdr[1..5], total, .big);
        return CopyData {
            header: hdr,
            payload: payload,
        };
    }

    pub fn writeTo(buf: *ByteBuf): !void {
        try buf.putSlice(&_.header);
        try buf.putSlice(_.payload);
    }
}

/// Serializes a `CopyDone` message (`'c'`).
pub fn copyDone(buf: *ByteBuf): !void {
    try buf.putU8('c');
    try buf.putI32(4);
}

/// Serializes a `CopyFail` message (`'f'`).
pub fn copyFail(message: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('f');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(message);
    try buf.finishMessageLength(base);
}

/// Serializes a `Describe` message (`'D'`). `variant` is `'S'` (statement) or `'P'` (portal).
pub fn describe(variant: u8, name: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('D');
    const base = try buf.beginLengthPrefixed();
    try buf.putU8(variant);
    try buf.putCstr(name);
    try buf.finishMessageLength(base);
}

/// Serializes an `Execute` message (`'E'`).
pub fn execute(portal: []const u8, max_rows: i32, buf: *ByteBuf): !void {
    try buf.putU8('E');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(portal);
    try buf.putI32(max_rows);
    try buf.finishMessageLength(base);
}

/// Serializes a `Parse` message (`'P'`).
pub fn parse(
    name: []const u8,
    query_str: []const u8,
    param_types: []const Oid,
    buf: *ByteBuf,
): !void {
    try buf.putU8('P');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(name);
    try buf.putCstr(query_str);
    try buf.putI16(try fromUsizeI16(param_types.len));
    for (i of 0..param_types.len) {
        try buf.putU32(param_types[i]);
    }
    try buf.finishMessageLength(base);
}

/// Serializes a `PasswordMessage` (`'p'`).
pub fn passwordMessage(password: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('p');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(password);
    try buf.finishMessageLength(base);
}

/// Serializes a simple `Query` message (`'Q'`).
pub fn query(query_str: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('Q');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(query_str);
    try buf.finishMessageLength(base);
}

/// Serializes a `SASLInitialResponse` message (`'p'`).
pub fn saslInitialResponse(mechanism: []const u8, data: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('p');
    const base = try buf.beginLengthPrefixed();
    try buf.putCstr(mechanism);
    const data_len: i32 = if (data.len == 0) -1 else try fromUsizeI32(data.len);
    try buf.putI32(data_len);
    if (data.len > 0) {
        try buf.putSlice(data);
    }
    try buf.finishMessageLength(base);
}

/// Serializes a `SASLResponse` message (`'p'`).
pub fn saslResponse(data: []const u8, buf: *ByteBuf): !void {
    try buf.putU8('p');
    const base = try buf.beginLengthPrefixed();
    try buf.putSlice(data);
    try buf.finishMessageLength(base);
}

/// Serializes an `SSLRequest` message (length 8, code 80877103).
pub fn sslRequest(buf: *ByteBuf): !void {
    try buf.putI32(8);
    try buf.putI32(80877103);
}

/// Serializes a `StartupMessage` (protocol version 3.0 = 196608 = 0x00030000).
pub fn startupMessage(parameters: []const StartupParam, buf: *ByteBuf): !void {
    const base = try buf.beginLengthPrefixed();
    try buf.putI32(196608);
    for (i of 0..parameters.len) {
        try buf.putCstr(parameters[i].key);
        try buf.putCstr(parameters[i].value);
    }
    try buf.putU8(0);
    try buf.finishMessageLength(base);
}

/// Serializes a `Flush` message (`'H'`).
pub fn flush(buf: *ByteBuf): !void {
    try buf.putU8('H');
    try buf.putI32(4);
}

/// Serializes a `Sync` message (`'S'`).
pub fn sync(buf: *ByteBuf): !void {
    try buf.putU8('S');
    try buf.putI32(4);
}

/// Serializes a `Terminate` message (`'X'`).
pub fn terminate(buf: *ByteBuf): !void {
    try buf.putU8('X');
    try buf.putI32(4);
}
