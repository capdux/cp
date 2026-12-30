// cpc_cp/src/codegen/types_infer_zig.cp
// 1:1 lossless port of `cpc/src/codegen/types/infer_zig.rs`
// (`inferZigExprType`, `inferZigType`).

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    TypeId, TypeNode, ExprId, Expr, Lit,
} from "../ast.cp";
import { Codegen } from "./state.cp";
import {
    mapTypeName, mapTypeToZig, mapTypeToOwned,
    lookupMethod, resolveVarTypeName,
} from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";

fn isIntTypeId(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    switch (cg.pool.getType(tid)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize => return true,
        else => return false,
    }
}

fn isPrimZigName(sym: []const u8): bool {
    const prims: [15]([]const u8) = [
        "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64",
        "i128", "u128", "isize", "usize", "f32", "f64", "bool",
    ];
    let i: usize = 0;
    while (i < prims.len) : (i += 1) {
        if (std.mem.eql(u8, sym, prims[i])) return true;
    }
    return false;
}

fn stripPtrPrefix(z: []const u8): []const u8 {
    if (std.mem.startsWith(u8, z, "*const ")) return z[7..];
    if (z.len > 0 && z[0] == '*') return z[1..];
    return z;
}

fn extractSliceOrArrayElem(trimmed: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, trimmed, "[]const ")) return trimmed[8..];
    if (std.mem.startsWith(u8, trimmed, "[]")) return trimmed[2..];
    if (trimmed.len > 0 && trimmed[0] == '[') {
        const close_opt = std.mem.indexOfScalar(u8, trimmed, ']');
        if (idx := close_opt) {
            const elem = trimmed[idx + 1 ..];
            if (elem.len > 0) return elem;
        }
    }
    return null;
}

/// Infers the emitted Zig type string for an AST expression (`NO_NODE` explicit type).
pub fn inferZigExprType(cg: *Codegen, expr_id: ExprId): RaiiColError!OwnedBytes {
    return inferZigType(cg, NO_NODE, expr_id);
}

/// 1:1 port of `Codegen::infer_zig_type(ty: Option<&Type>, init: Option<&Expr>) -> String`.
pub fn inferZigType(cg: *Codegen, ty_id: TypeId, init_id: ExprId): RaiiColError!OwnedBytes {
    if (ty_id != NO_NODE) {
        return mapTypeToOwned(cg, ty_id);
    }
    if (init_id == NO_NODE) {
        return OwnedBytes.fromSlice(cg.alloc, "*anyopaque");
    }

    // Fast paths before `inferCpType` (exact parity with Rust `infer_zig.rs`)
    switch (cg.pool.getExpr(init_id)) {
        .New => |call| {
            if (call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (std.mem.eql(u8, sym, "Error")) {
                            return OwnedBytes.fromSlice(cg.alloc, "Error");
                        }
                        let out = OwnedBytes.init(cg.alloc);
                        out.appendByte('*')?;
                        mapTypeName(cg, sym, &out)?;
                        return out;
                    },
                    else => {},
                }
            }
        },
        .Slice => |s| {
            let obj_t_buf = inferZigType(cg, NO_NODE, s.obj)?;
            const obj_t = obj_t_buf.asSlice();
            let elem_t = OwnedBytes.fromSlice(cg.alloc, "u8")?;
            const cp_slice_ty = inferCpType(cg, init_id)?;
            if (cp_slice_ty != NO_NODE) {
                switch (cg.pool.getType(cp_slice_ty)) {
                    .Array => |elem| {
                        elem_t.clear();
                        mapTypeToZig(cg, elem, &elem_t)?;
                    },
                    else => {},
                }
            }
            let out = OwnedBytes.init(cg.alloc);
            if (std.mem.indexOf(u8, obj_t, "const") != null
                || std.mem.indexOf(u8, obj_t, "[:0]const") != null)
            {
                out.appendSlice("[]const ")?;
            } else {
                out.appendSlice("[]")?;
            }
            out.appendSlice(elem_t.asSlice())?;
            return out;
        },
        else => {},
    }

    // Try CP type inference first
    const cp_ty = inferCpType(cg, init_id)?;
    if (cp_ty != NO_NODE) {
        return mapTypeToOwned(cg, cp_ty);
    }

    // Fallback AST-driven Zig type inference
    switch (cg.pool.getExpr(init_id)) {
        .Lit => |l| {
            switch (l) {
                .Int => return OwnedBytes.fromSlice(cg.alloc, "i32"),
                .Float => return OwnedBytes.fromSlice(cg.alloc, "f32"),
                .Str => return OwnedBytes.fromSlice(cg.alloc, "[]const u8"),
                .Bool => return OwnedBytes.fromSlice(cg.alloc, "bool"),
                else => {},
            }
        },
        .Template => return OwnedBytes.fromSlice(cg.alloc, "[]const u8"),
        .Call => |call| {
            const aids = cg.pool.getIdSlice(call.args);
            if (call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if ((std.mem.eql(u8, sym, "string") || std.mem.eql(u8, sym, "String")) && aids.len == 1) {
                            return OwnedBytes.fromSlice(cg.alloc, "[]const u8");
                        }
                        if (isPrimZigName(sym)) {
                            return OwnedBytes.fromSlice(cg.alloc, sym);
                        }
                        if (std.mem.eql(u8, sym, "next")) {
                            if (cg.current_fn_ret_ty != NO_NODE) {
                                return mapTypeToOwned(cg, cg.current_fn_ret_ty);
                            }
                            return OwnedBytes.fromSlice(cg.alloc, "void");
                        }
                        if (fid := cg.fn_sigs.get(sym)) {
                            const sig = cg.pool.getFunc(fid);
                            if (sig.return_type != NO_NODE) {
                                return mapTypeToOwned(cg, sig.return_type);
                            }
                            return OwnedBytes.fromSlice(cg.alloc, "void");
                        }
                        if (!cg.current_class_name.isEmpty()) {
                            const lm_opt = lookupMethod(cg, cg.strSlice(cg.current_class_name), sym)?;
                            if (lm := lm_opt) {
                                if (lm.ret_ty != NO_NODE) return mapTypeToOwned(cg, lm.ret_ty);
                                return OwnedBytes.fromSlice(cg.alloc, "void");
                            }
                        }
                        if (std.mem.eql(u8, sym, "listen") || std.mem.eql(u8, sym, "serve")) {
                            return OwnedBytes.fromSlice(cg.alloc, "*Server");
                        }
                        if (std.mem.eql(u8, sym, "connect")) return OwnedBytes.fromSlice(cg.alloc, "*Socket");
                        if (std.mem.eql(u8, sym, "fetch") || std.mem.eql(u8, sym, "json")) {
                            return OwnedBytes.fromSlice(cg.alloc, "*Response");
                        }
                        if (std.mem.eql(u8, sym, "readFileSync")
                            || std.mem.eql(u8, sym, "readFile")
                            || std.mem.eql(u8, sym, "randomUUID")
                            || std.mem.eql(u8, sym, "hash"))
                        {
                            return OwnedBytes.fromSlice(cg.alloc, "[]const u8");
                        }
                        if (std.mem.eql(u8, sym, "@alloc")) return OwnedBytes.fromSlice(cg.alloc, "[*]u8");
                        if (std.mem.eql(u8, sym, "self_pid")
                            || std.mem.eql(u8, sym, "sender")
                            || std.mem.eql(u8, sym, "spawn"))
                        {
                            return OwnedBytes.fromSlice(cg.alloc, "PID");
                        }
                        if (std.mem.eql(u8, sym, "receive")) return OwnedBytes.fromSlice(cg.alloc, "Message");
                        if (std.mem.eql(u8, sym, "send") || std.mem.eql(u8, sym, "reply")) {
                            return OwnedBytes.fromSlice(cg.alloc, "bool");
                        }
                        if (std.mem.eql(u8, sym, "sleep")) return OwnedBytes.fromSlice(cg.alloc, "void");
                    },
                    .Member => |mid| {
                        if (res := inferZigMemberCall(cg, mid, aids)?) {
                            return res;
                        }
                    },
                    else => {},
                }
            }
        },
        .Builtin => |call| {
            const bname = cg.astStrText(call.name);
            const aids = cg.pool.getIdSlice(call.args);
            if (std.mem.eql(u8, bname, "@self")
                || std.mem.eql(u8, bname, "@sender")
                || std.mem.eql(u8, bname, "@worker_spawn")
                || std.mem.eql(u8, bname, "@spawn"))
            {
                return OwnedBytes.fromSlice(cg.alloc, "PID");
            }
            if (std.mem.eql(u8, bname, "@alloc")) return OwnedBytes.fromSlice(cg.alloc, "[*]u8");
            if (std.mem.eql(u8, bname, "@receive")) return OwnedBytes.fromSlice(cg.alloc, "Message");
            if (std.mem.eql(u8, bname, "@send")
                || std.mem.eql(u8, bname, "@reply")
                || std.mem.eql(u8, bname, "@not"))
            {
                return OwnedBytes.fromSlice(cg.alloc, "bool");
            }
            if (std.mem.eql(u8, bname, "@http_serve")) return OwnedBytes.fromSlice(cg.alloc, "*Server");
            if (std.mem.eql(u8, bname, "@json_stringify")
                || std.mem.eql(u8, bname, "@crypto_uuid")
                || std.mem.eql(u8, bname, "@crypto_hash"))
            {
                return OwnedBytes.fromSlice(cg.alloc, "[]const u8");
            }
            if (std.mem.eql(u8, bname, "@json_parse")) {
                if (aids.len > 1) {
                    switch (cg.pool.getExpr(aids[1])) {
                        .Ident => |id| {
                            let out = OwnedBytes.init(cg.alloc);
                            out.appendByte('*')?;
                            out.appendSlice(cg.astIdentText(id))?;
                            return out;
                        },
                        else => {},
                    }
                }
                return OwnedBytes.fromSlice(cg.alloc, "std.json.Value");
            }
            if (std.mem.eql(u8, bname, "@fma")) {
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    const z = inferZigType(cg, NO_NODE, aids[i])?;
                    const zs = z.asSlice();
                    if (std.mem.eql(u8, zs, "f64")
                        || std.mem.eql(u8, zs, "f32")
                        || std.mem.startsWith(u8, zs, "@Vector("))
                    {
                        return z;
                    }
                }
                if (aids.len > 0) return inferZigType(cg, NO_NODE, aids[0]);
            }
            if ((std.mem.eql(u8, bname, "@dot") || std.mem.eql(u8, bname, "@l2sq")) && aids.len > 0) {
                const z = inferZigType(cg, NO_NODE, aids[0])?;
                const trimmed = stripPtrPrefix(z.asSlice());
                if (elem := extractSliceOrArrayElem(trimmed)) {
                    return OwnedBytes.fromSlice(cg.alloc, elem);
                }
            }
            if (std.mem.eql(u8, bname, "@splitAtMut") && aids.len > 0) {
                const z = inferZigType(cg, NO_NODE, aids[0])?;
                const trimmed = stripPtrPrefix(z.asSlice());
                if (elem := extractSliceOrArrayElem(trimmed)) {
                    let out = OwnedBytes.init(cg.alloc);
                    out.appendSlice("struct { []")?;
                    out.appendSlice(elem)?;
                    out.appendSlice(", []")?;
                    out.appendSlice(elem)?;
                    out.appendSlice(" }")?;
                    return out;
                }
            }
        },
        .Await => |inner| {
            const inner_t = inferZigType(cg, NO_NODE, inner)?;
            const s = inner_t.asSlice();
            if (std.mem.eql(u8, s, "Message")) return inner_t;
            if (std.mem.eql(u8, s, "Unknown") || s.len == 0) {
                return OwnedBytes.fromSlice(cg.alloc, "?Message");
            }
            return inner_t;
        },
        .Move => |inner| return inferZigType(cg, NO_NODE, inner),
        .Borrow => |b| {
            const inner_z = inferZigType(cg, NO_NODE, b.expr)?;
            let out = OwnedBytes.init(cg.alloc);
            if (b.is_mut) {
                out.appendByte('*')?;
            } else {
                out.appendSlice("*const ")?;
            }
            out.appendSlice(inner_z.asSlice())?;
            return out;
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "true") || std.mem.eql(u8, sym, "false")) {
                return OwnedBytes.fromSlice(cg.alloc, "bool");
            }
            if (std.mem.eql(u8, sym, "@self") || std.mem.eql(u8, sym, "@sender")) {
                return OwnedBytes.fromSlice(cg.alloc, "PID");
            }
            if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_")) {
                if (t := cg.getLocalZigType("self")) {
                    return OwnedBytes.fromSlice(cg.alloc, t);
                }
            }
            if (t := cg.getLocalZigType(sym)) {
                if (cg.narrowed_null_vars.contains(sym) && t.len > 0 && t[0] == '?') {
                    return OwnedBytes.fromSlice(cg.alloc, t[1..]);
                }
                return OwnedBytes.fromSlice(cg.alloc, t);
            }
            if (!cg.current_class_name.isEmpty()) {
                if (cid := cg.class_defs.get(cg.strSlice(cg.current_class_name))) {
                    const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        const f = cg.pool.getField(fids[i]);
                        if (std.mem.eql(u8, cg.astIdentText(f.ident), sym)) {
                            return mapTypeToOwned(cg, f.ty);
                        }
                    }
                }
            }
        },
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            const prop = cg.astIdentText(mem.prop);
            if (mem.obj != NO_NODE) {
                switch (cg.pool.getExpr(mem.obj)) {
                    .Ident => |id| {
                        const osym = cg.astIdentText(id);
                        if (std.mem.eql(u8, osym, "Math")) return OwnedBytes.fromSlice(cg.alloc, "f32");
                        if (tname := resolveVarTypeName(cg, osym)) {
                            if (cid := cg.class_defs.get(tname)) {
                                const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                                let i: usize = 0;
                                while (i < fids.len) : (i += 1) {
                                    const f = cg.pool.getField(fids[i]);
                                    if (std.mem.eql(u8, cg.astIdentText(f.ident), prop)) {
                                        return mapTypeToOwned(cg, f.ty);
                                    }
                                }
                            }
                        }
                    },
                    else => {},
                }
            }
            if (std.mem.eql(u8, prop, "node_id") || std.mem.eql(u8, prop, "local_id")) {
                return OwnedBytes.fromSlice(cg.alloc, "u32");
            }
            if (std.mem.eql(u8, prop, "string")) return OwnedBytes.fromSlice(cg.alloc, "[]const u8");
            if (std.mem.eql(u8, prop, "int")) return OwnedBytes.fromSlice(cg.alloc, "i32");
        },
        .ReflectType, .ReflectOf => return OwnedBytes.fromSlice(cg.alloc, "*const TypeInfo"),
        .TypeVal => return OwnedBytes.fromSlice(cg.alloc, "type"),
        else => {},
    }

    return OwnedBytes.fromSlice(cg.alloc, "*anyopaque");
}

fn inferZigMemberCall(
    cg: *Codegen,
    mid: u32,
    aids: []const u32,
): RaiiColError!(OwnedBytes?) {
    const mem = cg.pool.getMemberExpr(mid);
    const prop = cg.astIdentText(mem.prop);
    if (std.mem.eql(u8, prop, "getField") || std.mem.eql(u8, prop, "getMethod")) {
        const obj_zig = inferZigType(cg, NO_NODE, mem.obj)?;
        const oz = obj_zig.asSlice();
        if (std.mem.eql(u8, oz, "*const TypeInfo") || std.mem.eql(u8, oz, "TypeInfo")) {
            return OwnedBytes.fromSlice(cg.alloc, if (std.mem.eql(u8, prop, "getField")) "?FieldInfo" else "?MethodInfo")?;
        }
    }

    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |oid| {
                const osym = cg.astIdentText(oid);
                if (std.mem.eql(u8, osym, "super")) {
                    if (!cg.current_class_name.isEmpty()) {
                        let sup = OwnedBytes.init(cg.alloc);
                        sup.appendSlice("__super_")?;
                        sup.appendSlice(prop)?;
                        const lm_opt = lookupMethod(cg, cg.strSlice(cg.current_class_name), sup.asSlice())?;
                        if (lm := lm_opt) {
                            if (lm.ret_ty != NO_NODE) return mapTypeToOwned(cg, lm.ret_ty)?;
                        }
                    }
                } else if (tname := resolveVarTypeName(cg, osym)) {
                    const lm_opt = lookupMethod(cg, tname, prop)?;
                    if (lm := lm_opt) {
                        if (lm.ret_ty != NO_NODE) return mapTypeToOwned(cg, lm.ret_ty)?;
                    }
                } else if (cg.class_defs.contains(osym)) {
                    const lm_opt = lookupMethod(cg, osym, prop)?;
                    if (lm := lm_opt) {
                        if (lm.ret_ty != NO_NODE) return mapTypeToOwned(cg, lm.ret_ty)?;
                    }
                }
            },
            else => {
                let oty = inferCpType(cg, mem.obj)?;
                while (oty != NO_NODE) {
                    switch (cg.pool.getType(oty)) {
                        .BorrowType => |bt| { oty = bt.inner; },
                        .RawPtr => |rp| { oty = rp.inner; },
                        .Shared => |inner| { oty = inner; },
                        else => break,
                    }
                }
                if (oty != NO_NODE) {
                    switch (cg.pool.getType(oty)) {
                        .Ref => |id| {
                            const lm_opt = lookupMethod(cg, cg.astIdentText(id), prop)?;
                            if (lm := lm_opt) {
                                if (lm.ret_ty != NO_NODE) return mapTypeToOwned(cg, lm.ret_ty)?;
                            }
                        },
                        else => {},
                    }
                }
            },
        }
    }

    if (std.mem.eql(u8, prop, "split") && aids.len == 1) {
        let arg_is_int = false;
        switch (cg.pool.getExpr(aids[0])) {
            .Lit => |l| {
                switch (l) {
                    .Int => { arg_is_int = true; },
                    else => {},
                }
            },
            else => {
                arg_is_int = isIntTypeId(cg, inferCpType(cg, aids[0])?);
            },
        }
        if (arg_is_int) {
            let cur = inferCpType(cg, mem.obj)?;
            let is_const = false;
            let elem_ty: TypeId = NO_NODE;
            while (cur != NO_NODE) {
                switch (cg.pool.getType(cur)) {
                    .BorrowType => |bt| {
                        if (!bt.is_mut) is_const = true;
                        cur = bt.inner;
                    },
                    .RawPtr => |rp| {
                        if (rp.depth == 1) { cur = rp.inner; } else break;
                    },
                    .Shared => |inner| { cur = inner; },
                    .Array => |elem| { elem_ty = elem; break; },
                    .FixedArray => |fa| { elem_ty = fa.elem; break; },
                    else => break,
                }
            }
            if (elem_ty != NO_NODE) {
                let elem_z = mapTypeToOwned(cg, elem_ty)?;
                let out = OwnedBytes.init(cg.alloc);
                if (is_const) {
                    out.appendSlice("struct { []const ")?;
                    out.appendSlice(elem_z.asSlice())?;
                    out.appendSlice(", []const ")?;
                    out.appendSlice(elem_z.asSlice())?;
                    out.appendSlice(" }")?;
                } else {
                    out.appendSlice("struct { []")?;
                    out.appendSlice(elem_z.asSlice())?;
                    out.appendSlice(", []")?;
                    out.appendSlice(elem_z.asSlice())?;
                    out.appendSlice(" }")?;
                }
                return out;
            }
        }
    }

    if ((std.mem.eql(u8, prop, "indexOf")
        || std.mem.eql(u8, prop, "lastIndexOf")
        || std.mem.eql(u8, prop, "charCodeAt")) && aids.len == 1)
    {
        return OwnedBytes.fromSlice(cg.alloc, "i32")?;
    }
    if (std.mem.eql(u8, prop, "includes")
        || std.mem.eql(u8, prop, "startsWith")
        || std.mem.eql(u8, prop, "endsWith")
        || std.mem.eql(u8, prop, "test"))
    {
        return OwnedBytes.fromSlice(cg.alloc, "bool")?;
    }
    if (std.mem.eql(u8, prop, "slice")
        || std.mem.eql(u8, prop, "substring")
        || std.mem.eql(u8, prop, "toLowerCase")
        || std.mem.eql(u8, prop, "toUpperCase")
        || std.mem.eql(u8, prop, "replace")
        || std.mem.eql(u8, prop, "match")
        || std.mem.eql(u8, prop, "exec")
        || std.mem.eql(u8, prop, "toString"))
    {
        return OwnedBytes.fromSlice(cg.alloc, "[]const u8")?;
    }
    if (std.mem.eql(u8, prop, "accept")) return OwnedBytes.fromSlice(cg.alloc, "*Socket")?;
    if (std.mem.eql(u8, prop, "get")) {
        let oty = inferCpType(cg, mem.obj)?;
        while (oty != NO_NODE) {
            switch (cg.pool.getType(oty)) {
                .BorrowType => |bt| { oty = bt.inner; },
                else => break,
            }
        }
        if (oty != NO_NODE) {
            switch (cg.pool.getType(oty)) {
                .Map => |tp| {
                    let out = OwnedBytes.init(cg.alloc);
                    out.appendByte('?')?;
                    mapTypeToZig(cg, tp.val, &out)?;
                    return out;
                },
                .Dict => |tp| {
                    let out = OwnedBytes.init(cg.alloc);
                    out.appendByte('?')?;
                    mapTypeToZig(cg, tp.val, &out)?;
                    return out;
                },
                else => {},
            }
        }
    }
    if (std.mem.eql(u8, prop, "peek")
        || std.mem.eql(u8, prop, "peek_front")
        || std.mem.eql(u8, prop, "peek_back")
        || std.mem.eql(u8, prop, "pop")
        || std.mem.eql(u8, prop, "pop_front")
        || std.mem.eql(u8, prop, "pop_back")
        || std.mem.eql(u8, prop, "min_key")
        || std.mem.eql(u8, prop, "max_key")
        || std.mem.eql(u8, prop, "min")
        || std.mem.eql(u8, prop, "max")
        || std.mem.eql(u8, prop, "insert")
        || std.mem.eql(u8, prop, "remove"))
    {
        return OwnedBytes.fromSlice(cg.alloc, "?Message")?;
    }
    if (std.mem.eql(u8, prop, "has")
        || std.mem.eql(u8, prop, "delete")
        || std.mem.eql(u8, prop, "is_empty"))
    {
        return OwnedBytes.fromSlice(cg.alloc, "bool")?;
    }
    if (std.mem.eql(u8, prop, "size")) return OwnedBytes.fromSlice(cg.alloc, "i32")?;
    if (std.mem.eql(u8, prop, "len")) return OwnedBytes.fromSlice(cg.alloc, "usize")?;
    if (std.mem.eql(u8, prop, "keys") || std.mem.eql(u8, prop, "values")) {
        return OwnedBytes.fromSlice(cg.alloc, "[]Message")?;
    }
    if (std.mem.eql(u8, prop, "entries")) return OwnedBytes.fromSlice(cg.alloc, "[]MessageEntry")?;
    if (std.mem.eql(u8, prop, "read")) return OwnedBytes.fromSlice(cg.alloc, "[]const u8")?;

    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |id| {
                if (std.mem.eql(u8, cg.astIdentText(id), "Math")) {
                    return OwnedBytes.fromSlice(cg.alloc, "f32")?;
                }
            },
            else => {},
        }
    }
    return null;
}
