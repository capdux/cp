// Runtime macro representation and parameter binding for MiniJinja `{% macro %}` / `{% call %}`.
// Ported from `minijinja@3.1.0/src/vm/macro_object.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ObjectKind, SeqData, MapData } from "../value/value_core.cp";
import { SplitArgs } from "../value/value_argtypes.cp";
import { Instructions } from "../compiler/instructions.cp";
import { Frame } from "./vm_context.cp";

/// Runtime macro object created by `InstructionKind.BuildMacro`.
/// Captures the macro's name, parameter names, evaluated default values, body instruction
/// pointer, and the `Instructions` pointer in which the macro was defined.
pub struct MacroObject {
    name: []const u8 = "",
    name_owned: bool = false,
    /// Pointer to the `Instructions` containing this macro's bytecode.
    instrs: *const Instructions,
    /// Starting instruction pointer of the macro body.
    body_ip: u32 = 0,
    /// Parameter names in declaration order.
    param_names: ManagedVec<[]u8>,
    /// Evaluated default values (right-aligned to the last `defaults.len` parameters).
    defaults: ManagedVec<Value>,
    /// Optional captured `caller` macro object ID (when invoked from `{% call %}`).
    caller_macro_id: usize? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        macro_name: []const u8,
        instrs: *const Instructions,
        body_ip: u32,
        params: []const []const u8,
        default_vals: []const Value,
    ): MacroObject! {
        let obj = MacroObject{
            name: unsafe { alloc.dupe(u8, macro_name) }?,
            name_owned: true,
            instrs: instrs,
            body_ip: body_ip,
            param_names: ManagedVec<[]u8>.init(alloc),
            defaults: ManagedVec<Value>.init(alloc),
            caller_macro_id: null,
        };
        errdefer obj.deinit(alloc);

        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            obj.param_names.push(unsafe { alloc.dupe(u8, params[i]) }?)?;
        }
        let d: usize = 0;
        while (d < default_vals.len) : (d += 1) {
            obj.defaults.push(default_vals[d].clone(alloc)?)?;
        }
        return obj;
    }

    /// Binds call arguments (positional + keyword + defaults + `varargs` + `kwargs`)
    /// into a fresh `Frame` ready for macro body execution.
    pub fn bindArgs(alloc: std.mem.Allocator, raw_args: []const Value): Result(Frame) {
        let sa = SplitArgs.fromSlice(raw_args);
        defer sa.deinit(alloc);

        let frame = Frame.init(false);
        const param_count = _.param_names.items.len;
        const first_default_idx = if (param_count >= _.defaults.items.len) param_count - _.defaults.items.len else 0;

        let p: usize = 0;
        while (p < param_count) : (p += 1) {
            const pname = _.param_names.items[p];
            let bound_val: Value? = null;
            if (p < sa.positional.len) {
                bound_val = sa.positional[p].clone(alloc) catch {
                    frame.deinit(alloc);
                    return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (kw := sa.kwargs.get(pname)) {
                bound_val = kw.clone(alloc) catch {
                    frame.deinit(alloc);
                    return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (p >= first_default_idx) {
                const def_idx = p - first_default_idx;
                bound_val = _.defaults.items[def_idx].clone(alloc) catch {
                    frame.deinit(alloc);
                    return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else {
                bound_val = Value.undefinedVal();
            }
            frame.setLocal(alloc, pname, bound_val.?) catch {
                frame.deinit(alloc);
                return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }

        // Collect extra positional arguments into `varargs`
        const varargs_seq = SeqData.create(alloc) catch {
            frame.deinit(alloc);
            return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let extra_i = param_count;
        while (extra_i < sa.positional.len) : (extra_i += 1) {
            const c = sa.positional[extra_i].clone(alloc) catch {
                unsafe {
                    varargs_seq.deinit(alloc);
                    unsafe { alloc.destroy(varargs_seq); }
                }
                frame.deinit(alloc);
                return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            unsafe {
                varargs_seq.push(alloc, c) catch {
                    varargs_seq.deinit(alloc);
                    unsafe { alloc.destroy(varargs_seq); }
                    frame.deinit(alloc);
                    return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
        }
        frame.setLocal(alloc, "varargs", Value.fromSeqPtr(varargs_seq)) catch {
            frame.deinit(alloc);
            return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };

        // Collect remaining unused keyword arguments into `kwargs`
        const kwargs_map = MapData.create(alloc) catch {
            frame.deinit(alloc);
            return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let k_i: usize = 0;
        while (k_i < sa.kwargs.entries.len) : (k_i += 1) {
            const ent = sa.kwargs.entries[k_i];
            if (ks := ent.key.asStr()) {
                let is_param = false;
                let pi: usize = 0;
                while (pi < param_count) : (pi += 1) {
                    if (bytesEq(_.param_names.items[pi], ks)) {
                        is_param = true;
                        break;
                    }
                }
                if (!is_param) {
                    const cv = ent.val.clone(alloc) catch {
                        unsafe {
                            kwargs_map.deinit(alloc);
                            unsafe { alloc.destroy(kwargs_map); }
                        }
                        frame.deinit(alloc);
                        return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    unsafe {
                        kwargs_map.setStr(alloc, ks, cv) catch {
                            kwargs_map.deinit(alloc);
                            unsafe { alloc.destroy(kwargs_map); }
                            frame.deinit(alloc);
                            return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                    }
                }
            }
        }
        frame.setLocal(alloc, "kwargs", Value.fromMapPtr(kwargs_map)) catch {
            frame.deinit(alloc);
            return Result(Frame){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };

        return Result(Frame){ .Ok = frame };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name_owned && _.name.len > 0) unsafe { alloc.free(_.name); }
        let i: usize = 0;
        while (i < _.param_names.items.len) : (i += 1) {
            unsafe { alloc.free(_.param_names.items[i]); }
        }
        _.param_names.deinit();
        let d: usize = 0;
        while (d < _.defaults.items.len) : (d += 1) {
            _.defaults.items[d].deinit(alloc);
        }
        _.defaults.deinit();
    }
}

/// Arena storing all `MacroObject`s created during a render session.
pub struct MacroStore {
    macros: ManagedVec<MacroObject>,

    pub static fn init(): MacroStore {
        return MacroStore{ macros: ManagedVec<MacroObject>.init(std.heap.page_allocator) };
    }

    pub fn add(*_, alloc: std.mem.Allocator, obj: MacroObject): Value! {
        if (_.macros.len == 0 && _.macros.buf.len == 0) _.macros.alloc = alloc;
        const id = _.macros.items.len;
        _.macros.push(obj)?;
        return Value.fromObject(ObjectKind.Macro, id);
    }

    pub fn get(id: usize): MacroObject? {
        if (id >= _.macros.items.len) return null;
        return _.macros.items[id];
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.macros.items.len) : (i += 1) {
            _.macros.items[i].deinit(alloc);
        }
        _.macros.deinit();
    }
}
