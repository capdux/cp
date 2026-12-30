// cpc_cp/src/sema/mod.cp
// Top-level Pure-CP Semantic Analyzer orchestrator (`analyzeModule` & `analyzeModuleWithAnalyzer`).
// 1:1 lossless port of `cpc/src/sema/mod.rs::Analyzer::analyze_module`:
//   Pass 0: Evaluate `@if`/`@cfg` conditional compilation & extract Zig block symbols
//   Pass 1: Top-level declaration, import, export, meta/dec/macro & const registration
//   Pass 2: Type-directed derive & custom macro expansion (`expandMacros`) + table refresh
//   Pass 3: Full semantic analysis (declarations, statements, expressions, types, safety & Strict-RAII)

import std from "std";
import { RaiiColError } from "cap:col";
import { Module } from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import { Analyzer } from "./state.cp";
import { expandMacros } from "./macros.cp";
import {
    registerTopLevelItems, refreshExpandedDeclarations, analyzeDecl,
    extractZigSymbolsFromStmt,
} from "./decl.cp";
import { analyzeStmt } from "./stmt_expr.cp";

fn extractModuleZigSymbols(az: *Analyzer, mod: &Module): RaiiColError!void {
    const count = mod.body.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const item_id = az.pool.extra_ids.items[(mod.body.start as usize) + i];
        switch (az.pool.getItem(item_id)) {
            .Stmt => |sid| extractZigSymbolsFromStmt(az, sid)?,
            else => {},
        }
    }
}

/// Runs the full multi-pass semantic analysis pipeline using an existing `Analyzer`
/// (allowing callers to pre-register imported declarations or inspect symbol tables afterwards).
/// Returns `true` if analysis completed with 0 errors, `false` otherwise.
pub fn analyzeModuleWithAnalyzer(az: *Analyzer, mod: *Module): RaiiColError!bool {
    // Pass 0: Conditional compilation (`@if` / `@cfg`) & top-level Zig block symbols
    az.evaluateCfgItems(mod)?;
    extractModuleZigSymbols(az, mod)?;

    // Pass 1: Register all top-level declarations, metas, decorators, macros, imports, exports & consts
    const reg_ok = registerTopLevelItems(az, mod)?;

    // Pass 2: Type-directed derive & custom macro expansion, then refresh symbol tables
    const macro_ok = expandMacros(az, mod)?;
    refreshExpandedDeclarations(az, mod)?;

    // Re-evaluate cfg items & zig block symbols generated/exposed after macro expansion
    az.evaluateCfgItems(mod)?;
    extractModuleZigSymbols(az, mod)?;

    // Pass 3: Full declaration, statement, expression, type, borrow & Strict-RAII analysis
    let body_ok = true;
    const count = mod.body.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const item_id = az.pool.extra_ids.items[(mod.body.start as usize) + i];
        switch (az.pool.getItem(item_id)) {
            .Decl => |did| {
                if (!analyzeDecl(az, did)?) body_ok = false;
            },
            .Stmt => |sid| {
                if (!analyzeStmt(az, sid)?) body_ok = false;
            },
            .Import, .Export => {},
        }
    }

    return reg_ok && macro_ok && body_ok && az.error_count == 0 && !az.diags.hasErrors();
}

/// Convenience one-shot entry point creating an `Analyzer`, running full semantic analysis
/// (including optional `strict_raii` E0230/E0231 enforcement), and automatically cleaning up
/// all analyzer memory via RAII `~init()`.
/// Returns `true` if the module has 0 semantic errors, `false` otherwise.
pub fn analyzeModule(
    alloc: std.mem.Allocator,
    source: []const u8,
    pool: *AstPool,
    module: *Module,
    diags: *DiagnosticBag,
    strict_raii: bool,
): RaiiColError!bool {
    let az = Analyzer.init(alloc, source, pool, diags)?;
    az.strict_raii = strict_raii;
    return analyzeModuleWithAnalyzer(&az, module);
}
