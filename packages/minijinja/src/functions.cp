// Built-in Jinja2/MiniJinja functions (`range`, `dict`, `debug`, `namespace`,
// `cycler`, `joiner`, `lipsum`) and `FunctionRegistry`.
// Ported from `minijinja@3.1.0/src/functions.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value, ValueKind, MapData } from "./value/value_core.cp";
import { SplitArgs } from "./value/value_argtypes.cp";
import {
    ObjectStore,
    RangeObject,
    NamespaceObject,
    CyclerObject,
    JoinerObject,
} from "./value/value_object.cp";

/// Custom function callback signature (`fn(alloc, args) -> Result(Value)`).
pub type CustomFunctionFn = *const fn (alloc: std.mem.Allocator, args: []const Value) Result(Value);

/// Registered custom function entry.
pub struct CustomFunctionEntry {
    name: []const u8 = "",
    func: CustomFunctionFn,
}

/// Registry holding user-defined custom functions registered on an `Environment`.
pub struct FunctionRegistry {
    entries: ManagedVec<CustomFunctionEntry>,

    pub static fn init(): FunctionRegistry {
        return FunctionRegistry{ entries: ManagedVec<CustomFunctionEntry>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): FunctionRegistry {
        return FunctionRegistry{ entries: ManagedVec<CustomFunctionEntry>.init(alloc) };
    }

    pub fn add(*_, alloc: std.mem.Allocator, fn_name: []const u8, func: CustomFunctionFn)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, fn_name)) {
                _.entries.items[i].func = func;
                return;
            }
        }
        const dup = unsafe { alloc.dupe(u8, fn_name) }?;
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(CustomFunctionEntry{ name: dup, func: func }) catch e => {
            unsafe { alloc.free(dup); }
            return e;
        };
    }

    pub fn get(fn_name: []const u8): CustomFunctionFn? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, fn_name)) return _.entries.items[i].func;
        }
        return null;
    }

    pub fn has(fn_name: []const u8): bool {
        return _.get(fn_name) != null;
    }

    pub fn invoke(alloc: std.mem.Allocator, fn_name: []const u8, args: []const Value): Result(Value)? {
        if (func := _.get(fn_name)) {
            return func(alloc, args);
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            unsafe { alloc.free(_.entries.items[i].name); }
        }
        _.entries.deinit();
    }
}

/// Returns `true` if `name` is a built-in MiniJinja global function.
pub fn isBuiltinFunctionName(name: []const u8): bool {
    return bytesEq(name, "range") ||
        bytesEq(name, "dict") ||
        bytesEq(name, "namespace") ||
        bytesEq(name, "cycler") ||
        bytesEq(name, "joiner") ||
        bytesEq(name, "lipsum") ||
        bytesEq(name, "debug");
}

/// Implements `range(stop)` or `range(start, stop, step=1)`.
/// Returns a `RangeObject` handle stored in `objects`.
pub fn fnRange(alloc: std.mem.Allocator, objects: *ObjectStore, args: []const Value): Result(Value) {
    if (args.len == 0 || args.len > 3) {
        return Result(Value){ .Err = MjError.invalidOperation("range() expects 1 to 3 integer arguments") };
    }
    let start: i64 = 0;
    let stop: i64 = 0;
    let step: i64 = 1;

    if (args.len == 1) {
        stop = args[0].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() stop must be an integer") };
    } else if (args.len == 2) {
        start = args[0].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() start must be an integer") };
        stop = args[1].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() stop must be an integer") };
    } else {
        start = args[0].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() start must be an integer") };
        stop = args[1].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() stop must be an integer") };
        step = args[2].asI64() ?? return Result(Value){ .Err = MjError.invalidOperation("range() step must be an integer") };
    }

    const r_res = RangeObject.new(start, stop, step);
    if (r_res.isErr()) return Result(Value){ .Err = r_res.unwrapErr() };
    const handle = objects.addRange(alloc, r_res.unwrap()) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = handle };
}

/// Implements `dict(a=1, b=2)` or `dict(existing_map, c=3)`.
pub fn fnDict(alloc: std.mem.Allocator, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };

    const map = MapData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    if (sa.positional.len == 1) {
        if (ents := sa.positional[0].asMapEntries()) {
            let i: usize = 0;
            while (i < ents.len) : (i += 1) {
                const ck = ents[i].key.clone(alloc) catch {
                    unsafe {
                        map.deinit(alloc);
                        unsafe { alloc.destroy(map); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                const cv = ents[i].val.clone(alloc) catch {
                    let k_tmp = ck;
                    k_tmp.deinit(alloc);
                    unsafe {
                        map.deinit(alloc);
                        unsafe { alloc.destroy(map); }
                    }
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                unsafe {
                    map.set(alloc, ck, cv) catch {
                        map.deinit(alloc);
                        unsafe { alloc.destroy(map); }
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
    }
    let j: usize = 0;
    while (j < sa.kwargs.entries.len) : (j += 1) {
        const ck = sa.kwargs.entries[j].key.clone(alloc) catch {
            unsafe {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const cv = sa.kwargs.entries[j].val.clone(alloc) catch {
            let k_tmp = ck;
            k_tmp.deinit(alloc);
            unsafe {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
            }
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        unsafe {
            map.set(alloc, ck, cv) catch {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    return Result(Value){ .Ok = Value.fromMapPtr(map) };
}

/// Implements `namespace(k=v, ...)` returning a mutable `NamespaceObject` handle.
pub fn fnNamespace(alloc: std.mem.Allocator, objects: *ObjectStore, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };

    let ns = NamespaceObject.init();
    if (sa.positional.len == 1) {
        if (ents := sa.positional[0].asMapEntries()) {
            let i: usize = 0;
            while (i < ents.len) : (i += 1) {
                if (ks := ents[i].key.asStr()) {
                    const cv = ents[i].val.clone(alloc) catch {
                        ns.deinit(alloc);
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    ns.set(alloc, ks, cv) catch {
                        ns.deinit(alloc);
                        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
            }
        }
    }
    let j: usize = 0;
    while (j < sa.kwargs.entries.len) : (j += 1) {
        if (ks := sa.kwargs.entries[j].key.asStr()) {
            const cv = sa.kwargs.entries[j].val.clone(alloc) catch {
                ns.deinit(alloc);
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            ns.set(alloc, ks, cv) catch {
                ns.deinit(alloc);
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    const handle = objects.addNamespace(alloc, ns) catch {
        ns.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = handle };
}

/// Implements `cycler(item1, item2, ...)` returning a `CyclerObject` handle.
pub fn fnCycler(alloc: std.mem.Allocator, objects: *ObjectStore, args: []const Value): Result(Value) {
    let cy = CyclerObject.init();
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const c = args[i].clone(alloc) catch {
            cy.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        cy.push(alloc, c) catch {
            cy.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }
    const handle = objects.addCycler(alloc, cy) catch {
        cy.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = handle };
}

/// Implements `joiner(sep=", ")` returning a `JoinerObject` handle.
pub fn fnJoiner(alloc: std.mem.Allocator, objects: *ObjectStore, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    if (err := sa.expectMaxPos(1)) return Result(Value){ .Err = err };
    const sep = sa.getStrArg(0, "sep") ?? ", ";
    let jn = JoinerObject.initOwned(alloc, sep) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const handle = objects.addJoiner(alloc, jn) catch {
        jn.deinit(alloc);
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = handle };
}

const LIPSUM_PARAGRAPH: []const u8 = "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua.";

/// Implements `lipsum(n=5, html=true)` generating placeholder paragraphs.
pub fn fnLipsum(alloc: std.mem.Allocator, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const n = sa.getUsizeArg(0, "n") ?? 5;
    const html = sa.getBoolArg(1, "html") ?? true;

    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (i > 0) {
            out.appendSlice(if (html) "\n" else "\n\n") catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        if (html) {
            out.appendSlice("<p>") catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        out.appendSlice(LIPSUM_PARAGRAPH) catch {
            out.deinit();
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        if (html) {
            out.appendSlice("</p>") catch {
                out.deinit();
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
    }
    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = if (html) Value.fromSafeStrTake(owned) else Value.fromStrTake(owned) };
}

/// Dispatches any built-in MiniJinja global function (except `debug`, handled by `State`).
pub fn callBuiltinFunction(
    alloc: std.mem.Allocator,
    objects: *ObjectStore,
    fn_name: []const u8,
    args: []const Value,
): Result(Value) {
    if (bytesEq(fn_name, "range")) return fnRange(alloc, objects, args);
    if (bytesEq(fn_name, "dict")) return fnDict(alloc, args);
    if (bytesEq(fn_name, "namespace")) return fnNamespace(alloc, objects, args);
    if (bytesEq(fn_name, "cycler")) return fnCycler(alloc, objects, args);
    if (bytesEq(fn_name, "joiner")) return fnJoiner(alloc, objects, args);
    if (bytesEq(fn_name, "lipsum")) return fnLipsum(alloc, args);

    const err = MjError.unknownFunction(alloc, fn_name) catch MjError.new(ErrorKind.UnknownFunction, "unknown function");
    return Result(Value){ .Err = err };
}
