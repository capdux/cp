// Source: Absorbed from _ref/opencode/packages/codemode/src/** & packages/core/src/{account,experimental,image}/** @ f31f18c8 | Synced: 2026-12-26
// CP-Adaptation: Reuses cap:col (OwnedBytes, ManagedVec) & @cap/quickjs/@cap/wamr architecture contracts in Pure Safe CP
// Upstream-Candidate: yes -> @cap/opencode-codemode
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

// ============================================================================
// Shared Constants, Errors & Utility Helpers
// ============================================================================
pub const MAX_VALUE_DEPTH: u32 = 256; pub const DEFAULT_SEARCH_LIMIT: usize = 10;
pub const BM25_K1: f64 = 1.2; pub const BM25_B: f64 = 0.75; pub const BM25_BREVITY_BOOST: f64 = 0.5; pub const BM25_PREFIX_WEIGHT: f64 = 0.3;
pub const OPENAPI_MAX_ERROR_BODY_CHARS: usize = 1_024; pub const OPENAPI_MAX_RESPONSE_BYTES: usize = 50 * 1024 * 1024;
pub const BROWSER_TUNNEL_DEFAULT_TTL_MS: i64 = 30_000; pub const BROWSER_TUNNEL_MAX_PENDING_TICKETS: usize = 2_048; pub const BROWSER_TUNNEL_MAX_WS_FRAME_BYTES: usize = 16 * 1024 * 1024;
pub const IMAGE_DEFAULT_MAX_WIDTH: u32 = 2_000; pub const IMAGE_DEFAULT_MAX_HEIGHT: u32 = 2_000; pub const IMAGE_DEFAULT_MAX_BASE64_BYTES: usize = 5 * 1024 * 1024;
pub const PNG_PASSTHROUGH_MAX_BASE64_BYTES: usize = 384 * 1024; pub const SMALL_PNG_MAX_PIXELS: u64 = 256 * 256;
pub const PHOTON_WORKER_IDLE_MS: i64 = 10_000; pub const JPEG_QUALITIES: [4]u8 = [80, 70, 55, 40]; pub const SNAPSHOT_MAGIC: []const u8 = "CMSNAP1\x00";
pub err EngineError {
    OutOfMemory, InvalidArgument, InvalidLimit, NotFound, DuplicateGlobal, EmptyToolSegment,
    InvalidRunState, SuspendBlockedByHostCall, SnapshotTooLarge, InvalidSnapshot,
    ToolCallLimitExceeded, TimeoutExceeded, MissingRequiredParam, InvalidPathParam,
    UnresolvedPathParam, DuplicateAuthCarrier, UnsupportedAuthScheme, TooManyPendingTickets,
    InvalidPort, InvalidImageHeader,
}
type ByteVec = ManagedVec<OwnedBytes>;
fn pushBytes(buf: *OwnedBytes, s: []const u8): void ! EngineError {
    buf.appendSlice(s) catch return EngineError.OutOfMemory;
}
fn pushByte(buf: *OwnedBytes, c: u8): void ! EngineError {
    const arr: [1]u8 = [c];
    buf.appendSlice(arr[0..]) catch return EngineError.OutOfMemory;
}
fn cloneOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! EngineError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try pushBytes(*out, s);
    return out;
}
fn deinitByteVec(vec: *ByteVec) {
    for (*item of vec.asMutSlice()) { item.deinit(); }
    vec.deinit();
}
fn isIdentStart(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '$';
}
fn isIdentCont(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}
pub fn isValidIdentifierSegment(seg: []const u8): bool {
    if (seg.len == 0 || !isIdentStart(seg[0])) return false;
    for (c of seg[1..]) { if (!isIdentCont(c)) return false; }
    return true;
}
fn asciiLower(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}
fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (asciiLower(a[i]) != asciiLower(b[i])) return false; }
    return true;
}
fn appendU64(buf: *OwnedBytes, val: u64): void ! EngineError {
    let tmp: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return EngineError.OutOfMemory;
    try pushBytes(buf, s);
}

// ============================================================================
// PART A: Diagnostics, Execution Limits & Static Script Scanner (scan.ts)
// ============================================================================

pub enum DiagnosticKind {
    ParseError, UnsupportedSyntax, UnknownTool, InvalidToolInput, InvalidToolOutput,
    InvalidDataValue, ToolCallLimitExceeded, TimeoutExceeded, ToolFailure, ExecutionFailure, Truncated,
}
/// Maps a host diagnostic kind string to a stable DiagnosticKind (unknown kinds become ExecutionFailure).
pub fn normalizeDiagnosticKind(kind_name: []const u8): DiagnosticKind {
    if (std.mem.eql(u8, kind_name, "ParseError")) return DiagnosticKind.ParseError;
    if (std.mem.eql(u8, kind_name, "UnsupportedSyntax")) return DiagnosticKind.UnsupportedSyntax;
    if (std.mem.eql(u8, kind_name, "UnknownTool")) return DiagnosticKind.UnknownTool;
    if (std.mem.eql(u8, kind_name, "InvalidToolInput")) return DiagnosticKind.InvalidToolInput;
    if (std.mem.eql(u8, kind_name, "InvalidToolOutput")) return DiagnosticKind.InvalidToolOutput;
    if (std.mem.eql(u8, kind_name, "InvalidDataValue")) return DiagnosticKind.InvalidDataValue;
    if (std.mem.eql(u8, kind_name, "ToolCallLimitExceeded")) return DiagnosticKind.ToolCallLimitExceeded;
    if (std.mem.eql(u8, kind_name, "TimeoutExceeded")) return DiagnosticKind.TimeoutExceeded;
    if (std.mem.eql(u8, kind_name, "ToolFailure")) return DiagnosticKind.ToolFailure;
    if (std.mem.eql(u8, kind_name, "Truncated")) return DiagnosticKind.Truncated;
    return DiagnosticKind.ExecutionFailure;
}

pub struct SourceLocation { pub line: u32 = 1, pub column: u32 = 1 }

pub struct DiagnosticEntry {
    pub kind: DiagnosticKind = DiagnosticKind.ExecutionFailure, pub message: OwnedBytes,
    pub has_location: bool = false, pub location: SourceLocation = SourceLocation {},
    pub suggestions: ByteVec, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, kind: DiagnosticKind, msg: []const u8): DiagnosticEntry ! EngineError {
        let out = DiagnosticEntry { .kind = kind, .message = OwnedBytes.init(alloc), .suggestions = ByteVec.init(alloc), .active = true };
        errdefer out.deinit();
        try pushBytes(*out.message, msg);
        return out;
    }
    ~init() { if (_.active) { _.message.deinit(); deinitByteVec(*_.suggestions); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn addSuggestion(*_, alloc: std.mem.Allocator, s: []const u8): void ! EngineError {
        let item = try cloneOwned(alloc, s);
        _.suggestions.push(item) catch { item.deinit(); return EngineError.OutOfMemory; };
    }
}

pub struct ExecutionLimits {
    pub has_timeout: bool = false, pub timeout_ms: u64 = 0,
    pub has_max_tool_calls: bool = false, pub max_tool_calls: u32 = 0,
    pub has_max_output_bytes: bool = false, pub max_output_bytes: usize = 0,
    pub max_value_depth: u32 = MAX_VALUE_DEPTH,
    pub fn validate(): void ! EngineError {
        if (_.has_timeout && _.timeout_ms < 1) return EngineError.InvalidLimit;
        if (_.max_value_depth == 0) return EngineError.InvalidLimit;
    }
}

pub struct ProgramScanResult {
    pub ok: bool = true, pub tools: ByteVec, pub modules: ByteVec,
    pub error_kind: DiagnosticKind = DiagnosticKind.ExecutionFailure,
    pub error_message: OwnedBytes, pub error_location: SourceLocation = SourceLocation {}, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): ProgramScanResult {
        return ProgramScanResult { .tools = ByteVec.init(alloc), .modules = ByteVec.init(alloc), .error_message = OwnedBytes.init(alloc), .active = true };
    }
    ~init() { if (_.active) { deinitByteVec(*_.tools); deinitByteVec(*_.modules); _.error_message.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn toolCount(): usize { return _.tools.len; }
    pub fn moduleCount(): usize { return _.modules.len; }
    pub fn toolAt(idx: usize): []const u8 { return _.tools.asSlice()[idx].asSlice(); }
    pub fn moduleAt(idx: usize): []const u8 { return _.modules.asSlice()[idx].asSlice(); }
    fn fail(*_, kind: DiagnosticKind, msg: []const u8, loc: SourceLocation): void ! EngineError {
        _.ok = false; _.error_kind = kind; _.error_location = loc; _.error_message.clear(); try pushBytes(*_.error_message, msg);
    }
    static fn addUnique(vec: *ByteVec, alloc: std.mem.Allocator, val: []const u8): void ! EngineError {
        for (it of vec.asSlice()) { if (std.mem.eql(u8, it.asSlice(), val)) return; }
        let item = try cloneOwned(alloc, val);
        vec.push(item) catch { item.deinit(); return EngineError.OutOfMemory; };
    }
}
struct ScannerCursor {
    src: []const u8,
    pos: usize = 0,
    line: u32 = 1,
    col: u32 = 1,
    fn eof(): bool { return _.pos >= _.src.len; }
    fn peek(): u8 { return if (_.pos < _.src.len) _.src[_.pos] else 0; }
    fn peekAt(off: usize): u8 { return if (_.pos + off < _.src.len) _.src[_.pos + off] else 0; }
    fn loc(): SourceLocation { return SourceLocation { .line = _.line, .column = _.col }; }
    fn advance(*_): u8 {
        if (_.pos >= _.src.len) return 0;
        const c = _.src[_.pos];
        _.pos += 1;
        if (c == '\n') { _.line += 1; _.col = 1; } else { _.col += 1; }
        return c;
    }
    fn skipWsAndComments(*_) {
        while (!_.eof()) {
            const c = _.peek();
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { * = _.advance(); continue; }
            if (c == '/' && _.peekAt(1) == '/') {
                while (!_.eof() && _.peek() != '\n') { * = _.advance(); }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '*') {
                * = _.advance(); * = _.advance();
                while (!_.eof()) {
                    if (_.peek() == '*' && _.peekAt(1) == '/') { * = _.advance(); * = _.advance(); break; }
                    * = _.advance();
                }
                continue;
            }
            break;
        }
    }
    fn readIdent(*_): []const u8 {
        const start = _.pos;
        if (!_.eof() && isIdentStart(_.peek())) {
            * = _.advance();
            while (!_.eof() && isIdentCont(_.peek())) { * = _.advance(); }
        }
        return _.src[start.._.pos];
    }
    fn readStringLiteral(*_): ([]const u8)? {
        if (_.eof()) return null;
        const quote = _.peek();
        if (quote != '\'' && quote != '"' && quote != '`') return null;
        * = _.advance();
        const start = _.pos;
        while (!_.eof()) {
            const c = _.peek();
            if (c == '\\') { * = _.advance(); if (!_.eof()) { * = _.advance(); } continue; }
            if (c == quote) { const end = _.pos; * = _.advance(); return _.src[start..end]; }
            * = _.advance();
        }
        return null;
    }
}
const ERR_NO_IMPORT_TOOLS: []const u8 = "Automation code must call tools directly as tools.<name>(...), not import or require them.";
const ERR_NO_DYNAMIC_TOOLS: []const u8 = "Automation code must reference tools statically (e.g. tools.slack.read_thread), not with dynamic bracket expressions.";
const ERR_NO_ALIAS_TOOLS: []const u8 = "Automation code must call tools directly as tools.<name>(...), not alias or pass the tools object.";
/// Static AST-boundary scanner (1:1 `scanTools` / `scanProgram` in `scan.ts`).
pub fn scanProgramSource(alloc: std.mem.Allocator, code: []const u8): ProgramScanResult ! EngineError {
    let out = ProgramScanResult.init(alloc);
    errdefer out.deinit();
    if (trimAscii(code).len == 0) {
        try out.fail(DiagnosticKind.ParseError, "Code cannot be empty.", SourceLocation {});
        return out;
    }
    let cur = ScannerCursor { .src = code };
    let tools_shadowed = false;
    let prev_was_dot = false;
    let prev_word_buf: [32]u8 = [0; 32];
    let prev_word_len: usize = 0;
    while (!cur.eof()) {
        cur.skipWsAndComments();
        if (cur.eof()) break;
        const c = cur.peek();
        if (c == '\'' || c == '"' || c == '`') {
            const s_loc = cur.loc();
            if (cur.readStringLiteral() == null) {
                try out.fail(DiagnosticKind.ParseError, "Unterminated string literal.", s_loc);
                return out;
            }
            prev_was_dot = false; prev_word_len = 0;
            continue;
        }
        if (isIdentStart(c)) {
            const id_loc = cur.loc();
            const word = cur.readIdent();
            const prev_word = prev_word_buf[0..prev_word_len];
            if (std.mem.eql(u8, word, "tools") && !prev_was_dot &&
                (std.mem.eql(u8, prev_word, "const") || std.mem.eql(u8, prev_word, "let") || std.mem.eql(u8, prev_word, "var"))) {
                tools_shadowed = true; prev_word_len = 0; continue;
            }
            if (std.mem.eql(u8, word, "import") && !prev_was_dot) {
                cur.skipWsAndComments();
                if (cur.peek() == '(') {
                    * = cur.advance(); cur.skipWsAndComments();
                    if (mod := cur.readStringLiteral()) {
                        if (std.mem.eql(u8, mod, "tools")) { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                        try ProgramScanResult.addUnique(*out.modules, alloc, mod);
                    } else { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                } else if (cur.peek() == '\'' || cur.peek() == '"') {
                    if (mod := cur.readStringLiteral()) {
                        if (std.mem.eql(u8, mod, "tools")) { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                        try ProgramScanResult.addUnique(*out.modules, alloc, mod);
                    }
                } else {
                    while (!cur.eof() && cur.peek() != ';' && cur.peek() != '\n') {
                        cur.skipWsAndComments();
                        if (isIdentStart(cur.peek())) {
                            if (std.mem.eql(u8, cur.readIdent(), "from")) {
                                cur.skipWsAndComments();
                                if (mod := cur.readStringLiteral()) {
                                    if (std.mem.eql(u8, mod, "tools")) { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                                    try ProgramScanResult.addUnique(*out.modules, alloc, mod);
                                }
                                break;
                            }
                        } else { * = cur.advance(); }
                    }
                }
                prev_was_dot = false; prev_word_len = 0; continue;
            }
            if (std.mem.eql(u8, word, "require") && !prev_was_dot) {
                cur.skipWsAndComments();
                if (cur.peek() == '(') {
                    * = cur.advance(); cur.skipWsAndComments();
                    if (mod := cur.readStringLiteral()) {
                        if (std.mem.eql(u8, mod, "tools")) { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                        try ProgramScanResult.addUnique(*out.modules, alloc, mod);
                    } else { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_IMPORT_TOOLS, id_loc); return out; }
                }
                prev_was_dot = false; prev_word_len = 0; continue;
            }
            if (std.mem.eql(u8, word, "tools") && !prev_was_dot && !tools_shadowed) {
                let path_buf = OwnedBytes.init(alloc);
                defer path_buf.deinit();
                let seg_count: usize = 0;
                while (true) {
                    cur.skipWsAndComments();
                    if (cur.peek() == '?' && cur.peekAt(1) == '.') { * = cur.advance(); * = cur.advance(); cur.skipWsAndComments(); }
                    else if (cur.peek() == '.') { * = cur.advance(); cur.skipWsAndComments(); }
                    else if (cur.peek() != '[') { break; }
                    if (cur.peek() == '[') {
                        * = cur.advance(); cur.skipWsAndComments();
                        const b_loc = cur.loc();
                        const lit = cur.readStringLiteral() orelse { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_DYNAMIC_TOOLS, b_loc); return out; };
                        cur.skipWsAndComments();
                        if (cur.peek() != ']') { try out.fail(DiagnosticKind.ParseError, "Expected closing ']' in tool bracket access.", cur.loc()); return out; }
                        * = cur.advance();
                        if (seg_count > 0) try pushByte(*path_buf, '.');
                        try pushBytes(*path_buf, lit);
                        seg_count += 1;
                        continue;
                    }
                    if (cur.peek() == '(') break;
                    const seg = cur.readIdent();
                    if (seg.len == 0) { try out.fail(DiagnosticKind.ParseError, "Expected identifier after '.' on tools.", cur.loc()); return out; }
                    if (seg_count > 0) try pushByte(*path_buf, '.');
                    try pushBytes(*path_buf, seg);
                    seg_count += 1;
                }
                cur.skipWsAndComments();
                if (seg_count == 0 || cur.peek() != '(') { try out.fail(DiagnosticKind.UnsupportedSyntax, ERR_NO_ALIAS_TOOLS, id_loc); return out; }
                try ProgramScanResult.addUnique(*out.tools, alloc, path_buf.asSlice());
                prev_was_dot = false; prev_word_len = 0; continue;
            }
            const copy_n = if (word.len < prev_word_buf.len) word.len else prev_word_buf.len;
            if (copy_n > 0) @memcpy(prev_word_buf[0..copy_n], word[0..copy_n]);
            prev_word_len = copy_n; prev_was_dot = false; continue;
        }
        prev_was_dot = (c == '.');
        if (c != '.') prev_word_len = 0;
        * = cur.advance();
    }
    return out;
}

// ============================================================================
// PART B: Tool Catalog, Namespaces, Extensions, Schema Rendering & BM25 Search
// ============================================================================

pub enum ToolExecKind { Standard, Idempotent, Durable }
pub enum SchemaTypeKind { String, Number, Integer, Boolean, Null, Array, Object, Void, Unknown }

pub fn schemaTypeName(kind: SchemaTypeKind): []const u8 {
    return switch (kind) {
        .String => "string", .Number, .Integer => "number", .Boolean => "boolean", .Null => "null",
        .Array => "Array<unknown>", .Object => "Record<string, unknown>", .Void => "void", .Unknown => "unknown",
    };
}

pub struct SchemaField {
    pub name: OwnedBytes,
    pub description: OwnedBytes,
    pub type_kind: SchemaTypeKind = SchemaTypeKind.Unknown,
    pub required: bool = false,
    pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, desc: []const u8, tk: SchemaTypeKind, required: bool): SchemaField ! EngineError {
        let out = SchemaField { .name = OwnedBytes.init(alloc), .description = OwnedBytes.init(alloc), .type_kind = tk, .required = required, .active = true };
        errdefer out.deinit();
        try pushBytes(*out.name, name);
        try pushBytes(*out.description, desc);
        return out;
    }
    ~init() { if (_.active) { _.name.deinit(); _.description.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}
type SchemaFieldVec = ManagedVec<SchemaField>;

pub struct ToolDef {
    pub path: OwnedBytes,
    pub description: OwnedBytes,
    pub namespace_desc: OwnedBytes,
    pub exec_kind: ToolExecKind = ToolExecKind.Standard,
    pub freeform: bool = false,
    pub output_type: SchemaTypeKind = SchemaTypeKind.Unknown,
    pub fields: SchemaFieldVec,
    pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, path: []const u8, desc: []const u8, ns_desc: []const u8, exec_kind: ToolExecKind, freeform: bool, output_type: SchemaTypeKind): ToolDef ! EngineError {
        let out = ToolDef {
            .path = OwnedBytes.init(alloc), .description = OwnedBytes.init(alloc), .namespace_desc = OwnedBytes.init(alloc),
            .exec_kind = exec_kind, .freeform = freeform, .output_type = output_type, .fields = SchemaFieldVec.init(alloc), .active = true,
        };
        errdefer out.deinit();
        try pushBytes(*out.path, path);
        try pushBytes(*out.description, desc);
        try pushBytes(*out.namespace_desc, ns_desc);
        return out;
    }
    ~init() {
        if (_.active) {
            _.path.deinit(); _.description.deinit(); _.namespace_desc.deinit();
            for (*f of _.fields.asMutSlice()) { f.deinit(); }
            _.fields.deinit(); _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn addField(*_, alloc: std.mem.Allocator, name: []const u8, desc: []const u8, tk: SchemaTypeKind, required: bool): void ! EngineError {
        let field = try SchemaField.init(alloc, name, desc, tk, required);
        _.fields.push(field) catch { field.deinit(); return EngineError.OutOfMemory; };
    }
}
/// Renders `tools.a.b` or `tools["a-b"].c` (1:1 `toolExpression`).
pub fn renderToolExpression(alloc: std.mem.Allocator, path: []const u8): OwnedBytes ! EngineError {
    let out = try cloneOwned(alloc, "tools");
    errdefer out.deinit();
    let pos: usize = 0;
    while (pos <= path.len) {
        let dot = pos;
        while (dot < path.len && path[dot] != '.') : (dot += 1) {}
        const seg = path[pos..dot];
        if (isValidIdentifierSegment(seg)) { try pushByte(*out, '.'); try pushBytes(*out, seg); }
        else { try pushBytes(*out, "[\""); try pushBytes(*out, seg); try pushBytes(*out, "\"]"); }
        if (dot >= path.len) break;
        pos = dot + 1;
    }
    return out;
}
/// Renders a TypeScript call signature for a tool (1:1 `describeTool` / `tool-schema.ts`).
pub fn renderToolSignature(alloc: std.mem.Allocator, tool: *const ToolDef): OwnedBytes ! EngineError {
    let out = try renderToolExpression(alloc, tool.path.asSlice());
    errdefer out.deinit();
    const fields = tool.fields.asSlice();
    if (tool.freeform && fields.len == 1 && fields[0].required && fields[0].type_kind == SchemaTypeKind.String) {
        try pushByte(*out, '(');
        const fname = fields[0].name.asSlice();
        try pushBytes(*out, if (isValidIdentifierSegment(fname)) fname else "input");
        try pushBytes(*out, ": string): Promise<");
        try pushBytes(*out, schemaTypeName(tool.output_type));
        try pushByte(*out, '>');
        return out;
    }
    if (fields.len == 0) {
        try pushBytes(*out, "(): Promise<");
        try pushBytes(*out, schemaTypeName(tool.output_type));
        try pushByte(*out, '>');
        return out;
    }
    try pushBytes(*out, "({ ");
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        if (i > 0) try pushBytes(*out, "; ");
        const f = fields[i];
        const fname = f.name.asSlice();
        if (isValidIdentifierSegment(fname)) { try pushBytes(*out, fname); }
        else { try pushByte(*out, '"'); try pushBytes(*out, fname); try pushByte(*out, '"'); }
        if (!f.required) try pushByte(*out, '?');
        try pushBytes(*out, ": ");
        try pushBytes(*out, schemaTypeName(f.type_kind));
    }
    try pushBytes(*out, " }): Promise<");
    try pushBytes(*out, schemaTypeName(tool.output_type));
    try pushByte(*out, '>');
    return out;
}
/// 1:1 plural stemmer (`stem` in `tool-runtime.ts`).
pub fn stemWord(alloc: std.mem.Allocator, word: []const u8): OwnedBytes ! EngineError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (word.len > 4 && std.mem.endsWith(u8, word, "ies")) {
        try pushBytes(*out, word[0 .. word.len - 3]); try pushByte(*out, 'y'); return out;
    }
    if (word.len > 4 && std.mem.endsWith(u8, word, "es")) {
        const pre = word[0 .. word.len - 2];
        if (std.mem.endsWith(u8, pre, "ss") || std.mem.endsWith(u8, pre, "sh") ||
            std.mem.endsWith(u8, pre, "ch") || std.mem.endsWith(u8, pre, "us") ||
            (pre.len > 0 && (pre[pre.len - 1] == 'x' || pre[pre.len - 1] == 'z'))) {
            try pushBytes(*out, pre); return out;
        }
    }
    if (word.len > 2 && word[word.len - 1] == 's' &&
        !std.mem.endsWith(u8, word, "ss") && !std.mem.endsWith(u8, word, "us") && !std.mem.endsWith(u8, word, "is")) {
        try pushBytes(*out, word[0 .. word.len - 1]); return out;
    }
    try pushBytes(*out, word);
    return out;
}
/// Splits camelCase and non-alphanumerics, lowercases, and stems each token (1:1 `searchWords`).
pub fn tokenizeSearchWords(alloc: std.mem.Allocator, text: []const u8): ByteVec ! EngineError {
    let words = ByteVec.init(alloc);
    errdefer deinitByteVec(*words);
    let cur = OwnedBytes.init(alloc);
    defer cur.deinit();
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        const is_alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!is_alnum) {
            if (cur.asSlice().len > 0) {
                let stemmed = try stemWord(alloc, cur.asSlice());
                words.push(stemmed) catch { stemmed.deinit(); return EngineError.OutOfMemory; };
                cur.clear();
            }
            continue;
        }
        if (c >= 'A' && c <= 'Z' && cur.asSlice().len > 0) {
            const prev = text[i - 1];
            if ((prev >= 'a' && prev <= 'z') || (prev >= '0' && prev <= '9')) {
                let stemmed = try stemWord(alloc, cur.asSlice());
                words.push(stemmed) catch { stemmed.deinit(); return EngineError.OutOfMemory; };
                cur.clear();
            }
        }
        try pushByte(*cur, asciiLower(c));
    }
    if (cur.asSlice().len > 0) {
        let stemmed = try stemWord(alloc, cur.asSlice());
        words.push(stemmed) catch { stemmed.deinit(); return EngineError.OutOfMemory; };
    }
    return words;
}

pub struct ExtensionDef {
    pub name: OwnedBytes, pub global_name: OwnedBytes, pub module_alias: OwnedBytes, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, global_name: []const u8, module_alias: []const u8): ExtensionDef ! EngineError {
        let out = ExtensionDef { .name = OwnedBytes.init(alloc), .global_name = OwnedBytes.init(alloc), .module_alias = OwnedBytes.init(alloc), .active = true };
        errdefer out.deinit();
        try pushBytes(*out.name, name); try pushBytes(*out.global_name, global_name); try pushBytes(*out.module_alias, module_alias);
        return out;
    }
    ~init() { if (_.active) { _.name.deinit(); _.global_name.deinit(); _.module_alias.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}

pub struct SearchHit {
    pub path: OwnedBytes, pub expression: OwnedBytes, pub description: OwnedBytes, pub signature: OwnedBytes, pub score: f64 = 0.0, pub active: bool = true,
    ~init() { if (_.active) { _.path.deinit(); _.expression.deinit(); _.description.deinit(); _.signature.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}
type SearchHitVec = ManagedVec<SearchHit>;
pub struct SearchPage {
    pub items: SearchHitVec, pub remaining: usize = 0, pub has_next: bool = false, pub next_offset: usize = 0, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): SearchPage { return SearchPage { .items = SearchHitVec.init(alloc), .active = true }; }
    ~init() { if (_.active) { for (*it of _.items.asMutSlice()) { it.deinit(); } _.items.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn count(): usize { return _.items.len; }
}
type ToolDefVec = ManagedVec<ToolDef>;
type ExtensionDefVec = ManagedVec<ExtensionDef>;
struct RankedIndex { idx: usize, score: f64 }
type RankedIndexVec = ManagedVec<RankedIndex>;

pub struct ToolCatalog {
    alloc: std.mem.Allocator, tools: ToolDefVec, extensions: ExtensionDefVec, active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): ToolCatalog {
        return ToolCatalog { .alloc = alloc, .tools = ToolDefVec.init(alloc), .extensions = ExtensionDefVec.init(alloc), .active = true };
    }
    ~init() {
        if (_.active) {
            for (*t of _.tools.asMutSlice()) { t.deinit(); } _.tools.deinit();
            for (*e of _.extensions.asMutSlice()) { e.deinit(); } _.extensions.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn toolCount(): usize { return _.tools.len; }
    pub fn extensionCount(): usize { return _.extensions.len; }
    pub fn registerTool(*_, path: []const u8, desc: []const u8, ns_desc: []const u8, exec_kind: ToolExecKind, freeform: bool, output_type: SchemaTypeKind): (*ToolDef) ! EngineError {
        if (path.len == 0) return EngineError.EmptyToolSegment;
        let pos: usize = 0;
        while (pos <= path.len) {
            let dot = pos;
            while (dot < path.len && path[dot] != '.') : (dot += 1) {}
            if (dot == pos) return EngineError.EmptyToolSegment;
            if (dot >= path.len) break;
            pos = dot + 1;
        }
        let owned_tool = try ToolDef.init(_.alloc, path, desc, ns_desc, exec_kind, freeform, output_type);
        let slice = _.tools.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].path.asSlice(), path)) {
                slice[i].deinit();
                slice[i] = owned_tool;
                return *slice[i];
            }
        }
        _.tools.push(owned_tool) catch { owned_tool.deinit(); return EngineError.OutOfMemory; };
        return *_.tools.asMutSlice()[_.tools.len - 1];
    }
    pub fn registerExtension(*_, name: []const u8, global_name: []const u8, module_alias: []const u8): void ! EngineError {
        if (std.mem.eql(u8, global_name, "tools") || std.mem.eql(u8, global_name, "search") || std.mem.eql(u8, global_name, "globalThis")) {
            return EngineError.DuplicateGlobal;
        }
        for (ext of _.extensions.asSlice()) {
            if (std.mem.eql(u8, ext.global_name.asSlice(), global_name)) return EngineError.DuplicateGlobal;
        }
        let item = try ExtensionDef.init(_.alloc, name, global_name, module_alias);
        _.extensions.push(item) catch { item.deinit(); return EngineError.OutOfMemory; };
    }
    pub fn resolveModuleGlobal(module_name: []const u8): ([]const u8)? {
        const exts = _.extensions.asSlice();
        let i: usize = exts.len;
        while (i > 0) {
            i -= 1;
            if (exts[i].module_alias.asSlice().len > 0 && std.mem.eql(u8, exts[i].module_alias.asSlice(), module_name)) {
                return exts[i].global_name.asSlice();
            }
        }
        return null;
    }
    pub fn findTool(path: []const u8): (*const ToolDef)? {
        const slice = _.tools.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].path.asSlice(), path)) return *slice[i];
        }
        return null;
    }
    fn matchesNamespace(path: []const u8, ns: []const u8): bool {
        if (ns.len == 0 || std.mem.eql(u8, path, ns)) return true;
        return path.len > ns.len && std.mem.startsWith(u8, path, ns) && path[ns.len] == '.';
    }
    fn scoreFieldMatch(words: *const ByteVec, term: []const u8, field_weight: f64): f64 {
        const len_f: f64 = @floatFromInt(if (words.len == 0) 1 else words.len);
        const norm = 1.0 - BM25_B + (BM25_B * len_f / 4.0);
        let tf: f64 = 0.0;
        for (w of words.asSlice()) {
            const ws = w.asSlice();
            if (std.mem.eql(u8, ws, term)) { tf += 1.0; }
            else if (term.len >= 4 && ws.len > term.len && std.mem.startsWith(u8, ws, term)) { tf += BM25_PREFIX_WEIGHT; }
        }
        if (tf <= 0.0) return 0.0;
        const w_tf = (field_weight * tf) / norm;
        return (w_tf * (BM25_K1 + 1.0)) / (w_tf + BM25_K1);
    }
    /// Field-weighted BM25 + brevity-boosted paginated tool discovery (1:1 `makeSearchTool`).
    pub fn search(alloc: std.mem.Allocator, raw_query: []const u8, raw_ns: []const u8, limit_in: usize, offset: usize): SearchPage ! EngineError {
        let page = SearchPage.init(alloc);
        errdefer page.deinit();
        const limit = if (limit_in == 0) DEFAULT_SEARCH_LIMIT else limit_in;
        let ns = trimAscii(raw_ns);
        if (std.mem.eql(u8, ns, "tools")) { ns = ""; }
        else if (std.mem.startsWith(u8, ns, "tools.")) { ns = ns[6..]; }
        const trimmed = trimAscii(raw_query);
        const path_query = if (std.mem.startsWith(u8, trimmed, "tools.")) trimmed[6..] else trimmed;
        const all_tools = _.tools.asSlice();
        if (path_query.len > 0) {
            let ti: usize = 0;
            while (ti < all_tools.len) : (ti += 1) {
                const t = *all_tools[ti];
                if (!_.matchesNamespace(t.path.asSlice(), ns)) continue;
                if (std.mem.eql(u8, t.path.asSlice(), path_query)) {
                    let hit = SearchHit {
                        .path = try cloneOwned(alloc, t.path.asSlice()),
                        .expression = try renderToolExpression(alloc, t.path.asSlice()),
                        .description = try cloneOwned(alloc, t.description.asSlice()),
                        .signature = try renderToolSignature(alloc, t),
                        .score = 100.0, .active = true,
                    };
                    page.items.push(hit) catch { hit.deinit(); return EngineError.OutOfMemory; };
                    return page;
                }
            }
        }
        let query_terms = try tokenizeSearchWords(alloc, path_query);
        defer deinitByteVec(*query_terms);
        let ranked = RankedIndexVec.init(alloc);
        defer ranked.deinit();
        let idx: usize = 0;
        while (idx < all_tools.len) : (idx += 1) {
            const t = *all_tools[idx];
            const path = t.path.asSlice();
            if (!_.matchesNamespace(path, ns)) continue;
            if (query_terms.len == 0) {
                ranked.push(RankedIndex { .idx = idx, .score = 0.0 }) catch return EngineError.OutOfMemory;
                continue;
            }
            let last_dot: usize = path.len;
            let k: usize = path.len;
            while (k > 0) { k -= 1; if (path[k] == '.') { last_dot = k; break; } }
            const ns_part = if (last_dot < path.len) path[0..last_dot] else "";
            const name_part = if (last_dot < path.len) path[last_dot + 1 ..] else path;
            let name_words = try tokenizeSearchWords(alloc, name_part); defer deinitByteVec(*name_words);
            let ns_words = try tokenizeSearchWords(alloc, ns_part); defer deinitByteVec(*ns_words);
            let desc_words = try tokenizeSearchWords(alloc, t.description.asSlice()); defer deinitByteVec(*desc_words);
            let ns_desc_words = try tokenizeSearchWords(alloc, t.namespace_desc.asSlice()); defer deinitByteVec(*ns_desc_words);
            let param_buf = OwnedBytes.init(alloc); defer param_buf.deinit();
            for (f of t.fields.asSlice()) { try pushBytes(*param_buf, f.name.asSlice()); try pushByte(*param_buf, ' '); }
            let param_words = try tokenizeSearchWords(alloc, param_buf.asSlice()); defer deinitByteVec(*param_words);
            let total_score: f64 = 0.0;
            for (term of query_terms.asSlice()) {
                const ts = term.asSlice();
                let term_best = _.scoreFieldMatch(*name_words, ts, 3.0);
                const s_ns = _.scoreFieldMatch(*ns_words, ts, 2.0); if (s_ns > term_best) term_best = s_ns;
                const s_desc = _.scoreFieldMatch(*desc_words, ts, 1.0); if (s_desc > term_best) term_best = s_desc;
                const s_nsd = _.scoreFieldMatch(*ns_desc_words, ts, 0.4); if (s_nsd > term_best) term_best = s_nsd;
                const s_par = _.scoreFieldMatch(*param_words, ts, 0.3); if (s_par > term_best) term_best = s_par;
                total_score += term_best;
            }
            if (total_score > 0.0) {
                const name_len_f: f64 = @floatFromInt(if (name_words.len == 0) 1 else name_words.len);
                ranked.push(RankedIndex { .idx = idx, .score = total_score * (1.0 + BM25_BREVITY_BOOST / name_len_f) }) catch return EngineError.OutOfMemory;
            }
        }
        let r_slice = ranked.asMutSlice();
        let a: usize = 0;
        while (a < r_slice.len) : (a += 1) {
            let best_i = a;
            let b = a + 1;
            while (b < r_slice.len) : (b += 1) {
                const better = r_slice[b].score > r_slice[best_i].score;
                const tie = r_slice[b].score == r_slice[best_i].score &&
                    std.mem.order(u8, all_tools[r_slice[b].idx].path.asSlice(), all_tools[r_slice[best_i].idx].path.asSlice()) == .lt;
                if (better || tie) best_i = b;
            }
            if (best_i != a) { const tmp = r_slice[a]; r_slice[a] = r_slice[best_i]; r_slice[best_i] = tmp; }
        }
        const start = if (offset < r_slice.len) offset else r_slice.len;
        const end = if (start + limit < r_slice.len) start + limit else r_slice.len;
        let cur_i = start;
        while (cur_i < end) : (cur_i += 1) {
            const t = *all_tools[r_slice[cur_i].idx];
            let hit = SearchHit {
                .path = try cloneOwned(alloc, t.path.asSlice()),
                .expression = try renderToolExpression(alloc, t.path.asSlice()),
                .description = try cloneOwned(alloc, t.description.asSlice()),
                .signature = try renderToolSignature(alloc, t),
                .score = r_slice[cur_i].score, .active = true,
            };
            page.items.push(hit) catch { hit.deinit(); return EngineError.OutOfMemory; };
        }
        page.remaining = if (r_slice.len > end) r_slice.len - end else 0;
        page.has_next = page.remaining > 0;
        page.next_offset = if (page.has_next) end else 0;
        return page;
    }
    pub fn diagnoseUnknownTool(alloc: std.mem.Allocator, path: []const u8): DiagnosticEntry ! EngineError {
        let under = try _.search(alloc, "", path, 3, 0);
        defer under.deinit();
        let msg = OwnedBytes.init(alloc);
        defer msg.deinit();
        if (under.count() > 0) {
            try pushBytes(*msg, "Tool '"); try pushBytes(*msg, path);
            try pushBytes(*msg, "' is not callable, it is a namespace. Did you mean ");
            try pushBytes(*msg, under.items.asSlice()[0].expression.asSlice()); try pushBytes(*msg, "?");
            let diag = try DiagnosticEntry.init(alloc, DiagnosticKind.UnknownTool, msg.asSlice());
            errdefer diag.deinit();
            try diag.addSuggestion(alloc, "Use search to list tools in this namespace.");
            return diag;
        }
        let closest = try _.search(alloc, path, "", 1, 0);
        defer closest.deinit();
        try pushBytes(*msg, "Unknown tool '"); try pushBytes(*msg, path);
        if (closest.count() > 0) {
            try pushBytes(*msg, "'. Did you mean "); try pushBytes(*msg, closest.items.asSlice()[0].expression.asSlice()); try pushBytes(*msg, "?");
        } else { try pushBytes(*msg, "'."); }
        let diag = try DiagnosticEntry.init(alloc, DiagnosticKind.UnknownTool, msg.asSlice());
        errdefer diag.deinit();
        try diag.addSuggestion(alloc, "Use search to find available tools.");
        return diag;
    }
}

// ============================================================================
// PART C: Persistent Execution State Machine, Hooks, Idempotency & Truncation
// ============================================================================

pub enum RunPhase { Pending, Running, Suspended, Completed, Failed, Interrupted }
pub enum SessionBindingKind { Value, Function, Class, Unloaded }

pub struct SessionBinding {
    pub name: OwnedBytes, pub kind: SessionBindingKind = SessionBindingKind.Value,
    pub byte_size: usize = 0, pub unloaded: bool = false, pub blob_id: OwnedBytes, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, kind: SessionBindingKind, byte_size: usize): SessionBinding ! EngineError {
        let out = SessionBinding { .name = OwnedBytes.init(alloc), .kind = kind, .byte_size = byte_size, .blob_id = OwnedBytes.init(alloc), .active = true };
        errdefer out.deinit();
        try pushBytes(*out.name, name);
        return out;
    }
    ~init() { if (_.active) { _.name.deinit(); _.blob_id.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}

pub struct CallRecord {
    pub name: OwnedBytes, pub key: OwnedBytes, pub run_id: OwnedBytes,
    pub idempotent: bool = false, pub before_fired: bool = false, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, run_id: []const u8, call_id: []const u8, idempotent: bool): CallRecord ! EngineError {
        let out = CallRecord { .name = OwnedBytes.init(alloc), .key = OwnedBytes.init(alloc), .run_id = OwnedBytes.init(alloc), .idempotent = idempotent, .active = true };
        errdefer out.deinit();
        try pushBytes(*out.name, name); try pushBytes(*out.run_id, run_id);
        try pushBytes(*out.key, run_id); try pushByte(*out.key, ':'); try pushBytes(*out.key, call_id);
        return out;
    }
    ~init() { if (_.active) { _.name.deinit(); _.key.deinit(); _.run_id.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}
type SessionBindingVec = ManagedVec<SessionBinding>;
type CallRecordVec = ManagedVec<CallRecord>;
/// Persistent Codemode execution state machine for a Capdux Container Dux session.
pub struct CodemodeExecutionEngine {
    alloc: std.mem.Allocator, pub limits: ExecutionLimits = ExecutionLimits {},
    pub phase: RunPhase = RunPhase.Pending, pub active_run_id: OwnedBytes,
    pub started_at_ms: i64 = 0, pub active_elapsed_ms: u64 = 0,
    pub in_host_call: bool = false, pub truncated: bool = false,
    pub output: OwnedBytes, pub logs: ByteVec, pub bindings: SessionBindingVec, pub calls: CallRecordVec, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, limits: ExecutionLimits): CodemodeExecutionEngine ! EngineError {
        try limits.validate();
        return CodemodeExecutionEngine {
            .alloc = alloc, .limits = limits, .active_run_id = OwnedBytes.init(alloc), .output = OwnedBytes.init(alloc),
            .logs = ByteVec.init(alloc), .bindings = SessionBindingVec.init(alloc), .calls = CallRecordVec.init(alloc), .active = true,
        };
    }
    ~init() {
        if (_.active) {
            _.active_run_id.deinit(); _.output.deinit(); deinitByteVec(*_.logs);
            for (*b of _.bindings.asMutSlice()) { b.deinit(); } _.bindings.deinit();
            for (*c of _.calls.asMutSlice()) { c.deinit(); } _.calls.deinit();
            _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn beginRun(*_, run_id: []const u8, now_ms: i64): void ! EngineError {
        if (_.phase == RunPhase.Running) return EngineError.InvalidRunState;
        _.active_run_id.clear(); try pushBytes(*_.active_run_id, run_id);
        _.started_at_ms = now_ms; _.active_elapsed_ms = 0; _.in_host_call = false; _.truncated = false;
        _.output.clear();
        for (*l of _.logs.asMutSlice()) { l.deinit(); }
        _.logs.clear();
        _.phase = RunPhase.Running;
    }
    pub fn checkTimeout(*_, now_ms: i64): void ! EngineError {
        if (!_.limits.has_timeout || _.phase != RunPhase.Running) return;
        const delta: u64 = if (now_ms > _.started_at_ms) @intCast(now_ms - _.started_at_ms) else 0;
        if (_.active_elapsed_ms + delta > _.limits.timeout_ms) { _.phase = RunPhase.Failed; return EngineError.TimeoutExceeded; }
    }
    pub fn callCountForRun(run_id: []const u8): u32 {
        let count: u32 = 0;
        for (c of _.calls.asSlice()) { if (std.mem.eql(u8, c.run_id.asSlice(), run_id)) count += 1; }
        return count;
    }
    /// Admits a tool call against per-runId `max_tool_calls`, enforcing `beforeOnce` idempotency.
    pub fn admitToolCall(*_, run_id: []const u8, call_id: []const u8, tool_path: []const u8, idempotent: bool, now_ms: i64): bool ! EngineError {
        if (_.phase != RunPhase.Running) return EngineError.InvalidRunState;
        try _.checkTimeout(now_ms);
        let full_key = OwnedBytes.init(_.alloc); defer full_key.deinit();
        try pushBytes(*full_key, run_id); try pushByte(*full_key, ':'); try pushBytes(*full_key, call_id);
        for (*c of _.calls.asMutSlice()) {
            if (std.mem.eql(u8, c.key.asSlice(), full_key.asSlice())) {
                if (idempotent) { const fire = !c.before_fired; c.before_fired = true; return fire; }
                break;
            }
        }
        if (_.limits.has_max_tool_calls && _.callCountForRun(run_id) >= _.limits.max_tool_calls) {
            return EngineError.ToolCallLimitExceeded;
        }
        let rec = try CallRecord.init(_.alloc, tool_path, run_id, call_id, idempotent);
        rec.before_fired = true;
        _.calls.push(rec) catch { rec.deinit(); return EngineError.OutOfMemory; };
        return true;
    }
    pub fn takeToolCalls(*_, alloc: std.mem.Allocator, run_id: []const u8): ByteVec ! EngineError {
        let matched = ByteVec.init(alloc);
        errdefer deinitByteVec(*matched);
        let i: usize = 0;
        while (i < _.calls.len) {
            if (std.mem.eql(u8, _.calls.asSlice()[i].run_id.asSlice(), run_id)) {
                let name = try cloneOwned(alloc, _.calls.asSlice()[i].name.asSlice());
                matched.push(name) catch { name.deinit(); return EngineError.OutOfMemory; };
                let rem = _.calls.orderedRemove(i).?; rem.deinit();
            } else { i += 1; }
        }
        return matched;
    }
    pub fn appendOutput(*_, chunk: []const u8): void ! EngineError {
        if (!_.limits.has_max_output_bytes) return pushBytes(*_.output, chunk);
        const cur_len = _.output.asSlice().len;
        if (cur_len >= _.limits.max_output_bytes) { if (chunk.len > 0) _.truncated = true; return; }
        const avail = _.limits.max_output_bytes - cur_len;
        if (chunk.len <= avail) return pushBytes(*_.output, chunk);
        let cut = avail;
        while (cut > 0 && (chunk[cut] & 0xC0) == 0x80) : (cut -= 1) {}
        try pushBytes(*_.output, chunk[0..cut]);
        _.truncated = true;
    }
    pub fn setBinding(*_, name: []const u8, kind: SessionBindingKind, byte_size: usize): void ! EngineError {
        for (*b of _.bindings.asMutSlice()) {
            if (std.mem.eql(u8, b.name.asSlice(), name)) {
                b.kind = kind; b.byte_size = byte_size; b.unloaded = false; b.blob_id.clear(); return;
            }
        }
        let b = try SessionBinding.init(_.alloc, name, kind, byte_size);
        _.bindings.push(b) catch { b.deinit(); return EngineError.OutOfMemory; };
    }
    pub fn unloadBindings(*_, blob_prefix: []const u8): usize ! EngineError {
        let count: usize = 0;
        for (*b of _.bindings.asMutSlice()) {
            if (!b.unloaded) {
                b.unloaded = true; b.kind = SessionBindingKind.Unloaded; b.blob_id.clear();
                try pushBytes(*b.blob_id, blob_prefix); try pushBytes(*b.blob_id, b.name.asSlice());
                count += 1;
            }
        }
        return count;
    }
    pub fn trimBindings(*_, max_total_bytes: usize): usize {
        let total: usize = 0;
        for (b of _.bindings.asSlice()) { if (!b.unloaded) total += b.byte_size; }
        let evicted: usize = 0;
        while (total > max_total_bytes && _.bindings.len > 0) {
            let max_idx: usize = 0; let max_sz: usize = 0; let found = false;
            let i: usize = 0;
            while (i < _.bindings.len) : (i += 1) {
                const b = _.bindings.asSlice()[i];
                if (!b.unloaded && b.byte_size >= max_sz) { max_sz = b.byte_size; max_idx = i; found = true; }
            }
            if (!found) break;
            total -= max_sz;
            let rem = _.bindings.orderedRemove(max_idx).?; rem.deinit();
            evicted += 1;
        }
        return evicted;
    }
    pub fn suspendRun(*_, alloc: std.mem.Allocator, now_ms: i64, max_bytes: usize): OwnedBytes ! EngineError {
        if (_.phase != RunPhase.Running) return EngineError.InvalidRunState;
        if (_.in_host_call) return EngineError.SuspendBlockedByHostCall;
        const delta: u64 = if (now_ms > _.started_at_ms) @intCast(now_ms - _.started_at_ms) else 0;
        const next_elapsed = _.active_elapsed_ms + delta;
        let snap = OwnedBytes.init(alloc);
        errdefer snap.deinit();
        try pushBytes(*snap, SNAPSHOT_MAGIC);
        try pushBytes(*snap, "run="); try pushBytes(*snap, _.active_run_id.asSlice());
        try pushBytes(*snap, "\nelapsed="); try appendU64(*snap, next_elapsed);
        try pushBytes(*snap, "\nbindings="); try appendU64(*snap, _.bindings.len);
        try pushBytes(*snap, "\ncalls="); try appendU64(*snap, _.calls.len);
        try pushByte(*snap, '\n');
        if (max_bytes > 0 && snap.asSlice().len > max_bytes) return EngineError.SnapshotTooLarge;
        _.active_elapsed_ms = next_elapsed; _.phase = RunPhase.Suspended;
        return snap;
    }
    pub fn resumeRun(*_, snapshot: []const u8, now_ms: i64): void ! EngineError {
        if (!std.mem.startsWith(u8, snapshot, SNAPSHOT_MAGIC)) return EngineError.InvalidSnapshot;
        if (_.phase != RunPhase.Suspended && _.phase != RunPhase.Pending) return EngineError.InvalidRunState;
        _.started_at_ms = now_ms; _.phase = RunPhase.Running;
    }
    pub fn finishRun(*_, succeeded: bool) { _.phase = if (succeeded) RunPhase.Completed else RunPhase.Failed; }
}

// ============================================================================
// PART D: OpenAPI 3.x Spec -> Codemode Planner & Request Builder (openapi/*.ts)
// ============================================================================

pub enum HttpMethod { GET, POST, PUT, PATCH, DELETE, HEAD, OPTIONS, TRACE }
pub enum ParamLocation { Path, Query, Header, Body }
pub enum ParamStyle { Simple, Form, DeepObject }
pub enum AuthCredentialKind { Bearer, Basic, ApiKeyHeader, ApiKeyQuery, ApiKeyCookie, CustomHeader }

pub fn isJsonMediaType(media_type: []const u8): bool {
    let end = media_type.len;
    let i: usize = 0;
    while (i < media_type.len) : (i += 1) { if (media_type[i] == ';') { end = i; break; } }
    const essence = trimAscii(media_type[0..end]);
    if (eqlIgnoreCase(essence, "application/json")) return true;
    return essence.len > 5 && eqlIgnoreCase(essence[essence.len - 5 ..], "+json");
}

pub fn encodeUriComponentRfc3986(alloc: std.mem.Allocator, input: []const u8): OwnedBytes ! EngineError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    const hex: []const u8 = "0123456789ABCDEF";
    for (c of input) {
        const unres = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (unres) { try pushByte(*out, c); }
        else { try pushByte(*out, '%'); try pushByte(*out, hex[(c >> 4) & 0x0F]); try pushByte(*out, hex[c & 0x0F]); }
    }
    return out;
}

pub struct OpenApiParam {
    pub name: []const u8,
    pub value: []const u8,
    pub location: ParamLocation,
    pub required: bool = false,
    pub style: ParamStyle = ParamStyle.Simple,
}
/// Builds an OpenAPI request URL with RFC 3986 encoding, traversal guard (`.`/`..`), & query serialization.
pub fn buildOpenApiRequestUrl(alloc: std.mem.Allocator, base_url: []const u8, path_template: []const u8, params: []const OpenApiParam): OwnedBytes ! EngineError {
    let trimmed_base = base_url;
    while (trimmed_base.len > 0 && trimmed_base[trimmed_base.len - 1] == '/') { trimmed_base = trimmed_base[0 .. trimmed_base.len - 1]; }
    let url = try cloneOwned(alloc, trimmed_base);
    errdefer url.deinit();
    let i: usize = 0;
    while (i < path_template.len) {
        if (path_template[i] == '{') {
            let close = i + 1;
            while (close < path_template.len && path_template[close] != '}') : (close += 1) {}
            if (close >= path_template.len) return EngineError.UnresolvedPathParam;
            const pname = path_template[i + 1 .. close];
            let found_val: ([]const u8)? = null;
            for (p of params) { if (p.location == ParamLocation.Path && std.mem.eql(u8, p.name, pname)) { found_val = p.value; break; } }
            const raw_val = found_val orelse return EngineError.MissingRequiredParam;
            if (raw_val.len == 0 || std.mem.eql(u8, raw_val, ".") || std.mem.eql(u8, raw_val, "..")) return EngineError.InvalidPathParam;
            let enc = try encodeUriComponentRfc3986(alloc, raw_val); defer enc.deinit();
            try pushBytes(*url, enc.asSlice());
            i = close + 1; continue;
        }
        try pushByte(*url, path_template[i]); i += 1;
    }
    let first_q = true;
    for (p of params) {
        if (p.location != ParamLocation.Query) continue;
        if (p.required && p.value.len == 0) return EngineError.MissingRequiredParam;
        try pushByte(*url, if (first_q) '?' else '&'); first_q = false;
        let enc_k = try encodeUriComponentRfc3986(alloc, p.name); defer enc_k.deinit();
        let enc_v = try encodeUriComponentRfc3986(alloc, p.value); defer enc_v.deinit();
        try pushBytes(*url, enc_k.asSlice()); try pushByte(*url, '='); try pushBytes(*url, enc_v.asSlice());
    }
    return url;
}

pub struct OpenApiAuthSpec {
    pub kind: AuthCredentialKind,
    pub carrier_name: []const u8,
    pub secret_value: []const u8,
}

pub struct AppliedOpenApiAuth {
    pub headers: ManagedStringMap<OwnedBytes>,
    pub query: ManagedStringMap<OwnedBytes>,
    pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): AppliedOpenApiAuth {
        return AppliedOpenApiAuth { .headers = ManagedStringMap<OwnedBytes>.init(alloc), .query = ManagedStringMap<OwnedBytes>.init(alloc), .active = true };
    }
    ~init() {
        if (_.active) {
            const hs = _.headers.slotCount();
            let i: usize = 0; while (i < hs) : (i += 1) { if (_.headers.isOccupied(i)) _.headers.valuePtrAt(i).deinit(); }
            _.headers.deinit();
            const qs = _.query.slotCount();
            let j: usize = 0; while (j < qs) : (j += 1) { if (_.query.isOccupied(j)) _.query.valuePtrAt(j).deinit(); }
            _.query.deinit(); _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn getHeader(*_, k: []const u8): ([]const u8)? { if (vp := _.headers.getPtr(k)) return vp.asSlice(); return null; }
    pub fn getQuery(*_, k: []const u8): ([]const u8)? { if (vp := _.query.getPtr(k)) return vp.asSlice(); return null; }
}

pub fn applyOpenApiCredentials(alloc: std.mem.Allocator, specs: []const OpenApiAuthSpec): AppliedOpenApiAuth ! EngineError {
    let out = AppliedOpenApiAuth.init(alloc);
    errdefer out.deinit();
    for (spec of specs) {
        switch (spec.kind) {
            .ApiKeyCookie => return EngineError.UnsupportedAuthScheme,
            .Bearer => {
                if (out.headers.getPtr("authorization") != null) return EngineError.DuplicateAuthCarrier;
                let val = try cloneOwned(alloc, "Bearer "); errdefer val.deinit();
                try pushBytes(*val, spec.secret_value);
                out.headers.put("authorization", val) catch return EngineError.OutOfMemory;
            },
            .Basic => {
                if (out.headers.getPtr("authorization") != null) return EngineError.DuplicateAuthCarrier;
                let val = try cloneOwned(alloc, "Basic "); errdefer val.deinit();
                try pushBytes(*val, spec.secret_value);
                out.headers.put("authorization", val) catch return EngineError.OutOfMemory;
            },
            .ApiKeyHeader, .CustomHeader => {
                let lower_k = OwnedBytes.init(alloc); defer lower_k.deinit();
                for (c of spec.carrier_name) { try pushByte(*lower_k, asciiLower(c)); }
                if (out.headers.getPtr(lower_k.asSlice()) != null) return EngineError.DuplicateAuthCarrier;
                let val = try cloneOwned(alloc, spec.secret_value);
                out.headers.put(lower_k.asSlice(), val) catch { val.deinit(); return EngineError.OutOfMemory; };
            },
            .ApiKeyQuery => {
                if (out.query.getPtr(spec.carrier_name) != null) return EngineError.DuplicateAuthCarrier;
                let val = try cloneOwned(alloc, spec.secret_value);
                out.query.put(spec.carrier_name, val) catch { val.deinit(); return EngineError.OutOfMemory; };
            },
        }
    }
    return out;
}

// ============================================================================
// PART E: Account Store & Organization State (packages/core/src/account/sql.ts)
// ============================================================================

pub struct AccountRecord {
    pub id: OwnedBytes, pub email: OwnedBytes, pub url: OwnedBytes,
    pub access_token: OwnedBytes, pub refresh_token: OwnedBytes,
    pub token_expiry_ms: i64 = 0, pub created_at_ms: i64 = 0, pub updated_at_ms: i64 = 0, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, id: []const u8, email: []const u8, url: []const u8, access_token: []const u8, refresh_token: []const u8, expiry_ms: i64, now_ms: i64): AccountRecord ! EngineError {
        let out = AccountRecord {
            .id = OwnedBytes.init(alloc), .email = OwnedBytes.init(alloc), .url = OwnedBytes.init(alloc),
            .access_token = OwnedBytes.init(alloc), .refresh_token = OwnedBytes.init(alloc),
            .token_expiry_ms = expiry_ms, .created_at_ms = now_ms, .updated_at_ms = now_ms, .active = true,
        };
        errdefer out.deinit();
        try pushBytes(*out.id, id); try pushBytes(*out.email, email); try pushBytes(*out.url, url);
        try pushBytes(*out.access_token, access_token); try pushBytes(*out.refresh_token, refresh_token);
        return out;
    }
    ~init() { if (_.active) { _.id.deinit(); _.email.deinit(); _.url.deinit(); _.access_token.deinit(); _.refresh_token.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}
type AccountRecordVec = ManagedVec<AccountRecord>;

pub struct AccountRegistry {
    alloc: std.mem.Allocator,
    accounts: AccountRecordVec,
    active_account_id: OwnedBytes,
    active_org_id: OwnedBytes,
    active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): AccountRegistry {
        return AccountRegistry { .alloc = alloc, .accounts = AccountRecordVec.init(alloc), .active_account_id = OwnedBytes.init(alloc), .active_org_id = OwnedBytes.init(alloc), .active = true };
    }
    ~init() {
        if (_.active) {
            for (*a of _.accounts.asMutSlice()) { a.deinit(); }
            _.accounts.deinit(); _.active_account_id.deinit(); _.active_org_id.deinit(); _.active = false;
        }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn count(): usize { return _.accounts.len; }
    pub fn activeAccountId(): ([]const u8)? { return if (_.active_account_id.asSlice().len > 0) _.active_account_id.asSlice() else null; }
    pub fn activeOrgId(): ([]const u8)? { return if (_.active_org_id.asSlice().len > 0) _.active_org_id.asSlice() else null; }
    pub fn upsertAccount(*_, id: []const u8, email: []const u8, url: []const u8, access_token: []const u8, refresh_token: []const u8, expiry_ms: i64, now_ms: i64): void ! EngineError {
        if (id.len == 0 || email.len == 0 || url.len == 0) return EngineError.InvalidArgument;
        for (*a of _.accounts.asMutSlice()) {
            if (std.mem.eql(u8, a.id.asSlice(), id)) {
                a.email.clear(); try pushBytes(*a.email, email);
                a.url.clear(); try pushBytes(*a.url, url);
                a.access_token.clear(); try pushBytes(*a.access_token, access_token);
                a.refresh_token.clear(); try pushBytes(*a.refresh_token, refresh_token);
                a.token_expiry_ms = expiry_ms; a.updated_at_ms = now_ms; return;
            }
        }
        let rec = try AccountRecord.init(_.alloc, id, email, url, access_token, refresh_token, expiry_ms, now_ms);
        _.accounts.push(rec) catch { rec.deinit(); return EngineError.OutOfMemory; };
    }
    pub fn removeAccount(*_, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.accounts.len) : (i += 1) {
            if (std.mem.eql(u8, _.accounts.asSlice()[i].id.asSlice(), id)) {
                let rem = _.accounts.orderedRemove(i).?; rem.deinit();
                if (std.mem.eql(u8, _.active_account_id.asSlice(), id)) _.active_account_id.clear();
                return true;
            }
        }
        return false;
    }
    pub fn setActiveAccount(*_, id: []const u8, org_id: []const u8): void ! EngineError {
        let exists = false;
        for (a of _.accounts.asSlice()) { if (std.mem.eql(u8, a.id.asSlice(), id)) { exists = true; break; } }
        if (!exists) return EngineError.NotFound;
        _.active_account_id.clear(); try pushBytes(*_.active_account_id, id);
        _.active_org_id.clear(); if (org_id.len > 0) try pushBytes(*_.active_org_id, org_id);
    }
    pub fn isTokenExpired(id: []const u8, now_ms: i64, skew_ms: i64): bool ! EngineError {
        for (a of _.accounts.asSlice()) {
            if (std.mem.eql(u8, a.id.asSlice(), id)) {
                if (a.token_expiry_ms <= 0) return false;
                return now_ms + skew_ms >= a.token_expiry_ms;
            }
        }
        return EngineError.NotFound;
    }
    pub fn migrateLegacyControlAccount(*_, email: []const u8, url: []const u8, access_token: []const u8, refresh_token: []const u8, expiry_ms: i64, is_active: bool, now_ms: i64): void ! EngineError {
        let derived_id = OwnedBytes.init(_.alloc); defer derived_id.deinit();
        try pushBytes(*derived_id, "legacy:"); try pushBytes(*derived_id, email); try pushByte(*derived_id, '@'); try pushBytes(*derived_id, url);
        try _.upsertAccount(derived_id.asSlice(), email, url, access_token, refresh_token, expiry_ms, now_ms);
        if (is_active) try _.setActiveAccount(derived_id.asSlice(), "");
    }
}

// ============================================================================
// PART F: Experimental Feature Flags & Browser Tunnel Gateway (browser-tunnel.ts)
// ============================================================================

pub struct FeatureFlag {
    pub name: OwnedBytes, pub description: OwnedBytes, pub enabled: bool = false, pub active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, name: []const u8, desc: []const u8, enabled: bool): FeatureFlag ! EngineError {
        let out = FeatureFlag { .name = OwnedBytes.init(alloc), .description = OwnedBytes.init(alloc), .enabled = enabled, .active = true };
        errdefer out.deinit();
        try pushBytes(*out.name, name); try pushBytes(*out.description, desc);
        return out;
    }
    ~init() { if (_.active) { _.name.deinit(); _.description.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
}
type FeatureFlagVec = ManagedVec<FeatureFlag>;

pub struct FeatureFlagRegistry {
    alloc: std.mem.Allocator,
    flags: FeatureFlagVec,
    active: bool = true,
    pub static fn init(alloc: std.mem.Allocator): FeatureFlagRegistry {
        return FeatureFlagRegistry { .alloc = alloc, .flags = FeatureFlagVec.init(alloc), .active = true };
    }
    ~init() { if (_.active) { for (*f of _.flags.asMutSlice()) { f.deinit(); } _.flags.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn register(*_, name: []const u8, desc: []const u8, default_enabled: bool): void ! EngineError {
        for (*f of _.flags.asMutSlice()) { if (std.mem.eql(u8, f.name.asSlice(), name)) { f.enabled = default_enabled; return; } }
        let flag = try FeatureFlag.init(_.alloc, name, desc, default_enabled);
        _.flags.push(flag) catch { flag.deinit(); return EngineError.OutOfMemory; };
    }
    pub fn setEnabled(*_, name: []const u8, enabled: bool): void ! EngineError {
        for (*f of _.flags.asMutSlice()) { if (std.mem.eql(u8, f.name.asSlice(), name)) { f.enabled = enabled; return; } }
        return EngineError.NotFound;
    }
    pub fn isEnabled(name: []const u8): bool {
        for (f of _.flags.asSlice()) { if (std.mem.eql(u8, f.name.asSlice(), name)) return f.enabled; }
        return false;
    }
}

pub struct TunnelTicketEntry {
    pub ticket: OwnedBytes, pub session_id: OwnedBytes, pub connection_id: OwnedBytes,
    pub generation: u64 = 0, pub directory: OwnedBytes, pub workspace_id: OwnedBytes,
    pub protocol: u32 = 1, pub expires_at_ms: i64 = 0, pub active: bool = true,
    ~init() {
        if (_.active) { _.ticket.deinit(); _.session_id.deinit(); _.connection_id.deinit(); _.directory.deinit(); _.workspace_id.deinit(); _.active = false; }
    }
    pub fn deinit(*_) { _.~init(); }
}
type TunnelTicketVec = ManagedVec<TunnelTicketEntry>;
type PortVec = ManagedVec<u16>;
/// Single-use anti-replay ticket gateway for experimental browser tunnels (1:1 `browser-tunnel.ts`).
pub struct BrowserTunnelGateway {
    alloc: std.mem.Allocator,
    ttl_ms: i64 = BROWSER_TUNNEL_DEFAULT_TTL_MS,
    next_seq: u64 = 1,
    tickets: TunnelTicketVec,
    reserved_ports: PortVec,
    active: bool = true,
    pub static fn init(alloc: std.mem.Allocator, ttl_ms: i64): BrowserTunnelGateway {
        return BrowserTunnelGateway { .alloc = alloc, .ttl_ms = if (ttl_ms < 1_000) 1_000 else ttl_ms, .tickets = TunnelTicketVec.init(alloc), .reserved_ports = PortVec.init(alloc), .active = true };
    }
    ~init() {
        if (_.active) { for (*t of _.tickets.asMutSlice()) { t.deinit(); } _.tickets.deinit(); _.reserved_ports.deinit(); _.active = false; }
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn pendingCount(): usize { return _.tickets.len; }
    pub fn sweepExpired(*_, now_ms: i64): usize {
        let removed: usize = 0; let i: usize = 0;
        while (i < _.tickets.len) {
            if (_.tickets.asSlice()[i].expires_at_ms <= now_ms) { let e = _.tickets.orderedRemove(i).?; e.deinit(); removed += 1; }
            else { i += 1; }
        }
        return removed;
    }
    pub fn issueTicket(*_, alloc: std.mem.Allocator, session_id: []const u8, connection_id: []const u8, generation: u64, directory: []const u8, workspace_id: []const u8, protocol: u32, now_ms: i64): OwnedBytes ! EngineError {
        * = _.sweepExpired(now_ms);
        if (_.tickets.len >= BROWSER_TUNNEL_MAX_PENDING_TICKETS) return EngineError.TooManyPendingTickets;
        const seq = _.next_seq; _.next_seq += 1;
        let tok = OwnedBytes.init(alloc); errdefer tok.deinit();
        try pushBytes(*tok, "bt_"); try appendU64(*tok, seq); try pushByte(*tok, '_'); try appendU64(*tok, @intCast(if (now_ms > 0) now_ms else 0));
        let entry = TunnelTicketEntry {
            .ticket = try cloneOwned(_.alloc, tok.asSlice()), .session_id = try cloneOwned(_.alloc, session_id),
            .connection_id = try cloneOwned(_.alloc, connection_id), .generation = generation,
            .directory = try cloneOwned(_.alloc, directory), .workspace_id = try cloneOwned(_.alloc, workspace_id),
            .protocol = protocol, .expires_at_ms = now_ms + _.ttl_ms, .active = true,
        };
        _.tickets.push(entry) catch { entry.deinit(); return EngineError.OutOfMemory; };
        return tok;
    }
    pub fn consumeTicket(*_, ticket: []const u8, session_id: []const u8, connection_id: []const u8, directory: []const u8, workspace_id: []const u8, protocol: u32, now_ms: i64): bool {
        let i: usize = 0;
        while (i < _.tickets.len) : (i += 1) {
            const e = _.tickets.asSlice()[i];
            if (!std.mem.eql(u8, e.ticket.asSlice(), ticket)) continue;
            if (e.expires_at_ms <= now_ms) { let exp = _.tickets.orderedRemove(i).?; exp.deinit(); return false; }
            if (!std.mem.eql(u8, e.session_id.asSlice(), session_id) || !std.mem.eql(u8, e.connection_id.asSlice(), connection_id) ||
                !std.mem.eql(u8, e.directory.asSlice(), directory) || !std.mem.eql(u8, e.workspace_id.asSlice(), workspace_id) || e.protocol != protocol) {
                return false;
            }
            let used = _.tickets.orderedRemove(i).?; used.deinit();
            return true;
        }
        return false;
    }
    pub fn revokeAttachment(*_, session_id: []const u8, connection_id: []const u8, generation: u64): usize {
        let count: usize = 0; let i: usize = 0;
        while (i < _.tickets.len) {
            const e = _.tickets.asSlice()[i];
            if (std.mem.eql(u8, e.session_id.asSlice(), session_id) && std.mem.eql(u8, e.connection_id.asSlice(), connection_id) && e.generation == generation) {
                let rem = _.tickets.orderedRemove(i).?; rem.deinit(); count += 1;
            } else { i += 1; }
        }
        return count;
    }
    pub fn addReservedLocalPort(*_, port: u32): void ! EngineError {
        if (port < 1 || port > 65_535) return EngineError.InvalidPort;
        const p16: u16 = @intCast(port);
        for (p of _.reserved_ports.asSlice()) { if (p == p16) return; }
        _.reserved_ports.push(p16) catch return EngineError.OutOfMemory;
    }
    pub fn removeReservedLocalPort(*_, port: u16): bool {
        let i: usize = 0;
        while (i < _.reserved_ports.len) : (i += 1) {
            if (_.reserved_ports.asSlice()[i] == port) { * = _.reserved_ports.orderedRemove(i); return true; }
        }
        return false;
    }
    pub fn isReservedLocalPort(port: u16): bool {
        for (p of _.reserved_ports.asSlice()) { if (p == port) return true; }
        return false;
    }
}

// ============================================================================
// PART G: Image Dimension/MIME Detection & Photon Resize Policy (image/*.ts)
// ============================================================================

pub enum ImageMime { Png, Jpeg, Gif, Webp, Unsupported }

pub fn parseImageMime(mime: []const u8): ImageMime {
    if (eqlIgnoreCase(mime, "image/png")) return ImageMime.Png;
    if (eqlIgnoreCase(mime, "image/jpeg") || eqlIgnoreCase(mime, "image/jpg")) return ImageMime.Jpeg;
    if (eqlIgnoreCase(mime, "image/gif")) return ImageMime.Gif;
    if (eqlIgnoreCase(mime, "image/webp")) return ImageMime.Webp;
    return ImageMime.Unsupported;
}
pub fn isAllowedOutputImageMime(mime: []const u8): bool { return parseImageMime(mime) != ImageMime.Unsupported; }
pub fn base64EncodedLength(raw_bytes: usize): usize { return ((raw_bytes + 2) / 3) * 4; }

pub struct ImageLimits {
    pub auto_resize: bool = true,
    pub max_width: u32 = IMAGE_DEFAULT_MAX_WIDTH,
    pub max_height: u32 = IMAGE_DEFAULT_MAX_HEIGHT,
    pub max_base64_bytes: usize = IMAGE_DEFAULT_MAX_BASE64_BYTES,
}
pub struct ImageHeaderInfo { pub mime: ImageMime = ImageMime.Unsupported, pub width: u32 = 0, pub height: u32 = 0 }
fn readBe16(b: []const u8, off: usize): u32 { return (@as(u32, b[off]) << 8) | @as(u32, b[off + 1]); }
fn readBe32(b: []const u8, off: usize): u32 { return (@as(u32, b[off]) << 24) | (@as(u32, b[off + 1]) << 16) | (@as(u32, b[off + 2]) << 8) | @as(u32, b[off + 3]); }
fn readLe16(b: []const u8, off: usize): u32 { return @as(u32, b[off]) | (@as(u32, b[off + 1]) << 8); }
/// Parses binary headers for PNG (IHDR), GIF (LSD), WebP (VP8X/VP8), and JPEG (SOF0/SOF2).
pub fn detectImageHeader(raw: []const u8): ImageHeaderInfo ! EngineError {
    if (raw.len >= 24 && raw[0] == 0x89 && raw[1] == 'P' && raw[2] == 'N' && raw[3] == 'G' && raw[4] == 0x0D && raw[5] == 0x0A && raw[6] == 0x1A && raw[7] == 0x0A) {
        return ImageHeaderInfo { .mime = ImageMime.Png, .width = readBe32(raw, 16), .height = readBe32(raw, 20) };
    }
    if (raw.len >= 10 && raw[0] == 'G' && raw[1] == 'I' && raw[2] == 'F' && raw[3] == '8' && (raw[4] == '7' || raw[4] == '9') && raw[5] == 'a') {
        return ImageHeaderInfo { .mime = ImageMime.Gif, .width = readLe16(raw, 6), .height = readLe16(raw, 8) };
    }
    if (raw.len >= 30 && raw[0] == 'R' && raw[1] == 'I' && raw[2] == 'F' && raw[3] == 'F' && raw[8] == 'W' && raw[9] == 'E' && raw[10] == 'B' && raw[11] == 'P') {
        if (raw[12] == 'V' && raw[13] == 'P' && raw[14] == '8' && raw[15] == 'X') {
            const w = (@as(u32, raw[24]) | (@as(u32, raw[25]) << 8) | (@as(u32, raw[26]) << 16)) + 1;
            const h = (@as(u32, raw[27]) | (@as(u32, raw[28]) << 8) | (@as(u32, raw[29]) << 16)) + 1;
            return ImageHeaderInfo { .mime = ImageMime.Webp, .width = w, .height = h };
        }
        if (raw[12] == 'V' && raw[13] == 'P' && raw[14] == '8' && raw[15] == ' ') {
            return ImageHeaderInfo { .mime = ImageMime.Webp, .width = readLe16(raw, 26) & 0x3FFF, .height = readLe16(raw, 28) & 0x3FFF };
        }
    }
    if (raw.len >= 4 && raw[0] == 0xFF && raw[1] == 0xD8) {
        let pos: usize = 2;
        while (pos + 4 < raw.len) {
            if (raw[pos] != 0xFF) break;
            const marker = raw[pos + 1];
            if (marker == 0xD9 || marker == 0xDA) break;
            const seg_len = readBe16(raw, pos + 2);
            if (seg_len < 2 || pos + 2 + seg_len > raw.len) break;
            if ((marker == 0xC0 || marker == 0xC2) && pos + 9 <= raw.len) {
                return ImageHeaderInfo { .mime = ImageMime.Jpeg, .height = readBe16(raw, pos + 5), .width = readBe16(raw, pos + 7) };
            }
            pos += 2 + seg_len;
        }
    }
    return EngineError.InvalidImageHeader;
}
/// Samples an evenly spaced up-to-64x64 grid of RGBA pixels (1:1 `hasTransparency`).
pub fn hasTransparencySample(rgba_pixels: []const u8, width: u32, height: u32): bool {
    if (width == 0 || height == 0) return false;
    if (rgba_pixels.len < @as(usize, width) * @as(usize, height) * 4) return false;
    const cols: u32 = if (width < 64) width else 64;
    const rows: u32 = if (height < 64) height else 64;
    let transparent: u64 = 0;
    let r: u32 = 0;
    while (r < rows) : (r += 1) {
        const y: usize = ((@as(usize, r) * 2 + 1) * @as(usize, height)) / (@as(usize, rows) * 2);
        let c: u32 = 0;
        while (c < cols) : (c += 1) {
            const x: usize = ((@as(usize, c) * 2 + 1) * @as(usize, width)) / (@as(usize, cols) * 2);
            if (rgba_pixels[(y * @as(usize, width) + x) * 4 + 3] < 250) transparent += 1;
        }
    }
    return transparent * 20 > @as(u64, cols) * @as(u64, rows);
}

pub struct ResizeDimension { pub width: u32, pub height: u32 }
type ResizeDimensionVec = ManagedVec<ResizeDimension>;
/// Builds the 32-step 0.75x geometric resize ladder (1:1 `photon-normalize.ts`).
pub fn planResizeLadder(alloc: std.mem.Allocator, width: u32, height: u32, limits: ImageLimits): ResizeDimensionVec ! EngineError {
    let ladder = ResizeDimensionVec.init(alloc);
    errdefer ladder.deinit();
    if (width == 0 || height == 0 || limits.max_width == 0 || limits.max_height == 0) return ladder;
    const sw: f64 = @as(f64, @floatFromInt(limits.max_width)) / @as(f64, @floatFromInt(width));
    const sh: f64 = @as(f64, @floatFromInt(limits.max_height)) / @as(f64, @floatFromInt(height));
    let scale: f64 = 1.0;
    if (sw < scale) scale = sw;
    if (sh < scale) scale = sh;
    const w0_f = @round(@as(f64, @floatFromInt(width)) * scale);
    const h0_f = @round(@as(f64, @floatFromInt(height)) * scale);
    let cur_w: u32 = if (w0_f < 1.0) 1 else @intFromFloat(w0_f);
    let cur_h: u32 = if (h0_f < 1.0) 1 else @intFromFloat(h0_f);
    let step: usize = 0;
    while (step < 32) : (step += 1) {
        let dup = false;
        for (it of ladder.asSlice()) { if (it.width == cur_w && it.height == cur_h) { dup = true; break; } }
        if (!dup) ladder.push(ResizeDimension { .width = cur_w, .height = cur_h }) catch return EngineError.OutOfMemory;
        const next_w: u32 = if (cur_w <= 1) 1 else @max(@as(u32, 1), (cur_w * 3) / 4);
        const next_h: u32 = if (cur_h <= 1) 1 else @max(@as(u32, 1), (cur_h * 3) / 4);
        if (next_w == cur_w && next_h == cur_h) break;
        cur_w = next_w; cur_h = next_h;
    }
    return ladder;
}

pub enum ImageNormalizeAction { Unchanged, TryJpegPassthrough, ResizeAndReencode, SizeError }
pub struct ImageNormalizeDecision { pub action: ImageNormalizeAction, pub png_first: bool = false }

pub fn evaluateImageNormalizeDecision(width: u32, height: u32, base64_bytes: usize, mime: ImageMime, has_transparency: bool, limits: ImageLimits): ImageNormalizeDecision {
    const fits = width <= limits.max_width && height <= limits.max_height && base64_bytes <= limits.max_base64_bytes;
    const pixels: u64 = @as(u64, width) * @as(u64, height);
    const small_png = base64_bytes <= PNG_PASSTHROUGH_MAX_BASE64_BYTES || pixels <= SMALL_PNG_MAX_PIXELS;
    if (fits && (!limits.auto_resize || mime != ImageMime.Png || small_png)) return ImageNormalizeDecision { .action = ImageNormalizeAction.Unchanged };
    if (!limits.auto_resize) return ImageNormalizeDecision { .action = ImageNormalizeAction.SizeError };
    const transparent = (mime != ImageMime.Jpeg) && has_transparency;
    if (fits) {
        if (transparent) return ImageNormalizeDecision { .action = ImageNormalizeAction.Unchanged };
        return ImageNormalizeDecision { .action = ImageNormalizeAction.TryJpegPassthrough };
    }
    return ImageNormalizeDecision { .action = ImageNormalizeAction.ResizeAndReencode, .png_first = transparent || pixels <= SMALL_PNG_MAX_PIXELS };
}

pub enum PhotonWorkerPhase { Terminated, Idle, Busy, FallbackInProcess }
/// Tracks isolated Photon WASM resizer worker lifecycle inside a Capdux Container (1:1 `photon.ts`).
pub struct PhotonWorkerState {
    pub phase: PhotonWorkerPhase = PhotonWorkerPhase.Terminated,
    pub last_completed_ms: i64 = 0,
    pub idle_timeout_ms: i64 = PHOTON_WORKER_IDLE_MS,
    pub worker_available: bool = true,
    pub fn beginRequest(*_) {
        _.phase = if (!_.worker_available) PhotonWorkerPhase.FallbackInProcess else PhotonWorkerPhase.Busy;
    }
    pub fn completeRequest(*_, ok: bool, now_ms: i64) {
        if (!_.worker_available) { _.phase = PhotonWorkerPhase.FallbackInProcess; return; }
        if (!ok) { _.phase = PhotonWorkerPhase.Terminated; return; }
        _.last_completed_ms = now_ms; _.phase = PhotonWorkerPhase.Idle;
    }
    pub fn fallbackToInProcess(*_) { _.worker_available = false; _.phase = PhotonWorkerPhase.FallbackInProcess; }
    pub fn sweepIdle(*_, now_ms: i64): bool {
        if (_.phase == PhotonWorkerPhase.Idle && now_ms - _.last_completed_ms >= _.idle_timeout_ms) {
            _.phase = PhotonWorkerPhase.Terminated; return true;
        }
        return false;
    }
}
