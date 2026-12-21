// Typed 1D array codecs for all standard PostgreSQL array types
// (`BOOL[]`, `INT2[]`, `OID[]`, `FLOAT4[]`, `FLOAT8[]`, `BYTEA[]`, `UUID[]`,
// `TIMESTAMP[]`, `DATE[]`, `TIME[]`, `MACADDR[]`, and nullable arrays).
const std = @import("std");
import {
    Oid,
    IsNull,
    ByteBuf,
    fromUsizeI32,
    boolToSql,
    boolFromSql,
    int2ToSql,
    int2FromSql,
    int4ToSql,
    int4FromSql,
    oidToSql,
    oidFromSql,
    int8ToSql,
    int8FromSql,
    float4ToSql,
    float4FromSql,
    float8ToSql,
    float8FromSql,
    byteaFromSql,
    textFromSql,
    timestampFromSql,
    dateFromSql,
    timeFromSql,
    uuidFromSql,
    macaddrFromSql,
    ArrayDimension,
    arrayToSql,
    arrayFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";

/// Encodes a 1D `[]const bool` into PostgreSQL `BOOL[]` (`Type.BOOL_ARRAY`).
pub fn boolArrayToSql(alloc: std.mem.Allocator, values: []const bool, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.BOOL_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        raw[i] = if (values[i]) 1 else 0;
        elems[i] = raw[i .. i + 1];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.BOOL.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.BOOL.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `BOOL[]` into an owned `[]bool`.
pub fn boolArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]bool {
    if (!ty.eql(Type.BOOL_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(bool).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try boolFromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const i16` into PostgreSQL `INT2[]` (`Type.INT2_ARRAY`).
pub fn int2ArrayToSql(alloc: std.mem.Allocator, values: []const i16, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT2_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len * 2) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        std.mem.writeInt(i16, raw[i * 2 ..][0..2], values[i], .big);
        elems[i] = raw[i * 2 .. i * 2 + 2];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.INT2.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.INT2.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `INT2[]` into an owned `[]i16`.
pub fn int2ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]i16 {
    if (!ty.eql(Type.INT2_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(i16).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try int2FromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const Oid` into PostgreSQL `OID[]` (`Type.OID_ARRAY`).
pub fn oidArrayToSql(alloc: std.mem.Allocator, values: []const Oid, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.OID_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len * 4) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        std.mem.writeInt(u32, raw[i * 4 ..][0..4], values[i], .big);
        elems[i] = raw[i * 4 .. i * 4 + 4];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.OID.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.OID.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `OID[]` into an owned `[]Oid`.
pub fn oidArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]Oid {
    if (!ty.eql(Type.OID_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(Oid).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try oidFromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const f32` into PostgreSQL `FLOAT4[]` (`Type.FLOAT4_ARRAY`).
pub fn float4ArrayToSql(alloc: std.mem.Allocator, values: []const f32, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.FLOAT4_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len * 4) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        std.mem.writeInt(u32, raw[i * 4 ..][0..4], @bitCast(values[i]), .big);
        elems[i] = raw[i * 4 .. i * 4 + 4];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.FLOAT4.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.FLOAT4.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `FLOAT4[]` into an owned `[]f32`.
pub fn float4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]f32 {
    if (!ty.eql(Type.FLOAT4_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(f32).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try float4FromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const f64` into PostgreSQL `FLOAT8[]` (`Type.FLOAT8_ARRAY`).
pub fn float8ArrayToSql(alloc: std.mem.Allocator, values: []const f64, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.FLOAT8_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len * 8) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        std.mem.writeInt(u64, raw[i * 8 ..][0..8], @bitCast(values[i]), .big);
        elems[i] = raw[i * 8 .. i * 8 + 8];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.FLOAT8.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.FLOAT8.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `FLOAT8[]` into an owned `[]f64`.
pub fn float8ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]f64 {
    if (!ty.eql(Type.FLOAT8_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(f64).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try float8FromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const []const u8` into PostgreSQL `BYTEA[]` (`Type.BYTEA_ARRAY`).
pub fn byteaArrayToSql(alloc: std.mem.Allocator, values: []const []const u8, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.BYTEA_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    for (i of 0..values.len) {
        elems[i] = values[i];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.BYTEA.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.BYTEA.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `BYTEA[]` into an owned slice of borrowed byte slices.
pub fn byteaArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![][]const u8 {
    if (!ty.eql(Type.BYTEA_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, byteaFromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D `[]const [16]u8` into PostgreSQL `UUID[]` (`Type.UUID_ARRAY`).
pub fn uuidArrayToSql(alloc: std.mem.Allocator, values: []const [16]u8, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.UUID_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    for (i of 0..values.len) {
        elems[i] = &values[i];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.UUID.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.UUID.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes PostgreSQL `UUID[]` into an owned `[][16]u8`.
pub fn uuidArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![][16]u8 {
    if (!ty.eql(Type.UUID_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList([16]u8).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try uuidFromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a nullable 1D `[]const i32?` into PostgreSQL `INT4[]` (`Type.INT4_ARRAY`).
pub fn optInt4ArrayToSql(alloc: std.mem.Allocator, values: []const i32?, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT4_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw = try unsafe { alloc.alloc(u8, values.len * 4) };
    defer { unsafe { alloc.free(raw); } }

    for (i of 0..values.len) {
        if (v := values[i]) {
            std.mem.writeInt(i32, raw[i * 4 ..][0..4], v, .big);
            elems[i] = raw[i * 4 .. i * 4 + 4];
        } else {
            elems[i] = null;
        }
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.INT4.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.INT4.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes a nullable 1D PostgreSQL `INT4[]` into an owned `[]i32?`.
pub fn optInt4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]i32? {
    if (!ty.eql(Type.INT4_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(i32?).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        if (bytes := entry) {
            try out.append(alloc, try int4FromSql(bytes));
        } else {
            try out.append(alloc, null);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a nullable 1D `[]const ([]const u8)?` into PostgreSQL `TEXT[]` (`Type.TEXT_ARRAY`).
pub fn optTextArrayToSql(alloc: std.mem.Allocator, values: []const ([]const u8)?, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.TEXT_ARRAY) and !ty.eql(Type.VARCHAR_ARRAY)) return error.WrongType;
    const elem_oid = if (ty.eql(Type.VARCHAR_ARRAY)) Type.VARCHAR.oid() else Type.TEXT.oid();
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(elem_oid, &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(elem_oid, &dims, values, out);
    }
    return IsNull.No;
}

/// Decodes a nullable 1D PostgreSQL `TEXT[]` into an owned `[]([]const u8)?`.
pub fn optTextArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]([]const u8)? {
    if (!ty.eql(Type.TEXT_ARRAY) and !ty.eql(Type.VARCHAR_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(([]const u8)?).empty;
    errdefer out.deinit(alloc);
    let vals = arr.values();
    while (entry := try vals.next()) {
        if (bytes := entry) {
            try out.append(alloc, try textFromSql(bytes));
        } else {
            try out.append(alloc, null);
        }
    }
    return out.toOwnedSlice(alloc);
}
