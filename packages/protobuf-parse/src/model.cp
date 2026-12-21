// model.cp — Pure CP Protobuf AST model
// Ported from crates.io/protobuf-parse@3.7.2 src/pure/model.rs

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Loc, StrLit, formatProtobufFloat } from "./lexer.cp";
import { ProtobufAbsPath, ProtobufIdent, ProtobufPath, ProtoPath } from "./ident.cp";

/// Inclusive range of protobuf field/enum numbers (`start..=end`).
pub struct RangeInclusive {
    start: i32,
    end: i32,

    pub static fn single(v: i32): RangeInclusive {
        return RangeInclusive{ .start = v, .end = v };
    }

    pub static fn init(start: i32, end: i32): RangeInclusive {
        return RangeInclusive{ .start = start, .end = end };
    }

    pub fn contains(_: RangeInclusive, v: i32): bool {
        return v >= _.start and v <= _.end;
    }

    pub fn eql(_: RangeInclusive, other: RangeInclusive): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Protobuf syntax version.
pub enum Syntax {
    Proto2,
    Proto3,

    pub fn asStr(_: Syntax): []const u8 {
        return switch (_) {
            .Proto2 => "proto2",
            .Proto3 => "proto3",
        };
    }
}

/// Field cardinality / label rule.
pub enum Rule {
    Optional,
    Repeated,
    Required,

    pub fn asStr(_: Rule): []const u8 {
        return switch (_) {
            .Optional => "optional",
            .Repeated => "repeated",
            .Required => "required",
        };
    }
}

/// Visibility of an `import` statement.
pub enum ImportVis {
    Default,
    Public,
    Weak,
}

/// An `import` statement in a `.proto` file.
pub struct Import {
    path: ProtoPath,
    vis: ImportVis,

    pub fn deinit(*_: Import, allocator: std.mem.Allocator) {
        _.path.deinit(allocator);
    }
}

/// `Any` type URL key in text-format option messages (`[type.googleapis.com/pkg.Type]`).
pub struct AnyTypeUrl {
    prefix: []u8,
    full_type_name: ProtobufPath,

    pub fn deinit(*_: AnyTypeUrl, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.prefix); }
        _.full_type_name.deinit(allocator);
    }

    pub fn format(_: AnyTypeUrl, allocator: std.mem.Allocator): []u8! {
        return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.prefix, _.full_type_name.asStr() });
    }
}

/// Field name inside a protobuf text-format constant message literal.
pub enum ConstantMessageFieldNameTag {
    Regular,
    Extension,
    AnyTypeUrl,
}

pub struct ConstantMessageFieldName {
    tag: ConstantMessageFieldNameTag,
    regular: []const u8,
    extension: ProtobufPath?,
    any_type_url: AnyTypeUrl?,

    pub static fn initRegular(allocator: std.mem.Allocator, name: []const u8): ConstantMessageFieldName! {
        return ConstantMessageFieldName{
            .tag = ConstantMessageFieldNameTag.Regular,
            .regular = try unsafe { allocator.dupe(u8, name) },
            .extension = null,
            .any_type_url = null,
        };
    }

    pub static fn initExtension(path: ProtobufPath): ConstantMessageFieldName {
        return ConstantMessageFieldName{
            .tag = ConstantMessageFieldNameTag.Extension,
            .regular = "",
            .extension = path,
            .any_type_url = null,
        };
    }

    pub static fn initAnyTypeUrl(url: AnyTypeUrl): ConstantMessageFieldName {
        return ConstantMessageFieldName{
            .tag = ConstantMessageFieldNameTag.AnyTypeUrl,
            .regular = "",
            .extension = null,
            .any_type_url = url,
        };
    }

    pub fn deinit(*_: ConstantMessageFieldName, allocator: std.mem.Allocator) {
        switch (_.tag) {
            .Regular => unsafe { allocator.free(_.regular) },
            .Extension => {
                if (_.extension != null) {
                    _.extension.?.deinit(allocator);
                }
            },
            .AnyTypeUrl => {
                if (_.any_type_url != null) {
                    _.any_type_url.?.deinit(allocator);
                }
            },
        }
    }

    pub fn format(_: ConstantMessageFieldName, allocator: std.mem.Allocator): []u8! {
        return switch (_.tag) {
            .Regular => try unsafe { allocator.dupe(u8, _.regular) },
            .Extension => try std.fmt.allocPrint(allocator, "[{s}]", .{_.extension.?.asStr()}),
            .AnyTypeUrl => {
                const inner = try _.any_type_url.?.format(allocator);
                defer { unsafe { allocator.free(inner); } }
                return try std.fmt.allocPrint(allocator, "[{s}]", .{inner});
            },
        };
    }
}

pub struct ConstantMessageEntry {
    name: ConstantMessageFieldName,
    value: ProtobufConstant,

    pub fn deinit(*_: ConstantMessageEntry, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        _.value.deinit(allocator);
    }
}

/// Ordered key-value constant message literal `{ key: value, ... }`.
pub struct ProtobufConstantMessage {
    fields: std.ArrayListUnmanaged(ConstantMessageEntry),

    pub static fn empty(): ProtobufConstantMessage {
        return ProtobufConstantMessage{
            .fields = std.ArrayListUnmanaged(ConstantMessageEntry).empty,
        };
    }

    pub fn deinit(*_: ProtobufConstantMessage, allocator: std.mem.Allocator) {
        for (*entry of _.fields.items) {
            entry.deinit(allocator);
        }
        _.fields.deinit(allocator);
    }

    pub fn format(_: ProtobufConstantMessage, allocator: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice("{ ");
        for (entry of _.fields.items) {
            const k = try entry.name.format(allocator);
            defer { unsafe { allocator.free(k); } }
            const v = try entry.value.format(allocator);
            defer { unsafe { allocator.free(v); } }
            try out.appendSlice(k);
            if (entry.value.tag == ProtobufConstantTag.ProtoMessage) {
                try out.appendByte(' ');
                try out.appendSlice(v);
                try out.appendByte(' ');
            } else {
                try out.appendSlice(": ");
                try out.appendSlice(v);
                try out.appendByte(' ');
            }
        }
        try out.appendByte('}');
        return try out.toOwnedSlice(allocator);
    }
}

pub enum ProtobufConstantTag {
    U64,
    I64,
    F64,
    Bool,
    Ident,
    String,
    ProtoMessage,
    Repeated,
}

/// Constant expression in `.proto` options and default values.
pub struct ProtobufConstant {
    tag: ProtobufConstantTag,
    u64_val: u64,
    i64_val: i64,
    f64_val: f64,
    bool_val: bool,
    ident_val: ProtobufPath?,
    str_val: StrLit?,
    msg_val: (*ProtobufConstantMessage)?,
    repeated_val: std.ArrayListUnmanaged(ProtobufConstant),

    pub static fn fromU64(v: u64): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.U64,
            .u64_val = v,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = null,
            .str_val = null,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromI64(v: i64): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.I64,
            .u64_val = 0,
            .i64_val = v,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = null,
            .str_val = null,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromF64(v: f64): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.F64,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = v,
            .bool_val = false,
            .ident_val = null,
            .str_val = null,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromBool(v: bool): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.Bool,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = v,
            .ident_val = null,
            .str_val = null,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromIdent(path: ProtobufPath): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.Ident,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = path,
            .str_val = null,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromString(lit: StrLit): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.String,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = null,
            .str_val = lit,
            .msg_val = null,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromMessage(allocator: std.mem.Allocator, msg: ProtobufConstantMessage): ProtobufConstant! {
        let ptr = try unsafe { allocator.create(ProtobufConstantMessage) };
        ptr.* = msg;
        return ProtobufConstant{
            .tag = ProtobufConstantTag.ProtoMessage,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = null,
            .str_val = null,
            .msg_val = ptr,
            .repeated_val = std.ArrayListUnmanaged(ProtobufConstant).empty,
        };
    }

    pub static fn fromRepeated(items: std.ArrayListUnmanaged(ProtobufConstant)): ProtobufConstant {
        return ProtobufConstant{
            .tag = ProtobufConstantTag.Repeated,
            .u64_val = 0,
            .i64_val = 0,
            .f64_val = 0.0,
            .bool_val = false,
            .ident_val = null,
            .str_val = null,
            .msg_val = null,
            .repeated_val = items,
        };
    }

    pub fn deinit(*_: ProtobufConstant, allocator: std.mem.Allocator) {
        switch (_.tag) {
            .Ident => {
                if (_.ident_val != null) {
                    _.ident_val.?.deinit(allocator);
                }
            },
            .String => {
                if (_.str_val != null) {
                    _.str_val.?.deinit(allocator);
                }
            },
            .ProtoMessage => {
                if (ptr := _.msg_val) {
                    ptr.deinit(allocator);
                    unsafe { allocator.destroy(ptr); }
                }
            },
            .Repeated => {
                for (*item of _.repeated_val.items) {
                    item.deinit(allocator);
                }
                _.repeated_val.deinit(allocator);
            },
            else => {},
        }
    }

    pub fn format(_: ProtobufConstant, allocator: std.mem.Allocator): []u8! {
        return switch (_.tag) {
            .U64 => try std.fmt.allocPrint(allocator, "{d}", .{_.u64_val}),
            .I64 => try std.fmt.allocPrint(allocator, "{d}", .{_.i64_val}),
            .F64 => try formatProtobufFloat(allocator, _.f64_val),
            .Bool => try unsafe { allocator.dupe(u8, if (_.bool_val) "true" else "false") },
            .Ident => try unsafe { allocator.dupe(u8, _.ident_val.?.asStr()) },
            .String => try _.str_val.?.quoted(allocator),
            .ProtoMessage => try _.msg_val.?.format(allocator),
            .Repeated => {
                let out = OwnedBytes.init(allocator);
                try out.appendByte('[');
                let idx: usize = 0;
                while (idx < _.repeated_val.items.len) {
                    const item = _.repeated_val.items[idx];
                    if (idx > 0) try out.appendByte(',');
                    const s = try item.format(allocator);
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(s);
                    idx += 1;
                }
                try out.appendByte(']');
                return try out.toOwnedSlice();
            },
        };
    }
}

/// Equivalent of `UninterpretedOption.NamePart`.
pub struct OptionNamePart {
    is_extension: bool,
    name: []u8,

    pub static fn direct(allocator: std.mem.Allocator, ident: []const u8): OptionNamePart! {
        return OptionNamePart{
            .is_extension = false,
            .name = try unsafe { allocator.dupe(u8, ident) },
        };
    }

    pub static fn ext(allocator: std.mem.Allocator, path: []const u8): OptionNamePart! {
        return OptionNamePart{
            .is_extension = true,
            .name = try unsafe { allocator.dupe(u8, path) },
        };
    }

    pub fn deinit(*_: OptionNamePart, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Option name: either a simple builtin identifier or a dotted extension path.
pub struct ProtobufOptionName {
    is_builtin: bool,
    builtin_name: []const u8,
    ext_parts: std.ArrayListUnmanaged(OptionNamePart),

    pub static fn simple(allocator: std.mem.Allocator, name: []const u8): ProtobufOptionName! {
        return ProtobufOptionName{
            .is_builtin = true,
            .builtin_name = try unsafe { allocator.dupe(u8, name) },
            .ext_parts = std.ArrayListUnmanaged(OptionNamePart).empty,
        };
    }

    pub static fn ext(parts: std.ArrayListUnmanaged(OptionNamePart)): ProtobufOptionName {
        return ProtobufOptionName{
            .is_builtin = false,
            .builtin_name = "",
            .ext_parts = parts,
        };
    }

    pub fn deinit(*_: ProtobufOptionName, allocator: std.mem.Allocator) {
        if (_.is_builtin) {
            unsafe { allocator.free(_.builtin_name); }
        } else {
            for (*p of _.ext_parts.items) {
                p.deinit(allocator);
            }
            _.ext_parts.deinit(allocator);
        }
    }

    pub fn format(_: ProtobufOptionName, allocator: std.mem.Allocator): []u8! {
        if (_.is_builtin) {
            return try unsafe { allocator.dupe(u8, _.builtin_name) };
        }
        let out = OwnedBytes.init(allocator);
        let idx: usize = 0;
        while (idx < _.ext_parts.items.len) {
            const part = _.ext_parts.items[idx];
            if (idx > 0) try out.appendByte('.');
            if (part.is_extension) {
                try out.appendByte('(');
                try out.appendSlice(part.name);
                try out.appendByte(')');
            } else {
                try out.appendSlice(part.name);
            }
            idx += 1;
        }
        return try out.toOwnedSlice();
    }
}

/// A protobuf option (`option name = value;` or `[name = value]`).
pub struct ProtobufOption {
    name: ProtobufOptionName,
    value: ProtobufConstant,

    pub fn deinit(*_: ProtobufOption, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        _.value.deinit(allocator);
    }
}

/// Kind of protobuf field type.
pub enum FieldTypeTag {
    Int32,
    Int64,
    Uint32,
    Uint64,
    Sint32,
    Sint64,
    Bool,
    Fixed64,
    Sfixed64,
    Double,
    String,
    Bytes,
    Fixed32,
    Sfixed32,
    Float,
    MessageOrEnum,
    Map,
    Group,
}

/// Key and value types for a `map<K, V>` field.
pub struct MapFieldType {
    key: FieldType,
    value: FieldType,

    pub fn deinit(*_: MapFieldType, allocator: std.mem.Allocator) {
        _.key.deinit(allocator);
        _.value.deinit(allocator);
    }
}

/// Deprecated proto2 `group` field definition.
pub struct Group {
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),

    pub fn deinit(*_: Group, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*f of _.fields.items) {
            f.deinit(allocator);
        }
        _.fields.deinit(allocator);
    }
}

/// Protobuf field type.
pub struct FieldType {
    tag: FieldTypeTag,
    path: ProtobufPath?,
    map_type: (*MapFieldType)?,
    group: (*Group)?,

    pub static fn primitive(tag: FieldTypeTag): FieldType {
        return FieldType{
            .tag = tag,
            .path = null,
            .map_type = null,
            .group = null,
        };
    }

    pub static fn messageOrEnum(path: ProtobufPath): FieldType {
        return FieldType{
            .tag = FieldTypeTag.MessageOrEnum,
            .path = path,
            .map_type = null,
            .group = null,
        };
    }

    pub static fn map(allocator: std.mem.Allocator, key: FieldType, val: FieldType): FieldType! {
        let ptr = try unsafe { allocator.create(MapFieldType) };
        ptr.* = MapFieldType{ .key = key, .value = val };
        return FieldType{
            .tag = FieldTypeTag.Map,
            .path = null,
            .map_type = ptr,
            .group = null,
        };
    }

    pub static fn groupType(allocator: std.mem.Allocator, g: Group): FieldType! {
        let ptr = try unsafe { allocator.create(Group) };
        ptr.* = g;
        return FieldType{
            .tag = FieldTypeTag.Group,
            .path = null,
            .map_type = null,
            .group = ptr,
        };
    }

    pub fn deinit(*_: FieldType, allocator: std.mem.Allocator) {
        switch (_.tag) {
            .MessageOrEnum => {
                if (_.path != null) {
                    _.path.?.deinit(allocator);
                }
            },
            .Map => {
                if (ptr := _.map_type) {
                    ptr.deinit(allocator);
                    unsafe { allocator.destroy(ptr); }
                }
            },
            .Group => {
                if (ptr := _.group) {
                    ptr.deinit(allocator);
                    unsafe { allocator.destroy(ptr); }
                }
            },
            else => {},
        }
    }

    pub fn isScalar(_: FieldType): bool {
        return switch (_.tag) {
            .MessageOrEnum, .Map, .Group => false,
            else => true,
        };
    }

    pub fn isValidMapKey(_: FieldType): bool {
        return switch (_.tag) {
            .Int32, .Int64, .Uint32, .Uint64, .Sint32, .Sint64, .Fixed32, .Fixed64, .Sfixed32, .Sfixed64, .Bool, .String => true,
            else => false,
        };
    }
}

/// A protobuf message field.
pub struct Field {
    loc: Loc,
    name: []u8,
    rule: Rule?,
    typ: FieldType,
    number: i32,
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub fn deinit(*_: Field, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        _.typ.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }
}

/// A `oneof` block inside a message.
pub struct OneOf {
    loc: Loc,
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub fn deinit(*_: OneOf, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*f of _.fields.items) {
            f.deinit(allocator);
        }
        _.fields.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }
}

/// An enum value entry (`FOO = 1 [deprecated = true];`).
pub struct EnumValue {
    loc: Loc,
    name: []u8,
    number: i32,
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub fn deinit(*_: EnumValue, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }
}

/// A protobuf `enum` definition.
pub struct Enumeration {
    loc: Loc,
    name: []u8,
    values: std.ArrayListUnmanaged(EnumValue),
    options: std.ArrayListUnmanaged(ProtobufOption),
    reserved_nums: std.ArrayListUnmanaged(RangeInclusive),
    reserved_names: std.ArrayListUnmanaged([]u8),

    pub fn deinit(*_: Enumeration, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*v of _.values.items) {
            v.deinit(allocator);
        }
        _.values.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
        _.reserved_nums.deinit(allocator);
        for (rn of _.reserved_names.items) {
            unsafe { allocator.free(rn); }
        }
        _.reserved_names.deinit(allocator);
    }

    pub fn valueByName(_: Enumeration, name: []const u8): EnumValue? {
        for (v of _.values.items) {
            if (std.mem.eql(u8, v.name, name)) return v;
        }
        return null;
    }
}

/// An `extend` field declaration.
pub struct Extension {
    loc: Loc,
    extendee: ProtobufPath,
    field: Field,

    pub fn deinit(*_: Extension, allocator: std.mem.Allocator) {
        _.extendee.deinit(allocator);
        _.field.deinit(allocator);
    }
}

/// A protobuf `message` definition.
pub struct ProtoMessage {
    loc: Loc,
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),
    oneofs: std.ArrayListUnmanaged(OneOf),
    reserved_nums: std.ArrayListUnmanaged(RangeInclusive),
    reserved_names: std.ArrayListUnmanaged([]u8),
    messages: std.ArrayListUnmanaged(ProtoMessage),
    enums: std.ArrayListUnmanaged(Enumeration),
    options: std.ArrayListUnmanaged(ProtobufOption),
    extension_ranges: std.ArrayListUnmanaged(RangeInclusive),
    extensions: std.ArrayListUnmanaged(Extension),

    pub static fn init(loc: Loc, name: []u8): ProtoMessage {
        return ProtoMessage{
            .loc = loc,
            .name = name,
            .fields = std.ArrayListUnmanaged(Field).empty,
            .oneofs = std.ArrayListUnmanaged(OneOf).empty,
            .reserved_nums = std.ArrayListUnmanaged(RangeInclusive).empty,
            .reserved_names = std.ArrayListUnmanaged([]u8).empty,
            .messages = std.ArrayListUnmanaged(ProtoMessage).empty,
            .enums = std.ArrayListUnmanaged(Enumeration).empty,
            .options = std.ArrayListUnmanaged(ProtobufOption).empty,
            .extension_ranges = std.ArrayListUnmanaged(RangeInclusive).empty,
            .extensions = std.ArrayListUnmanaged(Extension).empty,
        };
    }

    pub fn deinit(*_: ProtoMessage, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*f of _.fields.items) {
            f.deinit(allocator);
        }
        _.fields.deinit(allocator);
        for (*o of _.oneofs.items) {
            o.deinit(allocator);
        }
        _.oneofs.deinit(allocator);
        _.reserved_nums.deinit(allocator);
        for (rn of _.reserved_names.items) {
            unsafe { allocator.free(rn); }
        }
        _.reserved_names.deinit(allocator);
        for (*m of _.messages.items) {
            m.deinit(allocator);
        }
        _.messages.deinit(allocator);
        for (*e of _.enums.items) {
            e.deinit(allocator);
        }
        _.enums.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
        _.extension_ranges.deinit(allocator);
        for (*ext of _.extensions.items) {
            ext.deinit(allocator);
        }
        _.extensions.deinit(allocator);
    }

    /// Looks up a field by name across regular fields and oneof fields.
    pub fn fieldByName(_: ProtoMessage, name: []const u8): Field? {
        for (f of _.fields.items) {
            if (std.mem.eql(u8, f.name, name)) return f;
        }
        for (o of _.oneofs.items) {
            for (f of o.fields.items) {
                if (std.mem.eql(u8, f.name, name)) return f;
            }
        }
        return null;
    }

    /// Counts total fields including fields inside oneofs.
    pub fn totalFieldCount(_: ProtoMessage): usize {
        let count: usize = _.fields.items.len;
        for (o of _.oneofs.items) {
            count += o.fields.items.len;
        }
        return count;
    }
}

/// An `rpc` method inside a `service`.
pub struct Method {
    loc: Loc,
    name: []u8,
    input_type: ProtobufPath,
    output_type: ProtobufPath,
    client_streaming: bool,
    server_streaming: bool,
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub fn deinit(*_: Method, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        _.input_type.deinit(allocator);
        _.output_type.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }
}

/// A `service` definition.
pub struct Service {
    loc: Loc,
    name: []u8,
    methods: std.ArrayListUnmanaged(Method),
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub fn deinit(*_: Service, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (*m of _.methods.items) {
            m.deinit(allocator);
        }
        _.methods.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }
}

/// Top-level AST for a single parsed `.proto` file.
pub struct FileDescriptor {
    imports: std.ArrayListUnmanaged(Import),
    package: ProtobufAbsPath,
    syntax: Syntax,
    edition: ([]u8)?,
    messages: std.ArrayListUnmanaged(ProtoMessage),
    enums: std.ArrayListUnmanaged(Enumeration),
    extensions: std.ArrayListUnmanaged(Extension),
    services: std.ArrayListUnmanaged(Service),
    options: std.ArrayListUnmanaged(ProtobufOption),

    pub static fn init(allocator: std.mem.Allocator): FileDescriptor! {
        return FileDescriptor{
            .imports = std.ArrayListUnmanaged(Import).empty,
            .package = try ProtobufAbsPath.root(allocator),
            .syntax = Syntax.Proto2,
            .edition = null,
            .messages = std.ArrayListUnmanaged(ProtoMessage).empty,
            .enums = std.ArrayListUnmanaged(Enumeration).empty,
            .extensions = std.ArrayListUnmanaged(Extension).empty,
            .services = std.ArrayListUnmanaged(Service).empty,
            .options = std.ArrayListUnmanaged(ProtobufOption).empty,
        };
    }

    pub fn deinit(*_: FileDescriptor, allocator: std.mem.Allocator) {
        for (*imp of _.imports.items) {
            imp.deinit(allocator);
        }
        _.imports.deinit(allocator);
        _.package.deinit(allocator);
        if (ed := _.edition) {
            unsafe { allocator.free(ed); }
        }
        for (*m of _.messages.items) {
            m.deinit(allocator);
        }
        _.messages.deinit(allocator);
        for (*e of _.enums.items) {
            e.deinit(allocator);
        }
        _.enums.deinit(allocator);
        for (*ext of _.extensions.items) {
            ext.deinit(allocator);
        }
        _.extensions.deinit(allocator);
        for (*s of _.services.items) {
            s.deinit(allocator);
        }
        _.services.deinit(allocator);
        for (*opt of _.options.items) {
            opt.deinit(allocator);
        }
        _.options.deinit(allocator);
    }

    pub fn messageByName(_: FileDescriptor, name: []const u8): ProtoMessage? {
        for (m of _.messages.items) {
            if (std.mem.eql(u8, m.name, name)) return m;
        }
        return null;
    }

    pub fn enumByName(_: FileDescriptor, name: []const u8): Enumeration? {
        for (e of _.enums.items) {
            if (std.mem.eql(u8, e.name, name)) return e;
        }
        return null;
    }

    pub fn serviceByName(_: FileDescriptor, name: []const u8): Service? {
        for (s of _.services.items) {
            if (std.mem.eql(u8, s.name, name)) return s;
        }
        return null;
    }
}
