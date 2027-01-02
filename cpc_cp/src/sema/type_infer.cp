// cpc_cp/src/sema/type_infer.cp
// 1:1 lossless port of `cpc/src/sema/type_infer.rs`:
// Expression & variable type inference covering all 56 AST `Expr` variants:
// literals, identifiers + JS/CP globals, binary/assignment/shift/concat/repeat/pipe,
// calls + generic/comptime parameter substitution + JSON/Enum/split methods,
// `new`, slices, `?`/`catch`/`??`, objects/dicts/arrays/indexing, templates,
// `await`, borrows, builtins (`@as`, `@fma`, `@dot`, `@l2sq`, `@splitAtMut`, math),
// casts, deref, `match`, member access, `if` expressions with null-narrowing,
// labeled blocks, and `while` expressions.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, ExprId, StmtId, MemberExprId, FuncId, ParamId,
    BinaryOp, BinExpr, CallExpr, MemberExpr, Lit, VarDeclKind,
} from "../ast.cp";
import {
    SemaTypeId, NO_SEMA_TYPE, SemaIdRange, SemaStr, SemaField, SemaType, SemaBorrowType,
    TY_U8, TY_I8, TY_U16, TY_I16, TY_I32, TY_U32, TY_I64, TY_U64,
    TY_I128, TY_U128, TY_ISIZE, TY_USIZE, TY_F32, TY_F64,
    TY_BOOL, TY_STRING, TY_VOID, TY_ANY, TY_PID, TY_UNKNOWN, TY_CSTR, TY_AUTO, TY_NEVER,
} from "./types.cp";
import { Analyzer, SymbolKind, VarState } from "./state.cp";
import {
    emitUndefinedSymbol, emitTypeMismatch, emitConstAssignment, emitAwaitOutsideAsync,
} from "./diag.cp";
import {
    isIntType, evalConstIntExpr, typesEq, canCoerce, resolveType,
} from "./coerce.cp";
import { substituteGenericType } from "./coerce_ext.cp";
import { extractNotNullVars, extractIsNullVars } from "./safety.cp";
import { emitInvalidCast, emitNotAFunction } from "./safety_raii.cp";

// ============================================================================
// Public Entry Points
// ============================================================================

/// Infer expression type and emit diagnostics on semantic errors.
pub fn inferExprType(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId {
    return (inferExprMode(az, expr_id, true)?) orelse TY_UNKNOWN;
}

/// Speculatively infer expression type without emitting diagnostics (1:1 with `if let Ok(ty) = self.infer_type(...)`).
pub fn tryInferExprType(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId? {
    return inferExprMode(az, expr_id, false);
}

pub fn inferCallType(az: *Analyzer, call: CallExpr): RaiiColError!SemaTypeId {
    return (inferCallMode(az, call, true)?) orelse TY_UNKNOWN;
}

pub fn inferMemberType(az: *Analyzer, mem_id: MemberExprId): RaiiColError!SemaTypeId {
    return (inferMemberMode(az, mem_id, true)?) orelse TY_UNKNOWN;
}

pub fn inferBinType(az: *Analyzer, bin: BinExpr): RaiiColError!SemaTypeId {
    return (inferBinMode(az, bin, true)?) orelse TY_UNKNOWN;
}

// ============================================================================
// Identifier Classification Helpers
// ============================================================================

fn inStrList(sym: []const u8, list: []const ([]const u8)): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (std.mem.eql(u8, sym, list[i])) return true;
    }
    return false;
}

fn isBuiltinTypeOrIntrinsicIdent(sym: []const u8): bool {
    if (sym.len == 0) return false;
    if (sym[0] == '@' || std.mem.startsWith(u8, sym, "c_")) return true;
    if ((sym[0] == 'u' || sym[0] == 'i') && sym.len > 1) {
        let all_digits = true;
        let i: usize = 1;
        while (i < sym.len) : (i += 1) {
            if (sym[i] < '0' || sym[i] > '9') { all_digits = false; break; }
        }
        if (all_digits) return true;
    }
    const items: [28]([]const u8) = [
        "super", "Box", "Err", "err", "Error", "reflect", "unreachable",
        "usize", "isize", "f32", "f64", "bool", "void", "anytype", "anyopaque",
        "u8x16", "u8x32", "u8x64", "i16x8", "i16x16", "i32x4", "i32x8",
        "u32x4", "u32x8", "f32x4", "f32x8", "f32x16", "f64x2",
    ];
    return std.mem.eql(u8, sym, "f64x4") || inStrList(sym, &items);
}

fn isAmbientGlobalIdent(sym: []const u8): bool {
    const globals: [126]([]const u8) = [
        "this", "_", "setTimeout", "clearTimeout", "setInterval", "clearInterval",
        "encodeURIComponent", "decodeURIComponent", "encodeURI", "decodeURI",
        "Promise", "Uint8Array", "Int8Array", "Uint16Array", "Int16Array",
        "Uint32Array", "Int32Array", "Float32Array", "Float64Array",
        "ArrayBuffer", "DataView", "Buffer", "URL", "URLSearchParams",
        "TextEncoder", "TextDecoder", "AbortController", "RegExp",
        "Error", "TypeError", "RangeError", "SyntaxError",
        "Map", "Set", "WeakMap", "WeakSet", "JSON", "Math", "Date",
        "Object", "Array", "Number", "String", "Boolean", "Symbol",
        "Proxy", "BigInt", "fetch", "console", "process", "globalThis",
        "window", "document", "navigator", "performance", "crypto",
        "atob", "btoa", "structuredClone", "queueMicrotask",
        "parseInt", "parseFloat", "isNaN", "isFinite", "Infinity", "NaN", "undefined",
        "expect", "beforeEach", "afterEach", "beforeAll", "afterAll",
        "getComputedStyle", "URLPattern", "__filename", "__dirname",
        "require", "module", "exports", "Headers", "Request", "Response",
        "FormData", "Blob", "File", "WebSocket", "EventSource",
        "ReadableStream", "WritableStream", "TransformStream",
        "CustomEvent", "Event", "DOMParser", "MutationObserver",
        "ResizeObserver", "IntersectionObserver", "requestAnimationFrame",
        "cancelAnimationFrame", "localStorage", "sessionStorage", "location",
        "history", "screen", "devicePixelRatio", "alert", "confirm", "prompt",
        "XMLHttpRequest", "Worker", "SharedWorker", "ServiceWorker",
        "MessageChannel", "BroadcastChannel", "AbortSignal",
        "CompressionStream", "DecompressionStream", "TextDecoderStream",
        "TextEncoderStream", "Intl", "Reflect", "Atomics",
        "SharedArrayBuffer", "FinalizationRegistry", "WeakRef", "Function", "arguments",
    ];
    return inStrList(sym, &globals);
}

fn isDefinitelyNonInt(az: *Analyzer, ty: SemaTypeId, depth: u32): bool {
    if (depth > 8) return false;
    switch (az.ty_pool.get(ty)) {
        .BorrowType => |bt| return isDefinitelyNonInt(az, bt.inner, depth + 1),
        .Aligned => |al| return isDefinitelyNonInt(az, al.inner, depth + 1),
        .Conditional => |ct| return isDefinitelyNonInt(az, ct.then_ty, depth + 1) && isDefinitelyNonInt(az, ct.else_ty, depth + 1),
        .String, .Bool, .F32, .F64, .Void, .Slice, .FixedArray, .Map, .Dict, .Set,
        .Tuple, .Object, .Fn, .PID, .Optional, .ErrorUnion, .ResultType, .RawPtr,
        .ManyRawPtr, .CPtr, .SentinelPtr, .SentinelSlice, .CStr, .BoxDyn, .BareDyn, .Shared => return true,
        .Ref => |s| {
            if (isIntType(az, ty)) return false;
            const nm = az.ty_pool.strSlice(s);
            if (aliased := az.type_aliases.get(nm)) return isDefinitelyNonInt(az, aliased, depth + 1);
            return az.classes.contains(nm);
        },
        else => return false,
    }
}

fn isUntypedFloatExpr(az: *Analyzer, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    return switch (az.pool.getExpr(expr_id)) { .Lit => |lit| lit == .Float, .Neg => |inner| isUntypedFloatExpr(az, inner), else => false };
}

fn isNumLitExpr(az: *Analyzer, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (az.pool.getExpr(expr_id)) {
        .Lit => |lit| return lit == .Float || lit == .Int,
        .Neg => |inner| return inner != NO_NODE && switch (az.pool.getExpr(inner)) { .Lit => |lit| lit == .Float || lit == .Int, else => false },
        .Bin => |b| {
            if (b.op != BinaryOp.Sub || b.left == NO_NODE || b.right == NO_NODE) return false;
            const left_zero = switch (az.pool.getExpr(b.left)) {
                .Lit => |lit| switch (lit) { .Int => |n| n == 0, else => false },
                else => false,
            };
            const right_num = switch (az.pool.getExpr(b.right)) {
                .Lit => |lit| lit == .Float || lit == .Int,
                else => false,
            };
            return left_zero && right_num;
        },
        else => return false,
    }
}

pub fn exprAsTypeArg(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId? {
    if (expr_id == NO_NODE) return null;
    switch (az.pool.getExpr(expr_id)) {
        .Ident => |id| return az.ty_pool.typeFromName(az.pool.identText(az.source, id))?,
        .ReflectType => |rt| return az.astTypeToSemaType(rt.target_ty)?,
        .TypeVal => |tv| return az.astTypeToSemaType(tv.target_ty)?,
        .Question => |inner| {
            if (ity := exprAsTypeArg(az, inner)?) {
                return az.ty_pool.mkOptional(ity)?;
            }
            return null;
        },
        .Borrow => |b| {
            if (ity := exprAsTypeArg(az, b.expr)?) {
                return az.ty_pool.mkBorrow(ity, b.is_mut)?;
            }
            return null;
        },
        .Member => |mid| {
            const m = az.pool.getMemberExpr(mid);
            const prop = az.pool.identText(az.source, m.prop);
            if (prop.len > 0) {
                return az.ty_pool.typeFromName(prop)?;
            }
            return null;
        },
        else => return null,
    }
}

fn findBreakValueInBlockRange(az: *Analyzer, body: IdRange): ExprId {
    let i: usize = body.len as usize;
    while (i > 0) {
        i -= 1;
        const v = findBreakValueInStmt(az, az.pool.extra_ids.items[(body.start as usize) + i]);
        if (v != NO_NODE) return v;
    }
    return NO_NODE;
}

pub fn findBreakValueInStmt(az: *Analyzer, stmt_id: StmtId): ExprId {
    if (stmt_id == NO_NODE) return NO_NODE;
    return switch (az.pool.getStmt(stmt_id)) {
        .Expr => |eid| if (eid == NO_NODE) NO_NODE else switch (az.pool.getExpr(eid)) {
            .LabeledBreak => |lbid| az.pool.getLabeledBreak(lbid).value,
            .Break => |br| br.value,
            else => NO_NODE,
        },
        .If => |iid| {
            const s = az.pool.getIfStmt(iid);
            const cv = findBreakValueInStmt(az, s.cons);
            return if (cv != NO_NODE) cv else findBreakValueInStmt(az, s.alt);
        },
        .Block => |b| findBreakValueInBlockRange(az, b.body),
        .UnsafeBlock => |b| findBreakValueInBlockRange(az, b.body),
        .While => |wid| findBreakValueInStmt(az, az.pool.getWhileStmt(wid).body),
        else => NO_NODE,
    };
}

fn isConstVar(az: *Analyzer, nm: []const u8): bool {
    if (sym := az.lookup(nm)) {
        return switch (sym) {
            .Var => |vs| vs.kind == VarDeclKind.Const,
            else => false,
        };
    }
    return false;
}

fn narrowVarsInScope(az: *Analyzer, var_names: []const SemaStr, span: Span): RaiiColError!void {
    let i: usize = 0;
    while (i < var_names.len) : (i += 1) {
        const vn = az.ty_pool.strSlice(var_names[i]);
        if (sym := az.lookup(vn)) {
            switch (sym) {
                .Var => |vs| {
                    let updated = vs;
                    updated.ty = az.ty_pool.unwrapOptional(vs.ty)?;
                    az.define(vn, SymbolKind{ Var: updated }, span)?;
                },
                else => {},
            }
        }
    }
}

// ============================================================================
// Binary Expression Inference (`inferBinMode`)
// ============================================================================

fn inferBinMode(az: *Analyzer, bin: BinExpr, emit: bool): RaiiColError!SemaTypeId? {
    if (bin.op == BinaryOp.Pipe) {
        const pipe_var = az.pool.internStr("__pipe_mock")?;
        return inferExprMode(az, az.pool.transformPipelineRhs(bin.right, pipe_var)?, emit);
    }
    if ((bin.op == BinaryOp.LogicalOr || bin.op == BinaryOp.Concat) && bin.left != NO_NODE) {
        let rhs_stack = ManagedVec<ExprId>.init(az.alloc);
        rhs_stack.push(bin.right)?;
        let cur = bin.left;
        while (cur != NO_NODE) {
            switch (az.pool.getExpr(cur)) {
                .Bin => |lb| { if (lb.op != bin.op) break; rhs_stack.push(lb.right)?; cur = lb.left; },
                else => break,
            }
        }
        let acc = (inferExprMode(az, cur, emit)?) orelse return null;
        let k = rhs_stack.len;
        while (k > 0) {
            k -= 1;
            const rt = (inferExprMode(az, rhs_stack.items[k], emit)?) orelse return null;
            acc = if (bin.op == BinaryOp.LogicalOr)
                (if (rt != TY_BOOL && (acc == TY_ANY || acc == TY_UNKNOWN || az.ty_pool.get(acc) == .Optional || az.ty_pool.get(acc) == .Ref)) rt else TY_BOOL)
            else
                (if (acc == TY_STRING || rt == TY_STRING) TY_STRING else if (acc != TY_UNKNOWN) acc else rt);
        }
        return acc;
    }

    const left = (inferExprMode(az, bin.left, emit)?) orelse return null;
    let right: SemaTypeId = TY_UNKNOWN;
    if (bin.op == BinaryOp.LogicalAnd) {
        let not_null = ManagedVec<SemaStr>.init(az.alloc);
        extractNotNullVars(az, bin.left, &not_null)?;
        if (not_null.len > 0) {
            az.enterScope()?;
            narrowVarsInScope(az, not_null.asSlice(), bin.span)?;
            const r_opt = inferExprMode(az, bin.right, emit)?;
            az.exitScope();
            right = r_opt orelse return null;
        } else { right = (inferExprMode(az, bin.right, emit)?) orelse return null; }
    } else { right = (inferExprMode(az, bin.right, emit)?) orelse return null; }

    if (bin.op == BinaryOp.Assign) {
        if (bin.left != NO_NODE) {
            switch (az.pool.getExpr(bin.left)) {
                .Ident => |ident| {
                    const nm = az.pool.identText(az.source, ident);
                    if (std.mem.eql(u8, nm, "_")) return right;
                    if (isConstVar(az, nm)) { if (emit) emitConstAssignment(az, nm, bin.span)?; return null; }
                },
                .Index => |idx_e| {
                    if (idx_e.obj != NO_NODE) {
                        switch (az.pool.getExpr(idx_e.obj)) {
                            .Ident => |ident| {
                                const nm = az.pool.identText(az.source, ident);
                                if (isConstVar(az, nm)) { if (emit) emitConstAssignment(az, nm, bin.span)?; return null; }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }

        let assign_left = left;
        if (bin.left != NO_NODE) {
            switch (az.pool.getExpr(bin.left)) {
                .Borrow => |b| {
                    if (b.is_mut) {
                        switch (az.ty_pool.get(assign_left)) {
                            .BorrowType => |bt| { assign_left = bt.inner; },
                            else => {},
                        }
                        switch (az.ty_pool.get(resolveType(az, assign_left))) {
                            .RawPtr => |rp| {
                                assign_left = if (rp.depth > 1) az.ty_pool.mkRawPtr(rp.inner, rp.depth - 1)? else rp.inner;
                            },
                            .BorrowType => |bt| { assign_left = bt.inner; },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }

        if (!canCoerce(az, assign_left, right, bin.right)) {
            let can_assign_outer = false;
            if (bin.left != NO_NODE) {
                switch (az.pool.getExpr(bin.left)) {
                    .Ident => |ident| {
                        const nm = az.pool.identText(az.source, ident);
                        const cur_depth = az.currentScopeDepth();
                        let i: usize = az.scope_entries.len;
                        while (i > 0) {
                            i -= 1;
                            const entry = az.scope_entries.items[i];
                            if (entry.scope_depth >= cur_depth) continue;
                            if (std.mem.eql(u8, az.ty_pool.strSlice(entry.name), nm)) {
                                switch (entry.kind) {
                                    .Var => |vs| {
                                        if (vs.kind != VarDeclKind.Const && canCoerce(az, vs.ty, right, bin.right)) {
                                            can_assign_outer = true;
                                            break;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        }
                    },
                    else => {},
                }
            }
            const widen_i32_float = assign_left == TY_I32 && (right == TY_F32 || right == TY_F64)
                && bin.left != NO_NODE && az.pool.getExpr(bin.left) == .Ident;
            if (!can_assign_outer && !widen_i32_float) {
                if (emit) emitTypeMismatch(az, assign_left, right, bin.span)?;
                return null;
            }
            if (widen_i32_float) {
                switch (az.pool.getExpr(bin.left)) {
                    .Ident => |ident| {
                        if (entry := az.lookupEntryPtr(az.pool.identText(az.source, ident))) {
                            switch (entry.kind) {
                                .Var => |vs| {
                                    let updated = vs;
                                    updated.ty = right;
                                    entry.kind = SymbolKind{ Var: updated };
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
        }
        // Refine unknown/auto/any var type in current scope
        if (bin.left != NO_NODE) {
            switch (az.pool.getExpr(bin.left)) {
                .Ident => |ident| {
                    if (right != TY_UNKNOWN && right != TY_AUTO && right != TY_ANY) {
                        const nm = az.pool.identText(az.source, ident);
                        if (az.isDefinedInCurrentScope(nm)) {
                            if (entry := az.lookupEntryPtr(nm)) {
                                switch (entry.kind) {
                                    .Var => |vs| {
                                        if (vs.ty == TY_UNKNOWN || vs.ty == TY_AUTO || vs.ty == TY_ANY) {
                                            let updated = vs;
                                            updated.ty = right;
                                            entry.kind = SymbolKind{ Var: updated };
                                        }
                                    },
                                    else => {},
                                }
                            }
                        }
                    }
                },
                else => {},
            }
        }
        return assign_left;
    }

    if (bin.op == BinaryOp.Lt || bin.op == BinaryOp.LtEq || bin.op == BinaryOp.Gt
        || bin.op == BinaryOp.GtEq || bin.op == BinaryOp.NotEq || bin.op == BinaryOp.Eq)
    {
        return TY_BOOL;
    }
    if (bin.op == BinaryOp.LogicalOr) {
        const lt = az.ty_pool.get(left);
        if (right != TY_BOOL && (left == TY_ANY || left == TY_UNKNOWN || lt == .Optional || lt == .Ref)) {
            return right;
        }
        return TY_BOOL;
    }
    if (bin.op == BinaryOp.LogicalAnd) return TY_BOOL;
    if (bin.op == BinaryOp.Add && (left == TY_STRING || right == TY_STRING)) return TY_STRING;
    if (bin.op == BinaryOp.Concat) {
        if (left == TY_STRING || right == TY_STRING) return TY_STRING;
        if (left != TY_UNKNOWN) return left;
        return right;
    }
    if (bin.op == BinaryOp.Repeat) {
        if (left == TY_STRING) return TY_STRING;
        switch (az.ty_pool.get(left)) {
            .FixedArray => |fa| {
                if (fa.size_kind == .Literal && bin.right != NO_NODE) {
                    switch (az.pool.getExpr(bin.right)) {
                        .Lit => |lit| {
                            switch (lit) {
                                .Int => |n| {
                                    if (n >= 0 && n <= 1000000000) {
                                        return az.ty_pool.mkFixedArrayLit(fa.elem, fa.size_lit *| (n as usize))?;
                                    }
                                },
                                else => {},
                            }
                        },
                        else => {},
                    }
                }
                return left;
            },
            else => return if (left != TY_UNKNOWN) left else TY_UNKNOWN,
        }
    }
    if (bin.op == BinaryOp.Shl || bin.op == BinaryOp.Shr || bin.op == BinaryOp.SaturatingShl) {
        if (isDefinitelyNonInt(az, left, 0)) {
            if (emit) emitTypeMismatch(az, TY_I64, left, bin.span)?;
            return null;
        }
        if (isDefinitelyNonInt(az, right, 0)) {
            if (emit) emitTypeMismatch(az, TY_USIZE, right, bin.span)?;
            return null;
        }
        return left;
    }

    if (bin.op == BinaryOp.Add || bin.op == BinaryOp.Sub) {
        if (az.ty_pool.get(left) == .RawPtr || az.ty_pool.get(right) == .RawPtr) {
            if (emit) {
                * = az.emitDiag(
                    "E0213",
                    "Cannot perform pointer arithmetic on single-item pointer '*T!'; use '[*]T!' instead",
                    bin.span,
                    "single-item raw pointers do not support pointer arithmetic.",
                    "convert to a many-item raw pointer '[*]T!' before performing pointer arithmetic.",
                    "",
                )?;
            }
            return null;
        }
    }

    if (!typesEq(az, left, right) && !canCoerce(az, left, right, bin.right) && !canCoerce(az, right, left, bin.left)) {
        if (emit) emitTypeMismatch(az, left, right, bin.span)?;
        return null;
    }

    const left_untyped_int = evalConstIntExpr(az, bin.left) != null;
    const left_untyped_flt = isUntypedFloatExpr(az, bin.left);
    const right_untyped_int = evalConstIntExpr(az, bin.right) != null;
    const right_untyped_flt = isUntypedFloatExpr(az, bin.right);
    if (left_untyped_int && isIntType(az, right) && right != TY_I32) return right;
    if ((left_untyped_flt || left_untyped_int) && (right == TY_F32 || right == TY_F64)) return right;
    if ((left_untyped_flt || left_untyped_int) && (right == TY_ANY || right == TY_UNKNOWN)) return TY_ANY;
    if (left == TY_F32 && right == TY_F64) return TY_F64;
    if ((left == TY_ANY || left == TY_UNKNOWN) && right != TY_ANY && right != TY_UNKNOWN && !right_untyped_int && !right_untyped_flt) {
        return right;
    }
    return left;
}

// ============================================================================
// Call Expression Inference (`inferCallMode`)
// ============================================================================

fn substituteClassGenerics(
    az: *Analyzer,
    cls_gparams: IdRange,
    cls_targs: SemaIdRange,
    ret_ty: SemaTypeId,
): RaiiColError!SemaTypeId {
    if (cls_gparams.len == 0 || cls_targs.isEmpty() || ret_ty == NO_SEMA_TYPE) return ret_ty;
    let sub_names = ManagedVec<[]const u8>.init(az.alloc);
    let sub_types = ManagedVec<SemaTypeId>.init(az.alloc);
    const gids = az.pool.getIdSlice(cls_gparams);
    const targs = az.ty_pool.getTypeList(cls_targs);
    let gi: usize = 0;
    while (gi < gids.len && gi < targs.len) : (gi += 1) {
        switch (az.pool.getGenericParam(gids[gi])) {
            .Type => |gt| {
                sub_names.push(az.pool.identText(az.source, gt.ident))?;
                sub_types.push(targs[gi])?;
            },
            else => {},
        }
    }
    if (sub_names.len > 0) {
        return substituteGenericType(az, ret_ty, sub_names.asSlice(), sub_types.asSlice())?;
    }
    return ret_ty;
}

fn substituteFuncCallReturn(
    az: *Analyzer,
    fn_id: FuncId,
    ret_ty: SemaTypeId,
    args: []const ExprId,
    skip_receiver: bool,
): RaiiColError!SemaTypeId {
    if (fn_id == NO_NODE || ret_ty == NO_SEMA_TYPE) return ret_ty;
    const fdecl = az.pool.getFunc(fn_id);
    const raw_pids = az.pool.getIdSlice(fdecl.params);
    let eff_pids = ManagedVec<ParamId>.init(az.alloc);
    let ri: usize = 0;
    while (ri < raw_pids.len) : (ri += 1) {
        const pid = raw_pids[ri];
        if (skip_receiver) {
            const pnm = az.pool.identText(az.source, az.pool.getParam(pid).ident);
            if (std.mem.eql(u8, pnm, "_") || std.mem.eql(u8, pnm, "this") || std.mem.eql(u8, pnm, "self")) {
                continue;
            }
        }
        eff_pids.push(pid)?;
    }
    const pids = eff_pids.asSlice();

    let sub_names = ManagedVec<[]const u8>.init(az.alloc);
    let sub_types = ManagedVec<SemaTypeId>.init(az.alloc);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = az.pool.getParam(pids[pi]);
        if (p.is_comptime && p.ty != NO_NODE) {
            switch (az.pool.getType(p.ty)) {
                .Ref => |ptid| {
                    if (std.mem.eql(u8, az.pool.identText(az.source, ptid), "type") && pi < args.len) {
                        if (aty := exprAsTypeArg(az, args[pi])?) {
                            sub_names.push(az.pool.identText(az.source, p.ident))?;
                            sub_types.push(aty)?;
                        }
                    }
                },
                else => {},
            }
        }
    }
    if (fdecl.generic_params.len > 0) {
        let gp_set = ManagedStringMap<u8>.init(az.alloc);
        const gids = az.pool.getIdSlice(fdecl.generic_params);
        const has_explicit_targs = args.len >= gids.len + pids.len;
        let gi: usize = 0;
        while (gi < gids.len) : (gi += 1) {
            switch (az.pool.getGenericParam(gids[gi])) {
                .Type => |gt| {
                    const gname = az.pool.identText(az.source, gt.ident);
                    gp_set.put(gname, 1)?;
                    if (has_explicit_targs) {
                        if (aty := exprAsTypeArg(az, args[gi])?) {
                            sub_names.push(gname)?;
                            sub_types.push(aty)?;
                        }
                    }
                },
                else => {},
            }
        }
        if (!has_explicit_targs) {
            let pj: usize = 0;
            while (pj < pids.len) : (pj += 1) {
                const p = az.pool.getParam(pids[pj]);
                if (p.ty != NO_NODE && pj < args.len) {
                    switch (az.pool.getType(p.ty)) {
                        .Ref => |pid| {
                            const pnm = az.pool.identText(az.source, pid);
                            if (gp_set.contains(pnm)) {
                                if (aty := tryInferExprType(az, args[pj])?) {
                                    sub_names.push(pnm)?;
                                    sub_types.push(aty)?;
                                }
                            }
                        },
                        else => {},
                    }
                }
            }
        }
    }
    if (sub_names.len > 0) {
        return substituteGenericType(az, ret_ty, sub_names.asSlice(), sub_types.asSlice())?;
    }
    return ret_ty;
}

fn inferCallMode(az: *Analyzer, call: CallExpr, emit: bool): RaiiColError!SemaTypeId? {
    if (call.callee == NO_NODE) return TY_ANY;
    const args = az.pool.getIdSlice(call.args);

    switch (az.pool.getExpr(call.callee)) {
        .Ident => |fid| {
            const fname = az.pool.identText(az.source, fid);
            if ((std.mem.eql(u8, fname, "num") || std.mem.eql(u8, fname, "Number")) && az.lookup(fname) == null) {
                if (emit) {
                    emitInvalidCast(
                        az,
                        "CP does not support 'num()' or 'Number()'. CP is strongly typed: use specific numeric types like i32(x), u32(x), usize(x), or f64(x).",
                        call.span,
                    )?;
                }
                return null;
            }
            if (std.mem.eql(u8, fname, "join") || std.mem.eql(u8, fname, "@task_join")) {
                let elems = ManagedVec<SemaTypeId>.init(az.alloc);
                let i: usize = 0;
                while (i < args.len) : (i += 1) { elems.push(TY_ANY)?; }
                return az.ty_pool.mkTuple(elems.asSlice())?;
            }
            if (std.mem.eql(u8, fname, "spawn") || std.mem.eql(u8, fname, "@task_spawn") || std.mem.eql(u8, fname, "@task_spawn_cpu")) {
                return az.ty_pool.mkRef("Task")?;
            }
            if (std.mem.eql(u8, fname, "@alloc")) return az.ty_pool.mkManyRawPtr(TY_U8)?;

            if (sym := az.lookup(fname)) {
                switch (sym) {
                    .Func => |fidx| {
                        const sig = az.func_sigs.items[fidx as usize];
                        if (sig.ret != NO_SEMA_TYPE) {
                            if (sig.func_id != NO_NODE) {
                                return substituteFuncCallReturn(az, sig.func_id, sig.ret, args, false)?;
                            }
                            return sig.ret;
                        }
                    },
                    .Enum => return az.ty_pool.mkRef(fname)?,
                    else => {},
                }
            }

            if (std.mem.eql(u8, fname, "String")) return TY_STRING;
            const prim_casts: [16]([]const u8) = [
                "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64",
                "i128", "u128", "isize", "usize", "f32", "f64", "bool", "string",
            ];
            if (inStrList(fname, &prim_casts)) return az.ty_pool.typeFromName(fname)?;
        },
        .Member => |mid| {
            const mem = az.pool.getMemberExpr(mid);
            const prop = az.pool.identText(az.source, mem.prop);
            if (std.mem.eql(u8, prop, "toString") && args.len == 0) return TY_STRING;
            if (std.mem.eql(u8, prop, "split") && args.len == 1) {
                let arg_is_int = false;
                if (args[0] != NO_NODE) {
                    switch (az.pool.getExpr(args[0])) {
                        .Lit => |lit| { arg_is_int = lit == .Int; },
                        else => {
                            if (at := tryInferExprType(az, args[0])?) arg_is_int = isIntType(az, at);
                        },
                    }
                }
                if (arg_is_int) {
                    if (oty := tryInferExprType(az, mem.obj)?) {
                        let cur = oty;
                        let is_const = false;
                        let is_fixed_arr = false;
                        let elem_opt: SemaTypeId? = null;
                        let depth: usize = 0;
                        while (depth < 16) : (depth += 1) {
                            switch (az.ty_pool.get(cur)) {
                                .BorrowType => |bt| { if (!bt.is_mut) is_const = true; cur = bt.inner; },
                                .RawPtr => |rp| { if (rp.depth == 1) cur = rp.inner else break; },
                                .Slice => |elem| { elem_opt = elem; break; },
                                .FixedArray => |fa| { is_fixed_arr = true; elem_opt = fa.elem; break; },
                                else => break,
                            }
                        }
                        if (elem := elem_opt) {
                            if (is_fixed_arr && !is_const && mem.obj != NO_NODE) {
                                switch (az.pool.getExpr(mem.obj)) {
                                    .Ident => |oid| {
                                        if (sym := az.lookup(az.pool.identText(az.source, oid))) {
                                            switch (sym) {
                                                .Var => |vs| { if (vs.kind == VarDeclKind.Const) is_const = true; },
                                                else => {},
                                            }
                                        }
                                    },
                                    else => {},
                                }
                            }
                            const sl_raw = az.ty_pool.mkSlice(elem)?;
                            const sl_ty = if (is_const) az.ty_pool.mkBorrow(sl_raw, false)? else sl_raw;
                            const pair: [2]SemaTypeId = [ sl_ty, sl_ty ];
                            return az.ty_pool.mkTuple(&pair)?;
                        }
                    }
                }
            }
            if (mem.obj != NO_NODE) {
                switch (az.pool.getExpr(mem.obj)) {
                    .Ident => |oid| {
                        const oname = az.pool.identText(az.source, oid);
                        if ((std.mem.eql(u8, oname, "string") || std.mem.eql(u8, oname, "String")) && std.mem.eql(u8, prop, "from")) {
                            return TY_STRING;
                        }
                        if (std.mem.eql(u8, oname, "reflect")
                            && (std.mem.eql(u8, prop, "hasMethod") || std.mem.eql(u8, prop, "hasField") || std.mem.eql(u8, prop, "has")))
                        {
                            return TY_BOOL;
                        }
                        if (eidx := az.enums.get(oname)) {
                            const einfo = az.enum_infos.items[eidx as usize];
                            if (einfo.enum_id != NO_NODE) {
                                const en = az.pool.getEnum(einfo.enum_id);
                                const mids = az.pool.getIdSlice(en.methods);
                                let mi: usize = 0;
                                while (mi < mids.len) : (mi += 1) {
                                    const m = az.pool.getFunc(mids[mi]);
                                    if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                        const rty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else TY_VOID;
                                        return substituteFuncCallReturn(az, mids[mi], rty, args, true)?;
                                    }
                                }
                            }
                            if (std.mem.eql(u8, prop, "fromName") || std.mem.eql(u8, prop, "fromString") || std.mem.eql(u8, prop, "get")) {
                                return az.ty_pool.mkOptional(az.ty_pool.mkRef(oname)?)?;
                            }
                            if (std.mem.eql(u8, prop, "has")) return TY_BOOL;
                        }
                        if (std.mem.eql(u8, oname, "spawn") && std.mem.eql(u8, prop, "cpu")) {
                            return az.ty_pool.mkRef("Task")?;
                        }
                        if (std.mem.eql(u8, oname, "JSON")) {
                            if (std.mem.eql(u8, prop, "stringify") || std.mem.eql(u8, prop, "encode")) return TY_STRING;
                            if (std.mem.eql(u8, prop, "parse") || std.mem.eql(u8, prop, "decode")) {
                                if (args.len > 0 && args[0] != NO_NODE) {
                                    switch (az.pool.getExpr(args[0])) {
                                        .TypeVal => |tv| return az.ty_pool.mkErrorUnion(az.astTypeToSemaType(tv.target_ty)?)?,
                                        .Ident => |tid| {
                                            const tnm = az.pool.identText(az.source, tid);
                                            const is_ty = (tnm.len > 0 && tnm[0] >= 'A' && tnm[0] <= 'Z')
                                                || az.classes.contains(tnm) || az.enums.contains(tnm)
                                                || std.mem.eql(u8, tnm, "i32") || std.mem.eql(u8, tnm, "i64")
                                                || std.mem.eql(u8, tnm, "u32") || std.mem.eql(u8, tnm, "u64")
                                                || std.mem.eql(u8, tnm, "f64") || std.mem.eql(u8, tnm, "bool")
                                                || std.mem.eql(u8, tnm, "string");
                                            if (is_ty) return az.ty_pool.mkErrorUnion(az.ty_pool.typeFromName(tnm)?)?;
                                        },
                                        else => {},
                                    }
                                }
                                return az.ty_pool.mkErrorUnion(TY_ANY)?;
                            }
                        }
                    },
                    else => {},
                }

                // Resolve static/instance methods on Class/Struct/Enum (same-file & cross-module)
                // so `comptime T: type` and generic type parameters substitute into the return type.
                if (obj_ty := tryInferExprType(az, mem.obj)?) {
                    let base_ty = obj_ty;
                    let adepth: usize = 0;
                    while (adepth < 16) : (adepth += 1) {
                        switch (az.ty_pool.get(base_ty)) {
                            .BorrowType => |bt| { base_ty = bt.inner; },
                            .RawPtr => |rp| { base_ty = rp.inner; },
                            .Ref => |s| {
                                if (target := az.type_aliases.get(az.ty_pool.strSlice(s))) {
                                    base_ty = target;
                                    continue;
                                }
                                break;
                            },
                            else => break,
                        }
                    }
                    let target_cls_name: []const u8 = "";
                    let cls_type_args = SemaIdRange.empty();
                    switch (az.ty_pool.get(base_ty)) {
                        .Ref => |s| { target_cls_name = az.ty_pool.strSlice(s); },
                        .GenericInstance => |gi| {
                            target_cls_name = az.ty_pool.strSlice(gi.name);
                            cls_type_args = gi.type_args;
                        },
                        else => {},
                    }
                    if (target_cls_name.len > 0) {
                        if (eidx := az.enums.get(target_cls_name)) {
                            const einfo = az.enum_infos.items[eidx as usize];
                            if (einfo.enum_id != NO_NODE) {
                                const en = az.pool.getEnum(einfo.enum_id);
                                const emids = az.pool.getIdSlice(en.methods);
                                let emi: usize = 0;
                                while (emi < emids.len) : (emi += 1) {
                                    const em = az.pool.getFunc(emids[emi]);
                                    if (std.mem.eql(u8, az.pool.identText(az.source, em.ident), prop)) {
                                        const rty = if (em.return_type != NO_NODE) az.astTypeToSemaType(em.return_type)? else TY_VOID;
                                        return substituteFuncCallReturn(az, emids[emi], rty, args, true)?;
                                    }
                                }
                            }
                        }
                        let cur_cls = target_cls_name;
                        let hops: usize = 0;
                        while (hops < 32 && cur_cls.len > 0) : (hops += 1) {
                            if (cidx := az.classes.get(cur_cls)) {
                                const info = az.class_infos.items[cidx as usize];
                                if (info.class_id != NO_NODE) {
                                    const cls = az.pool.getClass(info.class_id);
                                    const mids = az.pool.getIdSlice(cls.methods);
                                    let mi: usize = 0;
                                    while (mi < mids.len) : (mi += 1) {
                                        const m = az.pool.getFunc(mids[mi]);
                                        if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                            let rty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else TY_VOID;
                                            if (hops == 0 && !cls_type_args.isEmpty() && cls.generic_params.len > 0) {
                                                rty = substituteClassGenerics(az, cls.generic_params, cls_type_args, rty)?;
                                            }
                                            return substituteFuncCallReturn(az, mids[mi], rty, args, true)?;
                                        }
                                    }
                                }
                                cur_cls = if (!info.extends.isEmpty()) az.ty_pool.strSlice(info.extends) else "";
                            } else {
                                break;
                            }
                        }
                    }
                }
            }
        },
        else => {},
    }

    let callee_ty = (inferExprMode(az, call.callee, emit)?) orelse return null;
    let alias_depth: usize = 0;
    while (alias_depth < 16) : (alias_depth += 1) {
        switch (az.ty_pool.get(callee_ty)) {
            .Ref => |s| {
                const nm = az.ty_pool.strSlice(s);
                if (target := az.type_aliases.get(nm)) {
                    callee_ty = target;
                    continue;
                }
                if (az.isOpaqueImportedType(nm)) {
                    callee_ty = TY_ANY;
                    break;
                }
                break;
            },
            .RawPtr => |rp| { callee_ty = rp.inner; continue; },
            .BorrowType => |bt| { callee_ty = bt.inner; continue; },
            else => break,
        }
    }

    switch (az.ty_pool.get(callee_ty)) {
        .Fn => |ft| {
            switch (az.ty_pool.get(ft.ret)) {
                .Ref => |rs| {
                    const rname = az.ty_pool.strSlice(rs);
                    const p_tys = az.ty_pool.getTypeList(ft.params);
                    let idx: usize = 0;
                    while (idx < p_tys.len && idx < args.len) : (idx += 1) {
                        const stripped = az.ty_pool.stripBorrow(p_tys[idx]);
                        switch (az.ty_pool.get(stripped)) {
                            .Ref => |ps| {
                                if (std.mem.eql(u8, az.ty_pool.strSlice(ps), rname)) {
                                    if (arg_ty := tryInferExprType(az, args[idx])?) {
                                        switch (az.pool.getExpr(call.callee)) {
                                            .Ident => |cid| {
                                                if (std.mem.eql(u8, az.pool.identText(az.source, cid), "race")) {
                                                    switch (az.ty_pool.get(arg_ty)) {
                                                        .Tuple => |tr| {
                                                            const els = az.ty_pool.getTypeList(tr);
                                                            if (els.len > 0) return els[0];
                                                        },
                                                        .Slice => |inner| return inner,
                                                        else => {},
                                                    }
                                                }
                                            },
                                            else => {},
                                        }
                                        return arg_ty;
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
            return ft.ret;
        },
        .Any, .Auto, .Unknown => return TY_ANY,
        .Object => |orng| { if (orng.len == 0) return TY_ANY; },
        else => {},
    }
    if (emit) emitNotAFunction(az, call.span)?;
    return null;
}

// ============================================================================
// Member Expression Inference (`inferMemberMode`)
// ============================================================================

fn inferMemberMode(az: *Analyzer, mem_id: MemberExprId, emit: bool): RaiiColError!SemaTypeId? {
    * = emit;
    const mem = az.pool.getMemberExpr(mem_id);
    const prop = az.pool.identText(az.source, mem.prop);
    if (std.mem.eql(u8, prop, "toString")) {
        return az.ty_pool.mkFn(&.{}, TY_STRING, false, false)?;
    }
    if (mem.obj != NO_NODE) {
        switch (az.pool.getExpr(mem.obj)) {
            .Ident => |id| {
                const nm = az.pool.identText(az.source, id);
                if (eidx := az.enums.get(nm)) {
                    const einfo = az.enum_infos.items[eidx as usize];
                    if (einfo.enum_id != NO_NODE) {
                        const en = az.pool.getEnum(einfo.enum_id);
                        const mids = az.pool.getIdSlice(en.methods);
                        let i: usize = 0;
                        while (i < mids.len) : (i += 1) {
                            const m = az.pool.getFunc(mids[i]);
                            if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                const pids = az.pool.getIdSlice(m.params);
                                let ptys = ManagedVec<SemaTypeId>.init(az.alloc);
                                let pi: usize = 0;
                                while (pi < pids.len) : (pi += 1) {
                                    ptys.push(az.astTypeToSemaType(az.pool.getParam(pids[pi]).ty)?)?;
                                }
                                const rty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else TY_VOID;
                                return az.ty_pool.mkFn(ptys.asSlice(), rty, false, m.is_async)?;
                            }
                        }
                    }
                    return az.ty_pool.mkRef(nm)?;
                }
            },
            else => {},
        }
    }

    if (obj_ty := tryInferExprType(az, mem.obj)?) {
        const base_ty = switch (az.ty_pool.get(obj_ty)) {
            .BorrowType => |bt| bt.inner,
            .RawPtr => |rp| rp.inner,
            else => obj_ty,
        };
        switch (az.ty_pool.get(base_ty)) {
            .Ref => |s| {
                const rname = az.ty_pool.strSlice(s);
                if (az.enums.contains(rname)) {
                    if (std.mem.eql(u8, prop, "name")) return TY_STRING;
                    if (std.mem.eql(u8, prop, "value")) return TY_I32;
                }
                let cur_cls: []const u8 = rname;
                let hops: usize = 0;
                while (hops < 32 && cur_cls.len > 0) : (hops += 1) {
                    if (cidx := az.classes.get(cur_cls)) {
                        const info = az.class_infos.items[cidx as usize];
                        const flds = az.ty_pool.getFieldList(info.fields);
                        let fi: usize = 0;
                        while (fi < flds.len) : (fi += 1) {
                            if (std.mem.eql(u8, az.ty_pool.strSlice(flds[fi].name), prop)) {
                                return flds[fi].ty;
                            }
                        }
                        if (info.class_id != NO_NODE) {
                            const cls = az.pool.getClass(info.class_id);
                            const mids = az.pool.getIdSlice(cls.methods);
                            let mi: usize = 0;
                            while (mi < mids.len) : (mi += 1) {
                                const m = az.pool.getFunc(mids[mi]);
                                if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                    const pids = az.pool.getIdSlice(m.params);
                                    let ptys = ManagedVec<SemaTypeId>.init(az.alloc);
                                    let pi: usize = 0;
                                    while (pi < pids.len) : (pi += 1) {
                                        const p = az.pool.getParam(pids[pi]);
                                        const pnm = az.pool.identText(az.source, p.ident);
                                        if (std.mem.eql(u8, pnm, "_") || std.mem.eql(u8, pnm, "this") || std.mem.eql(u8, pnm, "self")) continue;
                                        ptys.push(az.astTypeToSemaType(p.ty)?)?;
                                    }
                                    const rty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else TY_VOID;
                                    return az.ty_pool.mkFn(ptys.asSlice(), rty, false, m.is_async)?;
                                }
                            }
                        }
                        cur_cls = if (!info.extends.isEmpty()) az.ty_pool.strSlice(info.extends) else "";
                    } else {
                        break;
                    }
                }
            },
            .Object => |orng| {
                const flds = az.ty_pool.getFieldList(orng);
                let fi: usize = 0;
                while (fi < flds.len) : (fi += 1) {
                    if (std.mem.eql(u8, az.ty_pool.strSlice(flds[fi].name), prop)) return flds[fi].ty;
                }
            },
            .Tuple => |tr| {
                if (std.mem.eql(u8, prop, "len") || std.mem.eql(u8, prop, "length")) return TY_USIZE;
                const idx = std.fmt.parseInt(usize, prop, 10) catch return TY_ANY;
                const elems = az.ty_pool.getTypeList(tr);
                if (idx < elems.len) return elems[idx];
            },
            .String, .CStr, .Slice, .FixedArray, .SentinelSlice, .SentinelPtr => {
                if (std.mem.eql(u8, prop, "len") || std.mem.eql(u8, prop, "length")) return TY_USIZE;
            },
            else => {},
        }
    }
    return TY_ANY;
}

// ============================================================================
// Core Expression Inference Dispatcher (`inferExprMode`)
// ============================================================================

fn inferExprMode(az: *Analyzer, expr_id: ExprId, emit: bool): RaiiColError!SemaTypeId? {
    if (expr_id == NO_NODE) return TY_ANY;
    switch (az.pool.getExpr(expr_id)) {
        .Lit => |lit| {
            return switch (lit) {
                .Int => TY_I32,
                .Float => TY_F32,
                .Bool => TY_BOOL,
                .Str => TY_STRING,
                .Null => az.ty_pool.mkOptional(TY_UNKNOWN)?,
                .Undefined => TY_ANY,
            };
        },
        .Ident => |ident| {
            const sym = az.pool.identText(az.source, ident);
            if (std.mem.eql(u8, sym, "true") || std.mem.eql(u8, sym, "false")) return TY_BOOL;
            if (std.mem.eql(u8, sym, "null")) return az.ty_pool.mkOptional(TY_UNKNOWN)?;
            if (std.mem.eql(u8, sym, "@build_profile")) return TY_STRING;
            if (isBuiltinTypeOrIntrinsicIdent(sym)) return TY_ANY;
            if (found := az.lookup(sym)) {
                return switch (found) {
                    .Var => |vs| vs.ty,
                    .Func => |fidx| {
                        const sig = az.func_sigs.items[fidx as usize];
                        const rty = if (sig.ret != NO_SEMA_TYPE) sig.ret else TY_ANY;
                        return az.ty_pool.mkFn(az.ty_pool.getTypeList(sig.params), rty, false, sig.is_async)?;
                    },
                    .Class => |cidx| az.ty_pool.mkRef(az.ty_pool.strSlice(az.class_infos.items[cidx as usize].name))?,
                    .Trait => |tidx| az.ty_pool.mkRef(az.ty_pool.strSlice(az.trait_infos.items[tidx as usize].name))?,
                    .Enum => |eidx| az.ty_pool.mkRef(az.ty_pool.strSlice(az.enum_infos.items[eidx as usize].name))?,
                };
            }
            if (isAmbientGlobalIdent(sym)) return TY_ANY;
            if (emit) emitUndefinedSymbol(az, sym, ident.span)?;
            return null;
        },
        .Bin => |bin| return inferBinMode(az, bin, emit),
        .Call => |call| return inferCallMode(az, call, emit),
        .OptCall, .OptMember => return az.ty_pool.mkOptional(TY_ANY)?,
        .New => |call| {
            if (call.callee != NO_NODE) {
                switch (az.pool.getExpr(call.callee)) {
                    .Ident => |ident| {
                        const nm = az.pool.identText(az.source, ident);
                        const base = if (lt := std.mem.indexOfScalar(u8, nm, '<')) nm[0..lt] else nm;
                        if (az.classes.contains(base) || std.mem.eql(u8, nm, "Error") || az.lookup(base) != null) {
                            return az.ty_pool.mkRef(nm)?;
                        }
                        if (emit) emitUndefinedSymbol(az, base, ident.span)?;
                        return null;
                    },
                    else => {},
                }
            }
            if (emit) emitUndefinedSymbol(az, "Class", call.span)?;
            return null;
        },
        .EnumInit => |ei_id| {
            const ei = az.pool.getEnumInit(ei_id);
            const ename = az.pool.identText(az.source, ei.enum_name);
            if (ename.len > 0) return az.ty_pool.mkRef(ename)?;
            return TY_ANY;
        },
        .Spawn => return TY_PID,
        .Receive => |ty_id| {
            if (ty_id != NO_NODE) return az.astTypeToSemaType(ty_id)?;
            return TY_I32;
        },
        .Slice => |sl| {
            let o_ty = (inferExprMode(az, sl.obj, emit)?) orelse return null;
            let depth: usize = 0;
            while (depth < 16) : (depth += 1) {
                switch (az.ty_pool.get(o_ty)) {
                    .BorrowType => |bt| { o_ty = bt.inner; },
                    .RawPtr => |rp| { o_ty = rp.inner; },
                    else => break,
                }
            }
            if (o_ty == TY_STRING && sl.sentinel == NO_NODE) return TY_STRING;
            if ((o_ty == TY_ANY || o_ty == TY_UNKNOWN || o_ty == TY_AUTO) && sl.sentinel == NO_NODE) return TY_ANY;
            let elem: SemaTypeId = TY_AUTO;
            let is_const_slice = false;
            switch (az.ty_pool.get(o_ty)) {
                .ManyRawPtr => |e| { is_const_slice = hasConstElemQual(az, e); elem = stripConstBorrowOrAligned(az, e); },
                .CPtr => |e| { is_const_slice = hasConstElemQual(az, e); elem = stripConstBorrowOrAligned(az, e); },
                .SentinelPtr => |sp| { is_const_slice = hasConstElemQual(az, sp.inner); elem = stripConstBorrowOrAligned(az, sp.inner); },
                .SentinelSlice => |ss| { is_const_slice = hasConstElemQual(az, ss.inner); elem = stripConstBorrowOrAligned(az, ss.inner); },
                .Slice => |e| { is_const_slice = hasConstElemQual(az, e); elem = stripConstBorrowOrAligned(az, e); },
                .FixedArray => |fa| { elem = fa.elem; },
                .CStr, .String => { elem = TY_U8; },
                .Ref => |s| {
                    const nm = az.ty_pool.strSlice(s);
                    if (std.mem.eql(u8, nm, "cstring") || std.mem.eql(u8, nm, "cstr")) { elem = TY_U8; }
                    else if (std.mem.endsWith(u8, nm, "WPathBuffer") || std.mem.indexOf(u8, nm, "u16") != null) { elem = TY_U16; }
                },
                else => {},
            }
            if (sl.sentinel != NO_NODE) {
                let sbuf = OwnedBytes.init(az.alloc);
                switch (az.pool.getExpr(sl.sentinel)) {
                    .Lit => |lit| switch (lit) { .Int => |n| sbuf.appendFmt("{d}", .{n})?, else => sbuf.appendSlice("0")? },
                    else => sbuf.appendSlice("0")?,
                }
                return az.ty_pool.mkSentinelSlice(elem, sbuf.asSlice())?;
            }
            const sl_ty = az.ty_pool.mkSlice(elem)?;
            return if (is_const_slice) az.ty_pool.mkBorrow(sl_ty, false)? else sl_ty;
        },
        .Question => |inner| {
            const inner_ty = (inferExprMode(az, inner, emit)?) orelse return null;
            return switch (az.ty_pool.get(inner_ty)) { .ResultType => |rt| rt.ok_ty, .ErrorUnion => |t| t, .Optional => |t| t, else => inner_ty };
        },
        .QuestionFallback => |qf| return inferFallbackPair(az, qf.expr, qf.fallback, emit),
        .NullCoalesce => |nc| return inferFallbackPair(az, nc.left, nc.right, emit),
        .Catch => |cid| {
            const ce = az.pool.getCatchExpr(cid);
            const inner_ty = (inferExprMode(az, ce.expr, emit)?) orelse return null;
            return switch (az.ty_pool.get(inner_ty)) {
                .ResultType => |rt| rt.ok_ty,
                .ErrorUnion => |t| t,
                else => inner_ty,
            };
        },
        .ErrWrap, .BoxNew => return TY_ANY,
        .Downcast => |did| {
            const dc = az.pool.getDowncastExpr(did);
            const ref_ty = az.ty_pool.mkRef(az.pool.identText(az.source, dc.target_ty))?;
            const br_ty = az.ty_pool.mkBorrow(ref_ty, dc.is_mut)?;
            return az.ty_pool.mkOptional(br_ty)?;
        },
        .Object => |range| return inferObjectExpr(az, range, emit),
        .Dict => return az.ty_pool.mkDict(TY_STRING, TY_ANY)?,
        .Index => |idx_e| {
            let o_ty = (inferExprMode(az, idx_e.obj, emit)?) orelse return null;
            o_ty = az.ty_pool.stripBorrow(o_ty);
            switch (az.ty_pool.get(o_ty)) {
                .Slice => |e| return e,
                .FixedArray => |fa| return fa.elem,
                .ManyRawPtr => |e| return stripConstBorrowOrAligned(az, e),
                .CPtr => |e| return stripConstBorrowOrAligned(az, e),
                .SentinelPtr => |sp| return stripConstBorrowOrAligned(az, sp.inner),
                .SentinelSlice => |ss| return stripConstBorrowOrAligned(az, ss.inner),
                .CStr, .String => return TY_U8,
                .Ref => |s| {
                    const nm = az.ty_pool.strSlice(s);
                    if (std.mem.eql(u8, nm, "cstring") || std.mem.eql(u8, nm, "cstr")) return TY_U8;
                    if (std.mem.eql(u8, nm, "JsVal")) return o_ty;
                    return TY_ANY;
                },
                .Tuple => |tr| {
                    const els = az.ty_pool.getTypeList(tr);
                    return if (els.len > 0) els[0] else TY_ANY;
                },
                .Map => |mp| return az.ty_pool.mkOptional(mp.val)?,
                .Dict => |dp| return az.ty_pool.mkOptional(dp.val)?,
                else => return TY_ANY,
            }
        },
        .Array => |range| {
            const count = range.len as usize;
            let tys = ManagedVec<SemaTypeId>.init(az.alloc);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const el = az.pool.extra_ids.items[(range.start as usize) + i];
                const ety = (inferExprMode(az, el, emit)?) orelse return null;
                tys.push(ety)?;
            }
            return az.ty_pool.mkTuple(tys.asSlice())?;
        },
        .ArrayRepeat => |rep| {
            const val_ty = (inferExprMode(az, rep.val, emit)?) orelse return null;
            if (rep.count != NO_NODE) {
                switch (az.pool.getExpr(rep.count)) {
                    .Lit => |lit| {
                        switch (lit) {
                            .Int => |n| {
                                if (n >= 0) return az.ty_pool.mkFixedArrayLit(val_ty, n as usize)?;
                            },
                            else => {},
                        }
                    },
                    .Ident => |id| return az.ty_pool.mkFixedArrayIdent(val_ty, az.pool.identText(az.source, id))?,
                    else => {},
                }
            }
            return az.ty_pool.mkSlice(val_ty)?;
        },
        .Template => |tid| {
            const tmpl = az.pool.getTemplate(tid);
            const count = tmpl.expressions.len as usize;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const e = az.pool.extra_ids.items[(tmpl.expressions.start as usize) + i];
                if ((inferExprMode(az, e, emit)?) == null) return null;
            }
            return TY_STRING;
        },
        .Await => |inner| {
            if (!az.current_fn_is_async) {
                if (emit) emitAwaitOutsideAsync(az, az.pool.exprSpan(inner))?;
                return null;
            }
            return inferExprMode(az, inner, emit);
        },
        .Borrow => |b| {
            const inner_ty = (inferExprMode(az, b.expr, emit)?) orelse return null;
            return az.ty_pool.mkBorrow(inner_ty, b.is_mut)?;
        },
        .Move => |inner| return inferExprMode(az, inner, emit),
        .Builtin => |b| return inferBuiltinType(az, b, emit),
        .ReflectType, .ReflectOf => return az.ty_pool.mkRef("TypeInfo")?,
        .TypeVal => return az.ty_pool.mkRef("type")?,
        .Range => return TY_I32,
        .Cast => |c| {
            const target_ty = az.astTypeToSemaType(c.target_ty)?;
            switch (az.ty_pool.get(target_ty)) {
                .RawPtr => |rp| {
                    if (rp.inner == TY_ANY && c.expr != NO_NODE) {
                        switch (az.pool.getExpr(c.expr)) {
                            .Borrow => |b| {
                                let base_ty = (inferExprMode(az, b.expr, emit)?) orelse return null;
                                let step: usize = 1;
                                while (step < rp.depth) : (step += 1) {
                                    switch (az.ty_pool.get(base_ty)) {
                                        .RawPtr => |sub| {
                                            base_ty = if (sub.depth > 1) az.ty_pool.mkRawPtr(sub.inner, sub.depth - 1)? else sub.inner;
                                        },
                                        else => break,
                                    }
                                }
                                return az.ty_pool.mkRawPtr(base_ty, rp.depth)?;
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
            return target_ty;
        },
        .Neg => |inner| return inferExprMode(az, inner, emit),
        .BitNot => |inner| return inferExprMode(az, inner, emit),
        .Deref => |inner| {
            const inner_ty = (inferExprMode(az, inner, emit)?) orelse return null;
            const res_ty = resolveType(az, inner_ty);
            return switch (az.ty_pool.get(res_ty)) {
                .RawPtr => |rp| if (rp.depth > 1) az.ty_pool.mkRawPtr(rp.inner, rp.depth - 1)? else rp.inner,
                .BorrowType => |bt| bt.inner,
                else => inner_ty,
            };
        },
        .ComptimeExpr => |e| return inferExprMode(az, e, emit),
        .Unsafe => |b| return inferBlockExprType(az, b)?,
        .Comptime => |b| return inferBlockExprType(az, b)?,
        .Arena => |b| return inferBlockExprType(az, b)?,
        .Match => |mid| return inferMatchExprType(az, mid)?,
        .Member => |mid| return inferMemberMode(az, mid, emit),
        .If => |iid| return inferIfExprType(az, iid, emit),
        .LabeledBlock => |lbid| {
            const lb = az.pool.getLabeledBlock(lbid);
            let i: usize = lb.block.body.len as usize;
            while (i > 0) {
                i -= 1;
                const sid = az.pool.extra_ids.items[(lb.block.body.start as usize) + i];
                const bv = findBreakValueInStmt(az, sid);
                if (bv != NO_NODE) return (tryInferExprType(az, bv)?) orelse TY_ANY;
                switch (az.pool.getStmt(sid)) {
                    .Expr => |e| return (tryInferExprType(az, e)?) orelse TY_ANY,
                    else => {},
                }
            }
            return TY_VOID;
        },
        .While => |wh| {
            const w = az.pool.getWhileStmt(wh.stmt);
            const bv = findBreakValueInStmt(az, w.body);
            if (bv != NO_NODE) return (tryInferExprType(az, bv)?) orelse TY_ANY;
            if (wh.else_expr != NO_NODE) return (tryInferExprType(az, wh.else_expr)?) orelse TY_ANY;
            return TY_VOID;
        },
        else => return TY_ANY,
    }
}

fn hasConstElemQual(az: *Analyzer, ty: SemaTypeId): bool {
    return switch (az.ty_pool.get(ty)) {
        .BorrowType => |bt| !bt.is_mut,
        .Aligned => |al| std.mem.indexOf(u8, az.ty_pool.strSlice(al.qual), "const") != null,
        else => false,
    };
}
fn stripConstBorrowOrAligned(az: *Analyzer, ty: SemaTypeId): SemaTypeId {
    let cur = ty;
    let depth: usize = 0;
    while (depth < 16) : (depth += 1) {
        switch (az.ty_pool.get(cur)) {
            .BorrowType => |bt| if (!bt.is_mut) { cur = bt.inner; } else break,
            .Aligned => |al| { cur = al.inner; },
            else => break,
        }
    }
    return cur;
}

fn isDivergingStmt(az: *Analyzer, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    return switch (az.pool.getStmt(sid)) {
        .Return, .Break, .Continue => true,
        .Expr => |e| isDivergingExpr(az, e),
        .Block => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        .UnsafeBlock => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        .ComptimeBlock => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        .ArenaBlock => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        else => false,
    };
}

fn isDivergingExpr(az: *Analyzer, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    return switch (az.pool.getExpr(eid)) {
        .Return, .Break, .LabeledBreak, .Continue, .LabeledContinue => true,
        .Ident => |id| std.mem.eql(u8, az.pool.identText(az.source, id), "unreachable"),
        .Builtin => |b| {
            const nm = az.pool.strSlice(az.source, b.name);
            return std.mem.eql(u8, nm, "@unreachable") || std.mem.eql(u8, nm, "unreachable")
                || std.mem.eql(u8, nm, "@panic") || std.mem.eql(u8, nm, "panic");
        },
        .LabeledBlock => |lbid| {
            const lb = az.pool.getLabeledBlock(lbid);
            const sids = az.pool.getIdSlice(lb.block.body);
            if (sids.len == 0) return false;
            let i: usize = 0;
            while (i < sids.len) : (i += 1) {
                if (findBreakValueInStmt(az, sids[i]) != NO_NODE) return false;
            }
            return isDivergingStmt(az, sids[sids.len - 1]);
        },
        .Unsafe => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        .Comptime => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        .Arena => |b| {
            const sids = az.pool.getIdSlice(b.body);
            return sids.len > 0 && isDivergingStmt(az, sids[sids.len - 1]);
        },
        else => false,
    };
}

fn inferFallbackPair(az: *Analyzer, expr: ExprId, fallback: ExprId, emit: bool): RaiiColError!SemaTypeId? {
    const inner_ty = (inferExprMode(az, expr, emit)?) orelse return null;
    const fb_ty = (inferExprMode(az, fallback, emit)?) orelse return null;
    const fb_diverges = fb_ty == TY_NEVER || isDivergingExpr(az, fallback);
    const res_inner = resolveType(az, inner_ty);
    switch (az.ty_pool.get(res_inner)) {
        .ResultType => |rt| {
            return switch (az.ty_pool.get(rt.ok_ty)) {
                .Optional => |t| t,
                else => rt.ok_ty,
            };
        },
        .ErrorUnion => |t| {
            if (t == TY_UNKNOWN || t == TY_ANY) {
                if (fb_diverges) return TY_ANY;
                return if (evalConstIntExpr(az, fallback) != null) TY_ANY else fb_ty;
            }
            return t;
        },
        .Optional => |t| {
            if (t == TY_UNKNOWN || t == TY_ANY) {
                if (fb_diverges) return TY_ANY;
                return if (evalConstIntExpr(az, fallback) != null) TY_ANY else fb_ty;
            }
            return t;
        },
        else => {
            if (res_inner != TY_UNKNOWN && res_inner != TY_ANY) return inner_ty;
            if (fb_diverges) return TY_ANY;
            return if (evalConstIntExpr(az, fallback) != null) TY_ANY else fb_ty;
        },
    }
}

fn upsertSemaField(az: *Analyzer, fs: *ManagedVec<SemaField>, new_f: SemaField): RaiiColError!void {
    const kname = az.ty_pool.strSlice(new_f.name);
    let i: usize = 0;
    while (i < fs.len) : (i += 1) {
        if (std.mem.eql(u8, az.ty_pool.strSlice(fs.items[i].name), kname)) {
            fs.items[i] = new_f;
            return;
        }
    }
    fs.push(new_f)?;
}

fn inferObjectExpr(az: *Analyzer, range: IdRange, emit: bool): RaiiColError!SemaTypeId? {
    const count = range.len as usize;
    let all_positional = count > 0;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const f = az.pool.getObjectField(az.pool.extra_ids.items[(range.start as usize) + i]);
        if (f.key != null || f.is_spread) { all_positional = false; break; }
    }
    if (all_positional) {
        let tys = ManagedVec<SemaTypeId>.init(az.alloc);
        let j: usize = 0;
        while (j < count) : (j += 1) {
            const f = az.pool.getObjectField(az.pool.extra_ids.items[(range.start as usize) + j]);
            const ty = (inferExprMode(az, f.val, emit)?) orelse return null;
            tys.push(ty)?;
        }
        return az.ty_pool.mkTuple(tys.asSlice())?;
    }

    let fs = ManagedVec<SemaField>.init(az.alloc);
    let k: usize = 0;
    while (k < count) : (k += 1) {
        const f = az.pool.getObjectField(az.pool.extra_ids.items[(range.start as usize) + k]);
        if (f.is_spread) {
            const sp_ty = (inferExprMode(az, f.val, emit)?) orelse return null;
            switch (az.ty_pool.get(sp_ty)) {
                .Object => |srng| {
                    const sub_fs = az.ty_pool.getFieldList(srng);
                    let si: usize = 0;
                    while (si < sub_fs.len) : (si += 1) { upsertSemaField(az, &fs, sub_fs[si])?; }
                },
                else => {},
            }
        } else if (key_id := f.key) {
            const ty = (inferExprMode(az, f.val, emit)?) orelse return null;
            upsertSemaField(az, &fs, SemaField{
                name: az.ty_pool.internStr(az.pool.identText(az.source, key_id))?,
                ty: ty,
                is_pub: true,
                span: key_id.span,
            })?;
        } else {
            const ty = (inferExprMode(az, f.val, emit)?) orelse return null;
            let idx_buf = OwnedBytes.init(az.alloc);
            idx_buf.appendFmt("{d}", .{k})?;
            fs.push(SemaField{ name: az.ty_pool.internStr(idx_buf.asSlice())?, ty: ty, is_pub: true })?;
        }
    }
    return az.ty_pool.mkObject(fs.asSlice())?;
}

fn inferBuiltinType(az: *Analyzer, call: anytype, emit: bool): RaiiColError!SemaTypeId? {
    const bname = az.pool.strSlice(az.source, call.name);
    const args = az.pool.getIdSlice(call.args);
    const void_builtins: [11]([]const u8) = [
        "@print", "@fs_write_file", "@fs_mkdir", "@fs_remove", "@fs_copy",
        "@net_send", "@net_close", "@io_write_stdout", "@io_write_stderr", "@print_err", "@free",
    ];
    if (inStrList(bname, &void_builtins)) return TY_VOID;
    const str_builtins: [5]([]const u8) = [
        "@fs_read_file", "@fs_read_async", "@net_read_async", "@http_fetch", "@io_read_stdin_line",
    ];
    if (inStrList(bname, &str_builtins)) return TY_STRING;
    if (std.mem.eql(u8, bname, "@fs_exists")) return TY_BOOL;
    const i32_builtins: [4]([]const u8) = [ "@net_connect", "@net_listen", "@net_accept_async", "@net_write_async" ];
    if (inStrList(bname, &i32_builtins)) return TY_I32;
    if (std.mem.eql(u8, bname, "@self")) return TY_PID;
    if (std.mem.eql(u8, bname, "@yield_to_beam") || std.mem.eql(u8, bname, "@json_parse") || std.mem.eql(u8, bname, "@alloc")) return TY_ANY;
    if (std.mem.eql(u8, bname, "@get_arena") || std.mem.eql(u8, bname, "@arena")) return az.ty_pool.mkRef("Arena")?;
    if (std.mem.eql(u8, bname, "@shared_tensor_init")) return az.ty_pool.mkRef("SharedTensor")?;
    if (std.mem.eql(u8, bname, "@as")) {
        if (args.len > 0) { if (ty := exprAsTypeArg(az, args[0])?) return ty; }
        return TY_UNKNOWN;
    }
    if (std.mem.eql(u8, bname, "@extern")) {
        if (args.len > 0 && args[0] != NO_NODE) {
            switch (az.pool.getExpr(args[0])) {
                .TypeVal => |tv| return az.astTypeToSemaType(tv.target_ty)?,
                else => {},
            }
        }
        return TY_ANY;
    }
    const unary_math: [16]([]const u8) = [
        "@exp", "@exp2", "@log", "@log2", "@log10", "@sqrt", "@sin", "@cos",
        "@tan", "@floor", "@ceil", "@trunc", "@round", "@abs", "@fabs", "@map",
    ];
    if (inStrList(bname, &unary_math)) {
        return if (args.len > 0) inferExprMode(az, args[0], emit) else TY_UNKNOWN;
    }
    if (std.mem.eql(u8, bname, "@fma")) {
        let fallback: SemaTypeId = TY_UNKNOWN;
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            const ty = (tryInferExprType(az, args[i])?) orelse TY_UNKNOWN;
            if (!isNumLitExpr(az, args[i]) && (ty == TY_F32 || ty == TY_F64)) return ty;
            if (fallback == TY_UNKNOWN && ty != TY_UNKNOWN) fallback = ty;
        }
        return fallback;
    }
    if (std.mem.eql(u8, bname, "@dot") || std.mem.eql(u8, bname, "@l2sq")) {
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (ty := tryInferExprType(az, args[i])?) {
                if (elem := extractSliceOrArrElem(az, ty)) return elem;
            }
        }
        return TY_UNKNOWN;
    }
    if (std.mem.eql(u8, bname, "@splitAtMut")) {
        if (args.len > 0) {
            if (ty := tryInferExprType(az, args[0])?) {
                if (elem := extractSliceOrArrElem(az, ty)) {
                    const sl = az.ty_pool.mkSlice(elem)?;
                    const pair: [2]SemaTypeId = [ sl, sl ];
                    return az.ty_pool.mkTuple(&pair)?;
                }
            }
        }
        const pair: [2]SemaTypeId = [ TY_UNKNOWN, TY_UNKNOWN ];
        return az.ty_pool.mkTuple(&pair)?;
    }
    return TY_UNKNOWN;
}

fn extractSliceOrArrElem(az: *Analyzer, ty: SemaTypeId): SemaTypeId? {
    let cur = ty;
    let d: usize = 0;
    while (d < 16) : (d += 1) {
        switch (az.ty_pool.get(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .RawPtr => |rp| { if (rp.depth == 1) cur = rp.inner else return null; },
            .Slice => |e| return e,
            .FixedArray => |fa| return fa.elem,
            else => return null,
        }
    }
    return null;
}

fn inferBlockExprType(az: *Analyzer, b: anytype): RaiiColError!SemaTypeId {
    const sids = az.pool.getIdSlice(b.body);
    if (sids.len == 0) return TY_VOID;
    switch (az.pool.getStmt(sids[sids.len - 1])) {
        .Expr => |e| return (tryInferExprType(az, e)?) orelse TY_ANY,
        .Return => |r| {
            if (r.arg != NO_NODE) return (tryInferExprType(az, r.arg)?) orelse TY_ANY;
        },
        else => {},
    }
    return TY_VOID;
}

fn inferArmExprType(az: *Analyzer, e: ExprId, int_is_any: bool): RaiiColError!SemaTypeId {
    if (e == NO_NODE) return TY_VOID;
    return switch (az.pool.getExpr(e)) {
        .Return, .Break, .LabeledBreak, .Continue => TY_VOID,
        .Lit => |lit| if (int_is_any && lit == .Int) TY_ANY else ((tryInferExprType(az, e)?) orelse TY_ANY),
        else => (tryInferExprType(az, e)?) orelse TY_ANY,
    };
}

fn inferMatchExprType(az: *Analyzer, mid: u32): RaiiColError!SemaTypeId {
    const m = az.pool.getMatchExpr(mid);
    const count = m.arms.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const arm = az.pool.getMatchArm(az.pool.extra_ids.items[(m.arms.start as usize) + i]);
        let arm_ty: SemaTypeId = TY_VOID;
        if (arm.body != NO_NODE) {
            switch (az.pool.getStmt(arm.body)) {
                .Expr => |e| { arm_ty = inferArmExprType(az, e, true)?; },
                .Block => |b| {
                    const bsids = az.pool.getIdSlice(b.body);
                    if (bsids.len > 0) {
                        switch (az.pool.getStmt(bsids[bsids.len - 1])) {
                            .Expr => |e| { arm_ty = inferArmExprType(az, e, false)?; },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        if (arm_ty != TY_ANY && arm_ty != TY_UNKNOWN && arm_ty != TY_VOID) return arm_ty;
    }
    return TY_ANY;
}

fn unwrapSingleBlockExpr(az: *Analyzer, expr_id: ExprId): ExprId {
    if (expr_id == NO_NODE) return NO_NODE;
    switch (az.pool.getExpr(expr_id)) {
        .LabeledBlock => |lbid| {
            const lb = az.pool.getLabeledBlock(lbid);
            if (lb.block.body.len == 1) {
                const sid = az.pool.extra_ids.items[lb.block.body.start as usize];
                switch (az.pool.getStmt(sid)) {
                    .Expr => |inner| return unwrapSingleBlockExpr(az, inner),
                    else => {},
                }
            }
            return expr_id;
        },
        else => return expr_id,
    }
}

fn inferIfExprType(az: *Analyzer, iid: u32, emit: bool): RaiiColError!SemaTypeId? {
    const ie = az.pool.getIfExpr(iid);
    let not_null = ManagedVec<SemaStr>.init(az.alloc);
    let is_null = ManagedVec<SemaStr>.init(az.alloc);
    extractNotNullVars(az, ie.cond, &not_null)?;
    extractIsNullVars(az, ie.cond, &is_null)?;

    let cons_ty: SemaTypeId = TY_ANY;
    if (not_null.len > 0) {
        az.enterScope()?;
        narrowVarsInScope(az, not_null.asSlice(), Span.empty())?;
        const c_opt = inferExprMode(az, ie.cons, emit)?;
        az.exitScope();
        cons_ty = c_opt orelse return null;
    } else {
        cons_ty = (inferExprMode(az, ie.cons, emit)?) orelse return null;
    }

    if (ie.alt != NO_NODE) {
        let alt_ty: SemaTypeId = TY_ANY;
        if (is_null.len > 0) {
            az.enterScope()?;
            narrowVarsInScope(az, is_null.asSlice(), Span.empty())?;
            const a_opt = inferExprMode(az, ie.alt, emit)?;
            az.exitScope();
            alt_ty = a_opt orelse return null;
        } else {
            alt_ty = (inferExprMode(az, ie.alt, emit)?) orelse return null;
        }
        const cons_u = unwrapSingleBlockExpr(az, ie.cons);
        const alt_u = unwrapSingleBlockExpr(az, ie.alt);
        const cons_int = evalConstIntExpr(az, cons_u) != null;
        const alt_int = evalConstIntExpr(az, alt_u) != null;
        const cons_flt = isUntypedFloatExpr(az, cons_u);
        const alt_flt = isUntypedFloatExpr(az, alt_u);
        if (cons_int && alt_int) return TY_ANY;
        if (cons_int && isIntType(az, alt_ty)) return alt_ty;
        if (alt_int && isIntType(az, cons_ty)) return cons_ty;
        if (cons_flt && (alt_ty == TY_F32 || alt_ty == TY_F64)) return alt_ty;
        if (alt_flt && (cons_ty == TY_F32 || cons_ty == TY_F64)) return cons_ty;
        if (cons_ty == alt_ty) return cons_ty;
        return TY_ANY;
    }
    return cons_ty;
}
