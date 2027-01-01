// cpc_cp/src/codegen/types_meta.cp
// 1:1 lossless port of `cpc/src/codegen/types/mod.rs` (type alias resolution,
// error-set mapping & compatibility, RAII/Copy/vector/numeric predicates,
// drop snippets, null-narrowing extractors, generic substitution, method lookup,
// and display formatting). Re-exported by `types_map.cp`.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Ident, Function,
    TypeId, TypeNode, ErrorType, BorrowTypeNode, RawPtrType,
    StmtId, ExprId, BinaryOp,
} from "../ast.cp";
import { ReceiverMode } from "./prelude.cp";
import {
    Codegen, CgStr, CgRange, CgNamedStrList,
} from "./state.cp";

fn isAsciiDigit(b: u8): bool { return b >= '0' && b <= '9'; }

pub fn splitBeforeGenericOrCall(sym: []const u8): []const u8 {
    let i: usize = 0;
    while (i < sym.len) : (i += 1) {
        if (sym[i] == '<' || sym[i] == '(') {
            return sym[0..i];
        }
    }
    return sym;
}

pub fn trimLeftChars(s: []const u8, ch: u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && s[i] == ch) : (i += 1) {}
    return s[i..];
}

pub fn trimLeftOptAndStar(s: []const u8): []const u8 {
    const no_q = trimLeftChars(s, '?');
    return trimLeftChars(no_q, '*');
}

pub fn isAllAsciiUpper(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < 'A' || s[i] > 'Z') return false;
    }
    return true;
}

pub fn isCustomIntIdent(s: []const u8): bool {
    if (s.len <= 1 || (s[0] != 'u' && s[0] != 'i')) return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        if (!isAsciiDigit(s[i])) return false;
    }
    return true;
}

pub fn mapVectorShortName(name: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, name, "u8x16")) return "@Vector(16, u8)";
    if (std.mem.eql(u8, name, "u8x32")) return "@Vector(32, u8)";
    if (std.mem.eql(u8, name, "u8x64")) return "@Vector(64, u8)";
    if (std.mem.eql(u8, name, "i16x8")) return "@Vector(8, i16)";
    if (std.mem.eql(u8, name, "i16x16")) return "@Vector(16, i16)";
    if (std.mem.eql(u8, name, "i32x4")) return "@Vector(4, i32)";
    if (std.mem.eql(u8, name, "i32x8")) return "@Vector(8, i32)";
    if (std.mem.eql(u8, name, "u32x4")) return "@Vector(4, u32)";
    if (std.mem.eql(u8, name, "u32x8")) return "@Vector(8, u32)";
    if (std.mem.eql(u8, name, "f32x4")) return "@Vector(4, f32)";
    if (std.mem.eql(u8, name, "f32x8")) return "@Vector(8, f32)";
    if (std.mem.eql(u8, name, "f32x16")) return "@Vector(16, f32)";
    if (std.mem.eql(u8, name, "f64x2")) return "@Vector(2, f64)";
    if (std.mem.eql(u8, name, "f64x4")) return "@Vector(4, f64)";
    return null;
}

// ============================================================================
// Standalone Type Parsing Helper (Safe Pool Interning)
// ============================================================================


pub fn resolveTypeAliasDeep(cg: *Codegen, start_ty: TypeId): TypeId {
    let ty = start_ty;
    let depth: usize = 0;
    while (depth < 20 && ty != NO_NODE) {
        switch (cg.pool.getType(ty)) {
            .Aligned => |al| {
                ty = al.inner;
                depth += 1;
            },
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                if (ta_id := cg.type_aliases.get(sym)) {
                    ty = cg.pool.getTypeAlias(ta_id).target_ty;
                    depth += 1;
                } else {
                    break;
                }
            },
            else => break,
        }
    }
    return ty;
}

pub fn resolveTypeAliasSym(cg: *Codegen, start_sym: []const u8): []const u8 {
    let sym = start_sym;
    let depth: usize = 0;
    while (depth < 20) {
        const base = splitBeforeGenericOrCall(sym);
        const ta_opt = cg.type_aliases.get(sym) orelse cg.type_aliases.get(base);
        if (ta_id := ta_opt) {
            const target = cg.pool.getTypeAlias(ta_id).target_ty;
            if (target != NO_NODE) {
                switch (cg.pool.getType(target)) {
                    .Ref => |id| {
                        sym = cg.astIdentText(id);
                        depth += 1;
                        continue;
                    },
                    else => {},
                }
            }
        }
        break;
    }
    return sym;
}

pub fn isErrorSetName(cg: *Codegen, name: []const u8): bool {
    if (std.mem.eql(u8, name, "anyerror")
        || cg.error_sets.contains(name)
        || std.mem.startsWith(u8, name, "error{"))
    {
        return true;
    }
    let curr = name;
    let depth: usize = 0;
    while (depth < 8) : (depth += 1) {
        if (ta_id := cg.type_aliases.get(curr)) {
            const target = cg.pool.getTypeAlias(ta_id).target_ty;
            if (target != NO_NODE) {
                switch (cg.pool.getType(target)) {
                    .Ref => |tid| {
                        const tsym = cg.astIdentText(tid);
                        if (std.mem.eql(u8, tsym, "anyerror")
                            || cg.error_sets.contains(tsym)
                            || std.mem.startsWith(u8, tsym, "error{"))
                        {
                            return true;
                        }
                        curr = tsym;
                        continue;
                    },
                    else => {},
                }
            }
        }
        break;
    }
    return false;
}

pub fn mapErrorType(cg: *Codegen, err: ErrorType, out: *OwnedBytes): RaiiColError!void {
    switch (err) {
        .Named => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "Err")
                || std.mem.eql(u8, sym, "Error")
                || std.mem.eql(u8, sym, "err")
                || std.mem.eql(u8, sym, "error"))
            {
                out.appendSlice("Err")?;
            } else if (std.mem.eql(u8, sym, "AnyErr")
                || std.mem.eql(u8, sym, "anyErr")
                || std.mem.eql(u8, sym, "anyerror"))
            {
                out.appendSlice("anyerror")?;
            } else if (cg.ref_classes.contains(sym) || cg.value_classes.contains(sym)) {
                out.appendSlice(sym)?;
            } else if (cg.class_defs.contains(sym)) {
                out.appendByte('*')?;
                out.appendSlice(sym)?;
            } else {
                out.appendSlice(sym)?;
            }
        },
        .Union => |range| {
            const ids = cg.pool.getIdSlice(range);
            let has_err = false;
            let all_zig_sets = true;
            let has_qualified = false;
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const sym = cg.astIdentText(cg.pool.getIdent(ids[i]));
                if (std.mem.eql(u8, sym, "Err")
                    || std.mem.eql(u8, sym, "Error")
                    || std.mem.eql(u8, sym, "err"))
                {
                    has_err = true;
                }
                const has_dot = std.mem.indexOfScalar(u8, sym, '.') != null;
                if (has_dot) has_qualified = true;
                if (!isErrorSetName(cg, sym) && !has_dot) {
                    all_zig_sets = false;
                }
            }
            if (has_err
                && !cg.is_lib_mode
                && !has_qualified
                && !cg.error_sets.contains("Error"))
            {
                out.appendSlice("Err")?;
            } else if (all_zig_sets || has_qualified || cg.is_lib_mode) {
                out.appendByte('(')?;
                let j: usize = 0;
                while (j < ids.len) : (j += 1) {
                    if (j > 0) out.appendSlice(" || ")?;
                    const sym = cg.astIdentText(cg.pool.getIdent(ids[j]));
                    out.appendSlice(sym)?;
                }
                out.appendByte(')')?;
            } else {
                out.appendSlice("__UnionErr")?;
                let j: usize = 0;
                while (j < ids.len) : (j += 1) {
                    out.appendByte('_')?;
                    out.appendSlice(cg.astIdentText(cg.pool.getIdent(ids[j])))?;
                }
            }
        },
        .AnonSet => |range| {
            const ids = cg.pool.getIdSlice(range);
            out.appendSlice("__AnonErr")?;
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                out.appendByte('_')?;
                out.appendSlice(cg.astIdentText(cg.pool.getIdent(ids[i])))?;
            }
        },
        .BoxDyn => |id| {
            out.appendSlice(cg.astIdentText(id))?;
        },
        .DefaultError => {
            out.appendSlice("Err")?;
        },
        .AnyErr => {
            out.appendSlice("anyerror")?;
        },
    }
}

pub fn isNativeErrorUnionErr(cg: *Codegen, err: ErrorType): RaiiColError!bool {
    let err_buf = OwnedBytes.init(cg.alloc);
    mapErrorType(cg, err, &err_buf)?;
    const err_str = err_buf.asSlice();
    let qualified_is_non_error = false;
    const dot_opt = std.mem.lastIndexOfScalar(u8, err_str, '.');
    if (dot_idx := dot_opt) {
        const last = err_str[dot_idx + 1 ..];
        if (!isErrorSetName(cg, last)
            && (cg.class_defs.contains(last) || cg.enum_defs.contains(last)))
        {
            qualified_is_non_error = true;
        }
    }
    return cg.is_lib_mode
        || (dot_opt != null && !qualified_is_non_error)
        || std.mem.eql(u8, err_str, "anyerror")
        || isErrorSetName(cg, err_str)
        || (err_str.len > 0 && err_str[0] == '(');
}

pub fn errorTypeToCpType(cg: *Codegen, err: ErrorType): RaiiColError!TypeId {
    switch (err) {
        .Named => |id| return cg.pool.pushType(TypeNode{ Ref: id }),
        .BoxDyn => |id| return cg.pool.pushType(TypeNode{ BoxDyn: id }),
        .DefaultError => {
            const id = cg.pool.makeIdent(Span.empty(), "Err")?;
            return cg.pool.pushType(TypeNode{ Ref: id });
        },
        .AnyErr => {
            const id = cg.pool.makeIdent(Span.empty(), "anyerror")?;
            return cg.pool.pushType(TypeNode{ Ref: id });
        },
        .AnonSet, .Union => {
            let buf = OwnedBytes.init(cg.alloc);
            mapErrorType(cg, err, &buf)?;
            const id = cg.pool.makeIdent(Span.empty(), buf.asSlice())?;
            return cg.pool.pushType(TypeNode{ Ref: id });
        },
    }
}

pub fn isExplicitPtrType(cg: *Codegen, ty_id: TypeId): bool {
    return isExplicitPtrTypeDepth(cg, ty_id, 0);
}

fn isExplicitPtrTypeDepth(cg: *Codegen, ty_id: TypeId, depth: usize): bool {
    if (depth > 8 || ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .BorrowType, .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr => return true,
        .Ref => |id| {
            if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                return isExplicitPtrTypeDepth(cg, cg.pool.getTypeAlias(ta_id).target_ty, depth + 1);
            }
            return false;
        },
        else => return false,
    }
}

pub fn isOptionalType(cg: *Codegen, ty_id: TypeId): bool {
    const resolved = resolveTypeAliasDeep(cg, ty_id);
    if (resolved == NO_NODE) return false;
    switch (cg.pool.getType(resolved)) {
        .Optional => return true,
        else => return false,
    }
}

pub fn unwrapOptional(cg: *Codegen, ty_id: TypeId): TypeId {
    if (ty_id == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(ty_id)) {
        .Optional => |inner| return inner,
        else => return ty_id,
    }
}

pub fn isErrorUnionType(cg: *Codegen, ty_id: TypeId): bool {
    const resolved = resolveTypeAliasDeep(cg, ty_id);
    if (resolved == NO_NODE) return false;
    switch (cg.pool.getType(resolved)) {
        .ErrorUnion, .ResultType => return true,
        else => return false,
    }
}

pub fn unwrapErrorUnion(cg: *Codegen, ty_id: TypeId): TypeId {
    const resolved = resolveTypeAliasDeep(cg, ty_id);
    if (resolved == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(resolved)) {
        .ErrorUnion => |inner| return inner,
        .ResultType => |rt| return rt.ok_ty,
        else => return resolved,
    }
}

pub fn isNumericType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .I8, .U8, .I16, .U16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize, .F32, .F64 => return true,
        else => return false,
    }
}

pub fn isScalarOrPrimitiveType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .I8, .U8, .I16, .U16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize, .F32, .F64,
        .Bool, .Void, .String, .RawPtr, .BorrowType => return true,
        .FixedArray => |fa| return isScalarOrPrimitiveType(cg, fa.elem),
        .Array => |inner| return isScalarOrPrimitiveType(cg, inner),
        .Optional => |inner| return isScalarOrPrimitiveType(cg, inner),
        else => return false,
    }
}

pub fn isRawPtrOrBorrowType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .BorrowType, .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr => return true,
        .Optional => |inner| return isRawPtrOrBorrowType(cg, inner),
        else => return false,
    }
}

pub fn isVectorType(cg: *Codegen, ty_id: TypeId): bool {
    let cur = ty_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth <= 8) {
        depth += 1;
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            .Shared => |inner| { cur = inner; },
            .Ref => |id| {
                const name = cg.astIdentText(id);
                if (std.mem.startsWith(u8, name, "@Vector(") || mapVectorShortName(name) != null) {
                    return true;
                }
                if (ta_id := cg.type_aliases.get(name)) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                } else {
                    return false;
                }
            },
            else => return false,
        }
    }
    return false;
}

pub fn typeFromNameStatic(cg: *Codegen, name: []const u8): RaiiColError!TypeId {
    if (std.mem.eql(u8, name, "i8")) return cg.pool.pushType(TypeNode.I8);
    if (std.mem.eql(u8, name, "u8")) return cg.pool.pushType(TypeNode.U8);
    if (std.mem.eql(u8, name, "i16")) return cg.pool.pushType(TypeNode.I16);
    if (std.mem.eql(u8, name, "u16")) return cg.pool.pushType(TypeNode.U16);
    if (std.mem.eql(u8, name, "i32")) return cg.pool.pushType(TypeNode.I32);
    if (std.mem.eql(u8, name, "u32")) return cg.pool.pushType(TypeNode.U32);
    if (std.mem.eql(u8, name, "i64")) return cg.pool.pushType(TypeNode.I64);
    if (std.mem.eql(u8, name, "u64")) return cg.pool.pushType(TypeNode.U64);
    if (std.mem.eql(u8, name, "i128")) return cg.pool.pushType(TypeNode.I128);
    if (std.mem.eql(u8, name, "u128")) return cg.pool.pushType(TypeNode.U128);
    if (std.mem.eql(u8, name, "isize")) return cg.pool.pushType(TypeNode.ISize);
    if (std.mem.eql(u8, name, "usize")) return cg.pool.pushType(TypeNode.USize);
    if (std.mem.eql(u8, name, "f32")) return cg.pool.pushType(TypeNode.F32);
    if (std.mem.eql(u8, name, "f64")) return cg.pool.pushType(TypeNode.F64);
    if (std.mem.eql(u8, name, "bool")) return cg.pool.pushType(TypeNode.Bool);
    if (std.mem.eql(u8, name, "string")) return cg.pool.pushType(TypeNode.String);
    const id = cg.pool.makeIdent(Span.empty(), name)?;
    return cg.pool.pushType(TypeNode{ Ref: id });
}

pub fn fixedOrVecElemType(cg: *Codegen, ty_id: TypeId): RaiiColError!TypeId {
    if (ty_id == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(ty_id)) {
        .FixedArray => |fa| return fa.elem,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (sym.len > 0 && sym[0] == '[') {
                const close_opt = std.mem.indexOfScalar(u8, sym, ']');
                if (idx := close_opt) {
                    let rest = sym[idx + 1 ..];
                    if (std.mem.startsWith(u8, rest, "const ")) {
                        rest = rest[6..];
                    }
                    return typeFromNameStatic(cg, std.mem.trim(u8, rest, " \t"));
                }
            }
            if (std.mem.startsWith(u8, sym, "@Vector(")) {
                const comma_opt = std.mem.indexOfScalar(u8, sym, ',');
                if (cidx := comma_opt) {
                    let rest = sym[cidx + 1 ..];
                    if (rest.len > 0 && rest[rest.len - 1] == ')') {
                        rest = rest[0 .. rest.len - 1];
                    }
                    return typeFromNameStatic(cg, std.mem.trim(u8, rest, " \t"));
                }
            }
            return NO_NODE;
        },
        else => return NO_NODE,
    }
}

pub fn fnv1aTypeId(name: []const u8): u64 {
    let hash: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        hash ^= name[i] as u64;
        hash *%= 0x100000001b3;
    }
    return hash;
}

pub fn methodIsZeroArgDestructor(cg: *Codegen, f: Function): bool {
    return !f.is_static && std.mem.eql(u8, cg.astIdentText(f.ident), "__cp_deinit");
}

pub fn methodIsZeroArgErrDestructor(cg: *Codegen, f: Function): bool {
    return !f.is_static && std.mem.eql(u8, cg.astIdentText(f.ident), "__cp_errdeinit");
}

pub fn currentFnReturnsErrorUnion(cg: *Codegen): RaiiColError!bool {
    if (cg.current_fn_ret_ty == NO_NODE) return false;
    switch (cg.pool.getType(cg.current_fn_ret_ty)) {
        .ErrorUnion => return true,
        .ResultType => |rt| return isNativeErrorUnionErr(cg, rt.err_ty),
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            const resolved = resolveTypeAliasSym(cg, sym);
            return std.mem.indexOfScalar(u8, sym, '!') != null
                || std.mem.indexOfScalar(u8, resolved, '!') != null;
        },
        else => return false,
    }
}

fn isBuiltinRaiiName(sym: []const u8): bool {
    return std.mem.startsWith(u8, sym, "LockGuard")
        || std.mem.startsWith(u8, sym, "ReadGuard")
        || std.mem.startsWith(u8, sym, "WriteGuard")
        || std.mem.eql(u8, sym, "Map")
        || std.mem.eql(u8, sym, "Dict")
        || std.mem.eql(u8, sym, "Set")
        || std.mem.eql(u8, sym, "HashMap")
        || std.mem.eql(u8, sym, "HashSet")
        || std.mem.eql(u8, sym, "VecDeque")
        || std.mem.eql(u8, sym, "BinaryHeap")
        || std.mem.eql(u8, sym, "BTreeMap")
        || std.mem.eql(u8, sym, "BTreeSet")
        || std.mem.eql(u8, sym, "RegExp");
}

pub fn isBuiltinRaiiType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    let cur = ty_id;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .Optional => |inner| { cur = inner; },
            else => break,
        }
    }
    if (cur == NO_NODE) return false;
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.class_defs.contains(sym)) return false;
            return isBuiltinRaiiName(sym);
        },
        else => return false,
    }
}

pub fn isRefcountedType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    let cur = ty_id;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .Optional => |inner| { cur = inner; },
            else => break,
        }
    }
    if (cur == NO_NODE) return false;
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "SharedTensor")) return true;
            if (cid := cg.class_defs.get(sym)) {
                const cls = cg.pool.getClass(cid);
                const metas = cg.pool.getIdSlice(cls.meta);
                let mi: usize = 0;
                while (mi < metas.len) : (mi += 1) {
                    const mn = cg.astIdentText(cg.pool.getMetaItem(metas[mi]).name);
                    if (std.mem.eql(u8, mn, "refCount") || std.mem.eql(u8, mn, "refcount")) {
                        return true;
                    }
                }
                let has_retain = false;
                let has_release = false;
                const mids = cg.pool.getIdSlice(cls.methods);
                let k: usize = 0;
                while (k < mids.len) : (k += 1) {
                    const mn = cg.astIdentText(cg.pool.getFunc(mids[k]).ident);
                    if (std.mem.eql(u8, mn, "retain") || std.mem.eql(u8, mn, "ref")) has_retain = true;
                    if (std.mem.eql(u8, mn, "release") || std.mem.eql(u8, mn, "deref")) has_release = true;
                }
                return has_retain && has_release;
            }
            return false;
        },
        else => return false,
    }
}

pub fn typeHasRelease(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    if (isRawPtrOrBorrowType(cg, ty_id)) return false;
    let cur = ty_id;
    let depth: usize = 0;
    while (depth < 20 && cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .Optional => |inner| {
                cur = inner;
                depth += 1;
                continue;
            },
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                const base = splitBeforeGenericOrCall(sym);
                const ta_opt = cg.type_aliases.get(sym) orelse cg.type_aliases.get(base);
                if (ta_id := ta_opt) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                    depth += 1;
                    continue;
                }
            },
            else => {},
        }
        break;
    }
    if (cur == NO_NODE || isRawPtrOrBorrowType(cg, cur) || isScalarOrPrimitiveType(cg, cur)) {
        return false;
    }
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            const base = splitBeforeGenericOrCall(sym);
            if (cg.raii_types.contains(sym) || cg.raii_types.contains(base)) {
                return true;
            }
            const cid_opt = cg.class_defs.get(sym) orelse cg.class_defs.get(base);
            if (cid := cid_opt) {
                const cls = cg.pool.getClass(cid);
                const mids = cg.pool.getIdSlice(cls.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    if (methodIsZeroArgDestructor(cg, cg.pool.getFunc(mids[i]))) {
                        return true;
                    }
                }
                return false;
            }
            return std.mem.eql(u8, sym, "SharedTensor") || isBuiltinRaiiName(sym);
        },
        .BoxDyn => return true,
        else => return false,
    }
}

pub fn typeHasErrRelease(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    if (isRawPtrOrBorrowType(cg, ty_id)) return false;
    let cur = ty_id;
    let depth: usize = 0;
    while (depth < 20 && cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .Optional => |inner| {
                cur = inner;
                depth += 1;
                continue;
            },
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                const base = splitBeforeGenericOrCall(sym);
                const ta_opt = cg.type_aliases.get(sym) orelse cg.type_aliases.get(base);
                if (ta_id := ta_opt) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                    depth += 1;
                    continue;
                }
            },
            else => {},
        }
        break;
    }
    if (cur == NO_NODE || isRawPtrOrBorrowType(cg, cur) || isScalarOrPrimitiveType(cg, cur)) {
        return false;
    }
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            const base = splitBeforeGenericOrCall(sym);
            const cid_opt = cg.class_defs.get(sym) orelse cg.class_defs.get(base);
            if (cid := cid_opt) {
                const cls = cg.pool.getClass(cid);
                const mids = cg.pool.getIdSlice(cls.methods);
                let i: usize = 0;
                while (i < mids.len) : (i += 1) {
                    if (methodIsZeroArgErrDestructor(cg, cg.pool.getFunc(mids[i]))) {
                        return true;
                    }
                }
            }
            return false;
        },
        else => return false,
    }
}

/// Returns `true` if `ty_id` owns a deterministic RAII destructor (`~init()` or builtin RAII).
pub fn isRaiiType(cg: *Codegen, ty_id: TypeId): bool {
    return typeHasRelease(cg, ty_id) || typeHasErrRelease(cg, ty_id);
}

pub fn isCopyType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return true;
    if (isScalarOrPrimitiveType(cg, ty_id) || isRawPtrOrBorrowType(cg, ty_id)) {
        return true;
    }
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.enum_defs.contains(sym)) return true;
            if (typeHasRelease(cg, ty_id) || typeHasErrRelease(cg, ty_id)) return false;
            if (cid := cg.class_defs.get(sym)) {
                const cls = cg.pool.getClass(cid);
                if (cls.is_union || cg.value_classes.contains(sym)) {
                    const fids = cg.pool.getIdSlice(cls.fields);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        const f = cg.pool.getField(fids[i]);
                        if (!f.is_static && !isCopyType(cg, f.ty)) return false;
                    }
                    return true;
                }
                return false;
            }
            return true;
        },
        .BoxDyn => return false,
        .Optional => |inner| return isCopyType(cg, inner),
        .Tuple => |elems| {
            const ids = cg.pool.getIdSlice(elems);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (!isCopyType(cg, ids[i])) return false;
            }
            return true;
        },
        else => return true,
    }
}

// ============================================================================
// CP -> Zig Type Mapping (`cpc/src/codegen/types/map_type.rs` 1:1)
// ============================================================================


fn isNullExpr(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| {
            switch (l) {
                .Null => return true,
                else => return false,
            }
        },
        .Ident => |id| return std.mem.eql(u8, cg.astIdentText(id), "null"),
        else => return false,
    }
}

fn pushNonSentinelIdent(cg: *Codegen, eid: ExprId, out: *ManagedVec<CgStr>): RaiiColError!void {
    if (eid == NO_NODE) return;
    switch (cg.pool.getExpr(eid)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (!std.mem.eql(u8, sym, "null") && !std.mem.eql(u8, sym, "undefined")) {
                out.push(cg.internStr(sym)?)?;
            }
        },
        else => {},
    }
}

pub fn extractNotNullVars(cg: *Codegen, expr_id: ExprId, out: *ManagedVec<CgStr>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (cg.pool.getExpr(expr_id)) {
        .Bin => |b| {
            if (b.op == BinaryOp.NotEq) {
                if (isNullExpr(cg, b.right)) {
                    pushNonSentinelIdent(cg, b.left, out)?;
                } else if (isNullExpr(cg, b.left)) {
                    pushNonSentinelIdent(cg, b.right, out)?;
                }
            } else if (b.op == BinaryOp.LogicalAnd) {
                extractNotNullVars(cg, b.left, out)?;
                extractNotNullVars(cg, b.right, out)?;
            }
        },
        .Builtin => |call| {
            const aids = cg.pool.getIdSlice(call.args);
            if (std.mem.eql(u8, cg.astStrText(call.name), "@not") && aids.len == 1) {
                extractIsNullVars(cg, aids[0], out)?;
            }
        },
        else => {},
    }
}

pub fn extractIsNullVars(cg: *Codegen, expr_id: ExprId, out: *ManagedVec<CgStr>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (cg.pool.getExpr(expr_id)) {
        .Bin => |b| {
            if (b.op == BinaryOp.Eq) {
                if (isNullExpr(cg, b.right)) {
                    pushNonSentinelIdent(cg, b.left, out)?;
                } else if (isNullExpr(cg, b.left)) {
                    pushNonSentinelIdent(cg, b.right, out)?;
                }
            } else if (b.op == BinaryOp.LogicalOr) {
                extractIsNullVars(cg, b.left, out)?;
                extractIsNullVars(cg, b.right, out)?;
            }
        },
        .Builtin => |call| {
            const aids = cg.pool.getIdSlice(call.args);
            if (std.mem.eql(u8, cg.astStrText(call.name), "@not") && aids.len == 1) {
                extractNotNullVars(cg, aids[0], out)?;
            }
        },
        else => {},
    }
}

pub fn buildDropCallSnippetWithMethod(
    alloc: std.mem.Allocator,
    var_expr: []const u8,
    method_name: []const u8,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "const __T = @TypeOf({s}); " ++
        "if (@typeInfo(__T) == .optional) {{ " ++
        "if ({s}) |__cp_opt_v| {{ " ++
        "const __OptT = @TypeOf(__cp_opt_v); " ++
        "if (@typeInfo(__OptT) == .pointer and @typeInfo(__OptT).pointer.size == .one and !@typeInfo(__OptT).pointer.is_const) {{ " ++
        "const __CpChild = @typeInfo(__OptT).pointer.child; " ++
        "if (@typeInfo(__CpChild) == .@\"struct\" and @hasDecl(__CpChild, \"{s}\")) {{ __cp_opt_v.{s}(); }} " ++
        "}} else if (@typeInfo(__OptT) == .@\"struct\" and @hasDecl(__OptT, \"{s}\")) {{ " ++
        "var _drop_val = __cp_opt_v; _drop_val.{s}(); " ++
        "}} }} }} " ++
        "else if (@typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and !@typeInfo(__T).pointer.is_const) {{ " ++
        "const __CpChild = @typeInfo(__T).pointer.child; " ++
        "if (@typeInfo(__CpChild) == .@\"struct\" and @hasDecl(__CpChild, \"{s}\")) {{ {s}.{s}(); }} " ++
        "}} else if (@typeInfo(__T) == .@\"struct\" and @hasDecl(__T, \"{s}\")) {{ " ++
        "var _drop_val = {s}; _drop_val.{s}(); }}",
        .{ var_expr, var_expr, method_name, method_name, method_name, method_name, method_name, var_expr, method_name, method_name, var_expr, method_name },
    )?;
    return out;
}

pub fn buildDropCallSnippet(alloc: std.mem.Allocator, var_expr: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt("cp_drop({s});", .{var_expr})?;
    return out;
}

pub fn buildErrDropCallSnippet(alloc: std.mem.Allocator, var_expr: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt("cp_errdrop({s});", .{var_expr})?;
    return out;
}

pub fn checkTypeValidityAndCollectErrors(cg: *Codegen, ty_id: TypeId): RaiiColError!void {
    if (ty_id == NO_NODE) return;
    switch (cg.pool.getType(ty_id)) {
        .BareDyn => |tr| {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendSlice("Bare 'dyn ")?;
            msg.appendSlice(cg.astIdentText(tr))?;
            msg.appendSlice("' cannot be placed on the stack; wrap it in 'Box<dyn ")?;
            msg.appendSlice(cg.astIdentText(tr))?;
            msg.appendSlice(">'")?;
            cg.reportErrorAt(tr.span, msg.asSlice())?;
        },
        .ResultType => |rt| {
            checkTypeValidityAndCollectErrors(cg, rt.ok_ty)?;
            switch (rt.err_ty) {
                .AnonSet => |ids_range| {
                    let zname = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, rt.err_ty, &zname)?;
                    const z_s = zname.asSlice();
                    let found = false;
                    let i: usize = 0;
                    while (i < cg.anon_err_sets.len) : (i += 1) {
                        if (std.mem.eql(u8, cg.strSlice(cg.anon_err_sets.items[i].name), z_s)) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        const ids = cg.pool.getIdSlice(ids_range);
                        const start = cg.str_list_pool.len as u32;
                        let k: usize = 0;
                        while (k < ids.len) : (k += 1) {
                            const s = cg.internStr(cg.astIdentText(cg.pool.getIdent(ids[k])))?;
                            cg.str_list_pool.push(s)?;
                        }
                        cg.anon_err_sets.push(CgNamedStrList{
                            name: cg.internStr(z_s)?,
                            items: CgRange{ start: start, len: ids.len as u32 },
                        })?;
                    }
                },
                .Union => |ids_range| {
                    const ids = cg.pool.getIdSlice(ids_range);
                    let has_err = false;
                    let all_err_sets = true;
                    let k: usize = 0;
                    while (k < ids.len) : (k += 1) {
                        const sym = cg.astIdentText(cg.pool.getIdent(ids[k]));
                        if (std.mem.eql(u8, sym, "Err")
                            || std.mem.eql(u8, sym, "Error")
                            || std.mem.eql(u8, sym, "err"))
                        {
                            has_err = true;
                        }
                        if (!isErrorSetName(cg, sym)) all_err_sets = false;
                    }
                    if (!has_err && !all_err_sets) {
                        let zname = OwnedBytes.init(cg.alloc);
                        mapErrorType(cg, rt.err_ty, &zname)?;
                        const z_s = zname.asSlice();
                        let found = false;
                        let i: usize = 0;
                        while (i < cg.union_err_sets.len) : (i += 1) {
                            if (std.mem.eql(u8, cg.strSlice(cg.union_err_sets.items[i].name), z_s)) {
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            const start = cg.str_list_pool.len as u32;
                            let j: usize = 0;
                            while (j < ids.len) : (j += 1) {
                                const s = cg.internStr(cg.astIdentText(cg.pool.getIdent(ids[j])))?;
                                cg.str_list_pool.push(s)?;
                            }
                            cg.union_err_sets.push(CgNamedStrList{
                                name: cg.internStr(z_s)?,
                                items: CgRange{ start: start, len: ids.len as u32 },
                            })?;
                        }
                    }
                },
                else => {},
            }
        },
        .Optional => |inner| checkTypeValidityAndCollectErrors(cg, inner)?,
        .Array => |inner| checkTypeValidityAndCollectErrors(cg, inner)?,
        .Shared => |inner| checkTypeValidityAndCollectErrors(cg, inner)?,
        .ErrorUnion => |inner| checkTypeValidityAndCollectErrors(cg, inner)?,
        .RawPtr => |rp| checkTypeValidityAndCollectErrors(cg, rp.inner)?,
        .BorrowType => |bt| checkTypeValidityAndCollectErrors(cg, bt.inner)?,
        .Tuple => |ts| {
            const ids = cg.pool.getIdSlice(ts);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                checkTypeValidityAndCollectErrors(cg, ids[i])?;
            }
        },
        .Object => |fs| {
            const fids = cg.pool.getIdSlice(fs);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                checkTypeValidityAndCollectErrors(cg, cg.pool.getField(fids[i]).ty)?;
            }
        },
        else => {},
    }
}

pub fn scanStmtTypes(cg: *Codegen, stmt_id: StmtId): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (cg.pool.getStmt(stmt_id)) {
        .Var => |vid| {
            const vd = cg.pool.getVarDecl(vid);
            if (vd.ty != NO_NODE) checkTypeValidityAndCollectErrors(cg, vd.ty)?;
        },
        .Block => |b| scanBlockTypes(cg, b.body)?,
        .UnsafeBlock => |b| scanBlockTypes(cg, b.body)?,
        .ArenaBlock => |b| scanBlockTypes(cg, b.body)?,
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            scanStmtTypes(cg, ifs.cons)?;
            if (ifs.alt != NO_NODE) scanStmtTypes(cg, ifs.alt)?;
        },
        .While => |wid| scanStmtTypes(cg, cg.pool.getWhileStmt(wid).body)?,
        .For => |fid| scanStmtTypes(cg, cg.pool.getForStmt(fid).body)?,
        .Match => |mid| {
            const aids = cg.pool.getIdSlice(cg.pool.getMatchExpr(mid).arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                scanStmtTypes(cg, cg.pool.getMatchArm(aids[i]).body)?;
            }
        },
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            scanBlockTypes(cg, tc.try_block.body)?;
            if (tc.catch_body != NO_NODE) scanStmtTypes(cg, tc.catch_body)?;
        },
        else => {},
    }
}

fn scanBlockTypes(cg: *Codegen, body: IdRange): RaiiColError!void {
    const sids = cg.pool.getIdSlice(body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        scanStmtTypes(cg, sids[i])?;
    }
}

pub fn verifyErrorTypeCompatibility(cg: *Codegen, src: ErrorType, dst: ErrorType): RaiiColError!bool {
    let src_buf = OwnedBytes.init(cg.alloc);
    let dst_buf = OwnedBytes.init(cg.alloc);
    mapErrorType(cg, src, &src_buf)?;
    mapErrorType(cg, dst, &dst_buf)?;
    const src_name = src_buf.asSlice();
    const dst_name = dst_buf.asSlice();
    const src_res = resolveTypeAliasSym(cg, src_name);
    const dst_res = resolveTypeAliasSym(cg, dst_name);
    if (std.mem.eql(u8, src_name, dst_name)
        || std.mem.eql(u8, src_res, dst_res)
        || std.mem.eql(u8, dst_name, "Error")
        || std.mem.eql(u8, dst_name, "Err")
        || std.mem.eql(u8, dst_name, "anyerror")
        || std.mem.eql(u8, dst_name, "AnyErr"))
    {
        return true;
    }
    switch (src) {
        .Named => |s_id| {
            const s_sym = cg.astIdentText(s_id);
            switch (dst) {
                .Union => |d_range| {
                    const dids = cg.pool.getIdSlice(d_range);
                    let i: usize = 0;
                    while (i < dids.len) : (i += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(dids[i])), s_sym)) {
                            return true;
                        }
                    }
                },
                .Named => |d_id| {
                    const d_sym = cg.astIdentText(d_id);
                    if (eid := cg.enum_defs.get(d_sym)) {
                        const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                        let i: usize = 0;
                        while (i < vids.len) : (i += 1) {
                            const v = cg.pool.getEnumVariant(vids[i]);
                            if (fe := v.from_err) {
                                if (std.mem.eql(u8, cg.astIdentText(fe), s_sym)) return true;
                            }
                        }
                    }
                    if (cg.trait_defs.contains(d_sym)) {
                        if (cid := cg.class_defs.get(s_sym)) {
                            const impls = cg.pool.getIdSlice(cg.pool.getClass(cid).implements);
                            let i: usize = 0;
                            while (i < impls.len) : (i += 1) {
                                if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impls[i])), d_sym)) {
                                    return true;
                                }
                            }
                        }
                    }
                },
                .BoxDyn => |tr_id| {
                    const tr_sym = cg.astIdentText(tr_id);
                    if (std.mem.eql(u8, s_sym, tr_sym)) return true;
                    if (cid := cg.class_defs.get(s_sym)) {
                        const impls = cg.pool.getIdSlice(cg.pool.getClass(cid).implements);
                        let i: usize = 0;
                        while (i < impls.len) : (i += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impls[i])), tr_sym)) {
                                return true;
                            }
                        }
                    }
                },
                else => {},
            }
        },
        .Union => |s_range| {
            switch (dst) {
                .Union => |d_range| return idRangeSubset(cg, s_range, d_range),
                else => {},
            }
        },
        .AnonSet => |s_range| {
            switch (dst) {
                .AnonSet => |d_range| return idRangeSubset(cg, s_range, d_range),
                else => {},
            }
        },
        else => {},
    }
    return false;
}

fn idRangeSubset(cg: *Codegen, src_r: IdRange, dst_r: IdRange): bool {
    const sids = cg.pool.getIdSlice(src_r);
    const dids = cg.pool.getIdSlice(dst_r);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        const s_sym = cg.astIdentText(cg.pool.getIdent(sids[i]));
        let found = false;
        let j: usize = 0;
        while (j < dids.len) : (j += 1) {
            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(dids[j])), s_sym)) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

pub fn isClassField(cg: *Codegen, field_name: []const u8): bool {
    if (cg.locals.contains(field_name)
        || cg.var_types.contains(field_name)
        || cg.block_locals.contains(field_name)
        || cg.current_fn_params.contains(field_name)
        || cg.inline_closure_params.contains(field_name)
        || cg.var_scope_depth.contains(field_name))
    {
        return false;
    }
    if (!cg.current_class_name.isEmpty()) {
        if (cid := cg.class_defs.get(cg.strSlice(cg.current_class_name))) {
            const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f = cg.pool.getField(fids[i]);
                if (!f.is_static && std.mem.eql(u8, cg.astIdentText(f.ident), field_name)) {
                    return true;
                }
            }
        }
    }
    return false;
}

pub fn isStaticClassField(cg: *Codegen, field_name: []const u8): bool {
    if (cg.locals.contains(field_name)
        || cg.var_types.contains(field_name)
        || cg.block_locals.contains(field_name)
        || cg.current_fn_params.contains(field_name)
        || cg.inline_closure_params.contains(field_name)
        || cg.var_scope_depth.contains(field_name))
    {
        return false;
    }
    if (!cg.current_class_name.isEmpty()) {
        if (cid := cg.class_defs.get(cg.strSlice(cg.current_class_name))) {
            const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f = cg.pool.getField(fids[i]);
                if (f.is_static && std.mem.eql(u8, cg.astIdentText(f.ident), field_name)) {
                    return true;
                }
            }
        }
    }
    return false;
}

pub fn substituteGenericType(
    cg: *Codegen,
    ty_id: TypeId,
    subst: *ManagedStringMap<CgStr>,
): RaiiColError!TypeId {
    if (ty_id == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (rep_cg := subst.get(sym)) {
                const rep = cg.strSlice(rep_cg);
                if (std.mem.eql(u8, rep, "[]const u8")) {
                    return cg.pool.pushType(TypeNode.String);
                }
                return typeFromNameStatic(cg, rep);
            }
            const lt_opt = std.mem.indexOfScalar(u8, sym, '<');
            if (pos := lt_opt) {
                if (sym[sym.len - 1] == '>') {
                    let out = OwnedBytes.init(cg.alloc);
                    out.appendSlice(sym[0..pos])?;
                    out.appendByte('<')?;
                    const args_part = sym[pos + 1 .. sym.len - 1];
                    let start: usize = 0;
                    let idx: usize = 0;
                    let count: usize = 0;
                    while (idx <= args_part.len) : (idx += 1) {
                        if (idx == args_part.len || args_part[idx] == ',') {
                            const part = std.mem.trim(u8, args_part[start..idx], " \t");
                            start = idx + 1;
                            if (count > 0) out.appendSlice(", ")?;
                            count += 1;
                            if (rep_cg := subst.get(part)) {
                                out.appendSlice(cg.strSlice(rep_cg))?;
                            } else {
                                out.appendSlice(part)?;
                            }
                        }
                    }
                    out.appendByte('>')?;
                    const new_id = cg.pool.makeIdent(id.span, out.asSlice())?;
                    return cg.pool.pushType(TypeNode{ Ref: new_id });
                }
            }
            return ty_id;
        },
        .Optional => |inner| return cg.pool.pushType(TypeNode{ Optional: substituteGenericType(cg, inner, subst)? }),
        .ErrorUnion => |inner| return cg.pool.pushType(TypeNode{ ErrorUnion: substituteGenericType(cg, inner, subst)? }),
        .BorrowType => |bt| return cg.pool.pushType(TypeNode{
            BorrowType: BorrowTypeNode{
                inner: substituteGenericType(cg, bt.inner, subst)?,
                is_mut: bt.is_mut,
                lifetimes: bt.lifetimes,
            },
        }),
        .RawPtr => |rp| return cg.pool.pushType(TypeNode{
            RawPtr: RawPtrType{
                inner: substituteGenericType(cg, rp.inner, subst)?,
                depth: rp.depth,
            },
        }),
        .Array => |inner| return cg.pool.pushType(TypeNode{ Array: substituteGenericType(cg, inner, subst)? }),
        else => return ty_id,
    }
}

pub struct MethodLookupResult {
    pub params: IdRange = IdRange.empty(),
    pub ret_ty: TypeId = NO_NODE,
    pub receiver_mode: ReceiverMode = ReceiverMode.ReadOnly,
}

pub fn lookupMethod(
    cg: *Codegen,
    type_name: []const u8,
    method_name: []const u8,
): RaiiColError!(MethodLookupResult?) {
    const clean = trimLeftOptAndStar(type_name);
    let base_name = clean;
    let type_args_str: []const u8 = "";
    const lt_opt = std.mem.indexOfScalar(u8, clean, '<');
    if (pos := lt_opt) {
        base_name = clean[0..pos];
        let rest = clean[pos + 1 ..];
        if (rest.len > 0 && rest[rest.len - 1] == '>') rest = rest[0 .. rest.len - 1];
        type_args_str = rest;
    } else {
        const lp_opt = std.mem.indexOfScalar(u8, clean, '(');
        if (pos := lp_opt) {
            base_name = clean[0..pos];
            let rest = clean[pos + 1 ..];
            if (rest.len > 0 && rest[rest.len - 1] == ')') rest = rest[0 .. rest.len - 1];
            type_args_str = rest;
        }
    }

    if (cid := cg.class_defs.get(base_name)) {
        const cls = cg.pool.getClass(cid);
        let subst = ManagedStringMap<CgStr>.init(cg.alloc);
        const gps = cg.pool.getIdSlice(cls.generic_params);
        if (type_args_str.len > 0 && gps.len > 0) {
            let gp_idx: usize = 0;
            let start: usize = 0;
            let i: usize = 0;
            while (i <= type_args_str.len && gp_idx < gps.len) : (i += 1) {
                if (i == type_args_str.len || type_args_str[i] == ',') {
                    const arg_s = std.mem.trim(u8, type_args_str[start..i], " \t");
                    start = i + 1;
                    const gp = cg.pool.getGenericParam(gps[gp_idx]);
                    const gp_name = switch (gp) {
                        .Type => |gt| cg.astIdentText(gt.ident),
                        .Const => |gc| cg.astIdentText(gc.ident),
                    };
                    subst.put(gp_name, cg.internStr(arg_s)?)?;
                    gp_idx += 1;
                }
            }
        }
        const mids = cg.pool.getIdSlice(cls.methods);
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) {
            const m = cg.pool.getFunc(mids[mi]);
            if (std.mem.eql(u8, cg.astIdentText(m.ident), method_name)) {
                const ret_ty = if (m.return_type == NO_NODE)
                    NO_NODE
                else if (subst.isEmpty())
                    m.return_type
                else
                    substituteGenericType(cg, m.return_type, &subst)?;
                return MethodLookupResult{
                    params: m.params,
                    ret_ty: ret_ty,
                    receiver_mode: cg.getFuncReceiverMode(m),
                };
            }
        }
    }

    if (tid := cg.trait_defs.get(base_name)) {
        const tr = cg.pool.getTrait(tid);
        const mids = cg.pool.getIdSlice(tr.methods);
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) {
            const tm = cg.pool.getMethodSig(mids[mi]);
            if (std.mem.eql(u8, cg.astIdentText(tm.ident), method_name)) {
                return MethodLookupResult{
                    params: tm.params,
                    ret_ty: tm.return_type,
                    receiver_mode: cg.getSigReceiverMode(tm),
                };
            }
        }
    }
    return null;
}

pub fn resolveVarTypeName(cg: *Codegen, var_name: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, var_name, "this")
        || std.mem.eql(u8, var_name, "_")
        || std.mem.eql(u8, var_name, "self"))
    {
        if (cg.current_class_name.isEmpty()) return null;
        return cg.strSlice(cg.current_class_name);
    }
    const tid = cg.var_types.get(var_name) orelse NO_NODE;
    if (tid != NO_NODE) {
        if (sym := extractRefOrBoxDynName(cg, tid)) {
            return sym;
        }
    }
    if (z_ty := cg.getLocalZigType(var_name)) {
        const clean = trimLeftOptAndStar(z_ty);
        const base = splitBeforeGenericOrCall(clean);
        if (std.mem.eql(u8, clean, "Error")
            || cg.class_defs.contains(base)
            || cg.trait_defs.contains(base))
        {
            return clean;
        }
    }
    return null;
}

fn extractRefOrBoxDynName(cg: *Codegen, tid: TypeId): ([]const u8)? {
    if (tid == NO_NODE) return null;
    switch (cg.pool.getType(tid)) {
        .Ref => |id| return cg.astIdentText(id),
        .BoxDyn => |id| return cg.astIdentText(id),
        .RawPtr => |rp| return extractDirectRefOrBoxDyn(cg, rp.inner),
        .BorrowType => |bt| return extractDirectRefOrBoxDyn(cg, bt.inner),
        .Shared => |inner| {
            if (inner != NO_NODE) {
                switch (cg.pool.getType(inner)) {
                    .Ref => |id| return cg.astIdentText(id),
                    else => {},
                }
            }
            return null;
        },
        .Optional => |inner| {
            if (inner == NO_NODE) return null;
            switch (cg.pool.getType(inner)) {
                .Ref => |id| return cg.astIdentText(id),
                .BoxDyn => |id| return cg.astIdentText(id),
                .RawPtr => |rp| return extractDirectRefOrBoxDyn(cg, rp.inner),
                .BorrowType => |bt| return extractDirectRefOrBoxDyn(cg, bt.inner),
                else => return null,
            }
        },
        else => return null,
    }
}

fn extractDirectRefOrBoxDyn(cg: *Codegen, tid: TypeId): ([]const u8)? {
    if (tid == NO_NODE) return null;
    switch (cg.pool.getType(tid)) {
        .Ref => |id| return cg.astIdentText(id),
        .BoxDyn => |id| return cg.astIdentText(id),
        else => return null,
    }
}

pub fn typeToDisplayString(cg: *Codegen, ty_id: TypeId, out: *OwnedBytes): RaiiColError!void {
    if (ty_id == NO_NODE) {
        out.appendSlice("any")?;
        return;
    }
    switch (cg.pool.getType(ty_id)) {
        .U8 => out.appendSlice("u8")?,
        .I8 => out.appendSlice("i8")?,
        .U16 => out.appendSlice("u16")?,
        .I16 => out.appendSlice("i16")?,
        .I32 => out.appendSlice("i32")?,
        .U32 => out.appendSlice("u32")?,
        .I64 => out.appendSlice("i64")?,
        .U64 => out.appendSlice("u64")?,
        .I128 => out.appendSlice("i128")?,
        .U128 => out.appendSlice("u128")?,
        .ISize => out.appendSlice("isize")?,
        .USize => out.appendSlice("usize")?,
        .F32 => out.appendSlice("f32")?,
        .F64 => out.appendSlice("f64")?,
        .Bool => out.appendSlice("bool")?,
        .String => out.appendSlice("string")?,
        .Void => out.appendSlice("void")?,
        .Any => out.appendSlice("any")?,
        .PID => out.appendSlice("PID")?,
        .Array => |inner| {
            out.appendSlice("Array<")?;
            typeToDisplayString(cg, inner, out)?;
            out.appendByte('>')?;
        },
        .FixedArray => |fa| {
            typeToDisplayString(cg, fa.elem, out)?;
            out.appendByte('[')?;
            switch (fa.size) {
                .Literal => |n| out.appendFmt("{d}", .{n})?,
                .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
                .Expr => |sr| out.appendSlice(cg.astStrText(sr))?,
            }
            out.appendByte(']')?;
        },
        .Ref => |id| out.appendSlice(cg.astIdentText(id))?,
        .Optional => |inner| {
            out.appendByte('?')?;
            typeToDisplayString(cg, inner, out)?;
        },
        .ResultType => |rt| {
            switch (rt.err_ty) {
                .AnyErr => {
                    out.appendSlice("anyerror!")?;
                    typeToDisplayString(cg, rt.ok_ty, out)?;
                },
                .Named => |id| {
                    out.appendSlice(cg.astIdentText(id))?;
                    out.appendByte('!')?;
                    typeToDisplayString(cg, rt.ok_ty, out)?;
                },
                else => typeToDisplayString(cg, rt.ok_ty, out)?,
            }
        },
        .ErrorUnion => |inner| {
            typeToDisplayString(cg, inner, out)?;
            out.appendByte('!')?;
        },
        .BorrowType => |bt| typeToDisplayString(cg, bt.inner, out)?,
        .Shared => |inner| typeToDisplayString(cg, inner, out)?,
        .RawPtr => |rp| {
            let d: usize = 0;
            while (d < rp.depth) : (d += 1) out.appendByte('*')?;
            typeToDisplayString(cg, rp.inner, out)?;
            out.appendByte('!')?;
        },
        .ManyRawPtr => |inner| {
            out.appendSlice("[*]")?;
            typeToDisplayString(cg, inner, out)?;
            out.appendByte('!')?;
        },
        .CStr => out.appendSlice("cstr")?,
        .CFn => |ft| {
            out.appendSlice("@c fn(")?;
            const pids = cg.pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                typeToDisplayString(cg, pids[i], out)?;
            }
            out.appendSlice(") -> ")?;
            typeToDisplayString(cg, ft.ret, out)?;
        },
        .Fn => |ft| {
            out.appendSlice("fn(")?;
            const pids = cg.pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                typeToDisplayString(cg, pids[i], out)?;
            }
            out.appendSlice(") -> ")?;
            typeToDisplayString(cg, ft.ret, out)?;
        },
        .Aligned => |al| {
            out.appendSlice(cg.astStrText(al.qual))?;
            typeToDisplayString(cg, al.inner, out)?;
        },
        else => out.appendSlice("any")?,
    }
}
