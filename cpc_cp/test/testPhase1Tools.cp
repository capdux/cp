// cpc_cp/test/testPhase1Tools.cp
// Comprehensive executable test suite for Phase 1 Batch 2 tools:
//   resolver.cp, brief.cp, symgraph.cp, symgraph_query.cp, incremental.cp, daemon.cp
// Verifies 0-byte memory leaks under std.heap.DebugAllocator(.{}){} for every module.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import { test, expect_eq } from "cap:test";
import {
    StringList,
    isCapHubSource,
    isExternalPackageSource,
    resolveCapHubTarget,
    findCapCoreFile,
    extractTopLevelZigPubNames,
    externalPackageCandidates,
    scanCapHubMembers,
    resolveSourcePath,
    resolveImportsWithCapHub
} from "../src/resolver.cp";
import {
    BriefOptions,
    resolveZigBin,
    stripStringsAndCommentsForGate,
    stripUnsafeBlocksForGate,
    scanGates,
    formatGates,
    isZigAstErrorLine,
    verifySingleBrief,
    runBrief
} from "../src/brief.cp";
import {
    SymbolIndex,
    extractCapModuleName,
    inferLibModuleFromPath
} from "../src/symgraph.cp";
import {
    wildcardMatchCi,
    buildSymbolIndex,
    queryMap,
    renderMapText,
    renderMapJson,
    findSymbols,
    findCallers,
    queryShow,
    renderShowText,
    renderShowJson,
    computeAffected,
    renderAffectedText,
    renderAffectedJson
} from "../src/symgraph_query.cp";
import {
    fnv1a64,
    computeFileFingerprint,
    IncrementalEngine
} from "../src/incremental.cp";
import {
    DaemonRequestKind,
    DaemonResponseKind,
    DaemonRequest,
    DaemonResponse,
    DaemonServerState,
    UdsListener,
    UdsClient,
    encodeRequestJson,
    decodeRequestJson,
    encodeResponseJson,
    decodeResponseJson,
    defaultSocketPath,
    serveSingleFd,
    clientCheck
} from "../src/daemon.cp";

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
// 1. resolver.cp Tests
// ============================================================================

fn runResolverTests(alloc: std.mem.Allocator)! {
    // Hub & external classification
    expect_eq(isCapHubSource("cap"), true);
    expect_eq(isCapHubSource("cap:core"), true);
    expect_eq(isCapHubSource("cap:fs"), false);

    expect_eq(isExternalPackageSource("@cap/picohttp"), true);
    expect_eq(isExternalPackageSource("semver"), true);
    expect_eq(isExternalPackageSource("std"), false);
    expect_eq(isExternalPackageSource("cap:col"), false);
    expect_eq(isExternalPackageSource("./local.cp"), false);
    expect_eq(isExternalPackageSource("../up/mod.cp"), false);
    expect_eq(isExternalPackageSource("foo.zig"), false);

    // Top-level Zig pub name extraction
    const zig_sample =
        "// pub fn commented_out() void {}\n" ++
        "pub const MAX_LEN: usize = 64;\n" ++
        "pub inline fn fastAdd(a: i32, b: i32) i32 {\n" ++
        "    pub fn nestedShouldSkip() void {}\n" ++
        "    return a + b;\n" ++
        "}\n" ++
        "pub extern \"c\" fn c_entry() void;\n";
    const pub_names = extractTopLevelZigPubNames(alloc, zig_sample)?;
    expect_eq(pub_names.count(), 3);
    expect_eq(pub_names.contains("MAX_LEN"), true);
    expect_eq(pub_names.contains("fastAdd"), true);
    expect_eq(pub_names.contains("c_entry"), true);
    expect_eq(pub_names.contains("nestedShouldSkip"), false);
    expect_eq(pub_names.contains("commented_out"), false);

    // cap:* hub targets & core file
    const fs_target = resolveCapHubTarget(alloc, "fs")?;
    expect_eq(fs_target != null, true);
    const priv_target = resolveCapHubTarget(alloc, "_internal")?;
    expect_eq(priv_target == null, true);

    const empty_inc: [0]([]const u8) = .{};
    const core_file = findCapCoreFile(alloc, &empty_inc)?;
    expect_eq(core_file != null, true);

    // Bidirectional _ <-> - package candidates
    const cands = externalPackageCandidates(alloc, "@cap/my_pkg/sub_mod")?;
    expect_eq(cands.contains("@cap/my_pkg/sub_mod"), true);
    expect_eq(cands.contains("@cap/my-pkg/sub_mod"), true);
    expect_eq(cands.contains("@cap/my_pkg/sub-mod"), true);

    // Cap hub member scan (ignores comments and string literals)
    let aliases = StringList.init(alloc);
    aliases.push("cap")?;
    const hub_src =
        "// cap.io.ignore()\n" ++
        "const s = \"cap.net.ignore\";\n" ++
        "const x = cap.fs.exists(\"a\");\n" ++
        "const y = cap.col.OwnedBytes;\n";
    const members = scanCapHubMembers(alloc, hub_src, &aliases)?;
    expect_eq(members.contains("fs"), true);
    expect_eq(members.contains("col"), true);
    expect_eq(members.contains("io"), false);
    expect_eq(members.contains("net"), false);

    // Builtin resolution against /data/dev/cp/lib
    const col_res = resolveSourcePath(alloc, "/data/dev/cp/cpc_cp/src/resolver.cp", "cap:col", &empty_inc)?;
    expect_eq(col_res != null, true);
    expect_eq(contains(col_res.?.asSlice(), "lib/col"), true);

    const fs_res = resolveSourcePath(alloc, "/data/dev/cp/cpc_cp/src/resolver.cp", "cap:fs", &empty_inc)?;
    expect_eq(fs_res != null, true);
    expect_eq(contains(fs_res.?.asSlice(), "fs.cp"), true);

    // Relative + cyclic import graph collector (A -> B -> A + cap:col)
    const pid = std.os.linux.getpid();
    let dir_buf = OwnedBytes.init(alloc);
    dir_buf.appendFmt("/tmp/cpc_cp_test_res_{d}", .{pid})?;
    const ws = dir_buf.asSlice();
    cleanupTree(ws);
    ensureDir(ws);
    defer cleanupTree(ws);

    let a_path = OwnedBytes.init(alloc);
    a_path.appendFmt("{s}/a.cp", .{ws})?;
    let b_path = OwnedBytes.init(alloc);
    b_path.appendFmt("{s}/b.cp", .{ws})?;
    let pkg_dir = OwnedBytes.init(alloc);
    pkg_dir.appendFmt("{s}/packages/@cap/demo_lib", .{ws})?;
    let pkgs_root = OwnedBytes.init(alloc);
    pkgs_root.appendFmt("{s}/packages", .{ws})?;
    let cap_scope = OwnedBytes.init(alloc);
    cap_scope.appendFmt("{s}/packages/@cap", .{ws})?;
    ensureDir(pkgs_root.asSlice());
    ensureDir(cap_scope.asSlice());
    ensureDir(pkg_dir.asSlice());
    let pkg_idx = OwnedBytes.init(alloc);
    pkg_idx.appendFmt("{s}/index.cp", .{pkg_dir.asSlice()})?;

    writeFileSync(pkg_idx.asSlice(), "pub fn demo(): i32 { return 7; }\n");
    writeFileSync(
        a_path.asSlice(),
        "import { helper } from \"./b.cp\";\n" ++
        "import { OwnedBytes } from \"cap:col\";\n" ++
        "pub fn mainA(): i32 {\n" ++
        "    * = OwnedBytes;\n" ++
        "    return helper();\n" ++
        "}\n",
    );
    writeFileSync(
        b_path.asSlice(),
        "import { mainA } from \"./a.cp\";\n" ++
        "pub fn helper(): i32 { return 42; }\n",
    );

    // Resolve external package inside workspace packages/@cap/demo_lib via hyphenated name
    const pkg_res = resolveSourcePath(alloc, a_path.asSlice(), "demo-lib", &empty_inc)?;
    expect_eq(pkg_res != null, true);
    expect_eq(contains(pkg_res.?.asSlice(), "demo_lib/index.cp"), true);

    // Cycle-safe graph collection
    const graph = resolveImportsWithCapHub(alloc, a_path.asSlice(), &empty_inc)?;
    expect_eq(graph.hasErrors(), false);
    expect_eq(graph.fileCount() >= 2, true);
    expect_eq(graph.edgeCount() >= 2, true);
    expect_eq(graph.cap_hub.used_packages.contains("cap:col"), true);
}

// ============================================================================
// 2. brief.cp Tests
// ============================================================================

fn runBriefTests(alloc: std.mem.Allocator)! {
    const zig_explicit = resolveZigBin(alloc, "/custom/zig")?;
    expect_eq(std.mem.eql(u8, zig_explicit.asSlice(), "/custom/zig"), true);

    const zig_auto = resolveZigBin(alloc, null)?;
    expect_eq(zig_auto.len > 0, true);

    // Comment/string & unsafe stripping
    const stripped = stripStringsAndCommentsForGate(alloc, "const s = \"var x = 1;\"; // var y = 2;\nlet z = 3;\n")?;
    expect_eq(contains(stripped.asSlice(), "var"), false);
    expect_eq(contains(stripped.asSlice(), "let z = 3;"), true);

    const safe_only = stripUnsafeBlocksForGate(alloc, "unsafe { alloc.free(p); }\nlet ok = 1;\n")?;
    expect_eq(contains(safe_only.asSlice(), "alloc.free"), false);
    expect_eq(contains(safe_only.asSlice(), "let ok = 1;"), true);

    // Zig ast-check error line detector
    expect_eq(isZigAstErrorLine("foo.zig:12:5: error: expected ';'"), true);
    expect_eq(isZigAstErrorLine("foo.zig:12:5: note: declared here"), false);
    expect_eq(isZigAstErrorLine("random line"), false);

    // Purity gate scans: clean vs violations vs unsafe bypass
    const clean_src = "pub fn ok(x: i32): i32 {\n    unsafe { alloc.free(x); }\n    return x + 1;\n}\n";
    const g_clean = scanGates(alloc, clean_src, "")?;
    expect_eq(g_clean.var_decl, 0);
    expect_eq(g_clean.zig_block, 0);
    expect_eq(g_clean.raw_alloc, 0);
    expect_eq(g_clean.zig_unmanaged, 0);

    let g_line = OwnedBytes.init(alloc);
    let viols: usize = 0;
    formatGates(g_clean, false, true, &g_line, &viols)?;
    expect_eq(viols, 0);
    expect_eq(contains(g_line.asSlice(), "  OK"), true);

    const dirty_src =
        "pub fn bad() {\n" ++
        "    var x: i32 = 1;\n" ++
        "    const y = t.@\"0\";\n" ++
        "    const p: *anyopaque = undefined;\n" ++
        "    const b = alloc.alloc(u8, 4);\n" ++
        "    const l = std.ArrayListUnmanaged(u8){};\n" ++
        "    zig { const k = 1; }\n" ++
        "}\n";
    const g_dirty = scanGates(alloc, dirty_src, "")?;
    expect_eq(g_dirty.var_decl >= 1, true);
    expect_eq(g_dirty.tuple_at_n >= 1, true);
    expect_eq(g_dirty.anyopaque >= 1, true);
    expect_eq(g_dirty.raw_alloc >= 1, true);
    expect_eq(g_dirty.zig_unmanaged >= 1, true);
    expect_eq(g_dirty.zig_block >= 1, true);

    g_line.clear();
    formatGates(g_dirty, true, true, &g_line, &viols)?;
    expect_eq(viols >= 6, true);
    expect_eq(contains(g_line.asSlice(), "VIOLATIONS=["), true);
    expect_eq(contains(g_line.asSlice(), "'raw_alloc'"), true);
    expect_eq(contains(g_line.asSlice(), "'backup'"), true);

    // Real temp files: PASS, FAIL(cpc), backup ratio, and live zig ast-check hook
    const pid = std.os.linux.getpid();
    let dir_buf = OwnedBytes.init(alloc);
    dir_buf.appendFmt("/tmp/cpc_cp_test_brief_{d}", .{pid})?;
    const ws = dir_buf.asSlice();
    cleanupTree(ws);
    ensureDir(ws);
    defer cleanupTree(ws);

    let good_cp = OwnedBytes.init(alloc);
    good_cp.appendFmt("{s}/good.cp", .{ws})?;
    let good_bak = OwnedBytes.init(alloc);
    good_bak.appendFmt("{s}/good_.zig", .{ws})?;
    let bad_cp = OwnedBytes.init(alloc);
    bad_cp.appendFmt("{s}/bad.cp", .{ws})?;

    writeFileSync(good_cp.asSlice(), "pub fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\n");
    writeFileSync(good_bak.asSlice(), "pub fn add(a: i32, b: i32) i32 {\n    return a + b;\n}\n");
    writeFileSync(bad_cp.asSlice(), "pub fn broken(a: i32 {\n    return a;\n}\n");

    const files_ok: [1]([]const u8) = [good_cp.asSlice()];
    const rep_ok = runBrief(alloc, BriefOptions{ require_backup: true, strict_raii: true }, &files_ok)?;
    expect_eq(rep_ok.passed, true);
    expect_eq(rep_ok.files_checked, 1);
    expect_eq(rep_ok.files_failed, 0);
    expect_eq(contains(rep_ok.output.asSlice(), ": PASS"), true);
    expect_eq(contains(rep_ok.output.asSlice(), "'backup': True"), true);
    expect_eq(contains(rep_ok.output.asSlice(), "'ratio_ok': True"), true);

    const files_bad: [1]([]const u8) = [bad_cp.asSlice()];
    const rep_bad = runBrief(alloc, BriefOptions{ strict_raii: true }, &files_bad)?;
    expect_eq(rep_bad.passed, false);
    expect_eq(rep_bad.files_failed, 1);
    expect_eq(contains(rep_bad.output.asSlice(), "FAIL(cpc)"), true);

    // Live zig ast-check hook (valid & invalid Zig)
    let out_zig = OwnedBytes.init(alloc);
    const ok_zig = verifySingleBrief(
        alloc,
        BriefOptions{ strict_raii: true },
        zig_auto.asSlice(),
        good_cp.asSlice(),
        0,
        "pub fn add(a: i32, b: i32) i32 { return a + b; }\n",
        &out_zig,
    )?;
    expect_eq(ok_zig, true);
    expect_eq(contains(out_zig.asSlice(), ": PASS"), true);

    out_zig.clear();
    const fail_zig = verifySingleBrief(
        alloc,
        BriefOptions{ strict_raii: true },
        zig_auto.asSlice(),
        good_cp.asSlice(),
        1,
        "pub fn add(a: i32 b: i32) i32 { return a + b }\n",
        &out_zig,
    )?;
    expect_eq(fail_zig, false);
    expect_eq(contains(out_zig.asSlice(), "FAIL(ast-check)"), true);
    expect_eq(contains(out_zig.asSlice(), "[ast-check]"), true);
}

// ============================================================================
// 3. symgraph.cp + symgraph_query.cp Tests
// ============================================================================

fn runSymgraphTests(alloc: std.mem.Allocator)! {
    expect_eq(wildcardMatchCi("*inc*", "Counter.inc"), true);
    expect_eq(wildcardMatchCi("ADD*", "addNumbers"), true);
    expect_eq(wildcardMatchCi("foo*bar", "foo_baz"), false);
    expect_eq(std.mem.eql(u8, extractCapModuleName("cap:http/server") ?? "", "http"), true);
    expect_eq(std.mem.eql(u8, inferLibModuleFromPath("/repo/lib/fs.cp") ?? "", "fs"), true);
    expect_eq(std.mem.eql(u8, inferLibModuleFromPath("/repo/lib/col/index.cp") ?? "", "col"), true);

    const pid = std.os.linux.getpid();
    let ws_buf = OwnedBytes.init(alloc);
    ws_buf.appendFmt("/tmp/cpc_cp_test_sym_{d}", .{pid})?;
    const ws = ws_buf.asSlice();
    cleanupTree(ws);
    ensureDir(ws);
    defer cleanupTree(ws);

    let d_src = OwnedBytes.init(alloc); d_src.appendFmt("{s}/src", .{ws})?; ensureDir(d_src.asSlice());
    let d_tests = OwnedBytes.init(alloc); d_tests.appendFmt("{s}/tests", .{ws})?; ensureDir(d_tests.asSlice());
    let d_lib = OwnedBytes.init(alloc); d_lib.appendFmt("{s}/lib", .{ws})?; ensureDir(d_lib.asSlice());
    let d_mycap = OwnedBytes.init(alloc); d_mycap.appendFmt("{s}/lib/mycap", .{ws})?; ensureDir(d_mycap.asSlice());

    let p_math = OwnedBytes.init(alloc); p_math.appendFmt("{s}/src/math.cp", .{ws})?;
    let p_user = OwnedBytes.init(alloc); p_user.appendFmt("{s}/src/user.cp", .{ws})?;
    let p_tmath = OwnedBytes.init(alloc); p_tmath.appendFmt("{s}/tests/test_math.cp", .{ws})?;
    let p_tunrel = OwnedBytes.init(alloc); p_tunrel.appendFmt("{s}/tests/test_unrelated.cp", .{ws})?;
    let p_mycap = OwnedBytes.init(alloc); p_mycap.appendFmt("{s}/lib/mycap/index.cp", .{ws})?;
    let p_tcap = OwnedBytes.init(alloc); p_tcap.appendFmt("{s}/tests/test_mycap.cp", .{ws})?;

    writeFileSync(
        p_math.asSlice(),
        "/// Adds two integers together.\n" ++
        "pub fn add(a: i32, b: i32): i32 {\n" ++
        "    return a + b;\n" ++
        "}\n\n" ++
        "/** Counter structure docs */\n" ++
        "pub struct Counter {\n" ++
        "    val: i32,\n" ++
        "    /// Increments the counter.\n" ++
        "    pub fn inc(*_, delta: i32): i32 {\n" ++
        "        _.val += delta;\n" ++
        "        return _.val;\n" ++
        "    }\n" ++
        "}\n\n" ++
        "pub enum Color { Red, Green }\n" ++
        "pub trait Measurable { fn size(): usize; }\n" ++
        "pub type Num = i64;\n" ++
        "pub const MAX_VAL: i32 = 100;\n",
    );
    writeFileSync(
        p_user.asSlice(),
        "import { add, Counter } from \"./math.cp\";\n\n" ++
        "pub fn compute(c: *Counter): i32 {\n" ++
        "    const s = add(10, 20);\n" ++
        "    return c.inc(s);\n" ++
        "}\n",
    );
    writeFileSync(
        p_tmath.asSlice(),
        "import { compute } from \"../src/user.cp\";\n" ++
        "pub fn runTest(): i32 { return 0; }\n",
    );
    writeFileSync(
        p_tunrel.asSlice(),
        "pub fn independent(): i32 { return 1; }\n",
    );
    writeFileSync(
        p_mycap.asSlice(),
        "pub fn capHelper(): i32 { return 99; }\n",
    );
    writeFileSync(
        p_tcap.asSlice(),
        "import { capHelper } from \"cap:mycap\";\n" ++
        "pub fn runCapTest(): i32 { return capHelper(); }\n",
    );

    const idx = buildSymbolIndex(alloc, ws)?;
    expect_eq(idx.fileCount(), 6);
    expect_eq(idx.symbolCount() >= 10, true);

    // cpc map (all + --sig filter + text & JSON)
    const map_all = queryMap(alloc, &idx, null)?;
    expect_eq(map_all.total_files, 6);
    expect_eq(map_all.total_symbols >= 10, true);

    const map_inc = queryMap(alloc, &idx, "*inc*")?;
    expect_eq(map_inc.total_symbols, 1);

    let map_txt = OwnedBytes.init(alloc);
    renderMapText(&idx, &map_all, true, &map_txt)?;
    expect_eq(contains(map_txt.asSlice(), "pub fn add(a: i32, b: i32): i32"), true);
    expect_eq(contains(map_txt.asSlice(), "Adds two integers together."), true);
    expect_eq(contains(map_txt.asSlice(), "Counter.inc"), true);

    let map_json = OwnedBytes.init(alloc);
    renderMapJson(&idx, &map_inc, true, &map_json)?;
    expect_eq(contains(map_json.asSlice(), "\"Counter.inc\""), true);

    // cpc show + --callers + --docs + --expanded
    const show_add = queryShow(alloc, &idx, "add", true, true)?;
    expect_eq(show_add.matchCount(), 1);
    expect_eq(show_add.matches.items[0].caller_len >= 1, true);
    expect_eq(show_add.matches.items[0].has_body, true);

    let show_txt = OwnedBytes.init(alloc);
    renderShowText(&idx, &show_add, true, true, &show_txt)?;
    expect_eq(contains(show_txt.asSlice(), "Callers ("), true);
    expect_eq(contains(show_txt.asSlice(), "in compute"), true);
    expect_eq(contains(show_txt.asSlice(), "return a + b;"), true);

    let show_json = OwnedBytes.init(alloc);
    renderShowJson(&idx, &show_add, true, &show_json)?;
    expect_eq(contains(show_json.asSlice(), "\"callers\":["), true);

    // Short name + file::sym + case-insensitive lookup
    const by_short = findSymbols(alloc, &idx, "inc")?;
    expect_eq(by_short.len, 1);
    const by_file_qual = findSymbols(alloc, &idx, "math.cp::Counter.inc")?;
    expect_eq(by_file_qual.len, 1);
    const callers_inc = findCallers(alloc, &idx, by_short.items[0])?;
    expect_eq(callers_inc.len >= 1, true);

    // cpc affected: transitive reverse closure (src/math.cp -> src/user.cp -> tests/test_math.cp)
    const ch1: [1]([]const u8) = ["src/math.cp"];
    const empty_tests: [0]([]const u8) = .{};
    const aff1 = computeAffected(alloc, ws, &ch1, &empty_tests)?;
    expect_eq(aff1.total_tests, 3);
    expect_eq(aff1.affected_tests.contains("tests/test_math.cp"), true);
    expect_eq(aff1.skipped_tests.contains("tests/test_unrelated.cp"), true);

    let aff_txt = OwnedBytes.init(alloc);
    renderAffectedText(&aff1, &aff_txt)?;
    expect_eq(contains(aff_txt.asSlice(), "tests/test_math.cp"), true);

    let aff_json = OwnedBytes.init(alloc);
    renderAffectedJson(&aff1, &aff_json)?;
    expect_eq(contains(aff_json.asSlice(), "\"affected_tests\":["), true);

    // cpc affected: lib/mycap/index.cp -> cap:mycap importer tests/test_mycap.cp
    const ch2: [1]([]const u8) = ["lib/mycap/index.cp"];
    const aff2 = computeAffected(alloc, ws, &ch2, &empty_tests)?;
    expect_eq(aff2.affected_tests.contains("tests/test_mycap.cp"), true);
    expect_eq(aff2.skipped_tests.contains("tests/test_unrelated.cp"), true);
}

// ============================================================================
// 4. incremental.cp Tests
// ============================================================================

fn runIncrementalTests(alloc: std.mem.Allocator)! {
    expect_eq(fnv1a64("abc") != fnv1a64("abd"), true);

    // Fingerprinting: body-only edit keeps interface_hash, signature edit invalidates it
    const src_v1 =
        "// comment v1\n" ++
        "import { foo } from \"./bar\";\n" ++
        "pub fn add(x: i32, y: i32): i32 {\n" ++
        "    return x + y;\n" ++
        "}\n" ++
        "pub struct Counter {\n" ++
        "    value: i32,\n" ++
        "    pub fn inc(*_): i32 { _.value += 1; return _.value; }\n" ++
        "}\n";
    const src_v2 =
        "/* comment v2 */\n" ++
        "import { foo } from \"./bar\";\n" ++
        "pub fn add(x: i32, y: i32): i32 {\n" ++
        "    let tmp: i32 = x + y;\n" ++
        "    return tmp;\n" ++
        "}\n" ++
        "pub struct Counter {\n" ++
        "    value: i32,\n" ++
        "    pub fn inc(*_): i32 { _.value = _.value + 2; return _.value; }\n" ++
        "}\n";
    const src_v3 =
        "import { foo } from \"./bar\";\n" ++
        "pub fn add(x: i64, y: i64): i64 {\n" ++
        "    return x + y;\n" ++
        "}\n";

    const fp1 = computeFileFingerprint(alloc, src_v1)?;
    const fp2 = computeFileFingerprint(alloc, src_v2)?;
    const fp3 = computeFileFingerprint(alloc, src_v3)?;

    expect_eq(fp1.content_hash != fp2.content_hash, true);
    expect_eq(fp1.interface_hash == fp2.interface_hash, true);
    expect_eq(fp1.item_hashes.get("add") != fp2.item_hashes.get("add"), true);
    expect_eq(fp1.interface_hash != fp3.interface_hash, true);

    // Red-Green IncrementalEngine with live files
    const pid = std.os.linux.getpid();
    let ws_buf = OwnedBytes.init(alloc);
    ws_buf.appendFmt("/tmp/cpc_cp_test_inc_{d}", .{pid})?;
    const ws = ws_buf.asSlice();
    cleanupTree(ws);
    ensureDir(ws);
    defer cleanupTree(ws);

    let a_path = OwnedBytes.init(alloc); a_path.appendFmt("{s}/a.cp", .{ws})?;
    let b_path = OwnedBytes.init(alloc); b_path.appendFmt("{s}/b.cp", .{ws})?;
    let cache_path = OwnedBytes.init(alloc); cache_path.appendFmt("{s}/inc_cache.json", .{ws})?;

    writeFileSync(a_path.asSlice(), "pub fn add(x: i32, y: i32): i32 {\n    return x + y;\n}\n");
    writeFileSync(b_path.asSlice(), "import { add } from \"./a.cp\";\n\npub fn run(): i32 {\n    return add(1, 2);\n}\n");

    let eng = IncrementalEngine.init(alloc);

    // 1. Initial check -> miss
    const r1 = eng.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r1.cache_hit, false);
    expect_eq(r1.error_count, 0);

    // 2. Immediate re-check -> GREEN hit
    const r2 = eng.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r2.cache_hit, true);
    expect_eq(r2.error_count, 0);

    // 3. Body-only edit in a.cp (different byte size so stat triggers content check)
    writeFileSync(a_path.asSlice(), "pub fn add(x: i32, y: i32): i32 {\n    let sum: i32 = x + y;\n    return sum;\n}\n");
    const r3 = eng.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r3.cache_hit, true);
    expect_eq(r3.early_cutoff, true);
    expect_eq(r3.error_count, 0);

    // 4. Signature edit in a.cp -> RED invalidation
    writeFileSync(a_path.asSlice(), "pub fn add(x: i64, y: i64): i64 {\n    return x + y;\n}\n");
    const r4 = eng.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r4.cache_hit, false);
    expect_eq(r4.error_count, 0);

    // 5. Save & reload cache persistence -> GREEN hit on reloaded engine
    eng.save(cache_path.asSlice())?;
    let reloaded = IncrementalEngine.load(alloc, cache_path.asSlice())?;
    const r5 = reloaded.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r5.cache_hit, true);
    expect_eq(r5.error_count, 0);

    // 6. Explicit invalidate forces re-check
    reloaded.invalidate(b_path.asSlice())?;
    expect_eq(reloaded.stats().invalidations, 1);
    const r6 = reloaded.checkFileIncremental(b_path.asSlice(), false, false)?;
    expect_eq(r6.cache_hit, false);
}

// ============================================================================
// 5. daemon.cp Tests (Protocol Framing + Live AF_UNIX Socket + Local Fallback)
// ============================================================================

fn exchangeViaLoopback(
    alloc: std.mem.Allocator,
    listener: &UdsListener,
    state: *DaemonServerState,
    sock_path: []const u8,
    req: &DaemonRequest,
    out_stop: *bool,
): DaemonResponse! {
    let client = UdsClient.connect(sock_path)?;
    let req_wire = OwnedBytes.init(alloc);
    encodeRequestJson(req, &req_wire)?;

    // Send request from client fd
    const w_rc = unsafe { std.os.linux.write(client.fd, req_wire.asSlice().ptr, req_wire.len) };
    const w_signed: isize = @bitCast(w_rc);
    expect_eq(w_signed == (req_wire.len as isize), true);

    // Accept & serve synchronously on listener (kernel socket buffer decouples client & server!)
    const srv_fd = listener.acceptNonBlocking() ?? return error.AcceptFailed;
    out_stop.* = serveSingleFd(state, srv_fd)?;

    // Read response on client fd
    let resp_wire = OwnedBytes.init(alloc);
    let buf: [4096]u8 = [0; 4096];
    const r_rc = unsafe { std.os.linux.read(client.fd, @ptrCast(&buf[0]), buf.len) };
    const r_signed: isize = @bitCast(r_rc);
    expect_eq(r_signed > 0, true);
    resp_wire.appendSlice(buf[0 .. r_signed as usize])?;
    return decodeResponseJson(alloc, resp_wire.asSlice());
}

fn runDaemonTests(alloc: std.mem.Allocator)! {
    const def_sock = defaultSocketPath(alloc)?;
    expect_eq(contains(def_sock.asSlice(), "/tmp/cpc-daemon-"), true);

    // 1. JSON framing round-trips
    let wire = OwnedBytes.init(alloc);
    const req_chk = DaemonRequest.makeCheck(alloc, "/tmp/demo.cp", true, true, false, true)?;
    encodeRequestJson(&req_chk, &wire)?;
    const dec_req = decodeRequestJson(alloc, wire.asSlice())?;
    expect_eq(dec_req.kind == DaemonRequestKind.Check, true);
    expect_eq(std.mem.eql(u8, dec_req.path.asSlice(), "/tmp/demo.cp"), true);
    expect_eq(dec_req.strict, true);
    expect_eq(dec_req.strict_raii, true);
    expect_eq(dec_req.json, true);

    let st_resp = DaemonResponse.init(alloc, DaemonResponseKind.Status);
    st_resp.pid = 1234;
    st_resp.revision = 5;
    st_resp.cached_files = 3;
    st_resp.total_requests = 9;
    st_resp.cache_hits = 4;
    encodeResponseJson(&st_resp, &wire)?;
    const dec_st = decodeResponseJson(alloc, wire.asSlice())?;
    expect_eq(dec_st.kind == DaemonResponseKind.Status, true);
    expect_eq(dec_st.pid, 1234);
    expect_eq(dec_st.revision, 5);
    expect_eq(dec_st.cached_files, 3);
    expect_eq(dec_st.cache_hits, 4);

    // 2. Live Unix domain socket end-to-end exchange (ping, check miss, check hit, status, invalidate, stop)
    const pid = std.os.linux.getpid();
    let sock_buf = OwnedBytes.init(alloc);
    sock_buf.appendFmt("/tmp/cpc_cp_d_test_{d}.sock", .{pid})?;
    let cp_buf = OwnedBytes.init(alloc);
    cp_buf.appendFmt("/tmp/cpc_cp_d_file_{d}.cp", .{pid})?;
    defer {
        if (exists(cp_buf.asSlice())) remove(cp_buf.asSlice());
    }
    writeFileSync(cp_buf.asSlice(), "pub fn answer(): i32 {\n    return 42;\n}\n");

    const listener = UdsListener.bind(alloc, sock_buf.asSlice())?;
    let state = DaemonServerState.init(alloc);
    let stopped = false;

    // ping -> pong
    const r_ping = DaemonRequest.makePing(alloc);
    const resp_ping = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_ping, &stopped)?;
    expect_eq(resp_ping.kind == DaemonResponseKind.Pong, true);
    expect_eq(std.mem.eql(u8, resp_ping.messageText(), "pong"), true);
    expect_eq(stopped, false);

    // check #1 -> miss
    const r_c1 = DaemonRequest.makeCheck(alloc, cp_buf.asSlice(), false, true, false, false)?;
    const resp_c1 = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_c1, &stopped)?;
    expect_eq(resp_c1.kind == DaemonResponseKind.CheckResult, true);
    expect_eq(resp_c1.cache_hit, false);
    expect_eq(resp_c1.error_count, 0);

    // check #2 -> hit
    const resp_c2 = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_c1, &stopped)?;
    expect_eq(resp_c2.kind == DaemonResponseKind.CheckResult, true);
    expect_eq(resp_c2.cache_hit, true);
    expect_eq(resp_c2.error_count, 0);

    // status -> cached_files >= 1, cache_hits >= 1
    const r_st = DaemonRequest.makeStatus(alloc);
    const resp_st = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_st, &stopped)?;
    expect_eq(resp_st.kind == DaemonResponseKind.Status, true);
    expect_eq(resp_st.cached_files >= 1, true);
    expect_eq(resp_st.cache_hits >= 1, true);

    // invalidate -> ok
    const r_inv = DaemonRequest.makeInvalidate(alloc, cp_buf.asSlice())?;
    const resp_inv = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_inv, &stopped)?;
    expect_eq(resp_inv.kind == DaemonResponseKind.Ok, true);

    // stop -> ok & should_stop == true
    const r_stop = DaemonRequest.makeStop(alloc);
    const resp_stop = exchangeViaLoopback(alloc, &listener, &state, sock_buf.asSlice(), &r_stop, &stopped)?;
    expect_eq(resp_stop.kind == DaemonResponseKind.Ok, true);
    expect_eq(stopped, true);

    // 3. clientCheck seamless local fallback when daemon socket is absent
    let missing_sock = OwnedBytes.init(alloc);
    missing_sock.appendFmt("/tmp/cpc_cp_missing_{d}.sock", .{pid})?;
    const fb = clientCheck(alloc, missing_sock.asSlice(), &r_c1)?;
    expect_eq(fb.error_count, 0);
}

fn main()! {
    test("1. resolver: cap:*, packages/@cap, Zig pub names & cycle-safe graph (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runResolverTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. brief: resolveZigBin, purity gates, ratio & live zig ast-check (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runBriefTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. symgraph & symgraph_query: map, show --callers, affected BFS (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runSymgraphTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. incremental: fingerprints, Red-Green early cutoff & cache persist (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runIncrementalTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. daemon: JSON framing, live AF_UNIX check/status/stop & fallback (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runDaemonTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
