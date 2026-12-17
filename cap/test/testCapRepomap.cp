// End-to-end test suite for @cap/repomap — Multi-language RepoMap indexer & token-budgeted formatter.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SourceLang,
    SymbolKind,
    SymbolEntry,
    FileOutline,
    RepoMap,
    detectLanguage,
    langName,
    symbolKindLabel,
    extractSymbols,
} from "@cap/repomap";

fn hasSymbol(outline: *const FileOutline, name: []const u8, kind: SymbolKind, is_pub: bool, line: usize): bool {
    let i: usize = 0;
    while (i < outline.symbols.items.len) {
        const s = outline.symbols.items[i];
        if (std.mem.eql(u8, s.name, name) && s.kind == kind && s.is_public == is_pub && s.line == line) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn containsSymbolName(outline: *const FileOutline, name: []const u8): bool {
    let i: usize = 0;
    while (i < outline.symbols.items.len) {
        if (std.mem.eql(u8, outline.symbols.items[i].name, name)) {
            return true;
        }
        i += 1;
    }
    return false;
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

test("1. @cap/repomap — Language detection across all supported extensions", () => {
    expect(detectLanguage("src/main.cp") == SourceLang.Cp).toBe(true);
    expect(detectLanguage("build.zig") == SourceLang.Zig).toBe(true);
    expect(detectLanguage("cpc/src/parser.rs") == SourceLang.Rust).toBe(true);
    expect(detectLanguage("web/app.ts") == SourceLang.TypeScript).toBe(true);
    expect(detectLanguage("web/App.tsx") == SourceLang.TypeScript).toBe(true);
    expect(detectLanguage("scripts/run.js") == SourceLang.JavaScript).toBe(true);
    expect(detectLanguage("scripts/mod.mjs") == SourceLang.JavaScript).toBe(true);
    expect(detectLanguage("tools/index.py") == SourceLang.Python).toBe(true);
    expect(detectLanguage("cmd/server.go") == SourceLang.Go).toBe(true);
    expect(detectLanguage("native/codec.c") == SourceLang.C).toBe(true);
    expect(detectLanguage("native/codec.h") == SourceLang.C).toBe(true);
    expect(detectLanguage("native/engine.cpp") == SourceLang.Cpp).toBe(true);
    expect(detectLanguage("README.md") == SourceLang.Unknown).toBe(true);
    expect(detectLanguage("dir.with.dots/Makefile") == SourceLang.Unknown).toBe(true);

    expect(std.mem.eql(u8, langName(SourceLang.Cp), "cp")).toBe(true);
    expect(std.mem.eql(u8, langName(SourceLang.Zig), "zig")).toBe(true);
    expect(std.mem.eql(u8, langName(SourceLang.TypeScript), "typescript")).toBe(true);
    expect(std.mem.eql(u8, symbolKindLabel(SymbolKind.Function), "fn")).toBe(true);
});

test("2. @cap/repomap — CP & Zig symbol extraction (ignoring comments & string literals)", () => {
    const alloc = std.heap.page_allocator;

    const cp_src =
        "// pub fn commentedOutFn(): void {}\n" ++
        "/*\n" ++
        "pub struct FakeInBlockComment {\n" ++
        "    pub fn ghostMethod() {}\n" ++
        "}\n" ++
        "*/\n" ++
        "import { print } from \"cap:io\";\n" ++
        "pub const MAX_TOKENS: usize = 4096;\n" ++
        "pub trait Indexer {\n" ++
        "    fn index(*_, path: []const u8): void;\n" ++
        "}\n" ++
        "pub struct RepoEngine {\n" ++
        "    pub fn run(*_): i32 {\n" ++
        "        const fake_str = \"pub fn notASymbol() {}\";\n" ++
        "        return 0;\n" ++
        "    }\n" ++
        "}\n" ++
        "fn helperInternal(x: i32): i32 { return x + 1; }\n";

    let cp_out = extractSymbols(alloc, "src/engine.cp", cp_src)?;
    defer cp_out.deinit();

    expect(cp_out.lang == SourceLang.Cp).toBe(true);
    // Comments & strings must NOT produce false symbols
    expect(containsSymbolName(&cp_out, "commentedOutFn")).toBe(false);
    expect(containsSymbolName(&cp_out, "FakeInBlockComment")).toBe(false);
    expect(containsSymbolName(&cp_out, "ghostMethod")).toBe(false);
    expect(containsSymbolName(&cp_out, "notASymbol")).toBe(false);
    expect(containsSymbolName(&cp_out, "fake_str")).toBe(false);

    // Real declarations with exact 1-based line numbers
    expect(hasSymbol(&cp_out, "cap:io", SymbolKind.Import, false, 7)).toBe(true);
    expect(hasSymbol(&cp_out, "MAX_TOKENS", SymbolKind.Const, true, 8)).toBe(true);
    expect(hasSymbol(&cp_out, "Indexer", SymbolKind.Trait, true, 9)).toBe(true);
    expect(hasSymbol(&cp_out, "index", SymbolKind.Method, false, 10)).toBe(true);
    expect(hasSymbol(&cp_out, "RepoEngine", SymbolKind.Struct, true, 12)).toBe(true);
    expect(hasSymbol(&cp_out, "run", SymbolKind.Method, true, 13)).toBe(true);
    expect(hasSymbol(&cp_out, "helperInternal", SymbolKind.Function, false, 18)).toBe(true);

    const zig_src =
        "// pub fn zigCommented() void {}\n" ++
        "const std = @import(\"std\");\n" ++
        "pub const TokenKind = enum {\n" ++
        "    ident,\n" ++
        "};\n" ++
        "pub const Lexer = struct {\n" ++
        "    pub fn nextToken(self: *Lexer) u8 {\n" ++
        "        return 0;\n" ++
        "    }\n" ++
        "};\n" ++
        "pub fn parseAll(src: []const u8) usize { return src.len; }\n";

    let zig_out = extractSymbols(alloc, "src/lexer.zig", zig_src)?;
    defer zig_out.deinit();

    expect(zig_out.lang == SourceLang.Zig).toBe(true);
    expect(containsSymbolName(&zig_out, "zigCommented")).toBe(false);
    expect(hasSymbol(&zig_out, "std", SymbolKind.Import, false, 2)).toBe(true);
    expect(hasSymbol(&zig_out, "TokenKind", SymbolKind.Enum, true, 3)).toBe(true);
    expect(hasSymbol(&zig_out, "Lexer", SymbolKind.Struct, true, 6)).toBe(true);
    expect(hasSymbol(&zig_out, "nextToken", SymbolKind.Method, true, 7)).toBe(true);
    expect(hasSymbol(&zig_out, "parseAll", SymbolKind.Function, true, 11)).toBe(true);
});

test("3. @cap/repomap — TypeScript, Rust, Python, Go, and C++ symbol extraction", () => {
    const alloc = std.heap.page_allocator;

    // 3a. TypeScript
    const ts_src =
        "import { Agent } from \"./agent\";\n" ++
        "export interface ToolSpec {\n" ++
        "    execute(input: string): Promise<string>;\n" ++
        "}\n" ++
        "export type AgentId = string;\n" ++
        "export class Planner {\n" ++
        "    async plan(goal: string): Promise<void> {\n" ++
        "        const tpl = `\n" ++
        "export function fakeInsideTemplate() {}\n" ++
        "`;\n" ++
        "    }\n" ++
        "}\n" ++
        "export function createPlanner(): Planner { return new Planner(); }\n";

    let ts_out = extractSymbols(alloc, "src/planner.ts", ts_src)?;
    defer ts_out.deinit();
    expect(containsSymbolName(&ts_out, "fakeInsideTemplate")).toBe(false);
    expect(hasSymbol(&ts_out, "ToolSpec", SymbolKind.Trait, true, 2)).toBe(true);
    expect(hasSymbol(&ts_out, "execute", SymbolKind.Method, true, 3)).toBe(true);
    expect(hasSymbol(&ts_out, "AgentId", SymbolKind.TypeAlias, true, 5)).toBe(true);
    expect(hasSymbol(&ts_out, "Planner", SymbolKind.Class, true, 6)).toBe(true);
    expect(hasSymbol(&ts_out, "plan", SymbolKind.Method, true, 7)).toBe(true);
    expect(hasSymbol(&ts_out, "createPlanner", SymbolKind.Function, true, 13)).toBe(true);

    // 3b. Rust
    const rs_src =
        "use std::collections::HashMap;\n" ++
        "pub struct AstNode {\n" ++
        "    pub id: u32,\n" ++
        "}\n" ++
        "pub enum NodeKind { Expr, Stmt }\n" ++
        "pub trait Visitor {\n" ++
        "    fn visit(&mut self, node: &AstNode);\n" ++
        "}\n" ++
        "impl AstNode {\n" ++
        "    pub fn new(id: u32) -> Self { Self { id } }\n" ++
        "}\n" ++
        "pub(crate) fn parse_module(src: &str) -> AstNode { AstNode::new(0) }\n";

    let rs_out = extractSymbols(alloc, "cpc/src/ast.rs", rs_src)?;
    defer rs_out.deinit();
    expect(hasSymbol(&rs_out, "std", SymbolKind.Import, false, 1)).toBe(true);
    expect(hasSymbol(&rs_out, "AstNode", SymbolKind.Struct, true, 2)).toBe(true);
    expect(hasSymbol(&rs_out, "NodeKind", SymbolKind.Enum, true, 5)).toBe(true);
    expect(hasSymbol(&rs_out, "Visitor", SymbolKind.Trait, true, 6)).toBe(true);
    expect(hasSymbol(&rs_out, "visit", SymbolKind.Method, false, 7)).toBe(true);
    expect(hasSymbol(&rs_out, "new", SymbolKind.Method, true, 10)).toBe(true);
    expect(hasSymbol(&rs_out, "parse_module", SymbolKind.Function, true, 12)).toBe(true);

    // 3c. Python
    const py_src =
        "# def commented_py(): pass\n" ++
        "\"\"\"\n" ++
        "def docstring_fake():\n" ++
        "    pass\n" ++
        "\"\"\"\n" ++
        "import os\n" ++
        "MAX_DEPTH = 16\n" ++
        "class RepoGraph:\n" ++
        "    def rank_nodes(self, query):\n" ++
        "        return []\n" ++
        "    def _private_step(self):\n" ++
        "        pass\n" ++
        "def build_map(root):\n" ++
        "    return RepoGraph()\n";

    let py_out = extractSymbols(alloc, "aider/repomap.py", py_src)?;
    defer py_out.deinit();
    expect(containsSymbolName(&py_out, "commented_py")).toBe(false);
    expect(containsSymbolName(&py_out, "docstring_fake")).toBe(false);
    expect(hasSymbol(&py_out, "os", SymbolKind.Import, false, 6)).toBe(true);
    expect(hasSymbol(&py_out, "MAX_DEPTH", SymbolKind.Const, true, 7)).toBe(true);
    expect(hasSymbol(&py_out, "RepoGraph", SymbolKind.Class, true, 8)).toBe(true);
    expect(hasSymbol(&py_out, "rank_nodes", SymbolKind.Method, true, 9)).toBe(true);
    expect(hasSymbol(&py_out, "_private_step", SymbolKind.Method, false, 11)).toBe(true);
    expect(hasSymbol(&py_out, "build_map", SymbolKind.Function, true, 13)).toBe(true);

    // 3d. Go
    const go_src =
        "package net\n" ++
        "import \"fmt\"\n" ++
        "type Router struct {\n" ++
        "    port int\n" ++
        "}\n" ++
        "type Handler interface {\n" ++
        "    Serve()\n" ++
        "}\n" ++
        "func (r *Router) Dispatch(path string) error {\n" ++
        "    return nil\n" ++
        "}\n" ++
        "func internalDial(addr string) {}\n";

    let go_out = extractSymbols(alloc, "pkg/net/router.go", go_src)?;
    defer go_out.deinit();
    expect(hasSymbol(&go_out, "fmt", SymbolKind.Import, false, 2)).toBe(true);
    expect(hasSymbol(&go_out, "Router", SymbolKind.Struct, true, 3)).toBe(true);
    expect(hasSymbol(&go_out, "Handler", SymbolKind.Trait, true, 6)).toBe(true);
    expect(hasSymbol(&go_out, "Dispatch", SymbolKind.Method, true, 9)).toBe(true);
    expect(hasSymbol(&go_out, "internalDial", SymbolKind.Function, false, 12)).toBe(true);
});

test("4. @cap/repomap — Cross-file reference counting, query scoring & deterministic ranking", () => {
    const alloc = std.heap.page_allocator;
    let rm = RepoMap.init(alloc);
    defer rm.deinit();

    // File 0: core auth module (referenced by both api.cp and cli.cp)
    rm.addFile("src/auth/token.cp",
        "pub struct AuthToken {\n" ++
        "    pub fn verifySignature(*_): bool { return true; }\n" ++
        "}\n" ++
        "pub fn issueJwtToken(user_id: []const u8): AuthToken { return AuthToken {}; }\n"
    )?;

    // File 1: api handler referencing AuthToken & issueJwtToken
    rm.addFile("src/server/api.cp",
        "pub fn handleLogin(user: []const u8): AuthToken {\n" ++
        "    const tok = issueJwtToken(user);\n" ++
        "    return tok;\n" ++
        "}\n"
    )?;

    // File 2: unrelated math utility
    rm.addFile("src/util/math.cp",
        "pub fn addNumbers(a: i32, b: i32): i32 { return a + b; }\n"
    )?;

    expect_eq(rm.fileCount(), 3 as usize);

    // Without query, cross-file references should rank `src/auth/token.cp` #1
    const ref_order = rm.rankFiles();
    expect_eq(ref_order[0], 0 as usize);
    const f0 = rm.getFile(0) orelse unreachable;
    expect(f0.ref_count >= 2).toBe(true);

    // With query targeting math/addNumbers, `src/util/math.cp` should jump to #1!
    const terms: [2][]const u8 = ["addNumbers", "math"];
    rm.scoreByQuery(terms[0..]);
    const q_order = rm.rankFiles();
    expect_eq(q_order[0], 2 as usize);
});

test("5. @cap/repomap — renderRepoMap compact format & strict max_chars token-budget truncation", () => {
    const alloc = std.heap.page_allocator;
    let rm = RepoMap.init(alloc);
    defer rm.deinit();

    rm.addFile("src/core/scheduler.cp",
        "pub struct TaskScheduler {\n" ++
        "    pub fn scheduleJob(*_, id: u64): void {}\n" ++
        "    pub fn cancelJob(*_, id: u64): bool { return true; }\n" ++
        "}\n" ++
        "pub fn createDefaultScheduler(): TaskScheduler { return TaskScheduler {}; }\n"
    )?;

    rm.addFile("src/core/worker.cp",
        "pub fn runWorkerLoop(sched: *TaskScheduler): void {\n" ++
        "    sched.scheduleJob(1);\n" ++
        "}\n"
    )?;

    // 5a. Generous budget: renders full formatted tree
    const full_map = rm.renderRepoMap(alloc, 4096)?;
    defer alloc.free(full_map);
    expect(full_map.len > 0).toBe(true);
    expect(full_map.len <= 4096).toBe(true);
    expect(containsSubstr(full_map, "src/core/scheduler.cp:\n")).toBe(true);
    expect(containsSubstr(full_map, "│ L1: pub struct TaskScheduler")).toBe(true);
    expect(containsSubstr(full_map, "│ L2: pub fn scheduleJob(*_, id: u64): void")).toBe(true);
    expect(containsSubstr(full_map, "src/core/worker.cp:\n")).toBe(true);

    // 5b. Tight budgets: strictly bounded by `max_chars`
    const budgets: [5]usize = [0, 10, 45, 90, 160];
    let i: usize = 0;
    while (i < budgets.len) {
        const cap_limit = budgets[i];
        const rendered = rm.renderRepoMap(alloc, cap_limit)?;
        defer alloc.free(rendered);
        expect(rendered.len <= cap_limit).toBe(true);
        if (cap_limit == 0) {
            expect_eq(rendered.len, 0 as usize);
        }
        i += 1;
    }
});

test("6. @cap/repomap — Zero-leak DebugAllocator RAII (~init & deinit) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Standalone FileOutline RAII (automatic `~init()` on scope exit)
        let outline = extractSymbols(alloc, "src/raii.cp",
            "pub struct Guard {}\n" ++
            "pub fn acquire(): Guard { return Guard {}; }\n"
        )?;
        expect_eq(outline.symbolCount(), 2 as usize);

        // RepoMap with explicit `deinit()` + automatic `~init()` idempotency
        let rm = RepoMap.init(alloc);
        defer rm.deinit();

        rm.addFile("a.cp", "pub fn alpha(): i32 { return 1; }\n")?;
        rm.addFile("b.cp", "pub fn beta(): i32 { return alpha(); }\n")?;

        let pre = extractSymbols(alloc, "c.py", "def gamma():\n    return 3\n")?;
        rm.addOutline(*pre)?;

        const terms: [1][]const u8 = ["alpha"];
        rm.scoreByQuery(terms[0..]);
        const rendered = rm.renderRepoMap(alloc, 256)?;
        alloc.free(rendered);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
