// Authentic D-Bus wire marshaller/unmarshaller & XDG Portal FileChooser message encoder
// Ported from crates.io/rfd@0.18.0/src/backend/xdg_desktop_portal/portal/{libdbus.rs,ffi.rs,file_dialog.rs}
const std = @import("std");
import { RfdError } from "./common.cp";
import { XdgPortalFileRequest, PortalFilterGroup, PortalResponseCode, parsePortalResponseCode } from "./backend_xdg_portal.cp";

pub const DBUS_LITTLE_ENDIAN: u8 = 'l';
pub const DBUS_BIG_ENDIAN: u8 = 'B';
pub const DBUS_PROTOCOL_VERSION: u8 = 1;

pub const DBUS_MSG_TYPE_INVALID: u8 = 0;
pub const DBUS_MSG_TYPE_METHOD_CALL: u8 = 1;
pub const DBUS_MSG_TYPE_METHOD_RETURN: u8 = 2;
pub const DBUS_MSG_TYPE_ERROR: u8 = 3;
pub const DBUS_MSG_TYPE_SIGNAL: u8 = 4;

pub const DBUS_HEADER_FIELD_PATH: u8 = 1;
pub const DBUS_HEADER_FIELD_INTERFACE: u8 = 2;
pub const DBUS_HEADER_FIELD_MEMBER: u8 = 3;
pub const DBUS_HEADER_FIELD_ERROR_NAME: u8 = 4;
pub const DBUS_HEADER_FIELD_REPLY_SERIAL: u8 = 5;
pub const DBUS_HEADER_FIELD_DESTINATION: u8 = 6;
pub const DBUS_HEADER_FIELD_SENDER: u8 = 7;
pub const DBUS_HEADER_FIELD_SIGNATURE: u8 = 8;
pub const DBUS_HEADER_FIELD_UNIX_FDS: u8 = 9;

pub enum DbusBasicType: u8 {
    Byte = 'y',
    Boolean = 'b',
    Int16 = 'n',
    Uint16 = 'q',
    Int32 = 'i',
    Uint32 = 'u',
    Int64 = 'x',
    Uint64 = 't',
    Double = 'd',
    String = 's',
    ObjectPath = 'o',
    Signature = 'g',
    Variant = 'v',
    Array = 'a',
    StructStart = '(',
    DictEntryStart = '{',
}

pub fn dbusTypeAlignment(type_code: u8): usize {
    return switch (type_code) {
        'y', 'g', 'v' => 1,
        'n', 'q' => 2,
        'b', 'i', 'u', 's', 'o', 'a', 'h' => 4,
        'x', 't', 'd', '(', '{' => 8,
        else => 1,
    };
}

pub fn dbusAlignUp(offset: usize, alignment: usize): usize {
    if (alignment <= 1) return offset;
    const rem = offset % alignment;
    if (rem == 0) return offset;
    return offset + (alignment - rem);
}

/// D-Bus binary wire encoder supporting little-endian framing, alignment padding, strings, variants, arrays, and structs.
pub struct DbusWireWriter {
    pub buf: std.ArrayList(u8),

    pub static fn init(): DbusWireWriter {
        return DbusWireWriter { buf: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn padTo(*_, allocator: std.mem.Allocator, alignment: usize): !void {
        const target = dbusAlignUp(_.buf.items.len, alignment);
        while (_.buf.items.len < target) {
            try _.buf.append(allocator, 0);
        }
    }

    pub fn writeByte(*_, allocator: std.mem.Allocator, v: u8): !void {
        try _.buf.append(allocator, v);
    }

    pub fn writeBool(*_, allocator: std.mem.Allocator, v: bool): !void {
        try _.writeUint32(allocator, if (v) 1 else 0);
    }

    pub fn writeUint16(*_, allocator: std.mem.Allocator, v: u16): !void {
        try _.padTo(allocator, 2);
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .little);
        try _.buf.appendSlice(allocator, &tmp);
    }

    pub fn writeInt32(*_, allocator: std.mem.Allocator, v: i32): !void {
        try _.padTo(allocator, 4);
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .little);
        try _.buf.appendSlice(allocator, &tmp);
    }

    pub fn writeUint32(*_, allocator: std.mem.Allocator, v: u32): !void {
        try _.padTo(allocator, 4);
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        try _.buf.appendSlice(allocator, &tmp);
    }

    pub fn writeUint64(*_, allocator: std.mem.Allocator, v: u64): !void {
        try _.padTo(allocator, 8);
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        try _.buf.appendSlice(allocator, &tmp);
    }

    pub fn writeString(*_, allocator: std.mem.Allocator, s: []const u8): !void {
        try _.writeUint32(allocator, @truncate(s.len));
        try _.buf.appendSlice(allocator, s);
        try _.buf.append(allocator, 0);
    }

    pub fn writeObjectPath(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        if (path.len == 0 or path[0] != '/') return RfdError.DbusError;
        try _.writeString(allocator, path);
    }

    pub fn writeSignature(*_, allocator: std.mem.Allocator, sig: []const u8): !void {
        if (sig.len > 255) return RfdError.DbusError;
        try _.buf.append(allocator, @truncate(sig.len));
        try _.buf.appendSlice(allocator, sig);
        try _.buf.append(allocator, 0);
    }

    pub fn writeVariantString(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        try _.writeSignature(allocator, "s");
        try _.writeString(allocator, value);
    }

    pub fn writeVariantBool(*_, allocator: std.mem.Allocator, value: bool): !void {
        try _.writeSignature(allocator, "b");
        try _.writeBool(allocator, value);
    }

    pub fn writeVariantByteArray(*_, allocator: std.mem.Allocator, bytes: []const u8): !void {
        try _.writeSignature(allocator, "ay");
        try _.writeUint32(allocator, @truncate(bytes.len + 1));
        try _.buf.appendSlice(allocator, bytes);
        try _.buf.append(allocator, 0);
    }

    pub fn writeDictEntryString(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        try _.padTo(allocator, 8);
        try _.writeString(allocator, key);
        try _.writeVariantString(allocator, value);
    }

    pub fn writeDictEntryBool(*_, allocator: std.mem.Allocator, key: []const u8, value: bool): !void {
        try _.padTo(allocator, 8);
        try _.writeString(allocator, key);
        try _.writeVariantBool(allocator, value);
    }

    pub fn writeDictEntryPathBytes(*_, allocator: std.mem.Allocator, key: []const u8, path: []const u8): !void {
        try _.padTo(allocator, 8);
        try _.writeString(allocator, key);
        try _.writeVariantByteArray(allocator, path);
    }

    /// Reserve a 4-byte array length prefix and return its byte offset.
    pub fn beginArray(*_, allocator: std.mem.Allocator, elem_align: usize): !usize {
        try _.padTo(allocator, 4);
        const len_offset = _.buf.items.len;
        try _.writeUint32(allocator, 0);
        try _.padTo(allocator, elem_align);
        return len_offset;
    }

    /// Backpatch array byte length starting from the aligned data start.
    pub fn endArray(*_, len_offset: usize, elem_align: usize) {
        const data_start = dbusAlignUp(len_offset + 4, elem_align);
        const byte_len: u32 = @truncate(_.buf.items.len - data_start);
        std.mem.writeInt(u32, _.buf.items[len_offset .. len_offset + 4][0..4], byte_len, .little);
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ![]u8 {
        return _.buf.toOwnedSlice(allocator);
    }
}

/// D-Bus binary wire reader for decoding portal responses and header fields.
pub struct DbusWireReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): DbusWireReader {
        return DbusWireReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn alignTo(*_, alignment: usize): !void {
        const next = dbusAlignUp(_.pos, alignment);
        if (next > _.data.len) return RfdError.DbusError;
        _.pos = next;
    }

    pub fn readByte(*_): !u8 {
        if (_.pos >= _.data.len) return RfdError.DbusError;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readUint32(*_): !u32 {
        try _.alignTo(4);
        if (_.pos + 4 > _.data.len) return RfdError.DbusError;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    pub fn readBool(*_): !bool {
        const v = try _.readUint32();
        return v != 0;
    }

    pub fn readString(*_): ![]const u8 {
        const byte_len = try _.readUint32();
        const slen: usize = @as(usize, byte_len);
        if (_.pos + slen + 1 > _.data.len) return RfdError.DbusError;
        const slice = _.data[_.pos .. _.pos + slen];
        _.pos += slen + 1;
        return slice;
    }

    pub fn readSignature(*_): ![]const u8 {
        const slen: usize = @as(usize, try _.readByte());
        if (_.pos + slen + 1 > _.data.len) return RfdError.DbusError;
        const slice = _.data[_.pos .. _.pos + slen];
        _.pos += slen + 1;
        return slice;
    }
}

/// D-Bus message header (16-byte fixed prefix + header fields array).
pub struct DbusMessageHeader {
    pub endian: u8,
    pub msg_type: u8,
    pub flags: u8,
    pub version: u8,
    pub body_length: u32,
    pub serial: u32,

    pub static fn methodCall(serial: u32, body_len: u32): DbusMessageHeader {
        return DbusMessageHeader {
            endian: DBUS_LITTLE_ENDIAN,
            msg_type: DBUS_MSG_TYPE_METHOD_CALL,
            flags: 0,
            version: DBUS_PROTOCOL_VERSION,
            body_length: body_len,
            serial: serial,
        };
    }

    pub static fn signal(serial: u32, body_len: u32): DbusMessageHeader {
        return DbusMessageHeader {
            endian: DBUS_LITTLE_ENDIAN,
            msg_type: DBUS_MSG_TYPE_SIGNAL,
            flags: 0,
            version: DBUS_PROTOCOL_VERSION,
            body_length: body_len,
            serial: serial,
        };
    }

    pub fn writePrefix(writer: *DbusWireWriter, allocator: std.mem.Allocator): !void {
        try writer.writeByte(allocator, _.endian);
        try writer.writeByte(allocator, _.msg_type);
        try writer.writeByte(allocator, _.flags);
        try writer.writeByte(allocator, _.version);
        try writer.writeUint32(allocator, _.body_length);
        try writer.writeUint32(allocator, _.serial);
    }

    pub static fn readPrefix(reader: *DbusWireReader): !DbusMessageHeader {
        const endian = try reader.readByte();
        const msg_type = try reader.readByte();
        const flags = try reader.readByte();
        const version = try reader.readByte();
        const body_len = try reader.readUint32();
        const serial = try reader.readUint32();
        if (endian != DBUS_LITTLE_ENDIAN or version != DBUS_PROTOCOL_VERSION) {
            return RfdError.DbusError;
        }
        return DbusMessageHeader {
            endian: endian,
            msg_type: msg_type,
            flags: flags,
            version: version,
            body_length: body_len,
            serial: serial,
        };
    }
}

/// Serialize a complete `org.freedesktop.portal.FileChooser` OpenFile/SaveFile D-Bus body (`ssa{sv}`).
pub fn marshalPortalFileChooserBody(
    allocator: std.mem.Allocator,
    req: XdgPortalFileRequest,
): ![]u8 {
    let w = DbusWireWriter.init();
    defer w.deinit(allocator);

    try w.writeString(allocator, req.parent_window);
    try w.writeString(allocator, req.title);

    const dict_len_off = try w.beginArray(allocator, 8);
    try w.writeDictEntryString(allocator, "handle_token", req.handle_token);
    try w.writeDictEntryBool(allocator, "modal", req.modal);
    if (req.multiple) {
        try w.writeDictEntryBool(allocator, "multiple", true);
    }
    if (req.directory) {
        try w.writeDictEntryBool(allocator, "directory", true);
    }
    if (name := req.current_name) {
        try w.writeDictEntryString(allocator, "current_name", name);
    }
    if (folder := req.current_folder) {
        try w.writeDictEntryPathBytes(allocator, "current_folder", folder);
    }
    if (req.filters.items.len > 0) {
        try w.padTo(allocator, 8);
        try w.writeString(allocator, "filters");
        try w.writeSignature(allocator, "a(sa(us))");
        const outer_arr = try w.beginArray(allocator, 8);
        for (grp of req.filters.items) {
            try w.padTo(allocator, 8);
            try w.writeString(allocator, grp.label);
            const inner_arr = try w.beginArray(allocator, 8);
            for (rule of grp.rules.items) {
                try w.padTo(allocator, 8);
                try w.writeUint32(allocator, rule.rule_type);
                try w.writeString(allocator, rule.pattern);
            }
            w.endArray(inner_arr, 8);
        }
        w.endArray(outer_arr, 8);
    }
    w.endArray(dict_len_off, 8);
    return w.toOwnedSlice(allocator);
}

/// Decoded `org.freedesktop.portal.Request::Response(u, a{sv})` payload.
pub struct PortalResponsePayload {
    pub code: PortalResponseCode,
    pub uris: std.ArrayList([]u8),

    pub static fn init(code: PortalResponseCode): PortalResponsePayload {
        return PortalResponsePayload { code: code, uris: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (u of _.uris.items) unsafe { allocator.free(u); }
        _.uris.deinit(allocator);
    }

    /// Encode a synthetic Response signal body (`u` + `a{sv}` containing `uris: as`) for testing/loopback.
    pub static fn marshalResponseBody(
        allocator: std.mem.Allocator,
        code: u32,
        uris: []const []const u8,
    ): ![]u8 {
        let w = DbusWireWriter.init();
        defer w.deinit(allocator);
        try w.writeUint32(allocator, code);
        const dict_off = try w.beginArray(allocator, 8);
        try w.padTo(allocator, 8);
        try w.writeString(allocator, "uris");
        try w.writeSignature(allocator, "as");
        const arr_off = try w.beginArray(allocator, 4);
        for (uri of uris) {
            try w.writeString(allocator, uri);
        }
        w.endArray(arr_off, 4);
        w.endArray(dict_off, 8);
        return w.toOwnedSlice(allocator);
    }

    /// Decode a `Response(u, a{sv})` body and extract the `uris` string array.
    pub static fn unmarshalResponseBody(allocator: std.mem.Allocator, body: []const u8): !PortalResponsePayload {
        let r = DbusWireReader.init(body);
        const raw_code = try r.readUint32();
        let payload = PortalResponsePayload.init(parsePortalResponseCode(raw_code));
        errdefer payload.deinit(allocator);

        const dict_bytes = try r.readUint32();
        try r.alignTo(8);
        const dict_end = r.pos + @as(usize, dict_bytes);
        if (dict_end > body.len) return RfdError.DbusError;

        while (r.pos < dict_end) {
            try r.alignTo(8);
            if (r.pos >= dict_end) break;
            const key = try r.readString();
            const sig = try r.readSignature();
            if (std.mem.eql(u8, key, "uris") and std.mem.eql(u8, sig, "as")) {
                const arr_bytes = try r.readUint32();
                const arr_end = r.pos + @as(usize, arr_bytes);
                if (arr_end > dict_end) return RfdError.DbusError;
                while (r.pos < arr_end) {
                    const uri = try r.readString();
                    try payload.uris.append(allocator, try unsafe { allocator.dupe(u8, uri) });
                }
            } else {
                break;
            }
        }
        return payload;
    }
}

/// D-Bus signature validator for portal signatures (`ssa{sv}`, `ua{sv}`, `a(sa(us))`, etc.).
pub fn validateDbusSignature(sig: []const u8): bool {
    if (sig.len == 0 or sig.len > 255) return false;
    let paren_depth: i32 = 0;
    let brace_depth: i32 = 0;
    for (ch of sig) {
        switch (ch) {
            'y', 'b', 'n', 'q', 'i', 'u', 'x', 't', 'd', 's', 'o', 'g', 'v', 'a', 'h' => {},
            '(' => paren_depth += 1,
            ')' => {
                paren_depth -= 1;
                if (paren_depth < 0) return false;
            },
            '{' => brace_depth += 1,
            '}' => {
                brace_depth -= 1;
                if (brace_depth < 0) return false;
            },
            else => return false,
        }
    }
    return paren_depth == 0 and brace_depth == 0;
}
