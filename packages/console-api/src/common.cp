// Common protobuf messages and helpers for console-api (rs.tokio.console.common).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, Duration, WireReader,
    writeBytesField, writeStringField, writeU64Field, writeU32Field,
    writeI32Field, writeSint64Field, writeBoolField, writeSubMsg, dupeStr,
} from "./wire.cp";

pub struct Id {
    id: u64 = 0,

    pub static fn fromU64(id: u64): Id { return Id{ id: id }; }
    pub fn intoU64(): u64 { return _.id; }
    pub fn eql(other: Id): bool { return _.id == other.id; }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.id != 0) writeU64Field(buf, alloc, 1, _.id)?;
    }

    pub static fn decode(data: []const u8): Id! {
        let out = Id{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) { out.id = reader.readVarint()?; } else { reader.skipField(tag.wire_type)?; }
        }
        return out;
    }
}

pub struct MetaId {
    id: u64 = 0,

    pub static fn fromU64(id: u64): MetaId { return MetaId{ id: id }; }
    pub fn eql(other: MetaId): bool { return _.id == other.id; }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.id != 0) writeU64Field(buf, alloc, 1, _.id)?;
    }

    pub static fn decode(data: []const u8): MetaId! {
        let out = MetaId{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) { out.id = reader.readVarint()?; } else { reader.skipField(tag.wire_type)?; }
        }
        return out;
    }
}

pub struct SpanId {
    id: u64 = 0,

    pub static fn fromU64(id: u64): SpanId { return SpanId{ id: id }; }
    pub fn intoU64(): u64 { return _.id; }
    pub fn eql(other: SpanId): bool { return _.id == other.id; }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.id != 0) writeU64Field(buf, alloc, 1, _.id)?;
    }

    pub static fn decode(data: []const u8): SpanId! {
        let out = SpanId{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) { out.id = reader.readVarint()?; } else { reader.skipField(tag.wire_type)?; }
        }
        return out;
    }
}

pub struct Location {
    file: ([]const u8)? = null,
    module_path: ([]const u8)? = null,
    line: u32? = null,
    column: u32? = null,

    pub static fn init(file: ([]const u8)?, module_path: ([]const u8)?, line: u32?, column: u32?): Location {
        return Location{ file: file, module_path: module_path, line: line, column: column };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (f := _.file) { unsafe { alloc.free(f); } _.file = null; }
        if (m := _.module_path) { unsafe { alloc.free(m); } _.module_path = null; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (m := _.module_path) {
            buf.appendSlice(alloc, m)?;
        } else if (f := _.file) {
            buf.appendSlice(alloc, f)?;
        } else {
            buf.appendSlice(alloc, "<unknown location>")?;
            return buf.toOwnedSlice(alloc);
        }
        if (line_no := _.line) {
            const line_str = std.fmt.allocPrint(alloc, ":{d}", .{line_no})?;
            defer { unsafe { alloc.free(line_str); } }
            buf.appendSlice(alloc, line_str)?;
            if (col_no := _.column) {
                const col_str = std.fmt.allocPrint(alloc, ":{d}", .{col_no})?;
                defer { unsafe { alloc.free(col_str); } }
                buf.appendSlice(alloc, col_str)?;
            }
        }
        return buf.toOwnedSlice(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (f := _.file) writeStringField(buf, alloc, 1, f)?;
        if (m := _.module_path) writeStringField(buf, alloc, 2, m)?;
        if (l := _.line) writeU32Field(buf, alloc, 3, l)?;
        if (c := _.column) writeU32Field(buf, alloc, 4, c)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Location! {
        let out = Location{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { if (old := out.file) unsafe { alloc.free(old); } out.file = dupeStr(alloc, reader.readBytes()?)?; },
                2 => { if (old := out.module_path) unsafe { alloc.free(old); } out.module_path = dupeStr(alloc, reader.readBytes()?)?; },
                3 => { out.line = reader.readU32()?; },
                4 => { out.column = reader.readU32()?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub enum FieldNameTag: u8 {
    StrName = 1,
    NameIdx = 2,
}

pub struct FieldName {
    tag: FieldNameTag = .StrName,
    str_name: []const u8 = "",
    name_idx: u64 = 0,

    pub static fn fromStr(s: []const u8): FieldName { return FieldName{ tag: .StrName, str_name: s, name_idx: 0 }; }
    pub static fn fromIdx(idx: u64): FieldName { return FieldName{ tag: .NameIdx, str_name: "", name_idx: idx }; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .StrName && _.str_name.len > 0) {
            unsafe { alloc.free(_.str_name); }
            _.str_name = "";
        }
    }
}

pub enum FieldValueTag: u8 {
    DebugVal = 3,
    StrVal = 4,
    U64Val = 5,
    I64Val = 6,
    BoolVal = 7,
}

pub struct FieldValue {
    tag: FieldValueTag = .StrVal,
    str_val: []const u8 = "",
    u64_val: u64 = 0,
    i64_val: i64 = 0,
    bool_val: bool = false,

    pub static fn fromDebug(s: []const u8): FieldValue { return FieldValue{ tag: .DebugVal, str_val: s }; }
    pub static fn fromStr(s: []const u8): FieldValue { return FieldValue{ tag: .StrVal, str_val: s }; }
    pub static fn fromU64(v: u64): FieldValue { return FieldValue{ tag: .U64Val, u64_val: v }; }
    pub static fn fromI64(v: i64): FieldValue { return FieldValue{ tag: .I64Val, i64_val: v }; }
    pub static fn fromBool(v: bool): FieldValue { return FieldValue{ tag: .BoolVal, bool_val: v }; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if ((_.tag == .DebugVal || _.tag == .StrVal) && _.str_val.len > 0) {
            unsafe { alloc.free(_.str_val); }
            _.str_val = "";
        }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.tag) {
            .DebugVal => unsafe { alloc.dupe(u8, _.str_val) },
            .StrVal => unsafe { alloc.dupe(u8, _.str_val) },
            .U64Val => std.fmt.allocPrint(alloc, "{d}", .{_.u64_val}),
            .I64Val => std.fmt.allocPrint(alloc, "{d}", .{_.i64_val}),
            .BoolVal => unsafe { alloc.dupe(u8, if (_.bool_val) "true" else "false") },
        };
    }
}

pub struct Field {
    name: FieldName? = null,
    value: FieldValue? = null,
    metadata_id: MetaId? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*n := _.name) { n.deinit(alloc); _.name = null; }
        if (*v := _.value) { v.deinit(alloc); _.value = null; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        if (n := _.name) {
            if (n.tag == .StrName) {
                if (v := _.value) {
                    const vs = v.formatDisplay(alloc)?;
                    defer { unsafe { alloc.free(vs); } }
                    return std.fmt.allocPrint(alloc, "{s}={s}", .{ n.str_name, vs });
                }
            }
        }
        return unsafe { alloc.dupe(u8, "") };
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (n := _.name) {
            switch (n.tag) {
                .StrName => writeStringField(buf, alloc, 1, n.str_name)?,
                .NameIdx => writeU64Field(buf, alloc, 2, n.name_idx)?,
            }
        }
        if (v := _.value) {
            switch (v.tag) {
                .DebugVal => writeStringField(buf, alloc, 3, v.str_val)?,
                .StrVal => writeStringField(buf, alloc, 4, v.str_val)?,
                .U64Val => writeU64Field(buf, alloc, 5, v.u64_val)?,
                .I64Val => writeSint64Field(buf, alloc, 6, v.i64_val)?,
                .BoolVal => writeBoolField(buf, alloc, 7, v.bool_val)?,
            }
        }
        if (mid := _.metadata_id) writeSubMsg(buf, alloc, 8, mid)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Field! {
        let out = Field{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { if (*old := out.name) old.deinit(alloc); out.name = FieldName.fromStr(dupeStr(alloc, reader.readBytes()?)?); },
                2 => { if (*old := out.name) old.deinit(alloc); out.name = FieldName.fromIdx(reader.readVarint()?); },
                3 => { if (*old := out.value) old.deinit(alloc); out.value = FieldValue.fromDebug(dupeStr(alloc, reader.readBytes()?)?); },
                4 => { if (*old := out.value) old.deinit(alloc); out.value = FieldValue.fromStr(dupeStr(alloc, reader.readBytes()?)?); },
                5 => { if (*old := out.value) old.deinit(alloc); out.value = FieldValue.fromU64(reader.readVarint()?); },
                6 => { if (*old := out.value) old.deinit(alloc); out.value = FieldValue.fromI64(reader.readSint64()?); },
                7 => { if (*old := out.value) old.deinit(alloc); out.value = FieldValue.fromBool(reader.readBool()?); },
                8 => { out.metadata_id = MetaId.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Span {
    id: SpanId? = null,
    metadata_id: MetaId? = null,
    fields: std.ArrayList(Field) = std.ArrayList(Field).empty,
    at: Timestamp? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (sid := _.id) writeSubMsg(buf, alloc, 1, sid)?;
        if (mid := _.metadata_id) writeSubMsg(buf, alloc, 2, mid)?;
        for (f of _.fields.items) writeSubMsg(buf, alloc, 3, f)?;
        if (ts := _.at) writeSubMsg(buf, alloc, 4, ts)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Span! {
        let out = Span{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.id = SpanId.decode(reader.readBytes()?)?; },
                2 => { out.metadata_id = MetaId.decode(reader.readBytes()?)?; },
                3 => { out.fields.append(alloc, Field.decode(alloc, reader.readBytes()?)?)?; },
                4 => { out.at = Timestamp.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub enum MetadataKind: i32 {
    Span = 0,
    Event = 1,

    pub fn asStrName(): []const u8 {
        return switch (_) { .Span => "SPAN", .Event => "EVENT" };
    }

    pub static fn fromStrName(value: []const u8): MetadataKind? {
        if (strEq(value, "SPAN")) return .Span;
        if (strEq(value, "EVENT")) return .Event;
        return null;
    }

    pub static fn fromI32(v: i32): MetadataKind? {
        return switch (v) { 0 => .Span, 1 => .Event, else => null };
    }
}

pub enum MetadataLevel: i32 {
    Error = 0,
    Warn = 1,
    Info = 2,
    Debug = 3,
    Trace = 4,

    pub fn asStrName(): []const u8 {
        return switch (_) {
            .Error => "ERROR",
            .Warn => "WARN",
            .Info => "INFO",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }

    pub static fn fromStrName(value: []const u8): MetadataLevel? {
        if (strEq(value, "ERROR")) return .Error;
        if (strEq(value, "WARN")) return .Warn;
        if (strEq(value, "INFO")) return .Info;
        if (strEq(value, "DEBUG")) return .Debug;
        if (strEq(value, "TRACE")) return .Trace;
        return null;
    }

    pub static fn fromI32(v: i32): MetadataLevel? {
        return switch (v) {
            0 => .Error,
            1 => .Warn,
            2 => .Info,
            3 => .Debug,
            4 => .Trace,
            else => null,
        };
    }
}

pub struct Metadata {
    name: []const u8 = "",
    target: []const u8 = "",
    module_path: []const u8 = "",
    location: Location? = null,
    kind: i32 = 0,
    level: i32 = 0,
    field_names: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty,

    pub fn kindEnum(): MetadataKind { return MetadataKind.fromI32(_.kind) orelse .Span; }
    pub fn levelEnum(): MetadataLevel { return MetadataLevel.fromI32(_.level) orelse .Error; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.target.len > 0) unsafe { alloc.free(_.target); }
        if (_.module_path.len > 0) unsafe { alloc.free(_.module_path); }
        if (*loc := _.location) loc.deinit(alloc);
        for (fn_name of _.field_names.items) {
            if (fn_name.len > 0) unsafe { alloc.free(fn_name); }
        }
        _.field_names.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.name.len > 0) writeStringField(buf, alloc, 1, _.name)?;
        if (_.target.len > 0) writeStringField(buf, alloc, 2, _.target)?;
        if (_.module_path.len > 0) writeStringField(buf, alloc, 3, _.module_path)?;
        if (loc := _.location) writeSubMsg(buf, alloc, 4, loc)?;
        if (_.kind != 0) writeI32Field(buf, alloc, 5, _.kind)?;
        if (_.level != 0) writeI32Field(buf, alloc, 6, _.level)?;
        for (fn_name of _.field_names.items) writeStringField(buf, alloc, 7, fn_name)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Metadata! {
        let out = Metadata{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { if (out.name.len > 0) unsafe { alloc.free(out.name); } out.name = dupeStr(alloc, reader.readBytes()?)?; },
                2 => { if (out.target.len > 0) unsafe { alloc.free(out.target); } out.target = dupeStr(alloc, reader.readBytes()?)?; },
                3 => { if (out.module_path.len > 0) unsafe { alloc.free(out.module_path); } out.module_path = dupeStr(alloc, reader.readBytes()?)?; },
                4 => { if (*old := out.location) old.deinit(alloc); out.location = Location.decode(alloc, reader.readBytes()?)?; },
                5 => { out.kind = reader.readI32()?; },
                6 => { out.level = reader.readI32()?; },
                7 => { out.field_names.append(alloc, dupeStr(alloc, reader.readBytes()?)?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct NewMetadata {
    id: MetaId? = null,
    metadata: Metadata? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*m := _.metadata) m.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (mid := _.id) writeSubMsg(buf, alloc, 1, mid)?;
        if (m := _.metadata) writeSubMsg(buf, alloc, 2, m)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): NewMetadata! {
        let out = NewMetadata{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.id = MetaId.decode(reader.readBytes()?)?; },
                2 => { out.metadata = Metadata.decode(alloc, reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct RegisterMetadata {
    metadata: std.ArrayList(NewMetadata) = std.ArrayList(NewMetadata).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*nm of _.metadata.items) nm.deinit(alloc);
        _.metadata.deinit(alloc);
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (nm of _.metadata.items) writeSubMsg(buf, alloc, 1, nm)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): RegisterMetadata! {
        let out = RegisterMetadata{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            if (tag.field_number == 1) {
                out.metadata.append(alloc, NewMetadata.decode(alloc, reader.readBytes()?)?)?;
            } else {
                reader.skipField(tag.wire_type)?;
            }
        }
        return out;
    }
}

pub struct PollStats {
    polls: u64 = 0,
    first_poll: Timestamp? = null,
    last_poll_started: Timestamp? = null,
    last_poll_ended: Timestamp? = null,
    busy_time: Duration? = null,

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (_.polls != 0) writeU64Field(buf, alloc, 1, _.polls)?;
        if (ts := _.first_poll) writeSubMsg(buf, alloc, 3, ts)?;
        if (ts := _.last_poll_started) writeSubMsg(buf, alloc, 4, ts)?;
        if (ts := _.last_poll_ended) writeSubMsg(buf, alloc, 5, ts)?;
        if (d := _.busy_time) writeSubMsg(buf, alloc, 6, d)?;
    }

    pub static fn decode(data: []const u8): PollStats! {
        let out = PollStats{};
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.polls = reader.readVarint()?; },
                3 => { out.first_poll = Timestamp.decode(reader.readBytes()?)?; },
                4 => { out.last_poll_started = Timestamp.decode(reader.readBytes()?)?; },
                5 => { out.last_poll_ended = Timestamp.decode(reader.readBytes()?)?; },
                6 => { out.busy_time = Duration.decode(reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}

pub struct Attribute {
    field: Field? = null,
    unit: ([]const u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*f := _.field) f.deinit(alloc);
        if (u := _.unit) unsafe { alloc.free(u); }
    }

    pub fn encode(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        if (f := _.field) writeSubMsg(buf, alloc, 1, f)?;
        if (u := _.unit) writeStringField(buf, alloc, 2, u)?;
    }

    pub static fn decode(alloc: std.mem.Allocator, data: []const u8): Attribute! {
        let out = Attribute{};
        errdefer out.deinit(alloc);
        let reader = WireReader.init(data);
        while (!reader.isEof()) {
            const tag = reader.readTag()?;
            switch (tag.field_number) {
                1 => { out.field = Field.decode(alloc, reader.readBytes()?)?; },
                2 => { if (old := out.unit) unsafe { alloc.free(old); } out.unit = dupeStr(alloc, reader.readBytes()?)?; },
                else => { reader.skipField(tag.wire_type)?; },
            }
        }
        return out;
    }
}
