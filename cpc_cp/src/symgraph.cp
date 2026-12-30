// cpc_cp/src/symgraph.cp
// 1:1 lossless port of cpc/src/symgraph.rs (Part 1: Arena Index Model, Doc/Signature
// Formatting, Import Resolution, and Direct AstPool + Module Collector).
// Companion directory builder, `map`, `show`, and `affected` live in `symgraph_query.cp`.
// 100% Safe CP + Strict-RAII (single arena-backed `SymbolIndex`, 0 manual allocators).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, LineIndex, NO_NODE } from "./span.cp";
import { TokenKind } from "./token.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import {
    IdRange,
    Module, ModuleItemId, DeclId, ClassId, FuncId, StmtId, ExprId, TypeId, PatternId,
    BlockStmt, VarDecl, VarDeclKind, Function, MethodSig, Param, Field
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import {
    StringList,
    isFilePath, isDirPath, pathParent, joinPaths,
    canonicalizePath, normalizeLexicalPath, resolveCapHubTarget
} from "./resolver.cp";

// ============================================================================
// Core Arena-Backed Symbol Graph Data Structures
// ============================================================================

pub struct SymbolEntry {
    pub name: StrSlice = StrSlice{},
    pub short_name: StrSlice = StrSlice{},
    pub has_owner: bool = false,
    pub owner: StrSlice = StrSlice{},
    pub kind: StrSlice = StrSlice{},
    pub is_pub: bool = false,
    pub file: StrSlice = StrSlice{},
    pub file_path: StrSlice = StrSlice{},
    pub line: usize = 1,
    pub end_line: usize = 1,
    pub signature: StrSlice = StrSlice{},
    pub has_doc: bool = false,
    pub doc: StrSlice = StrSlice{},
    pub span: Span = Span.empty(),
}

pub struct CallSite {
    pub symbol: StrSlice = StrSlice{},
    pub has_qualifier: bool = false,
    pub qualifier: StrSlice = StrSlice{},
    pub has_caller: bool = false,
    pub caller: StrSlice = StrSlice{},
    pub file: StrSlice = StrSlice{},
    pub file_path: StrSlice = StrSlice{},
    pub line: usize = 1,
    pub col: usize = 1,
    pub is_call: bool = false,
    pub snippet: StrSlice = StrSlice{},
}

pub struct ImportEdge {
    pub raw_source: StrSlice = StrSlice{},
    pub has_resolved: bool = false,
    pub resolved_path: StrSlice = StrSlice{},
    pub has_cap_module: bool = false,
    pub cap_module: StrSlice = StrSlice{},
    pub is_reexport: bool = false,
    pub line: usize = 1,
}

pub struct FileIndex {
    pub path: StrSlice = StrSlice{},
    pub abs_path: StrSlice = StrSlice{},
    pub sym_start: u32 = 0,
    pub sym_len: u32 = 0,
    pub imp_start: u32 = 0,
    pub imp_len: u32 = 0,
    pub ref_start: u32 = 0,
    pub ref_len: u32 = 0,
}

pub struct SymbolIndex {
    pub alloc: std.mem.Allocator,
    pub root: OwnedBytes,
    pub files: ManagedVec<FileIndex>,
    pub symbols: ManagedVec<SymbolEntry>,
    pub imports: ManagedVec<ImportEdge>,
    pub references: ManagedVec<CallSite>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, root_path: []const u8): RaiiColError!SymbolIndex {
        return SymbolIndex{
            alloc: alloc,
            root: OwnedBytes.fromSlice(alloc, root_path)?,
            files: ManagedVec<FileIndex>.init(alloc),
            symbols: ManagedVec<SymbolEntry>.init(alloc),
            imports: ManagedVec<ImportEdge>.init(alloc),
            references: ManagedVec<CallSite>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.root.~init(); _.files.~init(); _.symbols.~init();
        _.imports.~init(); _.references.~init(); _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 { return sl.slice(_.pool.asSlice()); }
    pub fn fileCount(): usize { return _.files.len; }
    pub fn symbolCount(): usize { return _.symbols.len; }
    pub fn importCount(): usize { return _.imports.len; }
    pub fn refCount(): usize { return _.references.len; }

    /// Index an already-loaded source file directly via `Parser` + `AstPool`.
    pub fn indexFileSource(*_, abs_path: []const u8, source: []const u8): RaiiColError!u32 {
        const lex_out = tokenize(_.alloc, source)?;
        let ast_pool = AstPool.init(_.alloc);
        let diags = DiagnosticBag.init(_.alloc);
        let parser = Parser.init(
            _.alloc, source, lex_out.tokens.asSlice(),
            lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
        );
        const module = parseModuleWithRecovery(&parser)?;
        return _.indexParsedModule(abs_path, source, &ast_pool, module);
    }

    /// Index an already-parsed `(AstPool, Module)` directly without re-parsing.
    pub fn indexParsedModule(
        *_,
        abs_path: []const u8,
        source: []const u8,
        ast_pool: &AstPool,
        module: Module,
    ): RaiiColError!u32 {
        const disp = displayRelPath(abs_path, _.root.asSlice());
        const file_disp_sl = internSym(&_.pool, disp)?;
        const file_abs_sl = internSym(&_.pool, abs_path)?;
        const sym_start = _.symbols.len as u32;
        const imp_start = _.imports.len as u32;
        const ref_start = _.references.len as u32;

        let li = LineIndex.build(_.alloc, source)?;
        defer li.line_starts.~init();

        let collector = FileCollector{
            alloc: _.alloc,
            ast: ast_pool,
            source: source,
            root: _.root.asSlice(),
            file_disp: file_disp_sl,
            file_abs: file_abs_sl,
            file_abs_str: abs_path,
            line_idx: &li,
            index: _,
        };
        collector.collectModule(module)?;

        const fi_idx = _.files.len as u32;
        _.files.push(FileIndex{
            path: file_disp_sl,
            abs_path: file_abs_sl,
            sym_start: sym_start,
            sym_len: (_.symbols.len as u32) - sym_start,
            imp_start: imp_start,
            imp_len: (_.imports.len as u32) - imp_start,
            ref_start: ref_start,
            ref_len: (_.references.len as u32) - ref_start,
        })?;
        return fi_idx;
    }
}

// ============================================================================
// String, Path & Doc Comment Helpers
// ============================================================================

fn internSym(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn isAsciiSpace(b: u8): bool { return b == ' ' || b == '\t' || b == '\r' || b == '\n'; }

fn trimAsciiStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return s[i..];
}

fn trimAscii(s: []const u8): []const u8 {
    const t = trimAsciiStart(s);
    let end = t.len;
    while (end > 0 && isAsciiSpace(t[end - 1])) : (end -= 1) {}
    return t[0..end];
}

pub fn displayRelPath(path: []const u8, root: []const u8): []const u8 {
    if (root.len > 0 && std.mem.startsWith(u8, path, root)) {
        if (path.len == root.len) return path;
        if (root[root.len - 1] == '/') {
            const rel = path[root.len..];
            if (rel.len > 0) return rel;
        } else if (path[root.len] == '/') {
            const rel = path[root.len + 1 ..];
            if (rel.len > 0) return rel;
        }
    }
    return path;
}

/// Extract contiguous `///` or `/** ... */` doc comments immediately above `decl_line` (1-based).
pub fn extractDocComment(
    alloc: std.mem.Allocator,
    source: []const u8,
    line_idx: &LineIndex,
    decl_line: usize,
): RaiiColError!OwnedBytes? {
    if (decl_line <= 1 || line_idx.lineCount() == 0) return null;
    let cur = decl_line - 1;
    while (cur >= 1) {
        const t = trimAscii(line_idx.lineText(source, cur as u32));
        if (std.mem.startsWith(u8, t, "@")) {
            if (cur == 1) return null;
            cur -= 1;
            continue;
        }
        break;
    }

    const trimmed = trimAscii(line_idx.lineText(source, cur as u32));
    if (std.mem.startsWith(u8, trimmed, "///")) {
        let doc_lines = ManagedVec<usize>.init(alloc);
        let scan = cur;
        while (scan >= 1) {
            if (!std.mem.startsWith(u8, trimAscii(line_idx.lineText(source, scan as u32)), "///")) break;
            doc_lines.push(scan)?;
            if (scan == 1) break;
            scan -= 1;
        }
        let out = OwnedBytes.init(alloc);
        let k = doc_lines.len;
        while (k > 0) {
            k -= 1;
            let rest = trimAscii(line_idx.lineText(source, doc_lines.items[k] as u32))[3..];
            if (rest.len > 0 && rest[0] == ' ') rest = rest[1..];
            if (out.len > 0) out.appendByte('\n')?;
            out.appendSlice(rest)?;
        }
        const final_t = trimAscii(out.asSlice());
        return if (final_t.len == 0) null else OwnedBytes.fromSlice(alloc, final_t)?;
    }

    if (std.mem.endsWith(u8, trimmed, "*/")) {
        let raw_lines = ManagedVec<usize>.init(alloc);
        let scan = cur;
        let found_doc = false;
        while (scan >= 1) {
            const t = trimAscii(line_idx.lineText(source, scan as u32));
            raw_lines.push(scan)?;
            if (std.mem.startsWith(u8, t, "/**")) { found_doc = true; break; }
            if (std.mem.startsWith(u8, t, "/*") || scan == 1) break;
            scan -= 1;
        }
        if (found_doc) {
            let out = OwnedBytes.init(alloc);
            let k = raw_lines.len;
            let idx_out: usize = 0;
            while (k > 0) {
                k -= 1;
                let s = trimAscii(line_idx.lineText(source, raw_lines.items[k] as u32));
                if (idx_out == 0 && std.mem.startsWith(u8, s, "/**")) s = s[3..];
                if (k == 0 && std.mem.endsWith(u8, s, "*/")) s = s[0 .. s.len - 2];
                s = trimAscii(s);
                if (std.mem.startsWith(u8, s, "*")) {
                    s = s[1..];
                    if (s.len > 0 && s[0] == ' ') s = s[1..];
                }
                if (s.len > 0 || (out.len > 0 && k > 0)) {
                    if (out.len > 0) out.appendByte('\n')?;
                    out.appendSlice(s)?;
                }
                idx_out += 1;
            }
            const final_t = trimAscii(out.asSlice());
            return if (final_t.len == 0) null else OwnedBytes.fromSlice(alloc, final_t)?;
        }
    }
    return null;
}

// ============================================================================
// Type & Signature Formatting directly over AstPool
// ============================================================================

fn appendTypeList(ast: &AstPool, source: []const u8, range: IdRange, out: *OwnedBytes): RaiiColError!void {
    const ids = ast.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        formatType(ast, source, ids[i], out)?;
    }
}

pub fn formatType(ast: &AstPool, source: []const u8, ty_id: TypeId, out: *OwnedBytes): RaiiColError!void {
    if (ty_id == NO_NODE) { out.appendSlice("unknown")?; return; }
    const ty = ast.getType(ty_id);
    switch (ty) {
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
        .Any, .Auto => out.appendSlice("auto")?,
        .PID => out.appendSlice("PID")?,
        .Unknown => out.appendSlice("unknown")?,
        .CStr => out.appendSlice("cstr")?,
        .Array => |inner| { out.appendSlice("[]")?; formatType(ast, source, inner, out)?; },
        .FixedArray => |fa| {
            out.appendByte('[')?;
            switch (fa.size) {
                .Literal => |n| out.appendFmt("{d}", .{n})?,
                .Ident => |id| out.appendSlice(ast.identText(source, id))?,
                .Expr => |sref| out.appendSlice(ast.strSlice(source, sref))?,
            }
            out.appendByte(']')?;
            formatType(ast, source, fa.elem, out)?;
        },
        .Map => |p| { out.appendSlice("Map<")?; formatType(ast, source, p.key, out)?; out.appendSlice(", ")?; formatType(ast, source, p.val, out)?; out.appendByte('>')?; },
        .Dict => |p| { out.appendSlice("Dict<")?; formatType(ast, source, p.key, out)?; out.appendSlice(", ")?; formatType(ast, source, p.val, out)?; out.appendByte('>')?; },
        .Set => |inner| { out.appendSlice("Set<")?; formatType(ast, source, inner, out)?; out.appendByte('>')?; },
        .Tuple => |r| { out.appendByte('[')?; appendTypeList(ast, source, r, out)?; out.appendByte(']')?; },
        .Object => |r| {
            out.appendSlice("{ ")?;
            const ids = ast.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const f = ast.getField(ids[i]);
                out.appendSlice(ast.identText(source, f.ident))?;
                out.appendSlice(": ")?;
                formatType(ast, source, f.ty, out)?;
            }
            out.appendSlice(" }")?;
        },
        .Ref => |id| out.appendSlice(ast.identText(source, id))?,
        .Fn => |fn_ty| { out.appendByte('(')?; appendTypeList(ast, source, fn_ty.params, out)?; out.appendSlice(") => ")?; formatType(ast, source, fn_ty.ret, out)?; },
        .ErrorUnion => |inner| { out.appendByte('!')?; formatType(ast, source, inner, out)?; },
        .ResultType => |rt| {
            formatType(ast, source, rt.ok_ty, out)?;
            out.appendByte('!')?;
            switch (rt.err_ty) {
                .Named => |id| out.appendSlice(ast.identText(source, id))?,
                .Union => |ur| {
                    const uids = ast.getIdSlice(ur);
                    let i: usize = 0;
                    while (i < uids.len) : (i += 1) {
                        if (i > 0) out.appendSlice(" | ")?;
                        out.appendSlice(ast.identText(source, ast.getIdent(uids[i])))?;
                    }
                },
                .AnonSet => |ar| {
                    out.appendByte('{')?;
                    const aids = ast.getIdSlice(ar);
                    let i: usize = 0;
                    while (i < aids.len) : (i += 1) {
                        if (i > 0) out.appendSlice(", ")?;
                        out.appendSlice(ast.identText(source, ast.getIdent(aids[i])))?;
                    }
                    out.appendByte('}')?;
                },
                .BoxDyn => |id| { out.appendSlice("Box<dyn ")?; out.appendSlice(ast.identText(source, id))?; out.appendByte('>')?; },
                .DefaultError => out.appendSlice("Err")?,
                .AnyErr => out.appendSlice("AnyErr")?,
            }
        },
        .Optional => |inner| { formatType(ast, source, inner, out)?; out.appendByte('?')?; },
        .BorrowType => |bt| { out.appendByte(if (bt.is_mut) '*' else '&')?; formatType(ast, source, bt.inner, out)?; },
        .Shared => |inner| { out.appendSlice("Shared<")?; formatType(ast, source, inner, out)?; out.appendByte('>')?; },
        .BoxDyn => |id| { out.appendSlice("Box<dyn ")?; out.appendSlice(ast.identText(source, id))?; out.appendByte('>')?; },
        .BareDyn => |id| { out.appendSlice("dyn ")?; out.appendSlice(ast.identText(source, id))?; },
        .RawPtr => |rp| {
            let k: usize = 0;
            while (k < rp.depth) : (k += 1) out.appendByte('*')?;
            formatType(ast, source, rp.inner, out)?;
        },
        .ManyRawPtr => |inner| { out.appendSlice("[*]")?; formatType(ast, source, inner, out)?; },
        .CPtr => |inner| { out.appendSlice("[*c]")?; formatType(ast, source, inner, out)?; },
        .SentinelPtr => |sp| { out.appendSlice("[*:")?; out.appendSlice(ast.strSlice(source, sp.sentinel))?; out.appendByte(']')?; formatType(ast, source, sp.inner, out)?; },
        .SentinelSlice => |ss| { out.appendSlice("[:")?; out.appendSlice(ast.strSlice(source, ss.sentinel))?; out.appendByte(']')?; formatType(ast, source, ss.inner, out)?; },
        .CFn => |cfn| { out.appendSlice("@c fn(")?; appendTypeList(ast, source, cfn.params, out)?; out.appendSlice("): ")?; formatType(ast, source, cfn.ret, out)?; },
        .Aligned => |al| { out.appendSlice(ast.strSlice(source, al.qual))?; formatType(ast, source, al.inner, out)?; },
        .Conditional => |ct| { out.appendSlice("@if (...) ")?; formatType(ast, source, ct.then_ty, out)?; out.appendSlice(" else ")?; formatType(ast, source, ct.else_ty, out)?; },
    }
}

fn formatGenerics(ast: &AstPool, source: []const u8, range: IdRange, out: *OwnedBytes): RaiiColError!void {
    if (range.isEmpty()) return;
    const ids = ast.getIdSlice(range);
    out.appendByte('<')?;
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        switch (ast.getGenericParam(ids[i])) {
            .Type => |gtp| {
                out.appendSlice(ast.identText(source, gtp.ident))?;
                if (!gtp.bounds.isEmpty()) {
                    out.appendSlice(": ")?;
                    const bids = ast.getIdSlice(gtp.bounds);
                    let b: usize = 0;
                    while (b < bids.len) : (b += 1) {
                        if (b > 0) out.appendSlice(" + ")?;
                        out.appendSlice(ast.identText(source, ast.getIdent(bids[b])))?;
                    }
                }
            },
            .Const => |gcp| {
                out.appendSlice("const ")?;
                out.appendSlice(ast.identText(source, gcp.ident))?;
                out.appendSlice(": ")?;
                formatType(ast, source, gcp.ty, out)?;
            },
        }
    }
    out.appendByte('>')?;
}

fn formatParam(ast: &AstPool, source: []const u8, p: Param, out: *OwnedBytes): RaiiColError!void {
    const pname = ast.identText(source, p.ident);
    if (std.mem.eql(u8, pname, "_")) { out.appendSlice(if (p.is_mut) "*_" else "_")?; return; }
    if (p.is_comptime) out.appendSlice("comptime ")?;
    if (p.is_mut) { out.appendByte('*')?; }
    else if (p.is_move) { out.appendSlice("move ")?; }
    out.appendSlice(pname)?;
    out.appendSlice(": ")?;
    formatType(ast, source, p.ty, out)?;
}

fn isVoidType(ast: &AstPool, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return true;
    return switch (ast.getType(ty_id)) { .Void => true, else => false };
}

fn formatCallableSig(
    ast: &AstPool,
    source: []const u8,
    is_pub: bool,
    is_static: bool,
    is_unsafe: bool,
    is_async: bool,
    owner: ([]const u8)?,
    name: []const u8,
    generics: IdRange,
    params: IdRange,
    ret_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (is_pub) out.appendSlice("pub ")?;
    if (is_static) out.appendSlice("static ")?;
    if (is_unsafe) out.appendSlice("unsafe ")?;
    if (is_async) out.appendSlice("async ")?;
    out.appendSlice("fn ")?;
    if (o := owner) { out.appendSlice(o)?; out.appendByte('.')?; }
    out.appendSlice(name)?;
    formatGenerics(ast, source, generics, out)?;
    out.appendByte('(')?;
    const pids = ast.getIdSlice(params);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        formatParam(ast, source, ast.getParam(pids[i]), out)?;
    }
    out.appendByte(')')?;
    if (ret_ty != NO_NODE && !isVoidType(ast, ret_ty)) {
        out.appendSlice(": ")?;
        formatType(ast, source, ret_ty, out)?;
    }
}

fn lineHasPubPrefix(source: []const u8, line_idx: &LineIndex, line_1based: usize): bool {
    const t = trimAsciiStart(line_idx.lineText(source, line_1based as u32));
    return std.mem.startsWith(u8, t, "pub ") || std.mem.startsWith(u8, t, "export ")
        || std.mem.startsWith(u8, t, "pub\t") || std.mem.startsWith(u8, t, "export\t");
}

fn detectClassKind(source: []const u8, line_idx: &LineIndex, line_1based: usize, is_union: bool): []const u8 {
    if (is_union) return "union";
    const line = line_idx.lineText(source, line_1based as u32);
    let i: usize = 0;
    while (i < line.len) {
        while (i < line.len && isAsciiSpace(line[i])) : (i += 1) {}
        const start = i;
        while (i < line.len && !isAsciiSpace(line[i])) : (i += 1) {}
        const tok = line[start..i];
        if (std.mem.eql(u8, tok, "class")) return "class";
        if (std.mem.eql(u8, tok, "struct")) return "struct";
    }
    return "struct";
}

// ============================================================================
// Import Path & Cap Module Resolution
// ============================================================================

pub fn extractCapModuleName(raw_source: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, raw_source, "cap:")) {
        const rest = raw_source[4..];
        const end = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const top = trimAscii(rest[0..end]);
        return if (top.len > 0) top else null;
    }
    return if (std.mem.eql(u8, raw_source, "cap")) "core" else null;
}

/// If `path` lives under `lib/<mod>.cp` or `lib/<mod>/...`, returns `<mod>`.
pub fn inferLibModuleFromPath(path: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') : (i += 1) {}
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/') : (i += 1) {}
        if (std.mem.eql(u8, path[start..i], "lib")) {
            let j = i;
            while (j < path.len && path[j] == '/') : (j += 1) {}
            if (j < path.len) {
                const n_start = j;
                while (j < path.len && path[j] != '/') : (j += 1) {}
                const next = path[n_start..j];
                if (next.len > 0 && next[0] == '_') {
                    if (std.mem.eql(u8, next, "_cap")) return "core";
                    continue;
                }
                return if (std.mem.endsWith(u8, next, ".cp")) next[0 .. next.len - 3] else next;
            }
        }
    }
    return null;
}

fn findLibDirs(alloc: std.mem.Allocator, root: []const u8, from_file: []const u8): RaiiColError!StringList {
    let cands = StringList.init(alloc);
    const starts: [2]([]const u8) = [root, pathParent(from_file)];
    let s: usize = 0;
    while (s < starts.len) : (s += 1) {
        let cur = starts[s];
        while (cur.len > 0) {
            const l = joinPaths(alloc, cur, "lib")?;
            if (isDirPath(l.asSlice())) * = cands.pushUnique(l.asSlice())?;
            const par = pathParent(cur);
            if (par.len == 0 || std.mem.eql(u8, par, cur)) break;
            cur = par;
        }
    }
    if (isDirPath("/data/dev/cp/lib")) * = cands.pushUnique("/data/dev/cp/lib")?;
    return cands;
}

fn resolveFileCandidate(alloc: std.mem.Allocator, base: []const u8, rel: []const u8): RaiiColError!OwnedBytes? {
    const direct = joinPaths(alloc, base, rel)?;
    if (isFilePath(direct.asSlice())) return canonicalizePath(alloc, direct.asSlice())?;
    if (!std.mem.endsWith(u8, rel, ".cp")) {
        let with_ext = OwnedBytes.init(alloc);
        with_ext.appendSlice(direct.asSlice())?;
        with_ext.appendSlice(".cp")?;
        if (isFilePath(with_ext.asSlice())) return canonicalizePath(alloc, with_ext.asSlice())?;
    }
    const idx = joinPaths(alloc, direct.asSlice(), "index.cp")?;
    if (isFilePath(idx.asSlice())) return canonicalizePath(alloc, idx.asSlice())?;
    const mod_cp = joinPaths(alloc, direct.asSlice(), "mod.cp")?;
    if (isFilePath(mod_cp.asSlice())) return canonicalizePath(alloc, mod_cp.asSlice())?;
    return null;
}

pub fn resolveImportPath(
    alloc: std.mem.Allocator,
    from_file: []const u8,
    raw_source: []const u8,
    root: []const u8,
): RaiiColError!OwnedBytes? {
    if (std.mem.startsWith(u8, raw_source, "./") || std.mem.startsWith(u8, raw_source, "../")) {
        const par = pathParent(from_file);
        return resolveFileCandidate(alloc, if (par.len > 0) par else root, raw_source);
    }
    if (std.mem.startsWith(u8, raw_source, "cap:")) {
        const rest = raw_source[4..];
        const lib_dirs = findLibDirs(alloc, root, from_file)?;
        let i: usize = 0;
        while (i < lib_dirs.count()) : (i += 1) {
            if (found := resolveFileCandidate(alloc, lib_dirs.get(i), rest)?) return found;
            const mapped_opt = resolveCapHubTarget(alloc, rest)?;
            if (mapped := mapped_opt) {
                const cand = joinPaths(alloc, lib_dirs.get(i), mapped.asSlice())?;
                if (isFilePath(cand.asSlice())) return canonicalizePath(alloc, cand.asSlice())?;
            }
        }
        return null;
    }
    if (std.mem.eql(u8, raw_source, "cap")) {
        const lib_dirs = findLibDirs(alloc, root, from_file)?;
        let i: usize = 0;
        while (i < lib_dirs.count()) : (i += 1) {
            const core = joinPaths(alloc, lib_dirs.get(i), "_cap/core.cp")?;
            if (isFilePath(core.asSlice())) return canonicalizePath(alloc, core.asSlice())?;
        }
        return null;
    }
    if (std.mem.endsWith(u8, raw_source, ".cp")) {
        const par = pathParent(from_file);
        if (par.len > 0) {
            if (found := resolveFileCandidate(alloc, par, raw_source)?) return found;
        }
        return resolveFileCandidate(alloc, root, raw_source);
    }
    return null;
}

// ============================================================================
// AST Traversal Collector (`FileCollector`)
// ============================================================================

struct FileCollector {
    alloc: std.mem.Allocator,
    ast: &AstPool,
    source: []const u8,
    root: []const u8,
    file_disp: StrSlice,
    file_abs: StrSlice,
    file_abs_str: []const u8,
    line_idx: &LineIndex,
    index: *SymbolIndex,

    fn lineOf(offset: u32): usize { return _.line_idx.lineCol(offset).line as usize; }

    fn recordImport(*_, raw_source: []const u8, span: Span, is_reexport: bool): RaiiColError!void {
        const raw_sl = internSym(&_.index.pool, raw_source)?;
        let has_res = false;
        let res_sl = StrSlice{};
        const res_opt = resolveImportPath(_.alloc, _.file_abs_str, raw_source, _.root)?;
        if (resolved := res_opt) {
            has_res = true;
            res_sl = internSym(&_.index.pool, resolved.asSlice())?;
        }
        let has_cap = false;
        let cap_sl = StrSlice{};
        if (cm := extractCapModuleName(raw_source)) {
            has_cap = true;
            cap_sl = internSym(&_.index.pool, cm)?;
        }
        _.index.imports.push(ImportEdge{
            raw_source: raw_sl, has_resolved: has_res, resolved_path: res_sl,
            has_cap_module: has_cap, cap_module: cap_sl, is_reexport: is_reexport,
            line: _.lineOf(span.start),
        })?;
    }

    fn recordRef(*_, symbol: []const u8, qualifier: ([]const u8)?, caller: ([]const u8)?, span: Span, is_call: bool): RaiiColError!void {
        if (symbol.len == 0 || std.mem.eql(u8, symbol, "_")) return;
        const lc = _.line_idx.lineCol(span.start);
        const sym_sl = internSym(&_.index.pool, symbol)?;
        let has_q = false;
        let q_sl = StrSlice{};
        if (q := qualifier) { if (q.len > 0) { has_q = true; q_sl = internSym(&_.index.pool, q)?; } }
        let has_c = false;
        let c_sl = StrSlice{};
        if (c := caller) { if (c.len > 0) { has_c = true; c_sl = internSym(&_.index.pool, c)?; } }
        const snip_sl = internSym(&_.index.pool, trimAscii(_.line_idx.lineText(_.source, lc.line)))?;
        _.index.references.push(CallSite{
            symbol: sym_sl, has_qualifier: has_q, qualifier: q_sl,
            has_caller: has_c, caller: c_sl, file: _.file_disp, file_path: _.file_abs,
            line: lc.line as usize, col: lc.col as usize, is_call: is_call, snippet: snip_sl,
        })?;
    }

    fn pushSymbol(
        *_, name: []const u8, short_name: []const u8, owner: ([]const u8)?,
        kind: []const u8, is_pub: bool, start_line: usize, end_line: usize,
        signature: []const u8, doc: ([]const u8)?, span: Span,
    ): RaiiColError!void {
        let has_owner = false;
        let owner_sl = StrSlice{};
        if (o := owner) { has_owner = true; owner_sl = internSym(&_.index.pool, o)?; }
        let has_doc = false;
        let doc_sl = StrSlice{};
        if (d := doc) { if (d.len > 0) { has_doc = true; doc_sl = internSym(&_.index.pool, d)?; } }
        _.index.symbols.push(SymbolEntry{
            name: internSym(&_.index.pool, name)?,
            short_name: internSym(&_.index.pool, short_name)?,
            has_owner: has_owner, owner: owner_sl,
            kind: internSym(&_.index.pool, kind)?,
            is_pub: is_pub, file: _.file_disp, file_path: _.file_abs,
            line: start_line, end_line: end_line,
            signature: internSym(&_.index.pool, signature)?,
            has_doc: has_doc, doc: doc_sl, span: span,
        })?;
    }

    fn pushSimpleDecl(*_, name: []const u8, kind: []const u8, span: Span, end_off: u32, force_pub: bool, sig: []const u8): RaiiColError!void {
        const start_line = _.lineOf(span.start);
        const end_line = _.lineOf(if (end_off >= span.start) end_off else span.start);
        const is_pub = force_pub || lineHasPubPrefix(_.source, _.line_idx, start_line);
        const doc_opt = extractDocComment(_.alloc, _.source, _.line_idx, start_line)?;
        const doc_sl: ([]const u8)? = if (d := doc_opt) d.asSlice() else null;
        _.pushSymbol(name, name, null, kind, is_pub, start_line, end_line, sig, doc_sl, span)?;
    }

    fn collectModule(*_, module: Module): RaiiColError!void {
        const ids = _.ast.getIdSlice(module.body);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) _.collectModuleItem(ids[i])?;
    }

    fn collectModuleItem(*_, item_id: ModuleItemId): RaiiColError!void {
        switch (_.ast.getItem(item_id)) {
            .Import => |imp_id| {
                const imp = _.ast.getImport(imp_id);
                _.recordImport(_.ast.strSlice(_.source, imp.source), imp.span, false)?;
            },
            .Export => |exp_id| {
                const exp = _.ast.getExport(exp_id);
                if (src_ref := exp.source) {
                    _.recordImport(_.ast.strSlice(_.source, src_ref), exp.span, true)?;
                } else {
                    const specs = _.ast.getIdSlice(exp.specifiers);
                    let i: usize = 0;
                    while (i < specs.len) : (i += 1) {
                        const sp = _.ast.getExportSpec(specs[i]);
                        _.recordRef(_.ast.identText(_.source, sp.local), null, null, sp.local.span, false)?;
                    }
                }
            },
            .Decl => |decl_id| _.collectDecl(decl_id)?,
            .Stmt => |stmt_id| {
                switch (_.ast.getStmt(stmt_id)) {
                    .Var => |vid| _.collectTopVar(_.ast.getVarDecl(vid))?,
                    else => {},
                }
                _.visitStmt(stmt_id, null)?;
            },
        }
    }

    fn collectPatternNames(*_, pat_id: PatternId, out_names: *StringList): RaiiColError!void {
        if (pat_id == NO_NODE) return;
        switch (_.ast.getPattern(pat_id)) {
            .Ident => |id| out_names.push(_.ast.identText(_.source, id))?,
            .Array, .Tuple, .Or => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) _.collectPatternNames(ids[i], out_names)?;
            },
            .Object => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    const prop = _.ast.getObjectPatProp(ids[i]);
                    if (prop.val != NO_NODE) { _.collectPatternNames(prop.val, out_names)?; }
                    else {
                        const k = _.ast.identText(_.source, prop.key);
                        if (!std.mem.eql(u8, k, "*")) out_names.push(k)?;
                    }
                }
            },
            .Binding => |b| { out_names.push(_.ast.identText(_.source, b.ident))?; _.collectPatternNames(b.subpat, out_names)?; },
            .Rest, .Err => |inner| _.collectPatternNames(inner, out_names)?,
            else => {},
        }
    }

    fn collectTopVar(*_, v: VarDecl): RaiiColError!void {
        if (v.init_expr != NO_NODE) {
            switch (_.ast.getExpr(v.init_expr)) {
                .Builtin => |b| {
                    if (std.mem.eql(u8, _.ast.strSlice(_.source, b.name), "@import") && b.args.len == 1) {
                        switch (_.ast.getExpr(_.ast.getIdSlice(b.args)[0])) {
                            .Lit => |lit| switch (lit) { .Str => |sr| _.recordImport(_.ast.strSlice(_.source, sr), b.span, false)?, else => {} },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        const kind: []const u8 = if (v.kind == VarDeclKind.Const) "const" else "let";
        const is_pub = v.is_pub || v.is_export || v.is_pub_export;
        const start_line = _.lineOf(v.span.start);
        const end_line = _.lineOf(if (v.span.end >= v.span.start) v.span.end else v.span.start);
        const doc_opt = extractDocComment(_.alloc, _.source, _.line_idx, start_line)?;
        const doc_sl: ([]const u8)? = if (d := doc_opt) d.asSlice() else null;

        let names = StringList.init(_.alloc);
        _.collectPatternNames(v.pat, &names)?;
        let sig = OwnedBytes.init(_.alloc);
        let i: usize = 0;
        while (i < names.count()) : (i += 1) {
            const nm = names.get(i);
            sig.clear();
            if (is_pub) sig.appendSlice("pub ")?;
            sig.appendSlice(kind)?;
            sig.appendByte(' ')?;
            sig.appendSlice(nm)?;
            if (v.ty != NO_NODE) { sig.appendSlice(": ")?; formatType(_.ast, _.source, v.ty, &sig)?; }
            _.pushSymbol(nm, nm, null, kind, is_pub, start_line, end_line, sig.asSlice(), doc_sl, v.span)?;
        }
    }

    fn collectDecl(*_, decl_id: DeclId): RaiiColError!void {
        switch (_.ast.getDecl(decl_id)) {
            .Func => |fid| {
                const f = _.ast.getFunc(fid);
                const fname = _.ast.identText(_.source, f.ident);
                const start_line = _.lineOf(f.span.start);
                const end_line = _.lineOf(if (f.body.span.end > f.span.end) f.body.span.end else f.span.end);
                const doc_opt = extractDocComment(_.alloc, _.source, _.line_idx, start_line)?;
                const doc_sl: ([]const u8)? = if (d := doc_opt) d.asSlice() else null;
                let sig = OwnedBytes.init(_.alloc);
                formatCallableSig(_.ast, _.source, f.is_pub, f.is_static, f.is_unsafe, f.is_async, null, fname, f.generic_params, f.params, f.return_type, &sig)?;
                _.pushSymbol(fname, fname, null, "fn", f.is_pub, start_line, end_line, sig.asSlice(), doc_sl, f.span)?;
                _.visitFunction(f, fname)?;
            },
            .Class => |cid| _.collectClass(cid, null)?,
            .Enum => |eid| {
                const e = _.ast.getEnum(eid);
                const ename = _.ast.identText(_.source, e.ident);
                const is_pub = lineHasPubPrefix(_.source, _.line_idx, _.lineOf(e.span.start));
                let sig = OwnedBytes.init(_.alloc);
                if (is_pub) sig.appendSlice("pub ")?;
                sig.appendSlice("enum ")?;
                sig.appendSlice(ename)?;
                if (e.tag_type != NO_NODE) { sig.appendByte('(')?; formatType(_.ast, _.source, e.tag_type, &sig)?; sig.appendByte(')')?; }
                _.pushSimpleDecl(ename, "enum", e.span, e.span.end, is_pub, sig.asSlice())?;

                const vids = _.ast.getIdSlice(e.variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = _.ast.getEnumVariant(vids[vi]);
                    if (fr := v.fields) {
                        const fids = _.ast.getIdSlice(fr);
                        let fi: usize = 0;
                        while (fi < fids.len) : (fi += 1) {
                            const fld: Field = _.ast.fields.items[fids[fi] as usize];
                            _.visitType(fld.ty, ename)?;
                            if (fld.default_expr != NO_NODE) _.visitExpr(fld.default_expr, ename)?;
                        }
                    }
                    if (v.value != NO_NODE) _.visitExpr(v.value, ename)?;
                    if (v.tuple_type != NO_NODE) _.visitType(v.tuple_type, ename)?;
                }
                const mids = _.ast.getIdSlice(e.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) _.collectMethod(ename, mids[mi])?;
                const tids = _.ast.getIdSlice(e.test_blocks);
                let ti: usize = 0;
                while (ti < tids.len) : (ti += 1) _.visitBlock(_.ast.getContainerTest(tids[ti]).body, ename)?;
            },
            .Trait => |tid| {
                const t = _.ast.getTrait(tid);
                const tname = _.ast.identText(_.source, t.ident);
                const is_pub = lineHasPubPrefix(_.source, _.line_idx, _.lineOf(t.span.start));
                let sig = OwnedBytes.init(_.alloc);
                if (is_pub) sig.appendSlice("pub ")?;
                sig.appendSlice("trait ")?;
                sig.appendSlice(tname)?;
                formatGenerics(_.ast, _.source, t.generic_params, &sig)?;
                _.pushSimpleDecl(tname, "trait", t.span, t.span.end, is_pub, sig.asSlice())?;

                const mids = _.ast.getIdSlice(t.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) {
                    const m = _.ast.getMethodSig(mids[mi]);
                    const mname = _.ast.identText(_.source, m.ident);
                    const m_line = _.lineOf(m.span.start);
                    const m_end = _.lineOf(if (m.span.end >= m.span.start) m.span.end else m.span.start);
                    const m_doc = extractDocComment(_.alloc, _.source, _.line_idx, m_line)?;
                    const m_doc_sl: ([]const u8)? = if (d := m_doc) d.asSlice() else null;
                    let qname = OwnedBytes.init(_.alloc);
                    qname.appendFmt("{s}.{s}", .{ tname, mname })?;
                    let msig = OwnedBytes.init(_.alloc);
                    formatCallableSig(_.ast, _.source, false, m.is_static, m.is_unsafe, false, tname, mname, m.generic_params, m.params, m.return_type, &msig)?;
                    _.pushSymbol(qname.asSlice(), mname, tname, "method", is_pub, m_line, m_end, msig.asSlice(), m_doc_sl, m.span)?;
                    const pids = _.ast.getIdSlice(m.params);
                    let pi: usize = 0;
                    while (pi < pids.len) : (pi += 1) _.visitType(_.ast.getParam(pids[pi]).ty, qname.asSlice())?;
                    if (m.return_type != NO_NODE) _.visitType(m.return_type, qname.asSlice())?;
                    if (db := m.default_body) _.visitBlock(db, qname.asSlice())?;
                }
            },
            .Interface => |iid| {
                const iface = _.ast.getInterface(iid);
                const iname = _.ast.identText(_.source, iface.ident);
                const is_pub = lineHasPubPrefix(_.source, _.line_idx, _.lineOf(iface.span.start));
                let sig = OwnedBytes.init(_.alloc);
                sig.appendFmt("{s}interface {s}", .{ if (is_pub) "pub " else "", iname })?;
                _.pushSimpleDecl(iname, "interface", iface.span, iface.span.end, is_pub, sig.asSlice())?;
            },
            .Impl => |imp_id| {
                const imp = _.ast.getImpl(imp_id);
                const tgt_name = _.ast.identText(_.source, imp.target_name);
                _.recordRef(_.ast.identText(_.source, imp.trait_name), null, null, imp.trait_name.span, false)?;
                _.recordRef(tgt_name, null, null, imp.target_name.span, false)?;
                const mids = _.ast.getIdSlice(imp.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) _.collectMethod(tgt_name, mids[mi])?;
            },
            .ErrorSet => |es_id| {
                const es = _.ast.getErrorSet(es_id);
                const ename = _.ast.identText(_.source, es.ident);
                const is_pub = lineHasPubPrefix(_.source, _.line_idx, _.lineOf(es.span.start));
                let sig = OwnedBytes.init(_.alloc);
                sig.appendFmt("{s}error {s}", .{ if (is_pub) "pub " else "", ename })?;
                _.pushSimpleDecl(ename, "error", es.span, es.span.end, is_pub, sig.asSlice())?;
            },
            .TypeAlias => |ta_id| {
                const ta = _.ast.getTypeAlias(ta_id);
                const tname = _.ast.identText(_.source, ta.ident);
                const is_pub = ta.is_pub || lineHasPubPrefix(_.source, _.line_idx, _.lineOf(ta.span.start));
                let sig = OwnedBytes.init(_.alloc);
                sig.appendFmt("{s}type {s} = ", .{ if (is_pub) "pub " else "", tname })?;
                formatType(_.ast, _.source, ta.target_ty, &sig)?;
                _.pushSimpleDecl(tname, "type", ta.span, ta.span.end, is_pub, sig.asSlice())?;
                _.visitType(ta.target_ty, tname)?;
            },
            .Macro => |mac_id| {
                const mac = _.ast.getMacroDef(mac_id);
                const mname = _.ast.identText(_.source, mac.ident);
                const is_pub = lineHasPubPrefix(_.source, _.line_idx, _.lineOf(mac.span.start));
                let sig = OwnedBytes.init(_.alloc);
                sig.appendFmt("{s}macro {s}", .{ if (is_pub) "pub " else "", mname })?;
                const max_end = if (mac.body.span.end > mac.span.end) mac.body.span.end else mac.span.end;
                _.pushSimpleDecl(mname, "macro", mac.span, max_end, is_pub, sig.asSlice())?;
                _.visitBlock(mac.body, mname)?;
            },
            .Dec => |dec_id| {
                const dd = _.ast.getDecDef(dec_id);
                _.visitBlock(dd.body, _.ast.identText(_.source, dd.ident))?;
            },
            .Fuzz => |fz_id| {
                const fz = _.ast.getFuzz(fz_id);
                const fname = _.ast.strSlice(_.source, fz.name);
                let sig = OwnedBytes.init(_.alloc);
                sig.appendFmt("fuzz {s}({s})", .{ fname, _.ast.strSlice(_.source, fz.param_name) })?;
                const max_end = if (fz.body.span.end > fz.span.end) fz.body.span.end else fz.span.end;
                _.pushSimpleDecl(fname, "fuzz", fz.span, max_end, false, sig.asSlice())?;
                _.visitBlock(fz.body, fname)?;
            },
            .CfgIf => |cfg_id| {
                const cfg = _.ast.getCfgIf(cfg_id);
                _.visitExpr(cfg.cond, null)?;
                const then_ids = _.ast.getIdSlice(cfg.then_items);
                let i: usize = 0;
                while (i < then_ids.len) : (i += 1) _.collectModuleItem(then_ids[i])?;
                const else_ids = _.ast.getIdSlice(cfg.else_items);
                let j: usize = 0;
                while (j < else_ids.len) : (j += 1) _.collectModuleItem(else_ids[j])?;
            },
            .Meta, .CInclude => {},
        }
    }

    fn collectClass(*_, cid: ClassId, outer_prefix: ([]const u8)?): RaiiColError!void {
        const c = _.ast.getClass(cid);
        const short_name = _.ast.identText(_.source, c.ident);
        const start_line = _.lineOf(c.span.start);
        const end_line = _.lineOf(if (c.span.end >= c.span.start) c.span.end else c.span.start);
        const is_pub = c.is_pub || lineHasPubPrefix(_.source, _.line_idx, start_line);
        const kind = detectClassKind(_.source, _.line_idx, start_line, c.is_union);
        const doc_opt = extractDocComment(_.alloc, _.source, _.line_idx, start_line)?;
        const doc_sl: ([]const u8)? = if (d := doc_opt) d.asSlice() else null;

        let full_name = OwnedBytes.init(_.alloc);
        if (op := outer_prefix) { full_name.appendSlice(op)?; full_name.appendByte('.')?; }
        full_name.appendSlice(short_name)?;
        const fname = full_name.asSlice();

        let sig = OwnedBytes.init(_.alloc);
        if (is_pub) sig.appendSlice("pub ")?;
        sig.appendFmt("{s} {s}", .{ kind, fname })?;
        formatGenerics(_.ast, _.source, c.generic_params, &sig)?;
        if (ext := c.extends) {
            const ename = _.ast.identText(_.source, ext);
            sig.appendFmt(" extends {s}", .{ename})?;
            _.recordRef(ename, null, fname, ext.span, false)?;
        }
        if (!c.implements.isEmpty()) {
            sig.appendSlice(" implements ")?;
            const iids = _.ast.getIdSlice(c.implements);
            let k: usize = 0;
            while (k < iids.len) : (k += 1) {
                if (k > 0) sig.appendSlice(", ")?;
                const imp_id = _.ast.getIdent(iids[k]);
                const iname = _.ast.identText(_.source, imp_id);
                sig.appendSlice(iname)?;
                _.recordRef(iname, null, fname, imp_id.span, false)?;
            }
        }
        _.pushSymbol(fname, short_name, outer_prefix, kind, is_pub, start_line, end_line, sig.asSlice(), doc_sl, c.span)?;

        const fids = _.ast.getIdSlice(c.fields);
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const fld: Field = _.ast.fields.items[fids[fi] as usize];
            _.visitType(fld.ty, fname)?;
            if (fld.default_expr != NO_NODE) _.visitExpr(fld.default_expr, fname)?;
        }
        const mids = _.ast.getIdSlice(c.methods);
        let mi: usize = 0;
        while (mi < mids.len) : (mi += 1) _.collectMethod(fname, mids[mi])?;
        const nids = _.ast.getIdSlice(c.nested_classes);
        let ni: usize = 0;
        while (ni < nids.len) : (ni += 1) _.collectClass(nids[ni], fname)?;
        const tids = _.ast.getIdSlice(c.test_blocks);
        let ti: usize = 0;
        while (ti < tids.len) : (ti += 1) _.visitBlock(_.ast.getContainerTest(tids[ti]).body, fname)?;
    }

    fn collectMethod(*_, owner: []const u8, fid: FuncId): RaiiColError!void {
        const m = _.ast.getFunc(fid);
        const mname = _.ast.identText(_.source, m.ident);
        const start_line = _.lineOf(m.span.start);
        const end_line = _.lineOf(if (m.body.span.end > m.span.end) m.body.span.end else m.span.end);
        const doc_opt = extractDocComment(_.alloc, _.source, _.line_idx, start_line)?;
        const doc_sl: ([]const u8)? = if (d := doc_opt) d.asSlice() else null;
        let qname = OwnedBytes.init(_.alloc);
        qname.appendFmt("{s}.{s}", .{ owner, mname })?;
        let sig = OwnedBytes.init(_.alloc);
        formatCallableSig(_.ast, _.source, m.is_pub, m.is_static, m.is_unsafe, m.is_async, owner, mname, m.generic_params, m.params, m.return_type, &sig)?;
        _.pushSymbol(qname.asSlice(), mname, owner, "method", m.is_pub, start_line, end_line, sig.asSlice(), doc_sl, m.span)?;
        _.visitFunction(m, qname.asSlice())?;
    }

    fn visitFunction(*_, f: Function, caller_name: []const u8): RaiiColError!void {
        const pids = _.ast.getIdSlice(f.params);
        let i: usize = 0;
        while (i < pids.len) : (i += 1) {
            const p = _.ast.getParam(pids[i]);
            _.visitType(p.ty, caller_name)?;
            if (p.default_expr != NO_NODE) _.visitExpr(p.default_expr, caller_name)?;
        }
        if (f.return_type != NO_NODE) _.visitType(f.return_type, caller_name)?;
        _.visitBlock(f.body, caller_name)?;
    }

    fn visitBlock(*_, block: BlockStmt, caller: ([]const u8)?): RaiiColError!void {
        const sids = _.ast.getIdSlice(block.body);
        let i: usize = 0;
        while (i < sids.len) : (i += 1) _.visitStmt(sids[i], caller)?;
    }

    fn visitStmt(*_, stmt_id: StmtId, caller: ([]const u8)?): RaiiColError!void {
        if (stmt_id == NO_NODE) return;
        switch (_.ast.getStmt(stmt_id)) {
            .Expr => |eid| _.visitExpr(eid, caller)?,
            .Var => |vid| {
                const v = _.ast.getVarDecl(vid);
                if (v.ty != NO_NODE) _.visitType(v.ty, caller)?;
                if (v.init_expr != NO_NODE) _.visitExpr(v.init_expr, caller)?;
            },
            .Return => |r| { if (r.arg != NO_NODE) _.visitExpr(r.arg, caller)?; },
            .Break, .Continue => {},
            .If => |iid| {
                const ifs = _.ast.getIfStmt(iid);
                _.visitExpr(ifs.cond, caller)?;
                _.visitStmt(ifs.cons, caller)?;
                if (ifs.alt != NO_NODE) _.visitStmt(ifs.alt, caller)?;
            },
            .While => |wid| {
                const ws = _.ast.getWhileStmt(wid);
                _.visitExpr(ws.cond, caller)?;
                if (ws.continue_expr != NO_NODE) _.visitExpr(ws.continue_expr, caller)?;
                _.visitStmt(ws.body, caller)?;
            },
            .For => |fid| {
                const fs = _.ast.getForStmt(fid);
                _.visitExpr(fs.expr, caller)?;
                _.visitStmt(fs.body, caller)?;
            },
            .Match => |mid| _.visitMatch(mid, caller)?,
            .Spawn => |sid| {
                const sp = _.ast.getSpawnExpr(sid);
                _.visitCallee(sp.callee, caller)?;
                _.visitExprRange(sp.args, caller)?;
            },
            .Defer, .ErrDefer => |inner| _.visitStmt(inner, caller)?,
            .ComptimeBlock, .Block, .UnsafeBlock, .ArenaBlock => |b| _.visitBlock(b, caller)?,
            .TryCatch => |tcid| {
                const tc = _.ast.getTryCatch(tcid);
                _.visitBlock(tc.try_block, caller)?;
                if (tc.catch_body != NO_NODE) _.visitStmt(tc.catch_body, caller)?;
            },
            .Func => |fid| {
                const f = _.ast.getFunc(fid);
                let inner = OwnedBytes.init(_.alloc);
                if (c := caller) inner.appendFmt("{s}::", .{c})?;
                inner.appendSlice(_.ast.identText(_.source, f.ident))?;
                _.visitFunction(f, inner.asSlice())?;
            },
            .Fuzz => |fz_id| {
                const fz = _.ast.getFuzz(fz_id);
                if (fz.param_type != NO_NODE) _.visitType(fz.param_type, caller)?;
                _.visitBlock(fz.body, _.ast.strSlice(_.source, fz.name))?;
            },
        }
    }

    fn visitMatch(*_, mid: u32, caller: ([]const u8)?): RaiiColError!void {
        const m = _.ast.getMatchExpr(mid);
        _.visitExpr(m.disc, caller)?;
        const aids = _.ast.getIdSlice(m.arms);
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            const arm = _.ast.getMatchArm(aids[i]);
            _.visitPattern(arm.pat, caller)?;
            if (arm.guard != NO_NODE) _.visitExpr(arm.guard, caller)?;
            _.visitStmt(arm.body, caller)?;
        }
    }

    fn visitExprRange(*_, range: IdRange, caller: ([]const u8)?): RaiiColError!void {
        const ids = _.ast.getIdSlice(range);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) _.visitExpr(ids[i], caller)?;
    }

    fn extractQualifier(*_, expr_id: ExprId, out: *OwnedBytes): RaiiColError!bool {
        if (expr_id == NO_NODE) return false;
        switch (_.ast.getExpr(expr_id)) {
            .Ident => |id| { out.appendSlice(_.ast.identText(_.source, id))?; return true; },
            .Member, .OptMember => |mid| {
                const m = _.ast.getMemberExpr(mid);
                if (_.extractQualifier(m.obj, out)?) out.appendByte('.')?;
                out.appendSlice(_.ast.identText(_.source, m.prop))?;
                return true;
            },
            else => return false,
        }
    }

    fn visitCallee(*_, callee_id: ExprId, caller: ([]const u8)?): RaiiColError!void {
        if (callee_id == NO_NODE) return;
        switch (_.ast.getExpr(callee_id)) {
            .Ident => |id| _.recordRef(_.ast.identText(_.source, id), null, caller, id.span, true)?,
            .Member, .OptMember => |mid| {
                const m = _.ast.getMemberExpr(mid);
                let q = OwnedBytes.init(_.alloc);
                const has_q = _.extractQualifier(m.obj, &q)?;
                _.recordRef(_.ast.identText(_.source, m.prop), if (has_q) q.asSlice() else null, caller, m.prop.span, true)?;
                _.visitExpr(m.obj, caller)?;
            },
            else => _.visitExpr(callee_id, caller)?,
        }
    }

    fn visitExpr(*_, expr_id: ExprId, caller: ([]const u8)?): RaiiColError!void {
        if (expr_id == NO_NODE) return;
        switch (_.ast.getExpr(expr_id)) {
            .Ident => |id| _.recordRef(_.ast.identText(_.source, id), null, caller, id.span, false)?,
            .Lit, .PipePlaceholder, .Continue, .InlineAsm, .LabeledContinue => {},
            .Bin => |b| { _.visitExpr(b.left, caller)?; _.visitExpr(b.right, caller)?; },
            .Call, .New, .OptCall => |c| { _.visitCallee(c.callee, caller)?; _.visitExprRange(c.args, caller)?; },
            .Member, .OptMember => |mid| {
                const m = _.ast.getMemberExpr(mid);
                let q = OwnedBytes.init(_.alloc);
                const has_q = _.extractQualifier(m.obj, &q)?;
                _.recordRef(_.ast.identText(_.source, m.prop), if (has_q) q.asSlice() else null, caller, m.prop.span, false)?;
                _.visitExpr(m.obj, caller)?;
            },
            .Slice => |s| {
                _.visitExpr(s.obj, caller)?;
                if (s.start != NO_NODE) _.visitExpr(s.start, caller)?;
                if (s.end != NO_NODE) _.visitExpr(s.end, caller)?;
                if (s.sentinel != NO_NODE) _.visitExpr(s.sentinel, caller)?;
            },
            .Match => |mid| _.visitMatch(mid, caller)?,
            .Spawn => |sid| { const sp = _.ast.getSpawnExpr(sid); _.visitCallee(sp.callee, caller)?; _.visitExprRange(sp.args, caller)?; },
            .Receive => |tid| { if (tid != NO_NODE) _.visitType(tid, caller)?; },
            .Zig => |z| {
                const zcode = _.ast.strSlice(_.source, z.code);
                const lex_out = tokenize(_.alloc, zcode)?;
                const zpool = lex_out.string_pool.asSlice();
                let ti: usize = 0;
                while (ti < lex_out.tokens.len) : (ti += 1) {
                    const tok = lex_out.tokens.items[ti];
                    if (tok.kind == TokenKind.Ident) {
                        _.recordRef(tok.text(zcode, zpool), null, caller, Span.new(z.span.start + tok.span.start, z.span.start + tok.span.end), false)?;
                    }
                }
            },
            .Question, .ErrWrap, .BoxNew, .Await, .Move, .Deref, .Unwrap, .BitNot, .Neg, .ComptimeExpr => |inner| _.visitExpr(inner, caller)?,
            .Borrow => |b| _.visitExpr(b.expr, caller)?,
            .ReflectOf => |ro| _.visitExpr(ro.expr, caller)?,
            .QuestionFallback => |qf| { _.visitExpr(qf.expr, caller)?; _.visitExpr(qf.fallback, caller)?; },
            .NullCoalesce => |nc| { _.visitExpr(nc.left, caller)?; _.visitExpr(nc.right, caller)?; },
            .Catch => |cid| { const ce = _.ast.getCatchExpr(cid); _.visitExpr(ce.expr, caller)?; _.visitStmt(ce.body, caller)?; },
            .Downcast => |did| {
                const dc = _.ast.getDowncastExpr(did);
                _.visitExpr(dc.obj, caller)?;
                _.recordRef(_.ast.identText(_.source, dc.target_ty), null, caller, dc.target_ty.span, false)?;
            },
            .Array => |r| _.visitExprRange(r, caller)?,
            .ArrayRepeat => |ar| { _.visitExpr(ar.val, caller)?; _.visitExpr(ar.count, caller)?; },
            .Object, .Dict => |r| {
                const fids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) _.visitExpr(_.ast.getObjectField(fids[i]).val, caller)?;
            },
            .Index => |ix| { _.visitExpr(ix.obj, caller)?; _.visitExpr(ix.index, caller)?; },
            .Arrow => |aid| switch (_.ast.getArrowExpr(aid).body) {
                .Expr => |ex| _.visitExpr(ex, caller)?,
                .Block => |bl| _.visitBlock(bl, caller)?,
            },
            .EnumInit => |eid| {
                const ei = _.ast.getEnumInit(eid);
                const ename = _.ast.identText(_.source, ei.enum_name);
                _.recordRef(ename, null, caller, ei.enum_name.span, false)?;
                const vname = _.ast.identText(_.source, ei.variant_name);
                if (vname.len > 0) _.recordRef(vname, ename, caller, ei.variant_name.span, false)?;
                if (fr := ei.fields) {
                    const fids = _.ast.getIdSlice(fr);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) _.visitExpr(_.ast.getEnumInitField(fids[i]).val, caller)?;
                }
                if (tr := ei.tuple_args) _.visitExprRange(tr, caller)?;
            },
            .Template => |tid| _.visitExprRange(_.ast.getTemplate(tid).expressions, caller)?,
            .Builtin => |b| {
                if (std.mem.eql(u8, _.ast.strSlice(_.source, b.name), "@import") && b.args.len == 1) {
                    switch (_.ast.getExpr(_.ast.getIdSlice(b.args)[0])) {
                        .Lit => |lit| switch (lit) { .Str => |sr| _.recordImport(_.ast.strSlice(_.source, sr), b.span, false)?, else => {} },
                        else => {},
                    }
                }
                _.visitExprRange(b.args, caller)?;
            },
            .ReflectType, .TypeVal => |rt| _.visitType(rt.target_ty, caller)?,
            .Range => |rg| { _.visitExpr(rg.start, caller)?; _.visitExpr(rg.end, caller)?; },
            .Cast => |ca| { _.visitExpr(ca.expr, caller)?; _.visitType(ca.target_ty, caller)?; },
            .Unsafe, .Comptime, .Arena => |b| _.visitBlock(b, caller)?,
            .If => |iid| {
                const ie = _.ast.getIfExpr(iid);
                _.visitExpr(ie.cond, caller)?;
                _.visitExpr(ie.cons, caller)?;
                if (ie.alt != NO_NODE) _.visitExpr(ie.alt, caller)?;
            },
            .Break, .Return => |sb| { if (sb.value != NO_NODE) _.visitExpr(sb.value, caller)?; },
            .LabeledBreak => |lbid| { const lb = _.ast.getLabeledBreak(lbid); if (lb.value != NO_NODE) _.visitExpr(lb.value, caller)?; },
            .LabeledBlock => |lbid| _.visitBlock(_.ast.getLabeledBlock(lbid).block, caller)?,
            .While => |we| {
                const ws = _.ast.getWhileStmt(we.stmt);
                _.visitExpr(ws.cond, caller)?;
                if (ws.continue_expr != NO_NODE) _.visitExpr(ws.continue_expr, caller)?;
                _.visitStmt(ws.body, caller)?;
                if (we.else_expr != NO_NODE) _.visitExpr(we.else_expr, caller)?;
            },
            .ComptimeMap => |cm| {
                if (cm.target_ty != NO_NODE) _.visitType(cm.target_ty, caller)?;
                const eids = _.ast.getIdSlice(cm.entries);
                let i: usize = 0;
                while (i < eids.len) : (i += 1) _.visitExpr(_.ast.getObjectField(eids[i]).val, caller)?;
            },
        }
    }

    fn visitPattern(*_, pat_id: PatternId, caller: ([]const u8)?): RaiiColError!void {
        if (pat_id == NO_NODE) return;
        switch (_.ast.getPattern(pat_id)) {
            .Enum => |epid| {
                const ep = _.ast.getEnumPattern(epid);
                _.recordRef(_.ast.identText(_.source, ep.enum_name), null, caller, ep.enum_name.span, false)?;
                if (fr := ep.fields) {
                    const fids = _.ast.getIdSlice(fr);
                    let i: usize = 0;
                    while (i < fids.len) : (i += 1) {
                        const prop = _.ast.getObjectPatProp(fids[i]);
                        if (prop.val != NO_NODE) _.visitPattern(prop.val, caller)?;
                    }
                }
                if (tr := ep.tuple_pats) {
                    const tids = _.ast.getIdSlice(tr);
                    let i: usize = 0;
                    while (i < tids.len) : (i += 1) _.visitPattern(tids[i], caller)?;
                }
            },
            .Array, .Tuple, .Or => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) _.visitPattern(ids[i], caller)?;
            },
            .Object => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    const prop = _.ast.getObjectPatProp(ids[i]);
                    if (prop.val != NO_NODE) _.visitPattern(prop.val, caller)?;
                }
            },
            .Rest, .Err => |inner| _.visitPattern(inner, caller)?,
            .Binding => |b| _.visitPattern(b.subpat, caller)?,
            .TypeMatch => |tm| _.visitType(tm.ty, caller)?,
            .Type => |ty| _.visitType(ty, caller)?,
            .Expr => |ex| _.visitExpr(ex, caller)?,
            else => {},
        }
    }

    fn visitType(*_, ty_id: TypeId, caller: ([]const u8)?): RaiiColError!void {
        if (ty_id == NO_NODE) return;
        switch (_.ast.getType(ty_id)) {
            .Ref, .BoxDyn, .BareDyn => |id| {
                const full = _.ast.identText(_.source, id);
                const end = std.mem.indexOfScalar(u8, full, '<') ?? full.len;
                _.recordRef(trimAscii(full[0..end]), null, caller, id.span, false)?;
            },
            .Array, .Optional, .ErrorUnion, .Set, .Shared, .ManyRawPtr, .CPtr => |inner| _.visitType(inner, caller)?,
            .FixedArray => |fa| _.visitType(fa.elem, caller)?,
            .BorrowType => |bt| _.visitType(bt.inner, caller)?,
            .RawPtr => |rp| _.visitType(rp.inner, caller)?,
            .SentinelPtr, .SentinelSlice => |sp| _.visitType(sp.inner, caller)?,
            .Aligned => |al| _.visitType(al.inner, caller)?,
            .ResultType => |rt| {
                _.visitType(rt.ok_ty, caller)?;
                switch (rt.err_ty) {
                    .Named, .BoxDyn => |id| _.recordRef(_.ast.identText(_.source, id), null, caller, id.span, false)?,
                    .Union, .AnonSet => |ur| {
                        const uids = _.ast.getIdSlice(ur);
                        let i: usize = 0;
                        while (i < uids.len) : (i += 1) {
                            const id = _.ast.getIdent(uids[i]);
                            _.recordRef(_.ast.identText(_.source, id), null, caller, id.span, false)?;
                        }
                    },
                    else => {},
                }
            },
            .Map, .Dict => |p| { _.visitType(p.key, caller)?; _.visitType(p.val, caller)?; },
            .Tuple => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) _.visitType(ids[i], caller)?;
            },
            .Object => |r| {
                const ids = _.ast.getIdSlice(r);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    const fld: Field = _.ast.fields.items[ids[i] as usize];
                    _.visitType(fld.ty, caller)?;
                }
            },
            .Fn, .CFn => |fn_ty| {
                const pids = _.ast.getIdSlice(fn_ty.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) _.visitType(pids[i], caller)?;
                _.visitType(fn_ty.ret, caller)?;
            },
            .Conditional => |ct| { _.visitExpr(ct.cond, caller)?; _.visitType(ct.then_ty, caller)?; _.visitType(ct.else_ty, caller)?; },
            else => {},
        }
    }
}
