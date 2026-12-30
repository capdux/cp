// cpc_cp/test/testPhase2SemaCore.cp
// Comprehensive Phase 2 Batch 1 executable test suite covering:
//   - SemaTypePool & astTypeToSemaType (all primitives + compound types + formatting)
//   - Analyzer scope stack, ownership tracking, builtins, cfg filtering, AST registration, diagnostics
//   - coerce / coerce_ext (typesEq, canCoerce, isAssignable, &.{}, numeric/optional/error-union,
//     borrow tightening, trait bounds, generic substitution, pattern destructuring)
//   - macros (meta/dec/macro registration, attribute validation, @once/target/const checks,
//     class & enum derive expansion, memberwise init, custom macro substitution)
// Verified with std.heap.DebugAllocator(.{}) for 0-byte memory leaks!

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../src/span.cp";
import { tokenize } from "../src/lexer.cp";
import { activeLimits } from "../src/limits.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import { AstPool } from "../src/ast_pool.cp";
import {
    Module, Decl, Stmt, VarDeclKind, Expr, Lit, Pattern, IdRange,
} from "../src/ast.cp";
import { Parser } from "../src/parser/state.cp";
import { parseModuleWithRecovery } from "../src/parser/decl.cp";
import {
    SemaTypeId, SemaField, SemaTypePool,
    TY_U8, TY_I8, TY_U16, TY_I16, TY_I32, TY_U32, TY_I64, TY_U64,
    TY_USIZE, TY_F32, TY_F64, TY_BOOL, TY_STRING, TY_VOID, TY_ANY,
    TY_UNKNOWN, TY_CSTR, TY_AUTO, TY_NEVER,
} from "../src/sema/types.cp";
import {
    Analyzer, OwnershipState, SymbolKind, VarState,
} from "../src/sema/state.cp";
import {
    emitUndefinedSymbol, emitTypeMismatch, emitCannotMutateReadOnly,
    emitManualHeapAllocation, emitUnmanagedZigContainer,
} from "../src/sema/diag.cp";
import {
    isIntType, isFloatType, isNumericType, intFitsInType,
    isSafeWidening, isSubclass, checkTraitBound, resolveType,
    typesEq, canCoerce, isAssignable, formatSemaType, parseVectorType,
} from "../src/sema/coerce.cp";
import {
    substituteGenericType, analyzePattern,
} from "../src/sema/coerce_ext.cp";
import {
    isBuiltinAttribute, isConstExpr, registerMetaDef,
    registerDecDef, registerMacroDef, validateMetaItems, expandMacros,
} from "../src/sema/macros.cp";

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
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\" in \"{s}\"\n", .{ label, needle, haystack });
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

// ============================================================================
// 1. SemaTypePool & astTypeToSemaType Tests
// ============================================================================

fn testTypePoolAndAstLowering(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "pub fn sample(\n" ++
        "    a: []const u8,\n" ++
        "    b: [4]f32,\n" ++
        "    c: u32?,\n" ++
        "    d: *i32,\n" ++
        "    e: Map<string, i64>,\n" ++
        "    f: [:0]u8,\n" ++
        "): !string {\n" ++
        "    return \"ok\";\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    assertTrue(!diags.hasErrors(), "sample source parses cleanly");

    let az = Analyzer.init(alloc, src, &pool, &diags)?;

    // Check parsed function parameter & return types lowered through astTypeToSemaType
    const items = pool.getIdSlice(mod.body);
    assertTrue(items.len == 1, "1 top-level fn");
    let fn_id: u32 = NO_NODE;
    switch (pool.getItem(items[0])) {
        .Decl => |did| {
            switch (pool.getDecl(did)) {
                .Func => |fid| { fn_id = fid; },
                else => {},
            }
        },
        else => {},
    }
    assertTrue(fn_id != NO_NODE, "found FuncId");
    const f = pool.getFunc(fn_id);
    const pids = pool.getIdSlice(f.params);
    assertTrue(pids.len == 6, "6 params");

    const t_a = az.astTypeToSemaType(pool.getParam(pids[0]).ty)?;
    const t_b = az.astTypeToSemaType(pool.getParam(pids[1]).ty)?;
    const t_c = az.astTypeToSemaType(pool.getParam(pids[2]).ty)?;
    const t_d = az.astTypeToSemaType(pool.getParam(pids[3]).ty)?;
    const t_e = az.astTypeToSemaType(pool.getParam(pids[4]).ty)?;
    const t_f = az.astTypeToSemaType(pool.getParam(pids[5]).ty)?;
    const t_ret = az.astTypeToSemaType(f.return_type)?;

    let fmt = OwnedBytes.init(alloc);
    formatSemaType(&az, t_a, &fmt)?;
    assertStrEq(fmt.asSlice(), "&[]u8", "[]const u8 lowers to &[]u8");

    fmt.clear();
    formatSemaType(&az, t_b, &fmt)?;
    assertStrEq(fmt.asSlice(), "[4]f32", "[4]f32 format");

    fmt.clear();
    formatSemaType(&az, t_c, &fmt)?;
    assertStrEq(fmt.asSlice(), "u32?", "u32? format");
    assertTrue(az.ty_pool.unwrapOptional(t_c)? == TY_U32, "unwrapOptional(u32?) == u32");

    fmt.clear();
    formatSemaType(&az, t_d, &fmt)?;
    assertStrEq(fmt.asSlice(), "*i32", "*i32 format");
    assertTrue(az.ty_pool.stripBorrow(t_d) == TY_I32, "stripBorrow(*i32) == i32");

    fmt.clear();
    formatSemaType(&az, t_e, &fmt)?;
    assertStrEq(fmt.asSlice(), "Map<string, i64>", "Map<string, i64> format");

    fmt.clear();
    formatSemaType(&az, t_f, &fmt)?;
    assertStrEq(fmt.asSlice(), "[:0]u8", "[:0]u8 format");

    fmt.clear();
    formatSemaType(&az, t_ret, &fmt)?;
    assertStrEq(fmt.asSlice(), "!string", "!string format");

    // Verify GenericInstance & TypeParam formatting
    const t_param = az.ty_pool.mkTypeParam("T")?;
    const g_args: [1]SemaTypeId = [t_param];
    const g_inst = az.ty_pool.mkGenericInstance("ManagedVec", &g_args)?;
    fmt.clear();
    formatSemaType(&az, g_inst, &fmt)?;
    assertStrEq(fmt.asSlice(), "ManagedVec<T>", "GenericInstance format");
}

// ============================================================================
// 2. Analyzer Scope Stack, Builtins, Ownership, Cfg & Diagnostics Tests
// ============================================================================

fn testAnalyzerScopesBuiltinsAndDiags(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "const ENABLE_EXTRA: bool = true;\n" ++
        "@if (ENABLE_EXTRA) {\n" ++
        "    pub fn enabledFn(): i32 { return 1; }\n" ++
        "} else {\n" ++
        "    pub fn disabledFn(): i32 { return 0; }\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let mod = parseSource(alloc, src, &pool, &diags)?;
    assertTrue(!diags.hasErrors(), "cfg source parses cleanly");

    let az = Analyzer.init(alloc, src, &pool, &diags)?;

    // Verify builtins registered in prelude
    assertTrue(az.lookup("std") != null, "std builtin registered");
    assertTrue(az.lookup("builtin") != null, "builtin registered");
    assertTrue(az.lookup("@print") != null, "@print registered");
    assertTrue(az.lookup("@panic") != null, "@panic registered");
    assertTrue(az.lookup("spawn") != null, "spawn registered");
    assertTrue(az.lookup("join") != null, "join registered");
    assertTrue(az.lookup("drop") != null, "drop registered");
    assertTrue(az.classes.contains("Atomic"), "Atomic class registered");
    assertTrue(az.classes.contains("ManagedVec"), "ManagedVec RAII class registered");
    assertTrue(az.classes.contains("OwnedBytes"), "OwnedBytes RAII class registered");
    assertTrue(az.classes.contains("Error"), "Error class registered");
    assertTrue(az.classes.contains("RegExp"), "RegExp class registered");
    assertTrue(az.meta_defs.contains("reflect"), "@reflect meta registered");
    assertTrue(az.macro_defs.contains("Json"), "@Json derive macro registered");

    const mv_idx = az.classes.get("ManagedVec") orelse 9999;
    assertTrue(az.class_infos.items[mv_idx as usize].has_destructor, "ManagedVec marked as RAII");

    // Verify conditional compilation filtering
    az.evaluateCfgItems(&mod)?;
    const filtered_items = pool.getIdSlice(mod.body);
    assertTrue(filtered_items.len == 2, "const + enabledFn kept after @if filtering");

    // Lexical scopes, shadowing, const-int, known-length, ownership transitions
    az.define("counter", SymbolKind{
        Var: VarState{ ty: TY_I32, kind: VarDeclKind.Let, ownership: OwnershipState.Owned, is_mut: true },
    }, Span.empty())?;
    az.setConstInt("N", 16)?;
    az.setKnownLength("buf", 64)?;

    az.enterScope()?;
    assertTrue(az.currentScopeDepth() == 1, "scope depth 1");
    assertTrue(!az.isDefinedInCurrentScope("counter"), "outer var not in inner scope");
    az.define("counter", SymbolKind{
        Var: VarState{ ty: TY_U64, kind: VarDeclKind.Const, ownership: OwnershipState.Owned },
    }, Span.empty())?;
    assertTrue(az.isDefinedInCurrentScope("counter"), "shadowed var in inner scope");
    if (sym := az.lookup("counter")) {
        switch (sym) {
            .Var => |v| assertTrue(v.ty == TY_U64, "shadowed var resolves to u64"),
            else => assertTrue(false, "expected Var"),
        }
    }
    assertTrue(az.setVarOwnership("counter", OwnershipState.Moved), "mark moved succeeds");
    assertTrue(az.getVarOwnership("counter").? == OwnershipState.Moved, "ownership is Moved");
    az.setConstInt("N", 32)?;
    assertTrue(az.getConstInt("N").? == 32, "inner const int shadows outer");
    az.exitScope();

    assertTrue(az.currentScopeDepth() == 0, "scope depth back to 0");
    assertTrue(az.getConstInt("N").? == 16, "outer const int restored");
    assertTrue(az.getKnownLength("buf").? == 64, "known length preserved");
    az.clearKnownLength("buf");
    assertTrue(az.getKnownLength("buf") == null, "known length cleared");
    if (sym := az.lookup("counter")) {
        switch (sym) {
            .Var => |v| {
                assertTrue(v.ty == TY_I32, "outer var restored to i32");
                assertTrue(v.ownership == OwnershipState.Owned, "outer ownership untouched");
            },
            else => assertTrue(false, "expected Var"),
        }
    }

    // Verify AI-First diagnostics (E0206, E0207, E0130, E0230, E0231)
    let d_bag = DiagnosticBag.init(alloc);
    let az_d = Analyzer.init(alloc, src, &pool, &d_bag)?;
    emitUndefinedSymbol(&az_d, "println", Span.new(0, 7))?;
    emitTypeMismatch(&az_d, TY_I32, az_d.ty_pool.mkOptional(TY_I32)?, Span.new(0, 1))?;
    emitCannotMutateReadOnly(&az_d, "_", Span.new(0, 1))?;
    emitManualHeapAllocation(&az_d, "alloc", "dupe", Span.new(0, 5))?;
    emitUnmanagedZigContainer(&az_d, "std.ArrayListUnmanaged", Span.new(0, 5))?;
    assertTrue(d_bag.count() == 5, "5 semantic diagnostics emitted");
    assertStrEq(d_bag.items.items[0].codeText(d_bag.pool.asSlice()), "E0206", "E0206 code");
    assertContains(d_bag.items.items[0].suggestionText(d_bag.pool.asSlice()), "cap:io", "E0206 suggests cap:io");
    assertStrEq(d_bag.items.items[1].codeText(d_bag.pool.asSlice()), "E0207", "E0207 code");
    assertContains(d_bag.items.items[1].suggestionText(d_bag.pool.asSlice()), "??", "E0207 optional suggestion");
    assertStrEq(d_bag.items.items[2].codeText(d_bag.pool.asSlice()), "E0130", "E0130 code");
    assertStrEq(d_bag.items.items[3].codeText(d_bag.pool.asSlice()), "E0230", "E0230 code");
    assertStrEq(d_bag.items.items[4].codeText(d_bag.pool.asSlice()), "E0231", "E0231 code");
}

// ============================================================================
// 3. Coercion, Equality, Trait Bounds, Generic Substitution & Pattern Tests
// ============================================================================

fn testCoercionAndGenerics(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "pub trait Printable {\n" ++
        "    fn printIt();\n" ++
        "}\n" ++
        "pub class Animal {\n" ++
        "    pub name: string,\n" ++
        "}\n" ++
        "pub class Dog extends Animal implements Printable {\n" ++
        "    pub age: i32,\n" ++
        "    pub fn printIt() {}\n" ++
        "}\n" ++
        "pub class BrokenDog {\n" ++
        "    pub age: i32,\n" ++
        "}\n" ++
        "pub type ByteSlice = []const u8;\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseSource(alloc, src, &pool, &diags)?;
    assertNoDiags(alloc, &diags, src, "hierarchy")?;

    let az = Analyzer.init(alloc, src, &pool, &diags)?;
    const items = pool.getIdSlice(mod.body);
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        switch (pool.getItem(items[i])) {
            .Decl => |did| { az.registerImportedDecl(did)?; },
            else => {},
        }
    }

    // Numeric classification & safe widening
    assertTrue(isIntType(&az, TY_U8) && isIntType(&az, TY_I64), "int types");
    assertTrue(isFloatType(&az, TY_F32) && isFloatType(&az, TY_F64), "float types");
    assertTrue(isNumericType(&az, TY_U32) && !isNumericType(&az, TY_STRING), "numeric types");
    assertTrue(isSafeWidening(&az, TY_U64, TY_U8), "u8 -> u64 widening");
    assertTrue(isSafeWidening(&az, TY_F64, TY_I32), "i32 -> f64 widening");
    assertTrue(isSafeWidening(&az, TY_F64, TY_F32), "f32 -> f64 widening");
    assertTrue(!isSafeWidening(&az, TY_U8, TY_U64), "u64 -/-> u8 narrowing rejected");
    assertTrue(!isSafeWidening(&az, TY_U32, TY_I32), "i32 -/-> u32 signed-to-unsigned rejected");

    // Int literal fitting (including arbitrary width u7/i12)
    assertTrue(intFitsInType(&az, 255, TY_U8), "255 fits u8");
    assertTrue(!intFitsInType(&az, 256, TY_U8), "256 does not fit u8");
    assertTrue(intFitsInType(&az, -128, TY_I8), "-128 fits i8");
    assertTrue(!intFitsInType(&az, -129, TY_I8), "-129 does not fit i8");
    const u7_ty = az.ty_pool.mkRef("u7")?;
    assertTrue(intFitsInType(&az, 127, u7_ty), "127 fits u7");
    assertTrue(!intFitsInType(&az, 128, u7_ty), "128 does not fit u7");

    // Literal expression coercion
    const lit42 = pool.pushExpr(Expr{ Lit: Lit{ Int: 42 } })?;
    const lit300 = pool.pushExpr(Expr{ Lit: Lit{ Int: 300 } })?;
    assertTrue(canCoerce(&az, TY_U8, TY_I32, lit42), "literal 42 coerces to u8");
    assertTrue(!canCoerce(&az, TY_U8, TY_I32, lit300), "literal 300 does not coerce to u8");

    // Optional & ErrorUnion lifting
    const opt_i32 = az.ty_pool.mkOptional(TY_I32)?;
    const opt_unk = az.ty_pool.mkOptional(TY_UNKNOWN)?;
    const err_i32 = az.ty_pool.mkErrorUnion(TY_I32)?;
    assertTrue(canCoerce(&az, opt_i32, TY_I32, NO_NODE), "i32 -> i32?");
    assertTrue(canCoerce(&az, opt_i32, opt_unk, NO_NODE), "null -> i32?");
    assertTrue(!canCoerce(&az, TY_I32, opt_i32, NO_NODE), "i32? -/-> i32");
    assertTrue(canCoerce(&az, err_i32, TY_I32, NO_NODE), "i32 -> !i32");
    assertTrue(!canCoerce(&az, TY_I32, err_i32, NO_NODE), "!i32 -/-> i32");

    // `&.{}` empty object -> `[]const u8`, `[]u8`, `string`, `[0]u8` (and NOT `[4]u8`)
    const empty_obj = az.ty_pool.mkObject(&.{})?;
    const borrow_empty_obj = az.ty_pool.mkBorrow(empty_obj, false)?;
    const slice_u8 = az.ty_pool.mkSlice(TY_U8)?;
    const const_slice_u8 = az.ty_pool.mkBorrow(slice_u8, false)?;
    const slice_i32 = az.ty_pool.mkSlice(TY_I32)?;
    const const_slice_i32 = az.ty_pool.mkBorrow(slice_i32, false)?;
    const fixed0_u8 = az.ty_pool.mkFixedArrayLit(TY_U8, 0)?;
    const fixed4_u8 = az.ty_pool.mkFixedArrayLit(TY_U8, 4)?;
    assertTrue(canCoerce(&az, const_slice_u8, borrow_empty_obj, NO_NODE), "&.{} -> []const u8");
    assertTrue(canCoerce(&az, slice_u8, borrow_empty_obj, NO_NODE), "&.{} -> []u8");
    assertTrue(canCoerce(&az, const_slice_i32, borrow_empty_obj, NO_NODE), "&.{} -> []const i32");
    assertTrue(canCoerce(&az, TY_STRING, borrow_empty_obj, NO_NODE), "&.{} -> string");
    assertTrue(canCoerce(&az, fixed0_u8, borrow_empty_obj, NO_NODE), "&.{} -> [0]u8");
    assertTrue(!canCoerce(&az, fixed4_u8, borrow_empty_obj, NO_NODE), "&.{} -/-> [4]u8");

    // Type alias resolution & typesEq
    const bs_ref = az.ty_pool.mkRef("ByteSlice")?;
    assertTrue(resolveType(&az, bs_ref) != bs_ref, "ByteSlice resolves");
    assertTrue(typesEq(&az, bs_ref, TY_STRING), "ByteSlice == string");
    assertTrue(isAssignable(&az, bs_ref, borrow_empty_obj, NO_NODE), "&.{} assignable to ByteSlice");

    // Borrow tightening (*T -> &T ok, &T -> *T rejected)
    const mut_i32 = az.ty_pool.mkBorrow(TY_I32, true)?;
    const ref_i32 = az.ty_pool.mkBorrow(TY_I32, false)?;
    assertTrue(canCoerce(&az, ref_i32, mut_i32, NO_NODE), "*i32 -> &i32 tightening");
    assertTrue(!canCoerce(&az, mut_i32, ref_i32, NO_NODE), "&i32 -/-> *i32 rejected");

    // Wildcards & Never
    assertTrue(canCoerce(&az, TY_ANY, TY_STRING, NO_NODE), "string -> any");
    assertTrue(canCoerce(&az, TY_I32, TY_AUTO, NO_NODE), "auto -> i32");
    assertTrue(canCoerce(&az, TY_STRING, TY_NEVER, NO_NODE), "never -> string");

    // Subclass, BoxDyn & Trait Bounds
    assertTrue(isSubclass(&az, "Dog", "Animal"), "Dog extends Animal");
    assertTrue(!isSubclass(&az, "Animal", "Dog"), "Animal is not subclass of Dog");
    const dog_ty = az.ty_pool.mkRef("Dog")?;
    const animal_ty = az.ty_pool.mkRef("Animal")?;
    const broken_ty = az.ty_pool.mkRef("BrokenDog")?;
    const dyn_printable = az.ty_pool.mkBoxDyn("Printable")?;
    assertTrue(canCoerce(&az, animal_ty, dog_ty, NO_NODE), "Dog -> Animal coercion");
    assertTrue(canCoerce(&az, dyn_printable, dog_ty, NO_NODE), "Dog -> Box<dyn Printable>");
    assertTrue(checkTraitBound(&az, TY_I32, "Comparable", Span.empty())?, "i32 satisfies Comparable");
    assertTrue(checkTraitBound(&az, dog_ty, "Printable", Span.empty())?, "Dog satisfies Printable");
    assertTrue(!checkTraitBound(&az, broken_ty, "Printable", Span.empty())?, "BrokenDog fails Printable with E0301");
    assertTrue(diags.hasErrors(), "E0301 emitted on missing trait method");

    // @Vector parsing & coercion
    const v_parsed = parseVectorType("@Vector(4, f32)").?;
    assertTrue(v_parsed.len == 4 && v_parsed.elem == TY_F32, "parseVectorType @Vector(4, f32)");
    const vec4_f32 = az.ty_pool.mkRef("@Vector(4, f32)")?;
    const vec4_f64 = az.ty_pool.mkRef("@Vector(4, f64)")?;
    assertTrue(canCoerce(&az, vec4_f64, vec4_f32, NO_NODE), "@Vector(4, f32) -> @Vector(4, f64)");

    // Generic type substitution
    const tp_k = az.ty_pool.mkTypeParam("K")?;
    const tp_v = az.ty_pool.mkTypeParam("V")?;
    const opt_v = az.ty_pool.mkOptional(tp_v)?;
    const map_kv = az.ty_pool.mkMap(tp_k, opt_v)?;
    const pnames: [2]([]const u8) = [ "K", "V" ];
    const pargs: [2]SemaTypeId = [ TY_STRING, TY_I64 ];
    const inst_map = substituteGenericType(&az, map_kv, &pnames, &pargs)?;
    let fmt = OwnedBytes.init(alloc);
    formatSemaType(&az, inst_map, &fmt)?;
    assertStrEq(fmt.asSlice(), "Map<string, i64?>", "generic substitution Map<K, V?> -> Map<string, i64?>");

    // Pattern destructuring
    az.enterScope()?;
    const p_x = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "px")? })?;
    const p_y = pool.pushPattern(Pattern{ Ident: pool.makeIdent(Span.empty(), "py")? })?;
    const p_pair: [2]u32 = [ p_x, p_y ];
    const tup_pat = pool.pushPattern(Pattern{ Tuple: pool.pushIdList(&p_pair)? })?;
    const t_pair: [2]SemaTypeId = [ TY_I32, TY_STRING ];
    const tup_ty = az.ty_pool.mkTuple(&t_pair)?;
    assertTrue(analyzePattern(&az, tup_pat, tup_ty, VarDeclKind.Const)?, "tuple pattern destructuring succeeds");
    assertTrue(az.lookup("px") != null && az.lookup("py") != null, "px and py bound in scope");
    az.exitScope();
}

// ============================================================================
// 4. Macros, Meta Registration, Attribute Validation & Derive Expansion Tests
// ============================================================================

fn testMacrosAndAttributes(alloc: std.mem.Allocator): RaiiColError!void {
    assertTrue(isBuiltinAttribute("c"), "@c builtin attr");
    assertTrue(isBuiltinAttribute("packed"), "@packed builtin attr");
    assertTrue(isBuiltinAttribute("arena"), "@arena builtin attr");
    assertTrue(isBuiltinAttribute("workers"), "@workers builtin attr");
    assertTrue(isBuiltinAttribute("comptime"), "@comptime builtin attr");
    assertTrue(isBuiltinAttribute("inline"), "@inline builtin attr");
    assertTrue(isBuiltinAttribute("export"), "@export builtin attr");
    assertTrue(!isBuiltinAttribute("nonexistent_attr_xyz"), "unknown attr rejected");

    const src =
        "@target(Class)\n" ++
        "@once\n" ++
        "meta Entity(name: string);\n" ++
        "\n" ++
        "@Entity(\"users\")\n" ++
        "@Json\n" ++
        "@Table(\"user_tbl\")\n" ++
        "@Clone\n" ++
        "@Comparable\n" ++
        "@Hash\n" ++
        "@Debug\n" ++
        "@Default\n" ++
        "pub class User {\n" ++
        "    pub id: u64,\n" ++
        "    pub name: string,\n" ++
        "    @json_ignore\n" ++
        "    secret: string,\n" ++
        "}\n" ++
        "\n" ++
        "@Clone\n" ++
        "@Comparable\n" ++
        "@Hash\n" ++
        "@Debug\n" ++
        "@Default\n" ++
        "@Json\n" ++
        "pub enum Color {\n" ++
        "    Red,\n" ++
        "    Green,\n" ++
        "    Blue,\n" ++
        "}\n";

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let mod = parseSource(alloc, src, &pool, &diags)?;
    assertNoDiags(alloc, &diags, src, "macro_test")?;

    let az = Analyzer.init(alloc, src, &pool, &diags)?;

    // Register meta / class / enum declarations
    const items = pool.getIdSlice(mod.body);
    let user_cid: u32 = NO_NODE;
    let color_eid: u32 = NO_NODE;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        switch (pool.getItem(items[i])) {
            .Decl => |did| {
                switch (pool.getDecl(did)) {
                    .Meta => |mid| {
                        assertTrue(registerMetaDef(&az, pool.getMetaDef(mid))?, "register @Entity meta");
                    },
                    .Class => |cid| {
                        user_cid = cid;
                        * = az.registerClassFromAst(cid)?;
                    },
                    .Enum => |eid| {
                        color_eid = eid;
                        * = az.registerEnumFromAst(eid)?;
                    },
                    .Dec => |dcid| { registerDecDef(&az, dcid)?; },
                    .Macro => |mcid| { registerMacroDef(&az, mcid)?; },
                    else => {},
                }
            },
            else => {},
        }
    }
    assertTrue(user_cid != NO_NODE && color_eid != NO_NODE, "User class and Color enum found");
    assertTrue(az.meta_defs.contains("Entity"), "Entity meta registered");

    // Validate attributes on User class (valid!)
    const user_cls = pool.getClass(user_cid);
    assertTrue(validateMetaItems(&az, user_cls.meta, "class")?, "User attributes valid on class");
    // Validate same attributes against invalid target "function" -> must fail!
    assertTrue(!validateMetaItems(&az, user_cls.meta, "function")?, "@Entity/@Json rejected on function");
    assertTrue(diags.hasErrors(), "invalid target emitted diagnostic");

    // Clear diagnostics and expand all macros on the module
    diags.clear();
    assertTrue(expandMacros(&az, &mod)?, "expandMacros succeeded");
    assertTrue(!diags.hasErrors(), "0 diagnostics during expandMacros");

    // Verify all derived methods on User (memberwise init + Json + Table + Clone + Comparable + Hash + Debug + Default)
    const exp_user = pool.getClass(user_cid);
    const u_mids = pool.getIdSlice(exp_user.methods);
    assertTrue(u_mids.len >= 9, "User has >= 9 synthesized methods");

    let expected_user: [10]([]const u8) = [
        "init", "toJson", "getTableName", "clone", "eq", "cmp", "hash", "toString", "fmt_debug", "default",
    ];
    let ui: usize = 0;
    while (ui < expected_user.len) : (ui += 1) {
        let found = false;
        let mj: usize = 0;
        while (mj < u_mids.len) : (mj += 1) {
            if (std.mem.eql(u8, pool.identText(src, pool.getFunc(u_mids[mj]).ident), expected_user[ui])) {
                found = true;
                break;
            }
        }
        assertTrue(found, expected_user[ui]);
    }

    // Verify all derived methods on Color enum
    const exp_color = pool.getEnum(color_eid);
    const c_mids = pool.getIdSlice(exp_color.methods);
    assertTrue(c_mids.len >= 7, "Color enum has >= 7 synthesized methods");

    // Verify isConstExpr positive & negative cases
    const const_lit = pool.pushExpr(Expr{ Lit: Lit{ Int: 7 } })?;
    const nonconst_call = pool.pushExpr(Expr{
        Call: .{ span: Span.empty(), callee: const_lit, args: IdRange.empty() },
    })?;
    assertTrue(isConstExpr(&pool, const_lit), "int literal is const expr");
    assertTrue(!isConstExpr(&pool, nonconst_call), "call expr is not const expr");

    // Test duplicate @once rejection
    const dup_src =
        "@reflect\n" ++
        "@reflect\n" ++
        "pub struct DupReflect { pub x: i32 }\n";
    let pool2 = AstPool.init(alloc);
    let diags2 = DiagnosticBag.init(alloc);
    const mod2 = parseSource(alloc, dup_src, &pool2, &diags2)?;
    assertTrue(!diags2.hasErrors(), "dup_src parses cleanly");
    let az2 = Analyzer.init(alloc, dup_src, &pool2, &diags2)?;
    const items2 = pool2.getIdSlice(mod2.body);
    switch (pool2.getItem(items2[0])) {
        .Decl => |did| {
            switch (pool2.getDecl(did)) {
                .Class => |cid| {
                    assertTrue(!validateMetaItems(&az2, pool2.getClass(cid).meta, "struct")?, "duplicate @reflect rejected");
                    assertTrue(diags2.hasErrors(), "duplicate @once emitted diagnostic");
                },
                else => assertTrue(false, "expected Class"),
            }
        },
        else => assertTrue(false, "expected Decl"),
    }
}

pub fn main()! {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    testTypePoolAndAstLowering(alloc)?;
    testAnalyzerScopesBuiltinsAndDiags(alloc)?;
    testCoercionAndGenerics(alloc)?;
    testMacrosAndAttributes(alloc)?;

    const leak_status = dba.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator zero memory leaks");
    std.debug.print("PASS: cpc_cp Phase 2 Batch 1 (sema types/state/diag/coerce/macros) — 0 leaks!\n", .{});
}
