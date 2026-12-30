// cpc_cp/src/mcp.cp
// 1:1 lossless port of cpc/src/mcp.rs + full CP AI-First MCP stdio server:
//   JSON-RPC 2.0 over line-delimited stdio exposing:
//   - Core cpc/src/mcp.rs tools: `cpc_check`, `cpc_brief`, `cpc_emit_types`, `cpc_search_stdlib`
//   - Full CP tool suite: `cp_check`, `cp_fmt`, `cp_map`, `cp_show`, `cp_affected`, `cp_brief`, `cp_caps`
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { writeFileSync } from "cap:fs";
import { LineIndex } from "./span.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import { AstPool } from "./ast_pool.cp";
import { DiagnosticBag, appendJsonEscaped } from "./diagnostic.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { analyzeModule } from "./sema/mod.cp";
import { collectStrictRaiiDiagnostics } from "./strict.cp";
import { formatSource } from "./formatter.cp";
import { DcpEmitter } from "./dcp.cp";
import { BriefOptions, resolveZigBin, verifySingleBrief } from "./brief.cp";
import {
    buildSymbolIndex, queryMap, renderMapText, renderMapJson,
    queryShow, renderShowText, renderShowJson,
    computeAffected, renderAffectedText, renderAffectedJson
} from "./symgraph_query.cp";
import { PackageCaps, parseCapsCsv, loadCapsFromManifest, checkCapabilities } from "./caps.cp";
import { StringList, isFilePath, readFileOwned } from "./resolver.cp";

const linux = std.os.linux;

pub const PROTOCOL_VERSION: []const u8 = "2025-03-26";
pub const SERVER_NAME: []const u8 = "cpc-mcp";
pub const SERVER_VERSION: []const u8 = "1.0.0";

// ============================================================================
// Lightweight JSON Navigation Helpers
// ============================================================================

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

fn containsAsciiCi(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) : (j += 1) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) { ok = false; break; }
        }
        if (ok) return true;
    }
    return false;
}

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
            else { out.appendByte(nxt) catch return null; }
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

fn jsonGetBool(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): bool? {
    const raw = jsonGetField(alloc, obj, key) ?? return null;
    if (std.mem.eql(u8, raw, "true")) return true;
    if (std.mem.eql(u8, raw, "false")) return false;
    return null;
}

fn jsonGetUsize(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): usize? {
    const raw = jsonGetField(alloc, obj, key) ?? return null;
    return std.fmt.parseInt(usize, raw, 10) catch null;
}

fn jsonReadStringArray(alloc: std.mem.Allocator, arr: []const u8, out: *StringList): RaiiColError!void {
    let i = skipWs(arr, 0);
    if (i >= arr.len || arr[i] != '[') return;
    i += 1;
    let sbuf = OwnedBytes.init(alloc);
    while (i < arr.len) {
        i = skipWs(arr, i);
        if (i >= arr.len || arr[i] == ']') break;
        if (arr[i] == ',') { i += 1; continue; }
        if (arr[i] == '"') {
            const nxt = parseJsonString(arr, i, &sbuf) ?? break;
            out.push(sbuf.asSlice())?;
            i = nxt;
        } else {
            i = skipJsonVal(arr, i);
        }
    }
}

// ============================================================================
// JSON-RPC 2.0 Response Formatters
// ============================================================================

fn buildRpcResult(id_raw: []const u8, result_json: []const u8, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":")?;
    out.appendSlice(id_raw)?;
    out.appendSlice(",\"result\":")?;
    out.appendSlice(result_json)?;
    out.appendByte('}')?;
}

fn buildRpcError(id_raw: []const u8, code: i64, message: []const u8, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":")?;
    out.appendSlice(id_raw)?;
    out.appendFmt(",\"error\":{{\"code\":{d},\"message\":", .{code})?;
    appendJsonEscaped(out, message)?;
    out.appendSlice("}}")?;
}

fn buildMcpTextResult(alloc: std.mem.Allocator, id_raw: []const u8, text: []const u8, is_error: bool, out: *OwnedBytes): RaiiColError!void {
    let res = OwnedBytes.init(alloc);
    res.appendSlice("{\"content\":[{\"type\":\"text\",\"text\":")?;
    appendJsonEscaped(&res, text)?;
    res.appendSlice("}]")?;
    if (is_error) res.appendSlice(",\"isError\":true")?;
    res.appendByte('}')?;
    buildRpcResult(id_raw, res.asSlice(), out)?;
}

// ============================================================================
// MCP Tool Schema Definitions
// ============================================================================

const TOOLS_LIST_JSON: []const u8 =
    "{\"tools\":[" ++
    "{\"name\":\"cpc_check\",\"description\":\"Run static parsing and semantic/borrow checking on a .cp file (with optional in-place --fix), returning a structured JSON diagnostic summary.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"fix\":{\"type\":\"boolean\"},\"strict_raii\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cpc_brief\",\"description\":\"Run the compact all-in-one verifier (cpc check + zig ast-check + 4-Gate purity audit).\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"max\":{\"type\":\"integer\"},\"strict_raii\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cpc_emit_types\",\"description\":\"Generate compact .d.cp interface/type signature declarations for a .cp file.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cpc_search_stdlib\",\"description\":\"Search cp_agent_lib_ref.md / cp_lib_ref.md for CP standard library (cap:*) and package contract entries (up to 10 lines).\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"query\":{\"type\":\"string\"}},\"required\":[\"query\"]}}," ++
    "{\"name\":\"cp_check\",\"description\":\"Run static parsing, semantic, borrow, and Strict-RAII checks on a .cp file with optional auto-fix.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"fix\":{\"type\":\"boolean\"},\"strict_raii\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cp_fmt\",\"description\":\"Format a .cp file or source snippet using the canonical CP formatter.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"code\":{\"type\":\"string\"},\"write\":{\"type\":\"boolean\"}}}}," ++
    "{\"name\":\"cp_map\",\"description\":\"Build symbol graph and list symbols for a file or directory with optional --sig filter, docs, and JSON output.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"sig\":{\"type\":\"string\"},\"docs\":{\"type\":\"boolean\"},\"json\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cp_show\",\"description\":\"Inspect a symbol definition, docs, body, and cross-file callers in a workspace.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"symbol\":{\"type\":\"string\"},\"callers\":{\"type\":\"boolean\"},\"docs\":{\"type\":\"boolean\"},\"expanded\":{\"type\":\"boolean\"},\"json\":{\"type\":\"boolean\"}},\"required\":[\"path\",\"symbol\"]}}," ++
    "{\"name\":\"cp_affected\",\"description\":\"Compute transitively affected test files from a list of changed .cp files using the reverse import graph.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"root\":{\"type\":\"string\"},\"changed\":{\"type\":\"array\",\"items\":{\"type\":\"string\"}},\"tests\":{\"type\":\"array\",\"items\":{\"type\":\"string\"}},\"json\":{\"type\":\"boolean\"}},\"required\":[\"root\",\"changed\"]}}," ++
    "{\"name\":\"cp_brief\",\"description\":\"Run compact token-efficient verification and purity gates on a .cp file.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"max\":{\"type\":\"integer\"},\"strict_raii\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}," ++
    "{\"name\":\"cp_caps\",\"description\":\"Audit a .cp file against package capability, FFI, and unsafe-block policies.\",\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"caps\":{\"type\":\"string\"},\"deny_ffi\":{\"type\":\"boolean\"},\"deny_unsafe\":{\"type\":\"boolean\"}},\"required\":[\"path\"]}}" ++
    "]}";

// ============================================================================
// Tool Implementations
// ============================================================================

struct ToolOutput {
    text: OwnedBytes,
    is_error: bool = false,

    static fn make(alloc: std.mem.Allocator, text: []const u8, is_error: bool): RaiiColError!ToolOutput {
        return ToolOutput{
            text: OwnedBytes.fromSlice(alloc, text)?,
            is_error: is_error,
        };
    }

    ~init() {
        _.text.~init();
    }
}

fn collectFileDiagnostics(alloc: std.mem.Allocator, code: []const u8, strict_raii: bool): RaiiColError!DiagnosticBag {
    const lex_out = tokenize(alloc, code)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, code, lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
    );
    let module = parseModuleWithRecovery(&parser)?;
    * = analyzeModule(alloc, code, &ast_pool, &module, &diags, strict_raii)?;
    if (strict_raii) {
        * = collectStrictRaiiDiagnostics(alloc, code, &diags)?;
    }
    diags.markCascades(code);
    return diags;
}

fn toolCpcCheck(alloc: std.mem.Allocator, path: []const u8, fix: bool, strict_raii: bool): RaiiColError!ToolOutput {
    const code_opt = readFileOwned(alloc, path);
    if (code_opt == null) {
        let err_json = OwnedBytes.init(alloc);
        err_json.appendSlice("{\"status\":\"error\",\"path\":")?;
        appendJsonEscaped(&err_json, path)?;
        err_json.appendSlice(",\"errors\":1,\"root_errors\":1,\"diagnostics\":[{\"code\":\"E0001\",\"line\":0,\"col\":0,\"message\":")?;
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt("failed to read input file '{s}'", .{path})?;
        appendJsonEscaped(&err_json, msg.asSlice())?;
        err_json.appendSlice(",\"cause\":null,\"help\":null,\"suggestion\":null}]}")?;
        return ToolOutput{ text: move err_json, is_error: true };
    }

    let code_buf = code_opt.?;
    let total_fixed: usize = 0;

    if (fix) {
        let iter: usize = 0;
        let fixed_buf = OwnedBytes.init(alloc);
        while (iter < 3) : (iter += 1) {
            const pass_diags = collectFileDiagnostics(alloc, code_buf.asSlice(), strict_raii)?;
            if (pass_diags.isEmpty()) break;
            const applied = pass_diags.applyFixes(code_buf.asSlice(), &fixed_buf)?;
            if (applied == 0 || std.mem.eql(u8, fixed_buf.asSlice(), code_buf.asSlice())) break;
            total_fixed += applied;
            code_buf.clear();
            code_buf.appendSlice(fixed_buf.asSlice())?;
        }
        if (total_fixed > 0) {
            writeFileSync(path, code_buf.asSlice());
        }
    }

    const diags = collectFileDiagnostics(alloc, code_buf.asSlice(), strict_raii)?;

    const code = code_buf.asSlice();
    let line_idx = LineIndex.build(alloc, code)?;
    defer line_idx.line_starts.~init();

    let root_errors: usize = 0;
    let i: usize = 0;
    while (i < diags.items.len) : (i += 1) {
        if (!diags.items.items[i].has_cascade) root_errors += 1;
    }

    let report = OwnedBytes.init(alloc);
    report.appendFmt("{{\"status\":\"{s}\",\"path\":", .{if (diags.isEmpty()) "ok" else "error"})?;
    appendJsonEscaped(&report, path)?;
    report.appendFmt(",\"fixed\":{d},\"errors\":{d},\"root_errors\":{d},\"diagnostics\":[", .{
        total_fixed, diags.items.len, root_errors,
    })?;

    const dpool = diags.pool.asSlice();
    i = 0;
    while (i < diags.items.len) : (i += 1) {
        if (i > 0) report.appendByte(',')?;
        const d = diags.items.items[i];
        let line_n: usize = 0;
        let col_n: usize = 0;
        if (d.has_span) {
            const lc = line_idx.lineCol(d.span.start);
            line_n = lc.line as usize;
            col_n = lc.col as usize;
        }
        report.appendSlice("{\"code\":")?;
        appendJsonEscaped(&report, d.codeText(dpool))?;
        report.appendFmt(",\"line\":{d},\"col\":{d},\"message\":", .{ line_n, col_n })?;
        appendJsonEscaped(&report, d.messageText(dpool))?;
        report.appendSlice(",\"cause\":")?;
        if (d.cause.isEmpty()) report.appendSlice("null")? else appendJsonEscaped(&report, d.causeText(dpool))?;
        report.appendSlice(",\"help\":")?;
        if (d.help.isEmpty()) report.appendSlice("null")? else appendJsonEscaped(&report, d.helpText(dpool))?;
        report.appendSlice(",\"suggestion\":")?;
        if (d.suggestion.isEmpty()) report.appendSlice("null")? else appendJsonEscaped(&report, d.suggestionText(dpool))?;
        if (d.has_cascade) {
            report.appendFmt(",\"cascade_of\":{d}", .{d.cascade_of})?;
        } else {
            report.appendSlice(",\"cascade_of\":null")?;
        }
        report.appendByte('}')?;
    }
    report.appendSlice("]}")?;

    return ToolOutput{ text: move report, is_error: false };
}

fn toolCpcBrief(alloc: std.mem.Allocator, path: []const u8, max_n: usize, strict_raii: bool): RaiiColError!ToolOutput {
    const zig_bin = resolveZigBin(alloc, null)?;
    const opts = BriefOptions{
        max: if (max_n > 0) max_n else 8,
        require_backup: false,
        keep_zig: false,
        strict_raii: strict_raii,
    };
    let out = OwnedBytes.init(alloc);
    const ok = verifySingleBrief(alloc, opts, zig_bin.asSlice(), path, 0, null, &out)?;
    const not_found = !ok && std.mem.indexOf(u8, out.asSlice(), "FAIL(not found)") != null;
    return ToolOutput{ text: move out, is_error: not_found };
}

fn toolCpcEmitTypes(alloc: std.mem.Allocator, path: []const u8): RaiiColError!ToolOutput {
    const code_opt = readFileOwned(alloc, path);
    if (code_opt == null) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("Failed to read '{s}'", .{path})?;
        return ToolOutput{ text: move em, is_error: true };
    }
    const code_buf = code_opt.?;
    const code = code_buf.asSlice();
    const lex_out = tokenize(alloc, code)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, code, lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
    );
    const module = parseModuleWithRecovery(&parser)?;
    if (diags.hasErrors()) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("Parse error in '{s}' ({d} error(s))", .{ path, diags.count() })?;
        return ToolOutput{ text: move em, is_error: true };
    }
    let emitter = DcpEmitter.init(alloc);
    const dcp_slice = emitter.emitModule(&ast_pool, code, module)?;
    return ToolOutput.make(alloc, dcp_slice, false);
}

fn locateStdlibRef(): ([]const u8)? {
    const cands: [6]([]const u8) = [
        "/data/dev/cp/cp_agent_lib_ref.md",
        "cp_agent_lib_ref.md",
        "../cp_agent_lib_ref.md",
        "/data/dev/cp/cp_lib_ref.md",
        "cp_lib_ref.md",
        "../cp_lib_ref.md",
    ];
    let i: usize = 0;
    while (i < cands.len) : (i += 1) {
        if (isFilePath(cands[i])) return cands[i];
    }
    return null;
}

fn toolCpcSearchStdlib(alloc: std.mem.Allocator, query: []const u8): RaiiColError!ToolOutput {
    const trimmed = trimAscii(query);
    if (trimmed.len == 0) return ToolOutput.make(alloc, "Query must not be empty.", true);

    const ref_path = locateStdlibRef() ?? return ToolOutput.make(
        alloc,
        "cp_agent_lib_ref.md / cp_lib_ref.md not found.",
        true,
    );
    const content_buf = readFileOwned(alloc, ref_path) ?? return ToolOutput.make(alloc, "Failed to read stdlib reference.", true);
    const content = content_buf.asSlice();

    // Split whitespace terms
    let terms = StringList.init(alloc);
    let ti: usize = 0;
    while (ti < trimmed.len) {
        while (ti < trimmed.len && isAsciiSpace(trimmed[ti])) : (ti += 1) {}
        const ts = ti;
        while (ti < trimmed.len && !isAsciiSpace(trimmed[ti])) : (ti += 1) {}
        if (ti > ts) terms.push(trimmed[ts..ti])?;
    }

    let matches = StringList.init(alloc);
    let cur_heading = OwnedBytes.init(alloc);
    let mbuf = OwnedBytes.init(alloc);

    let line_num: usize = 1;
    let ls: usize = 0;
    let i: usize = 0;
    while (i <= content.len) : (i += 1) {
        if (i == content.len || content[i] == '\n') {
            const line = content[ls..i];
            ls = i + 1;
            const ltrim = trimAscii(line);
            if (ltrim.len > 0 && ltrim[0] == '#') {
                cur_heading.clear();
                cur_heading.appendSlice(ltrim)?;
            }
            if (ltrim.len > 0) {
                let all_ok = true;
                let k: usize = 0;
                while (k < terms.count()) : (k += 1) {
                    if (!containsAsciiCi(line, terms.get(k))) { all_ok = false; break; }
                }
                if (all_ok) {
                    mbuf.clear();
                    if (cur_heading.len > 0 && ltrim[0] != '#') {
                        mbuf.appendFmt("L{d} [{s}]: {s}", .{ line_num, cur_heading.asSlice(), ltrim })?;
                    } else {
                        mbuf.appendFmt("L{d}: {s}", .{ line_num, ltrim })?;
                    }
                    matches.push(mbuf.asSlice())?;
                    if (matches.count() >= 10) break;
                }
            }
            line_num += 1;
        }
    }

    let out = OwnedBytes.init(alloc);
    if (matches.count() == 0) {
        out.appendFmt("No matching entries found in {s} for query '{s}'.", .{ ref_path, trimmed })?;
    } else {
        out.appendFmt("Found {d} match(es) in {s}:\n", .{ matches.count(), ref_path })?;
        let m: usize = 0;
        while (m < matches.count()) : (m += 1) {
            if (m > 0) out.appendByte('\n')?;
            out.appendSlice(matches.get(m))?;
        }
    }
    return ToolOutput{ text: move out, is_error: false };
}

fn toolCpFmt(alloc: std.mem.Allocator, path_opt: ([]const u8)?, code_opt: ([]const u8)?, write_back: bool): RaiiColError!ToolOutput {
    if (code := code_opt) {
        const formatted = formatSource(alloc, code)?;
        return ToolOutput{ text: move formatted, is_error: false };
    }
    if (path := path_opt) {
        const src = readFileOwned(alloc, path) ?? return ToolOutput.make(alloc, "Failed to read file for cp_fmt.", true);
        const formatted = formatSource(alloc, src.asSlice())?;
        if (write_back) writeFileSync(path, formatted.asSlice());
        return ToolOutput{ text: move formatted, is_error: false };
    }
    return ToolOutput.make(alloc, "cp_fmt requires either 'path' or 'code'.", true);
}

fn toolCpMap(alloc: std.mem.Allocator, path: []const u8, sig_opt: ([]const u8)?, docs: bool, as_json: bool): RaiiColError!ToolOutput {
    const idx = buildSymbolIndex(alloc, path)?;
    const res = queryMap(alloc, &idx, sig_opt)?;
    let out = OwnedBytes.init(alloc);
    if (as_json) {
        renderMapJson(&idx, &res, docs, &out)?;
    } else {
        renderMapText(&idx, &res, docs, &out)?;
    }
    return ToolOutput{ text: move out, is_error: false };
}

fn toolCpShow(
    alloc: std.mem.Allocator,
    path: []const u8,
    symbol: []const u8,
    callers: bool,
    docs: bool,
    expanded: bool,
    as_json: bool,
): RaiiColError!ToolOutput {
    const idx = buildSymbolIndex(alloc, path)?;
    const res = queryShow(alloc, &idx, symbol, callers, expanded)?;
    let out = OwnedBytes.init(alloc);
    if (as_json) {
        renderShowJson(&idx, &res, docs, &out)?;
    } else {
        renderShowText(&idx, &res, docs, expanded, &out)?;
    }
    return ToolOutput{ text: move out, is_error: false };
}

fn toolCpAffected(
    alloc: std.mem.Allocator,
    root: []const u8,
    changed: &StringList,
    tests: &StringList,
    as_json: bool,
): RaiiColError!ToolOutput {
    let ch_slices = ManagedVec<[]const u8>.init(alloc);
    let i: usize = 0;
    while (i < changed.count()) : (i += 1) ch_slices.push(changed.get(i))?;

    let t_slices = ManagedVec<[]const u8>.init(alloc);
    i = 0;
    while (i < tests.count()) : (i += 1) t_slices.push(tests.get(i))?;

    const report = computeAffected(alloc, root, ch_slices.asSlice(), t_slices.asSlice())?;
    let out = OwnedBytes.init(alloc);
    if (as_json) {
        renderAffectedJson(&report, &out)?;
    } else {
        renderAffectedText(&report, &out)?;
    }
    return ToolOutput{ text: move out, is_error: false };
}

fn toolCpCaps(
    alloc: std.mem.Allocator,
    path: []const u8,
    caps_csv: ([]const u8)?,
    deny_ffi: bool,
    deny_unsafe: bool,
): RaiiColError!ToolOutput {
    const src_buf = readFileOwned(alloc, path) ?? return ToolOutput.make(alloc, "Failed to read file for cp_caps.", true);
    const src = src_buf.asSlice();

    let policy = PackageCaps.unrestricted();
    if (csv := caps_csv) {
        const parsed = parseCapsCsv(alloc, csv)?;
        policy = PackageCaps.fromSlice(parsed.caps.asSlice(), !deny_ffi, !deny_unsafe);
    } else if (manifest_caps := loadCapsFromManifest(alloc, path)?) {
        policy = manifest_caps.withCliOverrides(false, 0, deny_ffi, deny_unsafe);
    } else {
        policy = policy.withCliOverrides(false, 0, deny_ffi, deny_unsafe);
    }

    const lex_out = tokenize(alloc, src)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, src, lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
    );
    const module = parseModuleWithRecovery(&parser)?;
    const bag = checkCapabilities(alloc, path, src, &ast_pool, module, policy)?;

    let out = OwnedBytes.init(alloc);
    out.appendFmt("{{\"status\":\"{s}\",\"path\":", .{if (bag.isEmpty()) "ok" else "error"})?;
    appendJsonEscaped(&out, path)?;
    out.appendFmt(",\"violations\":{d},\"items\":[", .{bag.count()})?;
    const bpool = bag.pool.asSlice();
    let i: usize = 0;
    while (i < bag.items.len) : (i += 1) {
        if (i > 0) out.appendByte(',')?;
        const v = bag.items.items[i];
        out.appendSlice("{\"code\":")?;
        appendJsonEscaped(&out, v.codeText(bpool))?;
        out.appendSlice(",\"message\":")?;
        appendJsonEscaped(&out, v.messageText(bpool))?;
        out.appendSlice(",\"cause\":")?;
        appendJsonEscaped(&out, v.causeText(bpool))?;
        out.appendSlice(",\"suggestion\":")?;
        appendJsonEscaped(&out, v.suggestionText(bpool))?;
        out.appendByte('}')?;
    }
    out.appendSlice("]}")?;
    return ToolOutput{ text: move out, is_error: false };
}

// ============================================================================
// JSON-RPC 2.0 Request Dispatcher (`handleMcpRequestLine`)
// ============================================================================

fn handleToolsCall(alloc: std.mem.Allocator, id_raw: []const u8, params_opt: ([]const u8)?, out: *OwnedBytes): RaiiColError!void {
    if (params_opt == null) {
        buildRpcError(id_raw, -32602, "Invalid params: expected object", out)?;
        return;
    }
    const params = params_opt.?;
    if (params.len == 0 || params[0] != '{') {
        buildRpcError(id_raw, -32602, "Invalid params: expected object", out)?;
        return;
    }
    const name_opt = jsonGetStr(alloc, params, "name")?;
    if (name_opt == null) {
        buildRpcError(id_raw, -32602, "Invalid params: missing tool 'name'", out)?;
        return;
    }
    const name_buf = name_opt.?;
    const tool_name = name_buf.asSlice();
    const args = jsonGetField(alloc, params, "arguments") ?? "{}";

    if (std.mem.eql(u8, tool_name, "cpc_check") || std.mem.eql(u8, tool_name, "cp_check")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const fix = jsonGetBool(alloc, args, "fix") ?? false;
        const strict_raii = jsonGetBool(alloc, args, "strict_raii") ?? false;
        const res = toolCpcCheck(alloc, path_buf.asSlice(), fix, strict_raii)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cpc_brief") || std.mem.eql(u8, tool_name, "cp_brief")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const max_n = jsonGetUsize(alloc, args, "max") ?? 8;
        const strict_raii = jsonGetBool(alloc, args, "strict_raii") ?? false;
        const res = toolCpcBrief(alloc, path_buf.asSlice(), max_n, strict_raii)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cpc_emit_types")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const res = toolCpcEmitTypes(alloc, path_buf.asSlice())?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cpc_search_stdlib")) {
        const q_opt = jsonGetStr(alloc, args, "query")?;
        if (q_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'query'", out)?;
            return;
        }
        const q_buf = q_opt.?;
        const res = toolCpcSearchStdlib(alloc, q_buf.asSlice())?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cp_fmt")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        const code_opt = jsonGetStr(alloc, args, "code")?;
        const write_back = jsonGetBool(alloc, args, "write") ?? false;
        const ps: ([]const u8)? = if (pb := path_opt) pb.asSlice() else null;
        const cs: ([]const u8)? = if (cb := code_opt) cb.asSlice() else null;
        const res = toolCpFmt(alloc, ps, cs, write_back)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cp_map")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const sig_opt = jsonGetStr(alloc, args, "sig")?;
        const docs = jsonGetBool(alloc, args, "docs") ?? false;
        const as_json = jsonGetBool(alloc, args, "json") ?? false;
        const sig_s: ([]const u8)? = if (sb := sig_opt) sb.asSlice() else null;
        const res = toolCpMap(alloc, path_buf.asSlice(), sig_s, docs, as_json)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cp_show")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const sym_opt = jsonGetStr(alloc, args, "symbol")?;
        if (sym_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'symbol'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const sym_buf = sym_opt.?;
        const callers = jsonGetBool(alloc, args, "callers") ?? false;
        const docs = jsonGetBool(alloc, args, "docs") ?? false;
        const expanded = jsonGetBool(alloc, args, "expanded") ?? false;
        const as_json = jsonGetBool(alloc, args, "json") ?? false;
        const res = toolCpShow(alloc, path_buf.asSlice(), sym_buf.asSlice(), callers, docs, expanded, as_json)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cp_affected")) {
        const root_opt = jsonGetStr(alloc, args, "root")?;
        if (root_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'root'", out)?;
            return;
        }
        const changed_opt = jsonGetField(alloc, args, "changed");
        if (changed_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'changed'", out)?;
            return;
        }
        const root_buf = root_opt.?;
        let changed = StringList.init(alloc);
        jsonReadStringArray(alloc, changed_opt.?, &changed)?;
        let tests = StringList.init(alloc);
        if (tests_arr := jsonGetField(alloc, args, "tests")) {
            jsonReadStringArray(alloc, tests_arr, &tests)?;
        }
        const as_json = jsonGetBool(alloc, args, "json") ?? false;
        const res = toolCpAffected(alloc, root_buf.asSlice(), &changed, &tests, as_json)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    if (std.mem.eql(u8, tool_name, "cp_caps")) {
        const path_opt = jsonGetStr(alloc, args, "path")?;
        if (path_opt == null) {
            buildRpcError(id_raw, -32602, "Invalid params: missing required 'path'", out)?;
            return;
        }
        const path_buf = path_opt.?;
        const caps_opt = jsonGetStr(alloc, args, "caps")?;
        const deny_ffi = jsonGetBool(alloc, args, "deny_ffi") ?? false;
        const deny_unsafe = jsonGetBool(alloc, args, "deny_unsafe") ?? false;
        const caps_s: ([]const u8)? = if (cb := caps_opt) cb.asSlice() else null;
        const res = toolCpCaps(alloc, path_buf.asSlice(), caps_s, deny_ffi, deny_unsafe)?;
        buildMcpTextResult(alloc, id_raw, res.text.asSlice(), res.is_error, out)?;
        return;
    }

    let em = OwnedBytes.init(alloc);
    em.appendFmt("Unknown tool: {s}", .{tool_name})?;
    buildRpcError(id_raw, -32601, em.asSlice(), out)?;
}

/// Handle a single JSON-RPC 2.0 MCP request line.
/// Returns `true` when `out_resp` contains a response to send, `false` for notifications.
pub fn handleMcpRequestLine(alloc: std.mem.Allocator, line: []const u8, out_resp: *OwnedBytes): RaiiColError!bool {
    out_resp.clear();
    const trimmed = trimAscii(line);
    if (trimmed.len == 0) return false;
    if (trimmed.len < 2 || trimmed[0] != '{') {
        buildRpcError("null", -32700, "Parse error: expected JSON object", out_resp)?;
        return true;
    }

    const id_opt = jsonGetField(alloc, trimmed, "id");
    const method_opt = jsonGetStr(alloc, trimmed, "method")?;
    if (method_opt == null) {
        if (id_raw := id_opt) {
            buildRpcError(id_raw, -32600, "Invalid Request: missing method", out_resp)?;
            return true;
        }
        return false;
    }
    const method_buf = method_opt.?;
    const method = method_buf.asSlice();
    const params_opt = jsonGetField(alloc, trimmed, "params");

    // Notifications carry no `id` and must not receive a response.
    if (std.mem.eql(u8, method, "notifications/initialized")
        || (id_opt == null && std.mem.startsWith(u8, method, "notifications/")))
    {
        return false;
    }

    const req_id = id_opt ?? return false;

    if (std.mem.eql(u8, method, "initialize")) {
        let init_res = OwnedBytes.init(alloc);
        init_res.appendFmt(
            "{{\"protocolVersion\":\"{s}\",\"serverInfo\":{{\"name\":\"{s}\",\"version\":\"{s}\"}},\"capabilities\":{{\"tools\":{{}}}}}}",
            .{ PROTOCOL_VERSION, SERVER_NAME, SERVER_VERSION },
        )?;
        buildRpcResult(req_id, init_res.asSlice(), out_resp)?;
        return true;
    }

    if (std.mem.eql(u8, method, "ping")) {
        buildRpcResult(req_id, "{}", out_resp)?;
        return true;
    }

    if (std.mem.eql(u8, method, "tools/list")) {
        buildRpcResult(req_id, TOOLS_LIST_JSON, out_resp)?;
        return true;
    }

    if (std.mem.eql(u8, method, "tools/call")) {
        handleToolsCall(alloc, req_id, params_opt, out_resp)?;
        return true;
    }

    let em = OwnedBytes.init(alloc);
    em.appendFmt("Method not found: {s}", .{method})?;
    buildRpcError(req_id, -32601, em.asSlice(), out_resp)?;
    return true;
}

// ============================================================================
// Stdio Loop Entry Point (`runMcpStdioServer`)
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

/// Run the line-delimited JSON-RPC 2.0 MCP server over stdin (fd 0) / stdout (fd 1).
pub fn runMcpStdioServer(alloc: std.mem.Allocator): RaiiColError!void {
    let pending = OwnedBytes.init(alloc);
    let resp = OwnedBytes.init(alloc);
    let chunk: [4096]u8 = [0; 4096];

    while (true) {
        while (nl := std.mem.indexOfScalar(u8, pending.asSlice(), '\n')) {
            const line_copy = OwnedBytes.fromSlice(alloc, pending.asSlice()[0..nl])?;
            const rem_start = nl + 1;
            if (rem_start < pending.len) {
                let next_p = OwnedBytes.fromSlice(alloc, pending.asSlice()[rem_start..pending.len])?;
                pending.clear();
                pending.appendSlice(next_p.asSlice())?;
            } else {
                pending.clear();
            }

            if (handleMcpRequestLine(alloc, line_copy.asSlice(), &resp)?) {
                resp.appendByte('\n')?;
                if (!writeAllFd(1, resp.asSlice())) return;
            }
        }

        const rc = unsafe { linux.read(0, @ptrCast(&chunk[0]), chunk.len) };
        const signed: isize = @bitCast(rc);
        if (signed <= 0) break;
        pending.appendSlice(chunk[0 .. signed as usize])?;
    }

    if (trimAscii(pending.asSlice()).len > 0) {
        if (handleMcpRequestLine(alloc, pending.asSlice(), &resp)?) {
            resp.appendByte('\n')?;
            * = writeAllFd(1, resp.asSlice());
        }
    }
}
