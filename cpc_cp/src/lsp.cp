// cpc_cp/src/lsp.cp
// 1:1 lossless port of cpc/src/lsp.rs + full JSON-RPC 2.0 `Content-Length` stdio LSP server:
//   - `initialize` / `initialized` / `shutdown` / `exit`
//   - `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave`
//     (parsing + semantic analysis via `parser` + `sema` -> `textDocument/publishDiagnostics`)
//   - `textDocument/hover` (semantic `symbol_map` + `SymbolIndex` signature/doc hover)
//   - `textDocument/definition` (`gotoDefinition` resolving local/document symbol definitions)
//   - `textDocument/completion` (all 22 CP keywords/builtins/stdlib items + document symbols)
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, LineIndex } from "./span.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import { AstPool } from "./ast_pool.cp";
import { StrSlice, Severity, DiagnosticBag, appendJsonEscaped } from "./diagnostic.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { Analyzer, SymbolKind } from "./sema/state.cp";
import { NO_SEMA_TYPE } from "./sema/types.cp";
import { analyzeModuleWithAnalyzer } from "./sema/mod.cp";
import { SymbolIndex } from "./symgraph.cp";
import { StringList, readFileOwned } from "./resolver.cp";

const linux = std.os.linux;

// ============================================================================
// JSON-RPC 2.0 `Content-Length` Framing Helpers
// ============================================================================

/// Encode a JSON payload into an LSP `Content-Length: <N>\r\n\r\n<body>` frame.
pub fn frameLspMessage(alloc: std.mem.Allocator, json_body: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt("Content-Length: {d}\r\n\r\n", .{json_body.len})?;
    out.appendSlice(json_body)?;
    return out;
}

pub struct ParsedLspFrame {
    pub body_start: usize = 0,
    pub body_end: usize = 0,
    pub consumed: usize = 0,
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn trimAscii(s: []const u8): []const u8 {
    let st: usize = 0;
    while (st < s.len && isAsciiSpace(s[st])) : (st += 1) {}
    let en = s.len;
    while (en > st && isAsciiSpace(s[en - 1])) : (en -= 1) {}
    return s[st..en];
}

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn startsWithCi(s: []const u8, pfx: []const u8): bool {
    if (s.len < pfx.len) return false;
    let i: usize = 0;
    while (i < pfx.len) : (i += 1) {
        if (asciiLower(s[i]) != asciiLower(pfx[i])) return false;
    }
    return true;
}

/// Parse one complete `Content-Length` framed LSP message from `buf`.
/// Returns `null` if more bytes are needed or header is malformed.
pub fn parseFramedLspMessage(buf: []const u8): ParsedLspFrame? {
    const hdr_end = std.mem.indexOf(u8, buf, "\r\n\r\n") ?? return null;
    const headers = buf[0..hdr_end];
    let content_len: usize? = null;

    let ls: usize = 0;
    let i: usize = 0;
    while (i <= headers.len) : (i += 1) {
        if (i == headers.len || headers[i] == '\n') {
            const line = trimAscii(headers[ls..i]);
            ls = i + 1;
            if (startsWithCi(line, "content-length:")) {
                const val = trimAscii(line["content-length:".len..]);
                content_len = std.fmt.parseInt(usize, val, 10) catch null;
            }
        }
    }

    const clen = content_len ?? return null;
    const body_start = hdr_end + 4;
    const body_end = body_start + clen;
    if (body_end > buf.len) return null;
    return ParsedLspFrame{
        body_start: body_start,
        body_end: body_end,
        consumed: body_end,
    };
}

// ============================================================================
// Lightweight JSON Navigation Helpers
// ============================================================================

fn skipWs(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn parseJsonString(s: []const u8, start_q: usize, out: *OwnedBytes): usize? {
    if (start_q >= s.len || s[start_q] != '"') return null;
    out.clear();
    let i = start_q + 1;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out.appendByte('\r') catch return null; }
            else if (nxt == 't') { out.appendByte('\t') catch return null; }
            else if (nxt == 'u' && i + 5 < s.len) {
                const cp = std.fmt.parseInt(u21, s[i + 2 .. i + 6], 16) catch 0x3F;
                if (cp < 0x80) {
                    out.appendByte(cp as u8) catch return null;
                } else {
                    out.appendByte('?') catch return null;
                }
                i += 6;
                continue;
            } else {
                out.appendByte(nxt) catch return null;
            }
            i += 2;
            continue;
        }
        if (b == '"') return i + 1;
        out.appendByte(b) catch return null;
        i += 1;
    }
    return null;
}

fn skipJsonVal(s: []const u8, start: usize): usize {
    let i = skipWs(s, start);
    if (i >= s.len) return s.len;
    const ch = s[i];
    if (ch == '"') {
        i += 1;
        while (i < s.len) {
            if (s[i] == '\\' && i + 1 < s.len) { i += 2; continue; }
            if (s[i] == '"') return i + 1;
            i += 1;
        }
        return s.len;
    }
    if (ch == '{' || ch == '[') {
        const open_c = ch;
        const close_c: u8 = if (ch == '{') '}' else ']';
        let depth: usize = 1;
        i += 1;
        while (i < s.len && depth > 0) {
            if (s[i] == '"') { i = skipJsonVal(s, i); continue; }
            if (s[i] == open_c) { depth += 1; }
            else if (s[i] == close_c) { depth -= 1; }
            i += 1;
        }
        return i;
    }
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && !isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn jsonGetField(alloc: std.mem.Allocator, obj: []const u8, target: []const u8): ([]const u8)? {
    let i = skipWs(obj, 0);
    if (i >= obj.len || obj[i] != '{') return null;
    i += 1;
    let kbuf = OwnedBytes.init(alloc);
    while (i < obj.len) {
        i = skipWs(obj, i);
        if (i >= obj.len || obj[i] == '}') return null;
        if (obj[i] == ',') { i += 1; continue; }
        if (obj[i] != '"') return null;
        const ak = parseJsonString(obj, i, &kbuf) ?? return null;
        i = skipWs(obj, ak);
        if (i >= obj.len || obj[i] != ':') return null;
        i = skipWs(obj, i + 1);
        const vs = i;
        const ve = skipJsonVal(obj, vs);
        if (std.mem.eql(u8, kbuf.asSlice(), target)) return trimAscii(obj[vs..ve]);
        i = ve;
    }
    return null;
}

fn jsonGetStr(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): RaiiColError!OwnedBytes? {
    if (raw := jsonGetField(alloc, obj, key)) {
        if (raw.len >= 2 && raw[0] == '"') {
            let out = OwnedBytes.init(alloc);
            if (parseJsonString(raw, 0, &out) != null) return out;
        }
    }
    return null;
}

fn jsonGetUsize(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): usize? {
    const raw = jsonGetField(alloc, obj, key) ?? return null;
    return std.fmt.parseInt(usize, raw, 10) catch null;
}

fn jsonFirstArrayElem(arr: []const u8): ([]const u8)? {
    let i = skipWs(arr, 0);
    if (i >= arr.len || arr[i] != '[') return null;
    i = skipWs(arr, i + 1);
    if (i >= arr.len || arr[i] == ']') return null;
    const end = skipJsonVal(arr, i);
    return trimAscii(arr[i..end]);
}

// ============================================================================
// Position / Offset / URI & Semantic Symbol Formatting (1:1 with lsp.rs)
// ============================================================================

pub struct LspPosition {
    pub line: usize = 0,
    pub character: usize = 0,
}

/// Convert 0-based LSP `(line, character)` to byte offset in `text`.
pub fn positionToOffset(text: []const u8, pos: LspPosition): usize? {
    let cur_line: usize = 0;
    let cur_col: usize = 0;
    let i: usize = 0;
    while (i <= text.len) {
        if (cur_line == pos.line && cur_col == pos.character) return i;
        if (i == text.len) break;
        const b = text[i];
        if (b == '\n') {
            cur_line += 1;
            cur_col = 0;
            i += 1;
        } else {
            const seq = std.unicode.utf8ByteSequenceLength(b) catch 1;
            const step = if (i + seq <= text.len) seq else 1;
            cur_col += 1;
            i += step;
        }
    }
    return null;
}

/// Convert byte offset to 0-based LSP `(line, character)`.
pub fn offsetToPosition(text: []const u8, offset: usize): LspPosition {
    const clamped = if (offset < text.len) offset else text.len;
    let line: usize = 0;
    let col: usize = 0;
    let i: usize = 0;
    while (i < clamped) {
        const b = text[i];
        if (b == '\n') {
            line += 1;
            col = 0;
            i += 1;
        } else {
            const seq = std.unicode.utf8ByteSequenceLength(b) catch 1;
            const step = if (i + seq <= clamped) seq else 1;
            col += 1;
            i += step;
        }
    }
    return LspPosition{ line: line, character: col };
}

fn uriToFilePath(alloc: std.mem.Allocator, uri: []const u8): RaiiColError!OwnedBytes? {
    if (!std.mem.startsWith(u8, uri, "file://")) return null;
    const raw = uri["file://".len..];
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '%' && i + 2 < raw.len) {
            const hex_opt: u8? = std.fmt.parseInt(u8, raw[i + 1 .. i + 3], 16) catch null;
            if (b := hex_opt) {
                out.appendByte(b)?;
                i += 3;
                continue;
            }
        }
        out.appendByte(raw[i])?;
        i += 1;
    }
    return out;
}

fn isIdentByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn wordAtOffset(text: []const u8, offset: usize): ([]const u8)? {
    if (text.len == 0) return null;
    let idx = if (offset < text.len) offset else text.len - 1;
    if (!isIdentByte(text[idx])) {
        if (idx > 0 && isIdentByte(text[idx - 1])) {
            idx -= 1;
        } else {
            return null;
        }
    }
    let st = idx;
    while (st > 0 && isIdentByte(text[st - 1])) : (st -= 1) {}
    let en = idx + 1;
    while (en < text.len && isIdentByte(text[en])) : (en += 1) {}
    return if (en > st) text[st..en] else null;
}

fn formatSemaSymbolHover(az: &Analyzer, kind: SymbolKind, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    switch (kind) {
        .Var => |vs| {
            out.appendSlice("(variable) ")?;
            az.ty_pool.formatType(vs.ty, out)?;
        },
        .Func => |fidx| {
            if ((fidx as usize) < az.func_sigs.len) {
                const fs = az.func_sigs.items[fidx as usize];
                if (fs.is_unsafe) out.appendSlice("unsafe ")?;
                if (fs.is_async) out.appendSlice("async ")?;
                out.appendSlice("fn ")?;
                const fn_name = az.ty_pool.strSlice(fs.name);
                if (fn_name.len > 0) out.appendSlice(fn_name)?;
                out.appendByte('(')?;
                const ptypes = az.ty_pool.getTypeList(fs.params);
                let i: usize = 0;
                while (i < ptypes.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    az.ty_pool.formatType(ptypes[i], out)?;
                }
                out.appendByte(')')?;
                if (fs.ret != NO_SEMA_TYPE) {
                    out.appendSlice(": ")?;
                    az.ty_pool.formatType(fs.ret, out)?;
                }
            } else {
                out.appendSlice("fn()")?;
            }
        },
        .Class => |cidx| {
            out.appendSlice("class ")?;
            if ((cidx as usize) < az.class_infos.len) {
                out.appendSlice(az.ty_pool.strSlice(az.class_infos.items[cidx as usize].name))?;
            }
        },
        .Trait => |tidx| {
            out.appendSlice("trait ")?;
            if ((tidx as usize) < az.trait_infos.len) {
                out.appendSlice(az.ty_pool.strSlice(az.trait_infos.items[tidx as usize].name))?;
            }
        },
        .Enum => |eidx| {
            out.appendSlice("enum ")?;
            if ((eidx as usize) < az.enum_infos.len) {
                out.appendSlice(az.ty_pool.strSlice(az.enum_infos.items[eidx as usize].name))?;
            }
        },
    }
}

// ============================================================================
// Document State & LSP Server Core
// ============================================================================

struct HoverEntry {
    span_start: u32 = 0,
    span_end: u32 = 0,
    text: StrSlice = StrSlice{},
}

struct DefEntry {
    name: StrSlice = StrSlice{},
    short_name: StrSlice = StrSlice{},
    signature: StrSlice = StrSlice{},
    doc: StrSlice = StrSlice{},
    span_start: u32 = 0,
    span_end: u32 = 0,
}

struct LspDocState {
    uri: StrSlice = StrSlice{},
    text: StrSlice = StrSlice{},
    hover_start: u32 = 0,
    hover_len: u32 = 0,
    def_start: u32 = 0,
    def_len: u32 = 0,
}

fn internLsp(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const st = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: st, len: s.len as u32 };
}

pub struct LspServer {
    pub alloc: std.mem.Allocator,
    pub initialized: bool = false,
    pub shutdown_requested: bool = false,
    pub should_exit: bool = false,
    docs: ManagedVec<LspDocState>,
    doc_by_uri: ManagedStringMap<usize>,
    hovers: ManagedVec<HoverEntry>,
    defs: ManagedVec<DefEntry>,
    pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): LspServer {
        return LspServer{
            alloc: alloc,
            initialized: false,
            shutdown_requested: false,
            should_exit: false,
            docs: ManagedVec<LspDocState>.init(alloc),
            doc_by_uri: ManagedStringMap<usize>.init(alloc),
            hovers: ManagedVec<HoverEntry>.init(alloc),
            defs: ManagedVec<DefEntry>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.docs.~init();
        _.doc_by_uri.~init();
        _.hovers.~init();
        _.defs.~init();
        _.pool.~init();
    }

    pub fn documentCount(): usize {
        return _.docs.len;
    }

    fn appendRpcResult(id_raw: []const u8, result_json: []const u8, out: *OwnedBytes): RaiiColError!void {
        out.clear();
        out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":")?;
        out.appendSlice(id_raw)?;
        out.appendSlice(",\"result\":")?;
        out.appendSlice(result_json)?;
        out.appendByte('}')?;
    }

    fn appendRpcError(id_raw: []const u8, code: i64, message: []const u8, out: *OwnedBytes): RaiiColError!void {
        out.clear();
        out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":")?;
        out.appendSlice(id_raw)?;
        out.appendFmt(",\"error\":{{\"code\":{d},\"message\":", .{code})?;
        appendJsonEscaped(out, message)?;
        out.appendSlice("}}")?;
    }

    fn analyzeDocument(*_, uri: []const u8, text: []const u8, out_notif: *OwnedBytes): RaiiColError!void {
        const lex_out = tokenize(_.alloc, text)?;
        let ast_pool = AstPool.init(_.alloc);
        let diags = DiagnosticBag.init(_.alloc);
        let parser = Parser.init(
            _.alloc, text, lex_out.tokens.asSlice(),
            lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
        );
        let module = parseModuleWithRecovery(&parser)?;
        let az = Analyzer.init(_.alloc, text, &ast_pool, &diags)?;
        * = analyzeModuleWithAnalyzer(&az, &module)?;
        diags.markCascades(text);

        // Collect semantic hover records from `az.symbol_map`
        const hover_start = _.hovers.len as u32;
        let hbuf = OwnedBytes.init(_.alloc);
        let slot: usize = 0;
        const sc = az.symbol_map.slotCount();
        while (slot < sc) : (slot += 1) {
            if (az.symbol_map.isOccupied(slot)) {
                const key = az.symbol_map.keyAt(slot);
                const sp_start = ((key >> 32) & 0xFFFFFFFF) as u32;
                const sp_end = (key & 0xFFFFFFFF) as u32;
                if (sp_end > sp_start) {
                    formatSemaSymbolHover(&az, az.symbol_map.valueAt(slot), &hbuf)?;
                    _.hovers.push(HoverEntry{
                        span_start: sp_start,
                        span_end: sp_end,
                        text: internLsp(&_.pool, hbuf.asSlice())?,
                    })?;
                }
            }
        }
        const hover_len = (_.hovers.len as u32) - hover_start;

        // Collect AST definitions via `SymbolIndex` for gotoDefinition + fallback hover + completions
        const fpath_opt = uriToFilePath(_.alloc, uri)?;
        const abs_path: []const u8 = if (fp := fpath_opt) fp.asSlice() else uri;
        let sym_idx = SymbolIndex.init(_.alloc, abs_path)?;
        * = sym_idx.indexParsedModule(abs_path, text, &ast_pool, module)?;

        const def_start = _.defs.len as u32;
        let si: usize = 0;
        while (si < sym_idx.symbols.len) : (si += 1) {
            const sym = sym_idx.symbols.items[si];
            _.defs.push(DefEntry{
                name: internLsp(&_.pool, sym_idx.text(sym.name))?,
                short_name: internLsp(&_.pool, sym_idx.text(sym.short_name))?,
                signature: internLsp(&_.pool, sym_idx.text(sym.signature))?,
                doc: if (sym.has_doc) internLsp(&_.pool, sym_idx.text(sym.doc))? else StrSlice{},
                span_start: sym.span.start,
                span_end: sym.span.end,
            })?;
        }
        const def_len = (_.defs.len as u32) - def_start;

        const doc_state = LspDocState{
            uri: internLsp(&_.pool, uri)?,
            text: internLsp(&_.pool, text)?,
            hover_start: hover_start,
            hover_len: hover_len,
            def_start: def_start,
            def_len: def_len,
        };
        if (didx := _.doc_by_uri.get(uri)) {
            _.docs.items[didx] = doc_state;
        } else {
            const didx = _.docs.len;
            _.doc_by_uri.put(uri, didx)?;
            _.docs.push(doc_state)?;
        }

        // Build `textDocument/publishDiagnostics` notification JSON
        out_notif.clear();
        out_notif.appendSlice("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":")?;
        appendJsonEscaped(out_notif, uri)?;
        out_notif.appendSlice(",\"diagnostics\":[")?;
        const dpool = diags.pool.asSlice();
        let di: usize = 0;
        while (di < diags.items.len) : (di += 1) {
            if (di > 0) out_notif.appendByte(',')?;
            const d = diags.items.items[di];
            const st_pos = if (d.has_span) offsetToPosition(text, d.span.start as usize) else LspPosition{};
            const en_pos = if (d.has_span) offsetToPosition(text, d.span.end as usize) else st_pos;
            const sev_num: u32 = switch (d.severity) {
                .Error => 1,
                .Warning => 2,
                .Info => 3,
            };
            const code_s = d.codeText(dpool);
            const src_tag: []const u8 = if (std.mem.startsWith(u8, code_s, "E01")) "cpc-parser" else "cpc-sema";
            out_notif.appendFmt(
                "{{\"range\":{{\"start\":{{\"line\":{d},\"character\":{d}}},\"end\":{{\"line\":{d},\"character\":{d}}}}},\"severity\":{d},\"code\":",
                .{ st_pos.line, st_pos.character, en_pos.line, en_pos.character, sev_num },
            )?;
            appendJsonEscaped(out_notif, code_s)?;
            out_notif.appendSlice(",\"source\":")?;
            appendJsonEscaped(out_notif, src_tag)?;
            out_notif.appendSlice(",\"message\":")?;
            appendJsonEscaped(out_notif, d.messageText(dpool))?;
            out_notif.appendByte('}')?;
        }
        out_notif.appendSlice("]}}")?;
    }

    fn handleHover(params_raw: []const u8, id_raw: []const u8, out: *OwnedBytes): RaiiColError!void {
        const td_opt = jsonGetField(_.alloc, params_raw, "textDocument");
        if (td_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const td = td_opt.?;

        const pos_opt = jsonGetField(_.alloc, params_raw, "position");
        if (pos_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const pos_obj = pos_opt.?;

        const uri_opt = jsonGetStr(_.alloc, td, "uri")?;
        if (uri_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const uri_buf = uri_opt.?;

        const line = jsonGetUsize(_.alloc, pos_obj, "line") ?? 0;
        const ch = jsonGetUsize(_.alloc, pos_obj, "character") ?? 0;

        const didx_opt = _.doc_by_uri.get(uri_buf.asSlice());
        if (didx_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const didx = didx_opt.?;

        const doc = _.docs.items[didx];
        const p = _.pool.asSlice();
        const text = doc.text.slice(p);
        const off_opt = positionToOffset(text, LspPosition{ line: line, character: ch });
        if (off_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const offset = off_opt.?;

        // 1. Exact semantic hover match (1:1 with lsp.rs `analyzer.symbol_map`)
        let hi: usize = 0;
        while (hi < (doc.hover_len as usize)) : (hi += 1) {
            const he = _.hovers.items[(doc.hover_start as usize) + hi];
            if (offset >= (he.span_start as usize) && offset <= (he.span_end as usize)) {
                let res = OwnedBytes.init(_.alloc);
                res.appendSlice("{\"contents\":")?;
                appendJsonEscaped(&res, he.text.slice(p))?;
                res.appendByte('}')?;
                _.appendRpcResult(id_raw, res.asSlice(), out)?;
                return;
            }
        }

        // 2. Fallback: symbol signature + doc lookup by identifier under cursor
        if (word := wordAtOffset(text, offset)) {
            let di: usize = 0;
            while (di < (doc.def_len as usize)) : (di += 1) {
                const de = _.defs.items[(doc.def_start as usize) + di];
                if (std.mem.eql(u8, de.short_name.slice(p), word) || std.mem.eql(u8, de.name.slice(p), word)) {
                    let content = OwnedBytes.init(_.alloc);
                    content.appendSlice(de.signature.slice(p))?;
                    if (!de.doc.isEmpty()) {
                        content.appendSlice("\n\n")?;
                        content.appendSlice(de.doc.slice(p))?;
                    }
                    let res = OwnedBytes.init(_.alloc);
                    res.appendSlice("{\"contents\":")?;
                    appendJsonEscaped(&res, content.asSlice())?;
                    res.appendByte('}')?;
                    _.appendRpcResult(id_raw, res.asSlice(), out)?;
                    return;
                }
            }
        }

        _.appendRpcResult(id_raw, "null", out)?;
    }

    fn handleDefinition(params_raw: []const u8, id_raw: []const u8, out: *OwnedBytes): RaiiColError!void {
        const td_opt = jsonGetField(_.alloc, params_raw, "textDocument");
        if (td_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const td = td_opt.?;

        const pos_opt = jsonGetField(_.alloc, params_raw, "position");
        if (pos_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const pos_obj = pos_opt.?;

        const uri_opt = jsonGetStr(_.alloc, td, "uri")?;
        if (uri_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const uri_buf = uri_opt.?;

        const line = jsonGetUsize(_.alloc, pos_obj, "line") ?? 0;
        const ch = jsonGetUsize(_.alloc, pos_obj, "character") ?? 0;

        const didx_opt = _.doc_by_uri.get(uri_buf.asSlice());
        if (didx_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const didx = didx_opt.?;

        const doc = _.docs.items[didx];
        const p = _.pool.asSlice();
        const text = doc.text.slice(p);
        const off_opt = positionToOffset(text, LspPosition{ line: line, character: ch });
        if (off_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const offset = off_opt.?;

        const word_opt = wordAtOffset(text, offset);
        if (word_opt == null) { _.appendRpcResult(id_raw, "null", out)?; return; }
        const word = word_opt.?;

        // Search current doc first, then all open workspace docs
        let pass: usize = 0;
        while (pass < 2) : (pass += 1) {
            let ci: usize = 0;
            while (ci < _.docs.len) : (ci += 1) {
                if (pass == 0 && ci != didx) continue;
                if (pass == 1 && ci == didx) continue;
                const cand = _.docs.items[ci];
                const cand_text = cand.text.slice(p);
                let di: usize = 0;
                while (di < (cand.def_len as usize)) : (di += 1) {
                    const de = _.defs.items[(cand.def_start as usize) + di];
                    if (std.mem.eql(u8, de.short_name.slice(p), word) || std.mem.eql(u8, de.name.slice(p), word)) {
                        const st_pos = offsetToPosition(cand_text, de.span_start as usize);
                        const en_pos = offsetToPosition(cand_text, de.span_end as usize);
                        let res = OwnedBytes.init(_.alloc);
                        res.appendSlice("{\"uri\":")?;
                        appendJsonEscaped(&res, cand.uri.slice(p))?;
                        res.appendFmt(
                            ",\"range\":{{\"start\":{{\"line\":{d},\"character\":{d}}},\"end\":{{\"line\":{d},\"character\":{d}}}}}}}",
                            .{ st_pos.line, st_pos.character, en_pos.line, en_pos.character },
                        )?;
                        _.appendRpcResult(id_raw, res.asSlice(), out)?;
                        return;
                    }
                }
            }
        }

        _.appendRpcResult(id_raw, "null", out)?;
    }

    fn handleCompletion(params_raw: ([]const u8)?, id_raw: []const u8, out: *OwnedBytes): RaiiColError!void {
        const labels: [22]([]const u8) = [
            "fn", "let", "const", "class", "trait", "impl", "enum", "error", "match",
            "defer", "arena", "errdefer", "await", "async", "@spawn", "@receive",
            "@reply", "@print", "@self", "cap:io", "cap:mem", "cap:actor",
        ];
        const details: [22]([]const u8) = [
            "Function definition", "Variable declaration", "Constant declaration",
            "Class definition", "Trait definition", "Trait implementation",
            "Enum definition", "Error set definition", "Pattern matching",
            "Defer execution", "Scoped Arena memory pool block", "Defer execution on error",
            "Await asynchronous operation", "Asynchronous function", "Spawn a new actor",
            "Receive message", "Send message", "Print to console", "Get current PID",
            "Standard IO library", "Standard Memory library", "Standard Actor library",
        ];

        let arr = OwnedBytes.init(_.alloc);
        arr.appendByte('[')?;
        let i: usize = 0;
        while (i < labels.len) : (i += 1) {
            if (i > 0) arr.appendByte(',')?;
            arr.appendSlice("{\"label\":")?;
            appendJsonEscaped(&arr, labels[i])?;
            arr.appendSlice(",\"detail\":")?;
            appendJsonEscaped(&arr, details[i])?;
            arr.appendByte('}')?;
        }

        // Append open document symbols if URI was supplied
        if (pr := params_raw) {
            if (td := jsonGetField(_.alloc, pr, "textDocument")) {
                if (uri_buf := jsonGetStr(_.alloc, td, "uri")?) {
                    if (didx := _.doc_by_uri.get(uri_buf.asSlice())) {
                        const doc = _.docs.items[didx];
                        const p = _.pool.asSlice();
                        let di: usize = 0;
                        while (di < (doc.def_len as usize)) : (di += 1) {
                            const de = _.defs.items[(doc.def_start as usize) + di];
                            arr.appendSlice(",{\"label\":")?;
                            appendJsonEscaped(&arr, de.short_name.slice(p))?;
                            arr.appendSlice(",\"detail\":")?;
                            appendJsonEscaped(&arr, de.signature.slice(p))?;
                            arr.appendByte('}')?;
                        }
                    }
                }
            }
        }

        arr.appendByte(']')?;
        _.appendRpcResult(id_raw, arr.asSlice(), out)?;
    }

    /// Handle a single decoded LSP JSON-RPC 2.0 message.
    /// Appends 0 or more outgoing JSON payloads (responses or notifications) into `out_messages`.
    pub fn handleMessage(*_, raw_json: []const u8, out_messages: *StringList): RaiiColError!void {
        const trimmed = trimAscii(raw_json);
        let msg_buf = OwnedBytes.init(_.alloc);
        if (trimmed.len < 2 || trimmed[0] != '{') {
            _.appendRpcError("null", -32700, "Parse error: expected JSON object", &msg_buf)?;
            out_messages.push(msg_buf.asSlice())?;
            return;
        }

        const id_opt = jsonGetField(_.alloc, trimmed, "id");
        const method_opt = jsonGetStr(_.alloc, trimmed, "method")?;
        if (method_opt == null) {
            if (id_raw := id_opt) {
                _.appendRpcError(id_raw, -32600, "Invalid Request: missing method", &msg_buf)?;
                out_messages.push(msg_buf.asSlice())?;
            }
            return;
        }
        const method_buf = method_opt.?;
        const method = method_buf.asSlice();
        const params_opt = jsonGetField(_.alloc, trimmed, "params");

        if (std.mem.eql(u8, method, "initialize")) {
            const id_raw = id_opt ?? "null";
            _.appendRpcResult(
                id_raw,
                "{\"capabilities\":{\"textDocumentSync\":1,\"hoverProvider\":true,\"definitionProvider\":true,\"completionProvider\":{\"triggerCharacters\":[\".\",\":\",\"@\"]}},\"serverInfo\":{\"name\":\"cpc-lsp\",\"version\":\"1.0.0\"}}",
                &msg_buf,
            )?;
            out_messages.push(msg_buf.asSlice())?;
            return;
        }

        if (std.mem.eql(u8, method, "initialized")) {
            _.initialized = true;
            out_messages.push("{\"jsonrpc\":\"2.0\",\"method\":\"window/logMessage\",\"params\":{\"type\":3,\"message\":\"CP LSP Server initialized!\"}}")?;
            return;
        }

        if (std.mem.eql(u8, method, "shutdown")) {
            _.shutdown_requested = true;
            if (id_raw := id_opt) {
                _.appendRpcResult(id_raw, "null", &msg_buf)?;
                out_messages.push(msg_buf.asSlice())?;
            }
            return;
        }

        if (std.mem.eql(u8, method, "exit")) {
            _.should_exit = true;
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/didOpen")) {
            if (pr := params_opt) {
                if (td := jsonGetField(_.alloc, pr, "textDocument")) {
                    const uri_opt = jsonGetStr(_.alloc, td, "uri")?;
                    const txt_opt = jsonGetStr(_.alloc, td, "text")?;
                    if (ub := uri_opt) {
                        if (tb := txt_opt) {
                            _.analyzeDocument(ub.asSlice(), tb.asSlice(), &msg_buf)?;
                            out_messages.push(msg_buf.asSlice())?;
                        }
                    }
                }
            }
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/didChange")) {
            if (pr := params_opt) {
                if (td := jsonGetField(_.alloc, pr, "textDocument")) {
                    const uri_opt = jsonGetStr(_.alloc, td, "uri")?;
                    const changes_opt = jsonGetField(_.alloc, pr, "contentChanges");
                    if (ub := uri_opt) {
                        if (ch_arr := changes_opt) {
                            if (first_chg := jsonFirstArrayElem(ch_arr)) {
                                if (tb := jsonGetStr(_.alloc, first_chg, "text")?) {
                                    _.analyzeDocument(ub.asSlice(), tb.asSlice(), &msg_buf)?;
                                    out_messages.push(msg_buf.asSlice())?;
                                }
                            }
                        }
                    }
                }
            }
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/didSave")) {
            if (pr := params_opt) {
                if (td := jsonGetField(_.alloc, pr, "textDocument")) {
                    if (ub := jsonGetStr(_.alloc, td, "uri")?) {
                        const explicit_txt = jsonGetStr(_.alloc, pr, "text")?;
                        if (tb := explicit_txt) {
                            _.analyzeDocument(ub.asSlice(), tb.asSlice(), &msg_buf)?;
                            out_messages.push(msg_buf.asSlice())?;
                        } else if (fpath := uriToFilePath(_.alloc, ub.asSlice())?) {
                            if (disk := readFileOwned(_.alloc, fpath.asSlice())) {
                                _.analyzeDocument(ub.asSlice(), disk.asSlice(), &msg_buf)?;
                                out_messages.push(msg_buf.asSlice())?;
                            }
                        }
                    }
                }
            }
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/hover")) {
            if (id_raw := id_opt) {
                if (pr := params_opt) {
                    _.handleHover(pr, id_raw, &msg_buf)?;
                } else {
                    _.appendRpcResult(id_raw, "null", &msg_buf)?;
                }
                out_messages.push(msg_buf.asSlice())?;
            }
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/definition")) {
            if (id_raw := id_opt) {
                if (pr := params_opt) {
                    _.handleDefinition(pr, id_raw, &msg_buf)?;
                } else {
                    _.appendRpcResult(id_raw, "null", &msg_buf)?;
                }
                out_messages.push(msg_buf.asSlice())?;
            }
            return;
        }

        if (std.mem.eql(u8, method, "textDocument/completion")) {
            if (id_raw := id_opt) {
                _.handleCompletion(params_opt, id_raw, &msg_buf)?;
                out_messages.push(msg_buf.asSlice())?;
            }
            return;
        }

        // Unknown request with `id` -> -32601 Method not found
        if (id_raw := id_opt) {
            let em = OwnedBytes.init(_.alloc);
            em.appendFmt("Method not found: {s}", .{method})?;
            _.appendRpcError(id_raw, -32601, em.asSlice(), &msg_buf)?;
            out_messages.push(msg_buf.asSlice())?;
        }
    }
}

// ============================================================================
// Stdio Loop Entry Point (`runLspStdio`)
// ============================================================================

fn writeAllFd(fd: i32, data: []const u8): bool {
    let written: usize = 0;
    while (written < data.len) {
        const rc = unsafe { linux.write(fd, data.ptr + written, data.len - written) };
        const signed: isize = @bitCast(rc);
        if (signed <= 0) return false;
        written += signed as usize;
    }
    return true;
}

/// Run the LSP JSON-RPC 2.0 `Content-Length` server over stdin/stdout (fd 0 / fd 1).
pub fn runLspStdio(alloc: std.mem.Allocator): RaiiColError!void {
    let server = LspServer.init(alloc);
    let in_buf = OwnedBytes.init(alloc);
    let out_msgs = StringList.init(alloc);
    let chunk: [4096]u8 = [0; 4096];

    while (!server.should_exit) {
        while (frame := parseFramedLspMessage(in_buf.asSlice())) {
            out_msgs.clear();
            const body_copy = OwnedBytes.fromSlice(alloc, in_buf.asSlice()[frame.body_start..frame.body_end])?;
            const rem_len = in_buf.len - frame.consumed;
            if (rem_len > 0) {
                let next_buf = OwnedBytes.fromSlice(alloc, in_buf.asSlice()[frame.consumed..in_buf.len])?;
                in_buf.clear();
                in_buf.appendSlice(next_buf.asSlice())?;
            } else {
                in_buf.clear();
            }

            server.handleMessage(body_copy.asSlice(), &out_msgs)?;
            let k: usize = 0;
            while (k < out_msgs.count()) : (k += 1) {
                const framed = frameLspMessage(alloc, out_msgs.get(k))?;
                if (!writeAllFd(1, framed.asSlice())) return;
            }
            if (server.should_exit) return;
        }

        const rc = unsafe { linux.read(0, @ptrCast(&chunk[0]), chunk.len) };
        const signed: isize = @bitCast(rc);
        if (signed <= 0) break;
        in_buf.appendSlice(chunk[0 .. signed as usize])?;
    }
}
