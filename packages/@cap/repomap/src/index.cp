// @cap/repomap — Pure-CP multi-language symbol & outline RepoMap indexer.
// Inspired by Aider's RepoMap, designed for CapCode and CapClaw coding agents.
// Zero external C/FFI deps, zero-copy symbol slices, deterministic `~init()` RAII.

const std = @import("std");

pub err RepoMapError {
    OutOfMemory,
}

// ============================================================================
// 1. Language Detection
// ============================================================================

pub enum SourceLang {
    Cp,
    Zig,
    Rust,
    TypeScript,
    JavaScript,
    Python,
    Go,
    C,
    Cpp,
    Unknown,
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

pub fn detectLanguage(path: []const u8): SourceLang {
    // Find last '.' after last '/' or '\'
    let last_sep: usize = 0;
    let has_sep = false;
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '/' || path[i] == '\\') {
            last_sep = i;
            has_sep = true;
        }
        i += 1;
    }
    const start = if (has_sep) last_sep + 1 else 0;

    let dot_idx: usize = 0;
    let has_dot = false;
    i = start;
    while (i < path.len) {
        if (path[i] == '.') {
            dot_idx = i;
            has_dot = true;
        }
        i += 1;
    }
    if (!has_dot || dot_idx + 1 >= path.len) {
        return SourceLang.Unknown;
    }

    const ext = path[dot_idx + 1 ..];
    if (eqlIgnoreCase(ext, "cp")) return SourceLang.Cp;
    if (eqlIgnoreCase(ext, "zig")) return SourceLang.Zig;
    if (eqlIgnoreCase(ext, "rs")) return SourceLang.Rust;
    if (eqlIgnoreCase(ext, "ts") || eqlIgnoreCase(ext, "tsx") || eqlIgnoreCase(ext, "mts") || eqlIgnoreCase(ext, "cts")) {
        return SourceLang.TypeScript;
    }
    if (eqlIgnoreCase(ext, "js") || eqlIgnoreCase(ext, "mjs") || eqlIgnoreCase(ext, "cjs") || eqlIgnoreCase(ext, "jsx")) {
        return SourceLang.JavaScript;
    }
    if (eqlIgnoreCase(ext, "py") || eqlIgnoreCase(ext, "pyi")) return SourceLang.Python;
    if (eqlIgnoreCase(ext, "go")) return SourceLang.Go;
    if (eqlIgnoreCase(ext, "c") || eqlIgnoreCase(ext, "h")) return SourceLang.C;
    if (eqlIgnoreCase(ext, "cpp") || eqlIgnoreCase(ext, "cc") || eqlIgnoreCase(ext, "cxx") || eqlIgnoreCase(ext, "hpp") || eqlIgnoreCase(ext, "hh") || eqlIgnoreCase(ext, "hxx")) {
        return SourceLang.Cpp;
    }
    return SourceLang.Unknown;
}

pub fn langName(lang: SourceLang): []const u8 {
    return switch (lang) {
        SourceLang.Cp => "cp",
        SourceLang.Zig => "zig",
        SourceLang.Rust => "rust",
        SourceLang.TypeScript => "typescript",
        SourceLang.JavaScript => "javascript",
        SourceLang.Python => "python",
        SourceLang.Go => "go",
        SourceLang.C => "c",
        SourceLang.Cpp => "cpp",
        SourceLang.Unknown => "unknown",
    };
}

// ============================================================================
// 2. Symbol Data Model & FileOutline (RAII)
// ============================================================================

pub enum SymbolKind {
    Function,
    Method,
    Class,
    Struct,
    Enum,
    Trait,
    Const,
    TypeAlias,
    Import,
}

pub fn symbolKindLabel(kind: SymbolKind): []const u8 {
    return switch (kind) {
        SymbolKind.Function => "fn",
        SymbolKind.Method => "method",
        SymbolKind.Class => "class",
        SymbolKind.Struct => "struct",
        SymbolKind.Enum => "enum",
        SymbolKind.Trait => "trait",
        SymbolKind.Const => "const",
        SymbolKind.TypeAlias => "type",
        SymbolKind.Import => "import",
    };
}

/// Zero-copy symbol entry whose `name`, `signature`, and `parent` borrow directly from the source buffer.
pub struct SymbolEntry {
    line: usize,
    kind: SymbolKind,
    name: []const u8,
    signature: []const u8,
    is_public: bool,
    parent: []const u8 = "",
}

/// Per-file symbol outline with deterministic `~init()` / `deinit()` RAII cleanup.
pub struct FileOutline {
    alloc: std.mem.Allocator,
    path: []const u8,
    lang: SourceLang,
    source: []const u8,
    line_count: usize,
    symbols: std.ArrayListUnmanaged(SymbolEntry) = .empty,
    ref_count: usize = 0,
    ref_score: f64 = 0.0,
    query_score: f64 = 0.0,
    total_score: f64 = 0.0,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.symbols.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn symbolCount(): usize {
        return _.symbols.items.len;
    }

    pub fn getSymbol(index: usize): SymbolEntry? {
        if (index >= _.symbols.items.len) {
            return null;
        }
        return _.symbols.items[index];
    }
}

// ============================================================================
// 3. Low-Level Lexical Helpers (Zero-Copy)
// ============================================================================

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentChar(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn isUpperAscii(c: u8): bool {
    return c >= 'A' && c <= 'Z';
}

fn trimLeft(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isWs(s[i])) {
        i += 1;
    }
    return s[i..];
}

fn trimRight(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isWs(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

fn trim(s: []const u8): []const u8 {
    return trimRight(trimLeft(s));
}

fn countIndent(line: []const u8): usize {
    let col: usize = 0;
    let i: usize = 0;
    while (i < line.len) {
        if (line[i] == ' ') {
            col += 1;
        } else if (line[i] == '\t') {
            col += 4;
        } else {
            break;
        }
        i += 1;
    }
    return col;
}

fn startsWithWord(s: []const u8, word: []const u8): bool {
    if (s.len < word.len) {
        return false;
    }
    if (!std.mem.eql(u8, s[0..word.len], word)) {
        return false;
    }
    if (s.len == word.len) {
        return true;
    }
    return !isIdentChar(s[word.len]);
}

fn consumeWord(s: []const u8, word: []const u8): ([]const u8)? {
    if (!startsWithWord(s, word)) {
        return null;
    }
    return trimLeft(s[word.len..]);
}

fn readIdent(s: []const u8): []const u8 {
    if (s.len == 0 || !isIdentStart(s[0])) {
        return "";
    }
    let i: usize = 1;
    while (i < s.len && isIdentChar(s[i])) {
        i += 1;
    }
    return s[0..i];
}

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn containsWholeWord(haystack: []const u8, word: []const u8): bool {
    if (word.len == 0 || word.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    const limit = haystack.len - word.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + word.len], word)) {
            const left_ok = (i == 0) || !isIdentChar(haystack[i - 1]);
            const right_ok = (i + word.len == haystack.len) || !isIdentChar(haystack[i + word.len]);
            if (left_ok && right_ok) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Clean single-line declaration header: trims whitespace, trailing `{`, `;`, `:`, and excess spaces.
fn cleanSignature(code: []const u8): []const u8 {
    let s = trim(code);
    // Strip trailing `{` or `;`
    while (s.len > 0) {
        const last = s[s.len - 1];
        if (last == '{' || last == ';') {
            s = trimRight(s[0 .. s.len - 1]);
        } else {
            break;
        }
    }
    // For Python declarations ending in ':', strip trailing ':'
    if (s.len > 0 && s[s.len - 1] == ':') {
        s = trimRight(s[0 .. s.len - 1]);
    }
    // Cap signature length cleanly for compact RepoMap rendering
    if (s.len > 120) {
        s = trimRight(s[0..120]);
    }
    return s;
}

fn isAllCapsConst(ident: []const u8): bool {
    if (ident.len < 2) return false;
    let has_upper = false;
    let i: usize = 0;
    while (i < ident.len) {
        const c = ident[i];
        if (c >= 'A' && c <= 'Z') {
            has_upper = true;
        } else if ((c >= '0' && c <= '9') || c == '_') {
            // ok
        } else {
            return false;
        }
        i += 1;
    }
    return has_upper;
}

/// Extract quoted module path from an import line, e.g. `import { a } from "cap:test"` -> `cap:test`
fn extractQuotedModule(line: []const u8): []const u8 {
    let i: usize = 0;
    while (i < line.len) {
        if (line[i] == '"' || line[i] == '\'' || line[i] == '<') {
            const close: u8 = if (line[i] == '<') '>' else line[i];
            const start = i + 1;
            let j = start;
            while (j < line.len && line[j] != close) {
                j += 1;
            }
            if (j > start && j < line.len) {
                return line[start..j];
            }
        }
        i += 1;
    }
    return "";
}

// ============================================================================
// 4. Comment & String-Aware Line Scanner
// ============================================================================

struct ScanState {
    in_block_comment: bool = false,
    in_py_triple: u8 = 0, // 0, '\'', or '"'
    in_backtick: bool = false,
    brace_depth: i32 = 0,
    enclosing_name: []const u8 = "",
    enclosing_depth: i32 = -1,
    py_class_name: []const u8 = "",
    py_class_indent: i32 = -1,
}

struct LineScanResult {
    code: []const u8,
    brace_delta: i32,
}

/// Strips line/block comments and ignores string literals when counting braces.
/// Returns the active code slice on this line (zero-copy) and net `{` / `}` delta.
fn scanLine(line: []const u8, lang: SourceLang, state: *ScanState): LineScanResult {
    const is_py = (lang == SourceLang.Python);
    const uses_backtick = (lang == SourceLang.TypeScript || lang == SourceLang.JavaScript || lang == SourceLang.Go);
    const uses_c_block = !is_py && (lang != SourceLang.Zig);

    let i: usize = 0;
    let code_start: usize = line.len;
    let code_end: usize = 0;
    let brace_delta: i32 = 0;

    let in_str: u8 = 0; // '"' or '\''
    let escaped = false;

    while (i < line.len) {
        const c = line[i];

        // 1. Inside Python triple-quoted string
        if (is_py && state.in_py_triple != 0) {
            const q = state.in_py_triple;
            if (i + 2 < line.len && line[i] == q && line[i + 1] == q && line[i + 2] == q) {
                state.in_py_triple = 0;
                i += 3;
                continue;
            }
            i += 1;
            continue;
        }

        // 2. Inside C-style block comment /* ... */
        if (state.in_block_comment) {
            if (c == '*' && i + 1 < line.len && line[i + 1] == '/') {
                state.in_block_comment = false;
                i += 2;
                continue;
            }
            i += 1;
            continue;
        }

        // 3. Inside multi-line backtick template literal (TS/JS/Go)
        if (state.in_backtick) {
            if (escaped) {
                escaped = false;
                i += 1;
                continue;
            }
            if (c == '\\' && lang != SourceLang.Go) {
                escaped = true;
                i += 1;
                continue;
            }
            if (c == '`') {
                state.in_backtick = false;
            }
            i += 1;
            continue;
        }

        // 4. Inside single-line string literal
        if (in_str != 0) {
            if (code_start > i) code_start = i;
            code_end = i + 1;
            if (escaped) {
                escaped = false;
                i += 1;
                continue;
            }
            if (c == '\\') {
                escaped = true;
                i += 1;
                continue;
            }
            if (c == in_str) {
                in_str = 0;
            }
            i += 1;
            continue;
        }

        // 5. Check comment starts
        if (is_py) {
            if (c == '#') {
                break; // Rest of line is comment
            }
            if ((c == '"' || c == '\'') && i + 2 < line.len && line[i + 1] == c && line[i + 2] == c) {
                state.in_py_triple = c;
                i += 3;
                continue;
            }
        } else {
            if (c == '/' && i + 1 < line.len && line[i + 1] == '/') {
                break; // Rest of line is line comment
            }
            if (uses_c_block && c == '/' && i + 1 < line.len && line[i + 1] == '*') {
                state.in_block_comment = true;
                i += 2;
                continue;
            }
        }

        // 6. Check string starts
        if (uses_backtick && c == '`') {
            if (code_start > i) code_start = i;
            code_end = i + 1;
            state.in_backtick = true;
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            // In Rust, skip lifetime ticks like `'a` or `'static` so they don't open a char literal
            if (c == '\'' && lang == SourceLang.Rust) {
                const is_char_lit = (i + 2 < line.len && line[i + 2] == '\'') ||
                    (i + 3 < line.len && line[i + 1] == '\\' && line[i + 3] == '\'');
                if (!is_char_lit) {
                    if (code_start > i) code_start = i;
                    code_end = i + 1;
                    i += 1;
                    continue;
                }
            }
            if (code_start > i) code_start = i;
            code_end = i + 1;
            in_str = c;
            i += 1;
            continue;
        }

        // 7. Track braces outside comments & strings
        if (c == '{') {
            brace_delta += 1;
        } else if (c == '}') {
            brace_delta -= 1;
        }

        if (!isWs(c)) {
            if (code_start > i) {
                code_start = i;
            }
            code_end = i + 1;
        }

        i += 1;
    }

    const slice = if (code_start < code_end) line[code_start..code_end] else "";
    return LineScanResult {
        code: slice,
        brace_delta: brace_delta,
    };
}

// ============================================================================
// 5. Language-Specific Symbol Extractors
// ============================================================================

fn pushSymbol(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    line_num: usize,
    kind: SymbolKind,
    name: []const u8,
    signature: []const u8,
    is_public: bool,
    parent: []const u8,
): void! {
    if (name.len == 0) {
        return;
    }
    out.append(alloc, SymbolEntry {
        line: line_num,
        kind: kind,
        name: name,
        signature: cleanSignature(signature),
        is_public: is_public,
        parent: parent,
    }) catch return RepoMapError.OutOfMemory;
}

fn extractCpLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
    state: *ScanState,
): void! {
    let rest = code;
    let is_pub = false;

    if (r := consumeWord(rest, "pub")) {
        is_pub = true;
        rest = r;
    } else if (r := consumeWord(rest, "export")) {
        is_pub = true;
        rest = r;
        if (r2 := consumeWord(rest, "default")) {
            rest = r2;
        }
    }

    // Optional modifiers
    while (true) {
        if (r := consumeWord(rest, "async")) {
            rest = r;
        } else if (r := consumeWord(rest, "comptime")) {
            rest = r;
        } else if (r := consumeWord(rest, "inline")) {
            rest = r;
        } else if (r := consumeWord(rest, "extern")) {
            rest = r;
        } else if (r := consumeWord(rest, "static")) {
            rest = r;
        } else {
            break;
        }
    }

    if (depth_before == 0 && startsWithWord(rest, "import")) {
        const mod_name = extractQuotedModule(code);
        const sym_name = if (mod_name.len > 0) mod_name else "import";
        pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, false, "")?;
        return;
    }

    if (r := consumeWord(rest, "fn")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const in_container = (state.enclosing_depth >= 0 && depth_before == state.enclosing_depth + 1);
            const kind = if (in_container) SymbolKind.Method else SymbolKind.Function;
            const parent = if (in_container) state.enclosing_name else "";
            pushSymbol(alloc, out, line_num, kind, name, code, is_pub, parent)?;
        }
        return;
    }

    if (r := consumeWord(rest, "class")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Class, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "struct")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Struct, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "enum")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "err")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "trait")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Trait, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "type")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.TypeAlias, name, code, is_pub, "")?;
        }
        return;
    }

    if (depth_before == 0) {
        if (r := consumeWord(rest, "const")) {
            const name = readIdent(r);
            if (name.len > 0) {
                if (containsSubstr(r, "@import(")) {
                    pushSymbol(alloc, out, line_num, SymbolKind.Import, name, code, is_pub, "")?;
                } else {
                    pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, is_pub, "")?;
                }
            }
            return;
        }
    }
}

fn extractZigLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
    state: *ScanState,
): void! {
    let rest = code;
    let is_pub = false;

    if (r := consumeWord(rest, "pub")) {
        is_pub = true;
        rest = r;
    }
    while (true) {
        if (r := consumeWord(rest, "inline")) {
            rest = r;
        } else if (r := consumeWord(rest, "export")) {
            is_pub = true;
            rest = r;
        } else if (r := consumeWord(rest, "extern")) {
            rest = r;
        } else if (r := consumeWord(rest, "noinline")) {
            rest = r;
        } else {
            break;
        }
    }

    if (r := consumeWord(rest, "fn")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const in_container = (state.enclosing_depth >= 0 && depth_before == state.enclosing_depth + 1);
            const kind = if (in_container) SymbolKind.Method else SymbolKind.Function;
            const parent = if (in_container) state.enclosing_name else "";
            pushSymbol(alloc, out, line_num, kind, name, code, is_pub, parent)?;
        }
        return;
    }

    if (depth_before == 0) {
        if (r := consumeWord(rest, "const")) {
            const name = readIdent(r);
            if (name.len == 0) return;

            if (containsSubstr(r, "@import(")) {
                pushSymbol(alloc, out, line_num, SymbolKind.Import, name, code, is_pub, "")?;
            } else if (containsSubstr(r, "= struct") || containsSubstr(r, "= extern struct") || containsSubstr(r, "= packed struct") || containsSubstr(r, "= union")) {
                pushSymbol(alloc, out, line_num, SymbolKind.Struct, name, code, is_pub, "")?;
                state.enclosing_name = name;
                state.enclosing_depth = depth_before;
            } else if (containsSubstr(r, "= enum") || containsSubstr(r, "= error{")) {
                pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
                state.enclosing_name = name;
                state.enclosing_depth = depth_before;
            } else {
                pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, is_pub, "")?;
            }
            return;
        }
    }
}

fn extractRustLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
    state: *ScanState,
): void! {
    let rest = code;
    let is_pub = false;

    if (startsWithWord(rest, "pub")) {
        is_pub = true;
        rest = trimLeft(rest[3..]);
        // Skip visibility scope like pub(crate) / pub(super)
        if (rest.len > 0 && rest[0] == '(') {
            let j: usize = 1;
            while (j < rest.len && rest[j] != ')') {
                j += 1;
            }
            if (j < rest.len) {
                rest = trimLeft(rest[j + 1 ..]);
            }
        }
    }

    while (true) {
        if (r := consumeWord(rest, "async")) {
            rest = r;
        } else if (r := consumeWord(rest, "unsafe")) {
            rest = r;
        } else if (r := consumeWord(rest, "extern")) {
            rest = r;
            // Skip optional ABI string like `"C"`
            if (rest.len > 0 && rest[0] == '"') {
                let j: usize = 1;
                while (j < rest.len && rest[j] != '"') {
                    j += 1;
                }
                if (j < rest.len) {
                    rest = trimLeft(rest[j + 1 ..]);
                }
            }
        } else {
            break;
        }
    }

    if (depth_before == 0 && startsWithWord(rest, "use")) {
        const after_use = trimLeft(rest[3..]);
        const name = readIdent(after_use);
        const sym_name = if (name.len > 0) name else "use";
        pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, is_pub, "")?;
        return;
    }

    if (r := consumeWord(rest, "fn")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const in_container = (state.enclosing_depth >= 0 && depth_before == state.enclosing_depth + 1);
            const kind = if (in_container) SymbolKind.Method else SymbolKind.Function;
            const parent = if (in_container) state.enclosing_name else "";
            pushSymbol(alloc, out, line_num, kind, name, code, is_pub, parent)?;
        }
        return;
    }

    if (r := consumeWord(rest, "struct")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Struct, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "enum")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "trait")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Trait, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "impl")) {
        let impl_rest = r;
        // Skip generic params `<T>` if present immediately after `impl`
        if (impl_rest.len > 0 && impl_rest[0] == '<') {
            let angle: i32 = 0;
            let j: usize = 0;
            while (j < impl_rest.len) {
                if (impl_rest[j] == '<') angle += 1;
                if (impl_rest[j] == '>') {
                    angle -= 1;
                    if (angle == 0) {
                        impl_rest = trimLeft(impl_rest[j + 1 ..]);
                        break;
                    }
                }
                j += 1;
            }
        }
        const name = readIdent(impl_rest);
        if (name.len > 0) {
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "type")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.TypeAlias, name, code, is_pub, "")?;
        }
        return;
    }

    if (depth_before == 0) {
        if (r := consumeWord(rest, "const")) {
            // Avoid `const fn` (already handled if `const` wasn't stripped; handle here too)
            if (r2 := consumeWord(r, "fn")) {
                const fn_name = readIdent(r2);
                if (fn_name.len > 0) {
                    pushSymbol(alloc, out, line_num, SymbolKind.Function, fn_name, code, is_pub, "")?;
                }
                return;
            }
            const name = readIdent(r);
            if (name.len > 0) {
                pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, is_pub, "")?;
            }
            return;
        }
        if (r := consumeWord(rest, "static")) {
            const name = readIdent(r);
            if (name.len > 0) {
                pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, is_pub, "")?;
            }
            return;
        }
    }
}

fn isTsKeywordNotMethod(ident: []const u8): bool {
    return std.mem.eql(u8, ident, "if") ||
        std.mem.eql(u8, ident, "for") ||
        std.mem.eql(u8, ident, "while") ||
        std.mem.eql(u8, ident, "switch") ||
        std.mem.eql(u8, ident, "catch") ||
        std.mem.eql(u8, ident, "return") ||
        std.mem.eql(u8, ident, "else") ||
        std.mem.eql(u8, ident, "try");
}

fn extractTsJsLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
    state: *ScanState,
): void! {
    let rest = code;
    let is_pub = false;
    let explicit_priv = false;

    if (r := consumeWord(rest, "export")) {
        is_pub = true;
        rest = r;
        if (r2 := consumeWord(rest, "default")) {
            rest = r2;
        }
    }

    while (true) {
        if (r := consumeWord(rest, "declare")) {
            rest = r;
        } else if (r := consumeWord(rest, "async")) {
            rest = r;
        } else if (r := consumeWord(rest, "abstract")) {
            rest = r;
        } else if (r := consumeWord(rest, "static")) {
            rest = r;
        } else if (r := consumeWord(rest, "public")) {
            is_pub = true;
            rest = r;
        } else if (r := consumeWord(rest, "private")) {
            is_pub = false;
            explicit_priv = true;
            rest = r;
        } else if (r := consumeWord(rest, "protected")) {
            is_pub = false;
            explicit_priv = true;
            rest = r;
        } else if (r := consumeWord(rest, "readonly")) {
            rest = r;
        } else if (r := consumeWord(rest, "override")) {
            rest = r;
        } else {
            break;
        }
    }

    if (depth_before == 0 && startsWithWord(rest, "import")) {
        const mod_name = extractQuotedModule(code);
        const sym_name = if (mod_name.len > 0) mod_name else "import";
        pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, false, "")?;
        return;
    }

    if (r := consumeWord(rest, "function")) {
        let fn_rest = r;
        if (fn_rest.len > 0 && fn_rest[0] == '*') {
            fn_rest = trimLeft(fn_rest[1..]);
        }
        const name = readIdent(fn_rest);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Function, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "class")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Class, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "interface")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Trait, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "enum")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "type")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.TypeAlias, name, code, is_pub, "")?;
        }
        return;
    }

    if (depth_before == 0) {
        if (r := consumeWord(rest, "const")) {
            const name = readIdent(r);
            if (name.len > 0) {
                const kind = if (containsSubstr(r, "=>")) SymbolKind.Function else SymbolKind.Const;
                pushSymbol(alloc, out, line_num, kind, name, code, is_pub, "")?;
            }
            return;
        }
    }

    // Class / interface method detection: `methodName(...)` at enclosing_depth + 1
    if (state.enclosing_depth >= 0 && depth_before == state.enclosing_depth + 1) {
        const ident = readIdent(rest);
        if (ident.len > 0 && !isTsKeywordNotMethod(ident)) {
            let after_ident = trimLeft(rest[ident.len..]);
            // Allow generic method `foo<T>(...)`
            if (after_ident.len > 0 && after_ident[0] == '<') {
                let j: usize = 0;
                while (j < after_ident.len && after_ident[j] != '>') {
                    j += 1;
                }
                if (j < after_ident.len) {
                    after_ident = trimLeft(after_ident[j + 1 ..]);
                }
            }
            if (after_ident.len > 0 && after_ident[0] == '(') {
                const method_pub = if (explicit_priv) false else true;
                pushSymbol(alloc, out, line_num, SymbolKind.Method, ident, code, method_pub, state.enclosing_name)?;
            }
        }
    }
}

fn extractPythonLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    raw_line: []const u8,
    code: []const u8,
    line_num: usize,
    state: *ScanState,
): void! {
    const indent = countIndent(raw_line) as i32;

    // Exit enclosing class when indentation returns to or below class header indent
    if (state.py_class_indent >= 0 && indent <= state.py_class_indent) {
        state.py_class_indent = -1;
        state.py_class_name = "";
    }

    let rest = code;
    if (indent == 0 && (startsWithWord(rest, "import") || startsWithWord(rest, "from"))) {
        let after = if (startsWithWord(rest, "import")) trimLeft(rest[6..]) else trimLeft(rest[4..]);
        const mod_name = readIdent(after);
        const sym_name = if (mod_name.len > 0) mod_name else "import";
        pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, false, "")?;
        return;
    }

    if (r := consumeWord(rest, "async")) {
        rest = r;
    }

    if (r := consumeWord(rest, "def")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const is_method = (state.py_class_indent >= 0 && indent > state.py_class_indent);
            const kind = if (is_method) SymbolKind.Method else SymbolKind.Function;
            const parent = if (is_method) state.py_class_name else "";
            const is_pub = (name[0] != '_');
            pushSymbol(alloc, out, line_num, kind, name, code, is_pub, parent)?;
        }
        return;
    }

    if (r := consumeWord(rest, "class")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const is_pub = (name[0] != '_');
            pushSymbol(alloc, out, line_num, SymbolKind.Class, name, code, is_pub, "")?;
            state.py_class_name = name;
            state.py_class_indent = indent;
        }
        return;
    }

    // Top-level ALL_CAPS constant
    if (indent == 0) {
        const name = readIdent(rest);
        if (isAllCapsConst(name)) {
            const after = trimLeft(rest[name.len..]);
            if (after.len > 0 && after[0] == '=' && (after.len < 2 || after[1] != '=')) {
                pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, true, "")?;
            }
        }
    }
}

fn extractGoLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
): void! {
    if (depth_before != 0) {
        return;
    }

    if (startsWithWord(code, "import")) {
        const mod_name = extractQuotedModule(code);
        const sym_name = if (mod_name.len > 0) mod_name else "import";
        pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, false, "")?;
        return;
    }

    if (r := consumeWord(code, "func")) {
        // Method receiver: `func (r *Router) Handle(...)`
        if (r.len > 0 && r[0] == '(') {
            let j: usize = 1;
            let paren_depth: i32 = 1;
            while (j < r.len && paren_depth > 0) {
                if (r[j] == '(') paren_depth += 1;
                if (r[j] == ')') paren_depth -= 1;
                j += 1;
            }
            const after_recv = trimLeft(r[j..]);
            const name = readIdent(after_recv);
            if (name.len > 0) {
                // Extract receiver type name if possible (last identifier before `)`)
                const recv_slice = r[1 .. if (j > 1) j - 1 else 1];
                let recv_type: []const u8 = "";
                let k: usize = 0;
                while (k < recv_slice.len) {
                    if (isIdentStart(recv_slice[k])) {
                        const tok = readIdent(recv_slice[k..]);
                        recv_type = tok;
                        k += tok.len;
                    } else {
                        k += 1;
                    }
                }
                const is_pub = isUpperAscii(name[0]);
                pushSymbol(alloc, out, line_num, SymbolKind.Method, name, code, is_pub, recv_type)?;
            }
            return;
        }
        const name = readIdent(r);
        if (name.len > 0) {
            const is_pub = isUpperAscii(name[0]);
            pushSymbol(alloc, out, line_num, SymbolKind.Function, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(code, "type")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const after = trimLeft(r[name.len..]);
            const is_pub = isUpperAscii(name[0]);
            if (startsWithWord(after, "struct")) {
                pushSymbol(alloc, out, line_num, SymbolKind.Struct, name, code, is_pub, "")?;
            } else if (startsWithWord(after, "interface")) {
                pushSymbol(alloc, out, line_num, SymbolKind.Trait, name, code, is_pub, "")?;
            } else {
                pushSymbol(alloc, out, line_num, SymbolKind.TypeAlias, name, code, is_pub, "")?;
            }
        }
        return;
    }

    if (r := consumeWord(code, "const")) {
        const name = readIdent(r);
        if (name.len > 0) {
            const is_pub = isUpperAscii(name[0]);
            pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, is_pub, "")?;
        }
        return;
    }
}

fn extractCCppLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(SymbolEntry),
    code: []const u8,
    line_num: usize,
    depth_before: i32,
    state: *ScanState,
): void! {
    if (code.len > 0 && code[0] == '#') {
        const dir = trimLeft(code[1..]);
        if (startsWithWord(dir, "include")) {
            const mod_name = extractQuotedModule(dir);
            const sym_name = if (mod_name.len > 0) mod_name else "include";
            pushSymbol(alloc, out, line_num, SymbolKind.Import, sym_name, code, false, "")?;
        } else if (r := consumeWord(dir, "define")) {
            const name = readIdent(r);
            if (name.len > 0) {
                pushSymbol(alloc, out, line_num, SymbolKind.Const, name, code, true, "")?;
            }
        }
        return;
    }

    if (depth_before != 0) {
        return;
    }

    let rest = code;
    let is_pub = true;
    if (r := consumeWord(rest, "static")) {
        is_pub = false;
        rest = r;
    } else if (r := consumeWord(rest, "extern")) {
        rest = r;
    }

    if (r := consumeWord(rest, "class")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Class, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "struct")) {
        const name = readIdent(r);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Struct, name, code, is_pub, "")?;
            state.enclosing_name = name;
            state.enclosing_depth = depth_before;
        }
        return;
    }

    if (r := consumeWord(rest, "enum")) {
        let er = r;
        if (r2 := consumeWord(er, "class")) {
            er = r2;
        }
        const name = readIdent(er);
        if (name.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.Enum, name, code, is_pub, "")?;
        }
        return;
    }

    if (r := consumeWord(rest, "typedef")) {
        // Grab last identifier before `;`
        let last_id: []const u8 = "";
        let k: usize = 0;
        while (k < r.len) {
            if (isIdentStart(r[k])) {
                const tok = readIdent(r[k..]);
                last_id = tok;
                k += tok.len;
            } else {
                k += 1;
            }
        }
        if (last_id.len > 0) {
            pushSymbol(alloc, out, line_num, SymbolKind.TypeAlias, last_id, code, is_pub, "")?;
        }
        return;
    }

    // Top-level C/C++ function header: `<ret> <name>(...)`
    let paren_pos: usize = 0;
    let has_paren = false;
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '(') {
            paren_pos = i;
            has_paren = true;
            break;
        }
        if (rest[i] == '=' || rest[i] == ';') {
            break;
        }
        i += 1;
    }
    if (has_paren && paren_pos > 0) {
        // Walk backwards from `(` to find function identifier
        let end = paren_pos;
        while (end > 0 && isWs(rest[end - 1])) {
            end -= 1;
        }
        let start = end;
        while (start > 0 && isIdentChar(rest[start - 1])) {
            start -= 1;
        }
        if (end > start && isIdentStart(rest[start])) {
            const name = rest[start..end];
            if (!isTsKeywordNotMethod(name)) {
                pushSymbol(alloc, out, line_num, SymbolKind.Function, name, code, is_pub, "")?;
            }
        }
    }
}

// ============================================================================
// 6. Public Entry Point: `extractSymbols`
// ============================================================================

/// Fast zero-copy line-oriented multi-language symbol extractor.
/// Returned `FileOutline` owns its symbol list and cleans up deterministically via `~init()` / `deinit()`.
pub fn extractSymbols(alloc: std.mem.Allocator, path: []const u8, source: []const u8): FileOutline! {
    const lang = detectLanguage(path);
    let symbols: std.ArrayListUnmanaged(SymbolEntry) = .empty;
    errdefer symbols.deinit(alloc);

    let state = ScanState {};
    let line_num: usize = 0;
    let pos: usize = 0;

    while (pos <= source.len) {
        // Find end of current line
        let line_end = pos;
        while (line_end < source.len && source[line_end] != '\n') {
            line_end += 1;
        }
        if (pos == source.len && line_num > 0) {
            break;
        }
        line_num += 1;
        let raw_line = source[pos..line_end];
        if (raw_line.len > 0 && raw_line[raw_line.len - 1] == '\r') {
            raw_line = raw_line[0 .. raw_line.len - 1];
        }

        const depth_before = state.brace_depth;
        const scanned = scanLine(raw_line, lang, *state);
        const code = scanned.code;

        if (code.len > 0) {
            switch (lang) {
                SourceLang.Cp => {
                    extractCpLine(alloc, *symbols, code, line_num, depth_before, *state)?;
                },
                SourceLang.Zig => {
                    extractZigLine(alloc, *symbols, code, line_num, depth_before, *state)?;
                },
                SourceLang.Rust => {
                    extractRustLine(alloc, *symbols, code, line_num, depth_before, *state)?;
                },
                SourceLang.TypeScript, SourceLang.JavaScript => {
                    extractTsJsLine(alloc, *symbols, code, line_num, depth_before, *state)?;
                },
                SourceLang.Python => {
                    extractPythonLine(alloc, *symbols, raw_line, code, line_num, *state)?;
                },
                SourceLang.Go => {
                    extractGoLine(alloc, *symbols, code, line_num, depth_before)?;
                },
                SourceLang.C, SourceLang.Cpp => {
                    extractCCppLine(alloc, *symbols, code, line_num, depth_before, *state)?;
                },
                SourceLang.Unknown => {},
            }
        }

        state.brace_depth += scanned.brace_delta;
        if (state.brace_depth < 0) {
            state.brace_depth = 0;
        }
        // Clear enclosing container once we close back to its opening depth
        if (state.enclosing_depth >= 0 && state.brace_depth <= state.enclosing_depth && scanned.brace_delta < 0) {
            state.enclosing_depth = -1;
            state.enclosing_name = "";
        }

        if (line_end >= source.len) {
            break;
        }
        pos = line_end + 1;
    }

    return FileOutline {
        alloc: alloc,
        path: path,
        lang: lang,
        source: source,
        line_count: line_num,
        symbols: symbols,
        active: true,
    };
}

// ============================================================================
// 7. Repository Ranker & Token-Budgeted Map Formatter (`RepoMap`)
// ============================================================================

fn appendStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.appendSlice(alloc, s) catch return RepoMapError.OutOfMemory;
}

fn appendByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), c: u8): void! {
    out.append(alloc, c) catch return RepoMapError.OutOfMemory;
}

fn formatUsize(buf: *[24]u8, val: usize): []const u8 {
    if (val == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = ('0' + ((v % 10) as u8));
        v = v / 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) {
        buf[i] = tmp[n - 1 - i];
        i += 1;
    }
    return buf[0..n];
}

/// Multi-file Repository Map indexer, cross-file reference ranker, query scorer,
/// and strict token-budgeted LLM map renderer.
pub struct RepoMap {
    alloc: std.mem.Allocator,
    files: std.ArrayListUnmanaged(FileOutline) = .empty,
    ranked_order: std.ArrayListUnmanaged(usize) = .empty,
    refs_dirty: bool = true,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): RepoMap {
        return RepoMap {
            alloc: alloc,
            files: .empty,
            ranked_order: .empty,
            refs_dirty: true,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.files.items.len) {
                let f = *_.files.items[i];
                f.deinit();
                i += 1;
            }
            _.files.deinit(_.alloc);
            _.ranked_order.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn fileCount(): usize {
        return _.files.items.len;
    }

    pub fn totalSymbolCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.files.items.len) {
            total += _.files.items[i].symbols.items.len;
            i += 1;
        }
        return total;
    }

    /// Extracts symbols from `source` and registers the file in the RepoMap.
    pub fn addFile(*_, path: []const u8, source: []const u8): void! {
        let outline = extractSymbols(_.alloc, path, source)?;
        _.addOutline(*outline)?;
    }

    /// Transfers ownership from a pre-extracted `FileOutline` into the RepoMap.
    /// Marks the source `outline` inactive so its scope-exit `~init()` is a safe no-op.
    pub fn addOutline(*_, outline: *FileOutline): void! {
        let transferred = FileOutline {
            alloc: outline.alloc,
            path: outline.path,
            lang: outline.lang,
            source: outline.source,
            line_count: outline.line_count,
            symbols: outline.symbols,
            ref_count: outline.ref_count,
            ref_score: outline.ref_score,
            query_score: outline.query_score,
            total_score: outline.total_score,
            active: outline.active,
        };
        outline.active = false;
        outline.symbols = .empty;

        const idx = _.files.items.len;
        _.files.append(_.alloc, transferred) catch {
            transferred.deinit();
            return RepoMapError.OutOfMemory;
        };
        // Mark local `transferred` inactive so its scope-exit `~init()` does not free the moved list.
        transferred.active = false;
        _.ranked_order.append(_.alloc, idx) catch return RepoMapError.OutOfMemory;
        _.refs_dirty = true;
    }

    pub fn getFile(*_, index: usize): (*const FileOutline)? {
        if (index >= _.files.items.len) {
            return null;
        }
        return &_.files.items[index];
    }

    /// Computes cross-file symbol reference counts across all indexed files.
    pub fn computeReferences(*_) {
        const n = _.files.items.len;
        let i: usize = 0;
        while (i < n) {
            let fi = *_.files.items[i];
            let refs: usize = 0;
            let score: f64 = 0.0;

            let s_idx: usize = 0;
            while (s_idx < fi.symbols.items.len) {
                const sym = fi.symbols.items[s_idx];
                if (sym.kind != SymbolKind.Import && sym.name.len >= 2) {
                    if (sym.is_public) {
                        score += 0.25;
                    }
                    let j: usize = 0;
                    while (j < n) {
                        if (j != i) {
                            const fj = _.files.items[j];
                            if (fj.source.len > 0 && containsWholeWord(fj.source, sym.name)) {
                                refs += 1;
                                score += if (sym.is_public) (2.0 as f64) else (1.0 as f64);
                            }
                        }
                        j += 1;
                    }
                }
                s_idx += 1;
            }

            fi.ref_count = refs;
            fi.ref_score = score;
            fi.total_score = fi.ref_score + fi.query_score;
            i += 1;
        }
        _.refs_dirty = false;
    }

    /// Scores every indexed file against a slice of query terms (case-insensitive).
    pub fn scoreByQuery(*_, query_terms: []const []const u8) {
        if (_.refs_dirty) {
            _.computeReferences();
        }
        let i: usize = 0;
        while (i < _.files.items.len) {
            let f = *_.files.items[i];
            let qscore: f64 = 0.0;

            let t: usize = 0;
            while (t < query_terms.len) {
                const term = query_terms[t];
                if (term.len > 0) {
                    // Path match
                    if (containsIgnoreCase(f.path, term)) {
                        qscore += 5.0;
                    }
                    // Symbol name & signature matches
                    let s: usize = 0;
                    while (s < f.symbols.items.len) {
                        const sym = f.symbols.items[s];
                        if (eqlIgnoreCase(sym.name, term)) {
                            qscore += 10.0;
                        } else if (containsIgnoreCase(sym.name, term)) {
                            qscore += 4.0;
                        } else if (containsIgnoreCase(sym.signature, term)) {
                            qscore += 1.5;
                        }
                        s += 1;
                    }
                    // Body match
                    if (f.source.len > 0 && containsIgnoreCase(f.source, term)) {
                        qscore += 1.0;
                    }
                }
                t += 1;
            }

            f.query_score = qscore;
            f.total_score = f.ref_score + f.query_score;
            i += 1;
        }
    }

    /// Ranks all files by `total_score` descending (tie-break: symbol count desc, then path asc).
    /// Returns the sorted slice of file indices into `_.files.items`.
    pub fn rankFiles(*_): []const usize {
        if (_.refs_dirty) {
            _.computeReferences();
        }
        const n = _.ranked_order.items.len;
        // Insertion sort — fast and 100% deterministic
        let i: usize = 1;
        while (i < n) {
            const key_idx = _.ranked_order.items[i];
            const key_file = _.files.items[key_idx];
            let j = i;
            while (j > 0) {
                const prev_idx = _.ranked_order.items[j - 1];
                const prev_file = _.files.items[prev_idx];
                let should_swap = false;
                if (key_file.total_score > prev_file.total_score) {
                    should_swap = true;
                } else if (key_file.total_score == prev_file.total_score) {
                    if (key_file.symbols.items.len > prev_file.symbols.items.len) {
                        should_swap = true;
                    } else if (key_file.symbols.items.len == prev_file.symbols.items.len) {
                        if (std.mem.order(u8, key_file.path, prev_file.path) == .lt) {
                            should_swap = true;
                        }
                    }
                }
                if (!should_swap) {
                    break;
                }
                _.ranked_order.items[j] = prev_idx;
                j -= 1;
            }
            _.ranked_order.items[j] = key_idx;
            i += 1;
        }
        return _.ranked_order.items;
    }

    /// Renders a compact, LLM-friendly RepoMap tree strictly bounded by `max_chars` bytes.
    /// Format:
    /// ```
    /// path/to/file.cp:
    /// │ L12: pub fn foo(...)
    /// ```
    pub fn renderRepoMap(*_, alloc: std.mem.Allocator, max_chars: usize): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (max_chars == 0 || _.files.items.len == 0) {
            return out.toOwnedSlice(alloc) catch return RepoMapError.OutOfMemory;
        }

        const order = _.rankFiles();
        const bar = "│ L"; // 5 bytes (UTF-8 box drawing vertical bar + " L")
        const sep = ": ";
        let line_buf: [24]u8 = [0; 24];

        let rendered_files: usize = 0;
        let idx_pos: usize = 0;
        while (idx_pos < order.len) {
            const f = _.files.items[order[idx_pos]];
            // Leading newline between file sections
            const need_blank: usize = if (rendered_files > 0) 1 else 0;
            // Header: `<path>:\n`
            const header_len = need_blank + f.path.len + 2;

            if (out.items.len + header_len > max_chars) {
                break;
            }

            if (need_blank > 0) {
                appendByte(alloc, *out, '\n')?;
            }
            appendStr(alloc, *out, f.path)?;
            appendStr(alloc, *out, ":\n")?;
            rendered_files += 1;

            let s_idx: usize = 0;
            let truncated_here = false;
            while (s_idx < f.symbols.items.len) {
                const sym = f.symbols.items[s_idx];
                // Skip raw imports if there are non-import symbols, to maximize signal density
                if (sym.kind == SymbolKind.Import && f.symbols.items.len > 1) {
                    s_idx += 1;
                    continue;
                }

                const num_str = formatUsize(*line_buf, sym.line);
                // Entry: `│ L<line>: <signature>\n`
                const full_entry_len = bar.len + num_str.len + sep.len + sym.signature.len + 1;
                if (out.items.len + full_entry_len <= max_chars) {
                    appendStr(alloc, *out, bar)?;
                    appendStr(alloc, *out, num_str)?;
                    appendStr(alloc, *out, sep)?;
                    appendStr(alloc, *out, sym.signature)?;
                    appendByte(alloc, *out, '\n')?;
                } else {
                    // Try emitting a compact `│ ...\n` truncation marker if it fits
                    const marker = "│ ...\n";
                    if (out.items.len + marker.len <= max_chars) {
                        appendStr(alloc, *out, marker)?;
                    }
                    truncated_here = true;
                    break;
                }
                s_idx += 1;
            }

            if (truncated_here) {
                break;
            }
            idx_pos += 1;
        }

        // Trim single trailing newline if present while keeping `len <= max_chars`
        if (out.items.len > 0 && out.items[out.items.len - 1] == '\n') {
            out.items.len -= 1;
        }

        return out.toOwnedSlice(alloc) catch return RepoMapError.OutOfMemory;
    }
}
