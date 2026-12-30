// cpc_cp/src/diagnostic.cp
// 1:1 lossless port of cpc/src/diagnostic.rs:
// AI-First 3-part diagnostics, cascade folding, --brief grouping, --json output, and --fix patching.

import std from "std";
import { ManagedVec, OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, LineCol, LineIndex } from "./span.cp";

pub enum Severity {
    Error,
    Warning,
    Info,

    pub fn label(): []const u8 {
        return match (_) {
            Severity.Error => "error",
            Severity.Warning => "warning",
            Severity.Info => "info",
        };
    }
}

/// Compact POD slice handle into a contiguous `OwnedBytes` string pool.
pub struct StrSlice {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(pool: []const u8): []const u8 {
        if (_.len == 0) return &.{};
        const s = _.start as usize;
        const e = s + (_.len as usize);
        if (s <= pool.len && e <= pool.len) {
            return pool[s..e];
        }
        return &.{};
    }
}

/// Machine-applicable text edit (1:1 parity with Rust `DiagnosticEdit`).
pub struct FixEdit {
    pub span_start: u32 = 0,
    pub span_end: u32 = 0,
    pub offset: u32 = 0,
    pub delete_len: u32 = 0,
    pub rep: StrSlice = StrSlice{},

    pub static fn create(
        pool: *OwnedBytes,
        span_start: u32,
        span_end: u32,
        replacement: []const u8,
    ): RaiiColError!FixEdit {
        const rep = internInto(pool, replacement)?;
        const del_len: u32 = if (span_end >= span_start) (span_end - span_start) else 0;
        return FixEdit{
            span_start: span_start,
            span_end: span_end,
            offset: span_start,
            delete_len: del_len,
            rep: rep,
        };
    }

    pub fn replacementText(pool: []const u8): []const u8 {
        return _.rep.slice(pool);
    }
}

/// Compact POD diagnostic record whose strings and explicit edits live in `DiagnosticBag`.
pub struct Diagnostic {
    pub code: StrSlice = StrSlice{},
    pub severity: Severity = Severity.Error,
    pub message: StrSlice = StrSlice{},
    pub has_span: bool = false,
    pub span: Span = Span.empty(),
    pub cause: StrSlice = StrSlice{},
    pub help: StrSlice = StrSlice{},
    pub suggestion: StrSlice = StrSlice{},
    pub has_cascade: bool = false,
    pub cascade_of: u32 = 0,
    pub edit_start: u32 = 0,
    pub edit_len: u32 = 0,

    pub fn codeText(pool: []const u8): []const u8 { return _.code.slice(pool); }
    pub fn messageText(pool: []const u8): []const u8 { return _.message.slice(pool); }
    pub fn causeText(pool: []const u8): []const u8 { return _.cause.slice(pool); }
    pub fn helpText(pool: []const u8): []const u8 { return _.help.slice(pool); }
    pub fn suggestionText(pool: []const u8): []const u8 { return _.suggestion.slice(pool); }
}

pub struct ConditionRange {
    pub start: usize = 0,
    pub end: usize = 0,
}

pub struct LineInfo {
    pub line_idx: usize = 0,
    pub col_idx: usize = 0,
    pub line_text: []const u8 = &.{},
}

struct BriefGroupData {
    code: StrSlice = StrSlice{},
    count: u32 = 0,
    message: StrSlice = StrSlice{},
    help: StrSlice = StrSlice{},
    suggestion: StrSlice = StrSlice{},
    lines_start: u32 = 0,
    lines_len: u32 = 0,
    fixable_count: u32 = 0,
}

struct BriefSummary {
    total_errors: usize = 0,
    root_errors: usize = 0,
    cascades_hidden: usize = 0,
    fixable: usize = 0,
}

fn internInto(pool: *OwnedBytes, text: []const u8): RaiiColError!StrSlice {
    if (text.len == 0) {
        return StrSlice{ start: 0, len: 0 };
    }
    const start = pool.len as u32;
    pool.appendSlice(text)?;
    return StrSlice{
        start: start,
        len: text.len as u32,
    };
}

fn isIdentByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn trimAsciiEnd(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[0..end];
}

fn trimPrefix(s: []const u8, prefix: []const u8): []const u8 {
    if (std.mem.startsWith(u8, s, prefix)) {
        return s[prefix.len..];
    }
    return s;
}

fn extractSingleQuotedNth(s: []const u8, target_idx: usize): ([]const u8)? {
    let part_idx: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= s.len) : (i += 1) {
        if (i == s.len || s[i] == '\'') {
            if (part_idx == target_idx) {
                return s[start..i];
            }
            part_idx += 1;
            start = i + 1;
        }
    }
    return null;
}

fn extractAfterMarkerQuote(s: []const u8, marker: []const u8): ([]const u8)? {
    if (pos := std.mem.indexOf(u8, s, marker)) {
        const rest = s[pos + marker.len ..];
        if (q := std.mem.indexOfScalar(u8, rest, '\'')) {
            return rest[0..q];
        }
        return rest;
    }
    return null;
}

pub fn findConditionRange(code: []const u8, span_start: usize): ConditionRange {
    const start = if (span_start < code.len) span_start else code.len;
    let paren_depth: usize = 0;
    let bracket_depth: usize = 0;
    let in_str: u8 = 0;
    let escape: bool = false;
    let raw_end: usize = code.len;

    let i: usize = start;
    while (i < code.len) : (i += 1) {
        const ch = code[i];
        if (escape) { escape = false; continue; }
        if (ch == '\\') { escape = true; continue; }
        if (in_str != 0) {
            if (ch == in_str) in_str = 0;
            continue;
        }
        if (ch == '"' || ch == '\'' || ch == '`') { in_str = ch; continue; }
        if (ch == '(') { paren_depth += 1; }
        else if (ch == ')') { if (paren_depth > 0) paren_depth -= 1; }
        else if (ch == '[') { bracket_depth += 1; }
        else if (ch == ']') { if (bracket_depth > 0) bracket_depth -= 1; }
        else if ((ch == '{' || ch == '\n' || ch == ';') && paren_depth == 0 && bracket_depth == 0) {
            raw_end = i;
            break;
        }
    }

    const cond_end = start + trimAsciiEnd(code[start..raw_end]).len;
    return ConditionRange{ start: start, end: if (cond_end >= start) cond_end else start };
}

pub fn findLineAndCol(code: []const u8, offset: usize): LineInfo {
    const off = if (offset < code.len) offset else code.len;
    let line_idx: usize = 0;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i < off) : (i += 1) {
        if (code[i] == '\n') { line_idx += 1; line_start = i + 1; }
    }
    let line_end: usize = code.len;
    let j: usize = line_start;
    while (j < code.len) : (j += 1) {
        if (code[j] == '\n') { line_end = j; break; }
    }
    return LineInfo{ line_idx: line_idx, col_idx: off - line_start, line_text: code[line_start..line_end] };
}

fn decodeUtf8ToVec(s: []const u8, out: *ManagedVec<u21>): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        const end = if (i + seq_len <= s.len) (i + seq_len) else s.len;
        const fallback: u21 = s[i];
        const cp: u21 = std.unicode.utf8Decode(s[i..end]) catch fallback;
        out.push(cp)?;
        i = end;
    }
}

pub fn levenshteinDistance(alloc: std.mem.Allocator, a: []const u8, b: []const u8): RaiiColError!usize {
    let a_cps = ManagedVec<u21>.init(alloc);
    let b_cps = ManagedVec<u21>.init(alloc);
    decodeUtf8ToVec(a, &a_cps)?;
    decodeUtf8ToVec(b, &b_cps)?;

    const len_b = b_cps.len;
    let prev = ManagedVec<usize>.init(alloc);
    let curr = ManagedVec<usize>.init(alloc);
    let k: usize = 0;
    while (k <= len_b) : (k += 1) {
        prev.push(k)?;
        curr.push(0)?;
    }

    let i: usize = 0;
    while (i < a_cps.len) : (i += 1) {
        curr.items[0] = i + 1;
        let j: usize = 0;
        while (j < len_b) : (j += 1) {
            const cost: usize = if (a_cps.items[i] == b_cps.items[j]) 0 else 1;
            const ins = curr.items[j] + 1;
            const del = prev.items[j + 1] + 1;
            const sub = prev.items[j] + cost;
            let best = if (ins < del) ins else del;
            if (sub < best) best = sub;
            curr.items[j + 1] = best;
        }
        let c: usize = 0;
        while (c <= len_b) : (c += 1) {
            prev.items[c] = curr.items[c];
        }
    }
    return prev.items[len_b];
}

pub fn findClosestMatch(
    alloc: std.mem.Allocator,
    target: []const u8,
    candidates: []const ([]const u8),
    max_dist: usize,
): RaiiColError!([]const u8)? {
    let best: ([]const u8)? = null;
    let best_dist: usize = max_dist + 1;
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        const cand = candidates[i];
        const dist = levenshteinDistance(alloc, target, cand)?;
        if (dist <= max_dist && dist < best_dist) {
            best = cand;
            best_dist = dist;
        }
    }
    return best;
}

pub fn findStandardBuiltinImport(symbol: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, symbol, "print") || std.mem.eql(u8, symbol, "println") || std.mem.eql(u8, symbol, "read_line")) {
        return "cap:io";
    }
    if (std.mem.eql(u8, symbol, "fs") || std.mem.eql(u8, symbol, "File")) {
        return "cap:fs";
    }
    if (std.mem.eql(u8, symbol, "json") || std.mem.eql(u8, symbol, "Json")) {
        return "cap:json";
    }
    if (std.mem.eql(u8, symbol, "actor") || std.mem.eql(u8, symbol, "spawn") || std.mem.eql(u8, symbol, "join")) {
        return "cap:actor";
    }
    if (std.mem.eql(u8, symbol, "SharedTensor")) {
        return "cap:mem";
    }
    if (std.mem.eql(u8, symbol, "Socket") || std.mem.eql(u8, symbol, "TcpServer")) {
        return "cap:net";
    }
    if (std.mem.eql(u8, symbol, "HttpServer") || std.mem.eql(u8, symbol, "HttpRequest") || std.mem.eql(u8, symbol, "HttpResponse")) {
        return "cap:http";
    }
    return null;
}

pub fn findIdentOccurrence(code: []const u8, target: []const u8): usize? {
    if (target.len == 0) return null;
    const check_bounds = isIdentByte(target[0]) && isIdentByte(target[target.len - 1]);
    if (check_bounds) {
        let offset: usize = 0;
        while (offset < code.len) {
            if (rel := std.mem.indexOf(u8, code[offset..], target)) {
                const pos = offset + rel;
                const left_ok = pos == 0 || !isIdentByte(code[pos - 1]);
                const right_pos = pos + target.len;
                const right_ok = right_pos >= code.len || !isIdentByte(code[right_pos]);
                if (left_ok && right_ok) {
                    return pos;
                }
                offset = pos + 1;
            } else {
                break;
            }
        }
    }
    return std.mem.indexOf(u8, code, target);
}

pub fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): RaiiColError!void {
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '"') {
            out.appendSlice("\\\"")?;
        } else if (b == '\\') {
            out.appendSlice("\\\\")?;
        } else if (b == '\n') {
            out.appendSlice("\\n")?;
        } else if (b == '\r') {
            out.appendSlice("\\r")?;
        } else if (b == '\t') {
            out.appendSlice("\\t")?;
        } else if (b < 0x20) {
            out.appendFmt("\\u{x:0>4}", .{b})?;
        } else {
            out.appendByte(b)?;
        }
    }
    out.appendByte('"')?;
}

fn appendOptJsonString(out: *OwnedBytes, s: StrSlice, pool: []const u8): RaiiColError!void {
    if (s.isEmpty()) {
        out.appendSlice("null")?;
    } else {
        appendJsonEscaped(out, s.slice(pool))?;
    }
}

fn appendEditJson(out: *OwnedBytes, ed: FixEdit, pool: []const u8): RaiiColError!void {
    out.appendFmt("{{\"span_start\":{d},\"span_end\":{d},\"replacement\":", .{ ed.span_start, ed.span_end })?;
    appendJsonEscaped(out, ed.replacementText(pool))?;
    out.appendFmt(",\"offset\":{d},\"delete_len\":{d},\"insert\":", .{ ed.offset, ed.delete_len })?;
    appendJsonEscaped(out, ed.replacementText(pool))?;
    out.appendByte('}')?;
}

fn appendLinePadded4(out: *OwnedBytes, line_num: u32): RaiiColError!void {
    if (line_num < 10) {
        out.appendFmt("   {d} | ", .{line_num})?;
    } else if (line_num < 100) {
        out.appendFmt("  {d} | ", .{line_num})?;
    } else if (line_num < 1000) {
        out.appendFmt(" {d} | ", .{line_num})?;
    } else {
        out.appendFmt("{d} | ", .{line_num})?;
    }
}

fn pushFixEdit(out_edits: *ManagedVec<FixEdit>, out_pool: *OwnedBytes, start: u32, end: u32, rep: []const u8): RaiiColError!void {
    out_edits.push(FixEdit.create(out_pool, start, end, rep)?)?;
}

fn repeatByte(out: *OwnedBytes, b: u8, count: usize): RaiiColError!void {
    let i: usize = 0;
    while (i < count) : (i += 1) { out.appendByte(b)?; }
}

/// Arena-backed diagnostic container owning all diagnostics, strings, and explicit fix edits.
pub struct DiagnosticBag {
    pub alloc: std.mem.Allocator,
    pub items: ManagedVec<Diagnostic>,
    pub edits: ManagedVec<FixEdit>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): DiagnosticBag {
        return DiagnosticBag{
            alloc: alloc,
            items: ManagedVec<Diagnostic>.init(alloc),
            edits: ManagedVec<FixEdit>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() { _.items.~init(); _.edits.~init(); _.pool.~init(); }

    pub fn count(): usize { return _.items.len; }
    pub fn isEmpty(): bool { return _.items.len == 0; }
    pub fn clear(*_) { _.items.clear(); _.edits.clear(); _.pool.clear(); }
    pub fn intern(*_, text: []const u8): RaiiColError!StrSlice { return internInto(&_.pool, text); }

    pub fn hasErrors(): bool {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.items.items[i].severity == Severity.Error) return true;
        }
        return false;
    }

    pub fn add(*_, code: []const u8, message: []const u8): RaiiColError!u32 {
        const code_s = internInto(&_.pool, code)?;
        const msg_s = internInto(&_.pool, message)?;
        const idx = _.items.len as u32;
        _.items.push(Diagnostic{ code: code_s, severity: Severity.Error, message: msg_s })?;
        return idx;
    }

    pub fn addWarning(*_, code: []const u8, message: []const u8): RaiiColError!u32 {
        const idx = _.add(code, message)?;
        _.items.items[idx as usize].severity = Severity.Warning;
        return idx;
    }

    pub fn setSpan(*_, idx: u32, span: Span) {
        if ((idx as usize) < _.items.len) { _.items.items[idx as usize].has_span = true; _.items.items[idx as usize].span = span; }
    }

    pub fn setSeverity(*_, idx: u32, severity: Severity) {
        if ((idx as usize) < _.items.len) _.items.items[idx as usize].severity = severity;
    }

    pub fn setCause(*_, idx: u32, cause: []const u8): RaiiColError!void {
        if ((idx as usize) < _.items.len) _.items.items[idx as usize].cause = internInto(&_.pool, cause)?;
    }

    pub fn setHelp(*_, idx: u32, help: []const u8): RaiiColError!void {
        if ((idx as usize) < _.items.len) _.items.items[idx as usize].help = internInto(&_.pool, help)?;
    }

    pub fn setSuggestion(*_, idx: u32, suggestion: []const u8): RaiiColError!void {
        if ((idx as usize) < _.items.len) _.items.items[idx as usize].suggestion = internInto(&_.pool, suggestion)?;
    }

    pub fn addEdit(*_, idx: u32, span_start: u32, span_end: u32, replacement: []const u8): RaiiColError!void {
        const i = idx as usize;
        if (i >= _.items.len) return;
        const ed = FixEdit.create(&_.pool, span_start, span_end, replacement)?;
        if (_.items.items[i].edit_len == 0) {
            _.items.items[i].edit_start = _.edits.len as u32;
        }
        _.edits.push(ed)?;
        _.items.items[i].edit_len += 1;
    }

    pub fn hasOverlappingSpan(span: Span): bool {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const d = _.items.items[i];
            if (d.has_span && d.span.start < span.end && span.start < d.span.end) {
                return true;
            }
        }
        return false;
    }

    /// Annotate cascade errors (`cascade_of`) caused by earlier parser recovery.
    pub fn markCascades(*_, source_code: ([]const u8)?) {
        let has_root: bool = false;
        let root_idx: u32 = 0;
        let root_line: usize = 1;
        const pool_slice = _.pool.asSlice();

        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const d = _.items.items[i];
            let line: usize = 1;
            if (code := source_code) {
                if (d.has_span) {
                    line = findLineAndCol(code, d.span.start as usize).line_idx + 1;
                }
            }
            const code_str = d.codeText(pool_slice);
            const is_generic_recovery = std.mem.eql(u8, code_str, "E0100") || std.mem.eql(u8, code_str, "E0111");
            const is_specific_syntax = std.mem.startsWith(u8, code_str, "E01") && !is_generic_recovery;

            if (is_specific_syntax) {
                has_root = true;
                root_idx = i as u32;
                root_line = line;
            } else if (is_generic_recovery) {
                if (has_root && line >= root_line && (line - root_line) <= 60) {
                    _.items.items[i].has_cascade = true;
                    _.items.items[i].cascade_of = root_idx;
                } else {
                    has_root = true;
                    root_idx = i as u32;
                    root_line = line;
                }
            } else if (std.mem.eql(u8, code_str, "E0206")) {
                if (has_root && line >= root_line && (line - root_line) <= 45) {
                    _.items.items[i].has_cascade = true;
                    _.items.items[i].cascade_of = root_idx;
                }
            }
        }
    }

    /// Generate mechanical auto-fix edits for diagnostic `idx` (1:1 parity with `Diagnostic::generate_edits`).
    pub fn generateEditsFor(
        idx: u32,
        source_code: ([]const u8)?,
        out_edits: *ManagedVec<FixEdit>,
        out_pool: *OwnedBytes,
    ): RaiiColError!void {
        const i = idx as usize;
        if (i >= _.items.len) return;
        const d = _.items.items[i];
        const pool = _.pool.asSlice();

        if (d.edit_len > 0) {
            let k: usize = 0;
            while (k < (d.edit_len as usize)) : (k += 1) {
                const src_ed = _.edits.items[(d.edit_start as usize) + k];
                const cloned = FixEdit.create(out_pool, src_ed.span_start, src_ed.span_end, src_ed.replacementText(pool))?;
                out_edits.push(cloned)?;
            }
            return;
        }

        const code_str = d.codeText(pool);
        const msg = d.messageText(pool);
        const sug = d.suggestionText(pool);

        // 1. Missing parentheses in control flow (E0101)
        if ((std.mem.eql(u8, code_str, "E0101") || std.mem.indexOf(u8, sug, "parentheses") != null || std.mem.indexOf(u8, msg, "parentheses") != null) && d.has_span) {
            if (src := source_code) {
                const cr = findConditionRange(src, d.span.start as usize);
                pushFixEdit(out_edits, out_pool, cr.start as u32, cr.start as u32, "(")?;
                pushFixEdit(out_edits, out_pool, cr.end as u32, cr.end as u32, ")")?;
            } else {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.start, "(")?;
                pushFixEdit(out_edits, out_pool, d.span.end, d.span.end, ")")?;
            }
            return;
        }

        // 2-3, 7-8: direct single-token replacements (E0102/E0103/E0119/E0120)
        if (d.has_span) {
            if (std.mem.eql(u8, code_str, "E0102") || std.mem.indexOf(u8, sug, "replace 'interface' with 'trait'") != null) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, "trait")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0103")) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, "let")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0104") || std.mem.indexOf(u8, sug, "remove 'mut'") != null) {
                let del_end = d.span.end;
                if (src := source_code) {
                    const e = d.span.end as usize;
                    if (e < src.len && src[e] == ' ') del_end += 1;
                }
                pushFixEdit(out_edits, out_pool, d.span.start, del_end, "")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0115")) {
                if (src := source_code) {
                    const s = d.span.start as usize;
                    const e = d.span.end as usize;
                    if (e > s && e <= src.len && src[s] == '?') {
                        let tmp = OwnedBytes.init(_.alloc);
                        tmp.appendSlice(trimAscii(src[s + 1 .. e]))?;
                        tmp.appendByte('?')?;
                        pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, tmp.asSlice())?;
                        return;
                    }
                }
            }
            if (std.mem.eql(u8, code_str, "E0116")) {
                let start = d.span.start;
                if (src := source_code) {
                    const s = d.span.start as usize;
                    if (s > 0 && s <= src.len && src[s - 1] == ' ') start -= 1;
                }
                pushFixEdit(out_edits, out_pool, start, d.span.start, ": ")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0119")) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, "auto")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0120")) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, "*")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0121")) {
                let starred = false;
                if (src := source_code) {
                    let p: usize = if ((d.span.start as usize) < src.len) (d.span.start as usize) else src.len;
                    while (p > 0 && (src[p - 1] == ' ' || src[p - 1] == '\t')) : (p -= 1) {}
                    if (p > 0 && src[p - 1] == '*') starred = true;
                }
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, if (starred) "_" else "*_")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0122")) {
                let start = d.span.start;
                if (src := source_code) {
                    let p: usize = if ((d.span.start as usize) < src.len) (d.span.start as usize) else src.len;
                    while (p > 0 && (src[p - 1] == ' ' || src[p - 1] == '\t')) : (p -= 1) {}
                    if (p > 0 && src[p - 1] == ':') {
                        p -= 1;
                        while (p > 0 && (src[p - 1] == ' ' || src[p - 1] == '\t')) : (p -= 1) {}
                        start = p as u32;
                    }
                }
                pushFixEdit(out_edits, out_pool, start, d.span.end, "")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0123")) {
                let end = d.span.end;
                if (src := source_code) {
                    let p: usize = if ((d.span.end as usize) < src.len) (d.span.end as usize) else src.len;
                    while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
                    if (p < src.len && src[p] == ',') {
                        p += 1;
                        while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
                        end = p as u32;
                    }
                }
                pushFixEdit(out_edits, out_pool, d.span.start, end, "")?;
                return;
            }
            if (std.mem.eql(u8, code_str, "E0201") && std.mem.indexOf(u8, sug, "Add '*'") != null) {
                if (src := source_code) {
                    let p: usize = if ((d.span.end as usize) < src.len) (d.span.end as usize) else src.len;
                    while (p < src.len && src[p] != ':' && src[p] != ',' && src[p] != ')' && src[p] != '\n') : (p += 1) {}
                    if (p < src.len && src[p] == ':') {
                        p += 1;
                        while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
                        if (p < src.len && src[p] != '*') {
                            pushFixEdit(out_edits, out_pool, p as u32, p as u32, "*")?;
                            return;
                        }
                    }
                }
            }
        }

        // 13. Const reassignment (E0204) -> nearest 'const <name>' -> 'let'
        if (std.mem.eql(u8, code_str, "E0204")) {
            if (src := source_code) {
                if (target := extractSingleQuotedNth(msg, 1)) {
                    let pat = OwnedBytes.init(_.alloc);
                    pat.appendSlice("const ")?;
                    pat.appendSlice(target)?;
                    const limit: usize = if (d.has_span && (d.span.start as usize) < src.len) (d.span.start as usize) else src.len;
                    if (pos := std.mem.lastIndexOf(u8, src[0..limit], pat.asSlice())) {
                        pushFixEdit(out_edits, out_pool, pos as u32, (pos + 5) as u32, "let")?;
                        return;
                    }
                    if (pos := std.mem.indexOf(u8, src, pat.asSlice())) {
                        pushFixEdit(out_edits, out_pool, pos as u32, (pos + 5) as u32, "let")?;
                        return;
                    }
                }
            }
        }

        // 13b-13d: E0131 ('dec'->'dec_buf'), E0132 ('[]T?'->'([]T)?'), E0133 (missing else)
        if (d.has_span) {
            if (src := source_code) {
                const e = if ((d.span.end as usize) < src.len) (d.span.end as usize) else src.len;
                const s = if ((d.span.start as usize) < e) (d.span.start as usize) else e;
                if (std.mem.eql(u8, code_str, "E0131") && std.mem.eql(u8, src[s..e], "dec")) {
                    pushFixEdit(out_edits, out_pool, s as u32, e as u32, "dec_buf")?;
                    return;
                }
                if (std.mem.eql(u8, code_str, "E0132") && std.mem.startsWith(u8, src[s..e], "[]") && std.mem.endsWith(u8, src[s..e], "?")) {
                    let tmp = OwnedBytes.init(_.alloc);
                    tmp.appendByte('(')?;
                    tmp.appendSlice(src[s .. e - 1])?;
                    tmp.appendSlice(")?")?;
                    pushFixEdit(out_edits, out_pool, s as u32, e as u32, tmp.asSlice())?;
                    return;
                }
                if (std.mem.eql(u8, code_str, "E0133")) {
                    pushFixEdit(out_edits, out_pool, e as u32, e as u32, " else @as(void, undefined)")?;
                    return;
                }
            }
        }

        // 13e. Half-open character range `'0'..'9'` in switch (W0134) -> `'0'..='9'`
        if (std.mem.eql(u8, code_str, "W0134")) {
            if (src := source_code) {
                if (d.has_span) {
                    const e = if ((d.span.end as usize) < src.len) (d.span.end as usize) else src.len;
                    const s = if ((d.span.start as usize) < e) (d.span.start as usize) else e;
                    if (rel := std.mem.indexOf(u8, src[s..e], "..")) {
                        const abs_pos = s + rel;
                        if (!std.mem.startsWith(u8, src[abs_pos..], "..=")) {
                            pushFixEdit(out_edits, out_pool, abs_pos as u32, (abs_pos + 2) as u32, "..=")?;
                            return;
                        }
                    }
                }
                if (start_q := std.mem.indexOfScalar(u8, msg, '\'')) {
                    const rest = msg[start_q..];
                    if (end_sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                        const pat = rest[0..end_sp];
                        if (pos := std.mem.indexOf(u8, src, pat)) {
                            if (dots := std.mem.indexOf(u8, pat, "..")) {
                                const abs_pos = pos + dots;
                                if (!std.mem.startsWith(u8, src[abs_pos..], "..=")) {
                                    pushFixEdit(out_edits, out_pool, abs_pos as u32, (abs_pos + 2) as u32, "..=")?;
                                    return;
                                }
                            }
                        }
                    }
                }
            }
        }

        // 14. Undefined symbol with standard library import suggestion (E0206)
        if (std.mem.eql(u8, code_str, "E0206") && std.mem.startsWith(u8, sug, "import { ")) {
            let tmp = OwnedBytes.init(_.alloc);
            tmp.appendSlice(sug)?;
            tmp.appendByte('\n')?;
            pushFixEdit(out_edits, out_pool, 0, 0, tmp.asSlice())?;
            return;
        }

        // 15. Read-only method mutation (E0130) -> insert '*_' into method signature
        if ((std.mem.eql(u8, code_str, "E0130")
            || (std.mem.eql(u8, code_str, "E0201") && (std.mem.indexOf(u8, msg, "read-only method") != null || std.mem.indexOf(u8, sug, "add '*_'") != null)))
            && d.has_span)
        {
            if (src := source_code) {
                const search_start = if ((d.span.start as usize) < src.len) (d.span.start as usize) else src.len;
                if (fn_pos := std.mem.lastIndexOf(u8, src[0..search_start], "fn ")) {
                    if (open_rel := std.mem.indexOfScalar(u8, src[fn_pos..search_start], '(')) {
                        const open_paren = fn_pos + open_rel;
                        let p = open_paren + 1;
                        while (p < src.len && (src[p] == ' ' || src[p] == '\t' || src[p] == '\n' || src[p] == '\r')) : (p += 1) {}
                        if (p < src.len && src[p] == ')') {
                            pushFixEdit(out_edits, out_pool, (open_paren + 1) as u32, (open_paren + 1) as u32, "*_")?;
                        } else if (p < src.len && src[p] == '_' && (p == 0 || src[p - 1] != '*')) {
                            pushFixEdit(out_edits, out_pool, p as u32, p as u32, "*")?;
                        } else {
                            pushFixEdit(out_edits, out_pool, (open_paren + 1) as u32, (open_paren + 1) as u32, "*_, ")?;
                        }
                        return;
                    }
                }
            }
        }

        // 16. Reserved identifier (E0134)
        if (std.mem.eql(u8, code_str, "E0134") && d.has_span) {
            if (std.mem.indexOf(u8, sug, "replace 'err' with 'e'") != null) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, "e")?;
                return;
            } else if (std.mem.startsWith(u8, sug, "replace with ")) {
                pushFixEdit(out_edits, out_pool, d.span.start, d.span.end, trimAscii(sug["replace with ".len..]))?;
                return;
            }
        }

        // 17. Prefix '*' on named parameter or misplaced 'move'/'own' after ':' (E0125)
        if (std.mem.eql(u8, code_str, "E0125") && d.has_span) {
            if (src := source_code) {
                const s = d.span.start as usize;
                const e = d.span.end as usize;
                if (s < src.len && src[s] == '*') {
                    pushFixEdit(out_edits, out_pool, d.span.start, d.span.start + 1, "")?;
                    let p = e;
                    while (p < src.len && src[p] != ':' && src[p] != ',' && src[p] != ')') : (p += 1) {}
                    if (p < src.len && src[p] == ':') {
                        p += 1;
                        while (p < src.len && (src[p] == ' ' || src[p] == '\t')) : (p += 1) {}
                        if (p < src.len) pushFixEdit(out_edits, out_pool, p as u32, p as u32, "*")?;
                    }
                    return;
                }
                if (e <= src.len && s <= e) {
                    const kw = src[s..e];
                    if (std.mem.eql(u8, kw, "move") || std.mem.eql(u8, kw, "own")) {
                        let p = s;
                        while (p > 0 && (src[p - 1] == ' ' || src[p - 1] == '\t')) : (p -= 1) {}
                        if (p > 0 && src[p - 1] == ':') {
                            p -= 1;
                            while (p > 0 && (src[p - 1] == ' ' || src[p - 1] == '\t')) : (p -= 1) {}
                            const name_end = p;
                            while (p > 0 && isIdentByte(src[p - 1])) : (p -= 1) {}
                            if (p < name_end) {
                                const del_end: usize = if (e < src.len && src[e] == ' ') (e + 1) else e;
                                let prefix = OwnedBytes.init(_.alloc);
                                prefix.appendSlice(kw)?;
                                prefix.appendByte(' ')?;
                                pushFixEdit(out_edits, out_pool, p as u32, p as u32, prefix.asSlice())?;
                                pushFixEdit(out_edits, out_pool, s as u32, del_end as u32, "")?;
                                return;
                            }
                        }
                    }
                }
            }
        }
    }

    /// Render a single diagnostic in AI-First 3-part format with source line & caret underline.
    pub fn renderOne(
        idx: u32,
        source_code: ([]const u8)?,
        line_index: (*const LineIndex)?,
        file_path: ([]const u8)?,
        seen_code_before: bool,
        out: *OwnedBytes,
    ): RaiiColError!void {
        const i = idx as usize;
        if (i >= _.items.len) return;
        const d = _.items.items[i];
        const pool = _.pool.asSlice();

        out.appendSlice(d.severity.label())?;
        out.appendByte('[')?;
        out.appendSlice(d.codeText(pool))?;
        out.appendSlice("]: ")?;
        out.appendSlice(d.messageText(pool))?;
        out.appendByte('\n')?;

        const file_display = file_path ?? "<input>";

        if (d.has_span) {
            if (code := source_code) {
                let line_num: u32 = 1;
                let col_num: u32 = 1;
                let line_str: []const u8 = "";
                if (li := line_index) {
                    const lc = li.lineCol(d.span.start);
                    line_num = lc.line;
                    col_num = lc.col;
                    line_str = li.lineText(code, line_num);
                } else {
                    const info = findLineAndCol(code, d.span.start as usize);
                    line_num = (info.line_idx as u32) + 1;
                    col_num = (info.col_idx as u32) + 1;
                    line_str = info.line_text;
                }
                const col_idx: usize = if (col_num > 0) ((col_num - 1) as usize) else 0;

                out.appendSlice("  --> ")?;
                out.appendSlice(file_display)?;
                out.appendFmt(":{d}:{d}\n", .{ line_num, col_num })?;
                out.appendSlice("   |\n")?;
                appendLinePadded4(out, line_num)?;
                out.appendSlice(line_str)?;
                if (!std.mem.endsWith(u8, line_str, "\n")) {
                    out.appendByte('\n')?;
                }

                let underline_len: usize = 1;
                if (d.span.end > d.span.start) {
                    const raw_len = (d.span.end - d.span.start) as usize;
                    const rem = if (line_str.len > col_idx) (line_str.len - col_idx) else 0;
                    let clamped = if (raw_len < rem) raw_len else rem;
                    if (clamped < 1) clamped = 1;
                    underline_len = clamped;
                }

                out.appendSlice("   | ")?;
                repeatByte(out, ' ', col_idx)?;
                repeatByte(out, '^', underline_len)?;
                out.appendSlice("\n   |\n")?;
            } else {
                out.appendSlice("  --> ")?;
                out.appendSlice(file_display)?;
                out.appendFmt(": (span: {d}..{d})\n", .{ d.span.start, d.span.end })?;
            }
        }

        if (!seen_code_before) {
            if (!d.cause.isEmpty()) {
                out.appendSlice("   = cause: ")?;
                out.appendSlice(d.causeText(pool))?;
                out.appendByte('\n')?;
            }
            if (!d.help.isEmpty()) {
                out.appendSlice("   = help: ")?;
                out.appendSlice(d.helpText(pool))?;
                out.appendByte('\n')?;
            }
        }
        if (!d.suggestion.isEmpty()) {
            out.appendSlice("   = suggestion: ")?;
            out.appendSlice(d.suggestionText(pool))?;
            out.appendByte('\n')?;
        }
    }

    /// Render all diagnostics with deduplicated `cause`/`help` per error code.
    pub fn renderAll(
        source_code: ([]const u8)?,
        file_path: ([]const u8)?,
        out: *OwnedBytes,
    ): RaiiColError!void {
        let seen = ManagedStringMap<u8>.init(_.alloc);
        const pool = _.pool.asSlice();
        if (code := source_code) {
            let li = LineIndex.build(_.alloc, code)?;
            defer li.line_starts.~init();
            let i: usize = 0;
            while (i < _.items.len) : (i += 1) {
                const c = _.items.items[i].codeText(pool);
                const seen_before = seen.contains(c);
                if (!seen_before) seen.put(c, 1)?;
                _.renderOne(i as u32, code, &li, file_path, seen_before, out)?;
            }
        } else {
            let i: usize = 0;
            while (i < _.items.len) : (i += 1) {
                const c = _.items.items[i].codeText(pool);
                const seen_before = seen.contains(c);
                if (!seen_before) seen.put(c, 1)?;
                _.renderOne(i as u32, null, null, file_path, seen_before, out)?;
            }
        }
    }

    /// Render full JSON report (`DiagnosticReport`).
    pub fn renderJson(
        source_code: ([]const u8)?,
        file_path: ([]const u8)?,
        out: *OwnedBytes,
    ): RaiiColError!void {
        const pool = _.pool.asSlice();
        const file_display = file_path ?? "<input>";
        let root_errors: usize = 0;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (!_.items.items[i].has_cascade) {
                root_errors += 1;
            }
        }
        const status_str: []const u8 = if (_.items.len == 0) "ok" else "error";
        out.appendFmt("{{\"status\":\"{s}\",\"errors\":{d},\"root_errors\":{d},\"diagnostics\":[", .{
            status_str,
            _.items.len,
            root_errors,
        })?;

        let tmp_edits = ManagedVec<FixEdit>.init(_.alloc);
        let tmp_pool = OwnedBytes.init(_.alloc);
        let has_li = false;
        let li = LineIndex{ line_starts: ManagedVec<u32>.init(_.alloc) };
        defer li.line_starts.~init();
        if (code := source_code) {
            li = LineIndex.build(_.alloc, code)?;
            has_li = true;
        }

        let k: usize = 0;
        while (k < _.items.len) : (k += 1) {
            if (k > 0) out.appendByte(',')?;
            const d = _.items.items[k];
            let line_num: u32 = 1;
            let col_num: u32 = 1;
            let sp_start: u32 = 0;
            let sp_end: u32 = 0;
            if (d.has_span) {
                sp_start = d.span.start;
                sp_end = d.span.end;
                if (has_li) {
                    const lc = li.lineCol(d.span.start);
                    line_num = lc.line;
                    col_num = lc.col;
                }
            }

            tmp_edits.clear();
            tmp_pool.clear();
            _.generateEditsFor(k as u32, source_code, &tmp_edits, &tmp_pool)?;

            out.appendSlice("{\"code\":")?;
            appendJsonEscaped(out, d.codeText(pool))?;
            out.appendSlice(",\"severity\":")?;
            appendJsonEscaped(out, d.severity.label())?;
            out.appendSlice(",\"message\":")?;
            appendJsonEscaped(out, d.messageText(pool))?;
            out.appendSlice(",\"file\":")?;
            appendJsonEscaped(out, file_display)?;
            out.appendFmt(",\"line\":{d},\"col\":{d},\"span_start\":{d},\"span_end\":{d},\"cause\":", .{
                line_num,
                col_num,
                sp_start,
                sp_end,
            })?;
            appendOptJsonString(out, d.cause, pool)?;
            out.appendSlice(",\"help\":")?;
            appendOptJsonString(out, d.help, pool)?;
            out.appendSlice(",\"suggestion\":")?;
            appendOptJsonString(out, d.suggestion, pool)?;
            if (d.has_cascade) {
                out.appendFmt(",\"cascade_of\":{d}", .{d.cascade_of})?;
            }
            out.appendSlice(",\"edits\":[")?;
            let e_idx: usize = 0;
            while (e_idx < tmp_edits.len) : (e_idx += 1) {
                if (e_idx > 0) out.appendByte(',')?;
                appendEditJson(out, tmp_edits.items[e_idx], tmp_pool.asSlice())?;
            }
            out.appendSlice("]}")?;
        }
        out.appendSlice("]}")?;
    }

    fn collectBriefGroups(
        source_code: ([]const u8)?,
        max_groups: usize?,
        groups_out: *ManagedVec<BriefGroupData>,
        lines_out: *ManagedVec<u32>,
    ): RaiiColError!BriefSummary {
        const pool = _.pool.asSlice();
        let summary = BriefSummary{};
        let code_to_group = ManagedStringMap<u32>.init(_.alloc);
        let tmp_edits = ManagedVec<FixEdit>.init(_.alloc);
        let tmp_pool = OwnedBytes.init(_.alloc);

        let has_li = false;
        let li = LineIndex{ line_starts: ManagedVec<u32>.init(_.alloc) };
        defer li.line_starts.~init();
        if (code := source_code) {
            li = LineIndex.build(_.alloc, code)?;
            has_li = true;
        }

        // First pass: collect unique groups and per-group line entries (encoded as (group_idx, line)).
        let raw_line_groups = ManagedVec<u32>.init(_.alloc);
        let raw_line_nums = ManagedVec<u32>.init(_.alloc);

        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const d = _.items.items[i];
            summary.total_errors += 1;

            tmp_edits.clear();
            tmp_pool.clear();
            _.generateEditsFor(i as u32, source_code, &tmp_edits, &tmp_pool)?;
            const is_fixable = tmp_edits.len > 0;
            if (is_fixable) {
                summary.fixable += 1;
            }
            if (d.has_cascade) {
                summary.cascades_hidden += 1;
                continue;
            }
            summary.root_errors += 1;

            let line_num: u32 = 1;
            if (d.has_span && has_li) {
                line_num = li.lineCol(d.span.start).line;
            }

            const c_str = d.codeText(pool);
            let g_idx: u32 = 0;
            if (existing := code_to_group.get(c_str)) {
                g_idx = existing;
            } else {
                g_idx = groups_out.len as u32;
                code_to_group.put(c_str, g_idx)?;
                groups_out.push(BriefGroupData{
                    code: d.code,
                    count: 0,
                    message: d.message,
                    help: d.help,
                    suggestion: d.suggestion,
                    lines_start: 0,
                    lines_len: 0,
                    fixable_count: 0,
                })?;
            }
            groups_out.items[g_idx as usize].count += 1;
            if (is_fixable) {
                groups_out.items[g_idx as usize].fixable_count += 1;
            }

            // Deduplicate line_num within group
            let dup = false;
            let r: usize = 0;
            while (r < raw_line_groups.len) : (r += 1) {
                if (raw_line_groups.items[r] == g_idx && raw_line_nums.items[r] == line_num) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                raw_line_groups.push(g_idx)?;
                raw_line_nums.push(line_num)?;
            }
        }

        // Pack lines contiguously per group
        let g: usize = 0;
        while (g < groups_out.len) : (g += 1) {
            const start = lines_out.len as u32;
            let r: usize = 0;
            while (r < raw_line_groups.len) : (r += 1) {
                if (raw_line_groups.items[r] == (g as u32)) {
                    lines_out.push(raw_line_nums.items[r])?;
                }
            }
            groups_out.items[g].lines_start = start;
            groups_out.items[g].lines_len = (lines_out.len as u32) - start;
        }

        // Sort groups lexicographically by error code (matching Rust BTreeMap order)
        let a: usize = 0;
        while (a < groups_out.len) : (a += 1) {
            let b: usize = a + 1;
            while (b < groups_out.len) : (b += 1) {
                const ca = groups_out.items[a].code.slice(pool);
                const cb = groups_out.items[b].code.slice(pool);
                if (std.mem.order(u8, cb, ca) == .lt) {
                    const tmp = groups_out.items[a];
                    groups_out.items[a] = groups_out.items[b];
                    groups_out.items[b] = tmp;
                }
            }
        }

        if (limit := max_groups) {
            if (limit < groups_out.len) {
                groups_out.truncate(limit);
            }
        }

        return summary;
    }

    /// Render compact `--brief` text summary matching `render_brief_text`.
    pub fn renderBriefText(
        source_code: ([]const u8)?,
        file_path: ([]const u8)?,
        max_groups: usize?,
        out: *OwnedBytes,
    ): RaiiColError!void {
        const file_display = file_path ?? "<input>";
        const pool = _.pool.asSlice();
        let groups = ManagedVec<BriefGroupData>.init(_.alloc);
        let group_lines = ManagedVec<u32>.init(_.alloc);
        const summary = _.collectBriefGroups(source_code, max_groups, &groups, &group_lines)?;

        if (summary.total_errors == 0) {
            out.appendSlice("ok: ")?;
            out.appendSlice(file_display)?;
            out.appendSlice(" (0 errors)\n")?;
            return;
        }

        out.appendSlice(file_display)?;
        out.appendFmt(": {d} errors ({d} root, {d} cascades folded, {d} auto-fixable with --fix)\n", .{
            summary.total_errors,
            summary.root_errors,
            summary.cascades_hidden,
            summary.fixable,
        })?;

        let g: usize = 0;
        while (g < groups.len) : (g += 1) {
            const grp = groups.items[g];
            out.appendSlice("  [")?;
            out.appendSlice(grp.code.slice(pool))?;
            out.appendFmt("] ({d}x, lines: ", .{grp.count})?;
            let k: usize = 0;
            while (k < (grp.lines_len as usize)) : (k += 1) {
                if (k > 0) out.appendSlice(", ")?;
                out.appendFmt("{d}", .{group_lines.items[(grp.lines_start as usize) + k]})?;
            }
            out.appendSlice("): ")?;
            out.appendSlice(grp.message.slice(pool))?;
            out.appendByte('\n')?;
            if (!grp.help.isEmpty()) {
                out.appendSlice("    = help: ")?;
                out.appendSlice(grp.help.slice(pool))?;
                out.appendByte('\n')?;
            }
            if (!grp.suggestion.isEmpty()) {
                out.appendSlice("    = suggestion: ")?;
                out.appendSlice(grp.suggestion.slice(pool))?;
                out.appendByte('\n')?;
            }
        }
    }

    /// Render `--brief --json` summary matching `BriefDiagnosticReport`.
    pub fn renderBriefJson(
        source_code: ([]const u8)?,
        max_groups: usize?,
        out: *OwnedBytes,
    ): RaiiColError!void {
        const pool = _.pool.asSlice();
        let groups = ManagedVec<BriefGroupData>.init(_.alloc);
        let group_lines = ManagedVec<u32>.init(_.alloc);
        const summary = _.collectBriefGroups(source_code, max_groups, &groups, &group_lines)?;
        const status_str: []const u8 = if (summary.total_errors == 0) "ok" else "error";

        out.appendFmt("{{\"status\":\"{s}\",\"errors\":{d},\"root_errors\":{d},\"cascades_hidden\":{d},\"fixable\":{d},\"groups\":{{", .{
            status_str,
            summary.total_errors,
            summary.root_errors,
            summary.cascades_hidden,
            summary.fixable,
        })?;

        let g: usize = 0;
        while (g < groups.len) : (g += 1) {
            if (g > 0) out.appendByte(',')?;
            const grp = groups.items[g];
            appendJsonEscaped(out, grp.code.slice(pool))?;
            out.appendFmt(":{{\"count\":{d},\"message\":", .{grp.count})?;
            appendJsonEscaped(out, grp.message.slice(pool))?;
            if (!grp.help.isEmpty()) {
                out.appendSlice(",\"help\":")?;
                appendJsonEscaped(out, grp.help.slice(pool))?;
            }
            if (!grp.suggestion.isEmpty()) {
                out.appendSlice(",\"suggestion\":")?;
                appendJsonEscaped(out, grp.suggestion.slice(pool))?;
            }
            out.appendSlice(",\"lines\":[")?;
            let k: usize = 0;
            while (k < (grp.lines_len as usize)) : (k += 1) {
                if (k > 0) out.appendByte(',')?;
                out.appendFmt("{d}", .{group_lines.items[(grp.lines_start as usize) + k]})?;
            }
            out.appendFmt("],\"fixable_count\":{d}}}", .{grp.fixable_count})?;
        }
        out.appendSlice("}}")?;
    }

    /// Apply non-overlapping mechanical edits from root diagnostics to `source_code`.
    /// Returns the number of applied edits and writes patched source into `out_fixed`.
    pub fn applyFixes(source_code: []const u8, out_fixed: *OwnedBytes): RaiiColError!usize {
        let all_edits = ManagedVec<FixEdit>.init(_.alloc);
        let edit_pool = OwnedBytes.init(_.alloc);

        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.items.items[i].has_cascade) continue;
            _.generateEditsFor(i as u32, source_code, &all_edits, &edit_pool)?;
        }

        // Stable insertion sort by (span_start, span_end) ascending
        let s_idx: usize = 1;
        while (s_idx < all_edits.len) : (s_idx += 1) {
            const key = all_edits.items[s_idx];
            let j: usize = s_idx;
            while (j > 0) {
                const prev = all_edits.items[j - 1];
                const swap_needed = (prev.span_start > key.span_start)
                    || (prev.span_start == key.span_start && prev.span_end > key.span_end);
                if (!swap_needed) break;
                all_edits.items[j] = prev;
                j -= 1;
            }
            all_edits.items[j] = key;
        }

        // Filter out-of-bounds and overlapping edits
        let valid_edits = ManagedVec<FixEdit>.init(_.alloc);
        let last_end: usize = 0;
        let e_idx: usize = 0;
        while (e_idx < all_edits.len) : (e_idx += 1) {
            const ed = all_edits.items[e_idx];
            const st = ed.span_start as usize;
            const en = ed.span_end as usize;
            if (st > en || en > source_code.len) continue;
            if (valid_edits.len > 0 && st < last_end) continue;
            last_end = en;
            valid_edits.push(ed)?;
        }

        out_fixed.clear();
        const pool_bytes = edit_pool.asSlice();
        let cursor: usize = 0;
        let k: usize = 0;
        while (k < valid_edits.len) : (k += 1) {
            const ed = valid_edits.items[k];
            const st = ed.span_start as usize;
            const en = ed.span_end as usize;
            if (st > cursor) out_fixed.appendSlice(source_code[cursor..st])?;
            out_fixed.appendSlice(ed.replacementText(pool_bytes))?;
            cursor = en;
        }
        if (cursor < source_code.len) out_fixed.appendSlice(source_code[cursor..])?;
        return valid_edits.len;
    }

    /// Parse legacy `CP Compile Error[@span:s..e]: ...` into structured AI-First diagnostic.
    pub fn pushFromCompilerErrorMsg(*_, raw_msg: []const u8, source_code: ([]const u8)?): RaiiColError!u32 {
        const after_prefix = trimAscii(trimPrefix(raw_msg, "CP Compile Error"));
        let explicit_span: Span? = null;
        let msg: []const u8 = trimAscii(trimPrefix(raw_msg, "CP Compile Error:"));

        if (std.mem.startsWith(u8, after_prefix, "[@span:")) {
            const rest = after_prefix["[@span:".len..];
            if (sep := std.mem.indexOf(u8, rest, "]:")) {
                const span_part = rest[0..sep];
                msg = trimAscii(rest[sep + 2 ..]);
                if (dots := std.mem.indexOf(u8, span_part, "..")) {
                    const s_opt: u32? = std.fmt.parseInt(u32, trimAscii(span_part[0..dots]), 10) catch null;
                    const e_opt: u32? = std.fmt.parseInt(u32, trimAscii(span_part[dots + 2 ..]), 10) catch null;
                    if (sv := s_opt) {
                        if (ev := e_opt) {
                            if (sv != 0 || ev != 0) explicit_span = Span.new(sv, ev);
                        }
                    }
                }
            }
        }

        let tmp = OwnedBytes.init(_.alloc);
        let idx: u32 = 0;

        if (std.mem.indexOf(u8, msg, "Cannot perform mutable operation") != null && std.mem.indexOf(u8, msg, "read-only parameter") != null) {
            const pname = extractAfterMarkerQuote(msg, "read-only parameter '") ?? "param";
            tmp.clear(); tmp.appendFmt("cannot perform mutable operation on read-only parameter '{s}'", .{pname})?;
            idx = _.add("E0201", tmp.asSlice())?;
            tmp.clear(); tmp.appendFmt("parameter '{s}' is a read-only borrow (immutable by default in CP).", .{pname})?;
            _.setCause(idx, tmp.asSlice())?;
            _.setHelp(idx, "in CP, function parameters are read-only by default. Use '*_' for mutable method receivers or 'v: *T' for mutable parameters.")?;
            tmp.clear(); tmp.appendFmt("parameter '{s}' is a read-only borrow. Add '*' to declare it as mutable: '{s}: *<Type>'", .{ pname, pname })?;
            _.setSuggestion(idx, tmp.asSlice())?;
        } else if (std.mem.indexOf(u8, msg, "read-only method") != null) {
            idx = _.add("E0130", "cannot perform mutable operation in a read-only method")?;
            _.setCause(idx, "method receiver is read-only by default in CP.")?;
            _.setHelp(idx, "methods that modify instance fields must declare a mutable receiver parameter '*_'.")?;
            _.setSuggestion(idx, "add '*_' as the first parameter of the method: fn method(*_) { ... }")?;
        } else if (std.mem.indexOf(u8, msg, "Cannot mutate read-only parameter") != null || std.mem.indexOf(u8, msg, "Cannot mutate read-only variable or captured outer variable") != null) {
            const vname = extractSingleQuotedNth(msg, 1) ?? "param";
            tmp.clear(); tmp.appendFmt("cannot reassign to read-only parameter '{s}'", .{vname})?;
            idx = _.add("E0133", tmp.asSlice())?;
            tmp.clear(); tmp.appendFmt("function parameter '{s}' is a read-only borrow (immutable by default in CP).", .{vname})?;
            _.setCause(idx, tmp.asSlice())?;
            _.setHelp(idx, "in CP, function parameters are immutable by default.")?;
            tmp.clear(); tmp.appendFmt("change parameter to mutable borrow '{s}: *<Type>' or declare local mutable copy 'let {s}_local = {s};'", .{ vname, vname, vname })?;
            _.setSuggestion(idx, tmp.asSlice())?;
        } else if (std.mem.indexOf(u8, msg, "read-only borrow") != null) {
            const vname = extractSingleQuotedNth(msg, 3) ?? (extractSingleQuotedNth(msg, 1) ?? "variable");
            tmp.clear(); tmp.appendFmt("cannot perform mutable operation through read-only borrow '{s}'", .{vname})?;
            idx = _.add("E0201", tmp.asSlice())?;
            tmp.clear(); tmp.appendFmt("'{s}' is borrowed as read-only (immutable).", .{vname})?;
            _.setCause(idx, tmp.asSlice())?;
            _.setHelp(idx, "in CP, mutable operations require exclusive mutable borrows ('v: *T' or '*_').")?;
            tmp.clear(); tmp.appendFmt("declare '{s}' with '*' for mutable borrowing: '{s}: *<Type>'", .{ vname, vname })?;
            _.setSuggestion(idx, tmp.asSlice())?;
        } else if (std.mem.indexOf(u8, msg, "Borrow conflict") != null) {
            const target = extractAfterMarkerQuote(msg, "on '") ?? "variable";
            idx = _.add("E0202", msg)?;
            tmp.clear(); tmp.appendFmt("variable '{s}' is already borrowed in the current scope.", .{target})?;
            _.setCause(idx, tmp.asSlice())?;
            _.setHelp(idx, "CP enforces single-writer OR multiple-readers aliasing XOR mutability at compile time.")?;
            tmp.clear(); tmp.appendFmt("ensure existing borrows of '{s}' go out of scope before taking a mutable borrow, or clone the value.", .{target})?;
            _.setSuggestion(idx, tmp.asSlice())?;
        } else if (std.mem.indexOf(u8, msg, "borrowed in a 'for' loop") != null) {
            idx = _.add("E0210", msg)?;
            _.setCause(idx, "collection is actively borrowed by an active for-loop iterator.")?;
            _.setHelp(idx, "mutating a container while iterating over it causes iterator invalidation undefined behavior.")?;
            _.setSuggestion(idx, "iterate over a cloned collection or use an index-based 'while' loop")?;
        } else if (std.mem.indexOf(u8, msg, "Use of moved value") != null) {
            const vname = extractSingleQuotedNth(msg, 1) ?? "variable";
            tmp.clear(); tmp.appendFmt("use of moved value '{s}'", .{vname})?;
            idx = _.add("E0203", tmp.asSlice())?;
            tmp.clear(); tmp.appendFmt("value of '{s}' was moved and ownership was transferred.", .{vname})?;
            _.setCause(idx, tmp.asSlice())?;
            _.setHelp(idx, "once a value is transferred with 'move', the original identifier cannot be accessed.")?;
            tmp.clear(); tmp.appendFmt("avoid moving '{s}' if you need it later, or pass by borrow '&{s}'", .{ vname, vname })?;
            _.setSuggestion(idx, tmp.asSlice())?;
        } else if (std.mem.indexOf(u8, msg, "Cannot move") != null && std.mem.indexOf(u8, msg, "borrowed by") != null) {
            idx = _.add("E0203", msg)?;
            _.setCause(idx, "attempted to move a value that is currently borrowed.")?;
            _.setHelp(idx, "values cannot be moved or transferred while active borrows exist.")?;
            _.setSuggestion(idx, "ensure all borrows end before moving the value.")?;
        } else if (std.mem.indexOf(u8, msg, "Cannot return 'null' from function") != null) {
            const fname = extractAfterMarkerQuote(msg, "from function '") ?? "function";
            tmp.clear(); tmp.appendFmt("compile error: {s}", .{msg})?;
            idx = _.add("E0200", tmp.asSlice())?;
            if (std.mem.indexOf(u8, msg, "Array(Optional(") != null) {
                tmp.clear(); tmp.appendFmt("function '{s}' has a slice-of-optionals return type (e.g. '[]const T?' parses as '[]const (?T)'), not an optional slice.", .{fname})?;
                _.setCause(idx, tmp.asSlice())?;
                _.setHelp(idx, "in CP, postfix '?' binds tighter than prefix '[]' / '[]const'. Wrap the slice type in parentheses or use prefix '?' for an optional slice.")?;
                _.setSuggestion(idx, "change the return type from '[]const T?' to '([]const T)?' or '?[]const T'")?;
            } else {
                tmp.clear(); tmp.appendFmt("function '{s}' does not have an optional return type ('?T' or 'T?').", .{fname})?;
                _.setCause(idx, tmp.asSlice())?;
                _.setHelp(idx, "only functions returning an optional type can return 'null'.")?;
                tmp.clear(); tmp.appendFmt("change the return type of '{s}' to optional (e.g. 'T?' or '?T')", .{fname})?;
                _.setSuggestion(idx, tmp.asSlice())?;
            }
        } else {
            tmp.clear(); tmp.appendFmt("compile error: {s}", .{msg})?;
            idx = _.add("E0200", tmp.asSlice())?;
            _.setHelp(idx, "check CP language ownership, borrowing and semantic rules.")?;
        }

        if (sp := explicit_span) _.setSpan(idx, sp);
        if (code := source_code) {
            if (std.mem.indexOf(u8, msg, "Cannot return 'null' from function") != null) {
                if (fname := extractAfterMarkerQuote(msg, "from function '")) {
                    tmp.clear(); tmp.appendSlice("fn ")?; tmp.appendSlice(fname)?; tmp.appendByte('(')?;
                    if (fn_pos := std.mem.indexOf(u8, code, tmp.asSlice())) {
                        if (rel_null := std.mem.indexOf(u8, code[fn_pos..], "return null")) {
                            const st = fn_pos + rel_null;
                            _.setSpan(idx, Span.fromUsize(st, st + "return null".len));
                        } else {
                            _.setSpan(idx, Span.fromUsize(fn_pos, fn_pos + tmp.len));
                        }
                    }
                }
            }
            if (!_.items.items[idx as usize].has_span) {
                if (target := extractSingleQuotedNth(msg, 1)) {
                    if (pos := findIdentOccurrence(code, target)) _.setSpan(idx, Span.fromUsize(pos, pos + target.len));
                }
            }
        }
        return idx;
    }
}
