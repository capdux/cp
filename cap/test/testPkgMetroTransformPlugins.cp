import {
    ValueKind,
    ConstValue,
    ExprKind,
    ObjectProp,
    Expr,
    StmtKind,
    ImportSpec,
    ExportSpec,
    DestructProp,
    Stmt,
    Program,
    allocExpr,
    allocStmt,
    makeIdentifier,
    makeStringLiteral,
    makeBoolLiteral,
    makeNumberLiteral,
    makeMember,
    makeCall,
    renderProgram,
    constantFoldingPlugin,
    InlinePluginOptions,
    inlinePlugin,
    ImportExportOptions,
    importExportPlugin,
    InlineRequiresOptions,
    inlineRequiresPlugin,
    DefineParam,
    addParamsToDefineCall,
    NormalizePseudoGlobalsOptions,
    normalizePseudoGlobals,
    getTransformPluginCacheKeyFiles,
} from "../../packages/metro-transform-plugins/src/index.cp";
const std = @import("std");

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    // 1. addParamsToDefineCall
    const define_params: [4]DefineParam = [
        DefineParam.integer(42),
        DefineParam.rawJson("[1,2]"),
        DefineParam.undef(),
        DefineParam.str("app.js"),
    ];
    const define_out = try addParamsToDefineCall(
        allocator,
        "__d(function() { console.log(1); })",
        define_params[0..],
    );
    try std.testing.expectEqualStrings(
        "__d(function() { console.log(1); },42,[1,2],undefined,\"app.js\")",
        define_out,
    );

    // 2. normalizePseudoGlobals
    let norm_prog = Program.init();
    const pseudo_list: [7][]const u8 = [
        "global",
        "_$$_REQUIRE",
        "_$$_IMPORT_DEFAULT",
        "_$$_IMPORT_ALL",
        "module",
        "exports",
        "_dependencyMap",
    ];
    try norm_prog.define_params.appendSlice(allocator, pseudo_list[0..]);
    const renamed = try normalizePseudoGlobals(allocator, &norm_prog, NormalizePseudoGlobalsOptions{});
    try std.testing.expectEqual(@as(usize, 7), renamed.len);
    try std.testing.expectEqualStrings("g", renamed[0]);
    try std.testing.expectEqualStrings("r", renamed[1]);
    try std.testing.expectEqualStrings("i", renamed[2]);
    try std.testing.expectEqualStrings("a", renamed[3]);
    try std.testing.expectEqualStrings("m", renamed[4]);
    try std.testing.expectEqualStrings("e", renamed[5]);
    try std.testing.expectEqualStrings("d", renamed[6]);

    // 3. inlinePlugin (__DEV__, process.env.NODE_ENV, Platform.OS, Platform.select) + constantFoldingPlugin
    let inline_prog = Program.init();
    const dev_id = try makeIdentifier(allocator, "__DEV__");
    const cons_arr: [1]*Stmt = [try allocStmt(allocator, Stmt{ kind: StmtKind.RawStmt, raw_code: "debugOnly();" })];
    const alt_arr: [1]*Stmt = [try allocStmt(allocator, Stmt{ kind: StmtKind.RawStmt, raw_code: "prodOnly();" })];
    const dev_if = try allocStmt(allocator, Stmt{
        kind: StmtKind.IfStmt,
        test_expr: dev_id,
        consequent_stmts: try allocator.dupe(*Stmt, cons_arr[0..]),
        alternate_stmts: try allocator.dupe(*Stmt, alt_arr[0..]),
    });
    try inline_prog.body.append(allocator, dev_if);

    const plat_os = try makeMember(
        allocator,
        try makeIdentifier(allocator, "Platform"),
        try makeIdentifier(allocator, "OS"),
        false,
    );
    const os_eq = try allocExpr(allocator, Expr{
        kind: ExprKind.Binary,
        op: "===",
        left: plat_os,
        right: try makeStringLiteral(allocator, "ios"),
    });
    try inline_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.VarDecl,
        var_kind: "const",
        id: "isIOS",
        init_expr: os_eq,
    }));

    const props_arr: [3]ObjectProp = [
        ObjectProp{ key: "ios", value: try makeNumberLiteral(allocator, 1.0) },
        ObjectProp{ key: "android", value: try makeNumberLiteral(allocator, 2.0) },
        ObjectProp{ key: "default", value: try makeNumberLiteral(allocator, 3.0) },
    ];
    const select_obj = try allocExpr(allocator, Expr{
        kind: ExprKind.Object,
        props: try allocator.dupe(ObjectProp, props_arr[0..]),
    });
    const select_args: [1]*Expr = [select_obj];
    const select_call = try makeCall(
        allocator,
        try makeMember(
            allocator,
            try makeIdentifier(allocator, "Platform"),
            try makeIdentifier(allocator, "select"),
            false,
        ),
        try allocator.dupe(*Expr, select_args[0..]),
    );
    try inline_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.VarDecl,
        var_kind: "const",
        id: "val",
        init_expr: select_call,
    }));

    // Unused function should be stripped by constantFoldingPlugin
    try inline_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.FuncDecl,
        id: "deadHelper",
    }));

    const inline_stats = try inlinePlugin(allocator, &inline_prog, InlinePluginOptions{
        dev: false,
        inline_platform: true,
        platform: "ios",
    });
    try std.testing.expectEqual(@as(usize, 1), inline_stats.dev_inlined);
    try std.testing.expectEqual(@as(usize, 1), inline_stats.platform_os_inlined);
    try std.testing.expectEqual(@as(usize, 1), inline_stats.platform_select_inlined);

    const fold_stats = try constantFoldingPlugin(allocator, &inline_prog);
    try std.testing.expect(fold_stats.branches_stripped >= 1);
    try std.testing.expect(fold_stats.expressions_folded >= 1);
    try std.testing.expectEqual(@as(usize, 1), fold_stats.functions_removed);

    const rendered_inline = try renderProgram(allocator, &inline_prog);
    try std.testing.expect(std.mem.indexOf(u8, rendered_inline, "prodOnly();") != null);
    try std.testing.expect(std.mem.indexOf(u8, rendered_inline, "debugOnly();") == null);
    try std.testing.expect(std.mem.indexOf(u8, rendered_inline, "const isIOS = true;") != null);
    try std.testing.expect(std.mem.indexOf(u8, rendered_inline, "const val = 1;") != null);

    // 4. importExportPlugin
    let ie_prog = Program.init();
    const imp_specs: [1]ImportSpec = [ImportSpec{ local: "Foo", imported: "default", is_default: true }];
    try ie_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.ImportDecl,
        source: "./foo",
        import_specs: try allocator.dupe(ImportSpec, imp_specs[0..]),
    }));
    try ie_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.ExportDefault,
        id: "Bar",
        init_expr: try makeNumberLiteral(allocator, 99.0),
    }));
    const ie_res = try importExportPlugin(allocator, &ie_prog, ImportExportOptions{});
    try std.testing.expect(ie_res.is_es_module);
    try std.testing.expectEqual(@as(usize, 1), ie_res.imports_lowered);
    const rendered_ie = try renderProgram(allocator, &ie_prog);
    try std.testing.expect(std.mem.indexOf(u8, rendered_ie, "__esModule") != null);
    try std.testing.expect(std.mem.indexOf(u8, rendered_ie, "_$$_IMPORT_DEFAULT(\"./foo\")") != null);
    try std.testing.expect(std.mem.indexOf(u8, rendered_ie, "exports.default = Bar;") != null);

    // 5. inlineRequiresPlugin (with memoizeCalls)
    let ir_prog = Program.init();
    const req_args: [1]*Expr = [try makeStringLiteral(allocator, "heavy-mod")];
    const req_call = try makeCall(
        allocator,
        try makeIdentifier(allocator, "require"),
        try allocator.dupe(*Expr, req_args[0..]),
    );
    try ir_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.VarDecl,
        var_kind: "var",
        id: "Heavy",
        init_expr: req_call,
    }));
    const empty_args = try allocator.alloc(*Expr, 0);
    try ir_prog.body.append(allocator, try allocStmt(allocator, Stmt{
        kind: StmtKind.ExprStmt,
        expr: try makeCall(
            allocator,
            try makeMember(allocator, try makeIdentifier(allocator, "Heavy"), try makeIdentifier(allocator, "run"), false),
            empty_args,
        ),
    }));
    const ir_stats = try inlineRequiresPlugin(allocator, &ir_prog, InlineRequiresOptions{ memoize_calls: true });
    try std.testing.expectEqual(@as(usize, 1), ir_stats.declarations_inlined);
    try std.testing.expectEqual(@as(usize, 1), ir_stats.references_replaced);
    try std.testing.expectEqual(@as(usize, 1), ir_stats.memo_vars_created);
    const rendered_ir = try renderProgram(allocator, &ir_prog);
    try std.testing.expect(std.mem.indexOf(u8, rendered_ir, "require(\"heavy-mod\")") != null);

    // 6. getTransformPluginCacheKeyFiles
    try std.testing.expectEqual(@as(usize, 6), getTransformPluginCacheKeyFiles().len);

    std.debug.print("testPkgMetroTransformPlugins PASS\n", .{});
}
