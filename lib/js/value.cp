// Source: CP Native Dynamic JS Value Runtime (cap:js/value) for `cap from -js` | Synced: 2026-12-01
// ============================================================================
// lib/js/value.cp — Explicit Tagged Dynamic Value (`JsVal`) for JS/MJS Interop
// Zero-GC, Allocator-controlled dynamic value fallback when JS types cannot be
// statically narrowed by L0 (.d.ts) / L1 (JSDoc) / L2 (inference) / L3 (generics).
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { JSON, JsonValue, JsonTag } from "cap:json";

pub err JsValError {
    OutOfMemory,
    InvalidJson,
    TypeMismatch,
}

pub enum JsValTag: u8 {
    Undefined,
    Null,
    Bool,
    Num,
    Str,
    Array,
    Object,
}

pub struct JsProp {
    pub key: []const u8 = "",
    pub val: JsVal = JsVal{},
}

pub struct JsVal {
    pub tag: JsValTag = JsValTag.Undefined,
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub arr_val: []JsVal = &.{},
    pub obj_val: []JsProp = &.{},

    // --- Constructors (also targeted by cpc Plan-B JsVal implicit boxing) ---

    pub static fn undef(): JsVal {
        return JsVal{ tag: JsValTag.Undefined };
    }

    pub static fn nullVal(): JsVal {
        return JsVal{ tag: JsValTag.Null };
    }

    pub static fn boolean(b: bool): JsVal {
        return JsVal{ tag: JsValTag.Bool, bool_val: b };
    }

    pub static fn num(n: f64): JsVal {
        return JsVal{ tag: JsValTag.Num, num_val: n };
    }

    pub static fn int(n: i64): JsVal {
        return JsVal{ tag: JsValTag.Num, num_val: @floatFromInt(n) };
    }

    pub static fn str(s: []const u8): JsVal {
        return JsVal{ tag: JsValTag.Str, str_val: s };
    }

    pub static fn array(items: []JsVal): JsVal {
        return JsVal{ tag: JsValTag.Array, arr_val: items };
    }

    pub static fn object(props: []JsProp): JsVal {
        return JsVal{ tag: JsValTag.Object, obj_val: props };
    }

    pub static fn emptyArray(): JsVal {
        return JsVal{ tag: JsValTag.Array };
    }

    pub static fn emptyObject(): JsVal {
        return JsVal{ tag: JsValTag.Object };
    }

    // --- Property & Index Access (also targeted by cpc Plan-B v["k"] / v[i] sugar) ---

    pub fn get(key: []const u8): JsVal {
        if (_.tag == JsValTag.Object) {
            for (p of _.obj_val) {
                if (std.mem.eql(u8, p.key, key)) {
                    return p.val;
                }
            }
        }
        return JsVal.undef();
    }

    pub fn at(idx: usize): JsVal {
        if (_.tag == JsValTag.Array) {
            if (idx < _.arr_val.len) {
                return _.arr_val[idx];
            }
        } else if (_.tag == JsValTag.Str) {
            if (idx < _.str_val.len) {
                return JsVal.str(_.str_val[idx .. idx + 1]);
            }
        }
        return JsVal.undef();
    }

    /// Dynamic index lookup when the key itself is a `JsVal` (Str -> get, Num -> at).
    pub fn getVal(key: JsVal): JsVal {
        if (key.tag == JsValTag.Str) {
            return _.get(key.str_val);
        }
        if (key.tag == JsValTag.Num) {
            const iv = key.asInt();
            if (iv >= 0) return _.at(iv as usize);
        }
        return JsVal.undef();
    }

    pub fn has(key: []const u8): bool {
        if (_.tag != JsValTag.Object) return false;
        for (p of _.obj_val) {
            if (std.mem.eql(u8, p.key, key)) return true;
        }
        return false;
    }

    pub fn len(): usize {
        return switch (_.tag) {
            JsValTag.Array => _.arr_val.len,
            JsValTag.Str => _.str_val.len,
            JsValTag.Object => _.obj_val.len,
            else => 0,
        };
    }

    /// Set or update an object property using caller-managed allocator (Arena recommended).
    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: JsVal): void!JsValError {
        if (_.tag != JsValTag.Object) {
            _.tag = JsValTag.Object;
            _.obj_val = &.{};
        }
        let i: usize = 0;
        while (i < _.obj_val.len) : (i += 1) {
            if (std.mem.eql(u8, _.obj_val[i].key, key)) {
                _.obj_val[i].val = val;
                return;
            }
        }
        let next = unsafe { alloc.alloc(JsProp, _.obj_val.len + 1) } catch return JsValError.OutOfMemory;
        if (_.obj_val.len > 0) {
            @memcpy(next[0.._.obj_val.len], _.obj_val);
        }
        next[_.obj_val.len] = JsProp{ key: key, val: val };
        _.obj_val = next;
    }

    /// Append an element to a JsVal array using caller-managed allocator (Arena recommended).
    pub fn push(*_, alloc: std.mem.Allocator, val: JsVal): void!JsValError {
        if (_.tag != JsValTag.Array) {
            _.tag = JsValTag.Array;
            _.arr_val = &.{};
        }
        let next = unsafe { alloc.alloc(JsVal, _.arr_val.len + 1) } catch return JsValError.OutOfMemory;
        if (_.arr_val.len > 0) {
            @memcpy(next[0.._.arr_val.len], _.arr_val);
        }
        next[_.arr_val.len] = val;
        _.arr_val = next;
    }

    // --- JS Runtime Semantics ---

    pub fn typeOf(): []const u8 {
        return switch (_.tag) {
            JsValTag.Undefined => "undefined",
            JsValTag.Null => "object",
            JsValTag.Bool => "boolean",
            JsValTag.Num => "number",
            JsValTag.Str => "string",
            JsValTag.Array => "object",
            JsValTag.Object => "object",
        };
    }

    pub fn isNullish(): bool {
        return _.tag == JsValTag.Undefined || _.tag == JsValTag.Null;
    }

    pub fn isTruthy(): bool {
        return switch (_.tag) {
            JsValTag.Undefined => false,
            JsValTag.Null => false,
            JsValTag.Bool => _.bool_val,
            JsValTag.Num => _.num_val != 0.0 && !std.math.isNan(_.num_val),
            JsValTag.Str => _.str_val.len > 0,
            JsValTag.Array => true,
            JsValTag.Object => true,
        };
    }

    pub fn asBool(): bool {
        return _.isTruthy();
    }

    pub fn asNum(): f64 {
        return switch (_.tag) {
            JsValTag.Num => _.num_val,
            JsValTag.Bool => if (_.bool_val) 1.0 else 0.0,
            JsValTag.Null => 0.0,
            JsValTag.Str => std.fmt.parseFloat(f64, std.mem.trim(u8, _.str_val, " \t\r\n")) catch 0.0,
            else => 0.0,
        };
    }

    pub fn asInt(): i64 {
        const n = _.asNum();
        if (std.math.isNan(n) || std.math.isInf(n)) return 0;
        return @intFromFloat(n);
    }

    pub fn asStr(): []const u8 {
        if (_.tag == JsValTag.Str) return _.str_val;
        if (_.tag == JsValTag.Undefined) return "undefined";
        if (_.tag == JsValTag.Null) return "null";
        if (_.tag == JsValTag.Bool) return if (_.bool_val) "true" else "false";
        return "";
    }

    /// Strict JS equality (`===`).
    pub fn eq(other: JsVal): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            JsValTag.Undefined => true,
            JsValTag.Null => true,
            JsValTag.Bool => _.bool_val == other.bool_val,
            JsValTag.Num => _.num_val == other.num_val,
            JsValTag.Str => std.mem.eql(u8, _.str_val, other.str_val),
            JsValTag.Array => _.arr_val.ptr == other.arr_val.ptr && _.arr_val.len == other.arr_val.len,
            JsValTag.Object => _.obj_val.ptr == other.obj_val.ptr && _.obj_val.len == other.obj_val.len,
        };
    }

    /// Format any JsVal into a JS string (used by string concatenation).
    pub fn toString(alloc: std.mem.Allocator): ([]u8)!JsValError {
        return switch (_.tag) {
            JsValTag.Undefined => unsafe { alloc.dupe(u8, "undefined") } catch return JsValError.OutOfMemory,
            JsValTag.Null => unsafe { alloc.dupe(u8, "null") } catch return JsValError.OutOfMemory,
            JsValTag.Bool => unsafe { alloc.dupe(u8, if (_.bool_val) "true" else "false") } catch return JsValError.OutOfMemory,
            JsValTag.Str => unsafe { alloc.dupe(u8, _.str_val) } catch return JsValError.OutOfMemory,
            JsValTag.Num => blk: {
                const n = _.num_val;
                if (!std.math.isNan(n) && !std.math.isInf(n) && @trunc(n) == n && n >= -9007199254740991.0 && n <= 9007199254740991.0) {
                    const iv: i64 = @intFromFloat(n);
                    break :blk std.fmt.allocPrint(alloc, "{d}", .{iv}) catch return JsValError.OutOfMemory;
                }
                break :blk std.fmt.allocPrint(alloc, "{d}", .{n}) catch return JsValError.OutOfMemory;
            },
            else => _.toJson(alloc),
        };
    }

    /// JS `+` operator semantics: string concat if either side is Str, numeric add otherwise.
    pub fn add(alloc: std.mem.Allocator, other: JsVal): JsVal!JsValError {
        if (_.tag == JsValTag.Str || other.tag == JsValTag.Str) {
            const lhs = _.toString(alloc)?;
            const rhs = other.toString(alloc)?;
            const joined = std.fmt.allocPrint(alloc, "{s}{s}", .{ lhs, rhs }) catch return JsValError.OutOfMemory;
            return JsVal.str(joined);
        }
        return JsVal.num(_.asNum() + other.asNum());
    }

    // --- JSON Interop ---

    static fn fromJsonValue(alloc: std.mem.Allocator, jv: JsonValue): JsVal!JsValError {
        return switch (jv.tag) {
            JsonTag.Null => JsVal.nullVal(),
            JsonTag.Bool => JsVal.boolean(jv.bool_val),
            JsonTag.Number => JsVal.num(jv.num_val),
            JsonTag.String => JsVal.str(jv.str_val),
            JsonTag.Array => blk: {
                let items = unsafe { alloc.alloc(JsVal, jv.arr_val.len) } catch return JsValError.OutOfMemory;
                let i: usize = 0;
                while (i < jv.arr_val.len) : (i += 1) {
                    items[i] = JsVal.fromJsonValue(alloc, jv.arr_val[i])?;
                }
                break :blk JsVal.array(items);
            },
            JsonTag.Object => blk: {
                let props = unsafe { alloc.alloc(JsProp, jv.obj_val.len) } catch return JsValError.OutOfMemory;
                let i: usize = 0;
                while (i < jv.obj_val.len) : (i += 1) {
                    props[i] = JsProp{
                        key: jv.obj_val[i].key,
                        val: JsVal.fromJsonValue(alloc, jv.obj_val[i].value)?,
                    };
                }
                break :blk JsVal.object(props);
            },
        };
    }

    pub static fn fromJson(alloc: std.mem.Allocator, raw: []const u8): JsVal!JsValError {
        const jv = JSON.parse(alloc, raw) catch return JsValError.InvalidJson;
        return JsVal.fromJsonValue(alloc, jv);
    }

    fn writeJsonTo(alloc: std.mem.Allocator, out: *OwnedBytes): void!JsValError {
        switch (_.tag) {
            JsValTag.Undefined, JsValTag.Null => {
                out.appendSlice("null") catch return JsValError.OutOfMemory;
            },
            JsValTag.Bool => {
                out.appendSlice(if (_.bool_val) "true" else "false") catch return JsValError.OutOfMemory;
            },
            JsValTag.Num => {
                const s = _.toString(alloc)?;
                defer unsafe { alloc.free(s); }
                out.appendSlice(s) catch return JsValError.OutOfMemory;
            },
            JsValTag.Str => {
                out.appendByte('"') catch return JsValError.OutOfMemory;
                for (b of _.str_val) {
                    if (b == '"' || b == '\\') {
                        out.appendByte('\\') catch return JsValError.OutOfMemory;
                        out.appendByte(b) catch return JsValError.OutOfMemory;
                    } else if (b == '\n') {
                        out.appendSlice("\\n") catch return JsValError.OutOfMemory;
                    } else if (b == '\r') {
                        out.appendSlice("\\r") catch return JsValError.OutOfMemory;
                    } else if (b == '\t') {
                        out.appendSlice("\\t") catch return JsValError.OutOfMemory;
                    } else {
                        out.appendByte(b) catch return JsValError.OutOfMemory;
                    }
                }
                out.appendByte('"') catch return JsValError.OutOfMemory;
            },
            JsValTag.Array => {
                out.appendByte('[') catch return JsValError.OutOfMemory;
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    if (i > 0) out.appendByte(',') catch return JsValError.OutOfMemory;
                    _.arr_val[i].writeJsonTo(alloc, out)?;
                }
                out.appendByte(']') catch return JsValError.OutOfMemory;
            },
            JsValTag.Object => {
                out.appendByte('{') catch return JsValError.OutOfMemory;
                let i: usize = 0;
                while (i < _.obj_val.len) : (i += 1) {
                    if (i > 0) out.appendByte(',') catch return JsValError.OutOfMemory;
                    const key_val = JsVal.str(_.obj_val[i].key);
                    key_val.writeJsonTo(alloc, out)?;
                    out.appendByte(':') catch return JsValError.OutOfMemory;
                    _.obj_val[i].val.writeJsonTo(alloc, out)?;
                }
                out.appendByte('}') catch return JsValError.OutOfMemory;
            },
        }
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)!JsValError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        _.writeJsonTo(alloc, &out)?;
        return out.toOwnedSlice() catch return JsValError.OutOfMemory;
    }
}
