// cpc_cp/src/codegen/types_infer_helper.cp
// Non-recursive helper routines for `types_infer.cp`: mock-map cloning, primitive
// cast recognition, `Self`/`@This()` resolution, overloaded function signature
// resolution, reflection/class field lookup, and while-break value discovery.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, StmtId, TypeId, TypeNode, ErrorType,
    ResultTypeNode, BorrowTypeNode, RawPtrType, ExprId,
} from "../ast.cp";
import { Codegen } from "./state.cp";
import { mapErrorType, typeFromNameStatic } from "./types_map.cp";

pub fn cloneMockMap(alloc: std.mem.Allocator, src: *ManagedStringMap<TypeId>): RaiiColError!ManagedStringMap<TypeId> {
    let dst = ManagedStringMap<TypeId>.init(alloc);
    const n = src.slotCount();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (src.isOccupied(i)) {
            dst.put(src.keyAt(i), src.valueAt(i))?;
        }
    }
    return dst;
}

pub fn splitBaseName(sym: []const u8): []const u8 {
    let i: usize = 0;
    while (i < sym.len) : (i += 1) {
        if (sym[i] == '<' || sym[i] == '(') return sym[0..i];
    }
    return sym;
}

pub fn mkRefType(cg: *Codegen, span: Span, name: []const u8): RaiiColError!TypeId {
    const id = cg.pool.makeIdent(span, name)?;
    return cg.pool.pushType(TypeNode{ Ref: id });
}

pub fn isIntTypeId(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    switch (cg.pool.getType(tid)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize => return true,
        else => return false,
    }
}

pub fn isPrimCastType(name: []const u8): TypeNode? {
    if (std.mem.eql(u8, name, "i8")) return TypeNode.I8;
    if (std.mem.eql(u8, name, "u8")) return TypeNode.U8;
    if (std.mem.eql(u8, name, "i16")) return TypeNode.I16;
    if (std.mem.eql(u8, name, "u16")) return TypeNode.U16;
    if (std.mem.eql(u8, name, "i32")) return TypeNode.I32;
    if (std.mem.eql(u8, name, "u32")) return TypeNode.U32;
    if (std.mem.eql(u8, name, "i64")) return TypeNode.I64;
    if (std.mem.eql(u8, name, "u64")) return TypeNode.U64;
    if (std.mem.eql(u8, name, "i128")) return TypeNode.I128;
    if (std.mem.eql(u8, name, "u128")) return TypeNode.U128;
    if (std.mem.eql(u8, name, "isize")) return TypeNode.ISize;
    if (std.mem.eql(u8, name, "usize")) return TypeNode.USize;
    if (std.mem.eql(u8, name, "f32")) return TypeNode.F32;
    if (std.mem.eql(u8, name, "f64")) return TypeNode.F64;
    if (std.mem.eql(u8, name, "bool")) return TypeNode.Bool;
    return null;
}

pub fn unwrapBorrowSharedPtr(cg: *Codegen, start: TypeId): TypeId {
    let cur = start;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .Shared => |inner| { cur = inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            else => break,
        }
    }
    return cur;
}

pub fn unwrapBorrowOnly(cg: *Codegen, start: TypeId): TypeId {
    let cur = start;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            else => break,
        }
    }
    return cur;
}

pub fn lookupClassFieldType(cg: *Codegen, class_name: []const u8, prop: []const u8): TypeId {
    if (cid := cg.class_defs.get(class_name)) {
        const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
        let i: usize = 0;
        while (i < fids.len) : (i += 1) {
            const f = cg.pool.getField(fids[i]);
            if (std.mem.eql(u8, cg.astIdentText(f.ident), prop)) {
                return f.ty;
            }
        }
    }
    return NO_NODE;
}

pub fn lookupReflectMemberType(cg: *Codegen, tname: []const u8, prop: []const u8): RaiiColError!TypeId {
    if (std.mem.eql(u8, tname, "TypeInfo")) {
        if (std.mem.eql(u8, prop, "fields")) {
            const fi = mkRefType(cg, Span.empty(), "FieldInfo")?;
            return cg.pool.pushType(TypeNode{ Array: fi });
        }
        if (std.mem.eql(u8, prop, "methods")) {
            const mi = mkRefType(cg, Span.empty(), "MethodInfo")?;
            return cg.pool.pushType(TypeNode{ Array: mi });
        }
        if (std.mem.eql(u8, prop, "name")) return cg.pool.pushType(TypeNode.String);
        if (std.mem.eql(u8, prop, "isRef")) return cg.pool.pushType(TypeNode.Bool);
        if (std.mem.eql(u8, prop, "meta")) return mkRefType(cg, Span.empty(), "Map");
    } else if (std.mem.eql(u8, tname, "FieldInfo")) {
        if (std.mem.eql(u8, prop, "name") || std.mem.eql(u8, prop, "typeName")) {
            return cg.pool.pushType(TypeNode.String);
        }
        if (std.mem.eql(u8, prop, "meta")) return mkRefType(cg, Span.empty(), "Map");
    } else if (std.mem.eql(u8, tname, "MethodInfo")) {
        if (std.mem.eql(u8, prop, "name") || std.mem.eql(u8, prop, "returnTypeName")) {
            return cg.pool.pushType(TypeNode.String);
        }
        if (std.mem.eql(u8, prop, "isAsync") || std.mem.eql(u8, prop, "isStatic")) {
            return cg.pool.pushType(TypeNode.Bool);
        }
        if (std.mem.eql(u8, prop, "paramNames")) {
            const st = cg.pool.pushType(TypeNode.String)?;
            return cg.pool.pushType(TypeNode{ Array: st });
        }
        if (std.mem.eql(u8, prop, "meta")) return mkRefType(cg, Span.empty(), "Map");
    }
    return NO_NODE;
}

// ============================================================================
// `resolveThisType` & `isVectorExpr`
// ============================================================================

pub fn resolveThisType(cg: *Codegen, ty_id: TypeId, concrete: []const u8): RaiiColError!TypeId {
    if (ty_id == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "@This()")
                || std.mem.eql(u8, sym, "Self")
                || std.mem.eql(u8, sym, "This"))
            {
                return mkRefType(cg, id.span, concrete);
            }
            return ty_id;
        },
        .Optional => |inner| return cg.pool.pushType(TypeNode{ Optional: resolveThisType(cg, inner, concrete)? }),
        .ErrorUnion => |inner| return cg.pool.pushType(TypeNode{ ErrorUnion: resolveThisType(cg, inner, concrete)? }),
        .ResultType => |rt| return cg.pool.pushType(TypeNode{
            ResultType: ResultTypeNode{
                ok_ty: resolveThisType(cg, rt.ok_ty, concrete)?,
                err_ty: rt.err_ty,
            },
        }),
        .RawPtr => |rp| return cg.pool.pushType(TypeNode{
            RawPtr: RawPtrType{
                inner: resolveThisType(cg, rp.inner, concrete)?,
                depth: rp.depth,
            },
        }),
        .BorrowType => |bt| return cg.pool.pushType(TypeNode{
            BorrowType: BorrowTypeNode{
                inner: resolveThisType(cg, bt.inner, concrete)?,
                is_mut: bt.is_mut,
                lifetimes: bt.lifetimes,
            },
        }),
        .Array => |inner| return cg.pool.pushType(TypeNode{ Array: resolveThisType(cg, inner, concrete)? }),
        else => return ty_id,
    }
}


pub fn resolveOverloadedFnSig(cg: *Codegen, name: []const u8, arg_count: usize): RaiiColError!u32 {
    const head = cg.fn_sigs_all_heads.get(name) orelse NO_NODE;
    if (head == NO_NODE) return cg.fn_sigs.get(name) orelse NO_NODE;
    // Collect candidate FuncIds (stored in reverse insertion order in linked list; reverse to match Rust Vec order)
    let rev = ManagedVec<u32>.init(cg.alloc);
    let cur = head;
    while (cur != NO_NODE) {
        const node = cg.fn_sigs_all_nodes.items[cur as usize];
        rev.push(node.func_id)?;
        cur = node.next;
    }
    if (rev.len <= 1) return cg.fn_sigs.get(name) orelse NO_NODE;
    let sigs = ManagedVec<u32>.init(cg.alloc);
    let ri = rev.len;
    while (ri > 0) {
        ri -= 1;
        sigs.push(rev.items[ri])?;
    }

    // Determine expected error type from try_catch_target or current_fn_ret_ty
    let has_exp_err = false;
    let exp_err = ErrorType.DefaultError;
    if (cg.has_try_catch_target) {
        has_exp_err = true;
        exp_err = cg.try_catch_target.err_ty;
    } else if (cg.current_fn_ret_ty != NO_NODE) {
        switch (cg.pool.getType(cg.current_fn_ret_ty)) {
            .ResultType => |rt| {
                has_exp_err = true;
                exp_err = rt.err_ty;
            },
            else => {},
        }
    }

    if (has_exp_err) {
        let exp_buf = OwnedBytes.init(cg.alloc);
        mapErrorType(cg, exp_err, &exp_buf)?;
        const exp_name = exp_buf.asSlice();
        // 1. Exact arg count + matching error type
        let i: usize = 0;
        while (i < sigs.len) : (i += 1) {
            const f = cg.pool.getFunc(sigs.items[i]);
            if (f.params.len as usize == arg_count && sigMatchesErrName(cg, f.return_type, exp_name)?) {
                return sigs.items[i];
            }
        }
        // 2. Any arg count + matching error type
        i = 0;
        while (i < sigs.len) : (i += 1) {
            const f = cg.pool.getFunc(sigs.items[i]);
            if (sigMatchesErrName(cg, f.return_type, exp_name)?) return sigs.items[i];
        }
        // 3. Exact arg count + any error/result
        i = 0;
        while (i < sigs.len) : (i += 1) {
            const f = cg.pool.getFunc(sigs.items[i]);
            if (f.params.len as usize == arg_count && isErrOrResult(cg, f.return_type)) return sigs.items[i];
        }
        // 4. Any error/result
        i = 0;
        while (i < sigs.len) : (i += 1) {
            const f = cg.pool.getFunc(sigs.items[i]);
            if (isErrOrResult(cg, f.return_type)) return sigs.items[i];
        }
        return cg.fn_sigs.get(name) orelse NO_NODE;
    }

    if (cg.current_fn_ret_ty != NO_NODE) {
        switch (cg.pool.getType(cg.current_fn_ret_ty)) {
            .ErrorUnion => {
                let i: usize = 0;
                while (i < sigs.len) : (i += 1) {
                    const f = cg.pool.getFunc(sigs.items[i]);
                    if (f.params.len as usize == arg_count && isErrOrResult(cg, f.return_type)) return sigs.items[i];
                }
                i = 0;
                while (i < sigs.len) : (i += 1) {
                    const f = cg.pool.getFunc(sigs.items[i]);
                    if (isErrOrResult(cg, f.return_type)) return sigs.items[i];
                }
            },
            .Optional => {
                let i: usize = 0;
                while (i < sigs.len) : (i += 1) {
                    const f = cg.pool.getFunc(sigs.items[i]);
                    if (f.params.len as usize == arg_count && f.return_type != NO_NODE) {
                        switch (cg.pool.getType(f.return_type)) {
                            .Optional => return sigs.items[i],
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
    }

    let i: usize = 0;
    while (i < sigs.len) : (i += 1) {
        const f = cg.pool.getFunc(sigs.items[i]);
        if (f.params.len as usize == arg_count) return sigs.items[i];
    }
    return cg.fn_sigs.get(name) orelse NO_NODE;
}

fn sigMatchesErrName(cg: *Codegen, ret_ty: TypeId, exp_name: []const u8): RaiiColError!bool {
    if (ret_ty == NO_NODE) return false;
    switch (cg.pool.getType(ret_ty)) {
        .ResultType => |rt| {
            let buf = OwnedBytes.init(cg.alloc);
            mapErrorType(cg, rt.err_ty, &buf)?;
            return std.mem.eql(u8, buf.asSlice(), exp_name);
        },
        else => return false,
    }
}

fn isErrOrResult(cg: *Codegen, ret_ty: TypeId): bool {
    if (ret_ty == NO_NODE) return false;
    switch (cg.pool.getType(ret_ty)) {
        .ErrorUnion, .ResultType => return true,
        else => return false,
    }
}


pub fn upsertFieldId(cg: *Codegen, list: *ManagedVec<u32>, fid: u32): RaiiColError!void {
    const new_name = cg.astIdentText(cg.pool.getField(fid).ident);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getField(list.items[i]).ident), new_name)) {
            list.items[i] = fid;
            return;
        }
    }
    list.push(fid)?;
}


pub fn findBreakVal(cg: *Codegen, sid: StmtId): ExprId {
    if (sid == NO_NODE) return NO_NODE;
    switch (cg.pool.getStmt(sid)) {
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (cg.pool.getExpr(eid)) {
                    .Break => |br| return br.value,
                    .LabeledBreak => |lbid| return cg.pool.getLabeledBreak(lbid).value,
                    else => {},
                }
            }
            return NO_NODE;
        },
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            const c = findBreakVal(cg, ifs.cons);
            if (c != NO_NODE) return c;
            return findBreakVal(cg, ifs.alt);
        },
        .Block => |b| return findBreakValInRange(cg, b.body),
        .UnsafeBlock => |b| return findBreakValInRange(cg, b.body),
        .While => |wid| return findBreakVal(cg, cg.pool.getWhileStmt(wid).body),
        else => return NO_NODE,
    }
}

fn findBreakValInRange(cg: *Codegen, body: IdRange): ExprId {
    const sids = cg.pool.getIdSlice(body);
    let i = sids.len;
    while (i > 0) {
        i -= 1;
        const found = findBreakVal(cg, sids[i]);
        if (found != NO_NODE) return found;
    }
    return NO_NODE;
}

/// Handles non-arrow method return types for `Mutex`, `RwLock`, `Atomic`, and guard types.
pub fn inferSyncPrimitiveCall(cg: *Codegen, sym: []const u8, prop: []const u8, prop_span: Span): RaiiColError!TypeId {
    if (std.mem.startsWith(u8, sym, "Mutex<") && sym[sym.len - 1] == '>') {
        const inner_sym = sym[6 .. sym.len - 1];
        if (std.mem.eql(u8, prop, "lock") || std.mem.eql(u8, prop, "tryLock")) {
            let b = OwnedBytes.init(cg.alloc);
            b.appendSlice("LockGuard<")?;
            b.appendSlice(inner_sym)?;
            b.appendByte('>')?;
            const g = mkRefType(cg, prop_span, b.asSlice())?;
            if (std.mem.eql(u8, prop, "tryLock")) return cg.pool.pushType(TypeNode{ Optional: g });
            return g;
        }
        if (std.mem.eql(u8, prop, "isLocked")) return cg.pool.pushType(TypeNode.Bool);
    } else if (std.mem.eql(u8, sym, "Mutex")) {
        if (std.mem.eql(u8, prop, "tryLock") || std.mem.eql(u8, prop, "isLocked")) return cg.pool.pushType(TypeNode.Bool);
        if (std.mem.eql(u8, prop, "lock") || std.mem.eql(u8, prop, "unlock")) return cg.pool.pushType(TypeNode.Void);
    } else if (std.mem.startsWith(u8, sym, "RwLock<") && sym[sym.len - 1] == '>') {
        const inner_sym = sym[7 .. sym.len - 1];
        if (std.mem.eql(u8, prop, "read") || std.mem.eql(u8, prop, "tryRead")) {
            let b = OwnedBytes.init(cg.alloc);
            b.appendSlice("ReadGuard<")?;
            b.appendSlice(inner_sym)?;
            b.appendByte('>')?;
            const g = mkRefType(cg, prop_span, b.asSlice())?;
            if (std.mem.eql(u8, prop, "tryRead")) return cg.pool.pushType(TypeNode{ Optional: g });
            return g;
        }
        if (std.mem.eql(u8, prop, "write") || std.mem.eql(u8, prop, "tryWrite")) {
            let b = OwnedBytes.init(cg.alloc);
            b.appendSlice("WriteGuard<")?;
            b.appendSlice(inner_sym)?;
            b.appendByte('>')?;
            const g = mkRefType(cg, prop_span, b.asSlice())?;
            if (std.mem.eql(u8, prop, "tryWrite")) return cg.pool.pushType(TypeNode{ Optional: g });
            return g;
        }
        if (std.mem.eql(u8, prop, "isReadLocked") || std.mem.eql(u8, prop, "isWriteLocked")) return cg.pool.pushType(TypeNode.Bool);
    } else if (std.mem.eql(u8, sym, "RwLock")) {
        if (std.mem.eql(u8, prop, "tryLock") || std.mem.eql(u8, prop, "tryLockShared")
            || std.mem.eql(u8, prop, "isReadLocked") || std.mem.eql(u8, prop, "isWriteLocked"))
        {
            return cg.pool.pushType(TypeNode.Bool);
        }
        if (std.mem.eql(u8, prop, "lock") || std.mem.eql(u8, prop, "unlock")
            || std.mem.eql(u8, prop, "lockShared") || std.mem.eql(u8, prop, "unlockShared"))
        {
            return cg.pool.pushType(TypeNode.Void);
        }
    } else if (std.mem.startsWith(u8, sym, "Atomic<") && sym[sym.len - 1] == '>') {
        const inner_sym = sym[7 .. sym.len - 1];
        if (std.mem.eql(u8, prop, "load") || std.mem.eql(u8, prop, "swap")
            || std.mem.eql(u8, prop, "add") || std.mem.eql(u8, prop, "sub")
            || std.mem.eql(u8, prop, "inc") || std.mem.eql(u8, prop, "dec")
            || std.mem.eql(u8, prop, "and") || std.mem.eql(u8, prop, "or") || std.mem.eql(u8, prop, "xor"))
        {
            return typeFromNameStatic(cg, inner_sym);
        }
        if (std.mem.eql(u8, prop, "cas") || std.mem.eql(u8, prop, "compareAndSwap") || std.mem.eql(u8, prop, "testAndSet")) {
            return cg.pool.pushType(TypeNode.Bool);
        }
        if (std.mem.eql(u8, prop, "store") || std.mem.eql(u8, prop, "clear")) return cg.pool.pushType(TypeNode.Void);
    } else if (std.mem.startsWith(u8, sym, "LockGuard<")
        || std.mem.startsWith(u8, sym, "ReadGuard<")
        || std.mem.startsWith(u8, sym, "WriteGuard<"))
    {
        if (std.mem.eql(u8, prop, "release") || std.mem.eql(u8, prop, "unlock")) return cg.pool.pushType(TypeNode.Void);
    }
    return NO_NODE;
}
