// WebAssembly Component Model WAST values (`WastVal`) AST, parser, equality, and formatter.
// Ported from crates.io/wast@264.0.0 src/component/wast.rs.

import { Span } from "../error.cp";
import { Float32, Float64 } from "../token.cp";
import { Parser } from "../parser.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Discriminant for a Component Model `WastVal` (used in Component Model WAST scripts).
pub enum WastValKind {
    Bool,
    U8,
    S8,
    U16,
    S16,
    U32,
    S32,
    U64,
    S64,
    F32,
    F64,
    Char,
    String,
    List,
    Record,
    Tuple,
    Variant,
    Enum,
    Option,
    Result,
    Flags,
    ErrorContext,
}

/// A named field inside a Component Model `WastVal` record.
pub struct WastValField {
    pub name: []const u8,
    pub value: *WastVal,
}

/// A Component Model WAST value (`bool.const`, `u32.const`, `str.const`, `list.const`, `record.const`, etc.).
pub struct WastVal {
    pub kind: WastValKind,
    pub bool_val: bool,
    pub u64_val: u64,
    pub i64_val: i64,
    pub f32_val: Float32,
    pub f64_val: Float64,
    pub char_val: u32,
    pub str_val: []const u8,
    pub tag_name: []const u8,
    pub is_ok: bool,
    pub has_payload: bool,
    pub payload: (*WastVal)?,
    pub items: ManagedVec<*WastVal>,
    pub fields: ManagedVec<WastValField>,
    pub flag_names: ManagedVec<[]const u8>,

    pub static fn init(kind: WastValKind): WastVal {
        return WastVal {
            kind: kind,
            bool_val: false,
            u64_val: 0,
            i64_val: 0,
            f32_val: Float32.fromBits(0),
            f64_val: Float64.fromBits(0),
            char_val: 0,
            str_val: "",
            tag_name: "",
            is_ok: true,
            has_payload: false,
            payload: null,
            items: ManagedVec<*WastVal>.init(std.heap.page_allocator),
            fields: ManagedVec<WastValField>.init(std.heap.page_allocator),
            flag_names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
        };
    }

    pub static fn makeBool(v: bool): WastVal {
        let w = WastVal.init(WastValKind.Bool);
        w.bool_val = v;
        return w;
    }

    pub static fn makeU8(v: u8): WastVal {
        let w = WastVal.init(WastValKind.U8);
        w.u64_val = @as(u64, v);
        return w;
    }

    pub static fn makeS8(v: i8): WastVal {
        let w = WastVal.init(WastValKind.S8);
        w.i64_val = @as(i64, v);
        return w;
    }

    pub static fn makeU16(v: u16): WastVal {
        let w = WastVal.init(WastValKind.U16);
        w.u64_val = @as(u64, v);
        return w;
    }

    pub static fn makeS16(v: i16): WastVal {
        let w = WastVal.init(WastValKind.S16);
        w.i64_val = @as(i64, v);
        return w;
    }

    pub static fn makeU32(v: u32): WastVal {
        let w = WastVal.init(WastValKind.U32);
        w.u64_val = @as(u64, v);
        return w;
    }

    pub static fn makeS32(v: i32): WastVal {
        let w = WastVal.init(WastValKind.S32);
        w.i64_val = @as(i64, v);
        return w;
    }

    pub static fn makeU64(v: u64): WastVal {
        let w = WastVal.init(WastValKind.U64);
        w.u64_val = v;
        return w;
    }

    pub static fn makeS64(v: i64): WastVal {
        let w = WastVal.init(WastValKind.S64);
        w.i64_val = v;
        return w;
    }

    pub static fn makeF32(v: Float32): WastVal {
        let w = WastVal.init(WastValKind.F32);
        w.f32_val = v;
        return w;
    }

    pub static fn makeF64(v: Float64): WastVal {
        let w = WastVal.init(WastValKind.F64);
        w.f64_val = v;
        return w;
    }

    pub static fn makeChar(cp: u32): WastVal {
        let w = WastVal.init(WastValKind.Char);
        w.char_val = cp;
        return w;
    }

    pub static fn makeString(s: []const u8): WastVal {
        let w = WastVal.init(WastValKind.String);
        w.str_val = s;
        return w;
    }

    pub static fn makeEnum(name: []const u8): WastVal {
        let w = WastVal.init(WastValKind.Enum);
        w.tag_name = name;
        return w;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (pay := _.payload) {
            pay.deinit(alloc);
            unsafe { alloc.destroy(pay); }
            _.payload = null;
        }
        for (it of _.items.items) {
            it.deinit(alloc);
            unsafe { alloc.destroy(it); }
        }
        _.items.deinit();
        for (fld of _.fields.items) {
            fld.value.deinit(alloc);
            unsafe { alloc.destroy(fld.value); }
        }
        _.fields.deinit();
        _.flag_names.deinit();
    }

    /// Deep structural equality check for Component Model `WastVal`.
    pub fn eql(other: *const WastVal): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            WastValKind.Bool => _.bool_val == other.bool_val,
            WastValKind.U8, WastValKind.U16, WastValKind.U32, WastValKind.U64 => _.u64_val == other.u64_val,
            WastValKind.S8, WastValKind.S16, WastValKind.S32, WastValKind.S64 => _.i64_val == other.i64_val,
            WastValKind.F32 => _.f32_val.eqlBits(other.f32_val),
            WastValKind.F64 => _.f64_val.eqlBits(other.f64_val),
            WastValKind.Char => _.char_val == other.char_val,
            WastValKind.String => std.mem.eql(u8, _.str_val, other.str_val),
            WastValKind.Enum => std.mem.eql(u8, _.tag_name, other.tag_name),
            WastValKind.ErrorContext => std.mem.eql(u8, _.str_val, other.str_val),
            WastValKind.List, WastValKind.Tuple => {
                if (_.items.items.len != other.items.items.len) return false;
                let i: usize = 0;
                while (i < _.items.items.len) {
                    if (!_.items.items[i].eql(other.items.items[i])) return false;
                    i += 1;
                }
                return true;
            },
            WastValKind.Record => {
                if (_.fields.items.len != other.fields.items.len) return false;
                let i: usize = 0;
                while (i < _.fields.items.len) {
                    if (!std.mem.eql(u8, _.fields.items[i].name, other.fields.items[i].name)) return false;
                    if (!_.fields.items[i].value.eql(other.fields.items[i].value)) return false;
                    i += 1;
                }
                return true;
            },
            WastValKind.Flags => {
                if (_.flag_names.items.len != other.flag_names.items.len) return false;
                let i: usize = 0;
                while (i < _.flag_names.items.len) {
                    if (!std.mem.eql(u8, _.flag_names.items[i], other.flag_names.items[i])) return false;
                    i += 1;
                }
                return true;
            },
            WastValKind.Option => {
                if (_.has_payload != other.has_payload) return false;
                if (_.has_payload) {
                    return _.payload.?.eql(other.payload.?);
                }
                return true;
            },
            WastValKind.Result => {
                if (_.is_ok != other.is_ok || _.has_payload != other.has_payload) return false;
                if (_.has_payload) {
                    return _.payload.?.eql(other.payload.?);
                }
                return true;
            },
            WastValKind.Variant => {
                if (!std.mem.eql(u8, _.tag_name, other.tag_name)) return false;
                if (_.has_payload != other.has_payload) return false;
                if (_.has_payload) {
                    return _.payload.?.eql(other.payload.?);
                }
                return true;
            },
        };
    }
}

/// Parses a Component Model `WastVal` S-expression (e.g. `(bool.const true)`, `(u32.const 42)`,
/// `(str.const "hi")`, `(list.const (u32.const 1) (u32.const 2))`, `(record.const (field "a" (u32.const 1)))`).
pub fn parseWastVal(p: *Parser): WastVal! {
    const alloc = p.alloc();
    let sub = try p.enterParens();
    const kw = try sub.parseAnyKeyword();

    if (std.mem.eql(u8, kw, "bool.const")) {
        let b: bool = false;
        if (sub.tryParseKeyword("true")) {
            b = true;
        } else if (sub.tryParseKeyword("false")) {
            b = false;
        } else {
            sub.fail("expected 'true' or 'false' in bool.const");
            return error.UnexpectedToken;
        }
        try sub.expectEmpty();
        return WastVal.makeBool(b);
    }

    if (std.mem.eql(u8, kw, "u8.const")) {
        const v = try sub.parseU8();
        try sub.expectEmpty();
        return WastVal.makeU8(v);
    }
    if (std.mem.eql(u8, kw, "s8.const")) {
        const v = try sub.parseI32();
        if (v < -128 || v > 127) return error.Overflow;
        try sub.expectEmpty();
        return WastVal.makeS8(@as(i8, @intCast(v)));
    }
    if (std.mem.eql(u8, kw, "u16.const")) {
        const v = try sub.parseU32();
        if (v > 65535) return error.Overflow;
        try sub.expectEmpty();
        return WastVal.makeU16(@as(u16, @intCast(v)));
    }
    if (std.mem.eql(u8, kw, "s16.const")) {
        const v = try sub.parseI32();
        if (v < -32768 || v > 32767) return error.Overflow;
        try sub.expectEmpty();
        return WastVal.makeS16(@as(i16, @intCast(v)));
    }
    if (std.mem.eql(u8, kw, "u32.const")) {
        const v = try sub.parseU32();
        try sub.expectEmpty();
        return WastVal.makeU32(v);
    }
    if (std.mem.eql(u8, kw, "s32.const")) {
        const v = try sub.parseI32();
        try sub.expectEmpty();
        return WastVal.makeS32(v);
    }
    if (std.mem.eql(u8, kw, "u64.const")) {
        const v = try sub.parseU64();
        try sub.expectEmpty();
        return WastVal.makeU64(v);
    }
    if (std.mem.eql(u8, kw, "s64.const")) {
        const v = try sub.parseI64();
        try sub.expectEmpty();
        return WastVal.makeS64(v);
    }
    if (std.mem.eql(u8, kw, "f32.const") || std.mem.eql(u8, kw, "float32.const")) {
        const v = try sub.parseF32();
        try sub.expectEmpty();
        return WastVal.makeF32(v);
    }
    if (std.mem.eql(u8, kw, "f64.const") || std.mem.eql(u8, kw, "float64.const")) {
        const v = try sub.parseF64();
        try sub.expectEmpty();
        return WastVal.makeF64(v);
    }
    if (std.mem.eql(u8, kw, "char.const")) {
        const s = try sub.parseString();
        try sub.expectEmpty();
        if (s.len == 0) return error.InvalidString;
        const cp = std.unicode.utf8Decode(s) catch return error.InvalidUnicode;
        return WastVal.makeChar(@as(u32, cp));
    }
    if (std.mem.eql(u8, kw, "str.const")) {
        const s = try sub.parseString();
        try sub.expectEmpty();
        return WastVal.makeString(s);
    }
    if (std.mem.eql(u8, kw, "enum.const")) {
        const name = try sub.parseString();
        try sub.expectEmpty();
        return WastVal.makeEnum(name);
    }
    if (std.mem.eql(u8, kw, "list.const") || std.mem.eql(u8, kw, "tuple.const")) {
        const is_list = std.mem.eql(u8, kw, "list.const");
        let w = WastVal.init(if (is_list) WastValKind.List else WastValKind.Tuple);
        w.items.alloc = alloc;
        errdefer w.deinit(alloc);
        while (!sub.isEmpty()) {
            const elem = try parseWastVal(&sub);
            let ptr = try unsafe { alloc.create(WastVal) };
            ptr.* = elem;
            try w.items.push(ptr);
        }
        return w;
    }
    if (std.mem.eql(u8, kw, "record.const")) {
        let w = WastVal.init(WastValKind.Record);
        w.fields.alloc = alloc;
        errdefer w.deinit(alloc);
        while (!sub.isEmpty()) {
            let fsub = try sub.enterParens();
            * = try fsub.parseKeyword("field");
            const fname = try fsub.parseString();
            const fval = try parseWastVal(&fsub);
            try fsub.expectEmpty();
            let ptr = try unsafe { alloc.create(WastVal) };
            ptr.* = fval;
            try w.fields.push(WastValField { name: fname, value: ptr });
        }
        return w;
    }
    if (std.mem.eql(u8, kw, "flags.const")) {
        let w = WastVal.init(WastValKind.Flags);
        w.flag_names.alloc = alloc;
        errdefer w.deinit(alloc);
        while (!sub.isEmpty()) {
            try w.flag_names.push(try sub.parseString());
        }
        return w;
    }
    if (std.mem.eql(u8, kw, "option.none")) {
        try sub.expectEmpty();
        return WastVal.init(WastValKind.Option);
    }
    if (std.mem.eql(u8, kw, "option.some")) {
        let w = WastVal.init(WastValKind.Option);
        errdefer w.deinit(alloc);
        const inner = try parseWastVal(&sub);
        try sub.expectEmpty();
        let ptr = try unsafe { alloc.create(WastVal) };
        ptr.* = inner;
        w.has_payload = true;
        w.payload = ptr;
        return w;
    }
    if (std.mem.eql(u8, kw, "result.ok") || std.mem.eql(u8, kw, "result.err")) {
        let w = WastVal.init(WastValKind.Result);
        errdefer w.deinit(alloc);
        w.is_ok = std.mem.eql(u8, kw, "result.ok");
        if (!sub.isEmpty()) {
            const inner = try parseWastVal(&sub);
            let ptr = try unsafe { alloc.create(WastVal) };
            ptr.* = inner;
            w.has_payload = true;
            w.payload = ptr;
        }
        try sub.expectEmpty();
        return w;
    }
    if (std.mem.eql(u8, kw, "variant.const")) {
        let w = WastVal.init(WastValKind.Variant);
        errdefer w.deinit(alloc);
        w.tag_name = try sub.parseString();
        if (!sub.isEmpty()) {
            const inner = try parseWastVal(&sub);
            let ptr = try unsafe { alloc.create(WastVal) };
            ptr.* = inner;
            w.has_payload = true;
            w.payload = ptr;
        }
        try sub.expectEmpty();
        return w;
    }
    if (std.mem.eql(u8, kw, "error-context.const")) {
        let w = WastVal.init(WastValKind.ErrorContext);
        w.str_val = try sub.parseString();
        try sub.expectEmpty();
        return w;
    }

    sub.fail("unknown Component Model WastVal expression");
    return error.UnexpectedToken;
}
