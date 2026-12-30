// cpc_cp/test/testMigrateTsRs.cp
// Comprehensive executable test suite for Phase 3 Batch 2:
//   - Rust -> CP migrator (`migrateRustSource`, `transpileRustToCp`)
//   - TypeScript -> CP migrator (`migrateTsSource`, `transpileTsToCp`, `TsMigrator`)
//   - TS Test -> `cap:test` lowering (`isTsTestFile`, `rewriteTsExpectCalls`, `lowerTsTestToCapTest`)
// Verified with `std.heap.DebugAllocator(.{})` for 0-byte memory leaks!

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { migrateRustSource, transpileRustToCp } from "../src/migrate/rs.cp";
import { rsSnippetParsesOk } from "../src/migrate/rs_util.cp";
import { migrateTsSource, transpileTsToCp, TsMigrator } from "../src/migrate/ts.cp";
import { cpSnippetParsesOk } from "../src/migrate/ts_util.cp";
import { isTsTestFile, rewriteTsExpectCalls, lowerTsTestToCapTest } from "../src/migrate/ts_stmt.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\n--- ACTUAL ---\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

fn assertNotContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) != null) {
        std.debug.print("ASSERT NOT CONTAINS FAILED ({s}): unexpectedly found \"{s}\"\n--- ACTUAL ---\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

// ============================================================================
// 1. Rust -> CP Migration Tests
// ============================================================================

fn testRustStructsEnumsTraitsImpls(alloc: std.mem.Allocator): RaiiColError!void {
    const rs =
        "use serde::Deserialize;\n" ++
        "use std::collections::HashMap;\n" ++
        "use crate::router::Route;\n" ++
        "\n" ++
        "#[derive(Debug, Clone)]\n" ++
        "pub struct ServerConfig<'a> {\n" ++
        "    pub host: &'a str,\n" ++
        "    pub port: u16,\n" ++
        "    pub timeout: Option<u64>,\n" ++
        "    pub tags: Vec<String>,\n" ++
        "}\n" ++
        "\n" ++
        "pub enum Status {\n" ++
        "    Ok,\n" ++
        "    Redirect(String),\n" ++
        "    Error { code: i32, msg: String },\n" ++
        "}\n" ++
        "\n" ++
        "pub trait Handler {\n" ++
        "    fn handle(&self, req: &str) -> Result<String, String>;\n" ++
        "    fn reset(&mut self);\n" ++
        "}\n" ++
        "\n" ++
        "impl Handler for ServerConfig {\n" ++
        "    fn handle(&self, req: &str) -> Result<String, String> {\n" ++
        "        println!(\"handling {}\", req);\n" ++
        "        return self.host;\n" ++
        "    }\n" ++
        "    fn reset(&mut self) {\n" ++
        "        self.port = 8080;\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "impl ServerConfig {\n" ++
        "    pub fn default_port() -> u16 {\n" ++
        "        return 8080;\n" ++
        "    }\n" ++
        "}\n";

    const res = transpileRustToCp(alloc, rs, "src/server.rs")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "// Migrated from Rust (src/server.rs)", "rs banner");
    assertContains(cp, "import { Deserialize } from \"cap:json\";", "rs serde->cap:json");
    assertContains(cp, "import { Route } from \"./router.cp\";", "rs crate->relative");
    assertContains(cp, "pub struct ServerConfig {", "rs struct lifetime erased");
    assertContains(cp, "host: string = \"\";", "rs &str -> string");
    assertContains(cp, "port: u16 = 0;", "rs u16 field");
    assertContains(cp, "timeout: u64? = null;", "rs Option<u64> -> u64?");
    assertContains(cp, "tags: []string;", "rs Vec<String> -> []string");
    assertContains(cp, "pub enum Status {", "rs enum");
    assertContains(cp, "Redirect: string,", "rs tuple variant");
    assertContains(cp, "Error: { code: i32, msg: string },", "rs struct variant");
    assertContains(cp, "pub trait Handler {", "rs trait");
    assertContains(cp, "fn handle(req: string): string!;", "rs trait method &self omitted + Result->!");
    assertContains(cp, "fn reset(*_);", "rs trait &mut self -> *_");
    assertContains(cp, "impl Handler for ServerConfig {", "rs trait impl");
    assertContains(cp, "fn ServerConfig_default_port(): u16", "rs inherent impl hoisted");
    assertTrue(rsSnippetParsesOk(alloc, cp)?, "rs transpiled output parses cleanly in cpc_cp");
}

fn testRustControlFlowMacrosAndTopLevel(alloc: std.mem.Allocator): RaiiColError!void {
    const rs =
        "pub type Port = u16;\n" ++
        "pub const MAX_CONN: usize = 1024;\n" ++
        "\n" ++
        "pub fn process(items: Vec<i32>, maybe: Option<i32>) -> Result<(), String> {\n" ++
        "    let mut total: i32 = 0;\n" ++
        "    if let Some(v) = maybe {\n" ++
        "        total += v;\n" ++
        "    }\n" ++
        "    for x in items {\n" ++
        "        total += x;\n" ++
        "    }\n" ++
        "    match total {\n" ++
        "        0 => { println!(\"zero\"); },\n" ++
        "        _ => { println!(\"nonzero\"); },\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "macro_rules! my_macro {\n" ++
        "    ($x:expr) => { $x + 1 };\n" ++
        "}\n";

    const migrated = migrateRustSource(alloc, rs)?;
    const cp = migrated.asSlice();

    assertContains(cp, "pub type Port = u16;", "rs type alias");
    assertContains(cp, "pub const MAX_CONN: usize = 1024;", "rs const");
    assertContains(cp, "pub fn process(items: []i32, maybe: i32?): !", "rs Result<(), E> -> : !");
    assertContains(cp, "let total: i32 = 0;", "rs let mut -> let");
    assertContains(cp, "if (v := maybe) {", "rs if let Some -> if (v := ...)");
    assertContains(cp, "for (x of items) {", "rs for in -> for of");
    assertContains(cp, "switch (total) {", "rs match -> switch");
    assertContains(cp, "TODO(cap-migrate): replace Rust macro", "rs macro_rules TODO");
    assertTrue(rsSnippetParsesOk(alloc, cp)?, "rs control flow output parses cleanly");
}

// ============================================================================
// 2. TypeScript -> CP Migration Tests (mirroring `ts.rs` unit tests)
// ============================================================================

fn testTsInterfaceAndTypes(alloc: std.mem.Allocator): RaiiColError!void {
    const ts =
        "import { readFile } from 'node:fs';\n" ++
        "import { helper } from './util.ts';\n" ++
        "\n" ++
        "export interface UserConfig {\n" ++
        "    name: string;\n" ++
        "    retries?: number;\n" ++
        "    tags: string[];\n" ++
        "    headers: Record<string, string>;\n" ++
        "    payload: Uint8Array;\n" ++
        "    items: Array<number>;\n" ++
        "}\n" ++
        "\n" ++
        "export type Complex<T> = T extends string ? number : never;\n";

    const migrator = TsMigrator.init(alloc);
    const res = migrator.transpile(ts, "src/config.ts")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "// Migrated from TypeScript (src/config.ts) via cap from -ts", "ts banner");
    assertContains(cp, "import { readFile } from \"cap:fs\";", "ts node:fs -> cap:fs");
    assertContains(cp, "import { helper } from \"./util.cp\";", "ts .ts -> .cp");
    assertContains(cp, "pub struct UserConfig {", "ts interface -> struct");
    assertContains(cp, "name: string = \"\";", "ts string field");
    assertContains(cp, "retries: f64? = null;", "ts optional number -> f64?");
    assertContains(cp, "tags: []string = [];", "ts string[] -> []string");
    assertContains(cp, "headers: Map<string, string>;", "ts Record -> Map");
    assertContains(cp, "payload: []u8 = [];", "ts Uint8Array -> []u8");
    assertContains(cp, "items: []f64 = [];", "ts Array<number> -> []f64");
    assertContains(cp, "pub type Complex = string; // TODO(cap-migrate): complex TS conditional/mapped type", "ts complex type");
    assertTrue(res.todo_count >= 1, "ts complex type increments todo_count");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "ts interface output parses cleanly");
}

fn testTsClassMutSelfAndStatements(alloc: std.mem.Allocator): RaiiColError!void {
    const ts =
        "export class Counter {\n" ++
        "    count: number = 0;\n" ++
        "\n" ++
        "    constructor(initial: number) {\n" ++
        "        this.count = initial;\n" ++
        "    }\n" ++
        "\n" ++
        "    async increment(step: number): Promise<number> {\n" ++
        "        var next = this.count + step;\n" ++
        "        if (next === undefined) {\n" ++
        "            throw new Error('invalid');\n" ++
        "        }\n" ++
        "        try {\n" ++
        "            this.count = next;\n" ++
        "        } catch (e) {\n" ++
        "            console.error('failed');\n" ++
        "        }\n" ++
        "        return this.count;\n" ++
        "    }\n" ++
        "\n" ++
        "    getCount(): number {\n" ++
        "        return this.count;\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "export const makeCounter = (n: number): Counter => new Counter(n);\n";

    const res = transpileTsToCp(alloc, ts, "src/counter.ts")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "pub class Counter {", "ts class");
    assertContains(cp, "pub static fn init(initial: f64): Counter {", "ts constructor -> static fn init");
    assertContains(cp, "pub async fn increment(*_, step: f64): f64 {", "ts mutating method *_");
    assertContains(cp, "pub fn getCount(): f64 {", "ts readonly method omits _");
    assertContains(cp, "let next = _.count + step;", "ts var->let, this.->_.");
    assertContains(cp, "if (next == null) {", "ts === undefined -> == null");
    assertContains(cp, "return; // TODO(cap-migrate): throw -> error return", "ts throw");
    assertContains(cp, "@print(\"failed\");", "ts console.error -> @print");
    assertContains(cp, "pub fn makeCounter(n: f64): Counter { return Counter.init(n); }", "ts top-level arrow + new");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "ts class output parses cleanly");
}

fn testTsPromiseCombinatorsAndTransitiveMutSelf(alloc: std.mem.Allocator): RaiiColError!void {
    const ts =
        "export async function fetchDashboard(): Promise<void> {\n" ++
        "    const results = await Promise.all([fetchUsers(), fetchOrders()]);\n" ++
        "    const fastest = await Promise.race([fetchPrimary(), fetchBackup()]);\n" ++
        "    const literal = \"Promise.all([untouched])\";\n" ++
        "    console.log(results, fastest, literal);\n" ++
        "}\n" ++
        "\n" ++
        "export class Tracker {\n" ++
        "    count: number = 0;\n" ++
        "    items: string[] = [];\n" ++
        "    private bumpLeaf(): void {\n" ++
        "        this.count += 1;\n" ++
        "    }\n" ++
        "    private appendItem(item: string): void {\n" ++
        "        this.items.push(item);\n" ++
        "    }\n" ++
        "    public stepAndRecord(item: string): void {\n" ++
        "        this.bumpLeaf();\n" ++
        "        this.appendItem(item);\n" ++
        "    }\n" ++
        "    public outerCall(item: string): void {\n" ++
        "        this.stepAndRecord(item);\n" ++
        "    }\n" ++
        "    public readOnly(): number {\n" ++
        "        return this.count;\n" ++
        "    }\n" ++
        "}\n";

    const res = transpileTsToCp(alloc, ts, "src/dashboard.ts")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "const results = await joinAll([fetchUsers(), fetchOrders()]); // migrated: Promise.all -> joinAll", "Promise.all -> joinAll");
    assertContains(cp, "const fastest = await race([fetchPrimary(), fetchBackup()]); // migrated: Promise.race -> race", "Promise.race -> race");
    assertContains(cp, "const literal = \"Promise.all([untouched])\";", "string literal untouched");
    assertContains(cp, "fn joinAll<T>(items: T): T { return items; }", "joinAll helper injected");
    assertContains(cp, "fn bumpLeaf(*_)", "direct mutating leaf");
    assertContains(cp, "fn appendItem(*_, item: string)", "array push mutating leaf");
    assertContains(cp, "pub fn stepAndRecord(*_, item: string)", "transitive mutating 1-hop");
    assertContains(cp, "pub fn outerCall(*_, item: string)", "transitive mutating 2-hop");
    assertContains(cp, "pub fn readOnly(): f64", "readonly stays immutable");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "ts promise + transitive mut parses cleanly");
}

fn testTsPrivateFieldsSymbolBracelessAndLoops(alloc: std.mem.Allocator): RaiiColError!void {
    const ts =
        "export const MAIN_WORLD = Symbol(\"mainWorld\");\n" ++
        "export const DISPOSE_SYM = Symbol.dispose;\n" ++
        "\n" ++
        "export class Browser {\n" ++
        "    #logger: string;\n" ++
        "    #count = 0;\n" ++
        "    constructor(logger: string) {\n" ++
        "        super(logger);\n" ++
        "        this.#logger = logger;\n" ++
        "        this.#count = 1;\n" ++
        "    }\n" ++
        "    #helper(): void {\n" ++
        "        this.#count += 1;\n" ++
        "    }\n" ++
        "    getLogger(): string {\n" ++
        "        return this.#logger;\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "export function resolveUrl(url: string, useHttp: boolean, items: string[]): string {\n" ++
        "    const label = useHttp ? \"http\" : \"https\";\n" ++
        "    const fallback = url ?? label;\n" ++
        "    for (const item of items) {\n" ++
        "        console.log(item);\n" ++
        "    }\n" ++
        "    for (let i = 0; i < 3; i += 1) {\n" ++
        "        console.log(i);\n" ++
        "    }\n" ++
        "    if (url.startsWith(\"file://\"))\n" ++
        "        return url;\n" ++
        "    else if (useHttp)\n" ++
        "        return fallback;\n" ++
        "    else\n" ++
        "        return \"\";\n" ++
        "}\n";

    const migrated = migrateTsSource(alloc, ts)?;
    const cp = migrated.asSlice();

    assertContains(cp, "pub const MAIN_WORLD = \"__symbol_mainWorld\";", "Symbol(desc)");
    assertContains(cp, "pub const DISPOSE_SYM = \"__symbol_dispose\";", "Symbol.dispose");
    assertNotContains(cp, "Symbol(", "no raw Symbol(");
    assertContains(cp, "_priv_logger: string = \"\";", "#logger -> _priv_logger");
    assertContains(cp, "self_val._priv_logger = logger;", "ctor self_val._priv_logger");
    assertContains(cp, "fn _priv_helper(*_) {", "#helper -> _priv_helper(*_)");
    assertNotContains(cp, "#", "no raw # private tokens");
    assertContains(cp, "const label = if (useHttp) \"http\" else \"https\";", "ternary -> if/else");
    assertContains(cp, "const fallback = url ?? label;", "nullish coalescing preserved");
    assertContains(cp, "for (item of items) {", "for..of lowered");
    assertContains(cp, "while (i < 3) {", "c-for lowered to while");
    assertContains(cp, "if (url.startsWith(\"file://\")) {", "braceless multiline if wrapped");
    assertContains(cp, "else if (useHttp) {", "braceless multiline else-if wrapped");
    assertContains(cp, "else {", "braceless multiline else wrapped");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "ts private/symbol/braceless/loops parses cleanly");
}

// ============================================================================
// 3. TS Test Lowering Pass (`ts_test.rs` parity)
// ============================================================================

fn testTsTestSuiteLowering(alloc: std.mem.Allocator): RaiiColError!void {
    const ts_test =
        "import { describe, test, expect } from 'bun:test';\n" ++
        "\n" ++
        "describe('math suite', () => {\n" ++
        "    test('addition works', async () => {\n" ++
        "        const sum = await computeSum(2, 3);\n" ++
        "        expect(sum).toBe(5);\n" ++
        "        expect(sum).not.toBe(4);\n" ++
        "        expect(sum).toBeGreaterThan(3);\n" ++
        "        expect(sum).toBeDefined();\n" ++
        "    });\n" ++
        "});\n";

    assertTrue(isTsTestFile("math.test.ts", ts_test), "isTsTestFile detects .test.ts");
    assertTrue(!isTsTestFile("math.ts", "export const x = 1;"), "isTsTestFile false on plain .ts");

    const single_exp = rewriteTsExpectCalls(alloc, "expect(arr).toHaveLength(3);")?;
    assertContains(single_exp.asSlice(), "expect_eq((arr).len == 3, true);", "rewriteTsExpectCalls toHaveLength");

    const res = transpileTsToCp(alloc, ts_test, "math.test.ts")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "import { test, expect_eq } from \"cap:test\";", "cap:test import");
    assertContains(cp, "// [cap-test] describe(", "describe unwrapped");
    assertContains(cp, "test(\"addition works\", () => {", "async arrow test normalized");
    assertContains(cp, "const sum = computeSum(2, 3);", "await stripped");
    assertContains(cp, "expect_eq(sum, 5);", "expect.toBe -> expect_eq");
    assertContains(cp, "expect_eq(sum != 4, true);", "expect.not.toBe -> expect_eq");
    assertContains(cp, "expect_eq(sum > 3, true);", "expect.toBeGreaterThan");
    assertContains(cp, "expect_eq(sum != null, true);", "expect.toBeDefined");
    assertContains(cp, "fn main() {", "top-level test wrapped in main");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "lowered TS test parses cleanly");

    // Also test direct lowerTsTestToCapTest helper
    const direct = lowerTsTestToCapTest(alloc, "test(\"direct\", async () => {\n    expect(1).toEqual(1);\n});\n")?;
    assertContains(direct.asSlice(), "expect_eq(1, 1);", "direct lowerTsTestToCapTest");
    assertContains(direct.asSlice(), "fn main() {", "direct wrap main");
}

fn testTsSwitchTemplateRegexAndOperators(alloc: std.mem.Allocator): RaiiColError!void {
    const ts =
        "export enum Color {\n" ++
        "    Red = 1,\n" ++
        "    Blue = 2,\n" ++
        "}\n" ++
        "\n" ++
        "export function inspectValue(x: unknown, flag: boolean): string {\n" ++
        "    const kind = typeof x;\n" ++
        "    const castVal = (x as string)!;\n" ++
        "    const msg = `kind=${flag === true ? 'on' : 'off'}`;\n" ++
        "    const pat = /foo\\+bar/g;\n" ++
        "    const chained = obj?.nested?.name ?? \"anon\";\n" ++
        "    switch (kind) {\n" ++
        "        case 'string':\n" ++
        "            return castVal;\n" ++
        "        default:\n" ++
        "            return msg;\n" ++
        "    }\n" ++
        "}\n";

    const res = transpileTsToCp(alloc, ts, "src/ops.ts")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "pub enum Color {", "ts enum");
    assertContains(cp, "const kind = @typeName(x);", "typeof -> @typeName");
    assertContains(cp, "const castVal = (x);", "as + non-null ! stripped");
    assertContains(cp, "kind=${if (flag == true) \"on\" else \"off\"}", "template interpolation lowered");
    assertContains(cp, "const pat = \"foo\\\\+bar\";", "regex sanitized");
    assertContains(cp, "const chained = obj?.nested?.name ?? \"anon\";", "optional chaining + nullish coalescing");
    assertContains(cp, "switch (kind) {", "switch header");
    assertContains(cp, "\"string\" => {", "case arm");
    assertContains(cp, "else => {", "default arm");
    assertTrue(cpSnippetParsesOk(alloc, cp)?, "ts switch/template/regex parses cleanly");
}

fn testRustRawStringsByteLiteralsAndTupleStructs(alloc: std.mem.Allocator): RaiiColError!void {
    const rs =
        "/* outer /* nested */ comment */\n" ++
        "pub struct Wrapper<T>(pub T, usize);\n" ++
        "pub fn greet() -> String {\n" ++
        "    let raw = r#\"hello \"world\"\"#;\n" ++
        "    let ch = b'A';\n" ++
        "    return raw;\n" ++
        "}\n";

    const res = transpileRustToCp(alloc, rs, "src/raw.rs")?;
    const cp = res.cp_code.asSlice();

    assertContains(cp, "pub struct Wrapper<T> {", "rs tuple struct");
    assertContains(cp, "_0: T;", "rs tuple field 0");
    assertContains(cp, "_1: usize = 0;", "rs tuple field 1");
    assertContains(cp, "let raw = \"hello \\\"world\\\"\";", "rs raw string escaped");
    assertContains(cp, "let ch = 65;", "rs byte char b'A' -> 65");
    assertTrue(rsSnippetParsesOk(alloc, cp)?, "rs raw strings + tuple struct parses cleanly");
}

fn runZeroLeak(name: []const u8, comptime f: auto)! {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();
    f(alloc)?;
    const st = dba.deinit();
    if (st != .ok) {
        std.debug.print("LEAK DETECTED in {s}\n", .{name});
        std.process.exit(1);
    }
}

pub fn main()! {
    runZeroLeak("testRustStructsEnumsTraitsImpls", testRustStructsEnumsTraitsImpls)?;
    runZeroLeak("testRustControlFlowMacrosAndTopLevel", testRustControlFlowMacrosAndTopLevel)?;
    runZeroLeak("testTsInterfaceAndTypes", testTsInterfaceAndTypes)?;
    runZeroLeak("testTsClassMutSelfAndStatements", testTsClassMutSelfAndStatements)?;
    runZeroLeak("testTsPromiseCombinatorsAndTransitiveMutSelf", testTsPromiseCombinatorsAndTransitiveMutSelf)?;
    runZeroLeak("testTsPrivateFieldsSymbolBracelessAndLoops", testTsPrivateFieldsSymbolBracelessAndLoops)?;
    runZeroLeak("testTsTestSuiteLowering", testTsTestSuiteLowering)?;
    runZeroLeak("testTsSwitchTemplateRegexAndOperators", testTsSwitchTemplateRegexAndOperators)?;
    runZeroLeak("testRustRawStringsByteLiteralsAndTupleStructs", testRustRawStringsByteLiteralsAndTupleStructs)?;

    std.debug.print("PASS: cpc_cp Phase 3 Batch 2 (Rust->CP & TS->CP migrators + TS test lowering, 9 suites) — 0 leaks!\n", .{});
}
