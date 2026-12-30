// cpc_cp/test/testPhase3LspMcpMig.cp
// Comprehensive executable test suite for Phase 3 Batch 1:
//   lsp.cp, mcp.cp, migrate/registry.cp, migrate/deps.cp, migrate/deps_resolve.cp,
//   migrate/js_infer.cp, migrate/js_infer_expr.cp
// Verifies 0-byte memory leaks under std.heap.DebugAllocator(.{}){} for every suite.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { test, expect_eq } from "cap:test";
import { StringList, joinPaths, isFilePath, readFileOwned } from "../src/resolver.cp";
import {
    LspPosition,
    frameLspMessage,
    parseFramedLspMessage,
    positionToOffset,
    offsetToPosition,
    LspServer
} from "../src/lsp.cp";
import { handleMcpRequestLine } from "../src/mcp.cp";
import {
    PackageEcosystem,
    RegistryEntryInput,
    RegistryIndex,
    parsePkgSpec,
    normalizeCapPkgSlug,
    isPermissiveLicense,
    cleanRepoUrl,
    parseNpmMetadataJson,
    parseCrateMetadataJson,
    generateAbsorbedCapJson,
    emitPackageDocsAndTypes
} from "../src/migrate/registry.cp";
import {
    SourceLang,
    DepTierKind,
    ProjectMigrateSummary,
    parsePackageJsonStr,
    parseCargoTomlStr,
    parseCargoTomlDeps
} from "../src/migrate/deps.cp";
import {
    DepMap,
    resolveBuiltinOrOfficial,
    locateLocalDepSource,
    rewriteImportSource,
    generateCapJson,
    generateMigrateMd
} from "../src/migrate/deps_resolve.cp";
import {
    ProjectCallSiteIndex,
    isJsFilePath,
    preprocessJsToTypedTs
} from "../src/migrate/js_infer.cp";

fn contains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn ensureDir(path: []const u8) {
    if (!exists(path)) mkdir(path);
}

fn cleanupTree(path: []const u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.deleteTree(.cwd(), io, path) catch {};
}

// ============================================================================
// 1. LSP Tests (`lsp.cp`)
// ============================================================================

fn runLspTests(alloc: std.mem.Allocator)! {
    // 1a. Content-Length framing round-trip (single, partial, concatenated)
    const body1 = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}";
    const framed1 = frameLspMessage(alloc, body1)?;
    expect_eq(contains(framed1.asSlice(), "Content-Length: 58\r\n\r\n"), true);

    const parsed1 = parseFramedLspMessage(framed1.asSlice());
    expect_eq(parsed1 != null, true);
    const f1 = parsed1.?;
    expect_eq(std.mem.eql(u8, framed1.asSlice()[f1.body_start..f1.body_end], body1), true);
    expect_eq(f1.consumed, framed1.len);

    // Partial buffer returns null
    expect_eq(parseFramedLspMessage(framed1.asSlice()[0 .. framed1.len - 3]) == null, true);

    // Position <-> offset conversion
    const sample_src = "pub fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\npub fn caller(): i32 {\n    return add(1, 2);\n}\n";
    const off_add = positionToOffset(sample_src, LspPosition{ line: 0, character: 7 });
    expect_eq(off_add != null, true);
    expect_eq(off_add.?, 7);
    const back_pos = offsetToPosition(sample_src, 7);
    expect_eq(back_pos.line, 0);
    expect_eq(back_pos.character, 7);

    // 1b. Full LSP lifecycle: initialize -> initialized -> didOpen -> hover -> definition -> completion -> didChange(err) -> shutdown -> exit
    let server = LspServer.init(alloc);
    let out = StringList.init(alloc);

    // initialize
    server.handleMessage(body1, &out)?;
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"hoverProvider\":true"), true);
    expect_eq(contains(out.get(0), "\"definitionProvider\":true"), true);
    expect_eq(contains(out.get(0), "\"textDocumentSync\":1"), true);

    // initialized
    out.clear();
    server.handleMessage("{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}", &out)?;
    expect_eq(server.initialized, true);
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "CP LSP Server initialized!"), true);

    // didOpen valid doc
    out.clear();
    const open_req =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{" ++
        "\"uri\":\"file:///tmp/lsp_demo.cp\",\"languageId\":\"cp\",\"version\":1," ++
        "\"text\":\"pub fn add(a: i32, b: i32): i32 {\\n    return a + b;\\n}\\npub fn caller(): i32 {\\n    return add(1, 2);\\n}\\n\"}}}";
    server.handleMessage(open_req, &out)?;
    expect_eq(server.documentCount(), 1);
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"method\":\"textDocument/publishDiagnostics\""), true);
    expect_eq(contains(out.get(0), "\"diagnostics\":[]"), true);

    // hover on `add` at line 0, col 7
    out.clear();
    const hover_req =
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"textDocument/hover\",\"params\":{" ++
        "\"textDocument\":{\"uri\":\"file:///tmp/lsp_demo.cp\"},\"position\":{\"line\":0,\"character\":7}}}";
    server.handleMessage(hover_req, &out)?;
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "fn add"), true);

    // gotoDefinition on `add` call at line 4, col 11
    out.clear();
    const def_req =
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"textDocument/definition\",\"params\":{" ++
        "\"textDocument\":{\"uri\":\"file:///tmp/lsp_demo.cp\"},\"position\":{\"line\":4,\"character\":11}}}";
    server.handleMessage(def_req, &out)?;
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"uri\":\"file:///tmp/lsp_demo.cp\""), true);
    expect_eq(contains(out.get(0), "\"line\":0"), true);

    // completion
    out.clear();
    const comp_req =
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"textDocument/completion\",\"params\":{" ++
        "\"textDocument\":{\"uri\":\"file:///tmp/lsp_demo.cp\"},\"position\":{\"line\":4,\"character\":4}}}";
    server.handleMessage(comp_req, &out)?;
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"label\":\"@spawn\""), true);
    expect_eq(contains(out.get(0), "\"label\":\"cap:io\""), true);
    expect_eq(contains(out.get(0), "\"label\":\"caller\""), true);

    // didChange with syntax error -> diagnostics non-empty
    out.clear();
    const chg_req =
        "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{" ++
        "\"textDocument\":{\"uri\":\"file:///tmp/lsp_demo.cp\",\"version\":2}," ++
        "\"contentChanges\":[{\"text\":\"pub fn broken() {\\n    let x = ;\\n}\\n\"}]}}";
    server.handleMessage(chg_req, &out)?;
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"method\":\"textDocument/publishDiagnostics\""), true);
    expect_eq(contains(out.get(0), "\"severity\":1"), true);

    // shutdown + exit
    out.clear();
    server.handleMessage("{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"shutdown\"}", &out)?;
    expect_eq(server.shutdown_requested, true);
    expect_eq(out.count(), 1);
    expect_eq(contains(out.get(0), "\"result\":null"), true);

    out.clear();
    server.handleMessage("{\"jsonrpc\":\"2.0\",\"method\":\"exit\"}", &out)?;
    expect_eq(server.should_exit, true);
    expect_eq(out.count(), 0);
}

// ============================================================================
// 2. MCP Tests (`mcp.cp`)
// ============================================================================

fn runMcpTests(alloc: std.mem.Allocator)! {
    const pid = std.os.linux.getpid();
    let tmp_root = OwnedBytes.init(alloc);
    tmp_root.appendFmt("/tmp/cpc_cp_phase3_mcp_{d}", .{pid})?;
    cleanupTree(tmp_root.asSlice());
    ensureDir(tmp_root.asSlice());
    defer cleanupTree(tmp_root.asSlice());

    const ok_file = joinPaths(alloc, tmp_root.asSlice(), "math.cp")?;
    writeFileSync(
        ok_file.asSlice(),
        "/// Add two integers.\npub fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\n",
    );

    const caller_file = joinPaths(alloc, tmp_root.asSlice(), "test_math.cp")?;
    writeFileSync(
        caller_file.asSlice(),
        "import { add } from \"./math.cp\";\npub fn run(): i32 {\n    return add(2, 3);\n}\n",
    );

    const unrelated_file = joinPaths(alloc, tmp_root.asSlice(), "test_other.cp")?;
    writeFileSync(
        unrelated_file.asSlice(),
        "pub fn solo(): i32 {\n    return 42;\n}\n",
    );

    const err_file = joinPaths(alloc, tmp_root.asSlice(), "broken.cp")?;
    writeFileSync(err_file.asSlice(), "pub fn broken(a: i32) {\n    let x = ;\n}\n");

    const caps_file = joinPaths(alloc, tmp_root.asSlice(), "net_use.cp")?;
    writeFileSync(
        caps_file.asSlice(),
        "import { TcpListener } from \"cap:net\";\npub fn f() {\n    unsafe {\n        let x: i32 = 1;\n        * = x;\n    }\n}\n",
    );

    let resp = OwnedBytes.init(alloc);

    // 2a. initialize & notification
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "\"protocolVersion\":\"2025-03-26\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cpc-mcp\""), true);

    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", &resp)?, false);
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"ping\"}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "\"result\":{}"), true);

    // 2b. tools/list contains both cpc_* and cp_* tools
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/list\"}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cpc_check\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cpc_emit_types\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cpc_search_stdlib\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_check\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_fmt\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_map\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_show\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_affected\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_brief\""), true);
    expect_eq(contains(resp.asSlice(), "\"name\":\"cp_caps\""), true);

    // 2c. cp_check on valid & broken file
    let req = OwnedBytes.init(alloc);
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_check\",\"arguments\":{{\"path\":\"{s}\"}}}}}}", .{ok_file.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "\\\"status\\\":\\\"ok\\\""), true);

    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{{\"name\":\"cpc_check\",\"arguments\":{{\"path\":\"{s}\"}}}}}}", .{err_file.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "\\\"status\\\":\\\"error\\\""), true);

    // 2d. cpc_emit_types
    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{{\"name\":\"cpc_emit_types\",\"arguments\":{{\"path\":\"{s}\"}}}}}}", .{ok_file.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "fn add"), true);

    // 2e. cpc_search_stdlib
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"cpc_search_stdlib\",\"arguments\":{\"query\":\"cap:\"}}}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "Found "), true);

    // 2f. cp_fmt
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"cp_fmt\",\"arguments\":{\"code\":\"pub fn f(x: i32): i32 { return x; }\"}}}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "pub fn f"), true);

    // 2g. cp_map & cp_show
    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_map\",\"arguments\":{{\"path\":\"{s}\",\"docs\":true}}}}}}", .{tmp_root.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "Add two integers"), true);

    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_show\",\"arguments\":{{\"path\":\"{s}\",\"symbol\":\"add\",\"callers\":true}}}}}}", .{tmp_root.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "Callers (1)"), true);

    // 2h. cp_affected
    req.clear();
    req.appendFmt(
        "{{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_affected\",\"arguments\":{{\"root\":\"{s}\",\"changed\":[\"{s}\"],\"tests\":[\"{s}\",\"{s}\"],\"json\":true}}}}}}",
        .{ tmp_root.asSlice(), ok_file.asSlice(), caller_file.asSlice(), unrelated_file.asSlice() },
    )?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "test_math.cp"), true);

    // 2i. cp_brief
    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":12,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_brief\",\"arguments\":{{\"path\":\"{s}\",\"strict_raii\":true}}}}}}", .{ok_file.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "PASS"), true);

    // 2j. cp_caps (deny net -> E0242, deny unsafe -> E0241)
    req.clear();
    req.appendFmt("{{\"jsonrpc\":\"2.0\",\"id\":13,\"method\":\"tools/call\",\"params\":{{\"name\":\"cp_caps\",\"arguments\":{{\"path\":\"{s}\",\"caps\":\"fs\",\"deny_unsafe\":true}}}}}}", .{caps_file.asSlice()})?;
    expect_eq(handleMcpRequestLine(alloc, req.asSlice(), &resp)?, true);
    expect_eq(contains(resp.asSlice(), "E0241"), true);
    expect_eq(contains(resp.asSlice(), "E0242"), true);

    // 2k. unknown method & unknown tool -> -32601
    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":14,\"method\":\"nonexistent/method\"}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "-32601"), true);

    expect_eq(handleMcpRequestLine(alloc, "{\"jsonrpc\":\"2.0\",\"id\":15,\"method\":\"tools/call\",\"params\":{\"name\":\"does_not_exist\",\"arguments\":{}}}", &resp)?, true);
    expect_eq(contains(resp.asSlice(), "-32601"), true);
}

// ============================================================================
// 3. Migrate Registry Tests (`migrate/registry.cp`)
// ============================================================================

fn runRegistryTests(alloc: std.mem.Allocator)! {
    // 3a. parsePkgSpec
    const s1 = parsePkgSpec(alloc, "lodash")?;
    expect_eq(std.mem.eql(u8, s1.name.asSlice(), "lodash"), true);
    expect_eq(s1.has_version, false);

    const s2 = parsePkgSpec(alloc, "ms@2.1.3")?;
    expect_eq(std.mem.eql(u8, s2.name.asSlice(), "ms"), true);
    expect_eq(s2.has_version, true);
    expect_eq(std.mem.eql(u8, s2.version.asSlice(), "2.1.3"), true);

    const s3 = parsePkgSpec(alloc, "@types/node@20.11.0")?;
    expect_eq(std.mem.eql(u8, s3.name.asSlice(), "@types/node"), true);
    expect_eq(std.mem.eql(u8, s3.version.asSlice(), "20.11.0"), true);

    const s4 = parsePkgSpec(alloc, "@msgpack/msgpack")?;
    expect_eq(std.mem.eql(u8, s4.name.asSlice(), "@msgpack/msgpack"), true);
    expect_eq(s4.has_version, false);

    // 3b. normalizeCapPkgSlug & cleanRepoUrl
    const sl1 = normalizeCapPkgSlug(alloc, "lru-cache")?;
    const sl2 = normalizeCapPkgSlug(alloc, "serde_qs")?;
    const sl3 = normalizeCapPkgSlug(alloc, "@msgpack/msgpack")?;
    const cu1 = cleanRepoUrl(alloc, "git+https://github.com/capdux/cp.git")?;
    expect_eq(std.mem.eql(u8, sl1.asSlice(), "lru-cache"), true);
    expect_eq(std.mem.eql(u8, sl2.asSlice(), "serde-qs"), true);
    expect_eq(std.mem.eql(u8, sl3.asSlice(), "msgpack-msgpack"), true);
    expect_eq(std.mem.eql(u8, cu1.asSlice(), "https://github.com/capdux/cp"), true);

    // 3c. Permissive license compliance gate
    expect_eq(isPermissiveLicense("MIT"), true);
    expect_eq(isPermissiveLicense("Apache-2.0"), true);
    expect_eq(isPermissiveLicense("MIT OR Apache-2.0"), true);
    expect_eq(isPermissiveLicense("BSD-3-Clause"), true);
    expect_eq(isPermissiveLicense("ISC"), true);
    expect_eq(isPermissiveLicense("MIT OR GPL-3.0"), true);
    expect_eq(isPermissiveLicense("GPL-3.0"), false);
    expect_eq(isPermissiveLicense("AGPL-3.0-only"), false);
    expect_eq(isPermissiveLicense("LGPL-2.1"), false);
    expect_eq(isPermissiveLicense(""), false);

    // 3d. RegistryIndex lookup, alias, dedup upsert & JSON round-trip
    let idx = RegistryIndex.init(alloc)?;
    const al1: [2]([]const u8) = ["lru", "quick-lru"];
    idx.upsert(RegistryEntryInput{
        source_registry: "npm",
        source_name: "lru-cache",
        source_repo: "https://github.com/isaacs/node-lru-cache",
        license: "MIT",
        cp_target: "lru-cache",
        kind: "package",
        aliases: &al1,
        absorbed_at: "2026-11-26",
    })?;
    expect_eq(idx.lookup("lru-cache") != null, true);
    expect_eq(std.mem.eql(u8, idx.text(idx.lookup("quick-lru").?.cp_target), "lru-cache"), true);
    expect_eq(idx.lookup("nonexistent-pkg") == null, true);

    const al2: [1]([]const u8) = ["lru"];
    idx.upsert(RegistryEntryInput{
        source_registry: "npm",
        source_name: "lru-cache",
        license: "MIT",
        cp_target: "lru-cache",
        kind: "package",
        aliases: &al2,
    })?;
    expect_eq(idx.entryCount(), 1);

    let serialized = OwnedBytes.init(alloc);
    idx.toJsonPretty(&serialized)?;
    const reparsed = RegistryIndex.parseJson(alloc, serialized.asSlice())?;
    expect_eq(reparsed.entryCount(), 1);
    expect_eq(reparsed.lookup("lru") != null, true);

    // Load real workspace packages/registry.json if present
    if (isFilePath("/data/dev/cp/packages/registry.json")) {
        const real_idx = RegistryIndex.loadFromFile(alloc, "/data/dev/cp/packages/registry.json")?;
        expect_eq(real_idx.entryCount() > 0, true);
    }

    // 3e. Pure npm & crates.io metadata parsers + cap.json / doc emitter
    const npm_json =
        "{\"dist-tags\":{\"latest\":\"2.1.3\"},\"versions\":{\"2.1.3\":{" ++
        "\"license\":\"MIT\",\"repository\":{\"url\":\"git+https://github.com/vercel/ms.git\"}," ++
        "\"dist\":{\"tarball\":\"https://registry.npmjs.org/ms/-/ms-2.1.3.tgz\"}," ++
        "\"dependencies\":{\"helper-a\":\"^1.0.0\"}}}}";
    const npm_meta_opt = parseNpmMetadataJson(alloc, "ms", null, npm_json)?;
    expect_eq(npm_meta_opt != null, true);
    const npm_meta = npm_meta_opt.?;
    expect_eq(std.mem.eql(u8, npm_meta.version.asSlice(), "2.1.3"), true);
    expect_eq(std.mem.eql(u8, npm_meta.license.asSlice(), "MIT"), true);
    expect_eq(npm_meta.runtime_deps.len, 1);

    const crate_json =
        "{\"crate\":{\"max_stable_version\":\"1.0.5\",\"repository\":\"https://github.com/dtolnay/itoa\"}," ++
        "\"versions\":[{\"num\":\"1.0.5\",\"license\":\"MIT OR Apache-2.0\"}]}";
    const crate_deps = "{\"dependencies\":[{\"crate_id\":\"memchr\",\"req\":\"^2\",\"kind\":\"normal\",\"optional\":false},{\"crate_id\":\"criterion\",\"req\":\"^0.5\",\"kind\":\"dev\",\"optional\":false}]}";
    const crate_meta_opt = parseCrateMetadataJson(alloc, "itoa", null, crate_json, crate_deps)?;
    expect_eq(crate_meta_opt != null, true);
    const crate_meta = crate_meta_opt.?;
    expect_eq(crate_meta.runtime_deps.len, 1);
    expect_eq(std.mem.eql(u8, crate_meta.text(crate_meta.runtime_deps.items[0].name), "memchr"), true);

    const dep_tgts: [1]([]const u8) = ["helper-a"];
    const cap_j = generateAbsorbedCapJson(alloc, PackageEcosystem.Npm, "ms", "src/index.cp", &npm_meta, &dep_tgts)?;
    expect_eq(contains(cap_j.asSlice(), "\"name\": \"ms\""), true);
    expect_eq(contains(cap_j.asSlice(), "\"helper-a\": \"^1.0.0\""), true);

    const pid = std.os.linux.getpid();
    let pkg_tmp = OwnedBytes.init(alloc);
    pkg_tmp.appendFmt("/tmp/cpc_cp_phase3_reg_{d}", .{pid})?;
    cleanupTree(pkg_tmp.asSlice());
    defer cleanupTree(pkg_tmp.asSlice());
    const main_rel = emitPackageDocsAndTypes(alloc, pkg_tmp.asSlice(), "ms", &npm_meta)?;
    expect_eq(std.mem.eql(u8, main_rel.asSlice(), "src/index.cp"), true);
    const dcp_f = joinPaths(alloc, pkg_tmp.asSlice(), "src/index.d.cp")?;
    expect_eq(isFilePath(dcp_f.asSlice()), true);
}

// ============================================================================
// 4. Migrate Deps & Deps-Resolve Tests (`migrate/deps.cp` + `deps_resolve.cp`)
// ============================================================================

fn runDepsTests(alloc: std.mem.Allocator)! {
    // 4a. package.json parser (runtime takes precedence over dev)
    const pkg_json =
        "{\"name\":\"demo-app\",\"version\":\"1.2.3\"," ++
        "\"dependencies\":{\"memoirist\":\"^0.3.0\",\"shared-pkg\":\"^1.0.0\"}," ++
        "\"devDependencies\":{\"shared-pkg\":\"^2.0.0\",\"vitest\":\"^1.0.0\"}}";
    const parsed_pkg = parsePackageJsonStr(alloc, pkg_json, "fallback")?;
    expect_eq(std.mem.eql(u8, parsed_pkg.name.asSlice(), "demo-app"), true);
    expect_eq(std.mem.eql(u8, parsed_pkg.version.asSlice(), "1.2.3"), true);
    expect_eq(parsed_pkg.deps.len, 3);
    // Sorted: memoirist, shared-pkg (runtime!), vitest (dev)
    expect_eq(std.mem.eql(u8, parsed_pkg.text(parsed_pkg.deps.items[1].name), "shared-pkg"), true);
    expect_eq(parsed_pkg.deps.items[1].is_dev, false);
    expect_eq(std.mem.eql(u8, parsed_pkg.text(parsed_pkg.deps.items[2].name), "vitest"), true);
    expect_eq(parsed_pkg.deps.items[2].is_dev, true);

    // 4b. Cargo.toml parser (multiline inline table, dotted key, workspace, dev-deps)
    const cargo_sample =
        "[package]\n" ++
        "name = \"axum\"\n" ++
        "version.workspace = true\n\n" ++
        "[dependencies]\n" ++
        "http = \"1.0\"\n" ++
        "axum-core = { path = \"../axum-core\", version = \"0.4\" }\n" ++
        "tower-http = {\n" ++
        "    version = \"0.5\",\n" ++
        "    features = [\n" ++
        "        \"cors\",\n" ++
        "        \"trace\",\n" ++
        "    ]\n" ++
        "}\n" ++
        "bytes.workspace = true\n\n" ++
        "[dev-dependencies]\n" ++
        "reqwest = \"0.12\"\n";
    const parsed_cargo = parseCargoTomlStr(alloc, cargo_sample)?;
    expect_eq(std.mem.eql(u8, parsed_cargo.text(parsed_cargo.pkg_name), "axum"), true);
    expect_eq(parsed_cargo.pkg_version_workspace, true);
    expect_eq(std.mem.eql(u8, parsed_cargo.text(parsed_cargo.getDep("http").?.version), "1.0"), true);
    expect_eq(parsed_cargo.getDep("http").?.is_dev, false);
    expect_eq(std.mem.eql(u8, parsed_cargo.text(parsed_cargo.getDep("axum-core").?.path), "../axum-core"), true);
    expect_eq(std.mem.eql(u8, parsed_cargo.text(parsed_cargo.getDep("tower-http").?.version), "0.5"), true);
    expect_eq(parsed_cargo.getDep("bytes").?.workspace, true);
    expect_eq(parsed_cargo.getDep("reqwest").?.is_dev, true);

    // Workspace inheritance on disk
    const pid = std.os.linux.getpid();
    let ws_root = OwnedBytes.init(alloc);
    ws_root.appendFmt("/tmp/cpc_cp_phase3_ws_{d}", .{pid})?;
    cleanupTree(ws_root.asSlice());
    ensureDir(ws_root.asSlice());
    defer cleanupTree(ws_root.asSlice());

    const sub_crate = joinPaths(alloc, ws_root.asSlice(), "sub")?;
    ensureDir(sub_crate.asSlice());
    const ws_toml = joinPaths(alloc, ws_root.asSlice(), "Cargo.toml")?;
    writeFileSync(ws_toml.asSlice(), "[workspace]\n[workspace.package]\nversion = \"2.5.0\"\n[workspace.dependencies]\nbytes = \"1.7\"\n");
    const sub_toml = joinPaths(alloc, sub_crate.asSlice(), "Cargo.toml")?;
    writeFileSync(sub_toml.asSlice(), "[package]\nname = \"sub\"\nversion.workspace = true\n[dependencies]\nbytes.workspace = true\n");

    const ws_manifest = parseCargoTomlDeps(alloc, sub_crate.asSlice())?;
    expect_eq(std.mem.eql(u8, ws_manifest.version.asSlice(), "2.5.0"), true);
    expect_eq(ws_manifest.deps.len, 1);
    expect_eq(std.mem.eql(u8, ws_manifest.text(ws_manifest.deps.items[0].version), "1.7"), true);

    // 4c. Tier 1 & Tier 2 resolution
    const r1 = (resolveBuiltinOrOfficial(alloc, SourceLang.Ts, "memoirist")?).?;
    expect_eq(r1.kind == DepTierKind.Builtin, true);
    expect_eq(std.mem.eql(u8, r1.primary.asSlice(), "cap:web"), true);

    const r2 = (resolveBuiltinOrOfficial(alloc, SourceLang.Ts, "@sinclair/typebox")?).?;
    expect_eq(std.mem.eql(u8, r2.primary.asSlice(), "cap:web"), true);

    const r3 = (resolveBuiltinOrOfficial(alloc, SourceLang.Ts, "better-sqlite3")?).?;
    expect_eq(std.mem.eql(u8, r3.primary.asSlice(), "cap:sqlite"), true);

    const r4 = (resolveBuiltinOrOfficial(alloc, SourceLang.Rs, "serde_json")?).?;
    expect_eq(std.mem.eql(u8, r4.primary.asSlice(), "cap:json"), true);

    const r5 = (resolveBuiltinOrOfficial(alloc, SourceLang.Rs, "form_urlencoded")?).?;
    expect_eq(std.mem.eql(u8, r5.primary.asSlice(), "cap:url"), true);

    const r6 = (resolveBuiltinOrOfficial(alloc, SourceLang.Ts, "js-yaml")?).?;
    expect_eq(r6.kind == DepTierKind.OfficialPkg, true);
    expect_eq(std.mem.eql(u8, r6.primary.asSlice(), "@cap/yaml"), true);

    const r7 = (resolveBuiltinOrOfficial(alloc, SourceLang.Rs, "reqwest")?).?;
    expect_eq(r7.kind == DepTierKind.OfficialPkg, true);
    expect_eq(std.mem.eql(u8, r7.primary.asSlice(), "@cap/curl"), true);

    // 4d. Import rewriting
    let dmap = DepMap.init(alloc);
    dmap.put("memoirist", DepTierKind.Builtin, "cap:web", "", "builtin", 0)?;
    dmap.put("my-helper", DepTierKind.RecursiveConverted, "my-helper", "cap_modules/my-helper", "/tmp/my-helper", 3)?;

    const rw1 = rewriteImportSource(alloc, SourceLang.Ts, "./router.ts", &dmap)?;
    const rw2 = rewriteImportSource(alloc, SourceLang.Ts, "../utils/parse", &dmap)?;
    const rw3 = rewriteImportSource(alloc, SourceLang.Ts, "memoirist", &dmap)?;
    const rw4 = rewriteImportSource(alloc, SourceLang.Ts, "my-helper/sub", &dmap)?;
    const rw5 = rewriteImportSource(alloc, SourceLang.Rs, "crate::routing::get", &dmap)?;
    const rw6 = rewriteImportSource(alloc, SourceLang.Rs, "serde_json::Value", &dmap)?;
    expect_eq(std.mem.eql(u8, rw1.asSlice(), "./router.cp"), true);
    expect_eq(std.mem.eql(u8, rw2.asSlice(), "../utils/parse.cp"), true);
    expect_eq(std.mem.eql(u8, rw3.asSlice(), "cap:web"), true);
    expect_eq(std.mem.eql(u8, rw4.asSlice(), "cap_modules/my-helper/src/index.cp"), true);
    expect_eq(std.mem.eql(u8, rw5.asSlice(), "./routing/get.cp"), true);
    expect_eq(std.mem.eql(u8, rw6.asSlice(), "cap:json"), true);

    // 4e. cap.json & migrate.md synthesis
    let summary = ProjectMigrateSummary.init(alloc, "MyApp", "1.0.0", SourceLang.Ts, "/tmp/src", "/tmp/out")?;
    summary.addDep("memoirist", "^0.3", false, DepTierKind.Builtin, "cap:web", "", "router", 0)?;
    summary.addDep("js-yaml", "^4.1", false, DepTierKind.OfficialPkg, "@cap/yaml", "^0.1.0", "yaml", 0)?;
    summary.addDep("my-helper", "^1.0", false, DepTierKind.RecursiveConverted, "my-helper", "cap_modules/my-helper", "/tmp/h", 3)?;
    const notes: [1]([]const u8) = ["JS type recovery"];
    summary.addFileReport("src/index.ts", "src/index.cp", 40, 38, true, null, 0, &notes)?;

    const cap_json = generateCapJson(alloc, &summary)?;
    expect_eq(contains(cap_json.asSlice(), "\"name\": \"myapp\""), true);
    expect_eq(contains(cap_json.asSlice(), "\"@cap/yaml\": \"^0.1.0\""), true);
    expect_eq(contains(cap_json.asSlice(), "\"file:./cap_modules/my-helper\""), true);

    const mig_md = generateMigrateMd(alloc, &summary)?;
    expect_eq(contains(mig_md.asSlice(), "## 1. 迁移总览与统计"), true);
    expect_eq(contains(mig_md.asSlice(), "## 2. 依赖库 3 级迁移清单"), true);
    expect_eq(contains(mig_md.asSlice(), "## 6. 测试、调试、运行与正式发布操作手册"), true);

    // Local dep locator smoke check
    const found_loc = locateLocalDepSource(alloc, SourceLang.Rs, sub_crate.asSlice(), "sub", ".")?;
    expect_eq(found_loc != null, true);
}

// ============================================================================
// 5. Migrate JS-Infer Tests (`migrate/js_infer.cp` + `js_infer_expr.cp`)
// ============================================================================

fn runJsInferTests(alloc: std.mem.Allocator)! {
    expect_eq(isJsFilePath("foo.js"), true);
    expect_eq(isJsFilePath("foo.mjs"), true);
    expect_eq(isJsFilePath("foo.cjs"), true);
    expect_eq(isJsFilePath("foo.ts"), false);

    // 5a. Five-tier JS recovery + CJS normalization
    const js1 =
        "const path = require(\"path\");\n\n" ++
        "/**\n * @param {string} prefix\n * @param {number} count\n * @returns {string}\n */\n" ++
        "export function formatTag(prefix, count) {\n    return prefix + count;\n}\n\n" ++
        "export function doubleNum(x) {\n    return x * 2;\n}\n\n" ++
        "export function identity(v) {\n    return v;\n}\n\n" ++
        "export function dynamicPick(obj, key) {\n    return obj[key];\n}\n\n" ++
        "module.exports = { formatTag, doubleNum, identity, dynamicPick };\n";
    const empty_cs = ProjectCallSiteIndex.init(alloc);
    const res1 = preprocessJsToTypedTs(alloc, js1, null, &empty_cs)?;
    expect_eq(contains(res1.typed_ts.asSlice(), "import path from \"path\";"), true);
    expect_eq(contains(res1.typed_ts.asSlice(), "export function formatTag(prefix: string, count: number): string"), true);
    expect_eq(contains(res1.typed_ts.asSlice(), "export function doubleNum(x: number): number"), true);
    expect_eq(contains(res1.typed_ts.asSlice(), "export function identity<T>(v: T): T"), true);
    expect_eq(contains(res1.typed_ts.asSlice(), "export function dynamicPick(obj: JsVal, key: JsVal): JsVal"), true);
    expect_eq(contains(res1.typed_ts.asSlice(), "import { JsVal } from \"cap:js/value\";"), true);
    expect_eq(res1.used_jsval, true);
    expect_eq(res1.stats.l3_generic, 1);
    expect_eq(res1.stats.cjs_rewrites, 2);

    // 5b. Cross-file TS -> JS call-site propagation
    const ts_caller = "import { greet } from \"./greet.mjs\";\nconst user: string = \"Alice\";\ngreet(user, 3);\n";
    const mjs_callee = "export function greet(name, times) {\n    return name;\n}\n";
    let cs = ProjectCallSiteIndex.init(alloc);
    cs.collectFromSource(ts_caller)?;
    const res2 = preprocessJsToTypedTs(alloc, mjs_callee, null, &cs)?;
    expect_eq(contains(res2.typed_ts.asSlice(), "export function greet(name: string, times: number): string"), true);
    expect_eq(res2.used_jsval, false);

    // 5c. Arrow functions five-tier recovery
    const arrow_caller = "const tag: string = \"item\";\njoinPair(tag, 5);\n";
    let cs3 = ProjectCallSiteIndex.init(alloc);
    cs3.collectFromSource(arrow_caller)?;
    const arrow_mjs =
        "const withDefaults = (name = \"anon\", retries = 3) => name;\n" ++
        "export const shout = (s) => s.toUpperCase();\n" ++
        "const halve = x => x / 2;\n" ++
        "export const joinPair = (label, count) => {\n    return label;\n};\n" ++
        "const passExpr = (v) => v;\n" ++
        "const pickDyn = (obj, key) => obj[key];\n";
    const res3 = preprocessJsToTypedTs(alloc, arrow_mjs, null, &cs3)?;
    expect_eq(contains(res3.typed_ts.asSlice(), "const withDefaults = (name: string = \"anon\", retries: number = 3): string => name;"), true);
    expect_eq(contains(res3.typed_ts.asSlice(), "export const shout = (s: string): string => s.toUpperCase();"), true);
    expect_eq(contains(res3.typed_ts.asSlice(), "const halve = (x: number): number => x / 2;"), true);
    expect_eq(contains(res3.typed_ts.asSlice(), "export const joinPair = (label: string, count: number): string => {"), true);
    expect_eq(contains(res3.typed_ts.asSlice(), "const passExpr = <T>(v: T): T => v;"), true);
    expect_eq(contains(res3.typed_ts.asSlice(), "const pickDyn = (obj: JsVal, key: JsVal): JsVal => obj[key];"), true);

    // 5d. Anonymous export default function + CJS module.exports = function
    const cjs_pass = "module.exports = function(x) {\n    return x;\n}\n";
    const res4 = preprocessJsToTypedTs(alloc, cjs_pass, null, &empty_cs)?;
    expect_eq(contains(res4.typed_ts.asSlice(), "export default function<T>(x: T): T {"), true);

    // 5e. Class methods + Prototype -> ES6 class
    const proto_js =
        "function Counter(start = 1) {\n    this.count = start;\n}\n" ++
        "Counter.prototype.scale = function(factor) {\n    return factor * 2;\n};\n";
    const res5 = preprocessJsToTypedTs(alloc, proto_js, null, &empty_cs)?;
    expect_eq(res5.stats.proto_classes, 1);
    expect_eq(contains(res5.typed_ts.asSlice(), "class Counter {"), true);
    expect_eq(contains(res5.typed_ts.asSlice(), "constructor(start: number = 1) {"), true);
    expect_eq(contains(res5.typed_ts.asSlice(), "scale(factor: number): number {"), true);
}

fn main()! {
    test("1. lsp: Content-Length framing, didOpen/didChange, hover, definition, completion (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runLspTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. mcp: JSON-RPC 2.0 dispatch for cpc_* and cp_* tools (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runMcpTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. migrate/registry: specs, slugs, license gate, index dedup & metadata parsers (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runRegistryTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. migrate/deps & deps_resolve: package.json, Cargo.toml, tiers, rewrites & reports (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runDepsTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. migrate/js_infer: 5-tier type recovery, CJS, arrows, classes & prototypes (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runJsInferTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
