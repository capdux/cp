// cpc_cp/test/testPhase1Analysis.cp
// Comprehensive executable test for Phase 1 Batch 1 Analysis modules:
//   ast_visitor, caps, deadcode, dcp, source_map, scratch.
// Builds ASTs directly via AstPool (100% decoupled from parser/*) and verifies
// 0-byte memory leaks under std.heap.DebugAllocator for every module.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { mkdir, writeFileSync, remove, rmdir } from "cap:fs";
import { test, expect_eq } from "cap:test";
import { Span, NO_NODE } from "../src/span.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import {
    IdRange, Ident,
    Module, ModuleItem, ExportSpecifier, ExportStmt, ImportSpecifier, ImportStmt,
    CIncludeDecl, Decl, BlockStmt, TypeAliasDecl,
    MetaDef, MetaParam, MetaItem, DecDef, MacroDef,
    GenericTypeParam, GenericParam,
    TraitDecl, EnumDecl, EnumVariant, ErrorSetDecl, Interface,
    Class, Function, Param, Field, MethodSig,
    VarDeclKind, VarDecl, ReturnStmt, IfStmt, IterMode, ForStmt, TryCatchStmt, Stmt,
    RangeBound, RangePattern, EnumPattern, ObjectPatProp, Lit, Pattern,
    ErrorType, ArraySize, FixedArrayType, ResultTypeNode, BorrowTypeNode, TypeNode,
    BinaryOp, BinExpr, CallExpr, MemberExpr, MatchExpr, MatchArm,
    ZigEscapeExpr, BuiltinCall, InlineAsmExpr, Expr
} from "../src/ast.cp";
import { AstPool } from "../src/ast_pool.cp";
import {
    extractWordsFromStr,
    collectModuleReferencedIdents,
    getDeclaredVarsInBlock,
    extractIdentsFromPat,
    walkModuleSummary
} from "../src/ast_visitor.cp";
import {
    CapKind,
    PackageCaps,
    parseCapsCsv,
    requiredCapForImport,
    parseManifestCapsJson,
    loadCapsFromManifest,
    checkCapabilities
} from "../src/caps.cp";
import {
    MemorySourceFile,
    stripCommentsAndStrings,
    parseExportedDecl,
    analyzeDeadcodeInMemory,
    analyzeDeadcode
} from "../src/deadcode.cp";
import { DcpEmitter, declName } from "../src/dcp.cp";
import {
    SourceMap,
    encodeVlq,
    decodeVlq,
    parseTraceLine,
    demangleStackTrace
} from "../src/source_map.cp";
import {
    ScratchString,
    ScratchVec,
    BriefExitMode,
    isBriefExitEnabled,
    shouldSkipDropOnExit,
    runCleanupIfDisabled
} from "../src/scratch.cp";

fn contains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

// ============================================================================
// 1. ast_visitor.cp Tests
// ============================================================================

fn runAstVisitorTests(alloc: std.mem.Allocator)! {
    // Word extraction
    let words = ManagedStringMap<bool>.init(alloc);
    extractWordsFromStr("foo.bar_2 + 123abc + _baz", &words)?;
    expect_eq(words.contains("foo"), true);
    expect_eq(words.contains("bar_2"), true);
    expect_eq(words.contains("_baz"), true);
    expect_eq(words.contains("123abc"), false);

    let pool = AstPool.init(alloc);
    const src = "";

    // Import: import { helper } from "cap:io";
    const imp_spec = pool.pushImportSpec(ImportSpecifier{
        imported: pool.makeIdent(Span.new(0, 6), "helper")?,
        local: pool.makeIdent(Span.new(0, 6), "helper")?,
    })?;
    const imp_specs: [u32; 1] = [imp_spec];
    const imp_id = pool.pushImport(ImportStmt{
        span: Span.new(0, 30),
        specifiers: pool.pushIdList(&imp_specs)?,
        source: pool.internStr("cap:io")?,
    })?;
    const item_imp = pool.pushItem(ModuleItem{ Import: imp_id })?;

    // Local export: export { compute };
    const exp_spec = pool.pushExportSpec(ExportSpecifier{
        local: pool.makeIdent(Span.new(31, 38), "exportedSym")?,
        exported: pool.makeIdent(Span.new(31, 38), "exportedSym")?,
    })?;
    const exp_specs: [u32; 1] = [exp_spec];
    const exp_id = pool.pushExport(ExportStmt{
        span: Span.new(31, 45),
        specifiers: pool.pushIdList(&exp_specs)?,
        source: null,
    })?;
    const item_exp = pool.pushItem(ModuleItem{ Export: exp_id })?;

    // Function compute(x: CustomType): i32 ! MyErr {
    //   let local_v = helper(x);
    //   _ = ignored_target;
    //   for (elem of items_arr) { ... }
    // }
    const ty_custom = pool.pushType(TypeNode{ Ref: pool.makeIdent(Span.empty(), "CustomType")? })?;
    const ty_i32 = pool.pushType(TypeNode.I32)?;
    const ty_res = pool.pushType(TypeNode{
        ResultType: ResultTypeNode{
            ok_ty: ty_i32,
            err_ty: ErrorType{ Named: pool.makeIdent(Span.empty(), "MyErr")? },
        },
    })?;

    const p_x = pool.pushParam(Param{
        span: Span.empty(),
        ident: pool.makeIdent(Span.empty(), "x")?,
        ty: ty_custom,
    })?;
    const fn_params: [u32; 1] = [p_x];

    const e_helper = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "helper")? })?;
    const e_x = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "x")? })?;
    const call_args: [u32; 1] = [e_x];
    const e_call = pool.pushExpr(Expr{
        Call: CallExpr{ span: Span.empty(), callee: e_helper, args: pool.pushIdList(&call_args)? },
    })?;
    const pat_local = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "local_v")? })?;
    const st_var = pool.pushStmt(Stmt{
        Var: pool.pushVarDecl(VarDecl{
            span: Span.empty(),
            kind: VarDeclKind.Let,
            pat: pat_local,
            init_expr: e_call,
        })?,
    })?;

    // `_ = rhs_var` should reference `rhs_var` and NOT `_`
    const e_under = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "_")? })?;
    const e_rhs = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "rhs_var")? })?;
    const e_discard = pool.pushExpr(Expr{
        Bin: BinExpr{ span: Span.empty(), op: BinaryOp.Assign, left: e_under, right: e_rhs },
    })?;
    const st_discard = pool.pushStmt(Stmt{ Expr: e_discard })?;

    // for (elem of items_arr) { let inner_v = 1; }
    const pat_elem = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "elem")? })?;
    const pat_inner = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "inner_v")? })?;
    const st_inner_var = pool.pushStmt(Stmt{
        Var: pool.pushVarDecl(VarDecl{
            span: Span.empty(),
            kind: VarDeclKind.Let,
            pat: pat_inner,
            init_expr: pool.pushExpr(Expr{ Lit: Lit{ Int: 1 } })?,
        })?,
    })?;
    const inner_stmts: [u32; 1] = [st_inner_var];
    const st_inner_blk = pool.pushStmt(Stmt{
        Block: BlockStmt{ span: Span.empty(), body: pool.pushIdList(&inner_stmts)? },
    })?;
    const st_for = pool.pushStmt(Stmt{
        For: pool.pushForStmt(ForStmt{
            span: Span.empty(),
            mode: IterMode.Borrow,
            pat: pat_elem,
            expr: pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.empty(), "items_arr")? })?,
            body: st_inner_blk,
        })?,
    })?;

    const body_stmts: [u32; 3] = [st_var, st_discard, st_for];
    const fn_body = BlockStmt{ span: Span.empty(), body: pool.pushIdList(&body_stmts)? };
    const fn_id = pool.pushFunc(Function{
        span: Span.new(50, 120),
        ident: pool.makeIdent(Span.new(53, 60), "compute")?,
        params: pool.pushIdList(&fn_params)?,
        return_type: ty_res,
        body: fn_body,
        is_pub: true,
    })?;
    const item_fn = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Func: fn_id })? })?;

    const mod_items: [u32; 3] = [item_imp, item_exp, item_fn];
    const module = Module{ span: Span.new(0, 120), body: pool.pushIdList(&mod_items)? };

    const refs = collectModuleReferencedIdents(alloc, &pool, src, module)?;
    expect_eq(refs.contains("CustomType"), true);
    expect_eq(refs.contains("MyErr"), true);
    expect_eq(refs.contains("helper"), true);
    expect_eq(refs.contains("rhs_var"), true);
    expect_eq(refs.contains("items_arr"), true);
    expect_eq(refs.contains("exportedSym"), true);
    expect_eq(refs.contains("_"), false);

    const declared = getDeclaredVarsInBlock(alloc, &pool, src, fn_body)?;
    expect_eq(declared.contains("local_v"), true);
    expect_eq(declared.contains("elem"), true);
    expect_eq(declared.contains("inner_v"), true);

    // Pattern ident extraction on object pattern { a: renamed, b }
    const prop_a = pool.pushObjectPatProp(ObjectPatProp{
        key: pool.makeIdent(Span.empty(), "a")?,
        val: pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "renamed")? })?,
    })?;
    const prop_b = pool.pushObjectPatProp(ObjectPatProp{
        key: pool.makeIdent(Span.empty(), "b")?,
        val: NO_NODE,
    })?;
    const props_arr: [u32; 2] = [prop_a, prop_b];
    const pat_obj = pool.pushPattern(Pattern{ Object: pool.pushIdList(&props_arr)? })?;
    let pat_vars = ManagedStringMap<bool>.init(alloc);
    extractIdentsFromPat(&pool, src, pat_obj, &pat_vars)?;
    expect_eq(pat_vars.contains("renamed"), true);
    expect_eq(pat_vars.contains("b"), true);
    expect_eq(pat_vars.contains("a"), false);

    // Structured walkModuleSummary
    const summary = walkModuleSummary(alloc, &pool, src, module)?;
    expect_eq(summary.imports.contains("cap:io"), true);
    expect_eq(summary.declarations.contains("compute"), true);
    expect_eq(summary.calls.contains("helper"), true);
    expect_eq(summary.references.contains("CustomType"), true);
}

// ============================================================================
// 2. caps.cp Tests
// ============================================================================

fn runCapsTests(alloc: std.mem.Allocator)! {
    // CSV parsing & capability lookup
    const parsed_ok = parseCapsCsv(alloc, "fs, net, clock, net")?;
    expect_eq(parsed_ok.ok, true);
    expect_eq(parsed_ok.caps.len, 3);
    expect_eq((parsed_ok.caps_mask & CapKind.Fs.bit()) != 0, true);
    expect_eq((parsed_ok.caps_mask & CapKind.Net.bit()) != 0, true);
    expect_eq((parsed_ok.caps_mask & CapKind.Clock.bit()) != 0, true);

    const parsed_none = parseCapsCsv(alloc, "NONE")?;
    expect_eq(parsed_none.ok, true);
    expect_eq(parsed_none.caps.len, 0);

    const parsed_bad = parseCapsCsv(alloc, "fs,bogus")?;
    expect_eq(parsed_bad.ok, false);
    expect_eq(contains(parsed_bad.err_msg.asSlice(), "unknown capability 'bogus'"), true);

    expect_eq(requiredCapForImport("cap:fs").?, CapKind.Fs);
    expect_eq(requiredCapForImport("cap:http/server").?, CapKind.Net);
    expect_eq(requiredCapForImport("cap:process").?, CapKind.Process);
    expect_eq(requiredCapForImport("cap:env").?, CapKind.Env);
    expect_eq(requiredCapForImport("cap:io").?, CapKind.Stdio);
    expect_eq(requiredCapForImport("cap:time").?, CapKind.Clock);
    expect_eq(requiredCapForImport("cap:rand").?, CapKind.Random);
    expect_eq(requiredCapForImport("cap:col") == null, true);
    expect_eq(requiredCapForImport("./local.cp") == null, true);

    // JSON manifest parsing (plain vs top-level vs nested)
    expect_eq(parseManifestCapsJson("{\"name\": \"plain\"}") == null, true);
    const p1 = parseManifestCapsJson("{\"name\":\"sb\",\"caps\":[\"net\",\"clock\"],\"allow_ffi\":false,\"allow_unsafe\":false}").?;
    expect_eq(p1.allowsCap(CapKind.Net), true);
    expect_eq(p1.allowsCap(CapKind.Clock), true);
    expect_eq(p1.allowsCap(CapKind.Fs), false);
    expect_eq(p1.allowsFfi(), false);
    expect_eq(p1.allowsUnsafe(), false);

    const p2 = parseManifestCapsJson("{\"name\":\"nested\",\"capabilities\":{\"caps\":[\"fs\"],\"allow_unsafe\":false}}").?;
    expect_eq(p2.allowsCap(CapKind.Fs), true);
    expect_eq(p2.allowsCap(CapKind.Net), false);
    expect_eq(p2.allowsUnsafe(), false);

    // Real filesystem manifest walk test
    const root_dir = "/tmp/cpc_cp_test_caps_manifest";
    const sub_dir = "/tmp/cpc_cp_test_caps_manifest/src/nested";
    const mod_file = "/tmp/cpc_cp_test_caps_manifest/src/nested/mod.cp";
    const man_file = "/tmp/cpc_cp_test_caps_manifest/cap.json";
    mkdir(sub_dir);
    writeFileSync(mod_file, "fn main() {}\n");
    writeFileSync(man_file, "{\"name\":\"plain\"}");
    expect_eq((loadCapsFromManifest(alloc, mod_file)?) == null, true);

    writeFileSync(man_file, "{\"name\":\"sb\",\"caps\":[\"net\",\"clock\"],\"allow_ffi\":false,\"allow_unsafe\":false}");
    const loaded = (loadCapsFromManifest(alloc, mod_file)?).?;
    expect_eq(loaded.allowsCap(CapKind.Net), true);
    expect_eq(loaded.allowsCap(CapKind.Clock), true);
    expect_eq(loaded.allowsCap(CapKind.Fs), false);
    expect_eq(loaded.allowsFfi(), false);
    expect_eq(loaded.allowsUnsafe(), false);
    remove(mod_file);
    remove(man_file);
    rmdir(sub_dir);
    rmdir("/tmp/cpc_cp_test_caps_manifest/src");
    rmdir(root_dir);

    // AST capability checks: E0242 (cap denied), E0240 (FFI), E0241 (unsafe)
    let pool = AstPool.init(alloc);
    const src = "import \"cap:fs\";\nimport \"cap:http\";\n";

    const imp_fs = pool.pushItem(ModuleItem{
        Import: pool.pushImport(ImportStmt{ span: Span.new(0, 16), source: pool.internStr("cap:fs")? })?,
    })?;
    const imp_http = pool.pushItem(ModuleItem{
        Import: pool.pushImport(ImportStmt{ span: Span.new(17, 35), source: pool.internStr("cap:http")? })?,
    })?;
    const cinc = pool.pushItem(ModuleItem{
        Decl: pool.pushDecl(Decl{ CInclude: CIncludeDecl{ span: Span.new(40, 60), header: pool.internStr("stdio.h")? } })?,
    })?;

    // Function with @extern meta, unsafe block, zig block, asm, @cImport, std.c.malloc
    const meta_ext = pool.pushMetaItem(MetaItem{
        span: Span.new(61, 68),
        name: pool.makeIdent(Span.new(61, 68), "extern")?,
    })?;
    const meta_arr: [u32; 1] = [meta_ext];

    const st_unsafe = pool.pushStmt(Stmt{ UnsafeBlock: BlockStmt{ span: Span.new(70, 80) } })?;
    const st_zig = pool.pushStmt(Stmt{
        Expr: pool.pushExpr(Expr{ Zig: ZigEscapeExpr{ span: Span.new(81, 100), code: pool.internStr("const x = @cImport(\"a.h\");")? } })?,
    })?;
    const st_asm = pool.pushStmt(Stmt{
        Expr: pool.pushExpr(Expr{ InlineAsm: InlineAsmExpr{ span: Span.new(101, 110), is_volatile: true, content: pool.internStr("nop")? } })?,
    })?;
    const st_cimp = pool.pushStmt(Stmt{
        Expr: pool.pushExpr(Expr{ Builtin: BuiltinCall{ span: Span.new(111, 125), name: pool.internStr("@cImport")? } })?,
    })?;
    const std_id = pool.pushExpr(Expr{ Ident: pool.makeIdent(Span.new(126, 129), "std")? })?;
    const std_c = pool.pushExpr(Expr{
        Member: pool.pushMemberExpr(MemberExpr{ span: Span.new(126, 131), obj: std_id, prop: pool.makeIdent(Span.new(130, 131), "c")? })?,
    })?;
    const st_stdc = pool.pushStmt(Stmt{ Expr: std_c })?;
    const st_extvar = pool.pushStmt(Stmt{
        Var: pool.pushVarDecl(VarDecl{ span: Span.new(132, 145), is_extern: true })?,
    })?;

    const fn_stmts: [u32; 6] = [st_unsafe, st_zig, st_asm, st_cimp, st_stdc, st_extvar];
    const fn_id = pool.pushFunc(Function{
        span: Span.new(61, 150),
        ident: pool.makeIdent(Span.new(69, 73), "work")?,
        body: BlockStmt{ span: Span.new(69, 150), body: pool.pushIdList(&fn_stmts)? },
        is_unsafe: true,
        meta: pool.pushIdList(&meta_arr)?,
    })?;
    const item_fn = pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Func: fn_id })? })?;

    const items: [u32; 4] = [imp_fs, imp_http, cinc, item_fn];
    const module = Module{ span: Span.new(0, 150), body: pool.pushIdList(&items)? };

    // A. Unrestricted -> 0 violations
    const v_unr = checkCapabilities(alloc, "app.cp", src, &pool, module, PackageCaps.unrestricted())?;
    expect_eq(v_unr.count(), 0);

    // B. Only Net allowed (allow_ffi=true, allow_unsafe=true -> wait: caps=[Net] also denies FFI & Unsafe since Ffi/Unsafe not in caps!)
    // Test specific cap denial with [Net, Ffi, Unsafe]
    const net_only_caps: [3]CapKind = [CapKind.Net, CapKind.Ffi, CapKind.Unsafe];
    const pol_net = PackageCaps.fromSlice(&net_only_caps, true, true);
    const v_net = checkCapabilities(alloc, "pkg.cp", src, &pool, module, pol_net)?;
    expect_eq(v_net.count(), 1);
    expect_eq(std.mem.eql(u8, v_net.items.items[0].codeText(v_net.pool.asSlice()), "E0242"), true);
    expect_eq(v_net.items.items[0].cap, CapKind.Fs);

    // Push into DiagnosticBag and verify AI-First 3-part render
    let diags = DiagnosticBag.init(alloc);
    v_net.pushIntoDiagnostics(&diags)?;
    let rendered = OwnedBytes.init(alloc);
    diags.renderOne(0, src, null, "pkg.cp", false, &rendered)?;
    expect_eq(contains(rendered.asSlice(), "error[E0242]"), true);
    expect_eq(contains(rendered.asSlice(), "= cause:"), true);
    expect_eq(contains(rendered.asSlice(), "= help:"), true);
    expect_eq(contains(rendered.asSlice(), "= suggestion:"), true);

    // C. Deny FFI only
    const pol_no_ffi = PackageCaps.unrestricted().withCliOverrides(false, 0, true, false);
    const v_ffi = checkCapabilities(alloc, "ffi.cp", src, &pool, module, pol_no_ffi)?;
    expect_eq(v_ffi.count() >= 5, true);
    expect_eq(std.mem.eql(u8, v_ffi.items.items[0].codeText(v_ffi.pool.asSlice()), "E0240"), true);

    // D. Deny Unsafe only
    const pol_no_unsafe = PackageCaps.unrestricted().withCliOverrides(false, 0, false, true);
    const v_uns = checkCapabilities(alloc, "uns.cp", src, &pool, module, pol_no_unsafe)?;
    expect_eq(v_uns.count() >= 4, true);
    expect_eq(std.mem.eql(u8, v_uns.items.items[0].codeText(v_uns.pool.asSlice()), "E0241"), true);
}

// ============================================================================
// 3. deadcode.cp Tests
// ============================================================================

fn runDeadcodeTests(alloc: std.mem.Allocator)! {
    // Strip comments and strings preserving newlines
    const raw = "pub fn a() { // pub fn fake()\n  const s = \"pub fn fake2()\\n\";\n  /* multi\n     line */ return 1;\n}";
    const stripped = stripCommentsAndStrings(alloc, raw)?;
    expect_eq(contains(stripped.asSlice(), "fake"), false);
    expect_eq(contains(stripped.asSlice(), "return 1;"), true);

    // parseExportedDecl
    const d1 = parseExportedDecl("  pub async fn fetchData(x: i32): i32 {").?;
    expect_eq(std.mem.eql(u8, d1.kind, "fn"), true);
    expect_eq(std.mem.eql(u8, d1.name, "fetchData"), true);
    expect_eq(parseExportedDecl("pub fn main() {}") == null, true);
    expect_eq(parseExportedDecl("pub fn init() {}") == null, true);
    expect_eq(parseExportedDecl("pub fn __cp_helper() {}") == null, true);

    // In-memory multi-file analysis
    const files: [2]MemorySourceFile = [
        MemorySourceFile{
            path: "a.cp",
            source: "pub fn usedFn(): i32 { return 1; }\npub fn unusedFn(): i32 { return 2; }\npub const UNUSED_K: i32 = 3;\n",
        },
        MemorySourceFile{
            path: "b.cp",
            source: "pub fn main() { const v = usedFn(); }\n",
        },
    ];
    const mem_rep = analyzeDeadcodeInMemory(alloc, &files)?;
    expect_eq(mem_rep.files_scanned, 2);
    expect_eq(mem_rep.symbols_checked, 3);
    expect_eq(mem_rep.unusedCount(), 2);

    // Filesystem scan test (with .git skip and .d.cp ignore)
    const root = "/tmp/cpc_cp_test_deadcode";
    const git_dir = "/tmp/cpc_cp_test_deadcode/.git";
    mkdir(git_dir);
    writeFileSync("/tmp/cpc_cp_test_deadcode/lib.cp", "pub struct Alive {}\npub enum OrphanEnum { A }\n");
    writeFileSync("/tmp/cpc_cp_test_deadcode/app.cp", "fn main() { let a = Alive{}; }\n");
    writeFileSync("/tmp/cpc_cp_test_deadcode/types.d.cp", "pub fn ignoredDcp();\n");
    writeFileSync("/tmp/cpc_cp_test_deadcode/.git/skip.cp", "pub fn ignoredGit() {}\n");

    const scan_paths: [1]([]const u8) = [root];
    const fs_rep = analyzeDeadcode(alloc, &scan_paths)?;
    expect_eq(fs_rep.files_scanned, 2);
    expect_eq(fs_rep.symbols_checked, 2);
    expect_eq(fs_rep.unusedCount(), 1);
    expect_eq(std.mem.eql(u8, fs_rep.unused.items[0].nameText(fs_rep.pool.asSlice()), "OrphanEnum"), true);

    let rep_txt = OwnedBytes.init(alloc);
    fs_rep.formatReport(&rep_txt)?;
    expect_eq(contains(rep_txt.asSlice(), "unused pub enum OrphanEnum"), true);

    remove("/tmp/cpc_cp_test_deadcode/lib.cp");
    remove("/tmp/cpc_cp_test_deadcode/app.cp");
    remove("/tmp/cpc_cp_test_deadcode/types.d.cp");
    remove("/tmp/cpc_cp_test_deadcode/.git/skip.cp");
    rmdir(git_dir);
    rmdir(root);
}

// ============================================================================
// 4. dcp.cp Tests
// ============================================================================

fn runDcpTests(alloc: std.mem.Allocator)! {
    let pool = AstPool.init(alloc);
    const src = "";

    const ty_i32 = pool.pushType(TypeNode.I32)?;
    const ty_u8 = pool.pushType(TypeNode.U8)?;
    const ty_str = pool.pushType(TypeNode.String)?;
    const ty_slice = pool.pushType(TypeNode{ Array: ty_u8 })?;
    const ty_opt_slice = pool.pushType(TypeNode{ Optional: ty_slice })?;
    const ty_raw2 = pool.pushType(TypeNode{ RawPtr: { inner: ty_u8, depth: 2 } })?;
    const ty_res = pool.pushType(TypeNode{
        ResultType: ResultTypeNode{
            ok_ty: ty_i32,
            err_ty: ErrorType{ Named: pool.makeIdent(Span.empty(), "IoErr")? },
        },
    })?;
    const lt_a = pool.pushStr(pool.internStr("a")?)?;
    const lts: [u32; 1] = [lt_a];
    const ty_borrow = pool.pushType(TypeNode{
        BorrowType: BorrowTypeNode{ inner: ty_str, is_mut: true, lifetimes: pool.pushIdList(&lts)? },
    })?;
    const ty_fixed = pool.pushType(TypeNode{
        FixedArray: FixedArrayType{ elem: ty_u8, size: ArraySize{ Literal: 16 } },
    })?;

    // Import
    const imp_spec = pool.pushImportSpec(ImportSpecifier{
        imported: pool.makeIdent(Span.empty(), "Vec")?,
        local: pool.makeIdent(Span.empty(), "MyVec")?,
    })?;
    const imp_specs: [u32; 1] = [imp_spec];
    const item_imp = pool.pushItem(ModuleItem{
        Import: pool.pushImport(ImportStmt{
            specifiers: pool.pushIdList(&imp_specs)?,
            source: pool.internStr("cap:col")?,
        })?,
    })?;

    // Export verbatim
    const item_exp = pool.pushItem(ModuleItem{
        Export: pool.pushExport(ExportStmt{ source: pool.internStr("./sub.cp")? })?,
    })?;

    // Async fn fetch(comptime buf: ([]u8)?, ptr: **u8!): i32 ! IoErr
    const p1 = pool.pushParam(Param{ ident: pool.makeIdent(Span.empty(), "buf")?, ty: ty_opt_slice, is_comptime: true })?;
    const p2 = pool.pushParam(Param{ ident: pool.makeIdent(Span.empty(), "ptr")?, ty: ty_raw2 })?;
    const fparams: [u32; 2] = [p1, p2];
    const fn_fetch = pool.pushFunc(Function{
        ident: pool.makeIdent(Span.empty(), "fetch")?,
        params: pool.pushIdList(&fparams)?,
        return_type: ty_res,
        is_async: true,
    })?;
    const fn_main = pool.pushFunc(Function{ ident: pool.makeIdent(Span.empty(), "main")? })?;

    // Class Widget implements Drawable { data: [16]u8, fn label(s: &a mut string): string; }
    const imp_draw = pool.pushIdent(pool.makeIdent(Span.empty(), "Drawable")?)?;
    const imps_arr: [u32; 1] = [imp_draw];
    const fld_data = pool.pushField(Field{ ident: pool.makeIdent(Span.empty(), "data")?, ty: ty_fixed })?;
    const flds_arr: [u32; 1] = [fld_data];
    const mp1 = pool.pushParam(Param{ ident: pool.makeIdent(Span.empty(), "s")?, ty: ty_borrow })?;
    const mps: [u32; 1] = [mp1];
    const m_label = pool.pushFunc(Function{
        ident: pool.makeIdent(Span.empty(), "label")?,
        params: pool.pushIdList(&mps)?,
        return_type: ty_str,
    })?;
    const ms_arr: [u32; 1] = [m_label];
    const cls_id = pool.pushClass(Class{
        ident: pool.makeIdent(Span.empty(), "Widget")?,
        fields: pool.pushIdList(&flds_arr)?,
        methods: pool.pushIdList(&ms_arr)?,
        implements: pool.pushIdList(&imps_arr)?,
    })?;

    // Enum Status { Ok = 0, Err { code: i32 } }
    const ev1 = pool.pushEnumVariant(EnumVariant{
        ident: pool.makeIdent(Span.empty(), "Ok")?,
        value: pool.pushExpr(Expr{ Lit: Lit{ Int: 0 } })?,
    })?;
    const ev_fld = pool.pushField(Field{ ident: pool.makeIdent(Span.empty(), "code")?, ty: ty_i32 })?;
    const ev_flds: [u32; 1] = [ev_fld];
    const ev2 = pool.pushEnumVariant(EnumVariant{
        ident: pool.makeIdent(Span.empty(), "Err")?,
        fields: pool.pushIdList(&ev_flds)?,
    })?;
    const evs: [u32; 2] = [ev1, ev2];
    const enum_id = pool.pushEnum(EnumDecl{
        ident: pool.makeIdent(Span.empty(), "Status")?,
        variants: pool.pushIdList(&evs)?,
    })?;

    // ErrorSet IoErr { NotFound, Timeout }
    const e1 = pool.pushIdent(pool.makeIdent(Span.empty(), "NotFound")?)?;
    const e2 = pool.pushIdent(pool.makeIdent(Span.empty(), "Timeout")?)?;
    const evars: [u32; 2] = [e1, e2];
    const err_id = pool.pushErrorSet(ErrorSetDecl{
        ident: pool.makeIdent(Span.empty(), "IoErr")?,
        variants: pool.pushIdList(&evars)?,
    })?;

    // Trait & Meta
    const tms = pool.pushMethodSig(MethodSig{ ident: pool.makeIdent(Span.empty(), "draw")? })?;
    const tms_arr: [u32; 1] = [tms];
    const tr_id = pool.pushTrait(TraitDecl{
        ident: pool.makeIdent(Span.empty(), "Drawable")?,
        methods: pool.pushIdList(&tms_arr)?,
    })?;
    const mp_meta = pool.pushMetaParam(MetaParam{ ident: pool.makeIdent(Span.empty(), "tag")?, ty: ty_str })?;
    const mp_meta_arr: [u32; 1] = [mp_meta];
    const meta_id = pool.pushMetaDef(MetaDef{
        ident: pool.makeIdent(Span.empty(), "route")?,
        params: pool.pushIdList(&mp_meta_arr)?,
    })?;

    const decl_fetch = pool.pushDecl(Decl{ Func: fn_fetch })?;
    expect_eq(std.mem.eql(u8, declName(&pool, src, decl_fetch).?, "fetch"), true);

    const mod_items: [u32; 9] = [
        item_imp,
        item_exp,
        pool.pushItem(ModuleItem{ Decl: decl_fetch })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Func: fn_main })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Class: cls_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Enum: enum_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ ErrorSet: err_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Trait: tr_id })? })?,
        pool.pushItem(ModuleItem{ Decl: pool.pushDecl(Decl{ Meta: meta_id })? })?,
    ];
    const module = Module{ body: pool.pushIdList(&mod_items)? };

    let emitter = DcpEmitter.init(alloc);
    const out = emitter.emitModule(&pool, src, module)?;
    expect_eq(contains(out, "// Type definitions for CP"), true);
    expect_eq(contains(out, "import { Vec as MyVec } from \"cap:col\";"), true);
    expect_eq(contains(out, "export * from \"./sub.cp\";"), true);
    expect_eq(contains(out, "export async fn fetch(comptime buf: ([]u8)?, ptr: **u8!): i32 ! IoErr;"), true);
    expect_eq(contains(out, "fn main("), false);
    expect_eq(contains(out, "export class Widget implements Drawable {"), true);
    expect_eq(contains(out, "data: [16]u8,"), true);
    expect_eq(contains(out, "fn label(s: &a mut string): string;"), true);
    expect_eq(contains(out, "export enum Status {"), true);
    expect_eq(contains(out, "Ok = 0,"), true);
    expect_eq(contains(out, "Err { code: i32 }"), true);
    expect_eq(contains(out, "export error IoErr { NotFound, Timeout }"), true);
    expect_eq(contains(out, "export trait Drawable {"), true);
    expect_eq(contains(out, "export meta route(tag: string);"), true);

    // Filter test: only emit Widget
    let filter = ManagedStringMap<bool>.init(alloc);
    filter.put("Widget", true)?;
    let filtered_em = DcpEmitter.init(alloc);
    const filtered_out = filtered_em.emitModuleWithFilter(&pool, src, module, &filter)?;
    expect_eq(contains(filtered_out, "export class Widget"), true);
    expect_eq(contains(filtered_out, "export enum Status"), false);
}

// ============================================================================
// 5. source_map.cp Tests
// ============================================================================

fn runSourceMapTests(alloc: std.mem.Allocator)! {
    // Base64-VLQ round-trip across positive, negative, zero, large values
    const test_vals: [7]i64 = [0, 1, -1, 15, -16, 12345, -987654];
    let vlq = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < test_vals.len) : (i += 1) {
        encodeVlq(&vlq, test_vals[i])?;
    }
    let pos: usize = 0;
    let j: usize = 0;
    while (j < test_vals.len) : (j += 1) {
        const dec_res = decodeVlq(vlq.asSlice(), pos)?;
        expect_eq(dec_res.value, test_vals[j]);
        pos = dec_res.next_pos;
    }
    expect_eq(pos, vlq.len);

    // SourceMap v1 JSON round-trip + lookup + SourceMap v3 VLQ emission
    let sm = SourceMap.init(alloc, "src/app.cp", "app.zig")?;
    sm.addEntry(10, 5, "src/app.cp", 4, 9, "compute")?;
    sm.addEntry(25, 1, "src/app.cp", 12, 3, null)?;

    const found1 = sm.lookup(15).?;
    expect_eq(found1.zig_line, 10);
    expect_eq(found1.cp_line, 4);
    expect_eq(std.mem.eql(u8, found1.symbolText(sm.pool.asSlice()).?, "compute"), true);

    const found2 = sm.lookup(30).?;
    expect_eq(found2.zig_line, 25);
    expect_eq(found2.cp_line, 12);
    expect_eq(sm.lookup(5) == null, true);

    let json_buf = OwnedBytes.init(alloc);
    sm.toJson(&json_buf)?;
    const parsed = SourceMap.fromJson(alloc, json_buf.asSlice())?;
    expect_eq(parsed.version, 1);
    expect_eq(std.mem.eql(u8, parsed.cpSourceText(), "src/app.cp"), true);
    expect_eq(std.mem.eql(u8, parsed.zigTargetText(), "app.zig"), true);
    expect_eq(parsed.mappings.len, 2);
    expect_eq(parsed.mappings.items[0].cp_line, 4);

    let v3_buf = OwnedBytes.init(alloc);
    sm.toSourceMapV3Json(&v3_buf)?;
    expect_eq(contains(v3_buf.asSlice(), "\"version\":3"), true);
    expect_eq(contains(v3_buf.asSlice(), "\"file\":\"app.zig\""), true);
    expect_eq(contains(v3_buf.asSlice(), "\"sources\":[\"src/app.cp\"]"), true);
    expect_eq(contains(v3_buf.asSlice(), "\"names\":[\"compute\"]"), true);
    expect_eq(contains(v3_buf.asSlice(), "\"mappings\":\";;;;;;;;;"), true);

    // Trace parsing & demangling with real file preview
    const tmp_cp = "/tmp/cpc_cp_test_sm_app.cp";
    writeFileSync(tmp_cp, "fn main() {\n    const x = 1;\n    const y = boom();\n}\n");

    let sm_file = SourceMap.init(alloc, tmp_cp, "/tmp/cpc_cp_test_sm_app.zig")?;
    sm_file.addEntry(42, 5, tmp_cp, 3, 15, "boom")?;

    const parsed_line = parseTraceLine("  /tmp/cpc_cp_test_sm_app.zig:42:5: 0x1020 in boom (cpc_cp_test_sm_app.zig)").?;
    expect_eq(parsed_line.zig_line, 42);
    expect_eq(parsed_line.zig_col, 5);

    const trace = "  /tmp/cpc_cp_test_sm_app.zig:42:5: 0x1020 in boom (cpc_cp_test_sm_app.zig)\n    zig_boom();\n    ^\n";
    const demangled = demangleStackTrace(alloc, trace, &sm_file)?;
    expect_eq(contains(demangled.asSlice(), "/tmp/cpc_cp_test_sm_app.cp:3:15:"), true);
    expect_eq(contains(demangled.asSlice(), "(cpc_cp_test_sm_app.cp)"), true);
    expect_eq(contains(demangled.asSlice(), "const y = boom();"), true);

    remove(tmp_cp);
}

// ============================================================================
// 6. scratch.cp Tests
// ============================================================================

fn incCounter(cnt: *usize) {
    cnt.* += 1;
}

fn runScratchTests(alloc: std.mem.Allocator)! {
    // ScratchString capacity reuse
    let ss = ScratchString.withCapacity(alloc, 128)?;
    expect_eq(ss.capacity() >= 128, true);

    const b1 = ss.beginScoped();
    expect_eq(b1.isEmpty(), true);
    b1.appendSlice("hello world from scratch buffer")?;
    expect_eq(b1.len, 31);
    ss.finishScoped();
    const cap_after = ss.capacity();
    expect_eq(cap_after >= 128, true);

    let taken = ss.takeBuf();
    expect_eq(taken.isEmpty(), true);
    expect_eq(taken.capacity() >= cap_after, true);
    let k: usize = 0;
    while (k < 512) : (k += 1) {
        taken.appendByte('x')?;
    }
    const expanded = taken.capacity();
    ss.recycle(&taken);
    expect_eq(ss.capacity() >= expanded, true);

    // ScratchString spike shrinking
    let ss_lim = ScratchString.withLimits(alloc, 64, 256)?;
    let spike = ss_lim.beginScoped();
    let j: usize = 0;
    while (j < 8192) : (j += 1) {
        spike.appendByte('a')?;
    }
    const peak = spike.capacity();
    expect_eq(peak >= 8192, true);
    ss_lim.finishScoped();
    expect_eq(ss_lim.capacity() < peak, true);
    expect_eq(ss_lim.capacity() <= 512, true);

    // ScratchVec<usize> reuse and spike shrinking
    let sv = ScratchVec<usize>.withLimits(alloc, 16, 64)?;
    expect_eq(sv.capacity() >= 16, true);

    const v1 = sv.beginScoped();
    let n: usize = 0;
    let sum: usize = 0;
    while (n < 32) : (n += 1) {
        v1.push(n)?;
        sum += n;
    }
    expect_eq(sum, 496);
    sv.finishScoped();
    expect_eq(sv.capacity() >= 32, true);

    let v_taken = sv.take();
    let m: usize = 0;
    while (m < 2048) : (m += 1) {
        v_taken.push(m)?;
    }
    const v_peak = v_taken.capacity();
    sv.recycle(&v_taken);
    expect_eq(sv.capacity() < v_peak, true);

    // BriefExitMode & cleanup helper
    expect_eq(BriefExitMode.Enabled.isEnabled(), true);
    expect_eq(BriefExitMode.Disabled.isEnabled(), false);
    expect_eq(shouldSkipDropOnExit(BriefExitMode.Enabled), true);
    expect_eq(shouldSkipDropOnExit(BriefExitMode.Disabled), false);
    * = isBriefExitEnabled();

    let drops: usize = 0;
    runCleanupIfDisabled(BriefExitMode.Disabled, &drops, &incCounter);
    expect_eq(drops, 1);
    runCleanupIfDisabled(BriefExitMode.Enabled, &drops, &incCounter);
    expect_eq(drops, 1);
}

fn main()! {
    test("1. ast_visitor: words, refs, declared vars, patterns & walkModuleSummary (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runAstVisitorTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. caps: CSV, manifest JSON/FS walk, E0240/E0241/E0242 & 3-part diags (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runCapsTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. deadcode: strip comments/strings, decl parser, in-mem & FS scan (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runDeadcodeTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. dcp: full .d.cp emitter, types, classes, enums, filters (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runDcpTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. source_map: VLQ codec, v1 JSON, v3 SourceMap & trace demangler (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runSourceMapTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. scratch: ScratchString/ScratchVec reuse, spike shrink & BriefExitMode (0B leak)", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            runScratchTests(gpa.allocator()) catch unreachable;
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
