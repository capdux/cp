// cpc_cp/src/sema/coerce.cp
// 1:1 lossless port of `cpc/src/sema/coerce.rs`:
// Numeric classification & widening, const-int literal fitting, trait bound checking,
// `typesEq`, `canCoerce`, `isAssignable`, `&.{}` empty literal -> slice/string/`[0]T`
// coercion, `Optional`/`ErrorUnion`/`ResultType` lifting, borrow tightening,
// generic type substitution, `formatSemaType`, and pattern binding analysis.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { ExprId } from "../ast.cp";
import {
    SemaTypeId, SemaIdRange,
    SemaFixedArray, SemaArraySizeKind,
    TY_U8, TY_I8, TY_U16, TY_I16, TY_I32, TY_U32, TY_I64, TY_U64,
    TY_I128, TY_U128, TY_ISIZE, TY_USIZE, TY_F32, TY_F64,
    TY_BOOL, TY_STRING, TY_VOID, TY_ANY, TY_UNKNOWN, TY_CSTR, TY_AUTO, TY_NEVER,
} from "./types.cp";
import { Analyzer } from "./state.cp";
import { emitTraitBoundNotSatisfied } from "./diag.cp";

// ============================================================================
// Primitive & Numeric Type Classification Helpers
// ============================================================================

fn isCIntName(name: []const u8): bool {
    return std.mem.eql(u8, name, "c_int")
        || std.mem.eql(u8, name, "c_uint")
        || std.mem.eql(u8, name, "c_short")
        || std.mem.eql(u8, name, "c_ushort")
        || std.mem.eql(u8, name, "c_long")
        || std.mem.eql(u8, name, "c_ulong")
        || std.mem.eql(u8, name, "c_char")
        || std.mem.eql(u8, name, "c_uchar")
        || std.mem.eql(u8, name, "ares_socket_t")
        || std.mem.eql(u8, name, "ares_socklen_t")
        || std.mem.eql(u8, name, "ares_ssize_t");
}

fn isArbitraryWidthIntName(name: []const u8): bool {
    if (name.len <= 1) return false;
    if (name[0] != 'u' && name[0] != 'i') return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        if (name[i] < '0' || name[i] > '9') return false;
    }
    return true;
}

fn primitiveTypeFromName(name: []const u8): SemaTypeId? {
    if (std.mem.eql(u8, name, "u8")) return TY_U8;
    if (std.mem.eql(u8, name, "i8")) return TY_I8;
    if (std.mem.eql(u8, name, "u16")) return TY_U16;
    if (std.mem.eql(u8, name, "i16")) return TY_I16;
    if (std.mem.eql(u8, name, "u32")) return TY_U32;
    if (std.mem.eql(u8, name, "i32")) return TY_I32;
    if (std.mem.eql(u8, name, "u64")) return TY_U64;
    if (std.mem.eql(u8, name, "i64")) return TY_I64;
    if (std.mem.eql(u8, name, "u128")) return TY_U128;
    if (std.mem.eql(u8, name, "i128")) return TY_I128;
    if (std.mem.eql(u8, name, "usize")) return TY_USIZE;
    if (std.mem.eql(u8, name, "isize")) return TY_ISIZE;
    if (std.mem.eql(u8, name, "f32")) return TY_F32;
    if (std.mem.eql(u8, name, "f64")) return TY_F64;
    if (std.mem.eql(u8, name, "bool")) return TY_BOOL;
    if (std.mem.eql(u8, name, "string")) return TY_STRING;
    if (std.mem.eql(u8, name, "void")) return TY_VOID;
    if (std.mem.eql(u8, name, "cstr")) return TY_CSTR;
    return null;
}

fn stripSentinelSuffix(s: []const u8): []const u8 {
    if (pos := std.mem.indexOfScalar(u8, s, ':')) {
        return s[0..pos];
    }
    return s;
}

pub fn formatSemaType(az: *Analyzer, ty: SemaTypeId, out: *OwnedBytes): RaiiColError!void {
    az.ty_pool.formatType(ty, out)?;
}

pub fn isIntType(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .Conditional => |ct| return isIntType(az, ct.then_ty) && isIntType(az, ct.else_ty),
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64, .U128, .I128, .ISize, .USize => return true,
        .Ref => |s| {
            const name = az.ty_pool.strSlice(s);
            return isCIntName(name) || isArbitraryWidthIntName(name);
        },
        else => return false,
    }
}

pub fn isFloatType(az: *Analyzer, ty: SemaTypeId): bool {
    const t = az.ty_pool.get(ty);
    return t == .F32 || t == .F64;
}

pub fn isNumericType(az: *Analyzer, ty: SemaTypeId): bool {
    return isIntType(az, ty) || isFloatType(az, ty);
}

pub fn isPrimitiveScalar(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64, .I128, .U128,
        .USize, .ISize, .F32, .F64, .Bool, .String => return true,
        else => return false,
    }
}

pub fn isBuiltinTrait(name: []const u8): bool {
    return std.mem.eql(u8, name, "Comparable")
        || std.mem.eql(u8, name, "ToString")
        || std.mem.eql(u8, name, "Clone")
        || std.mem.eql(u8, name, "Hash")
        || std.mem.eql(u8, name, "Debug");
}

pub fn intFitsInType(az: *Analyzer, val: i128, target: SemaTypeId): bool {
    switch (az.ty_pool.get(target)) {
        .Conditional => |ct| return intFitsInType(az, val, ct.then_ty) || intFitsInType(az, val, ct.else_ty),
        .U8 => return val >= 0 && val <= 255,
        .I8 => return val >= -128 && val <= 127,
        .U16 => return val >= 0 && val <= 65535,
        .I16 => return val >= -32768 && val <= 32767,
        .U32 => return val >= 0 && val <= 4294967295,
        .I32 => return val >= -2147483648 && val <= 2147483647,
        .U64, .U128, .USize, .I64, .I128, .ISize, .F32, .F64 => return true,
        .Ref => |s| {
            const name = az.ty_pool.strSlice(s);
            if (isCIntName(name)) return true;
            if (isArbitraryWidthIntName(name)) {
                const bits = std.fmt.parseInt(u32, name[1..], 10) catch return true;
                if (name[0] == 'u') {
                    if (val < 0) return false;
                    if (bits >= 127) return true;
                    const limit: i128 = (@as(i128, 1)) << (bits as u7);
                    return val < limit;
                } else {
                    if (bits == 0) return val == 0;
                    if (bits >= 128) return true;
                    const half: i128 = (@as(i128, 1)) << ((bits - 1) as u7);
                    return val >= -half && val < half;
                }
            }
            return false;
        },
        else => return false,
    }
}

pub fn evalConstIntExpr(az: *Analyzer, expr_id: ExprId): i128? {
    if (expr_id == NO_NODE) return null;
    switch (az.pool.getExpr(expr_id)) {
        .Lit => |lit| {
            switch (lit) {
                .Int => |n| return n,
                else => return null,
            }
        },
        .Neg => |inner| {
            if (v := evalConstIntExpr(az, inner)) return 0 -% v;
            return null;
        },
        .Bin => |bin| {
            const l = evalConstIntExpr(az, bin.left) orelse return null;
            const r = evalConstIntExpr(az, bin.right) orelse return null;
            return switch (bin.op) {
                .Add => l +% r,
                .Sub => l -% r,
                .Mul => l *% r,
                .Div => if (r != 0) @divTrunc(l, r) else null,
                .Mod => if (r != 0) @rem(l, r) else null,
                .Shl => if (r >= 0 && r < 64) (l << (r as u7)) else null,
                .Shr => if (r >= 0 && r < 64) (l >> (r as u7)) else null,
                .BitAnd => l & r,
                .BitOr => l | r,
                .BitXor => l ^ r,
                else => null,
            };
        },
        else => return null,
    }
}

pub fn isSafeWidening(az: *Analyzer, target: SemaTypeId, src: SemaTypeId): bool {
    if (target == src) return true;
    const t = az.ty_pool.get(target);
    const s = az.ty_pool.get(src);
    switch (s) {
        // Small unsigned -> larger unsigned
        .U8 => return t == .U16 || t == .U32 || t == .U64 || t == .U128 || t == .USize || t == .F32 || t == .F64,
        .U16 => return t == .U32 || t == .U64 || t == .U128 || t == .USize || t == .F32 || t == .F64,
        .U32 => return t == .U64 || t == .U128 || t == .USize,
        .U64 => return t == .U128 || t == .USize,
        .USize => return t == .U64 || t == .U128,
        // Small signed -> larger signed
        .I8 => return t == .I16 || t == .I32 || t == .I64 || t == .I128 || t == .ISize || t == .F32 || t == .F64,
        .I16 => return t == .I32 || t == .I64 || t == .I128 || t == .ISize || t == .F32 || t == .F64,
        .I32 => return t == .I64 || t == .I128 || t == .ISize || t == .F64,
        .I64 => return t == .I128 || t == .ISize,
        .ISize => return t == .I64 || t == .I128,
        // Float widening
        .F32 => return t == .F64,
        else => return false,
    }
}

pub fn isSubclass(az: *Analyzer, derived: []const u8, base: []const u8): bool {
    let curr = derived;
    let hops: usize = 0;
    while (hops < 32) : (hops += 1) {
        if (idx := az.classes.get(curr)) {
            const cls = az.class_infos.items[idx as usize];
            if (cls.extends.isEmpty()) break;
            const ext_name = az.ty_pool.strSlice(cls.extends);
            if (std.mem.eql(u8, ext_name, base)) return true;
            curr = ext_name;
        } else {
            break;
        }
    }
    return false;
}

fn strListContains(az: *Analyzer, range: SemaIdRange, target: []const u8): bool {
    const items = az.ty_pool.getStrList(range);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (std.mem.eql(u8, az.ty_pool.strSlice(items[i]), target)) return true;
    }
    return false;
}

pub fn checkTraitBound(az: *Analyzer, ty: SemaTypeId, bound_name: []const u8, span: Span): RaiiColError!bool {
    if (std.mem.eql(u8, bound_name, "Any")) return true;

    const actual_ty = az.ty_pool.stripBorrow(ty);

    // 1. Generic type parameter in current scope with matching bound
    switch (az.ty_pool.get(actual_ty)) {
        .Ref => |s| {
            const name = az.ty_pool.strSlice(s);
            if (bounds := az.active_generic_bounds.get(name)) {
                if (strListContains(az, bounds, bound_name)) return true;
            }
        },
        .TypeParam => |s| {
            const name = az.ty_pool.strSlice(s);
            if (bounds := az.active_generic_bounds.get(name)) {
                if (strListContains(az, bounds, bound_name)) return true;
            }
        },
        else => {},
    }

    // 2. Built-in traits inherently satisfied by primitive scalar types
    if (isBuiltinTrait(bound_name) && isPrimitiveScalar(az, actual_ty)) return true;

    // 3. Classes / structs
    switch (az.ty_pool.get(actual_ty)) {
        .Ref => |s| {
            const cname = az.ty_pool.strSlice(s);
            if (cidx := az.classes.get(cname)) {
                const cls = az.class_infos.items[cidx as usize];
                // A. Explicit `implements`
                if (strListContains(az, cls.implements, bound_name)) return true;

                // B. External `impl Trait for Target`
                let ii: usize = 0;
                while (ii < az.impls.len) : (ii += 1) {
                    const imp = az.impls.items[ii];
                    if (std.mem.eql(u8, az.ty_pool.strSlice(imp.trait_name), bound_name)
                        && std.mem.eql(u8, az.ty_pool.strSlice(imp.target_name), cname))
                    {
                        return true;
                    }
                }

                // C. Declared trait: check required methods
                if (tidx := az.traits.get(bound_name)) {
                    const tr = az.trait_infos.items[tidx as usize];
                    const req = az.ty_pool.getStrList(tr.required_methods);
                    let ri: usize = 0;
                    while (ri < req.len) : (ri += 1) {
                        const mname = az.ty_pool.strSlice(req[ri]);
                        let has_m = strListContains(az, cls.method_names, mname);
                        if (!has_m) {
                            let j: usize = 0;
                            while (j < az.impls.len) : (j += 1) {
                                const imp = az.impls.items[j];
                                if (std.mem.eql(u8, az.ty_pool.strSlice(imp.trait_name), bound_name)
                                    && std.mem.eql(u8, az.ty_pool.strSlice(imp.target_name), cname)
                                    && strListContains(az, imp.method_names, mname))
                                {
                                    has_m = true;
                                    break;
                                }
                            }
                        }
                        if (!has_m) {
                            emitTraitBoundNotSatisfied(az, cname, bound_name, mname, span)?;
                            return false;
                        }
                    }
                    return true;
                }

                // D. Built-in trait method conventions
                if (std.mem.eql(u8, bound_name, "ToString")
                    && (strListContains(az, cls.method_names, "toString") || strListContains(az, cls.method_names, "to_string")))
                {
                    return true;
                }
                if (std.mem.eql(u8, bound_name, "Comparable")
                    && (strListContains(az, cls.method_names, "compare") || strListContains(az, cls.method_names, "cmp")))
                {
                    return true;
                }
                if (std.mem.eql(u8, bound_name, "Clone") && strListContains(az, cls.method_names, "clone")) return true;
                if (std.mem.eql(u8, bound_name, "Hash") && strListContains(az, cls.method_names, "hash")) return true;
                if (std.mem.eql(u8, bound_name, "Debug")
                    && (strListContains(az, cls.method_names, "debug") || strListContains(az, cls.method_names, "format")))
                {
                    return true;
                }
            }
        },
        else => {},
    }

    // 4. Wildcards
    if (actual_ty == TY_ANY || actual_ty == TY_AUTO || actual_ty == TY_UNKNOWN) return true;

    let trepr = OwnedBytes.init(az.alloc);
    az.ty_pool.formatType(actual_ty, &trepr)?;
    emitTraitBoundNotSatisfied(az, trepr.asSlice(), bound_name, null, span)?;
    return false;
}

pub fn resolveType(az: *Analyzer, ty: SemaTypeId): SemaTypeId {
    let curr = ty;
    let hops: usize = 0;
    while (hops < 16) : (hops += 1) {
        switch (az.ty_pool.get(curr)) {
            .Ref => |s| {
                const nm = az.ty_pool.strSlice(s);
                if (target := az.type_aliases.get(nm)) {
                    curr = target;
                } else if (az.isOpaqueImportedType(nm)) {
                    return TY_ANY;
                } else {
                    break;
                }
            },
            else => break,
        }
    }
    return curr;
}

pub struct ParsedVectorType {
    pub len: usize = 0,
    pub elem: SemaTypeId = TY_UNKNOWN,
}

pub fn parseVectorType(sym: []const u8): ParsedVectorType? {
    if (!std.mem.startsWith(u8, sym, "@Vector(") || !std.mem.endsWith(u8, sym, ")")) return null;
    const inner = sym[8 .. sym.len - 1];
    const comma = std.mem.indexOfScalar(u8, inner, ',') orelse return null;
    const len_str = std.mem.trim(u8, inner[0..comma], " \t");
    const elem_str = std.mem.trim(u8, inner[comma + 1 ..], " \t");
    const len = std.fmt.parseInt(usize, len_str, 10) catch return null;
    const elem = primitiveTypeFromName(elem_str) orelse return null;
    if (elem == TY_STRING || elem == TY_VOID || elem == TY_CSTR) return null;
    return ParsedVectorType{ len: len, elem: elem };
}

pub fn resolveArraySize(az: *Analyzer, fa: SemaFixedArray): usize? {
    switch (fa.size_kind) {
        .Literal => return fa.size_lit,
        .Ident => {
            if (v := az.getConstInt(az.ty_pool.strSlice(fa.size_text))) {
                if (v >= 0) return v as usize;
            }
            return null;
        },
        .Expr => {
            const trimmed = std.mem.trim(u8, az.ty_pool.strSlice(fa.size_text), " \t");
            const parsed = std.fmt.parseInt(usize, trimmed, 10) catch {
                if (v := az.getConstInt(trimmed)) {
                    if (v >= 0) return v as usize;
                }
                return null;
            };
            return parsed;
        },
    }
}

fn sameArraySize(az: *Analyzer, a: SemaFixedArray, b: SemaFixedArray): bool {
    const ra = resolveArraySize(az, a);
    const rb = resolveArraySize(az, b);
    if (va := ra) {
        if (vb := rb) return va == vb;
    }
    if (a.size_kind != b.size_kind) return false;
    return switch (a.size_kind) {
        .Literal => a.size_lit == b.size_lit,
        .Ident, .Expr => std.mem.eql(u8, az.ty_pool.strSlice(a.size_text), az.ty_pool.strSlice(b.size_text)),
    };
}

fn isRefNamed(az: *Analyzer, ty: SemaTypeId, name: []const u8): bool {
    switch (az.ty_pool.get(ty)) {
        .Ref => |s| return std.mem.eql(u8, az.ty_pool.strSlice(s), name),
        else => return false,
    }
}

fn isCStrLike(az: *Analyzer, ty: SemaTypeId): bool {
    if (ty == TY_CSTR) return true;
    return isRefNamed(az, ty, "cstring") || isRefNamed(az, ty, "cstr");
}

fn isByteSlice(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .Slice => |inner| return inner == TY_U8,
        else => return false,
    }
}

fn isConstByteSliceBorrow(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .BorrowType => |bt| return !bt.is_mut && isByteSlice(az, bt.inner),
        else => return false,
    }
}

fn isByteSentinelSlice(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .SentinelSlice => |ss| return ss.inner == TY_U8,
        else => return false,
    }
}

fn isEmptyTupleOrObject(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .Tuple => |r| return r.len == 0,
        .Object => |r| return r.len == 0,
        else => return false,
    }
}

// ============================================================================
// Type Equality (`typesEq`) — 1:1 with `Analyzer::types_eq`
// ============================================================================

pub fn typesEq(az: *Analyzer, a: SemaTypeId, b: SemaTypeId): bool {
    return typesEqDepth(az, a, b, 0);
}

fn typesEqDepth(az: *Analyzer, a: SemaTypeId, b: SemaTypeId, depth: u32): bool {
    if (a == b) return true;
    if (depth > 32) return false;
    if (a == TY_ANY || b == TY_ANY || a == TY_UNKNOWN || b == TY_UNKNOWN || a == TY_AUTO || b == TY_AUTO) {
        return true;
    }

    const res_a = resolveType(az, a);
    const res_b = resolveType(az, b);
    if (res_a != a || res_b != b) {
        if (typesEqDepth(az, res_a, res_b, depth + 1)) return true;
    }

    if (isIntType(az, a) && isIntType(az, b)) return true;
    if (isFloatType(az, a) && isFloatType(az, b)) return true;

    const ta = az.ty_pool.get(a);
    const tb = az.ty_pool.get(b);

    // Conditional types
    switch (ta) {
        .Conditional => |ca| {
            switch (tb) {
                .Conditional => |cb| {
                    return typesEqDepth(az, ca.then_ty, cb.then_ty, depth + 1)
                        && typesEqDepth(az, ca.else_ty, cb.else_ty, depth + 1);
                },
                else => {
                    return typesEqDepth(az, ca.then_ty, b, depth + 1)
                        || typesEqDepth(az, ca.else_ty, b, depth + 1);
                },
            }
        },
        else => {},
    }
    switch (tb) {
        .Conditional => |cb| {
            return typesEqDepth(az, a, cb.then_ty, depth + 1)
                || typesEqDepth(az, a, cb.else_ty, depth + 1);
        },
        else => {},
    }

    // Aligned wrapper transparency
    switch (ta) {
        .Aligned => |al| return typesEqDepth(az, al.inner, b, depth + 1),
        else => {},
    }
    switch (tb) {
        .Aligned => |al| return typesEqDepth(az, a, al.inner, depth + 1),
        else => {},
    }

    // BorrowType transparency
    switch (ta) {
        .BorrowType => |ba| {
            switch (tb) {
                .BorrowType => |bb| return typesEqDepth(az, ba.inner, bb.inner, depth + 1),
                else => return typesEqDepth(az, ba.inner, b, depth + 1),
            }
        },
        else => {},
    }
    switch (tb) {
        .BorrowType => |bb| return typesEqDepth(az, a, bb.inner, depth + 1),
        else => {},
    }

    // Shared transparency
    switch (ta) {
        .Shared => |sa| {
            switch (tb) {
                .Shared => |sb| return typesEqDepth(az, sa, sb, depth + 1),
                else => return typesEqDepth(az, sa, b, depth + 1),
            }
        },
        else => {},
    }
    switch (tb) {
        .Shared => |sb| return typesEqDepth(az, a, sb, depth + 1),
        else => {},
    }

    // Optional transparency (matching Rust types_eq)
    switch (ta) {
        .Optional => |oa| {
            switch (tb) {
                .Optional => |ob| return typesEqDepth(az, oa, ob, depth + 1),
                else => return typesEqDepth(az, oa, b, depth + 1),
            }
        },
        else => {},
    }
    switch (tb) {
        .Optional => |ob| return typesEqDepth(az, a, ob, depth + 1),
        else => {},
    }

    // ResultType transparency
    switch (ta) {
        .ResultType => |ra| {
            switch (tb) {
                .ResultType => |rb| return typesEqDepth(az, ra.ok_ty, rb.ok_ty, depth + 1),
                else => return typesEqDepth(az, ra.ok_ty, b, depth + 1),
            }
        },
        else => {},
    }
    switch (tb) {
        .ResultType => |rb| return typesEqDepth(az, a, rb.ok_ty, depth + 1),
        else => {},
    }

    // ErrorUnion
    switch (ta) {
        .ErrorUnion => |ea| {
            switch (tb) {
                .ErrorUnion => |eb| return typesEqDepth(az, ea, eb, depth + 1),
                else => return false,
            }
        },
        else => {},
    }

    // String <-> []u8 / [:s]u8
    if (ta == .String && (isByteSlice(az, b) || isByteSentinelSlice(az, b))) return true;
    if (tb == .String && (isByteSlice(az, a) || isByteSentinelSlice(az, a))) return true;

    // Ref / BoxDyn / @Vector
    switch (ta) {
        .Ref => |sa| {
            const na = az.ty_pool.strSlice(sa);
            switch (tb) {
                .Ref => |sb| return std.mem.eql(u8, na, az.ty_pool.strSlice(sb)),
                .BoxDyn => return true,
                .FixedArray, .Slice, .Tuple => return std.mem.startsWith(u8, na, "@Vector("),
                else => return false,
            }
        },
        .TypeParam => |sa| {
            switch (tb) {
                .TypeParam => |sb| return std.mem.eql(u8, az.ty_pool.strSlice(sa), az.ty_pool.strSlice(sb)),
                .Ref => |sb| return std.mem.eql(u8, az.ty_pool.strSlice(sa), az.ty_pool.strSlice(sb)),
                else => return false,
            }
        },
        .GenericInstance => |ga| {
            switch (tb) {
                .GenericInstance => |gb| {
                    if (!std.mem.eql(u8, az.ty_pool.strSlice(ga.name), az.ty_pool.strSlice(gb.name))) return false;
                    const aa = az.ty_pool.getTypeList(ga.type_args);
                    const ab = az.ty_pool.getTypeList(gb.type_args);
                    if (aa.len != ab.len) return false;
                    let i: usize = 0;
                    while (i < aa.len) : (i += 1) {
                        if (!typesEqDepth(az, aa[i], ab[i], depth + 1)) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .BoxDyn => |da| {
            switch (tb) {
                .BoxDyn => |db| return std.mem.eql(u8, az.ty_pool.strSlice(da), az.ty_pool.strSlice(db)),
                .Ref => return true,
                else => return false,
            }
        },
        .BareDyn => |da| {
            switch (tb) {
                .BareDyn => |db| return std.mem.eql(u8, az.ty_pool.strSlice(da), az.ty_pool.strSlice(db)),
                .Ref => return true,
                else => return false,
            }
        },
        .ErrorSet => |ea| {
            switch (tb) {
                .ErrorSet => |eb| return std.mem.eql(u8, az.ty_pool.strSlice(ea), az.ty_pool.strSlice(eb)),
                .Ref => |sb| return std.mem.eql(u8, az.ty_pool.strSlice(ea), az.ty_pool.strSlice(sb)),
                else => return false,
            }
        },
        .RawPtr => |ra| {
            switch (tb) {
                .RawPtr => |rb| return ra.depth == rb.depth && typesEqDepth(az, ra.inner, rb.inner, depth + 1),
                .BorrowType => |bb| return ra.depth == 1 && typesEqDepth(az, ra.inner, bb.inner, depth + 1),
                else => return false,
            }
        },
        .ManyRawPtr => |ia| {
            switch (tb) {
                .ManyRawPtr => |ib| return typesEqDepth(az, ia, ib, depth + 1),
                .CPtr => |ib| return typesEqDepth(az, ia, ib, depth + 1),
                else => return false,
            }
        },
        .CPtr => |ia| {
            switch (tb) {
                .CPtr => |ib| return typesEqDepth(az, ia, ib, depth + 1),
                .ManyRawPtr => |ib| return typesEqDepth(az, ia, ib, depth + 1),
                else => return false,
            }
        },
        .SentinelPtr => |pa| {
            switch (tb) {
                .SentinelPtr => |pb| {
                    return std.mem.eql(u8, az.ty_pool.strSlice(pa.sentinel), az.ty_pool.strSlice(pb.sentinel))
                        && typesEqDepth(az, pa.inner, pb.inner, depth + 1);
                },
                else => return false,
            }
        },
        .SentinelSlice => |sa| {
            switch (tb) {
                .SentinelSlice => |sb| {
                    const ca = stripSentinelSuffix(az.ty_pool.strSlice(sa.sentinel));
                    const cb = stripSentinelSuffix(az.ty_pool.strSlice(sb.sentinel));
                    return std.mem.eql(u8, ca, cb) && typesEqDepth(az, sa.inner, sb.inner, depth + 1);
                },
                .Slice => |ib| return typesEqDepth(az, sa.inner, ib, depth + 1),
                else => return false,
            }
        },
        .Slice => |ea| {
            switch (tb) {
                .Slice => |eb| return typesEqDepth(az, ea, eb, depth + 1),
                .SentinelSlice => |sb| return typesEqDepth(az, ea, sb.inner, depth + 1),
                .FixedArray => |fb| return typesEqDepth(az, ea, fb.elem, depth + 1),
                .Ref => |sb| return std.mem.startsWith(u8, az.ty_pool.strSlice(sb), "@Vector("),
                .Object => |fb| return fb.len == 0,
                .Tuple => |tr| {
                    const elems = az.ty_pool.getTypeList(tr);
                    let i: usize = 0;
                    while (i < elems.len) : (i += 1) {
                        if (!typesEqDepth(az, ea, elems[i], depth + 1)) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .FixedArray => |fa| {
            switch (tb) {
                .FixedArray => |fb| return sameArraySize(az, fa, fb) && typesEqDepth(az, fa.elem, fb.elem, depth + 1),
                .Slice => |eb| return typesEqDepth(az, fa.elem, eb, depth + 1),
                .Ref => |sb| return std.mem.startsWith(u8, az.ty_pool.strSlice(sb), "@Vector("),
                .Tuple => |tr| {
                    const elems = az.ty_pool.getTypeList(tr);
                    if (sz := resolveArraySize(az, fa)) {
                        if (sz != elems.len) return false;
                    } else {
                        return false;
                    }
                    let i: usize = 0;
                    while (i < elems.len) : (i += 1) {
                        if (!typesEqDepth(az, fa.elem, elems[i], depth + 1)) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .Tuple => |ta_r| {
            const ea = az.ty_pool.getTypeList(ta_r);
            switch (tb) {
                .Ref => |sb| return std.mem.startsWith(u8, az.ty_pool.strSlice(sb), "@Vector("),
                .Slice => |eb| {
                    let i: usize = 0;
                    while (i < ea.len) : (i += 1) {
                        if (!typesEqDepth(az, eb, ea[i], depth + 1)) return false;
                    }
                    return true;
                },
                .FixedArray => |fb| {
                    if (sz := resolveArraySize(az, fb)) {
                        if (sz != ea.len) return false;
                    } else {
                        return false;
                    }
                    let i: usize = 0;
                    while (i < ea.len) : (i += 1) {
                        if (!typesEqDepth(az, fb.elem, ea[i], depth + 1)) return false;
                    }
                    return true;
                },
                .Tuple => |tb_r| {
                    const eb = az.ty_pool.getTypeList(tb_r);
                    if (ea.len != eb.len) return false;
                    let i: usize = 0;
                    while (i < ea.len) : (i += 1) {
                        if (!typesEqDepth(az, ea[i], eb[i], depth + 1)) return false;
                    }
                    return true;
                },
                .Object => |fb_r| {
                    const fb = az.ty_pool.getFieldList(fb_r);
                    if (ea.len != fb.len) return false;
                    let i: usize = 0;
                    while (i < ea.len) : (i += 1) {
                        if (!typesEqDepth(az, ea[i], fb[i].ty, depth + 1)) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .Object => |fa_r| {
            const fa = az.ty_pool.getFieldList(fa_r);
            switch (tb) {
                .Slice => return fa.len == 0,
                .Tuple => |tb_r| {
                    const eb = az.ty_pool.getTypeList(tb_r);
                    if (fa.len != eb.len) return false;
                    let i: usize = 0;
                    while (i < fa.len) : (i += 1) {
                        if (!typesEqDepth(az, fa[i].ty, eb[i], depth + 1)) return false;
                    }
                    return true;
                },
                .Object => |fb_r| {
                    const fb = az.ty_pool.getFieldList(fb_r);
                    if (fa.len != fb.len) return false;
                    let i: usize = 0;
                    while (i < fa.len) : (i += 1) {
                        if (!std.mem.eql(u8, az.ty_pool.strSlice(fa[i].name), az.ty_pool.strSlice(fb[i].name))) return false;
                        if (!typesEqDepth(az, fa[i].ty, fb[i].ty, depth + 1)) return false;
                    }
                    return true;
                },
                else => return false,
            }
        },
        .Fn => |fa| {
            switch (tb) {
                .Fn => |fb| {
                    const pa = az.ty_pool.getTypeList(fa.params);
                    const pb = az.ty_pool.getTypeList(fb.params);
                    if (pa.len != pb.len) return false;
                    let i: usize = 0;
                    while (i < pa.len) : (i += 1) {
                        if (!typesEqDepth(az, pa[i], pb[i], depth + 1)) return false;
                    }
                    return typesEqDepth(az, fa.ret, fb.ret, depth + 1);
                },
                else => return false,
            }
        },
        .Map => |ma| {
            switch (tb) {
                .Map => |mb| return typesEqDepth(az, ma.key, mb.key, depth + 1)
                    && typesEqDepth(az, ma.val, mb.val, depth + 1),
                else => return false,
            }
        },
        .Dict => |da| {
            switch (tb) {
                .Dict => |db| return typesEqDepth(az, da.key, db.key, depth + 1)
                    && typesEqDepth(az, da.val, db.val, depth + 1),
                else => return false,
            }
        },
        .Set => |sa| {
            switch (tb) {
                .Set => |sb| return typesEqDepth(az, sa, sb, depth + 1),
                else => return false,
            }
        },
        .Void => return tb == .Void,
        .Never => return tb == .Never,
        .Bool => return tb == .Bool,
        .String => return tb == .String,
        .CStr => return tb == .CStr,
        .PID => return tb == .PID,
        else => return false,
    }
}

// ============================================================================
// Coercion & Assignability (`canCoerce`, `isAssignable`) — 1:1 with `coerce.rs`
// ============================================================================

pub fn isAssignable(az: *Analyzer, target: SemaTypeId, src: SemaTypeId, init_expr: ExprId): bool {
    return canCoerce(az, target, src, init_expr);
}

pub fn canCoerce(az: *Analyzer, target: SemaTypeId, src: SemaTypeId, init_expr: ExprId): bool {
    return canCoerceDepth(az, target, src, init_expr, 0);
}

fn canCoerceDepth(az: *Analyzer, target: SemaTypeId, src: SemaTypeId, init_expr: ExprId, depth: u32): bool {
    if (target == src) return true;
    if (depth > 32) return false;
    if (src == TY_NEVER) return true;
    if (target == TY_ANY || src == TY_ANY || target == TY_UNKNOWN || src == TY_UNKNOWN
        || target == TY_AUTO || src == TY_AUTO
        || isRefNamed(az, target, "unknown") || isRefNamed(az, src, "unknown"))
    {
        return true;
    }

    const tt = az.ty_pool.get(target);
    const st = az.ty_pool.get(src);

    // Borrow-to-borrow inner coercion
    switch (tt) {
        .BorrowType => |tb| {
            switch (st) {
                .BorrowType => |sb| {
                    if (canCoerceDepth(az, tb.inner, sb.inner, init_expr, depth + 1)) {
                        return true;
                    }
                },
                else => {},
            }
        },
        else => {},
    }

    // Type alias resolution
    const res_target = resolveType(az, target);
    const res_src = resolveType(az, src);
    if (res_target != target || res_src != src) {
        if (canCoerceDepth(az, res_target, res_src, init_expr, depth + 1)) return true;
    }

    // Conditional types
    switch (tt) {
        .Conditional => |ct| {
            if (canCoerceDepth(az, ct.then_ty, src, init_expr, depth + 1)
                || canCoerceDepth(az, ct.else_ty, src, init_expr, depth + 1))
            {
                return true;
            }
        },
        else => {},
    }
    switch (st) {
        .Conditional => |ct| {
            if (canCoerceDepth(az, target, ct.then_ty, init_expr, depth + 1)
                || canCoerceDepth(az, target, ct.else_ty, init_expr, depth + 1))
            {
                return true;
            }
        },
        else => {},
    }

    // Plan-B JsVal explicit-target boxing
    if (isRefNamed(az, target, "JsVal") || isRefNamed(az, res_target, "JsVal")) {
        const boxable_src = st == .Bool || st == .F32 || st == .F64 || st == .String || st == .Void
            || isIntType(az, src) || isByteSlice(az, src) || isConstByteSliceBorrow(az, src)
            || switch (st) {
                .BorrowType => |bt| bt.inner == TY_STRING || isByteSlice(az, bt.inner),
                else => false,
            };
        if (boxable_src) return true;
        if (init_expr != NO_NODE) {
            switch (az.pool.getExpr(init_expr)) {
                .Lit => |lit| {
                    if (lit != .Undefined) return true;
                },
                .Ident => |id| {
                    const txt = az.pool.identText(az.source, id);
                    if (std.mem.eql(u8, txt, "null") || std.mem.eql(u8, txt, "undefined")) return true;
                },
                .Neg => |inner| {
                    if (inner != NO_NODE) {
                        switch (az.pool.getExpr(inner)) {
                            .Lit => |lit| {
                                if (lit == .Int || lit == .Float) return true;
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
    }

    // Layer 1.1: Literal and Const Expr fitting
    if (init_expr != NO_NODE) {
        if (val := evalConstIntExpr(az, init_expr)) {
            if (intFitsInType(az, val, target)) return true;
        }
        switch (az.pool.getExpr(init_expr)) {
            .Ident => |id| {
                if (val := az.getConstInt(az.pool.identText(az.source, id))) {
                    if (intFitsInType(az, val as i128, target)) return true;
                }
            },
            .Lit => |lit| {
                switch (lit) {
                    .Int => |val| { if (intFitsInType(az, val, target)) return true; },
                    .Float => { if (target == TY_F32 || target == TY_F64) return true; },
                    .Null => { if (tt == .Optional) return true; },
                    .Str => {
                        if (isCStrLike(az, target) || isByteSlice(az, target) || isByteSentinelSlice(az, target)) {
                            return true;
                        }
                    },
                    else => {},
                }
            },
            .NullCoalesce => |nc| {
                if (canCoerceDepth(az, target, src, nc.right, depth + 1)) return true;
            },
            .QuestionFallback => |qf| {
                if (qf.is_return_fallback) return true;
                if (canCoerceDepth(az, target, src, qf.fallback, depth + 1)) return true;
            },
            .If => |if_id| {
                const ie = az.pool.getIfExpr(if_id);
                const cons_ok = canCoerceDepth(az, target, src, ie.cons, depth + 1);
                const alt_ok = if (ie.alt != NO_NODE) canCoerceDepth(az, target, src, ie.alt, depth + 1) else true;
                if (cons_ok && alt_ok) return true;
            },
            .LabeledBlock => |lb_id| {
                const lb = az.pool.getLabeledBlock(lb_id);
                const stmts = az.pool.getIdSlice(lb.block.body);
                if (stmts.len > 0) {
                    switch (az.pool.getStmt(stmts[stmts.len - 1])) {
                        .Expr => |last_e| {
                            if (canCoerceDepth(az, target, src, last_e, depth + 1)) return true;
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    // Layer 1.2: Numeric safe widening
    if (isSafeWidening(az, target, src)) return true;

    // String <-> []u8 / []const u8 / [:s]u8
    if ((target == TY_STRING && (isByteSlice(az, src) || isConstByteSliceBorrow(az, src) || isByteSentinelSlice(az, src)))
        || (src == TY_STRING && (isByteSlice(az, target) || isConstByteSliceBorrow(az, target) || isByteSentinelSlice(az, target))))
    {
        return true;
    }

    // &[]T (const slice borrow) and &fn(...) target coercions
    switch (tt) {
        .BorrowType => |tb| {
            if (!tb.is_mut) {
                const inner_t = az.ty_pool.get(tb.inner);
                if (inner_t == .Slice && canCoerceDepth(az, tb.inner, src, init_expr, depth + 1)) return true;
                if (inner_t == .Fn && st == .Fn && canCoerceDepth(az, tb.inner, src, init_expr, depth + 1)) return true;
            }
        },
        .Fn => {
            switch (st) {
                .BorrowType => |sb| {
                    if (!sb.is_mut && az.ty_pool.get(sb.inner) == .Fn && canCoerceDepth(az, target, sb.inner, init_expr, depth + 1)) {
                        return true;
                    }
                },
                else => {},
            }
        },
        else => {},
    }

    // C integer types & arbitrary-width integer refs
    switch (tt) {
        .Ref => |s| {
            const name = az.ty_pool.strSlice(s);
            if ((isCIntName(name) || isArbitraryWidthIntName(name)) && isIntType(az, src)) return true;
        },
        else => {},
    }
    switch (st) {
        .Ref => |s| {
            if (isCIntName(az.ty_pool.strSlice(s)) && isIntType(az, target)) return true;
        },
        else => {},
    }

    // CStr <-> string / &u8 / [*]u8
    if (isCStrLike(az, target)) {
        if (src == TY_STRING || isCStrLike(az, src)) return true;
        switch (st) {
            .BorrowType => |sb| { if (sb.inner == TY_U8 || sb.inner == TY_I8) return true; },
            .ManyRawPtr => |inner| { if (inner == TY_U8 || inner == TY_I8) return true; },
            else => {},
        }
    }
    if (target == TY_STRING) {
        if (isCStrLike(az, src) || isByteSlice(az, src)) return true;
        switch (st) {
            .FixedArray => |fa| { if (fa.elem == TY_U8) return true; },
            .BorrowType => |sb| { if (isEmptyTupleOrObject(az, sb.inner)) return true; },
            .Object => |orng| { if (orng.len == 0) return true; },
            else => {},
        }
    }

    // Layer 1.3: Structural wrapping (Optional, ErrorUnion, ResultType)
    switch (tt) {
        .Optional => |t_inner| {
            switch (st) {
                .Optional => |s_inner| {
                    if (s_inner == TY_UNKNOWN) return true;
                    return canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1);
                },
                else => return canCoerceDepth(az, t_inner, src, init_expr, depth + 1),
            }
        },
        .ErrorUnion => |t_inner| {
            switch (st) {
                .ErrorUnion => |s_inner| return canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1),
                else => return canCoerceDepth(az, t_inner, src, init_expr, depth + 1),
            }
        },
        .ResultType => |t_res| {
            switch (st) {
                .ResultType => |s_res| return canCoerceDepth(az, t_res.ok_ty, s_res.ok_ty, NO_NODE, depth + 1),
                else => return canCoerceDepth(az, t_res.ok_ty, src, init_expr, depth + 1),
            }
        },
        else => {},
    }

    // Layer 1.4: Subclass / @Vector / Ref matching
    switch (tt) {
        .Ref => |base_s| {
            const base_name = az.ty_pool.strSlice(base_s);
            switch (st) {
                .Ref => |der_s| {
                    const der_name = az.ty_pool.strSlice(der_s);
                    if (std.mem.eql(u8, base_name, der_name) || isSubclass(az, der_name, base_name)) return true;
                    if (tv := parseVectorType(base_name)) {
                        if (sv := parseVectorType(der_name)) {
                            if (tv.len == sv.len && (tv.elem == sv.elem || isSafeWidening(az, tv.elem, sv.elem))) {
                                return true;
                            }
                        }
                    }
                },
                .FixedArray => |fa| {
                    if (std.mem.startsWith(u8, base_name, "@Vector(")) return true;
                    if (matchBracketRefFixedArray(az, base_name, fa, init_expr, depth + 1)) return true;
                },
                .Slice, .Tuple, .String => {
                    if (std.mem.startsWith(u8, base_name, "@Vector(")) return true;
                },
                else => {},
            }
        },
        else => {},
    }
    switch (st) {
        .Ref => |src_s| {
            const src_name = az.ty_pool.strSlice(src_s);
            if (std.mem.startsWith(u8, src_name, "@Vector(")
                && (tt == .FixedArray || tt == .Slice || tt == .Tuple || tt == .String))
            {
                return true;
            }
            switch (tt) {
                .FixedArray => |fa| {
                    if (matchFixedArrayBracketRef(az, fa, src_name, depth + 1)) return true;
                },
                else => {},
            }
        },
        else => {},
    }

    // Object literal initializing struct/class Ref or Map/Dict
    if (tt == .Ref || tt == .Map || tt == .Dict) {
        if (st == .Object) return true;
        if (init_expr != NO_NODE && az.pool.getExpr(init_expr) == .Object) return true;
    }

    // Raw pointers, CPtr, ManyRawPtr, SentinelPtr, SentinelSlice
    switch (tt) {
        .RawPtr => |trp| {
            switch (st) {
                .BorrowType => |sb| {
                    if (trp.depth == 1) {
                        const t_base = az.ty_pool.stripBorrow(trp.inner);
                        if (t_base == TY_ANY || sb.inner == TY_ANY
                            || canCoerceDepth(az, t_base, sb.inner, NO_NODE, depth + 1))
                        {
                            return true;
                        }
                    }
                },
                .RawPtr => |srp| {
                    if (trp.depth == srp.depth) {
                        switch (az.ty_pool.get(trp.inner)) {
                            .BorrowType => |tb| {
                                if (!tb.is_mut) {
                                    const s_base = az.ty_pool.stripBorrow(srp.inner);
                                    if (canCoerceDepth(az, tb.inner, s_base, NO_NODE, depth + 1)) return true;
                                }
                            },
                            else => {
                                const s_const_borrow = switch (az.ty_pool.get(srp.inner)) {
                                    .BorrowType => |sb| !sb.is_mut,
                                    else => false,
                                };
                                if (!s_const_borrow && canCoerceDepth(az, trp.inner, srp.inner, NO_NODE, depth + 1)) {
                                    return true;
                                }
                            },
                        }
                    }
                },
                else => {},
            }
        },
        .CPtr => |t_inner| {
            switch (st) {
                .CPtr => |s_inner| { if (canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1)) return true; },
                .ManyRawPtr => |s_inner| { if (canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1)) return true; },
                .BorrowType => |sb| { if (canCoerceDepth(az, t_inner, sb.inner, NO_NODE, depth + 1)) return true; },
                .RawPtr => |srp| { if (canCoerceDepth(az, t_inner, srp.inner, NO_NODE, depth + 1)) return true; },
                else => {},
            }
        },
        .ManyRawPtr => |t_inner| {
            switch (st) {
                .ManyRawPtr => |s_inner| { if (canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1)) return true; },
                .CPtr => |s_inner| { if (canCoerceDepth(az, t_inner, s_inner, NO_NODE, depth + 1)) return true; },
                .BorrowType => |sb| { if (canCoerceDepth(az, t_inner, sb.inner, NO_NODE, depth + 1)) return true; },
                .RawPtr => |srp| { if (canCoerceDepth(az, t_inner, srp.inner, NO_NODE, depth + 1)) return true; },
                else => {},
            }
        },
        .SentinelPtr => |tp| {
            switch (st) {
                .SentinelPtr => |sp| {
                    if (std.mem.eql(u8, az.ty_pool.strSlice(tp.sentinel), az.ty_pool.strSlice(sp.sentinel))
                        && canCoerceDepth(az, tp.inner, sp.inner, NO_NODE, depth + 1))
                    {
                        return true;
                    }
                },
                else => {},
            }
        },
        .SentinelSlice => |ts| {
            const t_clean = stripSentinelSuffix(az.ty_pool.strSlice(ts.sentinel));
            if (ts.inner == TY_U8 && std.mem.eql(u8, t_clean, "0") && src == TY_STRING) return true;
            switch (st) {
                .SentinelSlice => |ss| {
                    const s_clean = stripSentinelSuffix(az.ty_pool.strSlice(ss.sentinel));
                    if (std.mem.eql(u8, t_clean, s_clean)
                        && canCoerceDepth(az, ts.inner, ss.inner, NO_NODE, depth + 1))
                    {
                        return true;
                    }
                },
                .BorrowType => |sb| {
                    if (canCoerceDepth(az, target, sb.inner, init_expr, depth + 1)) return true;
                },
                else => {},
            }
        },
        .BorrowType => |tb| {
            if (st == .SentinelSlice && canCoerceDepth(az, tb.inner, src, init_expr, depth + 1)) return true;
        },
        else => {},
    }

    // Layer 1.6: Struct -> BoxDyn / BareDyn
    switch (tt) {
        .BoxDyn => |trait_s| {
            const tname = az.ty_pool.strSlice(trait_s);
            const inner_src = az.ty_pool.stripBorrow(src);
            switch (az.ty_pool.get(inner_src)) {
                .Ref => |rs| {
                    if (cidx := az.classes.get(az.ty_pool.strSlice(rs))) {
                        if (strListContains(az, az.class_infos.items[cidx as usize].implements, tname)) return true;
                    }
                },
                else => {},
            }
        },
        .BareDyn => |trait_s| {
            const tname = az.ty_pool.strSlice(trait_s);
            const inner_src = az.ty_pool.stripBorrow(src);
            switch (az.ty_pool.get(inner_src)) {
                .Ref => |rs| {
                    if (cidx := az.classes.get(az.ty_pool.strSlice(rs))) {
                        if (strListContains(az, az.class_infos.items[cidx as usize].implements, tname)) return true;
                    }
                },
                else => {},
            }
        },
        else => {},
    }

    // Containers & `&.{}` empty literal -> slice / `[0]T`
    switch (tt) {
        .Slice => |t_elem| {
            switch (st) {
                .BorrowType => |sb| {
                    if (isEmptyTupleOrObject(az, sb.inner)) return true;
                    if (canCoerceDepth(az, target, sb.inner, init_expr, depth + 1)) return true;
                },
                .SentinelSlice => |ss| {
                    if (canCoerceDepth(az, t_elem, ss.inner, NO_NODE, depth + 1)) return true;
                },
                .Slice => |s_elem| return coerceElemList(az, t_elem, s_elem, init_expr, depth + 1),
                .FixedArray => |fa| return coerceElemList(az, t_elem, fa.elem, init_expr, depth + 1),
                .Tuple => |tr| return coerceTupleToElem(az, t_elem, tr, init_expr, depth + 1),
                .Object => |orng| return orng.len == 0,
                else => {},
            }
        },
        .FixedArray => |t_fa| {
            switch (st) {
                .FixedArray => |s_fa| {
                    if (!sameArraySize(az, t_fa, s_fa)) return false;
                    return coerceElemList(az, t_fa.elem, s_fa.elem, init_expr, depth + 1);
                },
                .Slice => |s_elem| return coerceElemList(az, t_fa.elem, s_elem, init_expr, depth + 1),
                .Tuple => |tr| {
                    const s_elems = az.ty_pool.getTypeList(tr);
                    if (sz := resolveArraySize(az, t_fa)) {
                        if (sz != s_elems.len) return false;
                    } else {
                        return false;
                    }
                    return coerceTupleToElem(az, t_fa.elem, tr, init_expr, depth + 1);
                },
                .Object => |orng| {
                    if (orng.len == 0) {
                        if (sz := resolveArraySize(az, t_fa)) return sz == 0;
                    }
                    return false;
                },
                .BorrowType => |sb| {
                    if (isEmptyTupleOrObject(az, sb.inner)) {
                        if (sz := resolveArraySize(az, t_fa)) return sz == 0;
                    }
                    return false;
                },
                else => {},
            }
        },
        .Tuple => |t_tr| {
            const t_elems = az.ty_pool.getTypeList(t_tr);
            switch (st) {
                .Tuple => |s_tr| {
                    const s_elems = az.ty_pool.getTypeList(s_tr);
                    if (t_elems.len != s_elems.len) return false;
                    let i: usize = 0;
                    while (i < t_elems.len) : (i += 1) {
                        if (!canCoerceDepth(az, t_elems[i], s_elems[i], NO_NODE, depth + 1)) return false;
                    }
                    return true;
                },
                .Object => |s_or| {
                    const s_flds = az.ty_pool.getFieldList(s_or);
                    if (t_elems.len != s_flds.len) return false;
                    let i: usize = 0;
                    while (i < t_elems.len) : (i += 1) {
                        if (!canCoerceDepth(az, t_elems[i], s_flds[i].ty, NO_NODE, depth + 1)) return false;
                    }
                    return true;
                },
                else => {},
            }
        },
        .Object => |t_or| {
            const t_flds = az.ty_pool.getFieldList(t_or);
            switch (st) {
                .Tuple => |s_tr| {
                    const s_elems = az.ty_pool.getTypeList(s_tr);
                    if (t_flds.len != s_elems.len) return false;
                    let i: usize = 0;
                    while (i < t_flds.len) : (i += 1) {
                        if (!canCoerceDepth(az, t_flds[i].ty, s_elems[i], NO_NODE, depth + 1)) return false;
                    }
                    return true;
                },
                else => {},
            }
        },
        .Fn => |tf| {
            switch (st) {
                .Fn => |sf| {
                    const tp = az.ty_pool.getTypeList(tf.params);
                    const sp = az.ty_pool.getTypeList(sf.params);
                    if (tp.len != sp.len) return false;
                    let i: usize = 0;
                    while (i < tp.len) : (i += 1) {
                        if (!typesEq(az, tp[i], sp[i])) return false;
                    }
                    return typesEq(az, tf.ret, sf.ret);
                },
                else => {},
            }
        },
        else => {},
    }

    return false;
}

fn coerceElemList(az: *Analyzer, t_elem: SemaTypeId, s_elem: SemaTypeId, init_expr: ExprId, depth: u32): bool {
    if (init_expr != NO_NODE) {
        switch (az.pool.getExpr(init_expr)) {
            .Array => |range| {
                const els = az.pool.getIdSlice(range);
                let i: usize = 0;
                while (i < els.len) : (i += 1) {
                    if (!canCoerceDepth(az, t_elem, s_elem, els[i], depth)) return false;
                }
                return true;
            },
            .ArrayRepeat => |rep| return canCoerceDepth(az, t_elem, s_elem, rep.val, depth),
            else => {},
        }
    }
    return canCoerceDepth(az, t_elem, s_elem, NO_NODE, depth);
}

fn coerceTupleToElem(az: *Analyzer, t_elem: SemaTypeId, tr: SemaIdRange, init_expr: ExprId, depth: u32): bool {
    const s_elems = az.ty_pool.getTypeList(tr);
    if (init_expr != NO_NODE) {
        switch (az.pool.getExpr(init_expr)) {
            .Array => |range| {
                const els = az.pool.getIdSlice(range);
                const n = if (els.len < s_elems.len) els.len else s_elems.len;
                let i: usize = 0;
                while (i < n) : (i += 1) {
                    if (!canCoerceDepth(az, t_elem, s_elems[i], els[i], depth)) return false;
                }
                return true;
            },
            else => {},
        }
    }
    let i: usize = 0;
    while (i < s_elems.len) : (i += 1) {
        if (!canCoerceDepth(az, t_elem, s_elems[i], NO_NODE, depth)) return false;
    }
    return true;
}

fn matchBracketRefFixedArray(az: *Analyzer, ref_name: []const u8, fa: SemaFixedArray, init_expr: ExprId, depth: u32): bool {
    if (fa.size_kind != SemaArraySizeKind.Literal) return false;
    if (!std.mem.startsWith(u8, ref_name, "[")) return false;
    const close_idx = std.mem.indexOfScalar(u8, ref_name, ']') orelse return false;
    const len_str = ref_name[1..close_idx];
    const target_len = std.fmt.parseInt(usize, len_str, 10) catch return false;
    if (target_len != fa.size_lit) return false;
    let elem_name = ref_name[close_idx + 1 ..];
    if (std.mem.startsWith(u8, elem_name, "const ")) elem_name = elem_name[6..];
    elem_name = std.mem.trim(u8, elem_name, " \t");
    const target_elem = primitiveTypeFromName(elem_name) orelse return false;
    let elem_expr: ExprId = NO_NODE;
    if (init_expr != NO_NODE) {
        switch (az.pool.getExpr(init_expr)) {
            .ArrayRepeat => |rep| { elem_expr = rep.val; },
            .Array => |range| {
                const els = az.pool.getIdSlice(range);
                if (els.len > 0) elem_expr = els[0];
            },
            else => {},
        }
    }
    return fa.elem == target_elem || canCoerceDepth(az, target_elem, fa.elem, elem_expr, depth);
}

fn matchFixedArrayBracketRef(az: *Analyzer, fa: SemaFixedArray, ref_name: []const u8, depth: u32): bool {
    if (fa.size_kind != SemaArraySizeKind.Literal) return false;
    if (!std.mem.startsWith(u8, ref_name, "[")) return false;
    const close_idx = std.mem.indexOfScalar(u8, ref_name, ']') orelse return false;
    const len_str = ref_name[1..close_idx];
    const src_len = std.fmt.parseInt(usize, len_str, 10) catch return false;
    if (src_len != fa.size_lit) return false;
    let elem_name = ref_name[close_idx + 1 ..];
    if (std.mem.startsWith(u8, elem_name, "const ")) elem_name = elem_name[6..];
    elem_name = std.mem.trim(u8, elem_name, " \t");
    const src_elem = primitiveTypeFromName(elem_name) orelse return false;
    return fa.elem == src_elem || canCoerceDepth(az, fa.elem, src_elem, NO_NODE, depth);
}
