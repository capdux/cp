// cpc_cp/src/codegen/types_map.cp
// 1:1 lossless port of `cpc/src/codegen/types/map_type.rs` (CP -> Zig type mapping,
// raw-pointer bases, call/generic type symbol rewriting, inline container lowering,
// and pure-expression Zig emission). Re-exports all type metadata helpers from `types_meta.cp`.

import std from "std";
import {
    OwnedBytes, ManagedVec, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { tokenize } from "../lexer.cp";
import { activeLimits } from "../limits.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import {
    IdRange, Ident,
    TypeId, TypeNode, ErrorType, ArraySize, FixedArrayType,
    TypePair, FnType, ResultTypeNode, BorrowTypeNode, RawPtrType,
    SentinelType, AlignedType, ExprId,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import { Parser } from "../parser/state.cp";
import { parseType } from "../parser/types.cp";
import {
    appendEscapedZigIdent, lowerStructBody,
} from "./zig_escape.cp";
import {
    Codegen, CgAnonObjEntry,
} from "./state.cp";
import {
    splitBeforeGenericOrCall, trimLeftChars, isAllAsciiUpper,
    isCustomIntIdent, mapVectorShortName,
    isErrorSetName, mapErrorType, isNativeErrorUnionErr, isExplicitPtrType,
} from "./types_meta.cp";

export * from "./types_meta.cp";

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isAsciiAlnum(b: u8): bool {
    return isAsciiAlpha(b) || isAsciiDigit(b);
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}


fn copyIdentToPool(dst: *AstPool, src: *AstPool, src_code: []const u8, id: Ident): RaiiColError!Ident {
    const txt = src.identText(src_code, id);
    return dst.makeIdent(id.span, txt);
}

fn copyTypeIdListToPool(dst: *AstPool, src: *AstPool, src_code: []const u8, range: IdRange): RaiiColError!IdRange {
    const ids = src.getIdSlice(range);
    if (ids.len == 0) return IdRange.empty();
    let out = ManagedVec<u32>.init(dst.alloc);
    out.reserve(ids.len)?;
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const copied = copyTypeToPool(dst, src, src_code, ids[i])?;
        out.push(copied)?;
    }
    return dst.pushIdList(out.asSlice());
}

fn copyIdentIdListToPool(dst: *AstPool, src: *AstPool, src_code: []const u8, range: IdRange): RaiiColError!IdRange {
    const ids = src.getIdSlice(range);
    if (ids.len == 0) return IdRange.empty();
    let out = ManagedVec<u32>.init(dst.alloc);
    out.reserve(ids.len)?;
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const cid = copyIdentToPool(dst, src, src_code, src.getIdent(ids[i]))?;
        out.push(dst.pushIdent(cid)?)?;
    }
    return dst.pushIdList(out.asSlice());
}

fn copyErrorTypeToPool(dst: *AstPool, src: *AstPool, src_code: []const u8, err: ErrorType): RaiiColError!ErrorType {
    switch (err) {
        .Named => |id| return ErrorType{ Named: copyIdentToPool(dst, src, src_code, id)? },
        .BoxDyn => |id| return ErrorType{ BoxDyn: copyIdentToPool(dst, src, src_code, id)? },
        .Union => |r| return ErrorType{ Union: copyIdentIdListToPool(dst, src, src_code, r)? },
        .AnonSet => |r| return ErrorType{ AnonSet: copyIdentIdListToPool(dst, src, src_code, r)? },
        .DefaultError => return ErrorType.DefaultError,
        .AnyErr => return ErrorType.AnyErr,
    }
}

fn copyTypeToPool(dst: *AstPool, src: *AstPool, src_code: []const u8, tid: TypeId): RaiiColError!TypeId {
    if (tid == NO_NODE) return NO_NODE;
    switch (src.getType(tid)) {
        .U8 => return dst.pushType(TypeNode.U8),
        .I8 => return dst.pushType(TypeNode.I8),
        .U16 => return dst.pushType(TypeNode.U16),
        .I16 => return dst.pushType(TypeNode.I16),
        .I32 => return dst.pushType(TypeNode.I32),
        .U32 => return dst.pushType(TypeNode.U32),
        .I64 => return dst.pushType(TypeNode.I64),
        .U64 => return dst.pushType(TypeNode.U64),
        .I128 => return dst.pushType(TypeNode.I128),
        .U128 => return dst.pushType(TypeNode.U128),
        .ISize => return dst.pushType(TypeNode.ISize),
        .USize => return dst.pushType(TypeNode.USize),
        .F32 => return dst.pushType(TypeNode.F32),
        .F64 => return dst.pushType(TypeNode.F64),
        .Bool => return dst.pushType(TypeNode.Bool),
        .String => return dst.pushType(TypeNode.String),
        .Void => return dst.pushType(TypeNode.Void),
        .Any => return dst.pushType(TypeNode.Any),
        .PID => return dst.pushType(TypeNode.PID),
        .Unknown => return dst.pushType(TypeNode.Unknown),
        .CStr => return dst.pushType(TypeNode.CStr),
        .Auto => return dst.pushType(TypeNode.Auto),
        .Array => |inner| return dst.pushType(TypeNode{ Array: copyTypeToPool(dst, src, src_code, inner)? }),
        .FixedArray => |fa| {
            const elem = copyTypeToPool(dst, src, src_code, fa.elem)?;
            const sz = switch (fa.size) {
                .Literal => |n| ArraySize{ Literal: n },
                .Ident => |id| ArraySize{ Ident: copyIdentToPool(dst, src, src_code, id)? },
                .Expr => |sr| ArraySize{ Expr: dst.internStr(src.strSlice(src_code, sr))? },
            };
            return dst.pushType(TypeNode{ FixedArray: FixedArrayType{ elem: elem, size: sz } });
        },
        .Map => |tp| return dst.pushType(TypeNode{
            Map: TypePair{
                key: copyTypeToPool(dst, src, src_code, tp.key)?,
                val: copyTypeToPool(dst, src, src_code, tp.val)?,
            },
        }),
        .Dict => |tp| return dst.pushType(TypeNode{
            Dict: TypePair{
                key: copyTypeToPool(dst, src, src_code, tp.key)?,
                val: copyTypeToPool(dst, src, src_code, tp.val)?,
            },
        }),
        .Set => |inner| return dst.pushType(TypeNode{ Set: copyTypeToPool(dst, src, src_code, inner)? }),
        .Tuple => |ts| return dst.pushType(TypeNode{ Tuple: copyTypeIdListToPool(dst, src, src_code, ts)? }),
        .Ref => |id| return dst.pushType(TypeNode{ Ref: copyIdentToPool(dst, src, src_code, id)? }),
        .Fn => |ft| return dst.pushType(TypeNode{
            Fn: FnType{
                params: copyTypeIdListToPool(dst, src, src_code, ft.params)?,
                ret: copyTypeToPool(dst, src, src_code, ft.ret)?,
            },
        }),
        .CFn => |ft| return dst.pushType(TypeNode{
            CFn: FnType{
                params: copyTypeIdListToPool(dst, src, src_code, ft.params)?,
                ret: copyTypeToPool(dst, src, src_code, ft.ret)?,
            },
        }),
        .ErrorUnion => |inner| return dst.pushType(TypeNode{ ErrorUnion: copyTypeToPool(dst, src, src_code, inner)? }),
        .ResultType => |rt| return dst.pushType(TypeNode{
            ResultType: ResultTypeNode{
                ok_ty: copyTypeToPool(dst, src, src_code, rt.ok_ty)?,
                err_ty: copyErrorTypeToPool(dst, src, src_code, rt.err_ty)?,
            },
        }),
        .Optional => |inner| return dst.pushType(TypeNode{ Optional: copyTypeToPool(dst, src, src_code, inner)? }),
        .BorrowType => |bt| return dst.pushType(TypeNode{
            BorrowType: BorrowTypeNode{
                inner: copyTypeToPool(dst, src, src_code, bt.inner)?,
                is_mut: bt.is_mut,
                lifetimes: IdRange.empty(),
            },
        }),
        .Shared => |inner| return dst.pushType(TypeNode{ Shared: copyTypeToPool(dst, src, src_code, inner)? }),
        .BoxDyn => |id| return dst.pushType(TypeNode{ BoxDyn: copyIdentToPool(dst, src, src_code, id)? }),
        .BareDyn => |id| return dst.pushType(TypeNode{ BareDyn: copyIdentToPool(dst, src, src_code, id)? }),
        .RawPtr => |rp| return dst.pushType(TypeNode{
            RawPtr: RawPtrType{
                inner: copyTypeToPool(dst, src, src_code, rp.inner)?,
                depth: rp.depth,
            },
        }),
        .ManyRawPtr => |inner| return dst.pushType(TypeNode{ ManyRawPtr: copyTypeToPool(dst, src, src_code, inner)? }),
        .CPtr => |inner| return dst.pushType(TypeNode{ CPtr: copyTypeToPool(dst, src, src_code, inner)? }),
        .SentinelPtr => |sp| return dst.pushType(TypeNode{
            SentinelPtr: SentinelType{
                inner: copyTypeToPool(dst, src, src_code, sp.inner)?,
                sentinel: dst.internStr(src.strSlice(src_code, sp.sentinel))?,
            },
        }),
        .SentinelSlice => |ss| return dst.pushType(TypeNode{
            SentinelSlice: SentinelType{
                inner: copyTypeToPool(dst, src, src_code, ss.inner)?,
                sentinel: dst.internStr(src.strSlice(src_code, ss.sentinel))?,
            },
        }),
        .Aligned => |al| return dst.pushType(TypeNode{
            Aligned: AlignedType{
                qual: dst.internStr(src.strSlice(src_code, al.qual))?,
                inner: copyTypeToPool(dst, src, src_code, al.inner)?,
            },
        }),
        else => return dst.pushType(TypeNode.Any),
    }
}

fn parseStandaloneTypeIntoPool(cg: *Codegen, text: []const u8): RaiiColError!TypeId {
    const lex_out = tokenize(cg.alloc, text)?;
    let sub_pool = AstPool.init(cg.alloc);
    let sub_diags = DiagnosticBag.init(cg.alloc);
    let parser = Parser.init(
        cg.alloc,
        text,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &sub_pool,
        &sub_diags,
        activeLimits(),
    );
    const parsed_id = parseType(&parser) catch return NO_NODE;
    if (sub_diags.hasErrors() || !parser.isAtEnd()) {
        return NO_NODE;
    }
    return copyTypeToPool(cg.pool, &sub_pool, text, parsed_id);
}

// ============================================================================
// Alias Resolution, Error Sets & Core Type Predicates
// ============================================================================


pub fn isInlineContainerTypeSym(sym: []const u8): bool {
    let s = std.mem.trimStart(u8, trimLeftChars(sym, '?'), " \t\r\n");
    if (std.mem.startsWith(u8, s, "packed") && s.len > 6 && isAsciiSpace(s[6])) {
        s = std.mem.trimStart(u8, s[6..], " \t\r\n");
    } else if (std.mem.startsWith(u8, s, "extern") && s.len > 6 && isAsciiSpace(s[6])) {
        s = std.mem.trimStart(u8, s[6..], " \t\r\n");
    }
    const kws: [3]([]const u8) = [ "struct", "union", "enum" ];
    let i: usize = 0;
    while (i < kws.len) : (i += 1) {
        const kw = kws[i];
        if (std.mem.startsWith(u8, s, kw)) {
            const rest = s[kw.len..];
            if (rest.len == 0 || rest[0] == '{' || rest[0] == '(' || isAsciiSpace(rest[0])) {
                return true;
            }
        }
    }
    return false;
}

pub fn mapTypeName(cg: *Codegen, name: []const u8, out: *OwnedBytes): RaiiColError!void {
    if (std.mem.eql(u8, name, "i8")
        || std.mem.eql(u8, name, "u8")
        || std.mem.eql(u8, name, "i16")
        || std.mem.eql(u8, name, "u16")
        || std.mem.eql(u8, name, "i32")
        || std.mem.eql(u8, name, "u32")
        || std.mem.eql(u8, name, "i64")
        || std.mem.eql(u8, name, "u64")
        || std.mem.eql(u8, name, "isize")
        || std.mem.eql(u8, name, "usize")
        || std.mem.eql(u8, name, "f32")
        || std.mem.eql(u8, name, "f64")
        || std.mem.eql(u8, name, "bool"))
    {
        out.appendSlice(name)?;
        return;
    }
    if (std.mem.eql(u8, name, "string")) {
        out.appendSlice("[]const u8")?;
        return;
    }
    if (v := mapVectorShortName(name)) {
        out.appendSlice(v)?;
        return;
    }
    if (std.mem.startsWith(u8, name, "Mutex<") && name[name.len - 1] == '>') {
        out.appendSlice("CpMutex(")?;
        mapTypeName(cg, name[6 .. name.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.startsWith(u8, name, "RwLock<") && name[name.len - 1] == '>') {
        out.appendSlice("CpRwLock(")?;
        mapTypeName(cg, name[7 .. name.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.startsWith(u8, name, "Atomic<") && name[name.len - 1] == '>') {
        out.appendSlice("CpAtomic(")?;
        mapTypeName(cg, name[7 .. name.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    const lt_opt = std.mem.indexOfScalar(u8, name, '<');
    if (pos := lt_opt) {
        if (name[name.len - 1] == '>') {
            out.appendSlice(name[0..pos])?;
            out.appendByte('(')?;
            mapGenericArgsStr(cg, name[pos + 1 .. name.len - 1], out)?;
            out.appendByte(')')?;
            return;
        }
    }
    if (name.len > 0
        && name[0] != '@'
        && std.mem.indexOfScalar(u8, name, '(') != null
        && std.mem.indexOfScalar(u8, name, ')') != null)
    {
        mapCallTypeSym(cg, name, out)?;
        return;
    }
    out.appendSlice(name)?;
}

pub fn mapCallTypeSym(cg: *Codegen, sym: []const u8, out: *OwnedBytes): RaiiColError!void {
    if (sym.len > 0 && sym[0] == '@') {
        out.appendSlice(sym)?;
        return;
    }
    let i: usize = 0;
    while (i < sym.len) {
        if (sym[i] == '(') {
            const start = i + 1;
            let depth: usize = 1;
            let j = start;
            let in_str = false;
            while (j < sym.len && depth > 0) {
                const b = sym[j];
                if (in_str) {
                    if (b == '\\' && j + 1 < sym.len) {
                        j += 2;
                        continue;
                    }
                    if (b == '"') in_str = false;
                    j += 1;
                    continue;
                }
                if (b == '"') {
                    in_str = true;
                } else if (b == '(') {
                    depth += 1;
                } else if (b == ')') {
                    depth -= 1;
                }
                if (depth == 0) break;
                j += 1;
            }
            if (depth == 0) {
                out.appendByte('(')?;
                mapGenericArgsStr(cg, sym[start..j], out)?;
                out.appendByte(')')?;
                i = j + 1;
                continue;
            }
        }
        out.appendByte(sym[i])?;
        i += 1;
    }
}

fn isSimplePrimType(s: []const u8): bool {
    const prims: [14]([]const u8) = [
        "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64",
        "usize", "isize", "f32", "f64", "bool", "string",
    ];
    let i: usize = 0;
    while (i < prims.len) : (i += 1) {
        if (std.mem.eql(u8, s, prims[i])) return true;
    }
    return false;
}

pub fn mapGenericArgsStr(cg: *Codegen, args: []const u8, out: *OwnedBytes): RaiiColError!void {
    let depth: i32 = 0;
    let start: usize = 0;
    let emitted: usize = 0;
    let i: usize = 0;
    while (i <= args.len) : (i += 1) {
        let is_sep = i == args.len;
        if (!is_sep) {
            const c = args[i];
            if (c == '[' || c == '(' || c == '<' || c == '{') {
                depth += 1;
            } else if (c == ']' || c == ')' || c == '>' || c == '}') {
                depth -= 1;
            } else if (c == ',' && depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            const part = std.mem.trim(u8, args[start..i], " \t\r\n");
            start = i + 1;
            if (part.len == 0) continue;
            if (emitted > 0) out.appendSlice(", ")?;
            emitted += 1;
            mapSingleGenericArg(cg, part, out)?;
        }
    }
}

fn mapSingleGenericArg(cg: *Codegen, p: []const u8, out: *OwnedBytes): RaiiColError!void {
    if (p.len >= 2 && p[0] == '[' && p[p.len - 1] == ']') {
        const inner = std.mem.trim(u8, p[1 .. p.len - 1], " \t\r\n");
        if (isSimplePrimType(inner)) {
            out.appendSlice("[]")?;
            if (std.mem.eql(u8, inner, "string")) {
                out.appendSlice("[]const u8")?;
            } else {
                out.appendSlice(inner)?;
            }
            return;
        }
        const looks_type = std.mem.indexOfScalar(u8, inner, '!') != null
            || std.mem.indexOfScalar(u8, inner, '<') != null
            || (inner.len > 0 && (inner[0] == '*' || inner[0] == '[' || inner[inner.len - 1] == '?'));
        if (looks_type) {
            const tid = parseStandaloneTypeIntoPool(cg, inner)?;
            if (tid != NO_NODE) {
                out.appendSlice("[]")?;
                mapTypeToZig(cg, tid, out)?;
                return;
            }
        }
        out.appendSlice(".{ ")?;
        out.appendSlice(inner)?;
        out.appendSlice(" }")?;
        return;
    }

    const complex = std.mem.indexOfScalar(u8, p, '!') != null
        || (std.mem.indexOfScalar(u8, p, '<') != null && p[p.len - 1] == '>')
        || (p.len > 0 && p[0] != '@' && std.mem.indexOfScalar(u8, p, '(') != null && std.mem.indexOfScalar(u8, p, ')') != null)
        || (p.len > 0 && (p[p.len - 1] == '?' || p[0] == '*' || p[0] == '?'))
        || std.mem.startsWith(u8, p, "[*")
        || std.mem.startsWith(u8, p, "[:")
        || std.mem.startsWith(u8, p, "[]");
    if (complex) {
        const tid = parseStandaloneTypeIntoPool(cg, p)?;
        if (tid != NO_NODE) {
            mapTypeToZig(cg, tid, out)?;
            return;
        }
        if (std.mem.indexOfScalar(u8, p, '<') != null && p[p.len - 1] == '>') {
            mapTypeName(cg, p, out)?;
            return;
        }
        if (p.len > 0 && p[0] != '@' && std.mem.indexOfScalar(u8, p, '(') != null && std.mem.indexOfScalar(u8, p, ')') != null) {
            mapCallTypeSym(cg, p, out)?;
            return;
        }
    }
    if (std.mem.eql(u8, p, "string")) {
        out.appendSlice("[]const u8")?;
        return;
    }
    out.appendSlice(p)?;
}

pub fn mapRawPtrBase(cg: *Codegen, ty_id: TypeId, out: *OwnedBytes): RaiiColError!void {
    if (ty_id == NO_NODE) {
        out.appendSlice("anyopaque")?;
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
        .String => out.appendSlice("[]const u8")?,
        .CStr => out.appendSlice("[*:0]u8")?,
        .Void, .Any => out.appendSlice("anyopaque")?,
        .BorrowType => |bt| {
            if (!bt.is_mut && bt.inner != NO_NODE && cg.pool.getType(bt.inner) == .Array) {
                mapBorrowTypeToZig(cg, bt, out)?;
                return;
            }
            if (!bt.is_mut) {
                out.appendSlice("const ")?;
            }
            mapRawPtrBase(cg, bt.inner, out)?;
        },
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "anyopaque") || std.mem.eql(u8, sym, "any")) {
                out.appendSlice("anyopaque")?;
            } else if (isInlineContainerTypeSym(sym)) {
                const lowered = lowerStructBody(cg.alloc, sym)?;
                out.appendSlice(lowered.asSlice())?;
            } else {
                out.appendSlice(sym)?;
            }
        },
        .Aligned => |al| {
            out.appendSlice(cg.astStrText(al.qual))?;
            mapRawPtrBase(cg, al.inner, out)?;
        },
        else => mapTypeToZig(cg, ty_id, out)?,
    }
}

pub fn exprToZigPure(cg: *Codegen, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendSlice("true")?;
        return;
    }
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
        .Lit => |l| {
            switch (l) {
                .Int => |n| out.appendFmt("{d}", .{n})?,
                .Float => |fv| out.appendFmt("{d}", .{fv})?,
                .Str => |sr| {
                    out.appendByte('"')?;
                    out.appendSlice(cg.astStrText(sr))?;
                    out.appendByte('"')?;
                },
                .Bool => |bv| out.appendSlice(if (bv) "true" else "false")?,
                .Null => out.appendSlice("null")?,
                .Undefined => out.appendSlice("undefined")?,
            }
        },
        .Member => |mid| {
            if (cg.isTestingAllocatorMember(mid)) {
                out.appendSlice("(if (@import(\"builtin\").is_test) std.testing.allocator else std.heap.page_allocator)")?;
                return;
            }
            const mem = cg.pool.getMemberExpr(mid);
            exprToZigPure(cg, mem.obj, out)?;
            out.appendByte('.')?;
            out.appendSlice(cg.astIdentText(mem.prop))?;
        },
        .Bin => |b| {
            const op_str: []const u8 = switch (b.op) {
                .Eq => "==",
                .NotEq => "!=",
                .Lt => "<",
                .LtEq => "<=",
                .Gt => ">",
                .GtEq => ">=",
                .LogicalAnd => "and",
                .LogicalOr => "or",
                else => "==",
            };
            out.appendByte('(')?;
            exprToZigPure(cg, b.left, out)?;
            out.appendByte(' ')?;
            out.appendSlice(op_str)?;
            out.appendByte(' ')?;
            exprToZigPure(cg, b.right, out)?;
            out.appendByte(')')?;
        },
        .Neg => |inner| {
            let sub = OwnedBytes.init(cg.alloc);
            exprToZigPure(cg, inner, &sub)?;
            const s = sub.asSlice();
            if (s.len > 0 && s[0] == '-') {
                out.appendSlice("(-(")?;
                out.appendSlice(s)?;
                out.appendSlice("))")?;
            } else {
                out.appendSlice("(-")?;
                out.appendSlice(s)?;
                out.appendByte(')')?;
            }
        },
        .Unwrap => |inner| {
            exprToZigPure(cg, inner, out)?;
            out.appendSlice(".?")?;
        },
        else => out.appendSlice("true")?,
    }
}

pub fn mapTypeToOwned(cg: *Codegen, ty_id: TypeId): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(cg.alloc);
    mapTypeToZig(cg, ty_id, &out)?;
    return out;
}

pub fn mapTypeToZig(cg: *Codegen, ty_id: TypeId, out: *OwnedBytes): RaiiColError!void {
    if (ty_id == NO_NODE) {
        out.appendSlice("i32")?;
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
        .String => out.appendSlice("[]const u8")?,
        .PID => out.appendSlice("PID")?,
        .Void => out.appendSlice("void")?,
        .Any => out.appendSlice("*anyopaque")?,
        .Auto => out.appendSlice("anytype")?,
        .Array => |inner| {
            out.appendSlice("[]")?;
            mapTypeToZig(cg, inner, out)?;
        },
        .FixedArray => |fa| {
            out.appendByte('[')?;
            switch (fa.size) {
                .Literal => |n| out.appendFmt("{d}", .{n})?,
                .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
                .Expr => |sr| out.appendSlice(cg.astStrText(sr))?,
            }
            out.appendByte(']')?;
            mapTypeToZig(cg, fa.elem, out)?;
        },
        .Map => out.appendSlice("*Map")?,
        .Dict => out.appendSlice("*Dict")?,
        .Set => out.appendSlice("*Set")?,
        .Ref => |id| {
            mapRefTypeToZig(cg, cg.astIdentText(id), out)?;
        },
        .BorrowType => |bt| {
            mapBorrowTypeToZig(cg, bt, out)?;
        },
        .Shared => |inner| {
            let sub = mapTypeToOwned(cg, inner)?;
            const s = sub.asSlice();
            if (s.len > 0 && s[0] == '*') {
                out.appendSlice(s)?;
            } else {
                out.appendByte('*')?;
                out.appendSlice(s)?;
            }
        },
        .Optional => |inner| {
            out.appendByte('?')?;
            mapTypeToZig(cg, inner, out)?;
        },
        .ErrorUnion => |inner| {
            if (cg.is_lib_mode) {
                out.appendByte('!')?;
            } else {
                out.appendSlice("anyerror!")?;
            }
            mapTypeToZig(cg, inner, out)?;
        },
        .ResultType => |rt| {
            let err_buf = OwnedBytes.init(cg.alloc);
            mapErrorType(cg, rt.err_ty, &err_buf)?;
            let ok_buf = mapTypeToOwned(cg, rt.ok_ty)?;
            if (isNativeErrorUnionErr(cg, rt.err_ty)?) {
                out.appendSlice(err_buf.asSlice())?;
                out.appendByte('!')?;
                out.appendSlice(ok_buf.asSlice())?;
            } else {
                out.appendSlice("CpResult(")?;
                out.appendSlice(ok_buf.asSlice())?;
                out.appendSlice(", ")?;
                out.appendSlice(err_buf.asSlice())?;
                out.appendByte(')')?;
            }
        },
        .BoxDyn => |id| out.appendSlice(cg.astIdentText(id))?,
        .BareDyn => |id| {
            const sym = cg.astIdentText(id);
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendSlice("Bare 'dyn ")?;
            msg.appendSlice(sym)?;
            msg.appendSlice("' cannot be placed on the stack; use 'Box<dyn ")?;
            msg.appendSlice(sym)?;
            msg.appendSlice(">' instead")?;
            cg.reportErrorAt(id.span, msg.asSlice())?;
            out.appendSlice(sym)?;
        },
        .Tuple => |ts| {
            const ids = cg.pool.getIdSlice(ts);
            out.appendSlice("struct { ")?;
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                mapTypeToZig(cg, ids[i], out)?;
            }
            out.appendSlice(" }")?;
        },
        .Object => |fields| {
            const fids = cg.pool.getIdSlice(fields);
            let body = OwnedBytes.init(cg.alloc);
            let name = OwnedBytes.init(cg.alloc);
            body.appendSlice("struct { ")?;
            name.appendSlice("__CpObj")?;
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (i > 0) body.appendSlice(", ")?;
                const f = cg.pool.getField(fids[i]);
                const fname = cg.astIdentText(f.ident);
                let fty = mapTypeToOwned(cg, f.ty)?;
                appendEscapedZigIdent(&body, fname)?;
                body.appendSlice(": ")?;
                body.appendSlice(fty.asSlice())?;

                name.appendByte('_')?;
                let k: usize = 0;
                while (k < fname.len) : (k += 1) {
                    name.appendByte(if (isAsciiAlnum(fname[k])) fname[k] else '_')?;
                }
                name.appendByte('_')?;
                const fty_s = fty.asSlice();
                let m: usize = 0;
                while (m < fty_s.len) : (m += 1) {
                    name.appendByte(if (isAsciiAlnum(fty_s[m])) fty_s[m] else '_')?;
                }
            }
            body.appendSlice(" }")?;
            const name_s = name.asSlice();
            if (!cg.anon_obj_index.contains(name_s)) {
                const idx = cg.anon_obj_structs.len as u32;
                const n_cg = cg.internStr(name_s)?;
                const b_cg = cg.internStr(body.asSlice())?;
                cg.anon_obj_structs.push(CgAnonObjEntry{ name: n_cg, body: b_cg })?;
                cg.anon_obj_index.put(name_s, idx)?;
            }
            out.appendSlice(name_s)?;
        },
        .RawPtr => |rp| {
            let d: usize = 0;
            while (d < rp.depth) : (d += 1) {
                out.appendByte('*')?;
            }
            mapRawPtrBase(cg, rp.inner, out)?;
        },
        .ManyRawPtr => |inner| {
            out.appendSlice("[*]")?;
            mapRawPtrBase(cg, inner, out)?;
        },
        .CPtr => |inner| {
            out.appendSlice("[*c]")?;
            mapRawPtrBase(cg, inner, out)?;
        },
        .SentinelPtr => |sp| {
            out.appendSlice("[*:")?;
            out.appendSlice(cg.astStrText(sp.sentinel))?;
            out.appendByte(']')?;
            mapRawPtrBase(cg, sp.inner, out)?;
        },
        .SentinelSlice => |ss| {
            const val = cg.astStrText(ss.sentinel);
            if (std.mem.endsWith(u8, val, ":const")) {
                out.appendSlice("[:")?;
                out.appendSlice(val[0 .. val.len - 6])?;
                out.appendSlice("]const ")?;
                mapTypeToZig(cg, ss.inner, out)?;
            } else {
                out.appendSlice("[:")?;
                out.appendSlice(val)?;
                out.appendByte(']')?;
                mapTypeToZig(cg, ss.inner, out)?;
            }
        },
        .CStr => out.appendSlice("[*:0]const u8")?,
        .CFn => |ft| {
            const pids = cg.pool.getIdSlice(ft.params);
            out.appendSlice("*const fn (")?;
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                mapTypeToZig(cg, pids[i], out)?;
            }
            out.appendSlice(") callconv(.c) ")?;
            mapTypeToZig(cg, ft.ret, out)?;
        },
        .Fn => |ft| {
            const pids = cg.pool.getIdSlice(ft.params);
            out.appendSlice("*const fn (")?;
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                mapTypeToZig(cg, pids[i], out)?;
            }
            out.appendSlice(") ")?;
            mapTypeToZig(cg, ft.ret, out)?;
        },
        .Conditional => |ct| {
            out.appendSlice("if (")?;
            exprToZigPure(cg, ct.cond, out)?;
            out.appendSlice(") ")?;
            mapTypeToZig(cg, ct.then_ty, out)?;
            out.appendSlice(" else ")?;
            mapTypeToZig(cg, ct.else_ty, out)?;
        },
        .Aligned => |al| {
            out.appendSlice(cg.astStrText(al.qual))?;
            mapTypeToZig(cg, al.inner, out)?;
        },
        else => out.appendSlice("i32")?,
    }
}

fn mapRefTypeToZig(cg: *Codegen, sym: []const u8, out: *OwnedBytes): RaiiColError!void {
    if (v := mapVectorShortName(sym)) {
        out.appendSlice(v)?;
        return;
    }
    if (std.mem.eql(u8, sym, "TypeInfo")) {
        out.appendSlice("*const TypeInfo")?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "Mutex<") && sym[sym.len - 1] == '>') {
        out.appendSlice("CpMutex(")?;
        mapTypeName(cg, sym[6 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.eql(u8, sym, "Mutex")
        && !cg.type_aliases.contains("Mutex")
        && !cg.class_defs.contains("Mutex"))
    {
        out.appendSlice("CpBareMutex")?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "RwLock<") && sym[sym.len - 1] == '>') {
        out.appendSlice("CpRwLock(")?;
        mapTypeName(cg, sym[7 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.eql(u8, sym, "RwLock")
        && !cg.type_aliases.contains("RwLock")
        && !cg.class_defs.contains("RwLock"))
    {
        out.appendSlice("CpBareRwLock")?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "Atomic<") && sym[sym.len - 1] == '>') {
        out.appendSlice("CpAtomic(")?;
        mapTypeName(cg, sym[7 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.eql(u8, sym, "Atomic")) {
        out.appendSlice("CpAtomic(i32)")?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "LockGuard<") && sym[sym.len - 1] == '>') {
        out.appendSlice("LockGuard(")?;
        mapTypeName(cg, sym[10 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "ReadGuard<") && sym[sym.len - 1] == '>') {
        out.appendSlice("ReadGuard(")?;
        mapTypeName(cg, sym[10 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.startsWith(u8, sym, "WriteGuard<") && sym[sym.len - 1] == '>') {
        out.appendSlice("WriteGuard(")?;
        mapTypeName(cg, sym[11 .. sym.len - 1], out)?;
        out.appendByte(')')?;
        return;
    }
    if (std.mem.eql(u8, sym, "FieldInfo") || std.mem.eql(u8, sym, "MethodInfo") || std.mem.eql(u8, sym, "Managed")) {
        out.appendSlice(sym)?;
        return;
    }
    const lt_opt = std.mem.indexOfScalar(u8, sym, '<');
    if (pos := lt_opt) {
        if (sym[sym.len - 1] == '>') {
            out.appendSlice(sym[0..pos])?;
            out.appendByte('(')?;
            mapGenericArgsStr(cg, sym[pos + 1 .. sym.len - 1], out)?;
            out.appendByte(')')?;
            return;
        }
    }
    if (std.mem.eql(u8, sym, "cstring")) {
        out.appendSlice("[:0]const u8")?;
        return;
    }
    if (std.mem.eql(u8, sym, "unknown")) {
        out.appendSlice("?*anyopaque")?;
        return;
    }
    if (sym.len > 0 && sym[0] == '[') {
        out.appendSlice(sym)?;
        return;
    }
    if (isInlineContainerTypeSym(sym)) {
        const lowered = lowerStructBody(cg.alloc, sym)?;
        out.appendSlice(lowered.asSlice())?;
        return;
    }
    if (sym.len > 0
        && sym[0] != '@'
        && std.mem.indexOfScalar(u8, sym, '(') != null
        && std.mem.indexOfScalar(u8, sym, ')') != null)
    {
        mapCallTypeSym(cg, sym, out)?;
        return;
    }
    if (isCustomIntIdent(sym)) {
        out.appendSlice(sym)?;
        return;
    }
    const base_name = splitBeforeGenericOrCall(sym);
    if (std.mem.eql(u8, sym, "PID")
        || std.mem.eql(u8, sym, "Message")
        || std.mem.eql(u8, sym, "Error")
        || std.mem.eql(u8, sym, "anytype")
        || std.mem.eql(u8, sym, "anyopaque")
        || std.mem.eql(u8, sym, "type")
        || std.mem.eql(u8, sym, "anyerror")
        || std.mem.eql(u8, sym, "noreturn")
        || isAllAsciiUpper(sym)
        || std.mem.startsWith(u8, sym, "c_")
        || std.mem.startsWith(u8, sym, "Many")
        || std.mem.indexOfScalar(u8, sym, '.') != null
        || std.mem.indexOfScalar(u8, sym, '(') != null
        || std.mem.startsWith(u8, sym, "__AnonErr_")
        || std.mem.startsWith(u8, sym, "__UnionErr_")
        || cg.ref_classes.contains(sym)
        || cg.value_classes.contains(sym)
        || cg.value_classes.contains(base_name)
        || cg.enum_defs.contains(sym)
        || isErrorSetName(cg, sym)
        || cg.trait_defs.contains(sym))
    {
        out.appendSlice(sym)?;
        return;
    }
    if (cid := cg.class_defs.get(base_name)) {
        const cls = cg.pool.getClass(cid);
        if (!cls.generic_params.isEmpty() || cls.is_union || cls.is_ref) {
            out.appendSlice(sym)?;
            return;
        }
    } else if (!cg.ref_classes.contains(base_name)) {
        out.appendSlice(sym)?;
        return;
    }
    if (ta_id := cg.type_aliases.get(sym)) {
        const target = cg.pool.getTypeAlias(ta_id).target_ty;
        let target_base: []const u8 = "";
        if (target != NO_NODE) {
            switch (cg.pool.getType(target)) {
                .Ref => |tid| {
                    target_base = splitBeforeGenericOrCall(cg.astIdentText(tid));
                },
                else => {},
            }
        }
        if (cid := cg.class_defs.get(target_base)) {
            const cls = cg.pool.getClass(cid);
            if (!cls.generic_params.isEmpty()
                || cls.is_ref
                || cls.is_union
                || cg.value_classes.contains(target_base))
            {
                out.appendSlice(sym)?;
                return;
            }
        } else if (!cg.class_defs.contains(target_base)) {
            out.appendSlice(sym)?;
            return;
        }
    }
    out.appendByte('*')?;
    out.appendSlice(sym)?;
}

fn mapBorrowTypeToZig(cg: *Codegen, bt: BorrowTypeNode, out: *OwnedBytes): RaiiColError!void {
    if (!bt.is_mut) {
        if (bt.inner != NO_NODE) {
            switch (cg.pool.getType(bt.inner)) {
                .Array => |elem| {
                    out.appendSlice("[]const ")?;
                    mapTypeToZig(cg, elem, out)?;
                    return;
                },
                .CStr => {
                    out.appendSlice("[*:0]const u8")?;
                    return;
                },
                .Optional => |opt_inner| {
                    out.appendSlice("*const ?")?;
                    mapTypeToZig(cg, opt_inner, out)?;
                    return;
                },
                else => {},
            }
        }
        let inner_buf = mapTypeToOwned(cg, bt.inner)?;
        const inner_zig = inner_buf.asSlice();
        if (isExplicitPtrType(cg, bt.inner)) {
            out.appendSlice("*const ")?;
            out.appendSlice(inner_zig)?;
            return;
        }
        if (bt.inner != NO_NODE) {
            switch (cg.pool.getType(bt.inner)) {
                .Aligned => {
                    out.appendByte('*')?;
                    out.appendSlice(inner_zig)?;
                    return;
                },
                else => {},
            }
        }
        if (std.mem.startsWith(u8, inner_zig, "*const ")) {
            out.appendSlice(inner_zig)?;
            return;
        }
        const clean = if (inner_zig.len > 0 && inner_zig[0] == '*') inner_zig[1..] else inner_zig;
        out.appendSlice("*const ")?;
        out.appendSlice(clean)?;
        return;
    }

    // Mutable borrow `*T`
    if (bt.inner != NO_NODE) {
        switch (cg.pool.getType(bt.inner)) {
            .Array => |elem| {
                out.appendSlice("[]")?;
                mapTypeToZig(cg, elem, out)?;
                return;
            },
            .String => {
                out.appendSlice("[]u8")?;
                return;
            },
            .Ref => |id| {
                if (std.mem.eql(u8, cg.astIdentText(id), "cstring")) {
                    out.appendSlice("[:0]u8")?;
                    return;
                }
            },
            .CStr => {
                out.appendSlice("[*:0]u8")?;
                return;
            },
            .Optional => |opt_inner| {
                out.appendSlice("*?")?;
                mapTypeToZig(cg, opt_inner, out)?;
                return;
            },
            else => {},
        }
    }
    let inner_buf = mapTypeToOwned(cg, bt.inner)?;
    const inner_zig = inner_buf.asSlice();
    let is_trait = false;
    if (bt.inner != NO_NODE) {
        switch (cg.pool.getType(bt.inner)) {
            .Ref => |id| { is_trait = cg.trait_defs.contains(cg.astIdentText(id)); },
            else => {},
        }
    }
    if ((!isExplicitPtrType(cg, bt.inner) && inner_zig.len > 0 && inner_zig[0] == '*')
        || is_trait
        || std.mem.eql(u8, inner_zig, "anytype"))
    {
        out.appendSlice(inner_zig)?;
    } else {
        out.appendByte('*')?;
        out.appendSlice(inner_zig)?;
    }
}

// ============================================================================
// Null-Narrowing Extractors, Drop Snippets, Validity, Methods & Display
// ============================================================================

