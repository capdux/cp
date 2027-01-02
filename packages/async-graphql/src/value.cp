// Core GraphQL Value, Error, Pos, PathSegment, Variables, and JSON codec
// Ported from crates.io/async-graphql@7.2.1 src/{error,base,request,response}.rs
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub err GqlErr {
    SyntaxError,
    UnexpectedToken,
    UnexpectedEof,
    ValidationError,
    UnknownField,
    UnknownType,
    UnknownFragment,
    UnknownVariable,
    FragmentCycle,
    DepthLimitExceeded,
    ComplexityLimitExceeded,
    DirectiveLimitExceeded,
    TypeMismatch,
    MissingArgument,
    InvalidOperation,
    InvalidJson,
    InvalidWebSocketMessage,
    OutOfMemory,
}

pub struct Pos {
    pub line: usize = 1;
    pub column: usize = 1;

    pub static fn init(line: usize, column: usize): Pos {
        return Pos{ line: line, column: column };
    }

    pub fn eql(other: Pos): bool {
        return _.line == other.line && _.column == other.column;
    }
}

pub enum PathSegmentKind {
    Field,
    Index,
}

pub struct PathSegment {
    pub kind: PathSegmentKind;
    pub field_name: []u8 = &.{},
    pub index_val: usize = 0;

    pub static fn field(alloc: std.mem.Allocator, name: string): !PathSegment {
        return PathSegment{ kind: .Field, field_name: unsafe { alloc.dupe(u8, name) }? };
    }

    pub static fn index(idx: usize): PathSegment {
        return PathSegment{ kind: .Index, index_val: idx };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .Field && _.field_name.len > 0) {
            unsafe { alloc.free(_.field_name); }
        }
    }
}

pub struct ServerError {
    pub alloc: std.mem.Allocator;
    pub message: []u8;
    pub locations: ManagedVec<Pos>;
    pub path: ManagedVec<PathSegment>;

    pub static fn init(alloc: std.mem.Allocator, message: string, pos: Pos?): !ServerError {
        let locs = ManagedVec<Pos>.init(alloc);
        if (p := pos) {
            locs.push(p)?;
        }
        return ServerError{
            alloc: alloc,
            message: unsafe { alloc.dupe(u8, message) }?,
            locations: locs,
            path: ManagedVec<PathSegment>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.message.len > 0) { unsafe { _.alloc.free(_.message); } }
        _.locations.deinit();
        let i: usize = 0;
        while (i < _.path.items.len) {
            _.path.items[i].deinit(_.alloc);
            i += 1;
        }
        _.path.deinit();
    }

    pub fn appendJson(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        out.appendSlice("{\"message\":")?;
        appendEscapedJsonString(out, _.message)?;
        if (_.locations.items.len > 0) {
            out.appendSlice(",\"locations\":[")?;
            let i: usize = 0;
            while (i < _.locations.items.len) {
                if (i > 0) { out.appendByte(',')?; }
                const loc = _.locations.items[i];
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{{\"line\":{d},\"column\":{d}}}", .{ loc.line, loc.column }) catch return GqlErr.OutOfMemory;
                out.appendSlice(s)?;
                i += 1;
            }
            out.appendByte(']')?;
        }
        out.appendByte('}')?;
    }
}

pub enum ValueKind {
    Null,
    Boolean,
    Int,
    Float,
    String,
    Enum,
    List,
    Object,
}

pub struct ObjectEntry {
    pub key: []u8;
    pub value: *Value;
}

pub struct Value {
    pub kind: ValueKind = .Null;
    pub bool_val: bool = false;
    pub int_val: i64 = 0;
    pub float_val: f64 = 0.0;
    pub str_val: []u8 = &.{},
    pub list_val: ManagedVec<*Value> = ManagedVec<*Value>.init(std.heap.page_allocator),
    pub obj_val: ManagedVec<ObjectEntry> = ManagedVec<ObjectEntry>.init(std.heap.page_allocator),

    pub static fn nullVal(): Value { return Value{ kind: .Null }; }
    pub static fn boolean(v: bool): Value { return Value{ kind: .Boolean, bool_val: v }; }
    pub static fn intVal(v: i64): Value { return Value{ kind: .Int, int_val: v }; }
    pub static fn floatVal(v: f64): Value { return Value{ kind: .Float, float_val: v }; }

    pub static fn stringVal(alloc: std.mem.Allocator, s: string): !Value {
        return Value{ kind: .String, str_val: unsafe { alloc.dupe(u8, s) }? };
    }

    pub static fn enumVal(alloc: std.mem.Allocator, s: string): !Value {
        return Value{ kind: .Enum, str_val: unsafe { alloc.dupe(u8, s) }? };
    }

    pub static fn listVal(): Value {
        return Value{ kind: .List, list_val: ManagedVec<*Value>.init(std.heap.page_allocator) };
    }

    pub static fn objectVal(): Value {
        return Value{ kind: .Object, obj_val: ManagedVec<ObjectEntry>.init(std.heap.page_allocator) };
    }

    pub fn listPush(*_, alloc: std.mem.Allocator, item: Value): !void {
        if (_.kind != .List) { return GqlErr.TypeMismatch; }
        if (_.list_val.buf.len == 0) { _.list_val.alloc = alloc; }
        let p = unsafe { alloc.create(Value) }?;
        p.* = item;
        _.list_val.push(p)?;
    }

    pub fn objectSet(*_, alloc: std.mem.Allocator, key: string, val: Value): !void {
        if (_.kind != .Object) { return GqlErr.TypeMismatch; }
        if (_.obj_val.buf.len == 0) { _.obj_val.alloc = alloc; }
        let i: usize = 0;
        while (i < _.obj_val.items.len) {
            if (std.mem.eql(u8, _.obj_val.items[i].key, key)) {
                _.obj_val.items[i].value.deinit(alloc);
                _.obj_val.items[i].value.* = val;
                return;
            }
            i += 1;
        }
        const kdup = unsafe { alloc.dupe(u8, key) }?;
        errdefer { unsafe { alloc.free(kdup); } }
        let p = unsafe { alloc.create(Value) }?;
        p.* = val;
        _.obj_val.push(ObjectEntry{ key: kdup, value: p })?;
    }

    pub fn objectGet(key: string): (*Value)? {
        if (_.kind != .Object) { return null; }
        let i: usize = 0;
        while (i < _.obj_val.items.len) {
            if (std.mem.eql(u8, _.obj_val.items[i].key, key)) {
                return _.obj_val.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .String, .Enum => {
                if (_.str_val.len > 0) { unsafe { alloc.free(_.str_val); } }
                _.str_val = &.{};
            },
            .List => {
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    _.list_val.items[i].deinit(alloc);
                    unsafe { alloc.destroy(_.list_val.items[i]); }
                    i += 1;
                }
                _.list_val.deinit();
            },
            .Object => {
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    unsafe { alloc.free(_.obj_val.items[i].key); }
                    _.obj_val.items[i].value.deinit(alloc);
                    unsafe { alloc.destroy(_.obj_val.items[i].value); }
                    i += 1;
                }
                _.obj_val.deinit();
            },
            else => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Value {
        return switch (_.kind) {
            .Null => Value.nullVal(),
            .Boolean => Value.boolean(_.bool_val),
            .Int => Value.intVal(_.int_val),
            .Float => Value.floatVal(_.float_val),
            .String => Value.stringVal(alloc, _.str_val),
            .Enum => Value.enumVal(alloc, _.str_val),
            .List => {
                let l = Value.listVal();
                errdefer l.deinit(alloc);
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    l.listPush(alloc, _.list_val.items[i].clone(alloc)?)?;
                    i += 1;
                }
                return l;
            },
            .Object => {
                let o = Value.objectVal();
                errdefer o.deinit(alloc);
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    o.objectSet(alloc, _.obj_val.items[i].key, _.obj_val.items[i].value.clone(alloc)?)?;
                    i += 1;
                }
                return o;
            },
        };
    }

    pub fn appendJson(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        switch (_.kind) {
            .Null => out.appendSlice("null")?,
            .Boolean => out.appendSlice(if (_.bool_val) "true" else "false")?,
            .Int => {
                let buf: [32]u8 = [0; 32];
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.int_val}) catch return GqlErr.OutOfMemory;
                out.appendSlice(s)?;
            },
            .Float => {
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.float_val}) catch return GqlErr.OutOfMemory;
                out.appendSlice(s)?;
            },
            .String, .Enum => appendEscapedJsonString(out, _.str_val)?,
            .List => {
                out.appendByte('[')?;
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    if (i > 0) { out.appendByte(',')?; }
                    _.list_val.items[i].appendJson(alloc, out)?;
                    i += 1;
                }
                out.appendByte(']')?;
            },
            .Object => {
                out.appendByte('{')?;
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    if (i > 0) { out.appendByte(',')?; }
                    appendEscapedJsonString(out, _.obj_val.items[i].key)?;
                    out.appendByte(':')?;
                    _.obj_val.items[i].value.appendJson(alloc, out)?;
                    i += 1;
                }
                out.appendByte('}')?;
            },
        }
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        _.appendJson(alloc, &out)?;
        return out.toOwnedSlice();
    }
}

pub fn appendEscapedJsonString(out: *OwnedBytes, s: string): !void {
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => out.appendByte(c)?,
        }
        i += 1;
    }
    out.appendByte('"')?;
}
