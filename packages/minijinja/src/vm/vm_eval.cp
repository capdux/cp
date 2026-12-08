// Stack-based bytecode virtual machine executing MiniJinja `Instructions`.
// Ported from `minijinja@3.1.0/src/vm/mod.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Span, Result } from "../error.cp";
import { AutoEscape, UndefinedBehavior } from "../utils.cp";
import { Output, CaptureMode } from "../output.cp";
import { Value, ValueKind, ObjectKind, SeqData, MapData } from "../value/value_core.cp";
import {
    opEq,
    opNe,
    opLt,
    opLe,
    opGt,
    opGe,
    opNeg,
    opAdd,
    opSub,
    opMul,
    opDiv,
    opIntDiv,
    opRem,
    opPow,
    opStringConcat,
    opContains,
    opGetItem,
    opGetAttr,
    opSlice,
} from "../value/value_ops.cp";
import { ModuleObject } from "../value/value_object.cp";
import { writeFormattedValue } from "../formatting.cp";
import {
    Instructions,
    Instruction,
    InstructionKind,
    LOOP_FLAG_RECURSIVE,
} from "../compiler/instructions.cp";
import { Frame } from "./vm_context.cp";
import { LoopState } from "./vm_loop.cp";
import { MacroObject } from "./vm_macro.cp";
import { State, TemplateStore } from "./vm_state.cp";
import { callAutoEscape } from "../defaults.cp";

/// Operand stack used by the MiniJinja VM.
pub struct EvalStack {
    values: std.ArrayListUnmanaged(Value) = .empty,

    pub static fn init(): EvalStack {
        return EvalStack{ values: .empty };
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: Value)! {
        _.values.append(alloc, val)?;
    }

    pub fn pop(*_): Value? {
        if (_.values.items.len == 0) return null;
        return _.values.pop();
    }

    pub fn peek(): Value? {
        if (_.values.items.len == 0) return null;
        return _.values.items[_.values.items.len - 1];
    }

    pub fn len(): usize {
        return _.values.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) : (i += 1) {
            _.values.items[i].deinit(alloc);
        }
        _.values.deinit(alloc);
    }
}

/// Evaluates a compiled template `Instructions` into an owned output string.
pub fn evalTemplateToString(
    alloc: std.mem.Allocator,
    state: *State,
    instrs: *const Instructions,
    root_context: Value,
): Result([]u8) {
    let out = Output.init(alloc);
    defer out.deinit();
    out.setAutoEscape(state.autoEscape());

    // Push root frame holding the caller's context
    let root_frame = Frame.init(false);
    root_frame.context_val = root_context.clone(alloc) catch {
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    state.ctx.pushFrame(alloc, root_frame) catch {
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };

    // Register this template's blocks in the block table
    state.blocks.registerTemplateBlocks(alloc, instrs) catch {
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };

    const eval_err = evalInstructions(alloc, state, instrs, 0, *out, false);
    if (e := eval_err) {
        return Result([]u8){ .Err = e };
    }
    const result_str = out.toOwnedSlice() catch {
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = result_str };
}

/// Evaluates a compiled standalone expression `Instructions` and returns its resulting `Value`.
pub fn evalExpressionToValue(
    alloc: std.mem.Allocator,
    state: *State,
    instrs: *const Instructions,
    root_context: Value,
): Result(Value) {
    let out = Output.init(alloc);
    defer out.deinit();

    let root_frame = Frame.init(false);
    root_frame.context_val = root_context.clone(alloc) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    state.ctx.pushFrame(alloc, root_frame) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };

    let stack = EvalStack.init();
    defer stack.deinit(alloc);

    const eval_err = evalLoop(alloc, state, instrs, 0, *out, *stack);
    if (e := eval_err) {
        return Result(Value){ .Err = e };
    }
    if (top := stack.pop()) {
        return Result(Value){ .Ok = top };
    }
    return Result(Value){ .Ok = Value.undefinedVal() };
}

/// Runs `instrs` starting at `start_ip`, writing output to `out`.
pub fn evalInstructions(
    alloc: std.mem.Allocator,
    state: *State,
    instrs: *const Instructions,
    start_ip: u32,
    out: *Output,
    is_macro_call: bool,
): MjError? {
    * = is_macro_call;
    if (err := state.enterRecursion()) return err;
    defer state.leaveRecursion();

    let stack = EvalStack.init();
    defer stack.deinit(alloc);
    return evalLoop(alloc, state, instrs, start_ip, out, *stack);
}

/// Core bytecode fetch-decode-execute loop.
fn evalLoop(
    alloc: std.mem.Allocator,
    state: *State,
    instrs: *const Instructions,
    start_ip: u32,
    out: *Output,
    stack: *EvalStack,
): MjError? {
    let ip: usize = usize(start_ip);
    const code = instrs.code.items;

    while (ip < code.len) {
        const ins = code[ip];
        ip += 1;

        if (fuel_err := state.fuel.trackInstruction(ins.kind)) {
            return annotateError(alloc, fuel_err, instrs, ins.span);
        }

        switch (ins.kind) {
            .Nop => {},
            .Return => break,
            .EmitRaw => {
                out.writeStr(ins.name) catch {
                    return annotateError(alloc, MjError.new(ErrorKind.WriteFailure, "failed to write raw output"), instrs, ins.span);
                };
            },
            .Emit => {
                let val = stack.pop() ?? Value.undefinedVal();
                defer val.deinit(alloc);
                if (werr := writeFormattedValue(alloc, out, val, state.autoEscape(), state.undef_behavior)) {
                    return annotateError(alloc, werr, instrs, ins.span);
                }
            },
            .LoadConst => {
                const idx = usize(ins.arg);
                if (idx >= instrs.consts.items.len) {
                    return annotateError(alloc, MjError.new(ErrorKind.InternalError, "constant index out of bounds"), instrs, ins.span);
                }
                const c = instrs.consts.items[idx].clone(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                stack.push(alloc, c) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Lookup => {
                const res = state.lookup(ins.name);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .StoreLocal => {
                const val = stack.pop() ?? Value.undefinedVal();
                state.ctx.store(alloc, ins.name, val) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .SetAttr => {
                let obj = stack.pop() ?? Value.undefinedVal();
                defer obj.deinit(alloc);
                let val = stack.pop() ?? Value.undefinedVal();
                if (obj.kind_val == ValueKind.Object && obj.obj_kind == ObjectKind.Namespace) {
                    if (err := state.objects.setAttr(alloc, obj.obj_id, ins.name, val)) {
                        return annotateError(alloc, err, instrs, ins.span);
                    }
                } else {
                    val.deinit(alloc);
                    return annotateError(alloc, MjError.invalidOperation("cannot assign attribute on non-namespace object"), instrs, ins.span);
                }
            },
            .GetAttr => {
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = evalGetAttr(alloc, state, target, ins.name);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .GetItem => {
                let key = stack.pop() ?? Value.undefinedVal();
                defer key.deinit(alloc);
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = opGetItem(alloc, target, key, state.undef_behavior);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Slice => {
                let step_v = stack.pop() ?? Value.none();
                defer step_v.deinit(alloc);
                let stop_v = stack.pop() ?? Value.none();
                defer stop_v.deinit(alloc);
                let start_v = stack.pop() ?? Value.none();
                defer start_v.deinit(alloc);
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = opSlice(alloc, target, start_v, stop_v, step_v);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .BuildList => {
                const count = usize(ins.arg);
                const seq = SeqData.create(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let tmp: std.ArrayListUnmanaged(Value) = .empty;
                defer tmp.deinit(alloc);
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    tmp.append(alloc, stack.pop() ?? Value.undefinedVal()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                }
                let j = tmp.items.len;
                while (j > 0) {
                    j -= 1;
                    unsafe {
                        seq.push(alloc, tmp.items[j]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                    }
                }
                stack.push(alloc, Value.fromSeqPtr(seq)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .BuildMap, .BuildKwargs => {
                const count = usize(ins.arg);
                const map = if (ins.kind == InstructionKind.BuildKwargs)
                    MapData.createKwargs(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory")
                else
                    MapData.create(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let keys: std.ArrayListUnmanaged(Value) = .empty;
                defer keys.deinit(alloc);
                let vals: std.ArrayListUnmanaged(Value) = .empty;
                defer vals.deinit(alloc);
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    const v = stack.pop() ?? Value.undefinedVal();
                    const k = stack.pop() ?? Value.undefinedVal();
                    keys.append(alloc, k) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                    vals.append(alloc, v) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                }
                let j = count;
                while (j > 0) {
                    j -= 1;
                    let key_item = keys.items[j];
                    unsafe {
                        map.set(alloc, key_item, vals.items[j]) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                    }
                }
                stack.push(alloc, Value.fromMapPtr(map)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .MergeKwargs => {
                const count = usize(ins.arg);
                const merged = MapData.createKwargs(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let maps: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let m: usize = 0;
                    while (m < maps.items.len) : (m += 1) maps.items[m].deinit(alloc);
                    maps.deinit(alloc);
                }
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    maps.append(alloc, stack.pop() ?? Value.undefinedVal()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                }
                let j = maps.items.len;
                while (j > 0) {
                    j -= 1;
                    if (ents := maps.items[j].asMapEntries()) {
                        let e: usize = 0;
                        while (e < ents.len) : (e += 1) {
                            let ck = ents[e].key.clone(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                            const cv = ents[e].val.clone(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                            unsafe {
                                merged.set(alloc, ck, cv) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                            }
                        }
                    }
                }
                stack.push(alloc, Value.fromMapPtr(merged)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .UnpackList => {
                const expected = usize(ins.arg);
                let seq_v = stack.pop() ?? Value.undefinedVal();
                defer seq_v.deinit(alloc);
                const items_opt = seq_v.asSeqSlice();
                if (items_opt == null) {
                    return annotateError(alloc, MjError.new(ErrorKind.CannotUnpack, "cannot unpack non-sequence value"), instrs, ins.span);
                }
                const items = items_opt.?;
                if (items.len != expected) {
                    return annotateError(alloc, MjError.new(ErrorKind.CannotUnpack, "sequence length mismatch during unpacking"), instrs, ins.span);
                }
                // Push in reverse order so first target pops first element
                let j = items.len;
                while (j > 0) {
                    j -= 1;
                    const c = items[j].clone(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                    stack.push(alloc, c) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                }
            },
            .Add, .Sub, .Mul, .Div, .IntDiv, .Rem, .Pow, .StringConcat, .Eq, .Ne, .Lt, .Lte, .Gt, .Gte, .In => {
                let rhs = stack.pop() ?? Value.undefinedVal();
                defer rhs.deinit(alloc);
                let lhs = stack.pop() ?? Value.undefinedVal();
                defer lhs.deinit(alloc);
                const res = evalBinaryOp(alloc, ins.kind, lhs, rhs);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Neg => {
                let v = stack.pop() ?? Value.undefinedVal();
                defer v.deinit(alloc);
                const res = opNeg(v);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Not => {
                let v = stack.pop() ?? Value.undefinedVal();
                defer v.deinit(alloc);
                if (v.isUndefined() && !state.undef_behavior.allowsTruthiness()) {
                    return annotateError(alloc, MjError.undefinedError("cannot test truthiness of undefined value"), instrs, ins.span);
                }
                stack.push(alloc, Value.fromBool(!v.isTrue())) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .IsUndefined => {
                let v = stack.pop() ?? Value.undefinedVal();
                const is_u = v.isUndefined();
                v.deinit(alloc);
                stack.push(alloc, Value.fromBool(is_u)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Jump => {
                ip = usize(ins.jump_target);
            },
            .JumpIfFalse => {
                let v = stack.pop() ?? Value.undefinedVal();
                defer v.deinit(alloc);
                if (v.isUndefined() && !state.undef_behavior.allowsTruthiness()) {
                    return annotateError(alloc, MjError.undefinedError("cannot test truthiness of undefined value"), instrs, ins.span);
                }
                if (!v.isTrue()) ip = usize(ins.jump_target);
            },
            .JumpIfFalseOrPop => {
                const top = stack.peek() ?? Value.undefinedVal();
                if (top.isUndefined() && !state.undef_behavior.allowsTruthiness()) {
                    return annotateError(alloc, MjError.undefinedError("cannot test truthiness of undefined value"), instrs, ins.span);
                }
                if (!top.isTrue()) {
                    ip = usize(ins.jump_target);
                } else {
                    let popped = stack.pop().?;
                    popped.deinit(alloc);
                }
            },
            .JumpIfTrueOrPop => {
                const top = stack.peek() ?? Value.undefinedVal();
                if (top.isUndefined() && !state.undef_behavior.allowsTruthiness()) {
                    return annotateError(alloc, MjError.undefinedError("cannot test truthiness of undefined value"), instrs, ins.span);
                }
                if (top.isTrue()) {
                    ip = usize(ins.jump_target);
                } else {
                    let popped = stack.pop().?;
                    popped.deinit(alloc);
                }
            },
            .PushWith => {
                state.ctx.pushFrame(alloc, Frame.init(ins.flags != 0)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .PopFrame => {
                if (state.ctx.frames.items.len > 0) {
                    const top_f = state.ctx.frames.items[state.ctx.frames.items.len - 1];
                    if (top_f.loop_idx != null) {
                        state.ctx.last_loop_did_not_iterate = state.loops.pop(alloc);
                    }
                }
                state.ctx.popFrame(alloc);
            },
            .PushLoop => {
                let iterable = stack.pop() ?? Value.undefinedVal();
                defer iterable.deinit(alloc);
                if (iterable.isUndefined() && !state.undef_behavior.allowsIteration()) {
                    return annotateError(alloc, MjError.undefinedError("cannot iterate over undefined value"), instrs, ins.span);
                }
                const depth = state.loops.depth() + 1;
                const is_rec = (ins.flags & LOOP_FLAG_RECURSIVE) != 0;
                let ls = LoopState.init(depth, is_rec);
                if (iterable.kind_val == ValueKind.Object) {
                    const mat = state.objects.toIterableSeq(alloc, iterable.obj_id);
                    if (mat.isErr()) {
                        ls.deinit(alloc);
                        return annotateError(alloc, mat.unwrapErr(), instrs, ins.span);
                    }
                    let mat_v = mat.unwrap();
                    defer mat_v.deinit(alloc);
                    ls.loadIterable(alloc, mat_v) catch {
                        ls.deinit(alloc);
                        return MjError.new(ErrorKind.InternalError, "out of memory");
                    };
                } else {
                    ls.loadIterable(alloc, iterable) catch {
                        ls.deinit(alloc);
                        return MjError.new(ErrorKind.InternalError, "out of memory");
                    };
                }
                const lidx = state.loops.push(alloc, ls) catch {
                    ls.deinit(alloc);
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                let frame = Frame.init(false);
                frame.loop_idx = lidx;
                state.ctx.pushFrame(alloc, frame) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .Iterate => {
                if (state.loops.loops.items.len == 0) {
                    ip = usize(ins.jump_target);
                    continue;
                }
                const top_idx = state.loops.loops.items.len - 1;
                const next_opt = state.loops.loops.items[top_idx].advance(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                if (item := next_opt) {
                    stack.push(alloc, item) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                } else {
                    ip = usize(ins.jump_target);
                }
            },
            .PushDidNotIterate => {
                stack.push(alloc, Value.fromBool(state.ctx.last_loop_did_not_iterate)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .ApplyFilter => {
                const argc = usize(ins.arg);
                let args: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < args.items.len) : (k += 1) args.items[k].deinit(alloc);
                    args.deinit(alloc);
                }
                popArgsReversed(alloc, stack, argc, *args) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = state.applyFilter(ins.name, target, args.items);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .PerformTest => {
                const argc = usize(ins.arg);
                let args: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < args.items.len) : (k += 1) args.items[k].deinit(alloc);
                    args.deinit(alloc);
                }
                popArgsReversed(alloc, stack, argc, *args) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = state.performTest(ins.name, target, args.items);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, Value.fromBool(res.unwrap())) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .BeginCapture => {
                const mode = if (ins.flags == 1) CaptureMode.Discard else CaptureMode.Capture;
                out.beginCapture(mode) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .EndCapture => {
                const captured = out.endCapture() catch return MjError.new(ErrorKind.InternalError, "out of memory");
                const v = if (!state.autoEscape().isNone()) Value.fromSafeStrTake(captured) else Value.fromStrTake(captured);
                stack.push(alloc, v) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .PushAutoEscape => {
                let v = stack.pop() ?? Value.none();
                defer v.deinit(alloc);
                let mode = AutoEscape.none();
                if (b := v.asBool()) {
                    mode = if (b) AutoEscape.html() else AutoEscape.none();
                } else if (s := v.asStr()) {
                    mode = AutoEscape.fromName(s);
                }
                state.pushAutoEscape(mode) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                out.setAutoEscape(state.autoEscape());
            },
            .PopAutoEscape => {
                state.popAutoEscape();
                out.setAutoEscape(state.autoEscape());
            },
            .CallBlock => {
                // Only render top-level blocks directly if this template did NOT extend a parent
                if (!instrs.has_extends) {
                    if (err := evalBlockByName(alloc, state, ins.name, out)) {
                        return annotateError(alloc, err, instrs, ins.span);
                    }
                }
            },
            .LoadBlocks => {
                let parent_name_v = stack.pop() ?? Value.undefinedVal();
                defer parent_name_v.deinit(alloc);
                const parent_name = parent_name_v.asStr() ?? return annotateError(alloc, MjError.invalidOperation("extends target must be a string"), instrs, ins.span);
                if (err := evalExtends(alloc, state, parent_name, out)) {
                    return annotateError(alloc, err, instrs, ins.span);
                }
                // After rendering the parent chain, stop executing the child's top-level body
                break;
            },
            .Include => {
                let tpl_name_v = stack.pop() ?? Value.undefinedVal();
                defer tpl_name_v.deinit(alloc);
                const ignore_missing = (ins.flags & 0x01) != 0;
                const with_context = (ins.flags & 0x02) != 0;
                if (err := evalInclude(alloc, state, tpl_name_v, ignore_missing, with_context, out)) {
                    return annotateError(alloc, err, instrs, ins.span);
                }
            },
            .ExportLocals => {
                const mod_map = state.ctx.exportCurrentLocals(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let mod_obj = ModuleObject.initOwned(alloc, ins.name) catch {
                    let m = mod_map;
                    m.deinit(alloc);
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                if (ents := mod_map.asMapEntries()) {
                    let e: usize = 0;
                    while (e < ents.len) : (e += 1) {
                        if (ks := ents[e].key.asStr()) {
                            const cv = ents[e].val.clone(alloc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                            mod_obj.setExport(alloc, ks, cv) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                        }
                    }
                }
                let m = mod_map;
                m.deinit(alloc);
                const handle = state.objects.addModule(alloc, mod_obj) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                stack.push(alloc, handle) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .BuildMacro => {
                const def_idx = usize(ins.arg);
                const def = instrs.macro_defs.items[def_idx];
                const def_count = usize(def.defaults_count);
                let defaults: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < defaults.items.len) : (k += 1) defaults.items[k].deinit(alloc);
                    defaults.deinit(alloc);
                }
                popArgsReversed(alloc, stack, def_count, *defaults) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                const params = instrs.macro_params.items[usize(def.params_start) .. usize(def.params_start + def.params_len)];
                const mobj = MacroObject.init(alloc, def.name, instrs, def.body_ip, params, defaults.items) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                const handle = state.macros.add(alloc, mobj) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                stack.push(alloc, handle) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .CallFunction => {
                const argc = usize(ins.arg);
                let args: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < args.items.len) : (k += 1) args.items[k].deinit(alloc);
                    args.deinit(alloc);
                }
                popArgsReversed(alloc, stack, argc, *args) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                const res = evalCallFunction(alloc, state, ins.name, args.items);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .CallMethod => {
                const argc = usize(ins.arg);
                let args: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < args.items.len) : (k += 1) args.items[k].deinit(alloc);
                    args.deinit(alloc);
                }
                popArgsReversed(alloc, stack, argc, *args) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let target = stack.pop() ?? Value.undefinedVal();
                defer target.deinit(alloc);
                const res = evalCallMethod(alloc, state, target, ins.name, args.items);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .CallObject => {
                const argc = usize(ins.arg);
                let args: std.ArrayListUnmanaged(Value) = .empty;
                defer {
                    let k: usize = 0;
                    while (k < args.items.len) : (k += 1) args.items[k].deinit(alloc);
                    args.deinit(alloc);
                }
                popArgsReversed(alloc, stack, argc, *args) catch return MjError.new(ErrorKind.InternalError, "out of memory");
                let callee = stack.pop() ?? Value.undefinedVal();
                defer callee.deinit(alloc);
                const res = evalCallObject(alloc, state, callee, args.items);
                if (res.isErr()) return annotateError(alloc, res.unwrapErr(), instrs, ins.span);
                stack.push(alloc, res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
            },
            .DiscardTop => {
                if (top := stack.pop()) {
                    let t = top;
                    t.deinit(alloc);
                }
            },
        }
    }
    return null;
}

fn popArgsReversed(
    alloc: std.mem.Allocator,
    stack: *EvalStack,
    count: usize,
    out_args: *std.ArrayListUnmanaged(Value),
)! {
    if (count == 0) return;
    let tmp: std.ArrayListUnmanaged(Value) = .empty;
    defer tmp.deinit(alloc);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        tmp.append(alloc, stack.pop() ?? Value.undefinedVal())?;
    }
    let j = tmp.items.len;
    while (j > 0) {
        j -= 1;
        out_args.append(alloc, tmp.items[j])?;
    }
}

fn evalBinaryOp(alloc: std.mem.Allocator, kind: InstructionKind, lhs: Value, rhs: Value): Result(Value) {
    switch (kind) {
        .Add => return opAdd(alloc, lhs, rhs),
        .Sub => return opSub(lhs, rhs),
        .Mul => return opMul(alloc, lhs, rhs),
        .Div => return opDiv(lhs, rhs),
        .IntDiv => return opIntDiv(lhs, rhs),
        .Rem => return opRem(lhs, rhs),
        .Pow => return opPow(lhs, rhs),
        .StringConcat => return opStringConcat(alloc, lhs, rhs),
        .Eq => return Result(Value){ .Ok = Value.fromBool(opEq(lhs, rhs)) },
        .Ne => return Result(Value){ .Ok = Value.fromBool(opNe(lhs, rhs)) },
        .Lt => {
            const r = opLt(lhs, rhs);
            if (r.isErr()) return Result(Value){ .Err = r.unwrapErr() };
            return Result(Value){ .Ok = Value.fromBool(r.unwrap()) };
        },
        .Lte => {
            const r = opLe(lhs, rhs);
            if (r.isErr()) return Result(Value){ .Err = r.unwrapErr() };
            return Result(Value){ .Ok = Value.fromBool(r.unwrap()) };
        },
        .Gt => {
            const r = opGt(lhs, rhs);
            if (r.isErr()) return Result(Value){ .Err = r.unwrapErr() };
            return Result(Value){ .Ok = Value.fromBool(r.unwrap()) };
        },
        .Gte => {
            const r = opGe(lhs, rhs);
            if (r.isErr()) return Result(Value){ .Err = r.unwrapErr() };
            return Result(Value){ .Ok = Value.fromBool(r.unwrap()) };
        },
        .In => {
            const r = opContains(rhs, lhs);
            if (r.isErr()) return Result(Value){ .Err = r.unwrapErr() };
            return Result(Value){ .Ok = Value.fromBool(r.unwrap()) };
        },
        else => return Result(Value){ .Err = MjError.invalidOperation("unsupported binary operator") },
    }
}

fn evalGetAttr(alloc: std.mem.Allocator, state: *State, target: Value, attr: []const u8): Result(Value) {
    if (target.kind_val == ValueKind.Object) {
        if (target.obj_kind == ObjectKind.Loop) {
            if (target.obj_id < state.loops.loops.items.len) {
                return state.loops.loops.items[target.obj_id].getAttr(alloc, attr);
            }
            return Result(Value){ .Ok = Value.undefinedVal() };
        }
        return state.objects.getAttr(alloc, target.obj_id, attr);
    }
    return opGetAttr(alloc, target, attr, state.undef_behavior);
}

fn evalCallFunction(alloc: std.mem.Allocator, state: *State, fn_name: []const u8, args: []const Value): Result(Value) {
    // Special `super()` inside a block
    if (bytesEq(fn_name, "super")) {
        return evalSuperCall(alloc, state);
    }
    // Check lexical scope first (for macros, `caller`, `joiner` stored in locals)
    const local_opt = state.ctx.load(alloc, fn_name) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    if (local_v := local_opt) {
        let lv = local_v;
        defer lv.deinit(alloc);
        return evalCallObject(alloc, state, lv, args);
    }
    return state.callGlobalFunction(fn_name, args);
}

fn evalCallObject(alloc: std.mem.Allocator, state: *State, callee: Value, args: []const Value): Result(Value) {
    if (callee.kind_val == ValueKind.Object) {
        if (callee.obj_kind == ObjectKind.Macro) {
            return evalMacroCall(alloc, state, callee.obj_id, args);
        }
        if (callee.obj_kind == ObjectKind.Joiner) {
            return state.objects.callObject(alloc, callee.obj_id);
        }
    }
    return Result(Value){ .Err = MjError.invalidOperation("value is not callable") };
}

fn evalCallMethod(
    alloc: std.mem.Allocator,
    state: *State,
    target: Value,
    method: []const u8,
    args: []const Value,
): Result(Value) {
    if (target.kind_val == ValueKind.Object) {
        if (target.obj_kind == ObjectKind.Loop) {
            if (target.obj_id < state.loops.loops.items.len) {
                return state.loops.loops.items[target.obj_id].callMethod(alloc, method, args);
            }
            return Result(Value){ .Err = MjError.invalidOperation("invalid loop reference") };
        }
        if (target.obj_kind == ObjectKind.Module) {
            const attr_res = state.objects.getAttr(alloc, target.obj_id, method);
            if (attr_res.isErr()) return attr_res;
            let member = attr_res.unwrap();
            defer member.deinit(alloc);
            return evalCallObject(alloc, state, member, args);
        }
        return state.objects.callMethod(alloc, target.obj_id, method);
    }
    // Map methods (`keys`, `values`, `items`, `get`)
    if (target.kind_val == ValueKind.Map) {
        if (bytesEq(method, "get")) {
            if (args.len == 0) return Result(Value){ .Err = MjError.missingArgument("dict.get() requires a key") };
            if (target.map_ptr != null) {
                unsafe {
                    if (v := target.map_ptr.?.get(args[0])) {
                        const c = v.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        return Result(Value){ .Ok = c };
                    }
                }
            }
            if (args.len >= 2) {
                const c = args[1].clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                return Result(Value){ .Ok = c };
            }
            return Result(Value){ .Ok = Value.none() };
        }
        if (bytesEq(method, "keys")) {
            return state.applyFilter("list", target, &.{});
        }
        if (bytesEq(method, "items")) {
            return state.applyFilter("items", target, &.{});
        }
        if (bytesEq(method, "values")) {
            const seq = SeqData.create(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            if (ents := target.asMapEntries()) {
                let i: usize = 0;
                while (i < ents.len) : (i += 1) {
                    const c = ents[i].val.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    unsafe {
                        seq.push(alloc, c) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    }
                }
            }
            return Result(Value){ .Ok = Value.fromSeqPtr(seq) };
        }
    }
    const err = MjError.unknownMethod(alloc, target.kindName(), method) catch MjError.new(ErrorKind.UnknownMethod, "unknown method");
    return Result(Value){ .Err = err };
}

fn evalMacroCall(alloc: std.mem.Allocator, state: *State, macro_id: usize, args: []const Value): Result(Value) {
    const mobj_opt = state.macros.get(macro_id);
    if (mobj_opt == null) {
        return Result(Value){ .Err = MjError.invalidOperation("invalid macro reference") };
    }
    const mobj = mobj_opt.?;
    const frame_res = mobj.bindArgs(alloc, args);
    if (frame_res.isErr()) return Result(Value){ .Err = frame_res.unwrapErr() };

    state.ctx.pushFrame(alloc, frame_res.unwrap()) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    defer state.ctx.popFrame(alloc);

    let cap_out = Output.init(alloc);
    defer cap_out.deinit();
    cap_out.setAutoEscape(state.autoEscape());

    if (err := evalInstructions(alloc, state, mobj.instrs, mobj.body_ip, *cap_out, true)) {
        return Result(Value){ .Err = err };
    }
    const rendered = cap_out.toOwnedSlice() catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const v = if (!state.autoEscape().isNone()) Value.fromSafeStrTake(rendered) else Value.fromStrTake(rendered);
    return Result(Value){ .Ok = v };
}

fn evalBlockByName(alloc: std.mem.Allocator, state: *State, blk_name: []const u8, out: *Output): MjError? {
    const chain_idx_opt = state.blocks.findChain(blk_name);
    if (chain_idx_opt == null) return null;
    const cidx = chain_idx_opt.?;
    const depth = state.blocks.chains.items[cidx].active_depth;
    if (depth >= state.blocks.chains.items[cidx].layers.items.len) return null;

    const blk_instrs = state.blocks.chains.items[cidx].layers.items[depth];
    const prev_block = state.current_block;
    state.current_block = blk_name;
    defer state.current_block = prev_block;

    return evalInstructions(alloc, state, blk_instrs, 0, out, false);
}

fn evalSuperCall(alloc: std.mem.Allocator, state: *State): Result(Value) {
    const blk_name = state.current_block ?? return Result(Value){ .Err = MjError.invalidOperation("super() called outside of a block") };
    const cidx = state.blocks.findChain(blk_name) ?? return Result(Value){ .Err = MjError.invalidOperation("super() block not found") };
    const cur_depth = state.blocks.chains.items[cidx].active_depth;
    if (cur_depth + 1 >= state.blocks.chains.items[cidx].layers.items.len) {
        return Result(Value){ .Err = MjError.invalidOperation("super() called in root block with no parent") };
    }

    state.blocks.chains.items[cidx].active_depth = cur_depth + 1;
    defer state.blocks.chains.items[cidx].active_depth = cur_depth;

    const parent_instrs = state.blocks.chains.items[cidx].layers.items[cur_depth + 1];
    let cap_out = Output.init(alloc);
    defer cap_out.deinit();
    cap_out.setAutoEscape(state.autoEscape());

    if (err := evalInstructions(alloc, state, parent_instrs, 0, *cap_out, false)) {
        return Result(Value){ .Err = err };
    }
    const rendered = cap_out.toOwnedSlice() catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    const v = if (!state.autoEscape().isNone()) Value.fromSafeStrTake(rendered) else Value.fromStrTake(rendered);
    return Result(Value){ .Ok = v };
}

fn evalExtends(alloc: std.mem.Allocator, state: *State, parent_name: []const u8, out: *Output): MjError? {
    const store = state.templates ?? return MjError.templateNotFound(alloc, parent_name) catch MjError.new(ErrorKind.TemplateNotFound, "template not found");
    const parent_instrs = TemplateStore.getInstructionsPtr(store, parent_name) ?? {
        return MjError.templateNotFound(alloc, parent_name) catch MjError.new(ErrorKind.TemplateNotFound, "template not found");
    };
    state.blocks.registerTemplateBlocks(alloc, parent_instrs) catch return MjError.new(ErrorKind.InternalError, "out of memory");
    return evalInstructions(alloc, state, parent_instrs, 0, out, false);
}

fn evalInclude(
    alloc: std.mem.Allocator,
    state: *State,
    target_val: Value,
    ignore_missing: bool,
    with_context: bool,
    out: *Output,
): MjError? {
    const store = state.templates ?? {
        if (ignore_missing) return null;
        return MjError.new(ErrorKind.TemplateNotFound, "no template store configured");
    };

    let found_instrs: (*const Instructions)? = null;
    let found_name: []const u8 = "";

    if (s := target_val.asStr()) {
        found_name = s;
        found_instrs = TemplateStore.getInstructionsPtr(store, s);
    } else if (seq := target_val.asSeqSlice()) {
        let i: usize = 0;
        while (i < seq.len) : (i += 1) {
            if (cand := seq[i].asStr()) {
                if (pi := TemplateStore.getInstructionsPtr(store, cand)) {
                    found_name = cand;
                    found_instrs = pi;
                    break;
                }
            }
        }
    }

    if (found_instrs == null) {
        if (ignore_missing) return null;
        return MjError.templateNotFound(alloc, found_name) catch MjError.new(ErrorKind.TemplateNotFound, "included template not found");
    }

    const inc_instrs = found_instrs.?;
    const prev_name = state.template_name;
    state.template_name = found_name;
    defer state.template_name = prev_name;

    const inc_esc = callAutoEscape(state.auto_escape_cb, found_name);
    state.pushAutoEscape(inc_esc) catch return MjError.new(ErrorKind.InternalError, "out of memory");
    defer {
        state.popAutoEscape();
        out.setAutoEscape(state.autoEscape());
    }
    out.setAutoEscape(inc_esc);

    if (!with_context) {
        state.ctx.pushFrame(alloc, Frame.init(true)) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        defer state.ctx.popFrame(alloc);
        return evalInstructions(alloc, state, inc_instrs, 0, out, false);
    }
    return evalInstructions(alloc, state, inc_instrs, 0, out, false);
}

fn annotateError(alloc: std.mem.Allocator, err: MjError, instrs: *const Instructions, sp: Span): MjError {
    let out = MjError{
        kind_val: err.kind_val,
        detail_val: err.detail_val,
        detail_owned: err.detail_owned,
        name_val: err.name_val,
        name_owned: err.name_owned,
        lineno: err.lineno,
        span_val: err.span_val,
        debug_info_val: err.debug_info_val,
        undefined_origin: err.undefined_origin,
        source_err: err.source_err,
    };
    if (out.name_val == null && instrs.name.len > 0) {
        out.setFilenameAndSpanOwned(alloc, instrs.name, sp) catch {};
    } else if (out.span_val == null && !sp.isZero()) {
        out.span_val = sp;
        out.lineno = usize(sp.start_line);
    }
    return out;
}
