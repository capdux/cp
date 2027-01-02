// cpc_cp/src/codegen/borrow_check.cp
// 1:1 lossless port of `cpc/src/codegen/borrow.rs`:
// - Borrow-checker fast-path / slow-path AST pre-scan
// - Lightweight fast-ident collector & NLL last-use computation
// - Disjoint field-level borrow path extraction & conflict checking
// - Method borrowed-field & mutated-field inter-procedural analysis
// - Intra-module function return-borrow dependency analysis
// - Mutation / read / move safety validation (`checkBorrowOnExprImpl`, `checkMutationAllowed`, `checkReadAllowed`)

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, BlockStmt, StmtId, TypeId, ExprId, BinaryOp,
} from "../ast.cp";
import { ReceiverMode } from "./prelude.cp";
import { Codegen, CgStr } from "./state.cp";
import {
    splitBeforeGenericOrCall, trimLeftOptAndStar,
    isClassField, isStaticClassField, lookupMethod, resolveVarTypeName,
} from "./types_meta.cp";
import { inferCpType } from "./types_infer.cp";
import {
    isFfiOpaqueOrRawPtrBorrow, isAllocatorType,
    isEnumOrScalarValueParam, isAllocatingMemberCall,
    isSlicePassthroughMemberCall, isStructSliceOrPtrField, isBuiltinTypeName,
    isComptimeOrTypeParam, hasMatchingMutOutSlice, isImmutSliceParam,
    findFnReturnedBorrowMask,
} from "./borrow_raii.cp";

// ============================================================================
// Borrow Source & Member Path Records
// ============================================================================

pub struct BorrowSource {
    pub root: CgStr = CgStr.empty(),
    pub field: CgStr = CgStr.empty(),
}

pub struct BorrowInfo {
    pub sources: ManagedVec<BorrowSource>,
    pub is_mut: bool = false,
    pub is_ref_struct: bool = false,

    pub static fn init(alloc: std.mem.Allocator): BorrowInfo {
        return BorrowInfo{
            sources: ManagedVec<BorrowSource>.init(alloc),
            is_mut: false,
            is_ref_struct: false,
        };
    }

    ~init() {
        _.sources.deinit();
    }
}

pub struct MemberPath {
    pub has_root: bool = false,
    pub root: CgStr = CgStr.empty(),
    pub has_field: bool = false,
    pub field: CgStr = CgStr.empty(),
}

// ============================================================================
// Disjoint Field-Level Path Extraction & Conflict Predicates
// ============================================================================

pub fn targetsConflict(
    target_a: []const u8,
    field_a: ([]const u8)?,
    is_mut_a: bool,
    target_b: []const u8,
    field_b: ([]const u8)?,
    is_mut_b: bool,
): bool {
    const a_self = std.mem.eql(u8, target_a, "this") || std.mem.eql(u8, target_a, "_");
    const b_self = std.mem.eql(u8, target_b, "this") || std.mem.eql(u8, target_b, "_");
    const is_same_root = std.mem.eql(u8, target_a, target_b) || (a_self && b_self);
    if (!is_same_root) return false;
    if (!is_mut_a && !is_mut_b) return false;
    if (fa := field_a) {
        if (fb := field_b) {
            if (std.mem.eql(u8, fa, fb)) return true;
            if (std.mem.startsWith(u8, fa, fb) && fa.len > fb.len && fa[fb.len] == '.') return true;
            if (std.mem.startsWith(u8, fb, fa) && fb.len > fa.len && fb[fa.len] == '.') return true;
            return false;
        }
    }
    return true;
}

pub fn extractMemberPath(cg: *Codegen, expr_id: ExprId): RaiiColError!MemberPath {
    if (expr_id == NO_NODE) return MemberPath{};
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| {
            return MemberPath{
                has_root: true,
                root: cg.internStr(cg.astIdentText(id))?,
            };
        },
        .Member => |mid| {
            let parts = ManagedVec<CgStr>.init(cg.alloc);
            const first = cg.pool.getMemberExpr(mid);
            parts.push(cg.internStr(cg.astIdentText(first.prop))?)?;
            let curr = first.obj;
            while (curr != NO_NODE) {
                switch (cg.pool.getExpr(curr)) {
                    .Member => |imid| {
                        const im = cg.pool.getMemberExpr(imid);
                        parts.push(cg.internStr(cg.astIdentText(im.prop))?)?;
                        curr = im.obj;
                    },
                    .Ident => |id| {
                        let joined = OwnedBytes.init(cg.alloc);
                        let k = parts.len;
                        while (k > 0) {
                            k -= 1;
                            if (joined.len > 0) joined.appendByte('.')?;
                            joined.appendSlice(cg.strSlice(parts.items[k]))?;
                        }
                        return MemberPath{
                            has_root: true,
                            root: cg.internStr(cg.astIdentText(id))?,
                            has_field: true,
                            field: cg.internStr(joined.asSlice())?,
                        };
                    },
                    .Deref => |inner| { curr = inner; },
                    .Unwrap => |inner| { curr = inner; },
                    else => return MemberPath{},
                }
            }
            return MemberPath{};
        },
        .Deref => |inner| return extractMemberPath(cg, inner),
        .Unwrap => |inner| return extractMemberPath(cg, inner),
        else => return MemberPath{},
    }
}

// ============================================================================
// Method Borrowed-Field & Mutated-Field Analysis
// ============================================================================

pub fn findMethodBorrowedField(
    cg: *Codegen,
    class_name: []const u8,
    method_name: []const u8,
): RaiiColError!(CgStr?) {
    let visited = ManagedStringMap<u8>.init(cg.alloc);
    return findMethodBorrowedFieldDepth(cg, class_name, method_name, 0, &visited);
}

fn findMethodBorrowedFieldDepth(
    cg: *Codegen,
    class_name: []const u8,
    method_name: []const u8,
    depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!(CgStr?) {
    if (depth > 10) return null;
    let key = OwnedBytes.init(cg.alloc);
    key.appendSlice(class_name)?;
    key.appendSlice("::")?;
    key.appendSlice(method_name)?;
    if (visited.contains(key.asSlice())) return null;
    visited.put(key.asSlice(), 1)?;

    const clean = trimLeftOptAndStar(class_name);
    const base_name = splitBeforeGenericOrCall(clean);
    const cid_opt = cg.class_defs.get(base_name);
    if (cid := cid_opt) {
        const cls = cg.pool.getClass(cid);
        const mids = cg.pool.getIdSlice(cls.methods);
        let found_mid: u32 = NO_NODE;
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) {
            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), method_name)) {
                found_mid = mids[mi];
                break;
            }
        }
        if (found_mid == NO_NODE) return null;
        const method = cg.pool.getFunc(found_mid);

        let found_fields = ManagedStringMap<u8>.init(cg.alloc);
        collectReturnBorrowFields(cg, method.body, base_name, depth, visited, &found_fields)?;
        if (found_fields.count() == 1) {
            let fi_s: usize = 0;
            while (fi_s < found_fields.slotCount()) : (fi_s += 1) {
                if (found_fields.isOccupied(fi_s)) {
                    return cg.internStr(found_fields.keyAt(fi_s))?;
                }
            }
        }
        if (method.return_type != NO_NODE) {
            switch (cg.pool.getType(method.return_type)) {
                .BorrowType => |bt| {
                    if (!bt.is_mut) {
                        const fids = cg.pool.getIdSlice(cls.fields);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            const f = cg.pool.getField(fids[fi]);
                            const fname = cg.astIdentText(f.ident);
                            const is_buf = std.mem.eql(u8, fname, "src")
                                || std.mem.eql(u8, fname, "input")
                                || std.mem.eql(u8, fname, "buffer")
                                || std.mem.eql(u8, fname, "buf")
                                || std.mem.eql(u8, fname, "data");
                            if (is_buf && f.ty != NO_NODE) {
                                switch (cg.pool.getType(f.ty)) {
                                    .BorrowType, .Array => return cg.internStr(fname)?,
                                    else => {},
                                }
                            }
                        }
                    }
                },
                else => {},
            }
        }
    }
    return null;
}

fn collectReturnBorrowFields(
    cg: *Codegen,
    block: BlockStmt,
    class_name: []const u8,
    depth: usize,
    visited: *ManagedStringMap<u8>,
    fields: *ManagedStringMap<u8>,
): RaiiColError!void {
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Return => |ret| {
                if (ret.arg != NO_NODE) {
                    if (f := extractExprBorrowedField(cg, ret.arg, block, class_name, depth, visited)?) {
                        fields.put(cg.strSlice(f), 1)?;
                    }
                }
            },
            .Block => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
            .UnsafeBlock => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
            .ArenaBlock => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
            .ComptimeBlock => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
            .If => |iid| {
                const ifs = cg.pool.getIfStmt(iid);
                collectReturnBorrowBranch(cg, ifs.cons, block, class_name, depth, visited, fields)?;
                if (ifs.alt != NO_NODE) {
                    collectReturnBorrowBranch(cg, ifs.alt, block, class_name, depth, visited, fields)?;
                }
            },
            .While => |wid| {
                const ws = cg.pool.getWhileStmt(wid);
                if (ws.body != NO_NODE) {
                    switch (cg.pool.getStmt(ws.body)) {
                        .Block => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
                        else => {},
                    }
                }
            },
            .For => |fid| {
                const fs = cg.pool.getForStmt(fid);
                if (fs.body != NO_NODE) {
                    switch (cg.pool.getStmt(fs.body)) {
                        .Block => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
                        else => {},
                    }
                }
            },
            .Match => |mid| {
                const aids = cg.pool.getIdSlice(cg.pool.getMatchExpr(mid).arms);
                let ai: usize = 0;
                while (ai < aids.len) : (ai += 1) {
                    collectReturnBorrowBranch(cg, cg.pool.getMatchArm(aids[ai]).body, block, class_name, depth, visited, fields)?;
                }
            },
            else => {},
        }
    }
}

fn collectReturnBorrowBranch(
    cg: *Codegen,
    sid: StmtId,
    parent_block: BlockStmt,
    class_name: []const u8,
    depth: usize,
    visited: *ManagedStringMap<u8>,
    fields: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (sid == NO_NODE) return;
    switch (cg.pool.getStmt(sid)) {
        .Block => |b| collectReturnBorrowFields(cg, b, class_name, depth, visited, fields)?,
        .Return => |r| {
            if (r.arg != NO_NODE) {
                if (f := extractExprBorrowedField(cg, r.arg, parent_block, class_name, depth, visited)?) {
                    fields.put(cg.strSlice(f), 1)?;
                }
            }
        },
        else => {},
    }
}

fn isRecvIdent(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Ident => |id| {
            const s = cg.astIdentText(id);
            return std.mem.eql(u8, s, "_") || std.mem.eql(u8, s, "this") || std.mem.eql(u8, s, "self");
        },
        else => return false,
    }
}

fn extractExprBorrowedField(
    cg: *Codegen,
    expr_id: ExprId,
    block: BlockStmt,
    class_name: []const u8,
    depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!(CgStr?) {
    if (expr_id == NO_NODE) return null;
    switch (cg.pool.getExpr(expr_id)) {
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            if (isRecvIdent(cg, mem.obj)) {
                return cg.internStr(cg.astIdentText(mem.prop))?;
            }
            const mp = extractMemberPath(cg, expr_id)?;
            if (mp.has_root && mp.has_field) {
                const r = cg.strSlice(mp.root);
                if (std.mem.eql(u8, r, "_") || std.mem.eql(u8, r, "this") || std.mem.eql(u8, r, "self")) {
                    return mp.field;
                }
            }
            return null;
        },
        .Index => |idx| return extractExprBorrowedField(cg, idx.obj, block, class_name, depth, visited),
        .Question => |e| return extractExprBorrowedField(cg, e, block, class_name, depth, visited),
        .Unwrap => |e| return extractExprBorrowedField(cg, e, block, class_name, depth, visited),
        .Deref => |e| return extractExprBorrowedField(cg, e, block, class_name, depth, visited),
        .Call => |call| {
            if (call.callee == NO_NODE) return null;
            switch (cg.pool.getExpr(call.callee)) {
                .Member => |mid| {
                    const mem = cg.pool.getMemberExpr(mid);
                    if (isRecvIdent(cg, mem.obj)) {
                        return findMethodBorrowedFieldDepth(cg, class_name, cg.astIdentText(mem.prop), depth + 1, visited);
                    }
                },
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (cid := cg.class_defs.get(class_name)) {
                        const mids = cg.pool.getIdSlice(cg.pool.getClass(cid).methods);
                        let i: usize = 0;
                        while (i < mids.len) : (i += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[i]).ident), sym)) {
                                return findMethodBorrowedFieldDepth(cg, class_name, sym, depth + 1, visited);
                            }
                        }
                    }
                },
                else => {},
            }
            return null;
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            const sids = cg.pool.getIdSlice(block.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) {
                switch (cg.pool.getStmt(sids[i])) {
                    .Var => |vid| {
                        const v = cg.pool.getVarDecl(vid);
                        if (v.pat != NO_NODE && v.init_expr != NO_NODE) {
                            switch (cg.pool.getPattern(v.pat)) {
                                .Ident => |pid| {
                                    if (std.mem.eql(u8, cg.astIdentText(pid), sym)) {
                                        return extractExprBorrowedField(cg, v.init_expr, block, class_name, depth, visited);
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
            return null;
        },
        else => return null,
    }
}

// ============================================================================
// Mutation, Read, Move & Expression Borrow Checking (`checkBorrowOnExprImpl`)
// ============================================================================

fn reportErr(cg: *Codegen, span: Span, msg: []const u8): RaiiColError!void {
    cg.reportErrorAt(span, msg)?;
}

pub fn checkActiveBorrowsBeforeMove(cg: *Codegen, var_name: []const u8): RaiiColError!void {
    if (cg.fast_borrow_path) return;
    if (cg.loop_borrowed_containers.contains(var_name)) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Cannot move '{s}' while it is borrowed in a 'for' loop", .{var_name})?;
        reportErr(cg, cg.current_stmt_span, msg.asSlice())?;
    }
}

pub fn checkMutationAllowed(cg: *Codegen, target_expr: ExprId, op_desc: []const u8): RaiiColError!void {
    return checkMutationAllowedInternal(cg, target_expr, op_desc);
}

pub fn checkAssignmentMutationAllowed(cg: *Codegen, target_expr: ExprId, op_desc: []const u8): RaiiColError!void {
    return checkMutationAllowedInternal(cg, target_expr, op_desc);
}

fn checkMutationAllowedInternal(cg: *Codegen, target_expr: ExprId, op_desc: []const u8): RaiiColError!void {
    if (cg.is_lib_mode || target_expr == NO_NODE) return;
    switch (cg.pool.getExpr(target_expr)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_") || isClassField(cg, sym)) {
                if (cg.moved_vars.contains("this") || cg.moved_vars.contains("_")) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                    reportErr(cg, id.span, msg.asSlice())?;
                    return;
                }
                if (std.mem.endsWith(u8, cg.strSlice(cg.current_zig_fn_name), "_init")) return;
                if (isClassField(cg, sym) && !cg.current_class_name.isEmpty()) {
                    if (cid := cg.class_defs.get(cg.strSlice(cg.current_class_name))) {
                        const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            const f = cg.pool.getField(fids[fi]);
                            if (std.mem.eql(u8, cg.astIdentText(f.ident), sym) && f.ty != NO_NODE) {
                                switch (cg.pool.getType(f.ty)) {
                                    .RawPtr => { return; },
                                    .BorrowType => |bt| {
                                        if (bt.is_mut) return;
                                        if (!std.mem.startsWith(u8, op_desc, "field assignment")) {
                                            let msg = OwnedBytes.init(cg.alloc);
                                            msg.appendFmt(
                                                "Cannot perform mutable operation ({s}) through read-only borrow field '{s}'",
                                                .{ op_desc, sym },
                                            )?;
                                            reportErr(cg, id.span, msg.asSlice())?;
                                            return;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        }
                    }
                }
                if (cg.current_receiver_mode == ReceiverMode.ReadOnly) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot perform mutable operation ({s}) on '{s}' in a read-only method (add '*_' as first parameter)",
                        .{ op_desc, sym },
                    )?;
                    reportErr(cg, id.span, msg.asSlice())?;
                }
                return;
            }
            if (cg.const_vars.contains(sym) && !cg.isTypeNamespaceVar(sym)) {
                let allow_pointee_mut = false;
                if (!std.mem.eql(u8, op_desc, "assignment '='")) {
                    const vt = cg.getVarType(sym);
                    if (vt != NO_NODE) {
                        allow_pointee_mut = switch (cg.pool.getType(vt)) {
                            .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .Auto, .Array => true,
                            .BorrowType => |bt| bt.is_mut || (bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
                                .Array => true,
                                else => false,
                            }),
                            else => false,
                        };
                    }
                }
                if (!allow_pointee_mut) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot perform mutable operation ({s}) on 'const' variable '{s}' (declare with 'let' to allow mutation)",
                        .{ op_desc, sym },
                    )?;
                    reportErr(cg, id.span, msg.asSlice())?;
                    return;
                }
            }
            if (cg.moved_vars.contains(sym)) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                reportErr(cg, id.span, msg.asSlice())?;
                return;
            }
            if (cg.loop_borrowed_containers.contains(sym)) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt(
                    "Cannot perform mutable operation ({s}) on container '{s}' while it is borrowed in a 'for' loop",
                    .{ op_desc, sym },
                )?;
                reportErr(cg, id.span, msg.asSlice())?;
                return;
            }
            if (cg.current_fn_params.contains(sym) && !cg.mutable_fn_params.contains(sym)) {
                const param_ty = cg.getVarType(sym);
                if (std.mem.eql(u8, op_desc, "index assignment '[] ='") && param_ty != NO_NODE) {
                    switch (cg.pool.getType(param_ty)) {
                        .Array, .FixedArray => { return; },
                        else => {},
                    }
                }
                let is_ptr_or_mut = false;
                if (param_ty != NO_NODE) {
                    is_ptr_or_mut = switch (cg.pool.getType(param_ty)) {
                        .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .Array, .Auto => true,
                        .BorrowType => |bt| bt.is_mut || (bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
                            .Array => true,
                            else => false,
                        }),
                        else => false,
                    };
                }
                if (!is_ptr_or_mut) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot perform mutable operation ({s}) on read-only parameter '{s}' (mark parameter with '*{s}')",
                        .{ op_desc, sym, sym },
                    )?;
                    reportErr(cg, id.span, msg.asSlice())?;
                }
            }
        },
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            const m_ty = inferCpType(cg, target_expr)?;
            if (m_ty != NO_NODE) {
                switch (cg.pool.getType(m_ty)) {
                    .RawPtr, .Array => { return; },
                    .BorrowType => |bt| {
                        if (bt.is_mut) return;
                        if (!std.mem.startsWith(u8, op_desc, "field assignment")) {
                            let msg = OwnedBytes.init(cg.alloc);
                            msg.appendFmt(
                                "Cannot perform mutable operation ({s}) through read-only borrow field '{s}'",
                                .{ op_desc, cg.astIdentText(mem.prop) },
                            )?;
                            reportErr(cg, mem.span, msg.asSlice())?;
                            return;
                        }
                    },
                    else => {},
                }
            }
            const mp = extractMemberPath(cg, target_expr)?;
            if (mp.has_root) {
                const root = cg.strSlice(mp.root);
                if (cg.loop_borrowed_containers.contains(root)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot perform mutable operation ({s}) on container '{s}' while it is borrowed in a 'for' loop",
                        .{ op_desc, root },
                    )?;
                    reportErr(cg, mem.span, msg.asSlice())?;
                    return;
                }
                if (cg.current_fn_params.contains(root) && !cg.mutable_fn_params.contains(root)) {
                    const param_ty = cg.getVarType(root);
                    if (std.mem.eql(u8, op_desc, "index assignment '[] ='") && param_ty != NO_NODE) {
                        switch (cg.pool.getType(param_ty)) {
                            .Array, .FixedArray => { return; },
                            else => {},
                        }
                    }
                    let is_ptr_or_mut = false;
                    if (param_ty != NO_NODE) {
                        is_ptr_or_mut = switch (cg.pool.getType(param_ty)) {
                            .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .Array => true,
                            .BorrowType => |bt| bt.is_mut || (bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
                                .Array => true,
                                else => false,
                            }),
                            else => false,
                        };
                    }
                    if (!is_ptr_or_mut) {
                        let msg = OwnedBytes.init(cg.alloc);
                        msg.appendFmt(
                            "Cannot perform mutable operation ({s}) on read-only parameter '{s}' (mark parameter with '*{s}')",
                            .{ op_desc, root, root },
                        )?;
                        reportErr(cg, mem.span, msg.asSlice())?;
                    }
                }
            } else {
                checkMutationAllowedInternal(cg, mem.obj, op_desc)?;
            }
        },
        .Deref => |inner| checkMutationAllowedInternal(cg, inner, op_desc)?,
        .Unwrap => |inner| checkMutationAllowedInternal(cg, inner, op_desc)?,
        .Index => |idx| checkMutationAllowedInternal(cg, idx.obj, op_desc)?,
        else => {},
    }
}

pub fn checkReadAllowed(cg: *Codegen, target_expr: ExprId): RaiiColError!void {
    if (target_expr == NO_NODE) return;
    switch (cg.pool.getExpr(target_expr)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (cg.moved_vars.contains(sym)) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                reportErr(cg, id.span, msg.asSlice())?;
            }
        },
        .Member => |mid| {
            const mp = extractMemberPath(cg, target_expr)?;
            if (mp.has_root) {
                const root = cg.strSlice(mp.root);
                if (cg.moved_vars.contains(root)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Use of moved value '{s}'", .{root})?;
                    reportErr(cg, cg.pool.getMemberExpr(mid).span, msg.asSlice())?;
                }
            }
        },
        else => {},
    }
}

/// Primary expression borrow checker entry point (`checkBorrowOnExpr`).
/// Checks use-after-move, read-only receiver/parameter mutation, loop-borrow locks,
/// and validates mutable/immutable borrows recursively on sub-expressions.
pub fn checkBorrowOnExprImpl(cg: *Codegen, expr_id: ExprId): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (cg.moved_vars.contains(sym)) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                reportErr(cg, id.span, msg.asSlice())?;
            }
            if (cg.uninitialized_vars.contains(sym) && !cg.in_lvalue) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt("Use of uninitialized variable '{s}'", .{sym})?;
                reportErr(cg, id.span, msg.asSlice())?;
            }
        },
        .Borrow => |b| {
            let is_comptime_type_param = false;
            if (b.expr != NO_NODE) {
                switch (cg.pool.getExpr(b.expr)) {
                    .Ident => |id| {
                        is_comptime_type_param = cg.type_param_names.contains(cg.astIdentText(id));
                    },
                    else => {},
                }
            }
            if (is_comptime_type_param) return;
            if (b.is_mut) {
                checkMutationAllowedInternal(cg, b.expr, "mutable borrow '*'")?;
            } else {
                checkReadAllowed(cg, b.expr)?;
            }
            if (b.expr != NO_NODE) {
                switch (cg.pool.getExpr(b.expr)) {
                    .Ident => |id| {
                        * = cg.uninitialized_vars.remove(cg.astIdentText(id));
                    },
                    else => {},
                }
            }
            checkBorrowOnExprImpl(cg, b.expr)?;
        },
        .Move => |inner| {
            if (inner != NO_NODE) {
                switch (cg.pool.getExpr(inner)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (cg.moved_vars.contains(sym)) {
                            let msg = OwnedBytes.init(cg.alloc);
                            msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                            reportErr(cg, id.span, msg.asSlice())?;
                        } else {
                            checkActiveBorrowsBeforeMove(cg, sym)?;
                        }
                    },
                    else => checkBorrowOnExprImpl(cg, inner)?,
                }
            }
        },
        .Bin => |b0| {
            let cur_id = expr_id;
            while (cur_id != NO_NODE) {
                switch (cg.pool.getExpr(cur_id)) {
                    .Bin => |b| {
                        checkBorrowOnExprImpl(cg, b.right)?;
                        if (b.op == BinaryOp.Assign) {
                            checkAssignmentMutationAllowed(cg, b.left, "assignment '='")?;
                            break;
                        }
                        cur_id = b.left;
                    },
                    else => {
                        checkBorrowOnExprImpl(cg, cur_id)?;
                        break;
                    },
                }
            }
            * = b0;
        },
        .Call => |c| {
            checkBorrowOnExprImpl(cg, c.callee)?;
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                checkBorrowOnExprImpl(cg, aids[i])?;
            }
        },
        .Member => |mid| {
            checkReadAllowed(cg, expr_id)?;
            checkBorrowOnExprImpl(cg, cg.pool.getMemberExpr(mid).obj)?;
        },
        .Index => |idx| {
            checkBorrowOnExprImpl(cg, idx.obj)?;
            checkBorrowOnExprImpl(cg, idx.index)?;
        },
        .Slice => |s| {
            checkBorrowOnExprImpl(cg, s.obj)?;
            if (s.start != NO_NODE) checkBorrowOnExprImpl(cg, s.start)?;
            if (s.end != NO_NODE) checkBorrowOnExprImpl(cg, s.end)?;
        },
        .Question => |e| checkBorrowOnExprImpl(cg, e)?,
        .Unwrap => |e| checkBorrowOnExprImpl(cg, e)?,
        .Deref => |e| checkBorrowOnExprImpl(cg, e)?,
        .BitNot => |e| checkBorrowOnExprImpl(cg, e)?,
        .Neg => |e| checkBorrowOnExprImpl(cg, e)?,
        .ErrWrap => |e| checkBorrowOnExprImpl(cg, e)?,
        .BoxNew => |e| checkBorrowOnExprImpl(cg, e)?,
        .Await => |e| checkBorrowOnExprImpl(cg, e)?,
        .ComptimeExpr => |e| checkBorrowOnExprImpl(cg, e)?,
        .Cast => |c| checkBorrowOnExprImpl(cg, c.expr)?,
        .Downcast => |dcid| checkBorrowOnExprImpl(cg, cg.pool.getDowncastExpr(dcid).obj)?,
        .NullCoalesce => |nc| {
            checkBorrowOnExprImpl(cg, nc.left)?;
            checkBorrowOnExprImpl(cg, nc.right)?;
        },
        .QuestionFallback => |qf| {
            checkBorrowOnExprImpl(cg, qf.expr)?;
            checkBorrowOnExprImpl(cg, qf.fallback)?;
        },
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            checkBorrowOnExprImpl(cg, i.cond)?;
            checkBorrowOnExprImpl(cg, i.cons)?;
            if (i.alt != NO_NODE) checkBorrowOnExprImpl(cg, i.alt)?;
        },
        else => {},
    }
}

// ============================================================================
// Expression Borrow-Info Extraction (`extractExprBorrowInfo`)
// ============================================================================

fn pushUniqueSource(
    cg: *Codegen,
    out: *ManagedVec<BorrowSource>,
    root: []const u8,
    field: ([]const u8)?,
): RaiiColError!void {
    const f_s = field orelse "";
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        const cur = out.items[i];
        if (std.mem.eql(u8, cg.strSlice(cur.root), root)
            && std.mem.eql(u8, cg.strSlice(cur.field), f_s))
        {
            return;
        }
    }
    out.push(BorrowSource{
        root: cg.internStr(root)?,
        field: cg.internStr(f_s)?,
    })?;
}

pub fn extractExprBorrowInfo(cg: *Codegen, expr_id: ExprId): RaiiColError!BorrowInfo {
    let info = BorrowInfo.init(cg.alloc);
    if (cg.fast_borrow_path || expr_id == NO_NODE) return info;

    switch (cg.pool.getExpr(expr_id)) {
        .Downcast => |dcid| {
            const dc = cg.pool.getDowncastExpr(dcid);
            info.is_mut = dc.is_mut;
            if (dc.obj != NO_NODE) {
                switch (cg.pool.getExpr(dc.obj)) {
                    .Ident => |id| pushUniqueSource(cg, &info.sources, cg.astIdentText(id), null)?,
                    else => {},
                }
            }
            return info;
        },
        .Question => |e| return extractExprBorrowInfo(cg, e),
        .Unwrap => |e| return extractExprBorrowInfo(cg, e),
        .QuestionFallback => |qf| return extractExprBorrowInfo(cg, qf.expr),
        .NullCoalesce => |nc| return extractExprBorrowInfo(cg, nc.left),
        .Catch => |cid| return extractExprBorrowInfo(cg, cg.pool.getCatchExpr(cid).expr),
        .Borrow => |b| {
            info.is_mut = b.is_mut;
            if (b.expr == NO_NODE) return info;
            switch (cg.pool.getExpr(b.expr)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (cg.local_trampolines.contains(sym) || isStaticClassField(cg, sym)) {
                        return info;
                    }
                    if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_") || isClassField(cg, sym)) {
                        if (b.is_mut && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
                            let msg = OwnedBytes.init(cg.alloc);
                            msg.appendFmt(
                                "Cannot take mutable borrow '*' of '{s}' in a read-only method (add '*_' as first parameter)",
                                .{sym},
                            )?;
                            reportErr(cg, id.span, msg.asSlice())?;
                        }
                        if (isClassField(cg, sym)) {
                            pushUniqueSource(cg, &info.sources, "this", sym)?;
                            pushUniqueSource(cg, &info.sources, "_", sym)?;
                        } else {
                            pushUniqueSource(cg, &info.sources, "this", null)?;
                            pushUniqueSource(cg, &info.sources, "_", null)?;
                        }
                        return info;
                    }
                    pushUniqueSource(cg, &info.sources, sym, null)?;
                    return info;
                },
                .Member => {
                    const mp = extractMemberPath(cg, b.expr)?;
                    if (mp.has_root) {
                        const root = cg.strSlice(mp.root);
                        const fld_opt: ([]const u8)? = if (mp.has_field) cg.strSlice(mp.field) else null;
                        if (std.mem.eql(u8, root, "this") || std.mem.eql(u8, root, "_")) {
                            if (b.is_mut && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
                                let msg = OwnedBytes.init(cg.alloc);
                                msg.appendFmt(
                                    "Cannot take mutable borrow '*{s}.{s}' in a read-only method (add '*_' as first parameter)",
                                    .{ root, fld_opt orelse "" },
                                )?;
                                reportErr(cg, cg.current_stmt_span, msg.asSlice())?;
                            }
                            pushUniqueSource(cg, &info.sources, "this", fld_opt)?;
                            pushUniqueSource(cg, &info.sources, "_", fld_opt)?;
                            return info;
                        }
                        pushUniqueSource(cg, &info.sources, root, fld_opt)?;
                    }
                    return info;
                },
                else => return info,
            }
        },
        .Slice => |s| {
            if (s.obj != NO_NODE) {
                switch (cg.pool.getExpr(s.obj)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (cg.current_fn_params.contains(sym)) {
                            info.is_mut = cg.mutable_fn_params.contains(sym) || isParamMutSliceOrPtr(cg, sym);
                            pushUniqueSource(cg, &info.sources, sym, null)?;
                            return info;
                        }
                        const vt = cg.getVarType(sym);
                        if (vt != NO_NODE) {
                            switch (cg.pool.getType(vt)) {
                                .FixedArray => |fa| {
                                    let is_zero_len = switch (fa.size) {
                                        .Literal => |n| n == 0,
                                        else => false,
                                    };
                                    if (!is_zero_len && s.start != NO_NODE && s.end != NO_NODE) {
                                        switch (cg.pool.getExpr(s.start)) {
                                            .Lit => |la| switch (la) {
                                                .Int => |a| switch (cg.pool.getExpr(s.end)) {
                                                    .Lit => |lb| switch (lb) {
                                                        .Int => |b| { if (a == b) is_zero_len = true; },
                                                        else => {},
                                                    },
                                                    else => {},
                                                },
                                                else => {},
                                            },
                                            else => {},
                                        }
                                    }
                                    if (is_zero_len) return info;
                                    info.is_mut = !cg.const_vars.contains(sym);
                                    pushUniqueSource(cg, &info.sources, sym, null)?;
                                    return info;
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
            return info;
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            info.is_ref_struct = cg.var_is_ref_struct.contains(sym);
            if (cg.current_fn_params.contains(sym)) {
                info.is_mut = cg.mutable_fn_params.contains(sym) || isParamMutSliceOrPtr(cg, sym);
                pushUniqueSource(cg, &info.sources, sym, null)?;
            }
            return info;
        },
        .New => |call| {
            if (call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |cid| {
                        if (cg.ref_classes.contains(cg.astIdentText(cid))) {
                            info.is_ref_struct = true;
                            const aids = cg.pool.getIdSlice(call.args);
                            let i: usize = 0;
                            while (i < aids.len) : (i += 1) {
                                switch (cg.pool.getExpr(aids[i])) {
                                    .Borrow => |b| {
                                        const mp = extractMemberPath(cg, b.expr)?;
                                        if (mp.has_root) {
                                            const fld_opt: ([]const u8)? = if (mp.has_field) cg.strSlice(mp.field) else null;
                                            pushUniqueSource(cg, &info.sources, cg.strSlice(mp.root), fld_opt)?;
                                        }
                                        if (b.is_mut) info.is_mut = true;
                                    },
                                    .Ident => |aid| {
                                        pushUniqueSource(cg, &info.sources, cg.astIdentText(aid), null)?;
                                    },
                                    else => {},
                                }
                            }
                        }
                    },
                    else => {},
                }
            }
            return info;
        },
        .Call => |call| {
            return extractCallBorrowInfo(cg, call.callee, call.args);
        },
        else => return info,
    }
}

fn isParamMutSliceOrPtr(cg: *Codegen, sym: []const u8): bool {
    const vt = cg.getVarType(sym);
    if (vt == NO_NODE) return false;
    switch (cg.pool.getType(vt)) {
        .Array, .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr => return true,
        .BorrowType => |bt| return bt.is_mut,
        else => return false,
    }
}

fn isPrimitiveBorrowType(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    return switch (cg.pool.getType(tid)) {
        .U8, .I8, .U16, .I16, .U32, .I32, .U64, .I64, .F32, .F64, .Bool, .String => true,
        else => false,
    };
}

fn isSliceOfPrimitive(cg: *Codegen, is_mut: bool, inner: TypeId): bool {
    if (is_mut || inner == NO_NODE) return false;
    return switch (cg.pool.getType(inner)) {
        .Array => |elem| isPrimitiveBorrowType(cg, elem),
        else => isPrimitiveBorrowType(cg, inner),
    };
}

fn extractCallBorrowInfo(cg: *Codegen, callee: ExprId, args_r: IdRange): RaiiColError!BorrowInfo {
    let info = BorrowInfo.init(cg.alloc);
    if (callee == NO_NODE) return info;
    const aids = cg.pool.getIdSlice(args_r);
    switch (cg.pool.getExpr(callee)) {
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            const prop = cg.astIdentText(mem.prop);
            if (isAllocatingMemberCall(cg, mem)) return info;
            if (mem.obj != NO_NODE) {
                switch (cg.pool.getExpr(mem.obj)) {
                    .Ident => |oid| {
                        const osym = cg.astIdentText(oid);
                        if (tname := resolveVarTypeName(cg, osym)) {
                            const lm_opt = lookupMethod(cg, tname, prop)?;
                            if (lm := lm_opt) {
                                if (lm.ret_ty != NO_NODE) {
                                    switch (cg.pool.getType(lm.ret_ty)) {
                                        .BorrowType => |bt| {
                                            info.is_mut = bt.is_mut;
                                            const lt_ids = cg.pool.getIdSlice(bt.lifetimes);
                                            let binds_recv = lt_ids.len == 0;
                                            let lti: usize = 0;
                                            while (lti < lt_ids.len) : (lti += 1) {
                                                const lt_s = cg.astStrText(cg.pool.getStr(lt_ids[lti]));
                                                if (std.mem.eql(u8, lt_s, "this") || std.mem.eql(u8, lt_s, "_")) {
                                                    binds_recv = true;
                                                }
                                            }
                                            if (!isSliceOfPrimitive(cg, bt.is_mut, bt.inner) && binds_recv) {
                                                const f_opt = findMethodBorrowedField(cg, tname, prop)?;
                                                const f_s: ([]const u8)? = if (fv := f_opt) cg.strSlice(fv) else null;
                                                if (std.mem.eql(u8, osym, "this") || std.mem.eql(u8, osym, "_")) {
                                                    pushUniqueSource(cg, &info.sources, "this", f_s)?;
                                                    pushUniqueSource(cg, &info.sources, "_", f_s)?;
                                                } else {
                                                    pushUniqueSource(cg, &info.sources, osym, f_s)?;
                                                }
                                            }
                                            if (lt_ids.len > 0) {
                                                const pids = cg.pool.getIdSlice(lm.params);
                                                let non_recv_idx: usize = 0;
                                                let pi: usize = 0;
                                                while (pi < pids.len) : (pi += 1) {
                                                    const p = cg.pool.getParam(pids[pi]);
                                                    const pname = cg.astIdentText(p.ident);
                                                    if (std.mem.eql(u8, pname, "this")
                                                        || std.mem.eql(u8, pname, "_")
                                                        || std.mem.eql(u8, pname, "self"))
                                                    {
                                                        continue;
                                                    }
                                                    let k: usize = 0;
                                                    while (k < lt_ids.len) : (k += 1) {
                                                        const lt_s = cg.astStrText(cg.pool.getStr(lt_ids[k]));
                                                        if (std.mem.eql(u8, pname, lt_s) && non_recv_idx < aids.len) {
                                                            switch (cg.pool.getExpr(aids[non_recv_idx])) {
                                                                .Ident => |aid| pushUniqueSource(cg, &info.sources, cg.astIdentText(aid), null)?,
                                                                else => {},
                                                            }
                                                        }
                                                    }
                                                    non_recv_idx += 1;
                                                }
                                            }
                                            return info;
                                        },
                                        .Ref => |cid| {
                                            if (cg.ref_classes.contains(cg.astIdentText(cid))) {
                                                info.is_ref_struct = true;
                                                info.is_mut = lm.receiver_mode == ReceiverMode.Mut;
                                                pushUniqueSource(cg, &info.sources, osym, null)?;
                                                return info;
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
            if (isSlicePassthroughMemberCall(prop)) {
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    const sub = extractExprBorrowInfo(cg, aids[i])?;
                    let j: usize = 0;
                    while (j < sub.sources.len) : (j += 1) {
                        const s = sub.sources.items[j];
                        const fs: ([]const u8)? = if (s.field.isEmpty()) null else cg.strSlice(s.field);
                        pushUniqueSource(cg, &info.sources, cg.strSlice(s.root), fs)?;
                    }
                }
            }
            return info;
        },
        .Ident => |fid| {
            const sym = cg.astIdentText(fid);
            if ((std.mem.eql(u8, sym, "@fieldParentPtr")
                || std.mem.eql(u8, sym, "@alignCast")
                || std.mem.eql(u8, sym, "@ptrCast")) && aids.len > 0)
            {
                return extractExprBorrowInfo(cg, aids[aids.len - 1]);
            }
            if (std.mem.eql(u8, sym, "@as") && aids.len > 1) {
                return extractExprBorrowInfo(cg, aids[1]);
            }
            if (sig_fid := cg.fn_sigs.get(sym)) {
                const sig = cg.pool.getFunc(sig_fid);
                if (sig.return_type != NO_NODE && !isFfiOpaqueOrRawPtrBorrow(cg, sig.return_type)) {
                    let is_borrow_ret = false;
                    let ret_is_mut = false;
                    let lifetimes = IdRange.empty();
                    switch (cg.pool.getType(sig.return_type)) {
                        .BorrowType => |bt| {
                            is_borrow_ret = true;
                            ret_is_mut = bt.is_mut;
                            lifetimes = bt.lifetimes;
                        },
                        .Optional => |inner| {
                            if (inner != NO_NODE) {
                                switch (cg.pool.getType(inner)) {
                                    .BorrowType => |bt| {
                                        is_borrow_ret = true;
                                        ret_is_mut = bt.is_mut;
                                        lifetimes = bt.lifetimes;
                                    },
                                    else => {},
                                }
                            }
                        },
                        .ErrorUnion => |inner| {
                            if (inner != NO_NODE) {
                                switch (cg.pool.getType(inner)) {
                                    .BorrowType => |bt| {
                                        is_borrow_ret = true;
                                        ret_is_mut = bt.is_mut;
                                        lifetimes = bt.lifetimes;
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                    if (is_borrow_ret) {
                        info.is_mut = ret_is_mut;
                        const pids = cg.pool.getIdSlice(sig.params);
                        const lt_ids = cg.pool.getIdSlice(lifetimes);
                        if (lt_ids.len > 0) {
                            let li: usize = 0;
                            while (li < lt_ids.len) : (li += 1) {
                                const lt_name = cg.astStrText(cg.pool.getStr(lt_ids[li]));
                                let pi: usize = 0;
                                while (pi < pids.len && pi < aids.len) : (pi += 1) {
                                    const p = cg.pool.getParam(pids[pi]);
                                    if (std.mem.eql(u8, cg.astIdentText(p.ident), lt_name)) {
                                        collectArgSources(cg, aids[pi], p.ty, sig.return_type, &info.sources)?;
                                    }
                                }
                            }
                        } else if (ret_mask := findFnReturnedBorrowMask(cg, sig_fid)?) {
                            let pi: usize = 0;
                            while (pi < pids.len && pi < aids.len && pi < 64) : (pi += 1) {
                                const bit: u64 = @as(u64, 1) << @as(u6, @intCast(pi));
                                if ((ret_mask & bit) == 0) continue;
                                const p = cg.pool.getParam(pids[pi]);
                                if (isComptimeOrTypeParam(cg, p.ty, p.is_comptime)
                                    || isAllocatorType(cg, p.ty)
                                    || isEnumOrScalarValueParam(cg, p.ty)
                                    || isFfiOpaqueOrRawPtrBorrow(cg, p.ty))
                                {
                                    continue;
                                }
                                collectArgSources(cg, aids[pi], p.ty, sig.return_type, &info.sources)?;
                            }
                        } else {
                            // Check if any parameter is an allocator (external heap-allocating fn)
                            let has_alloc = false;
                            let pi: usize = 0;
                            while (pi < pids.len) : (pi += 1) {
                                if (isAllocatorType(cg, cg.pool.getParam(pids[pi]).ty)) {
                                    has_alloc = true;
                                    break;
                                }
                            }
                            if (!has_alloc) {
                                const has_mut_out = hasMatchingMutOutSlice(cg, sig.params, sig.return_type);
                                pi = 0;
                                while (pi < pids.len && pi < aids.len) : (pi += 1) {
                                    const p = cg.pool.getParam(pids[pi]);
                                    if (isComptimeOrTypeParam(cg, p.ty, p.is_comptime)
                                        || isEnumOrScalarValueParam(cg, p.ty)
                                        || isFfiOpaqueOrRawPtrBorrow(cg, p.ty))
                                    {
                                        continue;
                                    }
                                    if (has_mut_out && isImmutSliceParam(cg, p.ty)) continue;
                                    if (p.ty != NO_NODE) {
                                        switch (cg.pool.getType(p.ty)) {
                                            .Ref, .BorrowType, .String, .Array => {
                                                collectArgSources(cg, aids[pi], p.ty, sig.return_type, &info.sources)?;
                                            },
                                            else => {},
                                        }
                                    }
                                }
                            }
                        }
                        return info;
                    }
                }
            }
            return info;
        },
        else => return info,
    }
}

fn isScalarPrimNode(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    return switch (cg.pool.getType(tid)) {
        .U8, .I8, .U16, .I16, .U32, .I32, .U64, .I64, .I128, .U128, .ISize, .USize, .F32, .F64, .Bool => true,
        else => false,
    };
}

fn unwrapOptOrErrType(cg: *Codegen, tid: TypeId): TypeId {
    if (tid == NO_NODE) return NO_NODE;
    return switch (cg.pool.getType(tid)) {
        .Optional => |inner| inner,
        .ErrorUnion => |inner| inner,
        .ResultType => |r| r.ok_ty,
        else => tid,
    };
}

fn collectArgSources(
    cg: *Codegen,
    arg_id: ExprId,
    param_ty: TypeId,
    ret_ty: TypeId,
    out: *ManagedVec<BorrowSource>,
): RaiiColError!void {
    if (arg_id == NO_NODE
        || isAllocatorType(cg, param_ty)
        || isEnumOrScalarValueParam(cg, param_ty)
        || isFfiOpaqueOrRawPtrBorrow(cg, param_ty))
    {
        return;
    }
    const unwrapped_ret = unwrapOptOrErrType(cg, ret_ty);
    // A mutable return reference/slice cannot borrow from a read-only input parameter.
    const ret_is_mut_ref_or_slice = unwrapped_ret != NO_NODE && switch (cg.pool.getType(unwrapped_ret)) {
        .Array => true,
        .BorrowType => |bt| bt.is_mut,
        else => false,
    };
    const param_is_immut_ref_or_slice = param_ty != NO_NODE && switch (cg.pool.getType(param_ty)) {
        .String => true,
        .BorrowType => |bt| !bt.is_mut,
        else => false,
    };
    if (ret_is_mut_ref_or_slice && param_is_immut_ref_or_slice) return;

    // A scalar borrow parameter (e.g. `pos: *usize`) cannot produce a slice-like return (`[]const u8`).
    const is_scalar_borrow_param = param_ty != NO_NODE && switch (cg.pool.getType(param_ty)) {
        .BorrowType => |bt| isScalarPrimNode(cg, bt.inner),
        else => false,
    };
    const is_slice_like_ret = unwrapped_ret != NO_NODE && switch (cg.pool.getType(unwrapped_ret)) {
        .Array, .String => true,
        .BorrowType => |bt| bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
            .Array, .String => true,
            else => false,
        },
        else => false,
    };
    if (is_scalar_borrow_param && is_slice_like_ret) return;

    const unwrapped_param = if (param_ty != NO_NODE) switch (cg.pool.getType(param_ty)) {
        .Optional => |inner| inner,
        else => param_ty,
    } else NO_NODE;
    const param_is_slice = unwrapped_param != NO_NODE && switch (cg.pool.getType(unwrapped_param)) {
        .String, .Array => true,
        .BorrowType => |bt| bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
            .Array, .String => true,
            else => false,
        },
        else => false,
    };
    const ret_is_immut_primitive_slice = unwrapped_ret != NO_NODE && switch (cg.pool.getType(unwrapped_ret)) {
        .String => true,
        .BorrowType => |bt| !bt.is_mut && bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
            .Array => |elem| isScalarPrimNode(cg, elem) || (elem != NO_NODE && cg.pool.getType(elem) == .String),
            .String => true,
            else => false,
        },
        else => false,
    };
    const param_is_mut_struct_borrow = param_ty != NO_NODE && switch (cg.pool.getType(param_ty)) {
        .BorrowType => |bt| bt.is_mut && bt.inner != NO_NODE && cg.pool.getType(bt.inner) == .Ref,
        else => false,
    };
    if (ret_is_immut_primitive_slice && param_is_mut_struct_borrow) {
        switch (cg.pool.getExpr(arg_id)) {
            .Ident => |aid| {
                if (cg.current_fn_params.contains(cg.astIdentText(aid))) return;
            },
            else => {},
        }
    }

    switch (cg.pool.getExpr(arg_id)) {
        .Ident => |aid| {
            const sym = cg.astIdentText(aid);
            if (!cg.locals.contains(sym) && isBuiltinTypeName(sym)) return;
            if (isStructSliceOrPtrField(cg, param_ty, sym)) return;
            // Passing a local slice variable by value copies its fat pointer header `{ ptr, len }`
            // and never takes the address of the local slot itself (unless it is a stack FixedArray).
            if (param_is_slice && !cg.current_fn_params.contains(sym)) {
                const vt = cg.getVarType(sym);
                const is_local_stack_buf = vt != NO_NODE && cg.pool.getType(vt) == .FixedArray;
                if (!is_local_stack_buf) return;
            }
            pushUniqueSource(cg, out, sym, null)?;
        },
        .Borrow => |b| {
            if (b.expr != NO_NODE) {
                switch (cg.pool.getExpr(b.expr)) {
                    .Ident => |aid| {
                        const sym = cg.astIdentText(aid);
                        if (!cg.local_trampolines.contains(sym) && !isStaticClassField(cg, sym)) {
                            pushUniqueSource(cg, out, sym, null)?;
                        }
                    },
                    else => {
                        const sub = extractExprBorrowInfo(cg, arg_id)?;
                        let j: usize = 0;
                        while (j < sub.sources.len) : (j += 1) {
                            const s = sub.sources.items[j];
                            const fs: ([]const u8)? = if (s.field.isEmpty()) null else cg.strSlice(s.field);
                            pushUniqueSource(cg, out, cg.strSlice(s.root), fs)?;
                        }
                    },
                }
            }
        },
        else => {
            const sub = extractExprBorrowInfo(cg, arg_id)?;
            let j: usize = 0;
            while (j < sub.sources.len) : (j += 1) {
                const s = sub.sources.items[j];
                const fs: ([]const u8)? = if (s.field.isEmpty()) null else cg.strSlice(s.field);
                pushUniqueSource(cg, out, cg.strSlice(s.root), fs)?;
            }
        },
    }
}
