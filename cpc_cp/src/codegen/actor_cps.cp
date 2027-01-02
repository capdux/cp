// cpc_cp/src/codegen/actor_cps.cp
// Async CPS state-machine analysis & context emission helpers, C-ABI type checks,
// receiver/borrowed-view classification, identifier/word scan helpers, and `fuzz` decl emission.
// Source parity: `cpc/src/codegen/actor.rs`.

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, Function, BlockStmt, StmtId, TypeId, ExprId, FuzzDeclId,
} from "../ast.cp";
import { findReferencedVarsInBlock } from "../ast_visitor.cp";
import { ReceiverMode } from "./prelude.cp";
import { Codegen, CgFuzzTarget } from "./state.cp";
import { escapeZigIdent, appendEscapedZigIdent } from "./zig_escape.cp";
import { mapTypeToOwned } from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";
import { inferZigType } from "./types_infer_zig.cp";
import { emitStmt } from "./stmt.cp";

// ============================================================================
// Borrowed-View, Receiver, Builtin-Stub & Identifier Word Predicates
// ============================================================================

pub fn returnsBorrowedView(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Array, .String, .CStr, .BorrowType, .RawPtr,
        .ManyRawPtr, .CPtr, .SentinelPtr, .SentinelSlice => return true,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "string")
                || std.mem.eql(u8, sym, "cstring")
                || (sym.len > 0 && (sym[0] == '[' || sym[0] == '*'));
        },
        .Optional => |inner| return returnsBorrowedView(cg, inner),
        .ErrorUnion => |inner| return returnsBorrowedView(cg, inner),
        .ResultType => |rt| return returnsBorrowedView(cg, rt.ok_ty),
        .Tuple => |tr| {
            const tids = cg.pool.getIdSlice(tr);
            let i: usize = 0;
            while (i < tids.len) : (i += 1) {
                if (returnsBorrowedView(cg, tids[i])) return true;
            }
            return false;
        },
        else => return false,
    }
}

pub fn returnsBorrowedViewInCtx(cg: *Codegen, ty_id: TypeId, class_name: ([]const u8)?): bool {
    if (ty_id == NO_NODE) return false;
    if (returnsBorrowedView(cg, ty_id)) return true;
    switch (cg.pool.getType(ty_id)) {
        .Optional => |inner| return returnsBorrowedViewInCtx(cg, inner, class_name),
        .ErrorUnion => |inner| return returnsBorrowedViewInCtx(cg, inner, class_name),
        .ResultType => |rt| return returnsBorrowedViewInCtx(cg, rt.ok_ty, class_name),
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            const target_opt: ([]const u8)? = if (std.mem.eql(u8, sym, "@This()")
                || std.mem.eql(u8, sym, "Self")
                || std.mem.eql(u8, sym, "This"))
                class_name
            else
                sym;
            if (name := target_opt) {
                if (en_id := cg.enum_defs.get(name)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getEnum(en_id).variants);
                    let i: usize = 0;
                    while (i < vids.len) : (i += 1) {
                        const v = cg.pool.getEnumVariant(vids[i]);
                        if (v.tuple_type != NO_NODE && returnsBorrowedView(cg, v.tuple_type)) return true;
                        if (fr := v.fields) {
                            const fids = cg.pool.getIdSlice(fr);
                            let fi: usize = 0;
                            while (fi < fids.len) : (fi += 1) {
                                if (returnsBorrowedView(cg, cg.pool.getField(fids[fi]).ty)) return true;
                            }
                        }
                    }
                }
                if (cid := cg.class_defs.get(name)) {
                    const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        if (returnsBorrowedView(cg, cg.pool.getField(fids[i]).ty)) return true;
                    }
                }
            }
            return false;
        },
        else => return false,
    }
}

pub fn isReceiverParamType(cg: *Codegen, ty_id: TypeId, class_name: ([]const u8)?): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Auto, .Any => return true,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "@This()")
                || std.mem.eql(u8, sym, "This")
                || std.mem.eql(u8, sym, "Self")
                || std.mem.eql(u8, sym, "__CpAnonStruct__"))
            {
                return true;
            }
            if (c := class_name) {
                if (std.mem.eql(u8, sym, c)) return true;
            }
            return false;
        },
        .BorrowType => |bt| return isReceiverParamType(cg, bt.inner, class_name),
        .RawPtr => |rp| return isReceiverParamType(cg, rp.inner, class_name),
        else => return false,
    }
}

fn isIdentChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

pub fn codeContainsWord(code: []const u8, word: []const u8): bool {
    if (word.len == 0 || word.len > code.len) return false;
    const limit = code.len - word.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, code[i .. i + word.len], word)) {
            const prev_ok = i == 0
                || (!isIdentChar(code[i - 1])
                    && (code[i - 1] != '.' || (i >= 2 && code[i - 2] == '.')));
            const next_ok = i + word.len == code.len || !isIdentChar(code[i + word.len]);
            if (prev_ok && next_ok) return true;
        }
    }
    return false;
}

pub fn blockContainsIdent(cg: *Codegen, block: BlockStmt, ident: []const u8): RaiiColError!bool {
    let vars = ManagedStringMap<bool>.init(cg.alloc);
    findReferencedVarsInBlock(cg.pool, cg.source, block, &vars)?;
    if (vars.contains(ident)) return true;
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Expr => |eid| {
                if (eid != NO_NODE) {
                    switch (cg.pool.getExpr(eid)) {
                        .Zig => |z| {
                            if (codeContainsWord(cg.astStrText(z.code), ident)) return true;
                        },
                        else => {},
                    }
                }
            },
            .Block => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
            .UnsafeBlock => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
            .ComptimeBlock => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
            .ArenaBlock => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
            .If => |iid| {
                const ifs = cg.pool.getIfStmt(iid);
                if (ifs.cons != NO_NODE) {
                    switch (cg.pool.getStmt(ifs.cons)) {
                        .Block => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
                        else => {},
                    }
                }
                if (ifs.alt != NO_NODE) {
                    switch (cg.pool.getStmt(ifs.alt)) {
                        .Block => |b| { if (blockContainsIdent(cg, b, ident)?) return true; },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    return false;
}

pub fn isBuiltinRuntimeStubFn(cg: *Codegen, f: Function): bool {
    const name = cg.astIdentText(f.ident);
    if (!std.mem.eql(u8, name, "print")
        && !std.mem.eql(u8, name, "spawn")
        && !std.mem.eql(u8, name, "join"))
    {
        return false;
    }
    const sids = cg.pool.getIdSlice(f.body.body);
    if (sids.len != 1) return false;
    let inner_expr: ExprId = NO_NODE;
    switch (cg.pool.getStmt(sids[0])) {
        .Expr => |e| { inner_expr = e; },
        .Return => |r| { inner_expr = r.arg; },
        else => return false,
    }
    if (inner_expr == NO_NODE) return false;
    switch (cg.pool.getExpr(inner_expr)) {
        .Await => |a| { inner_expr = a; },
        else => {},
    }
    if (inner_expr == NO_NODE) return false;
    let bname: []const u8 = "";
    switch (cg.pool.getExpr(inner_expr)) {
        .Builtin => |b| { bname = cg.astStrText(b.name); },
        .Call => |c| {
            if (c.callee != NO_NODE) {
                switch (cg.pool.getExpr(c.callee)) {
                    .Ident => |id| { bname = cg.astIdentText(id); },
                    else => return false,
                }
            }
        },
        else => return false,
    }
    if (std.mem.eql(u8, name, "print")) return std.mem.eql(u8, bname, "@print");
    if (std.mem.eql(u8, name, "spawn")) return std.mem.eql(u8, bname, "@task_spawn");
    if (std.mem.eql(u8, name, "join")) {
        return std.mem.eql(u8, bname, "@task_join") || std.mem.eql(u8, bname, "@yield_to_beam");
    }
    return false;
}

// ============================================================================
// C-ABI Type Classification (`actor.rs::is_c_abi_type` 1:1)
// ============================================================================

pub fn isCAbiType(cg: *Codegen, ty_id: TypeId, depth: usize): bool {
    if (depth > 8 || ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize, .F32, .F64, .Bool, .Void,
        .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .CStr, .CFn => return true,
        .BorrowType => |bt| {
            if (bt.inner == NO_NODE) return true;
            return switch (cg.pool.getType(bt.inner)) {
                .String, .Array, .SentinelSlice => false,
                else => true,
            };
        },
        .Optional => |inner| {
            if (inner == NO_NODE) return false;
            switch (cg.pool.getType(inner)) {
                .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .CStr, .CFn => return true,
                .BorrowType => |bt| {
                    if (bt.inner == NO_NODE) return true;
                    return switch (cg.pool.getType(bt.inner)) {
                        .String, .Array, .SentinelSlice => false,
                        else => true,
                    };
                },
                else => return false,
            }
        },
        .Aligned => |al| return isCAbiType(cg, al.inner, depth + 1),
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (ta_id := cg.type_aliases.get(sym)) {
                return isCAbiType(cg, cg.pool.getTypeAlias(ta_id).target_ty, depth + 1);
            }
            const dot_opt = std.mem.lastIndexOfScalar(u8, sym, '.');
            const leaf = if (dp := dot_opt) sym[dp + 1 ..] else sym;
            const en_opt = cg.enum_defs.get(sym) orelse cg.enum_defs.get(leaf);
            if (en_id := en_opt) {
                const en = cg.pool.getEnum(en_id);
                const vids = cg.pool.getIdSlice(en.variants);
                let has_val = false;
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = cg.pool.getEnumVariant(vids[vi]);
                    if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) return false;
                    if (v.value != NO_NODE) has_val = true;
                }
                if (en.tag_type != NO_NODE) return isCAbiType(cg, en.tag_type, depth + 1);
                return has_val;
            }
            const cls_opt = cg.class_defs.get(sym) orelse cg.class_defs.get(leaf);
            if (cid := cls_opt) {
                const metas = cg.pool.getIdSlice(cg.pool.getClass(cid).meta);
                let mi: usize = 0;
                while (mi < metas.len) : (mi += 1) {
                    const mn = cg.astIdentText(cg.pool.getMetaItem(metas[mi]).name);
                    if (std.mem.eql(u8, mn, "extern")
                        || std.mem.eql(u8, mn, "c")
                        || std.mem.eql(u8, mn, "fix")
                        || std.mem.eql(u8, mn, "packed"))
                    {
                        return true;
                    }
                }
                return false;
            }
            if (std.mem.eql(u8, sym, "u21")
                || std.mem.eql(u8, sym, "u24")
                || std.mem.eql(u8, sym, "anytype")
                || std.mem.eql(u8, sym, "type")
                || std.mem.eql(u8, sym, "Allocator"))
            {
                return false;
            }
            if (sym.len > 1 && (sym[0] == 'u' || sym[0] == 'i')) {
                const bits = std.fmt.parseInt(u32, sym[1..], 10) catch 0;
                if (bits > 0) {
                    return bits == 8 || bits == 16 || bits == 32 || bits == 64 || bits == 128;
                }
            }
            return true;
        },
        else => return false,
    }
}

// ============================================================================
// CPS State-Machine Detection (`blockNeedsStateMachine`)
// ============================================================================

pub fn blockNeedsStateMachine(cg: *Codegen, block: BlockStmt): bool {
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtNeedsStateMachine(cg, sids[i])) return true;
    }
    return false;
}

pub fn stmtNeedsStateMachine(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Spawn => return true,
        .Var => |vid| return exprNeedsStateMachine(cg, cg.pool.getVarDecl(vid).init_expr),
        .Expr => |e| return exprNeedsStateMachine(cg, e),
        .Return => |r| return exprNeedsStateMachine(cg, r.arg),
        .Block => |b| return blockNeedsStateMachine(cg, b),
        .UnsafeBlock => |b| return blockNeedsStateMachine(cg, b),
        .ArenaBlock => |b| return blockNeedsStateMachine(cg, b),
        .ComptimeBlock => |b| return blockNeedsStateMachine(cg, b),
        .Defer => |s| return stmtNeedsStateMachine(cg, s),
        .ErrDefer => |s| return stmtNeedsStateMachine(cg, s),
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            return exprNeedsStateMachine(cg, ifs.cond)
                || stmtNeedsStateMachine(cg, ifs.cons)
                || stmtNeedsStateMachine(cg, ifs.alt);
        },
        .While => |wid| {
            const ws = cg.pool.getWhileStmt(wid);
            return exprNeedsStateMachine(cg, ws.cond)
                || exprNeedsStateMachine(cg, ws.continue_expr)
                || stmtNeedsStateMachine(cg, ws.body);
        },
        .For => |fid| {
            const fs = cg.pool.getForStmt(fid);
            return exprNeedsStateMachine(cg, fs.expr) || stmtNeedsStateMachine(cg, fs.body);
        },
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            if (exprNeedsStateMachine(cg, m.disc)) return true;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (exprNeedsStateMachine(cg, arm.guard) || stmtNeedsStateMachine(cg, arm.body)) {
                    return true;
                }
            }
            return false;
        },
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            return blockNeedsStateMachine(cg, tc.try_block) || stmtNeedsStateMachine(cg, tc.catch_body);
        },
        else => return false,
    }
}

fn isActorIntrinsicCallName(sym: []const u8): bool {
    const names: [28]([]const u8) = [
        "spawn", "receive", "sleep", "send", "reply", "self_pid", "sender",
        "join", "select", "@spawn", "@receive", "@sleep", "@send", "@reply",
        "@self", "@sender", "@async_ffi", "@alloc",
        "listen", "accept", "connect", "read", "write", "fetch",
        "setTimeout", "serve", "readFile", "async_ffi",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (std.mem.eql(u8, sym, names[i])) return true;
    }
    return false;
}

pub fn exprNeedsStateMachine(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Await, .Spawn, .Receive => return true,
        .Ident => |id| {
            const s = cg.astIdentText(id);
            return std.mem.eql(u8, s, "@self")
                || std.mem.eql(u8, s, "@sender")
                || std.mem.eql(u8, s, "self_pid")
                || std.mem.eql(u8, s, "sender");
        },
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            if (isActorIntrinsicCallName(bn) || std.mem.eql(u8, bn, "self") || std.mem.eql(u8, bn, "alloc")) {
                return true;
            }
            const aids = cg.pool.getIdSlice(b.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (exprNeedsStateMachine(cg, aids[i])) return true;
            }
            return false;
        },
        .Call => |c| {
            if (c.callee != NO_NODE) {
                switch (cg.pool.getExpr(c.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (isActorIntrinsicCallName(sym)) return true;
                        if (fid := cg.fn_sigs.get(sym)) {
                            if (cg.pool.getFunc(fid).is_async) return true;
                        }
                    },
                    else => {},
                }
            }
            if (exprNeedsStateMachine(cg, c.callee)) return true;
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (exprNeedsStateMachine(cg, aids[i])) return true;
            }
            return false;
        },
        .Bin => |b| return exprNeedsStateMachine(cg, b.left) || exprNeedsStateMachine(cg, b.right),
        .Member => |mid| return exprNeedsStateMachine(cg, cg.pool.getMemberExpr(mid).obj),
        .OptMember => |mid| return exprNeedsStateMachine(cg, cg.pool.getMemberExpr(mid).obj),
        .OptCall => |c| return callArgsNeedSm(cg, c.callee, c.args),
        .New => |c| return callArgsNeedSm(cg, c.callee, c.args),
        .Index => |ix| return exprNeedsStateMachine(cg, ix.obj) || exprNeedsStateMachine(cg, ix.index),
        .Slice => |s| return exprNeedsStateMachine(cg, s.obj) || exprNeedsStateMachine(cg, s.start) || exprNeedsStateMachine(cg, s.end),
        .Array => |ir| return exprListNeedsSm(cg, ir),
        .ArrayRepeat => |ar| return exprNeedsStateMachine(cg, ar.val) || exprNeedsStateMachine(cg, ar.count),
        .Question => |e| return exprNeedsStateMachine(cg, e),
        .Unwrap => |e| return exprNeedsStateMachine(cg, e),
        .BitNot => |e| return exprNeedsStateMachine(cg, e),
        .Neg => |e| return exprNeedsStateMachine(cg, e),
        .Move => |e| return exprNeedsStateMachine(cg, e),
        .ErrWrap => |e| return exprNeedsStateMachine(cg, e),
        .BoxNew => |e| return exprNeedsStateMachine(cg, e),
        .Borrow => |b| return exprNeedsStateMachine(cg, b.expr),
        .Deref => |e| return exprNeedsStateMachine(cg, e),
        .ComptimeExpr => |e| return exprNeedsStateMachine(cg, e),
        .Cast => |c| return exprNeedsStateMachine(cg, c.expr),
        .Downcast => |dcid| return exprNeedsStateMachine(cg, cg.pool.getDowncastExpr(dcid).obj),
        .QuestionFallback => |qf| return exprNeedsStateMachine(cg, qf.expr) || exprNeedsStateMachine(cg, qf.fallback),
        .NullCoalesce => |nc| return exprNeedsStateMachine(cg, nc.left) || exprNeedsStateMachine(cg, nc.right),
        .Catch => |cid| {
            const ce = cg.pool.getCatchExpr(cid);
            return exprNeedsStateMachine(cg, ce.expr) || stmtNeedsStateMachine(cg, ce.body);
        },
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            return exprNeedsStateMachine(cg, i.cond) || exprNeedsStateMachine(cg, i.cons) || exprNeedsStateMachine(cg, i.alt);
        },
        .Unsafe => |b| return blockNeedsStateMachine(cg, b),
        .Arena => |b| return blockNeedsStateMachine(cg, b),
        .Comptime => |b| return blockNeedsStateMachine(cg, b),
        .LabeledBlock => |lbid| return blockNeedsStateMachine(cg, cg.pool.getLabeledBlock(lbid).block),
        .Break => |sp| return exprNeedsStateMachine(cg, sp.value),
        .LabeledBreak => |lbid| return exprNeedsStateMachine(cg, cg.pool.getLabeledBreak(lbid).value),
        .Template => |tid| return exprListNeedsSm(cg, cg.pool.getTemplate(tid).expressions),
        .Range => |r| return exprNeedsStateMachine(cg, r.start) || exprNeedsStateMachine(cg, r.end),
        else => return false,
    }
}

fn callArgsNeedSm(cg: *Codegen, callee: ExprId, args_r: IdRange): bool {
    if (exprNeedsStateMachine(cg, callee)) return true;
    return exprListNeedsSm(cg, args_r);
}

fn exprListNeedsSm(cg: *Codegen, range: IdRange): bool {
    const ids = cg.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (exprNeedsStateMachine(cg, ids[i])) return true;
    }
    return false;
}

// ============================================================================
// CPS Case Builder & Context Local Extraction
// ============================================================================

pub fn emitCurrentCase(cg: *Codegen): RaiiColError!void {
    let case_str = OwnedBytes.init(cg.alloc);
    let i: u32 = 0;
    while (i < cg.indent_level) : (i += 1) {
        case_str.appendSlice("    ")?;
    }
    case_str.appendFmt("{d} => {{\n", .{cg.pc_counter})?;
    const content = cg.current_case_content.asSlice();
    case_str.appendSlice(content)?;
    const trimmed = std.mem.trimEnd(u8, content, " \t\r\n");
    if (cg.is_state_machine
        && !std.mem.endsWith(u8, trimmed, "return;")
        && !std.mem.endsWith(u8, trimmed, "continue;")
        && !std.mem.endsWith(u8, trimmed, "return"))
    {
        let k: u32 = 0;
        while (k < cg.indent_level) : (k += 1) case_str.appendSlice("    ")?;
        if (cg.is_main) {
            case_str.appendSlice("    return;\n")?;
        } else if (cg.is_beam_mode) {
            case_str.appendSlice("    return beam.Beam.makeAtom(ctx.self.env.?, \"ok\");\n")?;
        } else {
            case_str.appendSlice("    if (ctx._parent) |__cp_parent| { schedule(ctx._parent_fn.?, __cp_parent); } return;\n")?;
        }
    }
    let m: u32 = 0;
    while (m < cg.indent_level) : (m += 1) case_str.appendSlice("    ")?;
    case_str.appendSlice("},\n")?;
    cg.cases.push(cg.internStr(case_str.asSlice())?)?;
    cg.current_case_content.clear();
}

pub fn nextState(cg: *Codegen): RaiiColError!u32 {
    emitCurrentCase(cg)?;
    cg.pc_counter += 1;
    return cg.pc_counter;
}

pub fn extractLocalsSimple(cg: *Codegen, block: BlockStmt): RaiiColError!void {
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Var => |vid| {
                const v = cg.pool.getVarDecl(vid);
                const zty = inferZigType(cg, v.ty, v.init_expr)?;
                if (v.pat != NO_NODE) {
                    switch (cg.pool.getPattern(v.pat)) {
                        .Ident => |id| {
                            const sym = cg.astIdentText(id);
                            if (!std.mem.eql(u8, sym, "_")) {
                                cg.setLocalZigType(sym, zty.asSlice())?;
                                if (v.ty != NO_NODE) {
                                    cg.setVarType(sym, v.ty)?;
                                } else if (v.init_expr != NO_NODE) {
                                    const inf = inferCpType(cg, v.init_expr)?;
                                    if (inf != NO_NODE) cg.setVarType(sym, inf)?;
                                }
                            }
                        },
                        else => {},
                    }
                }
            },
            .Block => |b| extractLocalsSimple(cg, b)?,
            .UnsafeBlock => |b| extractLocalsSimple(cg, b)?,
            .ArenaBlock => |b| extractLocalsSimple(cg, b)?,
            .If => |iid| {
                const ifs = cg.pool.getIfStmt(iid);
                if (ifs.cons != NO_NODE) {
                    switch (cg.pool.getStmt(ifs.cons)) {
                        .Block => |b| extractLocalsSimple(cg, b)?,
                        else => {},
                    }
                }
                if (ifs.alt != NO_NODE) {
                    switch (cg.pool.getStmt(ifs.alt)) {
                        .Block => |b| extractLocalsSimple(cg, b)?,
                        else => {},
                    }
                }
            },
            .While => |wid| {
                const ws = cg.pool.getWhileStmt(wid);
                if (ws.body != NO_NODE) {
                    switch (cg.pool.getStmt(ws.body)) {
                        .Block => |b| extractLocalsSimple(cg, b)?,
                        else => {},
                    }
                }
            },
            .For => |fid| {
                const fs = cg.pool.getForStmt(fid);
                if (fs.body != NO_NODE) {
                    switch (cg.pool.getStmt(fs.body)) {
                        .Block => |b| extractLocalsSimple(cg, b)?,
                        else => {},
                    }
                }
            },
            .TryCatch => |tcid| {
                const tc = cg.pool.getTryCatch(tcid);
                extractLocalsSimple(cg, tc.try_block)?;
            },
            else => {},
        }
    }
}

pub fn emitContextLocalFields(cg: *Codegen): RaiiColError!void {
    let i: usize = 0;
    while (i < cg.locals.slotCount()) : (i += 1) {
        if (!cg.locals.isOccupied(i)) continue;
        const name = cg.locals.keyAt(i);
        if (std.mem.eql(u8, name, "self") || std.mem.eql(u8, name, "this")) continue;
        const ty_str = cg.getLocalZigType(name) orelse "Message";
        const esc_name = escapeZigIdent(cg.alloc, name)?;
        let safe_ty = OwnedBytes.init(cg.alloc);
        if (std.mem.eql(u8, ty_str, "anytype")) {
            safe_ty.appendSlice("Message")?;
        } else if (ty_str.len > 0 && ty_str[0] == '!') {
            safe_ty.appendSlice("anyerror")?;
            safe_ty.appendSlice(ty_str)?;
        } else {
            safe_ty.appendSlice(ty_str)?;
        }
        const st = safe_ty.asSlice();
        let line = OwnedBytes.init(cg.alloc);
        if (std.mem.eql(u8, st, "[]const u8")) {
            line.appendFmt("{s}: []const u8 = &[_]u8{{}},", .{esc_name.asSlice()})?;
        } else if (std.mem.eql(u8, st, "i32") || std.mem.eql(u8, st, "u32")) {
            line.appendFmt("{s}: {s} = 0,", .{ esc_name.asSlice(), st })?;
        } else if (std.mem.eql(u8, st, "bool")) {
            line.appendFmt("{s}: bool = false,", .{esc_name.asSlice()})?;
        } else {
            line.appendFmt("{s}: {s} = undefined,", .{ esc_name.asSlice(), st })?;
        }
        cg.writeln(line.asSlice())?;
    }
}

// ============================================================================
// `fuzz "name" (data: []const u8) { ... }` Declaration Emission
// ============================================================================

pub fn emitFuzzDecl(cg: *Codegen, fz_id: FuzzDeclId): RaiiColError!void {
    const f = cg.pool.getFuzz(fz_id);
    const fname = cg.astStrText(f.name);
    const pname = cg.astStrText(f.param_name);

    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt("\ntest \"fuzz: {s}\" {{", .{fname})?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();
    cg.writeln("// --- CP Fuzz Engine Built-in Corpus & Mutation Driver ---")?;
    cg.writeln("const __corpus = [_][]const u8{")?;
    cg.indent();
    cg.writeln("\"\",")?;
    cg.writeln("\"\\x00\",")?;
    cg.writeln("\"{}\",")?;
    cg.writeln("\"[]\",")?;
    cg.writeln("\"\\\"\\\"\",")?;
    cg.writeln("\"null\",")?;
    cg.writeln("\"true\",")?;
    cg.writeln("\"false\",")?;
    cg.writeln("\"0\",")?;
    cg.writeln("\"-1\",")?;
    cg.writeln("\"999999999999999999\",")?;
    cg.writeln("\"3.141592653589793\",")?;
    cg.writeln("\"\\xff\\xfe\\xfd\\x80\\xc0\",")?;
    cg.writeln("\"\\r\\n\\r\\n\",")?;
    cg.writeln("\"{\\\"a\\\": 1, \\\"b\\\": [2, 3]}\",")?;
    cg.dedent();
    cg.writeln("};")?;

    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    const sids = cg.pool.getIdSlice(f.body.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        emitStmt(cg, sids[i])?;
    }
    let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    cg.current_case_content.pushStr(saved_case.asSlice())?;

    let seed_hdr = OwnedBytes.init(cg.alloc);
    seed_hdr.appendFmt("for (__corpus) |__{s}_seed| {{", .{pname})?;
    cg.writeln(seed_hdr.asSlice())?;
    cg.indent();
    let seed_bind = OwnedBytes.init(cg.alloc);
    seed_bind.appendFmt("const {s} = __{s}_seed;", .{ pname, pname })?;
    cg.writeln(seed_bind.asSlice())?;
    cg.output.pushStr(body_copy.asSlice())?;
    cg.dedent();
    cg.writeln("}")?;

    cg.writeln("var __prng = std.Random.DefaultPrng.init(0x1337cafe);")?;
    cg.writeln("const __rand = __prng.random();")?;
    cg.writeln("var __fuzz_buf: [256]u8 = undefined;")?;
    cg.writeln("var __iter: usize = 0;")?;
    cg.writeln("while (__iter < 100) : (__iter += 1) {")?;
    cg.indent();
    cg.writeln("const __len = __rand.intRangeAtMost(usize, 0, 256);")?;
    cg.writeln("__rand.bytes(__fuzz_buf[0..__len]);")?;
    let rand_bind = OwnedBytes.init(cg.alloc);
    rand_bind.appendFmt("const {s} = __fuzz_buf[0..__len];", .{pname})?;
    cg.writeln(rand_bind.asSlice())?;
    cg.output.pushStr(body_copy.asSlice())?;
    cg.dedent();
    cg.writeln("}")?;

    cg.dedent();
    cg.writeln("}")?;

    cg.fuzz_targets.push(CgFuzzTarget{
        name: cg.internStr(fname)?,
        param_ty: cg.internStr(pname)?,
        body: cg.internStr(body_copy.asSlice())?,
    })?;
}
