// Type descriptors and recursive runtime validation engine (src/types.ts)
const std = @import("std");
import { PathSegment, NoopContext, DetailContext, DetailUnionResolver, CheckContext } from "./util.cp";

export const TypeError = error {
    UnknownType,
    RestMustBeArray,
    NotAnEnumType,
    UnknownEnumValue,
    RecursionLimitExceeded,
};

export union(enum) LiteralValue {
    string: []const u8,
    integer: i64,
    float: f64,
    boolean: bool,
    null_val: void,

    pub fn matches(val: std.json.Value): bool {
        return switch (_) {
            .string => |s| switch (val) {
                .string => |vs| std.mem.eql(u8, s, vs),
                else => false,
            },
            .integer => |n| switch (val) {
                .integer => |vn| n == vn,
                .float => |vf| @as(f64, @floatFromInt(n)) == vf,
                else => false,
            },
            .float => |f| switch (val) {
                .float => |vf| f == vf,
                .integer => |vn| f == @as(f64, @floatFromInt(vn)),
                else => false,
            },
            .boolean => |b| switch (val) {
                .bool => |vb| b == vb,
                else => false,
            },
            .null_val => switch (val) {
                .null => true,
                else => false,
            },
        };
    }

    pub fn formatName(buf: []u8): []const u8 {
        return switch (_) {
            .string => |s| std.fmt.bufPrint(buf, "\"{s}\"", .{s}) catch "\"...\"",
            .integer => |n| std.fmt.bufPrint(buf, "{d}", .{n}) catch "0",
            .float => |f| std.fmt.bufPrint(buf, "{d}", .{f}) catch "0.0",
            .boolean => |b| if (b) "true" else "false",
            .null_val => "null",
        };
    }
}

export enum BasicKind {
    any,
    unknown,
    number,
    object,
    boolean,
    string,
    symbol,
    void_type,
    undefined_type,
    null_type,
    never,
    date,
    regexp,
    buffer,
    typed_array,
}

export struct BasicType {
    kind: BasicKind,
    message: []const u8,

    pub fn matches(val_opt: std.json.Value?): bool {
        if (val_opt == null) {
            return switch (_.kind) {
                .any, .unknown, .void_type, .undefined_type => true,
                else => false,
            };
        }
        const val = val_opt.?;
        return switch (_.kind) {
            .any, .unknown => true,
            .number => switch (val) {
                .integer, .float, .number_string => true,
                else => false,
            },
            .object => switch (val) {
                .object, .array => true,
                else => false,
            },
            .boolean => switch (val) {
                .bool => true,
                else => false,
            },
            .string => switch (val) {
                .string => true,
                else => false,
            },
            .symbol => false,
            .void_type => switch (val) {
                .null => true,
                else => false,
            },
            .undefined_type => false,
            .null_type => switch (val) {
                .null => true,
                else => false,
            },
            .never => false,
            .date, .regexp => switch (val) {
                .string, .object => true,
                else => false,
            },
            .buffer, .typed_array => switch (val) {
                .array => true,
                else => false,
            },
        };
    }
}

export struct TName { name: []const u8 }
export struct TLiteral { value: LiteralValue }
export struct TArray { element: *const TType }
export struct RestType { element: *const TType, start: usize = 0 }
export struct TTuple { elements: []const *const TType, rest_type: (*const TType)? = null }
export struct TUnion { members: []const *const TType }
export struct TIntersection { members: []const *const TType }
export struct EnumMember { name: []const u8, value: LiteralValue }
export struct TEnumType { members: []const EnumMember }
export struct TEnumLiteral { enum_name: []const u8, prop: []const u8 }
export struct TProp { name: []const u8, ttype: *const TType, is_opt: bool = false }
export struct TIface { bases: []const []const u8 = &.{}, props: []const TProp = &.{}, index_type: (*const TType)? = null }
export struct TOptional { ttype: *const TType }
export struct TParam { name: []const u8, ttype: *const TType, is_opt: bool = false }
export struct TParamList { params: []const TParam }
export struct TFunc { param_list: TParamList, result: *const TType }

/// Tagged union representing all TypeScript runtime type nodes in ts-interface-checker.
export union(enum) TType {
    t_name: TName, t_literal: TLiteral, t_array: TArray, t_rest: RestType,
    t_tuple: TTuple, t_union: TUnion, t_intersection: TIntersection, t_enum: TEnumType,
    t_enum_lit: TEnumLiteral, t_iface: TIface, t_optional: TOptional, t_func: TFunc,
    t_param_list: TParamList, t_basic: BasicType,
}

/// Builder helper functions mirroring ts-interface-checker's t.name/lit/array/tuple/union/iface/etc.
export fn name(type_name: []const u8): TType { return TType { .t_name = TName { name: type_name } }; }
export fn litStr(val: []const u8): TType { return TType { .t_literal = TLiteral { value: LiteralValue { .string = val } } }; }
export fn litInt(val: i64): TType { return TType { .t_literal = TLiteral { value: LiteralValue { .integer = val } } }; }
export fn litFloat(val: f64): TType { return TType { .t_literal = TLiteral { value: LiteralValue { .float = val } } }; }
export fn litBool(val: bool): TType { return TType { .t_literal = TLiteral { value: LiteralValue { .boolean = val } } }; }
export fn litNull(): TType { return TType { .t_literal = TLiteral { value: LiteralValue { .null_val = {} } } }; }
export fn array(element: *const TType): TType { return TType { .t_array = TArray { element: element } }; }
export fn rest(element: *const TType): TType { return TType { .t_rest = RestType { element: element, start: 0 } }; }
export fn tuple(elements: []const *const TType, rest_elem: (*const TType)?): TType { return TType { .t_tuple = TTuple { elements: elements, rest_type: rest_elem } }; }
export fn unionType(members: []const *const TType): TType { return TType { .t_union = TUnion { members: members } }; }
export fn intersection(members: []const *const TType): TType { return TType { .t_intersection = TIntersection { members: members } }; }
export fn enumtype(members: []const EnumMember): TType { return TType { .t_enum = TEnumType { members: members } }; }
export fn enumlit(enum_name: []const u8, prop_name: []const u8): TType { return TType { .t_enum_lit = TEnumLiteral { enum_name: enum_name, prop: prop_name } }; }
export fn iface(bases: []const []const u8, props: []const TProp, index_type: (*const TType)?): TType { return TType { .t_iface = TIface { bases: bases, props: props, index_type: index_type } }; }
export fn opt(inner: *const TType): TType { return TType { .t_optional = TOptional { ttype: inner } }; }
export fn prop(prop_name: []const u8, ttype: *const TType): TProp { return TProp { name: prop_name, ttype: ttype, is_opt: false }; }
export fn optProp(prop_name: []const u8, ttype: *const TType): TProp { return TProp { name: prop_name, ttype: ttype, is_opt: true }; }
export fn param(param_name: []const u8, ttype: *const TType, is_opt: bool): TParam { return TParam { name: param_name, ttype: ttype, is_opt: is_opt }; }
export fn func(result: *const TType, params: []const TParam): TType { return TType { .t_func = TFunc { param_list: TParamList { params: params }, result: result } }; }

export struct NamedTypeEntry { name: []const u8, ttype: TType }

/// Built-in basic type definitions matching ts-interface-checker's basicTypes.
pub fn lookupBasicType(type_name: []const u8): BasicType? {
    if (std.mem.eql(u8, type_name, "any")) return BasicType { kind: .any, message: "is invalid" };
    if (std.mem.eql(u8, type_name, "unknown")) return BasicType { kind: .unknown, message: "is invalid" };
    if (std.mem.eql(u8, type_name, "number")) return BasicType { kind: .number, message: "is not a number" };
    if (std.mem.eql(u8, type_name, "object")) return BasicType { kind: .object, message: "is not an object" };
    if (std.mem.eql(u8, type_name, "boolean")) return BasicType { kind: .boolean, message: "is not a boolean" };
    if (std.mem.eql(u8, type_name, "string")) return BasicType { kind: .string, message: "is not a string" };
    if (std.mem.eql(u8, type_name, "symbol")) return BasicType { kind: .symbol, message: "is not a symbol" };
    if (std.mem.eql(u8, type_name, "void")) return BasicType { kind: .void_type, message: "is not void" };
    if (std.mem.eql(u8, type_name, "undefined")) return BasicType { kind: .undefined_type, message: "is not undefined" };
    if (std.mem.eql(u8, type_name, "null")) return BasicType { kind: .null_type, message: "is not null" };
    if (std.mem.eql(u8, type_name, "never")) return BasicType { kind: .never, message: "is unexpected" };
    if (std.mem.eql(u8, type_name, "Date")) return BasicType { kind: .date, message: "is not a Date" };
    if (std.mem.eql(u8, type_name, "RegExp")) return BasicType { kind: .regexp, message: "is not a RegExp" };
    if (std.mem.eql(u8, type_name, "Buffer")) return BasicType { kind: .buffer, message: "is not a Buffer" };
    if (std.mem.eql(u8, type_name, "Uint8Array") || std.mem.eql(u8, type_name, "Int32Array") || std.mem.eql(u8, type_name, "Float64Array")) {
        return BasicType { kind: .typed_array, message: "is not a typed array" };
    }
    return null;
}

/// Map of named types in a validation suite.
export struct TypeSuite {
    allocator: std.mem.Allocator,
    map: std.StringHashMap(TType),

    pub static fn init(allocator: std.mem.Allocator): TypeSuite {
        return TypeSuite {
            allocator: allocator,
            map: std.StringHashMap(TType).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }

    pub fn put(*_, type_name: []const u8, ttype: TType): !void {
        try _.map.put(type_name, ttype);
    }

    pub fn get(type_name: []const u8): TType? {
        if (found := _.map.get(type_name)) {
            return found;
        }
        if (basic := lookupBasicType(type_name)) {
            return TType { .t_basic = basic };
        }
        return null;
    }

    pub fn getPtr(type_name: []const u8): (*const TType)? {
        if (ptr := _.map.getPtr(type_name)) {
            return ptr;
        }
        return null;
    }
}

fn collectAllowedProps(suite: *const TypeSuite, ttype: *const TType, allowed: *std.StringHashMap(void), depth: usize): !void {
    if (depth > 64) return;
    switch (ttype.*) {
        .t_iface => |fi| {
            for (p of fi.props) try allowed.put(p.name, {});
            for (base_name of fi.bases) {
                if (bt := suite.getPtr(base_name)) try collectAllowedProps(suite, bt, allowed, depth + 1);
            }
        },
        .t_name => |tn| {
            if (bt := suite.getPtr(tn.name)) try collectAllowedProps(suite, bt, allowed, depth + 1);
        },
        .t_intersection => |ti| {
            for (m of ti.members) try collectAllowedProps(suite, m, allowed, depth + 1);
        },
        else => {},
    }
}

fn allowsUndefined(suite: *const TypeSuite, ttype: *const TType, depth: usize): bool {
    if (depth > 32) return false;
    return switch (ttype.*) {
        .t_optional => true,
        .t_basic => |b| b.matches(null),
        .t_name => |tn| {
            if (resolved := suite.get(tn.name)) {
                return allowsUndefined(suite, &resolved, depth + 1);
            }
            return false;
        },
        .t_union => |tu| {
            for (m of tu.members) {
                if (allowsUndefined(suite, m, depth + 1)) return true;
            }
            return false;
        },
        else => false,
    };
}

fn getTypeLabel(ttype: *const TType, buf: []u8): ([]const u8)? {
    return switch (ttype.*) {
        .t_name => |tn| tn.name,
        .t_literal => |tl| tl.value.formatName(buf),
        .t_array => |ta| {
            let inner_buf: [64]u8 = undefined;
            if (inner := getTypeLabel(ta.element, &inner_buf)) {
                return std.fmt.bufPrint(buf, "{s}[]", .{inner}) catch null;
            }
            return null;
        },
        else => null,
    };
}

fn checkInFork(
    allocator: std.mem.Allocator,
    suite: *const TypeSuite,
    ttype: *const TType,
    val_opt: std.json.Value?,
    strict: bool,
    ctx: *CheckContext,
    inherited_allowed: *std.StringHashMap(void),
    use_inherited: bool,
    fail_prop: ([]const u8)?,
    depth: usize,
): !bool {
    switch (ctx.*) {
        .noop => |n| {
            const ok = try evaluateTypeInner(allocator, suite, ttype, val_opt, strict, ctx, inherited_allowed, use_inherited, depth);
            if (!ok) {
                if (fp := fail_prop) {
                    * = n.fail(PathSegment { .prop = fp }, null, 1);
                }
            }
            return n.completeFork();
        },
        .detail => |d| {
            const fk = try d.fork();
            let fk_ctx = CheckContext { .detail = fk };
            const ok = try evaluateTypeInner(allocator, suite, ttype, val_opt, strict, &fk_ctx, inherited_allowed, use_inherited, depth);
            if (!ok) {
                if (fp := fail_prop) {
                    * = fk.fail(PathSegment { .prop = fp }, null, 1);
                }
            }
            return d.completeFork();
        },
    }
}

fn failInFork(ctx: *CheckContext, prop_name: []const u8, msg: []const u8, score: i32): !bool {
    switch (ctx.*) {
        .noop => |n| {
            * = n.fail(PathSegment { .prop = prop_name }, msg, score);
            return n.completeFork();
        },
        .detail => |d| {
            const fk = try d.fork();
            * = fk.fail(PathSegment { .prop = prop_name }, msg, score);
            return d.completeFork();
        },
    }
}

/// Evaluates `ttype` against `val_opt` (where `null` represents JS `undefined`).
export fn evaluateType(
    allocator: std.mem.Allocator,
    suite: *const TypeSuite,
    ttype: *const TType,
    val_opt: std.json.Value?,
    strict: bool,
    ctx: *CheckContext,
    depth: usize,
): !bool {
    let empty_allowed = std.StringHashMap(void).init(allocator);
    defer empty_allowed.deinit();
    return try evaluateTypeInner(allocator, suite, ttype, val_opt, strict, ctx, &empty_allowed, false, depth);
}

fn evaluateTypeInner(
    allocator: std.mem.Allocator,
    suite: *const TypeSuite,
    ttype: *const TType,
    val_opt: std.json.Value?,
    strict: bool,
    ctx: *CheckContext,
    inherited_allowed: *std.StringHashMap(void),
    use_inherited: bool,
    depth: usize,
): !bool {
    if (depth > 64) {
        return TypeError.RecursionLimitExceeded;
    }

    switch (ttype.*) {
        .t_basic => |b| {
            if (b.matches(val_opt)) return true;
            return ctx.fail(PathSegment { .none = {} }, b.message, 0);
        },
        .t_name => |tn| {
            const resolved_opt = suite.get(tn.name);
            if (resolved_opt == null) {
                return TypeError.UnknownType;
            }
            const resolved = resolved_opt.?;
            const ok = try evaluateTypeInner(allocator, suite, &resolved, val_opt, strict, ctx, inherited_allowed, use_inherited, depth + 1);
            if (ok) return true;
            switch (resolved) {
                .t_basic, .t_name => return false,
                else => {
                    let msg_buf: [128]u8 = undefined;
                    const msg = std.fmt.bufPrint(&msg_buf, "is not a {s}", .{tn.name}) catch "is not a valid type";
                    return ctx.fail(PathSegment { .none = {} }, msg, 0);
                },
            }
        },
        .t_literal => |tl| {
            if (val := val_opt) {
                if (tl.value.matches(val)) return true;
            }
            let name_buf: [96]u8 = undefined;
            let msg_buf: [128]u8 = undefined;
            const lit_str = tl.value.formatName(&name_buf);
            const msg = std.fmt.bufPrint(&msg_buf, "is not {s}", .{lit_str}) catch "is not literal";
            return ctx.fail(PathSegment { .none = {} }, msg, -1);
        },
        .t_array => |ta| {
            if (val := val_opt) {
                switch (val) {
                    .array => |arr| {
                        for (i of 0..arr.items.len) {
                            const ok = try evaluateTypeInner(allocator, suite, ta.element, arr.items[i], strict, ctx, inherited_allowed, false, depth + 1);
                            if (!ok) {
                                return ctx.fail(PathSegment { .index = i }, null, 1);
                            }
                        }
                        return true;
                    },
                    else => {},
                }
            }
            return ctx.fail(PathSegment { .none = {} }, "is not an array", 0);
        },
        .t_rest => |tr| {
            if (val := val_opt) {
                switch (val) {
                    .array => |arr| {
                        let i = tr.start;
                        while (i < arr.items.len) {
                            const ok = try evaluateTypeInner(allocator, suite, tr.element, arr.items[i], strict, ctx, inherited_allowed, false, depth + 1);
                            if (!ok) {
                                return ctx.fail(PathSegment { .index = i }, null, 1);
                            }
                            i += 1;
                        }
                        return true;
                    },
                    else => {},
                }
            }
            return ctx.fail(PathSegment { .none = {} }, "is not an array", 0);
        },
        .t_tuple => |tt| {
            if (val := val_opt) {
                switch (val) {
                    .array => |arr| {
                        for (i of 0..tt.elements.len) {
                            const elem_val: std.json.Value? = if (i < arr.items.len) arr.items[i] else null;
                            const ok = try evaluateTypeInner(allocator, suite, tt.elements[i], elem_val, strict, ctx, inherited_allowed, false, depth + 1);
                            if (!ok) {
                                return ctx.fail(PathSegment { .index = i }, null, 1);
                            }
                        }
                        if (rest_elem := tt.rest_type) {
                            let i = tt.elements.len;
                            while (i < arr.items.len) {
                                const ok = try evaluateTypeInner(allocator, suite, rest_elem, arr.items[i], strict, ctx, inherited_allowed, false, depth + 1);
                                if (!ok) {
                                    return ctx.fail(PathSegment { .index = i }, null, 1);
                                }
                                i += 1;
                            }
                            return true;
                        }
                        if (strict && arr.items.len > tt.elements.len) {
                            return ctx.fail(PathSegment { .index = tt.elements.len }, "is extraneous", 2);
                        }
                        return true;
                    },
                    else => {},
                }
            }
            return ctx.fail(PathSegment { .none = {} }, "is not an array", 0);
        },
        .t_union => |tu| {
            switch (ctx.*) {
                .noop => |n| {
                    for (m of tu.members) {
                        let sub = NoopContext.init();
                        let sub_ctx = CheckContext { .noop = &sub };
                        if (try evaluateTypeInner(allocator, suite, m, val_opt, strict, &sub_ctx, inherited_allowed, use_inherited, depth + 1)) {
                            return true;
                        }
                    }
                    return n.fail(PathSegment { .none = {} }, null, 0);
                },
                .detail => |d| {
                    let resolver = DetailUnionResolver.init(allocator);
                    defer resolver.deinit();
                    for (m of tu.members) {
                        const sub = try resolver.createContext();
                        let sub_ctx = CheckContext { .detail = sub };
                        if (try evaluateTypeInner(allocator, suite, m, val_opt, strict, &sub_ctx, inherited_allowed, use_inherited, depth + 1)) {
                            return true;
                        }
                    }
                    d.resolveUnion(&resolver);
                    let msg_buf = std.ArrayList(u8).empty;
                    defer msg_buf.deinit(allocator);
                    try msg_buf.appendSlice(allocator, "is none of ");
                    let named_count: usize = 0;
                    for (m of tu.members) {
                        let lbuf: [96]u8 = undefined;
                        if (lbl := getTypeLabel(m, &lbuf)) {
                            if (named_count > 0) try msg_buf.appendSlice(allocator, ", ");
                            try msg_buf.appendSlice(allocator, lbl);
                            named_count += 1;
                        }
                    }
                    const other = tu.members.len - named_count;
                    if (named_count > 0) {
                        if (other > 0) {
                            let obuf: [32]u8 = undefined;
                            const ostr = std.fmt.bufPrint(&obuf, ", {d} more", .{other}) catch "";
                            try msg_buf.appendSlice(allocator, ostr);
                        }
                    } else {
                        let obuf: [32]u8 = undefined;
                        const ostr = std.fmt.bufPrint(&obuf, "{d} types", .{other}) catch "types";
                        try msg_buf.appendSlice(allocator, ostr);
                    }
                    return d.fail(PathSegment { .none = {} }, msg_buf.items, 0);
                },
            }
        },
        .t_intersection => |ti| {
            let local_allowed = std.StringHashMap(void).init(allocator);
            defer local_allowed.deinit();
            let allowed_ptr = if (use_inherited) inherited_allowed else &local_allowed;
            if (strict) {
                for (m of ti.members) try collectAllowedProps(suite, m, allowed_ptr, depth + 1);
            }
            for (m of ti.members) {
                if (!(try checkInFork(allocator, suite, m, val_opt, strict, ctx, allowed_ptr, true, null, depth + 1))) return false;
            }
            return !ctx.failed();
        },
        .t_enum => |te| {
            if (val := val_opt) {
                for (mem of te.members) {
                    if (mem.value.matches(val)) return true;
                }
            }
            return ctx.fail(PathSegment { .none = {} }, "is not a valid enum value", 0);
        },
        .t_enum_lit => |el| {
            const enum_t_opt = suite.get(el.enum_name);
            if (enum_t_opt == null) return TypeError.UnknownType;
            switch (enum_t_opt.?) {
                .t_enum => |te| {
                    for (mem of te.members) {
                        if (std.mem.eql(u8, mem.name, el.prop)) {
                            if (val := val_opt) {
                                if (mem.value.matches(val)) return true;
                            }
                            let msg_buf: [128]u8 = undefined;
                            const msg = std.fmt.bufPrint(&msg_buf, "is not {s}.{s}", .{ el.enum_name, el.prop }) catch "is not enum literal";
                            return ctx.fail(PathSegment { .none = {} }, msg, -1);
                        }
                    }
                    return TypeError.UnknownEnumValue;
                },
                else => return TypeError.NotAnEnumType,
            }
        },
        .t_optional => |to| {
            if (val_opt == null) return true;
            return try evaluateTypeInner(allocator, suite, to.ttype, val_opt, strict, ctx, inherited_allowed, use_inherited, depth + 1);
        },
        .t_iface => |fi| {
            if (val_opt == null) return ctx.fail(PathSegment { .none = {} }, "is not an object", 0);
            const obj = switch (val_opt.?) {
                .object => |o| o,
                else => return ctx.fail(PathSegment { .none = {} }, "is not an object", 0),
            };

            let local_allowed = std.StringHashMap(void).init(allocator);
            defer local_allowed.deinit();
            let allowed_ptr = if (use_inherited) inherited_allowed else &local_allowed;
            if (strict) try collectAllowedProps(suite, ttype, allowed_ptr, depth);

            for (base_name of fi.bases) {
                const bt_opt = suite.get(base_name);
                if (bt_opt == null) return TypeError.UnknownType;
                const bt = bt_opt.?;
                if (!(try checkInFork(allocator, suite, &bt, val_opt, strict, ctx, allowed_ptr, true, null, depth + 1))) return false;
            }

            for (p of fi.props) {
                const v_opt = obj.get(p.name);
                if (v_opt == null) {
                    if (!p.is_opt && !allowsUndefined(suite, p.ttype, depth + 1)) {
                        if (!(try failInFork(ctx, p.name, "is missing", 1))) return false;
                    }
                } else {
                    if (!(try checkInFork(allocator, suite, p.ttype, v_opt, strict, ctx, allowed_ptr, false, p.name, depth + 1))) return false;
                }
            }

            if (idx_t := fi.index_type) {
                let it = obj.iterator();
                while (entry := it.next()) {
                    if (!(try checkInFork(allocator, suite, idx_t, entry.value_ptr.*, strict, ctx, allowed_ptr, false, entry.key_ptr.*, depth + 1))) return false;
                }
            } else if (strict) {
                let it = obj.iterator();
                while (entry := it.next()) {
                    if (!allowed_ptr.contains(entry.key_ptr.*)) {
                        if (!(try failInFork(ctx, entry.key_ptr.*, "is extraneous", 2))) return false;
                    }
                }
            }
            return !ctx.failed();
        },
        .t_func => {
            return ctx.fail(PathSegment { .none = {} }, "is not a function", 0);
        },
        .t_param_list => |pl| {
            if (val := val_opt) {
                switch (val) {
                    .array => |arr| {
                        for (i of 0..pl.params.len) {
                            const p = pl.params[i];
                            const arg_opt: std.json.Value? = if (i < arr.items.len) arr.items[i] else null;
                            if (arg_opt == null) {
                                const required = !p.is_opt && !allowsUndefined(suite, p.ttype, depth + 1);
                                if (required) {
                                    return ctx.fail(PathSegment { .prop = p.name }, "is missing", 1);
                                }
                            } else {
                                const ok = try evaluateTypeInner(allocator, suite, p.ttype, arg_opt, strict, ctx, inherited_allowed, false, depth + 1);
                                if (!ok) {
                                    return ctx.fail(PathSegment { .prop = p.name }, null, 1);
                                }
                            }
                        }
                        if (strict && arr.items.len > pl.params.len) {
                            return ctx.fail(PathSegment { .index = pl.params.len }, "is extraneous", 2);
                        }
                        return true;
                    },
                    else => {},
                }
            }
            return ctx.fail(PathSegment { .none = {} }, "is not an array", 0);
        },
    }
}
