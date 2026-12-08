// Bytecode code generator compiling MiniJinja ASTs (`AstArena`) into `Instructions`.
// Ported from `minijinja@3.1.0/src/compiler/codegen.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Span, Result } from "../error.cp";
import { Value } from "../value/value_core.cp";
import {
    AstArena,
    ExprId,
    StmtId,
    NO_NODE,
    UnaryOpKind,
    BinOpKind,
    ExprKind,
    StmtKind,
    CallArg,
} from "./ast.cp";
import {
    Instruction,
    InstructionKind,
    Instructions,
    MacroDef,
    UNPATCHED_JUMP,
    LOOP_FLAG_RECURSIVE,
    LOOP_FLAG_WITH_LOOP_VAR,
} from "./instructions.cp";

/// Tracks pending `break` and `continue` jump locations for the innermost active loop.
struct LoopPatchContext {
    continue_ip: u32 = 0,
    break_jumps: std.ArrayListUnmanaged(u32) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.break_jumps.deinit(alloc);
    }
}

/// Compiles a parsed `AstArena` into VM `Instructions` plus named block tables.
/// Mirrors `minijinja::compiler::codegen::CodeGenerator`.
pub struct CodeGenerator {
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    instrs: Instructions = Instructions.init(),
    loops: std.ArrayListUnmanaged(LoopPatchContext) = .empty,

    pub static fn init(
        alloc: std.mem.Allocator,
        arena: *const AstArena,
        name: []const u8,
        source: []const u8,
    ): CodeGenerator! {
        let gen = CodeGenerator{
            alloc: alloc,
            arena: arena,
            instrs: Instructions.init(),
            loops: .empty,
        };
        gen.instrs.name = gen.instrs.internStr(alloc, name)?;
        gen.instrs.source = gen.instrs.internStr(alloc, source)?;
        return gen;
    }

    /// Compiles the root template statement in `arena`.
    pub fn compileTemplate(*_): MjError? {
        if (_.arena.root_stmt == NO_NODE) return null;
        return _.compileStmt(_.arena.root_stmt);
    }

    /// Compiles the root standalone expression in `arena`.
    pub fn compileExpression(*_): MjError? {
        if (_.arena.root_expr == NO_NODE) return null;
        return _.compileExpr(_.arena.root_expr);
    }

    fn emit(*_, ins: Instruction): Result(u32) {
        const ip = _.instrs.add(_.alloc, ins) catch {
            return Result(u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(u32){ .Ok = ip };
    }

    fn emitSimple(*_, kind: InstructionKind, sp: Span): MjError? {
        const res = _.emit(Instruction{ kind: kind, span: sp });
        if (res.isErr()) return res.unwrapErr();
        return null;
    }

    fn emitNamed(*_, kind: InstructionKind, sym: []const u8, arg: u32, sp: Span): MjError? {
        const interned = _.instrs.internStr(_.alloc, sym) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        const res = _.emit(Instruction{
            kind: kind,
            name: interned,
            arg: arg,
            span: sp,
        });
        if (res.isErr()) return res.unwrapErr();
        return null;
    }

    fn emitConst(*_, val: Value, sp: Span): MjError? {
        const cloned = val.clone(_.alloc) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        const idx = _.instrs.addConst(_.alloc, cloned) catch {
            let c = cloned;
            c.deinit(_.alloc);
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        const res = _.emit(Instruction{
            kind: InstructionKind.LoadConst,
            arg: idx,
            span: sp,
        });
        if (res.isErr()) return res.unwrapErr();
        return null;
    }

    // =========================================================================
    // Statements
    // =========================================================================

    fn compileStmtList(*_, start: u32, count: u32): MjError? {
        const list = _.arena.getStmtSlice(start, count);
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (err := _.compileStmt(list[i])) return err;
        }
        return null;
    }

    fn compileStmt(*_, stmt_id: StmtId): MjError? {
        if (stmt_id == NO_NODE) return null;
        const st = _.arena.getStmt(stmt_id);

        switch (st.kind) {
            .Template => return _.compileStmtList(st.body_start, st.body_len),
            .EmitRaw => {
                if (st.name.len == 0) return null;
                return _.emitNamed(InstructionKind.EmitRaw, st.name, 0, st.span);
            },
            .EmitExpr => {
                if (err := _.compileExpr(st.expr)) return err;
                return _.emitSimple(InstructionKind.Emit, st.span);
            },
            .IfCond => return _.compileIfCond(st.expr, st.body_start, st.body_len, st.else_start, st.else_len, st.span),
            .ForLoop => return _.compileForLoop(st.target, st.expr, st.filter_expr, st.body_start, st.body_len, st.else_start, st.else_len, st.flag_a, st.span),
            .WithBlock => return _.compileWithBlock(st.named_start, st.named_len, st.body_start, st.body_len, st.span),
            .Set => {
                if (err := _.compileExpr(st.expr)) return err;
                return _.compileAssign(st.target, st.span);
            },
            .SetBlock => {
                const cap_res = _.emit(Instruction{ kind: InstructionKind.BeginCapture, flags: 0, span: st.span });
                if (cap_res.isErr()) return cap_res.unwrapErr();
                if (err := _.compileStmtList(st.body_start, st.body_len)) return err;
                if (err := _.emitSimple(InstructionKind.EndCapture, st.span)) return err;
                if (st.filter_expr != NO_NODE) {
                    if (err := _.compileFilterChainOnStack(st.filter_expr)) return err;
                }
                return _.compileAssign(st.target, st.span);
            },
            .AutoEscape => {
                if (err := _.compileExpr(st.expr)) return err;
                if (err := _.emitSimple(InstructionKind.PushAutoEscape, st.span)) return err;
                if (err := _.compileStmtList(st.body_start, st.body_len)) return err;
                return _.emitSimple(InstructionKind.PopAutoEscape, st.span);
            },
            .FilterBlock => {
                const cap_res = _.emit(Instruction{ kind: InstructionKind.BeginCapture, flags: 0, span: st.span });
                if (cap_res.isErr()) return cap_res.unwrapErr();
                if (err := _.compileStmtList(st.body_start, st.body_len)) return err;
                if (err := _.emitSimple(InstructionKind.EndCapture, st.span)) return err;
                if (err := _.compileFilterChainOnStack(st.filter_expr)) return err;
                return _.emitSimple(InstructionKind.Emit, st.span);
            },
            .Block => return _.compileBlockDef(st.name, st.body_start, st.body_len, st.span),
            .Extends => {
                _.instrs.has_extends = true;
                if (err := _.compileExpr(st.expr)) return err;
                return _.emitSimple(InstructionKind.LoadBlocks, st.span);
            },
            .Include => {
                if (err := _.compileExpr(st.expr)) return err;
                let flags: u8 = 0;
                if (st.flag_a) flags |= 0x01; // ignore_missing
                if (st.flag_b) flags |= 0x02; // with_context
                const res = _.emit(Instruction{ kind: InstructionKind.Include, flags: flags, span: st.span });
                if (res.isErr()) return res.unwrapErr();
                return null;
            },
            .Import => {
                // Render imported template in discard mode and export its locals
                const cap_res = _.emit(Instruction{ kind: InstructionKind.BeginCapture, flags: 1, span: st.span });
                if (cap_res.isErr()) return cap_res.unwrapErr();
                const pw_res = _.emit(Instruction{ kind: InstructionKind.PushWith, flags: if (st.flag_b) 0 else 1, span: st.span });
                if (pw_res.isErr()) return pw_res.unwrapErr();
                if (err := _.compileExpr(st.expr)) return err;
                const inc_res = _.emit(Instruction{ kind: InstructionKind.Include, flags: 0x02, span: st.span });
                if (inc_res.isErr()) return inc_res.unwrapErr();
                if (err := _.emitNamed(InstructionKind.ExportLocals, st.name, 0, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.PopFrame, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.EndCapture, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.DiscardTop, st.span)) return err;
                return _.emitNamed(InstructionKind.StoreLocal, st.name, 0, st.span);
            },
            .FromImport => {
                const cap_res = _.emit(Instruction{ kind: InstructionKind.BeginCapture, flags: 1, span: st.span });
                if (cap_res.isErr()) return cap_res.unwrapErr();
                const pw_res = _.emit(Instruction{ kind: InstructionKind.PushWith, flags: if (st.flag_b) 0 else 1, span: st.span });
                if (pw_res.isErr()) return pw_res.unwrapErr();
                if (err := _.compileExpr(st.expr)) return err;
                const inc_res = _.emit(Instruction{ kind: InstructionKind.Include, flags: 0x02, span: st.span });
                if (inc_res.isErr()) return inc_res.unwrapErr();
                if (err := _.emitNamed(InstructionKind.ExportLocals, "__import__", 0, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.PopFrame, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.EndCapture, st.span)) return err;
                if (err := _.emitSimple(InstructionKind.DiscardTop, st.span)) return err;
                // Store module temporarily, then extract each imported symbol
                if (err := _.emitNamed(InstructionKind.StoreLocal, "__from_mod__", 0, st.span)) return err;
                const items = _.arena.getNamedExprsSlice(st.named_start, st.named_len);
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (err := _.emitNamed(InstructionKind.Lookup, "__from_mod__", 0, st.span)) return err;
                    if (err := _.emitNamed(InstructionKind.GetAttr, items[i].name, 0, st.span)) return err;
                    const bind_name = items[i].alias ?? items[i].name;
                    if (err := _.emitNamed(InstructionKind.StoreLocal, bind_name, 0, st.span)) return err;
                }
                return null;
            },
            .Macro => return _.compileMacro(st.name, st.named_start, st.named_len, st.body_start, st.body_len, st.span),
            .CallBlock => return _.compileCallBlock(st.expr, st.named_start, st.named_len, st.body_start, st.body_len, st.span),
            .Do => {
                if (err := _.compileExpr(st.expr)) return err;
                return _.emitSimple(InstructionKind.DiscardTop, st.span);
            },
            .Continue => {
                if (_.loops.items.len == 0) {
                    return MjError.syntaxError("'continue' outside of loop", st.span);
                }
                const target_ip = _.loops.items[_.loops.items.len - 1].continue_ip;
                const res = _.emit(Instruction{ kind: InstructionKind.Jump, jump_target: target_ip, span: st.span });
                if (res.isErr()) return res.unwrapErr();
                return null;
            },
            .Break => {
                if (_.loops.items.len == 0) {
                    return MjError.syntaxError("'break' outside of loop", st.span);
                }
                const jmp_res = _.emit(Instruction{ kind: InstructionKind.Jump, jump_target: UNPATCHED_JUMP, span: st.span });
                if (jmp_res.isErr()) return jmp_res.unwrapErr();
                const idx = _.loops.items.len - 1;
                _.loops.items[idx].break_jumps.append(_.alloc, jmp_res.unwrap()) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            },
        }
    }

    fn compileIfCond(
        *_,
        cond_expr: ExprId,
        body_start: u32,
        body_len: u32,
        else_start: u32,
        else_len: u32,
        sp: Span,
    ): MjError? {
        if (err := _.compileExpr(cond_expr)) return err;
        const jmp_false_res = _.emit(Instruction{
            kind: InstructionKind.JumpIfFalse,
            jump_target: UNPATCHED_JUMP,
            span: sp,
        });
        if (jmp_false_res.isErr()) return jmp_false_res.unwrapErr();
        const jmp_false_ip = jmp_false_res.unwrap();

        if (err := _.compileStmtList(body_start, body_len)) return err;

        if (else_len > 0) {
            const jmp_end_res = _.emit(Instruction{
                kind: InstructionKind.Jump,
                jump_target: UNPATCHED_JUMP,
                span: sp,
            });
            if (jmp_end_res.isErr()) return jmp_end_res.unwrapErr();
            _.instrs.patchJump(jmp_false_ip, _.instrs.nextIp());
            if (err := _.compileStmtList(else_start, else_len)) return err;
            _.instrs.patchJump(jmp_end_res.unwrap(), _.instrs.nextIp());
        } else {
            _.instrs.patchJump(jmp_false_ip, _.instrs.nextIp());
        }
        return null;
    }

    fn compileForLoop(
        *_,
        target_expr: ExprId,
        iter_expr: ExprId,
        filter_expr: ExprId,
        body_start: u32,
        body_len: u32,
        else_start: u32,
        else_len: u32,
        recursive: bool,
        sp: Span,
    ): MjError? {
        if (err := _.compileExpr(iter_expr)) return err;
        let loop_flags: u8 = LOOP_FLAG_WITH_LOOP_VAR;
        if (recursive) loop_flags |= LOOP_FLAG_RECURSIVE;
        const push_res = _.emit(Instruction{
            kind: InstructionKind.PushLoop,
            flags: loop_flags,
            span: sp,
        });
        if (push_res.isErr()) return push_res.unwrapErr();

        const loop_start_ip = _.instrs.nextIp();
        const iter_res = _.emit(Instruction{
            kind: InstructionKind.Iterate,
            jump_target: UNPATCHED_JUMP,
            span: sp,
        });
        if (iter_res.isErr()) return iter_res.unwrapErr();
        const iter_ip = iter_res.unwrap();

        _.loops.append(_.alloc, LoopPatchContext{
            continue_ip: loop_start_ip,
            break_jumps: .empty,
        }) catch return MjError.new(ErrorKind.InternalError, "out of memory");

        if (err := _.compileAssign(target_expr, sp)) return err;

        // Optional `if cond` filter on loop
        if (filter_expr != NO_NODE) {
            if (err := _.compileExpr(filter_expr)) return err;
            const skip_res = _.emit(Instruction{
                kind: InstructionKind.JumpIfFalse,
                jump_target: loop_start_ip,
                span: sp,
            });
            if (skip_res.isErr()) return skip_res.unwrapErr();
        }

        if (err := _.compileStmtList(body_start, body_len)) return err;

        const back_res = _.emit(Instruction{
            kind: InstructionKind.Jump,
            jump_target: loop_start_ip,
            span: sp,
        });
        if (back_res.isErr()) return back_res.unwrapErr();

        const loop_end_ip = _.instrs.nextIp();
        _.instrs.patchJump(iter_ip, loop_end_ip);

        // Patch all `break` jumps to `loop_end_ip`
        let lctx = _.loops.pop().?;
        let bi: usize = 0;
        while (bi < lctx.break_jumps.items.len) : (bi += 1) {
            _.instrs.patchJump(lctx.break_jumps.items[bi], loop_end_ip);
        }
        lctx.deinit(_.alloc);

        if (err := _.emitSimple(InstructionKind.PopFrame, sp)) return err;

        if (else_len > 0) {
            if (err := _.emitSimple(InstructionKind.PushDidNotIterate, sp)) return err;
            const skip_else_res = _.emit(Instruction{
                kind: InstructionKind.JumpIfFalse,
                jump_target: UNPATCHED_JUMP,
                span: sp,
            });
            if (skip_else_res.isErr()) return skip_else_res.unwrapErr();
            if (err := _.compileStmtList(else_start, else_len)) return err;
            _.instrs.patchJump(skip_else_res.unwrap(), _.instrs.nextIp());
        }
        return null;
    }

    fn compileWithBlock(
        *_,
        named_start: u32,
        named_len: u32,
        body_start: u32,
        body_len: u32,
        sp: Span,
    ): MjError? {
        const assigns = _.arena.getNamedExprsSlice(named_start, named_len);
        // Evaluate all RHS expressions in the outer scope before pushing the frame
        let i: usize = 0;
        while (i < assigns.len) : (i += 1) {
            if (err := _.compileExpr(assigns[i].expr)) return err;
        }
        if (err := _.emitSimple(InstructionKind.PushWith, sp)) return err;
        // Pop in reverse order into locals
        let j = assigns.len;
        while (j > 0) {
            j -= 1;
            if (err := _.emitNamed(InstructionKind.StoreLocal, assigns[j].name, 0, sp)) return err;
        }
        if (err := _.compileStmtList(body_start, body_len)) return err;
        return _.emitSimple(InstructionKind.PopFrame, sp);
    }

    fn compileBlockDef(*_, blk_name: []const u8, body_start: u32, body_len: u32, sp: Span): MjError? {
        // Compile block body into its own `Instructions`
        let sub_gen = CodeGenerator.init(_.alloc, _.arena, blk_name, _.instrs.source) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        defer sub_gen.loops.deinit(_.alloc);
        if (err := sub_gen.compileStmtList(body_start, body_len)) {
            sub_gen.instrs.deinit(_.alloc);
            return err;
        }
        // Hoist any nested sub-blocks up to the template's block table
        let bi: usize = 0;
        while (bi < sub_gen.instrs.blocks.items.len) : (bi += 1) {
            const sub_blk = sub_gen.instrs.blocks.items[bi];
            _.instrs.addBlock(_.alloc, sub_blk.name, sub_blk.instructions) catch {
                sub_gen.instrs.deinit(_.alloc);
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
        }
        sub_gen.instrs.blocks.clearRetainingCapacity();

        _.instrs.addBlock(_.alloc, blk_name, sub_gen.instrs) catch {
            sub_gen.instrs.deinit(_.alloc);
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        return _.emitNamed(InstructionKind.CallBlock, blk_name, 0, sp);
    }

    fn compileMacro(
        *_,
        macro_name: []const u8,
        params_start: u32,
        params_len: u32,
        body_start: u32,
        body_len: u32,
        sp: Span,
    ): MjError? {
        const params = _.arena.getNamedExprsSlice(params_start, params_len);
        // Jump over the macro body during normal template execution
        const skip_jmp_res = _.emit(Instruction{
            kind: InstructionKind.Jump,
            jump_target: UNPATCHED_JUMP,
            span: sp,
        });
        if (skip_jmp_res.isErr()) return skip_jmp_res.unwrapErr();

        const body_ip = _.instrs.nextIp();
        if (err := _.compileStmtList(body_start, body_len)) return err;
        if (err := _.emitSimple(InstructionKind.Return, sp)) return err;

        _.instrs.patchJump(skip_jmp_res.unwrap(), _.instrs.nextIp());

        // Evaluate default parameter expressions (in declaration order)
        let defaults_count: u32 = 0;
        const p_start: u32 = u32(_.instrs.macro_params.items.len);
        let i: usize = 0;
        while (i < params.len) : (i += 1) {
            const interned_p = _.instrs.internStr(_.alloc, params[i].name) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
            _.instrs.macro_params.append(_.alloc, interned_p) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
            if (params[i].expr != NO_NODE) {
                if (err := _.compileExpr(params[i].expr)) return err;
                defaults_count += 1;
            }
        }
        const interned_name = _.instrs.internStr(_.alloc, macro_name) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        const def_idx: u32 = u32(_.instrs.macro_defs.items.len);
        _.instrs.macro_defs.append(_.alloc, MacroDef{
            name: interned_name,
            body_ip: body_ip,
            params_start: p_start,
            params_len: u32(params.len),
            defaults_count: defaults_count,
            has_caller: false,
        }) catch return MjError.new(ErrorKind.InternalError, "out of memory");

        const bm_res = _.emit(Instruction{
            kind: InstructionKind.BuildMacro,
            name: interned_name,
            arg: def_idx,
            jump_target: body_ip,
            flags: defaults_count as u8,
            span: sp,
        });
        if (bm_res.isErr()) return bm_res.unwrapErr();
        return _.emitNamed(InstructionKind.StoreLocal, macro_name, 0, sp);
    }

    fn compileCallBlock(
        *_,
        call_expr: ExprId,
        params_start: u32,
        params_len: u32,
        body_start: u32,
        body_len: u32,
        sp: Span,
    ): MjError? {
        // Compile the call block body as an anonymous `caller` macro in a fresh scope
        if (err := _.emitSimple(InstructionKind.PushWith, sp)) return err;
        if (err := _.compileMacro("caller", params_start, params_len, body_start, body_len, sp)) return err;
        if (err := _.compileExpr(call_expr)) return err;
        if (err := _.emitSimple(InstructionKind.Emit, sp)) return err;
        return _.emitSimple(InstructionKind.PopFrame, sp);
    }

    fn compileAssign(*_, target_id: ExprId, sp: Span): MjError? {
        if (target_id == NO_NODE) return null;
        const node = _.arena.getExpr(target_id);
        switch (node.kind) {
            .Var => return _.emitNamed(InstructionKind.StoreLocal, node.name, 0, sp),
            .GetAttr => {
                // Namespace attribute assignment: `{% set ns.attr = val %}`
                // Value is already on stack; push namespace object, then SetAttr
                if (err := _.compileExpr(node.lhs)) return err;
                return _.emitNamed(InstructionKind.SetAttr, node.name, 0, sp);
            },
            .List => {
                const items = _.arena.getExprSlice(node.items_start, node.items_len);
                const unpack_res = _.emit(Instruction{
                    kind: InstructionKind.UnpackList,
                    arg: u32(items.len),
                    span: sp,
                });
                if (unpack_res.isErr()) return unpack_res.unwrapErr();
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (err := _.compileAssign(items[i], sp)) return err;
                }
                return null;
            },
            else => return MjError.syntaxError("invalid assignment target", sp),
        }
    }

    // =========================================================================
    // Expressions
    // =========================================================================

    fn compileExpr(*_, expr_id: ExprId): MjError? {
        if (expr_id == NO_NODE) {
            return _.emitConst(Value.none(), Span.zero());
        }
        const ex = _.arena.getExpr(expr_id);
        switch (ex.kind) {
            .Const => return _.emitConst(ex.const_val, ex.span),
            .Var => return _.emitNamed(InstructionKind.Lookup, ex.name, 0, ex.span),
            .UnaryOp => {
                if (err := _.compileExpr(ex.lhs)) return err;
                const ik = if (ex.unary_op == UnaryOpKind.Not) InstructionKind.Not else InstructionKind.Neg;
                return _.emitSimple(ik, ex.span);
            },
            .BinOp => return _.compileBinOp(ex.bin_op, ex.lhs, ex.rhs, ex.span),
            .IfExpr => {
                if (err := _.compileExpr(ex.lhs)) return err;
                const jf_res = _.emit(Instruction{ kind: InstructionKind.JumpIfFalse, jump_target: UNPATCHED_JUMP, span: ex.span });
                if (jf_res.isErr()) return jf_res.unwrapErr();
                if (err := _.compileExpr(ex.rhs)) return err;
                const je_res = _.emit(Instruction{ kind: InstructionKind.Jump, jump_target: UNPATCHED_JUMP, span: ex.span });
                if (je_res.isErr()) return je_res.unwrapErr();
                _.instrs.patchJump(jf_res.unwrap(), _.instrs.nextIp());
                if (ex.third != NO_NODE) {
                    if (err := _.compileExpr(ex.third)) return err;
                } else {
                    if (err := _.emitConst(Value.undefinedVal(), ex.span)) return err;
                }
                _.instrs.patchJump(je_res.unwrap(), _.instrs.nextIp());
                return null;
            },
            .Filter => {
                if (ex.lhs != NO_NODE) {
                    if (err := _.compileExpr(ex.lhs)) return err;
                }
                const argc_res = _.compileCallArgs(ex.args_start, ex.args_len, ex.span);
                if (argc_res.isErr()) return argc_res.unwrapErr();
                return _.emitNamed(InstructionKind.ApplyFilter, ex.name, argc_res.unwrap(), ex.span);
            },
            .Test => {
                if (err := _.compileExpr(ex.lhs)) return err;
                const argc_res = _.compileCallArgs(ex.args_start, ex.args_len, ex.span);
                if (argc_res.isErr()) return argc_res.unwrapErr();
                return _.emitNamed(InstructionKind.PerformTest, ex.name, argc_res.unwrap(), ex.span);
            },
            .GetAttr => {
                if (err := _.compileExpr(ex.lhs)) return err;
                return _.emitNamed(InstructionKind.GetAttr, ex.name, 0, ex.span);
            },
            .GetItem => {
                if (err := _.compileExpr(ex.lhs)) return err;
                if (err := _.compileExpr(ex.rhs)) return err;
                return _.emitSimple(InstructionKind.GetItem, ex.span);
            },
            .Slice => {
                if (err := _.compileExpr(ex.lhs)) return err;
                if (err := _.compileExpr(ex.rhs)) return err;
                if (err := _.compileExpr(ex.third)) return err;
                if (err := _.compileExpr(ex.fourth)) return err;
                return _.emitSimple(InstructionKind.Slice, ex.span);
            },
            .Call => return _.compileCall(ex.lhs, ex.args_start, ex.args_len, ex.span),
            .List => {
                const items = _.arena.getExprSlice(ex.items_start, ex.items_len);
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (err := _.compileExpr(items[i])) return err;
                }
                const res = _.emit(Instruction{ kind: InstructionKind.BuildList, arg: u32(items.len), span: ex.span });
                if (res.isErr()) return res.unwrapErr();
                return null;
            },
            .Map, .Kwargs => {
                const pairs = _.arena.getExprPairsSlice(ex.pairs_start, ex.pairs_len);
                let i: usize = 0;
                while (i < pairs.len) : (i += 1) {
                    if (err := _.compileExpr(pairs[i].key)) return err;
                    if (err := _.compileExpr(pairs[i].val)) return err;
                }
                const ik = if (ex.kind == ExprKind.Kwargs) InstructionKind.BuildKwargs else InstructionKind.BuildMap;
                const res = _.emit(Instruction{ kind: ik, arg: u32(pairs.len), span: ex.span });
                if (res.isErr()) return res.unwrapErr();
                return null;
            },
        }
    }

    fn compileFilterChainOnStack(*_, filter_id: ExprId): MjError? {
        if (filter_id == NO_NODE) return null;
        const ex = _.arena.getExpr(filter_id);
        if (ex.kind != ExprKind.Filter) return null;
        if (ex.lhs != NO_NODE) {
            if (err := _.compileFilterChainOnStack(ex.lhs)) return err;
        }
        const argc_res = _.compileCallArgs(ex.args_start, ex.args_len, ex.span);
        if (argc_res.isErr()) return argc_res.unwrapErr();
        return _.emitNamed(InstructionKind.ApplyFilter, ex.name, argc_res.unwrap(), ex.span);
    }

    fn compileBinOp(*_, op: BinOpKind, lhs: ExprId, rhs: ExprId, sp: Span): MjError? {
        if (op == BinOpKind.ScAnd) {
            if (err := _.compileExpr(lhs)) return err;
            const jmp_res = _.emit(Instruction{ kind: InstructionKind.JumpIfFalseOrPop, jump_target: UNPATCHED_JUMP, span: sp });
            if (jmp_res.isErr()) return jmp_res.unwrapErr();
            if (err := _.compileExpr(rhs)) return err;
            _.instrs.patchJump(jmp_res.unwrap(), _.instrs.nextIp());
            return null;
        }
        if (op == BinOpKind.ScOr) {
            if (err := _.compileExpr(lhs)) return err;
            const jmp_res = _.emit(Instruction{ kind: InstructionKind.JumpIfTrueOrPop, jump_target: UNPATCHED_JUMP, span: sp });
            if (jmp_res.isErr()) return jmp_res.unwrapErr();
            if (err := _.compileExpr(rhs)) return err;
            _.instrs.patchJump(jmp_res.unwrap(), _.instrs.nextIp());
            return null;
        }

        if (err := _.compileExpr(lhs)) return err;
        if (err := _.compileExpr(rhs)) return err;
        const ik: InstructionKind = switch (op) {
            .Eq => InstructionKind.Eq,
            .Ne => InstructionKind.Ne,
            .Lt => InstructionKind.Lt,
            .Le => InstructionKind.Lte,
            .Gt => InstructionKind.Gt,
            .Ge => InstructionKind.Gte,
            .Add => InstructionKind.Add,
            .Sub => InstructionKind.Sub,
            .Mul => InstructionKind.Mul,
            .Div => InstructionKind.Div,
            .FloorDiv => InstructionKind.IntDiv,
            .Rem => InstructionKind.Rem,
            .Pow => InstructionKind.Pow,
            .Concat => InstructionKind.StringConcat,
            .In => InstructionKind.In,
            .ScAnd, .ScOr => InstructionKind.Nop,
        };
        return _.emitSimple(ik, sp);
    }

    fn compileCall(*_, callee: ExprId, args_start: u32, args_len: u32, sp: Span): MjError? {
        const callee_node = _.arena.getExpr(callee);
        if (callee_node.kind == ExprKind.Var) {
            // Direct function or macro call by name
            const argc_res = _.compileCallArgs(args_start, args_len, sp);
            if (argc_res.isErr()) return argc_res.unwrapErr();
            return _.emitNamed(InstructionKind.CallFunction, callee_node.name, argc_res.unwrap(), sp);
        }
        if (callee_node.kind == ExprKind.GetAttr) {
            // Method call: `obj.method(args...)`
            if (err := _.compileExpr(callee_node.lhs)) return err;
            const argc_res = _.compileCallArgs(args_start, args_len, sp);
            if (argc_res.isErr()) return argc_res.unwrapErr();
            return _.emitNamed(InstructionKind.CallMethod, callee_node.name, argc_res.unwrap(), sp);
        }
        // Generic callable object
        if (err := _.compileExpr(callee)) return err;
        const argc_res = _.compileCallArgs(args_start, args_len, sp);
        if (argc_res.isErr()) return argc_res.unwrapErr();
        const res = _.emit(Instruction{ kind: InstructionKind.CallObject, arg: argc_res.unwrap(), span: sp });
        if (res.isErr()) return res.unwrapErr();
        return null;
    }

    /// Compiles positional arguments followed by a single trailing `Kwargs` map (if any keyword args exist).
    /// Returns the total number of stack items pushed (positional count + 1 if kwargs present).
    fn compileCallArgs(*_, args_start: u32, args_len: u32, sp: Span): Result(u32) {
        const args = _.arena.getCallArgsSlice(args_start, args_len);
        let pos_count: u32 = 0;
        let kw_count: u32 = 0;

        // First push all positional args
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (!args[i].is_kwarg) {
                if (err := _.compileExpr(args[i].expr)) return Result(u32){ .Err = err };
                pos_count += 1;
            } else {
                kw_count += 1;
            }
        }

        // Then build a trailing Kwargs map if any keyword args exist
        if (kw_count > 0) {
            let j: usize = 0;
            while (j < args.len) : (j += 1) {
                if (args[j].is_kwarg) {
                    const kname = args[j].kw_name ?? "";
                    const kv = Value.fromStrOwned(_.alloc, kname) catch {
                        return Result(u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    if (err := _.emitConst(kv, sp)) {
                        let tmp = kv;
                        tmp.deinit(_.alloc);
                        return Result(u32){ .Err = err };
                    }
                    let tmp = kv;
                    tmp.deinit(_.alloc);
                    if (err := _.compileExpr(args[j].expr)) return Result(u32){ .Err = err };
                }
            }
            const bk_res = _.emit(Instruction{
                kind: InstructionKind.BuildKwargs,
                arg: kw_count,
                span: sp,
            });
            if (bk_res.isErr()) return Result(u32){ .Err = bk_res.unwrapErr() };
            return Result(u32){ .Ok = pos_count + 1 };
        }
        return Result(u32){ .Ok = pos_count };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.loops.items.len) : (i += 1) {
            _.loops.items[i].deinit(_.alloc);
        }
        _.loops.deinit(_.alloc);
    }
}

/// Compiles a parsed template `AstArena` into owned `Instructions`.
pub fn compileAstToInstructions(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    name: []const u8,
    source: []const u8,
): Result(Instructions) {
    let gen = CodeGenerator.init(alloc, arena, name, source) catch {
        return Result(Instructions){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    defer gen.deinit();
    if (err := gen.compileTemplate()) {
        gen.instrs.deinit(alloc);
        return Result(Instructions){ .Err = err };
    }
    return Result(Instructions){ .Ok = gen.instrs };
}

/// Compiles a parsed standalone expression `AstArena` into owned `Instructions`.
pub fn compileExprAstToInstructions(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    source: []const u8,
): Result(Instructions) {
    let gen = CodeGenerator.init(alloc, arena, "<expression>", source) catch {
        return Result(Instructions){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    defer gen.deinit();
    if (err := gen.compileExpression()) {
        gen.instrs.deinit(alloc);
        return Result(Instructions){ .Err = err };
    }
    return Result(Instructions){ .Ok = gen.instrs };
}
