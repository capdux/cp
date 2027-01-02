// Bytecode instruction set, compiled template container, and disassembler for MiniJinja.
// Ported from `minijinja@3.1.0/src/compiler/instructions.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { bytesEq } from "cap:bin";
import { Span } from "../error.cp";
import { Value } from "../value/value_core.cp";

/// Sentinel jump target patched during code generation.
pub const UNPATCHED_JUMP: u32 = 0xFFFFFFFF;

/// Loop behavior flags encoded in `InstructionKind.PushLoop`.
pub const LOOP_FLAG_RECURSIVE: u8 = 0x01;
pub const LOOP_FLAG_WITH_LOOP_VAR: u8 = 0x02;

/// All VM bytecode instructions for the MiniJinja stack-based virtual machine.
/// Mirrors `minijinja::compiler::instructions::Instruction`.
pub enum InstructionKind {
    /// Emits raw template text directly to output without escaping.
    EmitRaw,
    /// Pops top of stack and emits it formatted + auto-escaped to output.
    Emit,
    /// Stores top of stack into local variable `name` in the current frame.
    StoreLocal,
    /// Stores top of stack into attribute `name` of the namespace object below it.
    SetAttr,
    /// Looks up variable `name` in lexical frames / globals and pushes it.
    Lookup,
    /// Pops target, looks up attribute `name`, pushes result.
    GetAttr,
    /// Pops key, pops target, looks up `target[key]`, pushes result.
    GetItem,
    /// Pops step, stop, start, target; pushes `target[start:stop:step]`.
    Slice,
    /// Pushes constant `Value` at `const_idx` (cloned).
    LoadConst,
    /// Pops `2 * arg_count` values (`k0, v0, k1, v1, ...`) and pushes a `Map`.
    BuildMap,
    /// Pops `2 * arg_count` values (`k0, v0, ...`) and pushes a `Kwargs` map.
    BuildKwargs,
    /// Pops `arg_count` kwargs maps and merges them into a single `Kwargs` map.
    MergeKwargs,
    /// Pops `arg_count` values and pushes a `Seq`.
    BuildList,
    /// Pops a sequence and pushes its `arg_count` elements in reverse order for assignment.
    UnpackList,
    /// Binary arithmetic and comparison operators.
    Add,
    Sub,
    Mul,
    Div,
    IntDiv,
    Rem,
    Pow,
    Eq,
    Ne,
    Gt,
    Gte,
    Lt,
    Lte,
    In,
    StringConcat,
    /// Unary operators.
    Neg,
    Not,
    /// Pops `arg_count` args + callee object, calls it, pushes result.
    CallObject,
    /// Pops `arg_count` args + target object, calls method `name`, pushes result.
    CallMethod,
    /// Pops `arg_count` args, calls registered function `name`, pushes result.
    CallFunction,
    /// Calls template block `name` in the current inheritance chain.
    CallBlock,
    /// Pushes a new lexical scope frame (`with` / `for` / `macro`).
    PushWith,
    /// Pops the top lexical scope frame.
    PopFrame,
    /// Checks if top of stack is `Undefined` (replaces with bool).
    IsUndefined,
    /// Pops iterable and pushes a new loop frame (`flags` in `arg_flags`).
    PushLoop,
    /// Advances top loop frame; jumps to `jump_target` if exhausted, else pushes next item.
    Iterate,
    /// Pushes `true` if the most recently popped loop executed 0 iterations (for `for ... else`).
    PushDidNotIterate,
    /// Unconditional jump to `jump_target`.
    Jump,
    /// Pops top of stack; jumps to `jump_target` if falsy.
    JumpIfFalse,
    /// Peeks top of stack; jumps to `jump_target` if falsy, otherwise pops it (short-circuit `and`).
    JumpIfFalseOrPop,
    /// Peeks top of stack; jumps to `jump_target` if truthy, otherwise pops it (short-circuit `or`).
    JumpIfTrueOrPop,
    /// Pops `arg_count` extra args + target value, applies filter `name`, pushes result.
    ApplyFilter,
    /// Pops `arg_count` extra args + target value, runs test `name`, pushes bool.
    PerformTest,
    /// Begins capturing output into a buffer (`arg_flags`: 0 = Capture, 1 = Discard).
    BeginCapture,
    /// Ends output capture and pushes captured string onto the stack.
    EndCapture,
    /// Pops auto-escape value (bool or string) and pushes it onto auto-escape stack.
    PushAutoEscape,
    /// Pops the top auto-escape mode.
    PopAutoEscape,
    /// Pops parent template name and loads its blocks (`{% extends %}`).
    LoadBlocks,
    /// Pops template name and renders it inline (`{% include %}`; `arg_flags`: bit0=ignore_missing, bit1=with_context).
    Include,
    /// Exports locals of the current frame as a `ModuleObject` (`{% import %}`).
    ExportLocals,
    /// Builds a `MacroObject` from `name`, parameter list, defaults on stack, and `jump_target` body IP.
    BuildMacro,
    /// Pops `arg_count` values and discards them (`{% do %}`).
    DiscardTop,
    /// Returns from macro or template execution.
    Return,
    /// No-op instruction.
    Nop,

    pub fn mnemonic(): []const u8 {
        switch (_) {
            .EmitRaw => return "EMIT_RAW",
            .Emit => return "EMIT",
            .StoreLocal => return "STORE_LOCAL",
            .SetAttr => return "SET_ATTR",
            .Lookup => return "LOOKUP",
            .GetAttr => return "GET_ATTR",
            .GetItem => return "GET_ITEM",
            .Slice => return "SLICE",
            .LoadConst => return "LOAD_CONST",
            .BuildMap => return "BUILD_MAP",
            .BuildKwargs => return "BUILD_KWARGS",
            .MergeKwargs => return "MERGE_KWARGS",
            .BuildList => return "BUILD_LIST",
            .UnpackList => return "UNPACK_LIST",
            .Add => return "ADD",
            .Sub => return "SUB",
            .Mul => return "MUL",
            .Div => return "DIV",
            .IntDiv => return "INT_DIV",
            .Rem => return "REM",
            .Pow => return "POW",
            .Eq => return "EQ",
            .Ne => return "NE",
            .Gt => return "GT",
            .Gte => return "GTE",
            .Lt => return "LT",
            .Lte => return "LTE",
            .In => return "IN",
            .StringConcat => return "STRING_CONCAT",
            .Neg => return "NEG",
            .Not => return "NOT",
            .CallObject => return "CALL_OBJECT",
            .CallMethod => return "CALL_METHOD",
            .CallFunction => return "CALL_FUNCTION",
            .CallBlock => return "CALL_BLOCK",
            .PushWith => return "PUSH_WITH",
            .PopFrame => return "POP_FRAME",
            .IsUndefined => return "IS_UNDEFINED",
            .PushLoop => return "PUSH_LOOP",
            .Iterate => return "ITERATE",
            .PushDidNotIterate => return "PUSH_DID_NOT_ITERATE",
            .Jump => return "JUMP",
            .JumpIfFalse => return "JUMP_IF_FALSE",
            .JumpIfFalseOrPop => return "JUMP_IF_FALSE_OR_POP",
            .JumpIfTrueOrPop => return "JUMP_IF_TRUE_OR_POP",
            .ApplyFilter => return "APPLY_FILTER",
            .PerformTest => return "PERFORM_TEST",
            .BeginCapture => return "BEGIN_CAPTURE",
            .EndCapture => return "END_CAPTURE",
            .PushAutoEscape => return "PUSH_AUTO_ESCAPE",
            .PopAutoEscape => return "POP_AUTO_ESCAPE",
            .LoadBlocks => return "LOAD_BLOCKS",
            .Include => return "INCLUDE",
            .ExportLocals => return "EXPORT_LOCALS",
            .BuildMacro => return "BUILD_MACRO",
            .DiscardTop => return "DISCARD_TOP",
            .Return => return "RETURN",
            .Nop => return "NOP",
        }
    }
}

/// A single bytecode instruction with inline operands and source span.
pub struct Instruction {
    kind: InstructionKind = InstructionKind.Nop,
    /// String operand (raw text, identifier, filter/test/func/block/attr name).
    name: []const u8 = "",
    /// Constant pool index (for `LoadConst`), argument count, or unpack count.
    arg: u32 = 0,
    /// Jump target instruction index (for `Jump*`, `Iterate`, `BuildMacro`).
    jump_target: u32 = 0,
    /// Bit flags (loop flags, capture mode, include flags, macro default count).
    flags: u8 = 0,
    /// Source span for error diagnostics.
    span: Span = Span.zero(),
}

/// Metadata for a compiled macro stored inside `Instructions`.
pub struct MacroDef {
    name: []const u8 = "",
    /// Instruction index where the macro body begins.
    body_ip: u32 = 0,
    /// Parameter names range in `Instructions.macro_params`.
    params_start: u32 = 0,
    params_len: u32 = 0,
    /// Number of trailing parameters that have default values pushed onto the stack.
    defaults_count: u32 = 0,
    /// True if the macro body references `caller()`.
    has_caller: bool = false,
}

/// A named block's compiled instruction sequence (for `{% block name %}`).
pub struct BlockEntry {
    name: []const u8 = "",
    instructions: Instructions = Instructions.init(),
}

/// Compiled bytecode container for a template, block, or expression.
/// Owns all instruction arrays, constant pool values, strings, and nested block tables.
/// Mirrors `minijinja::compiler::instructions::Instructions`.
pub struct Instructions {
    name: []const u8 = "",
    source: []const u8 = "",
    code: ManagedVec<Instruction>,
    consts: ManagedVec<Value>,
    macro_defs: ManagedVec<MacroDef>,
    macro_params: ManagedVec<[]const u8>,
    blocks: ManagedVec<BlockEntry>,
    owned_strings: ManagedVec<[]u8>,
    has_extends: bool = false,

    pub static fn init(): Instructions {
        return Instructions.initAlloc(std.heap.page_allocator);
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): Instructions {
        return Instructions{
            code: ManagedVec<Instruction>.init(alloc),
            consts: ManagedVec<Value>.init(alloc),
            macro_defs: ManagedVec<MacroDef>.init(alloc),
            macro_params: ManagedVec<[]const u8>.init(alloc),
            blocks: ManagedVec<BlockEntry>.init(alloc),
            owned_strings: ManagedVec<[]u8>.init(alloc),
        };
    }

    /// Interns a string copy into this `Instructions` pool.
    pub fn internStr(*_, alloc: std.mem.Allocator, s: []const u8): ([]const u8)! {
        const copy = unsafe { alloc.dupe(u8, s) }?;
        if (_.owned_strings.buf.len == 0) _.owned_strings.alloc = alloc;
        _.owned_strings.push(copy) catch e => {
            unsafe { alloc.free(copy); }
            return e;
        };
        return copy;
    }

    /// Appends an instruction and returns its instruction pointer (IP).
    pub fn add(*_, alloc: std.mem.Allocator, instr: Instruction): u32! {
        const ip: u32 = u32(_.code.items.len);
        if (_.code.buf.len == 0) _.code.alloc = alloc;
        _.code.push(instr)?;
        return ip;
    }

    /// Appends a constant value to the constant pool and returns its index.
    pub fn addConst(*_, alloc: std.mem.Allocator, val: Value): u32! {
        const idx: u32 = u32(_.consts.items.len);
        if (_.consts.buf.len == 0) _.consts.alloc = alloc;
        _.consts.push(val)?;
        return idx;
    }

    /// Returns the next instruction index (current length).
    pub fn nextIp(): u32 {
        return u32(_.code.items.len);
    }

    /// Patches the `jump_target` of instruction at `ip`.
    pub fn patchJump(*_, ip: u32, target: u32) {
        if (usize(ip) < _.code.items.len) {
            _.code.items[usize(ip)].jump_target = target;
        }
    }

    /// Registers a named block's compiled `Instructions`.
    pub fn addBlock(*_, alloc: std.mem.Allocator, blk_name: []const u8, blk_instrs: Instructions)! {
        const duped = _.internStr(alloc, blk_name)?;
        if (_.blocks.buf.len == 0) _.blocks.alloc = alloc;
        _.blocks.push(BlockEntry{
            name: duped,
            instructions: blk_instrs,
        })?;
    }

    /// Finds a named block's `Instructions` index, or `null`.
    pub fn findBlockIndex(blk_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (bytesEq(_.blocks.items[i].name, blk_name)) return i;
        }
        return null;
    }

    /// Disassembles the bytecode into a human-readable multi-line string.
    pub fn dumpAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);

        let i: usize = 0;
        while (i < _.code.items.len) : (i += 1) {
            const ins = _.code.items[i];
            const line = std.fmt.allocPrint(alloc, "{d:0>4}: {s}", .{ i, InstructionKind.mnemonic(ins.kind) })?;
            defer { unsafe { alloc.free(line); } }
            out.appendSlice(line)?;
            if (ins.name.len > 0) {
                out.appendSlice(" \"")?;
                out.appendSlice(ins.name)?;
                out.appendByte('"')?;
            }
            if (ins.arg > 0 || ins.kind == InstructionKind.LoadConst) {
                const arg_s = std.fmt.allocPrint(alloc, " arg={d}", .{ins.arg})?;
                defer { unsafe { alloc.free(arg_s); } }
                out.appendSlice(arg_s)?;
            }
            if (ins.jump_target > 0 && ins.jump_target != UNPATCHED_JUMP) {
                const jmp_s = std.fmt.allocPrint(alloc, " -> {d:0>4}", .{ins.jump_target})?;
                defer { unsafe { alloc.free(jmp_s); } }
                out.appendSlice(jmp_s)?;
            }
            out.appendByte('\n')?;
        }
        return out.toOwnedSlice();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.consts.items.len) : (i += 1) {
            _.consts.items[i].deinit(alloc);
        }
        _.consts.deinit();
        _.code.deinit();
        _.macro_defs.deinit();
        _.macro_params.deinit();

        let b: usize = 0;
        while (b < _.blocks.items.len) : (b += 1) {
            _.blocks.items[b].instructions.deinit(alloc);
        }
        _.blocks.deinit();

        let s: usize = 0;
        while (s < _.owned_strings.items.len) : (s += 1) {
            unsafe { alloc.free(_.owned_strings.items[s]); }
        }
        _.owned_strings.deinit();
    }
}
