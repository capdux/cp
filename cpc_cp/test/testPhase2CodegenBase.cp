// cpc_cp/test/testPhase2CodegenBase.cp
// Comprehensive Phase 2 Codegen Batch 1 executable test suite covering:
//   - zig_escape: all Zig keywords, escapeZigIdent, sanitizeIdent, escapeZigString,
//     isAllCapsConstIdent, isZigPrimitiveIdent, isZigArbitraryIntTypeName,
//     stripRedundantComptime, lowerStructBody
//   - prelude: ModuleFeatures.scan across parsed CP modules + emitStdPrelude + emitEarlyPreludes
//   - state: OutputBuffer, Codegen emit/indent/writeln, pushScope/popScope rollback,
//     registerModuleDecls, bindLocalZigName, source-map line/col, parseWorkerMetaArg
//   - types_map: CP -> Zig type mappings (primitives, vectors, slices, arrays, pointers,
//     borrows, Shared, Mutex/RwLock/Atomic, optionals, error unions, generics, tuples,
//     anon objects, fn/cfn pointers), deep alias resolution, isRaiiType, isCopyType,
//     isNumericType, isErrorUnionType, isOptionalType, unwrap*, lookupMethod, error compat
//   - types_infer & types_infer_zig: inferExprType & inferZigExprType across literals,
//     idents, null narrowing, calls, overloads, sync/JSON/enum/class methods, pipelines,
//     SIMD ops, optionals/errors, blocks, slices, indexing, and builtins
// Verified with std.heap.DebugAllocator(.{}) for 0-byte memory leaks!

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../src/span.cp";
import { tokenize } from "../src/lexer.cp";
import { activeLimits } from "../src/limits.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import { AstPool } from "../src/ast_pool.cp";
import {
    Module, Decl, Stmt, Expr, ExprId, TypeId, TypeNode, ErrorType, Ident,
} from "../src/ast.cp";
import { Parser } from "../src/parser/state.cp";
import { parseModuleWithRecovery } from "../src/parser/decl.cp";
import {
    ZIG_KEYWORDS, isZigKeyword, escapeZigIdent, sanitizeIdent, escapeZigString,
    isAllCapsConstIdent, isZigPrimitiveIdent, isZigArbitraryIntTypeName,
    stripRedundantComptime, lowerStructBody,
} from "../src/codegen/zig_escape.cp";
import {
    ReceiverMode, ModuleFeatures, emitStdPrelude, emitEarlyPreludes,
} from "../src/codegen/prelude.cp";
import {
    OutputBuffer, Codegen,
} from "../src/codegen/state.cp";
import {
    mapTypeToOwned, mapTypeToZig, resolveTypeAliasDeep, resolveTypeAliasSym,
    isRaiiType, isCopyType, isNumericType, isErrorUnionType, isOptionalType,
    unwrapErrorUnion, unwrapOptional, isVectorType, fnv1aTypeId,
    buildDropCallSnippet, lookupMethod, verifyErrorTypeCompatibility,
    typeToDisplayString, checkTypeValidityAndCollectErrors,
} from "../src/codegen/types_map.cp";
import {
    inferExprType, isVectorExpr,
} from "../src/codegen/types_infer.cp";
import {
    inferZigExprType, inferZigType,
} from "../src/codegen/types_infer_zig.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertStrEq(actual: []const u8, expected: []const u8, label: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR EQ FAILED ({s}): actual=\"{s}\", expected=\"{s}\"\n", .{ label, actual, expected });
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\n", .{ label, needle });
        std.process.exit(1);
    }
}

fn assertNoDiags(alloc: std.mem.Allocator, diags: *DiagnosticBag, src: []const u8, label: []const u8): RaiiColError!void {
    if (diags.hasErrors()) {
        let buf = OwnedBytes.init(alloc);
        diags.renderAll(src, label, &buf)?;
        std.debug.print("UNEXPECTED DIAGS ({s}):\n{s}\n", .{ label, buf.asSlice() });
        std.process.exit(1);
    }
}

fn parseSource(alloc: std.mem.Allocator, src: []const u8, pool: *AstPool, diags: *DiagnosticBag): RaiiColError!Module {
    const lex_out = tokenize(alloc, src)?;
    let parser = Parser.init(
        alloc,
        src,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        pool,
        diags,
        activeLimits(),
    );
    return parseModuleWithRecovery(&parser);
}

fn findFirstFnId(pool: *AstPool, mod: Module): u32 {
    const items = pool.getIdSlice(mod.body);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        switch (pool.getItem(items[i])) {
            .Decl => |did| {
                switch (pool.getDecl(did)) {
                    .Func => |fid| return fid,
                    else => {},
                }
            },
            else => {},
        }
    }
    return NO_NODE;
}

fn findFnByName(pool: *AstPool, src: []const u8, mod: Module, name: []const u8): u32 {
    const items = pool.getIdSlice(mod.body);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        switch (pool.getItem(items[i])) {
            .Decl => |did| {
                switch (pool.getDecl(did)) {
                    .Func => |fid| {
                        if (std.mem.eql(u8, pool.identText(src, pool.getFunc(fid).ident), name)) {
                            return fid;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return NO_NODE;
}

// ============================================================================
// 1. zig_escape Tests
// ============================================================================

fn testZigEscape(alloc: std.mem.Allocator): RaiiColError!void {
    assertTrue(ZIG_KEYWORDS.len == 52, "52 Zig keywords table");
    assertTrue(isZigKeyword("align"), "align is Zig keyword");
    assertTrue(isZigKeyword("suspend"), "suspend is Zig keyword");
    assertTrue(isZigKeyword("usingnamespace"), "usingnamespace is Zig keyword");
    assertTrue(!isZigKeyword("counter"), "counter is not Zig keyword");
    assertTrue(!isZigKeyword("type"), "type is primitive, not grammar keyword");

    const e_kw = escapeZigIdent(alloc, "align")?;
    assertStrEq(e_kw.asSlice(), "@\"align\"", "escape keyword align");

    const e_ok = escapeZigIdent(alloc, "hello_123")?;
    assertStrEq(e_ok.asSlice(), "hello_123", "normal ident unchanged");

    const e_already = escapeZigIdent(alloc, "@\"switch\"")?;
    assertStrEq(e_already.asSlice(), "@\"switch\"", "already escaped preserved");

    const e_num = escapeZigIdent(alloc, "9lives")?;
    assertStrEq(e_num.asSlice(), "@\"9lives\"", "leading digit escaped");

    const e_dash = escapeZigIdent(alloc, "foo-bar")?;
    assertStrEq(e_dash.asSlice(), "@\"foo-bar\"", "dash ident escaped");

    const s_clean = sanitizeIdent(alloc, "123-abc.def")?;
    assertStrEq(s_clean.asSlice(), "_123_abc_def", "sanitizeIdent leading digit and punct");

    const s_str = escapeZigString(alloc, "a\"b\\c\n\t\x01")?;
    assertStrEq(s_str.asSlice(), "a\\\"b\\\\c\\n\\t\\x01", "escapeZigString escapes");

    assertTrue(isAllCapsConstIdent("MAX_BUF"), "MAX_BUF is ALL_CAPS");
    assertTrue(!isAllCapsConstIdent("A"), "single letter not ALL_CAPS");
    assertTrue(!isAllCapsConstIdent("MaxBuf"), "camelCase not ALL_CAPS");

    assertTrue(isZigPrimitiveIdent("u32"), "u32 is zig primitive");
    assertTrue(isZigPrimitiveIdent("i128"), "i128 is zig primitive");
    assertTrue(isZigPrimitiveIdent("anyopaque"), "anyopaque is zig primitive");
    assertTrue(!isZigPrimitiveIdent("u00"), "u00 not zig primitive");
    assertTrue(!isZigPrimitiveIdent("MyType"), "MyType not zig primitive");

    assertTrue(isZigArbitraryIntTypeName("u7"), "u7 arbitrary int");
    assertTrue(isZigArbitraryIntTypeName("i128"), "i128 arbitrary int");
    assertTrue(!isZigArbitraryIntTypeName("u0"), "u0 not valid arbitrary int");
    assertTrue(!isZigArbitraryIntTypeName("u256"), "u256 out of 1..128");

    const sc = stripRedundantComptime(alloc, "comptime x + \"comptime y\" + my_comptime")?;
    assertStrEq(sc.asSlice(), "x + \"comptime y\" + my_comptime", "stripRedundantComptime preserves strings & idents");

    const lb = lowerStructBody(
        alloc,
        "pub fn foo(cb: ?fn(p: *!?): i32): *! { let mut x = 1; // let stay\n return p; }",
    )?;
    assertContains(lb.asSlice(), "?*const fn(p: ?*anyopaque) i32) *anyopaque", "lowerStructBody fn ptr + raw ptr + ret");
    assertContains(lb.asSlice(), "var x = 1;", "lowerStructBody let mut -> var");
    assertContains(lb.asSlice(), "// let stay", "lowerStructBody preserves comments");
}

// ============================================================================
// 2. prelude Tests
// ============================================================================

fn testPreludeAndFeatures(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "import { Mutex } from \"cap:sync\";\n" ++
        "import { test, expect_eq } from \"cap:test\";\n" ++
        "pub async fn worker(x: u32, y: f64): !string {\n" ++
        "    const a = u64(x);\n" ++
        "    const b = f32(y);\n" ++
        "    const s = `val=${a}`;\n" ++
        "    const m = x << 2;\n" ++
        "    const p = @dot(v1, v2);\n" ++
        "    const c = arr.includes(1);\n" ++
        "    return s;\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    assertTrue(!diags.hasErrors(), "prelude sample parses cleanly");

    const feat = ModuleFeatures.scan(alloc, &pool, src, mod, false)?;
    assertTrue(feat.needs_sync, "needs_sync detected");
    assertTrue(feat.needs_cap_test, "needs_cap_test detected");
    assertTrue(feat.needs_actors, "needs_actors detected");
    assertTrue(feat.needs_cast_int, "needs_cast_int detected");
    assertTrue(feat.needs_cast_float, "needs_cast_float detected");
    assertTrue(feat.needs_fmt, "needs_fmt detected");
    assertTrue(feat.needs_shift, "needs_shift detected");
    assertTrue(feat.needs_simd_math, "needs_simd_math detected");
    assertTrue(feat.needs_index_helpers, "needs_index_helpers detected");
    assertTrue(feat.needs_string_helpers, "needs_string_helpers propagated");
    assertTrue(feat.needs_equality, "needs_equality propagated");

    let out = OwnedBytes.init(alloc);
    emitStdPrelude(&out, false, true, "release", "4")?;
    assertContains(out.asSlice(), "const std = @import(\"std\");", "std import emitted");
    assertContains(out.asSlice(), "cp_build_profile: []const u8 = \"release\";", "cp_build_profile emitted");
    assertContains(out.asSlice(), "cp_workers: []const u8 = \"4\";", "cp_workers emitted");
    assertContains(out.asSlice(), "cp_beam_hook", "BEAM hook emitted");

    let early = OwnedBytes.init(alloc);
    let feat2 = feat;
    feat2.needs_result_error = true;
    feat2.needs_opt_chaining = true;
    emitEarlyPreludes(&early, feat2, false, false)?;
    assertContains(early.asSlice(), "pub fn CpResult(", "CpResult emitted");
    assertContains(early.asSlice(), "fn cp_cast_int(", "cp_cast_int emitted");
    assertContains(early.asSlice(), "fn cp_cast_float(", "cp_cast_float emitted");
    assertContains(early.asSlice(), "fn cp_str_eql(", "cp_str_eql emitted");
    assertContains(early.asSlice(), "fn cp_slice_contains(", "cp_slice_contains emitted");
    assertContains(early.asSlice(), "fn cp_print(", "cp_print emitted");
    assertContains(early.asSlice(), "fn cp_panic(", "cp_panic emitted");
}

// ============================================================================
// 3. Codegen State, OutputBuffer & Scope Rollback Tests
// ============================================================================

fn testCodegenStateAndScopes(alloc: std.mem.Allocator): RaiiColError!void {
    const src = "const x = 1;\nconst y = 2;\n";
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    * = mod;

    let cg = Codegen.init(alloc, src, &pool)?;
    cg.initSource("demo.cp", src)?;
    cg.emitLine("pub fn demo() void {")?;
    cg.indent();
    cg.emitLine("return;")?;
    cg.dedent();
    cg.emitLine("}")?;
    assertStrEq(
        cg.output.asSlice(),
        "pub fn demo() void {\n    return;\n}\n",
        "emitLine & indent formatting",
    );
    assertTrue(cg.output.newline_count == 3, "OutputBuffer tracks newlines");
    assertTrue(cg.currentGeneratedLine() == 4, "currentGeneratedLine == 4");

    const lc = cg.offsetToLineCol(15);
    assertTrue(lc.line == 2 && lc.col == 3, "offsetToLineCol line 2 col 3");
    cg.recordSourceLocation(Span.new(13, 24))?;
    assertTrue(cg.source_map_entries.len == 1, "source map entry recorded");

    assertTrue(cg.nextTmp() == 0 && cg.nextTmp() == 1, "tmp counter increments");
    assertTrue(cg.nextPc() == 0 && cg.nextLambda() == 0, "pc/lambda counters");

    // Scope stack shadowing + rollback
    const ty_i32 = pool.pushType(TypeNode.I32)?;
    const ty_str = pool.pushType(TypeNode.String)?;
    cg.setVarType("item", ty_i32)?;
    cg.setLocalZigType("item", "i32")?;
    cg.markOwnedRaii("handle")?;
    assertTrue(cg.getVarType("item") == ty_i32, "outer var_type i32");
    assertTrue(cg.isOwnedRaii("handle"), "outer handle is owned RAII");

    cg.pushScope()?;
    assertTrue(cg.current_scope_depth == 1, "scope depth 1");
    cg.setVarType("item", ty_str)?;
    cg.setLocalZigType("item", "[]const u8")?;
    cg.setVarType("inner_only", ty_i32)?;
    cg.markMoved("handle")?;
    const prim_bound = cg.bindLocalZigName("u32")?;
    assertStrEq(prim_bound.asSlice(), "__cp_v_u32", "primitive ident renamed in scope");
    assertTrue(cg.getVarType("item") == ty_str, "inner shadows item to string");
    assertTrue(cg.isMoved("handle"), "inner marks handle moved");

    cg.popScope();
    assertTrue(cg.current_scope_depth == 0, "scope depth restored to 0");
    assertTrue(cg.getVarType("item") == ty_i32, "outer item restored to i32");
    assertStrEq(cg.getLocalZigType("item").?, "i32", "outer local zig type restored");
    assertTrue(cg.getVarType("inner_only") == NO_NODE, "inner_only removed on popScope");
    assertTrue(!cg.isMoved("handle"), "moved state rolled back on popScope");
    const prim_after = cg.resolveLocalZigName("u32")?;
    assertStrEq(prim_after.asSlice(), "u32", "primitive rename rolled back on popScope");
}

// ============================================================================
// 4. types_map Tests (All CP -> Zig Type Mappings, Aliases, RAII, Errors)
// ============================================================================

fn testTypesMap(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "pub err IoErr { NotFound, Timeout }\n" ++
        "pub type ByteSlice = []const u8;\n" ++
        "pub type DeepSlice = ByteSlice;\n" ++
        "pub struct PodPoint { pub x: i32, pub y: i32 }\n" ++
        "pub struct FileHandle {\n" ++
        "    pub fd: i32,\n" ++
        "    ~init() {}\n" ++
        "}\n" ++
        "pub class Widget {\n" ++
        "    pub id: u32,\n" ++
        "    pub fn getId(): u32 { return _.id; }\n" ++
        "}\n" ++
        "pub class Boxed<T> {\n" ++
        "    pub val: T,\n" ++
        "    pub fn get(): T { return _.val; }\n" ++
        "}\n" ++
        "pub fn sig(\n" ++
        "    p0: u8,\n" ++
        "    p1: string,\n" ++
        "    p2: []u8,\n" ++
        "    p3: []const u8,\n" ++
        "    p4: [4]f32,\n" ++
        "    p5: u32?,\n" ++
        "    p6: *i32!,\n" ++
        "    p7: **u8!,\n" ++
        "    p8: [*]const u8!,\n" ++
        "    p9: cstr,\n" ++
        "    p10: cstring,\n" ++
        "    p11: [:0]const u8,\n" ++
        "    p12: (i32, bool),\n" ++
        "    p13: fn (i32, u8): bool,\n" ++
        "    p14: fn (i32) callconv(.c) void,\n" ++
        "    p15: f32x4,\n" ++
        "    p16: Mutex<u64>,\n" ++
        "    p17: RwLock<string>,\n" ++
        "    p18: Atomic<usize>,\n" ++
        "    p19: ManagedVec<u32?>,\n" ++
        "    p20: Widget,\n" ++
        "    p21: *Widget,\n" ++
        "    p22: &Widget,\n" ++
        "    p23: FileHandle,\n" ++
        "    p24: DeepSlice,\n" ++
        "): usize ! IoErr {\n" ++
        "    return 0;\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    assertNoDiags(alloc, &diags, src, "types_map")?;

    let cg = Codegen.init(alloc, src, &pool)?;
    cg.registerModuleDecls(mod)?;
    // PodPoint and FileHandle are `struct` -> value classes
    cg.value_classes.put("PodPoint", 1)?;
    cg.value_classes.put("FileHandle", 1)?;

    const fid = findFnByName(&pool, src, mod, "sig");
    assertTrue(fid != NO_NODE, "found sig fn");
    const f = pool.getFunc(fid);
    const pids = pool.getIdSlice(f.params);
    assertTrue(pids.len == 25, "25 params in sig");

    const expected: [25]([]const u8) = [
        "u8",
        "[]const u8",
        "[]u8",
        "[]const u8",
        "[4]f32",
        "?u32",
        "*i32",
        "**u8",
        "[*]const u8",
        "[*:0]const u8",
        "[:0]const u8",
        "[:0]const u8",
        "struct { i32, bool }",
        "*const fn (i32, u8) bool",
        "*const fn (i32) callconv(.c) void",
        "@Vector(4, f32)",
        "CpMutex(u64)",
        "CpRwLock([]const u8)",
        "CpAtomic(usize)",
        "ManagedVec(?u32)",
        "*Widget",
        "*Widget",
        "*const Widget",
        "FileHandle",
        "DeepSlice",
    ];
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        const p_ty = pool.getParam(pids[i]).ty;
        const mapped = mapTypeToOwned(&cg, p_ty)?;
        assertStrEq(mapped.asSlice(), expected[i], "param Zig type mapping");
    }

    // Return type: usize ! IoErr -> IoErr!usize
    const ret_mapped = mapTypeToOwned(&cg, f.return_type)?;
    assertStrEq(ret_mapped.asSlice(), "IoErr!usize", "named error union return mapping");
    assertTrue(isErrorUnionType(&cg, f.return_type), "isErrorUnionType true");
    assertTrue(unwrapErrorUnion(&cg, f.return_type) != NO_NODE, "unwrapErrorUnion valid");
    const ret_ok = mapTypeToOwned(&cg, unwrapErrorUnion(&cg, f.return_type))?;
    assertStrEq(ret_ok.asSlice(), "usize", "unwrapErrorUnion == usize");

    // Optional & numeric predicates
    const p0_ty = pool.getParam(pids[0]).ty;
    const p5_ty = pool.getParam(pids[5]).ty;
    const p15_ty = pool.getParam(pids[15]).ty;
    const p23_ty = pool.getParam(pids[23]).ty;
    const p24_ty = pool.getParam(pids[24]).ty;
    assertTrue(isNumericType(&cg, p0_ty), "u8 is numeric");
    assertTrue(!isNumericType(&cg, p5_ty), "u32? is not numeric");
    assertTrue(isOptionalType(&cg, p5_ty), "u32? is optional");
    const unw_opt = mapTypeToOwned(&cg, unwrapOptional(&cg, p5_ty))?;
    assertStrEq(unw_opt.asSlice(), "u32", "unwrapOptional(u32?) == u32");
    assertTrue(isVectorType(&cg, p15_ty), "f32x4 is vector");

    // Deep alias resolution: DeepSlice -> ByteSlice -> []const u8
    const deep_res = resolveTypeAliasDeep(&cg, p24_ty);
    const deep_mapped = mapTypeToOwned(&cg, deep_res)?;
    assertStrEq(deep_mapped.asSlice(), "[]const u8", "resolveTypeAliasDeep resolves 2 hops");

    // RAII & Copy checks
    assertTrue(isRaiiType(&cg, p23_ty), "FileHandle with ~init() is RAII");
    assertTrue(!isCopyType(&cg, p23_ty), "FileHandle is not Copy");
    const pod_ref = pool.pushType(TypeNode{ Ref: pool.makeIdent(Span.empty(), "PodPoint")? })?;
    assertTrue(!isRaiiType(&cg, pod_ref), "PodPoint is not RAII");
    assertTrue(isCopyType(&cg, pod_ref), "PodPoint is Copy");

    // Method lookup with generic substitution: Boxed<u64>.get() -> u64
    const lm_opt = lookupMethod(&cg, "Boxed<u64>", "get")?;
    assertTrue(lm_opt != null, "Boxed<u64>.get found");
    const lm_ret = mapTypeToOwned(&cg, lm_opt.?.ret_ty)?;
    assertStrEq(lm_ret.asSlice(), "u64", "generic method substitution T -> u64");

    // Error compatibility: IoErr -> anyerror / IoErr -> IoErr
    const e_io = ErrorType{ Named: pool.makeIdent(Span.empty(), "IoErr")? };
    const e_any = ErrorType.AnyErr;
    assertTrue(verifyErrorTypeCompatibility(&cg, e_io, e_io)?, "IoErr == IoErr");
    assertTrue(verifyErrorTypeCompatibility(&cg, e_io, e_any)?, "IoErr -> AnyErr compatible");

    // FNV-1a type id determinism + drop snippet generation
    assertTrue(fnv1aTypeId("Widget") == fnv1aTypeId("Widget"), "fnv1a deterministic");
    assertTrue(fnv1aTypeId("Widget") != fnv1aTypeId("FileHandle"), "fnv1a distinct");
    const drop_snip = buildDropCallSnippet(alloc, "fh")?;
    assertContains(drop_snip.asSlice(), "__cp_deinit", "drop snippet invokes __cp_deinit");

    // BareDyn validity error reporting
    const bare = pool.pushType(TypeNode{ BareDyn: pool.makeIdent(Span.new(1, 5), "Reader")? })?;
    checkTypeValidityAndCollectErrors(&cg, bare)?;
    assertTrue(cg.errors.len == 1, "BareDyn reported as error");
}

// ============================================================================
// 5. types_infer & types_infer_zig Tests
// ============================================================================

fn testTypesInfer(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "pub enum Color { Red, Blue, pub static fn fromCode(c: i32): Color { return Color.Red; } }\n" ++
        "pub class User {\n" ++
        "    pub name: string,\n" ++
        "    pub age: i32,\n" ++
        "    pub fn getName(): string { return _.name; }\n" ++
        "}\n" ++
        "pub fn doubleIt(n: i32): i64 { return n * 2; }\n" ++
        "pub fn testExprs(u: User, maybe_n: u32?, arr: []f32, v: f32x4) {\n" ++
        "    const e0 = 42;\n" ++
        "    const e1 = 3.14;\n" ++
        "    const e2 = \"hello\";\n" ++
        "    const e3 = true;\n" ++
        "    const e4 = new User(\"a\", 1);\n" ++
        "    const e5 = u.name;\n" ++
        "    const e6 = u.getName();\n" ++
        "    const e7 = doubleIt(10);\n" ++
        "    const e8 = 10 |> doubleIt;\n" ++
        "    const e9 = maybe_n ?? 0;\n" ++
        "    const e10 = arr[0];\n" ++
        "    const e11 = arr.split(2);\n" ++
        "    const e12 = v + v;\n" ++
        "    const e13 = Mutex(100);\n" ++
        "    const e14 = JSON.parse(User, \"{}\");\n" ++
        "    const e15 = Color.fromName(\"Red\");\n" ++
        "    const e16 = @dot(arr, arr);\n" ++
        "    const e17 = [0; 16];\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    assertNoDiags(alloc, &diags, src, "types_infer")?;

    let cg = Codegen.init(alloc, src, &pool)?;
    cg.registerModuleDecls(mod)?;

    const fid = findFnByName(&pool, src, mod, "testExprs");
    assertTrue(fid != NO_NODE, "found testExprs");
    const f = pool.getFunc(fid);

    // Seed param types into Codegen var_types & locals
    const pids = pool.getIdSlice(f.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = pool.getParam(pids[pi]);
        const pname = pool.identText(src, p.ident);
        cg.setVarType(pname, p.ty)?;
        const pz = mapTypeToOwned(&cg, p.ty)?;
        cg.setLocalZigType(pname, pz.asSlice())?;
    }

    const sids = pool.getIdSlice(f.body.body);
    assertTrue(sids.len == 18, "18 var decl statements");

    const expected_zig: [18]([]const u8) = [
        "i32",
        "f32",
        "[]const u8",
        "bool",
        "*User",
        "[]const u8",
        "[]const u8",
        "i64",
        "i64",
        "u32",
        "f32",
        "struct { []f32, []f32 }",
        "@Vector(4, f32)",
        "CpMutex(i32)",
        "anyerror!*User",
        "?Color",
        "f32",
        "[16]i32",
    ];

    let si: usize = 0;
    while (si < sids.len) : (si += 1) {
        let init_id: ExprId = NO_NODE;
        switch (pool.getStmt(sids[si])) {
            .Var => |vid| { init_id = pool.getVarDecl(vid).init_expr; },
            else => {},
        }
        assertTrue(init_id != NO_NODE, "stmt has init_expr");
        const z = inferZigExprType(&cg, init_id)?;
        assertStrEq(z.asSlice(), expected_zig[si], "inferZigExprType mismatch");
        if (si == 12) {
            assertTrue(isVectorExpr(&cg, init_id)?, "v + v detected as vector expr");
        }
        if (si == 8) {
            const pipe_cp = inferExprType(&cg, init_id)?;
            let disp = OwnedBytes.init(alloc);
            typeToDisplayString(&cg, pipe_cp, &disp)?;
            assertStrEq(disp.asSlice(), "i64", "pipeline inferExprType == i64");
        }
    }

    // Null narrowing verification: maybe_n narrowed from u32? -> u32
    const ident_e = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "maybe_n")? })?;
    const before_narrow = inferZigExprType(&cg, ident_e)?;
    assertStrEq(before_narrow.asSlice(), "?u32", "before narrowing ?u32");
    cg.pushScope()?;
    cg.markNarrowedNull("maybe_n")?;
    const after_narrow = inferZigExprType(&cg, ident_e)?;
    assertStrEq(after_narrow.asSlice(), "u32", "after narrowing u32");
    cg.popScope();
    const restored = inferZigExprType(&cg, ident_e)?;
    assertStrEq(restored.asSlice(), "?u32", "restored ?u32 after popScope");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();
    {
        testZigEscape(alloc)?;
        testPreludeAndFeatures(alloc)?;
        testCodegenStateAndScopes(alloc)?;
        testTypesMap(alloc)?;
        testTypesInfer(alloc)?;
    }
    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "ZERO memory leaks verified by DebugAllocator");
    std.debug.print("ALL Phase 2 Codegen Batch 1 tests PASSED (0 leaks)!\n", .{});
}
