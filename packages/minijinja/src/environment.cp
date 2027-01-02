// Central MiniJinja `Environment` managing templates, loaders, syntax, whitespace config,
// auto-escaping, undefined behavior, fuel limits, globals, custom filters/tests/functions.
// Ported from `minijinja@3.1.0/src/environment.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result, UnitResult } from "./error.cp";
import { SyntaxConfig, WhitespaceConfig } from "./syntax.cp";
import { AutoEscape, UndefinedBehavior } from "./utils.cp";
import { Value } from "./value/value_core.cp";
import { parseTemplateSource } from "./compiler/parser.cp";
import { compileAstToInstructions } from "./compiler/codegen.cp";
import { FilterRegistry, CustomFilterFn } from "./filters_format.cp";
import { TestRegistry, CustomTestFn } from "./tests.cp";
import { FunctionRegistry, CustomFunctionFn } from "./functions.cp";
import { AutoEscapeCallback, defaultAutoEscapeCallback, callAutoEscape, DEFAULT_RECURSION_LIMIT } from "./defaults.cp";
import { LoaderFn, callLoader } from "./loader.cp";
import { CompiledExpression } from "./expression.cp";
import { LocalBinding } from "./vm/vm_context.cp";
import { TemplateStore } from "./vm/vm_state.cp";
import { Template } from "./template.cp";

/// Central MiniJinja template environment.
/// Holds registered templates, custom filters/tests/functions, global variables,
/// syntax configuration, whitespace settings, auto-escape callback, fuel limit,
/// and undefined behavior.
/// Mirrors `minijinja::Environment`.
pub struct Environment {
    alloc: std.mem.Allocator,
    templates: TemplateStore = TemplateStore.init(),
    filters: FilterRegistry = FilterRegistry.init(),
    tests: TestRegistry = TestRegistry.init(),
    functions: FunctionRegistry = FunctionRegistry.init(),
    globals: ManagedVec<LocalBinding>,
    syntax: SyntaxConfig = SyntaxConfig.default(),
    ws_config: WhitespaceConfig = WhitespaceConfig.default(),
    auto_escape_cb: AutoEscapeCallback = defaultAutoEscapeCallback,
    undef_behavior: UndefinedBehavior = UndefinedBehavior.Lenient,
    fuel_limit: u64? = null,
    recursion_limit: usize = DEFAULT_RECURSION_LIMIT,
    debug_enabled: bool = true,
    loader_fn: LoaderFn? = null,

    /// Creates a new `Environment` with default Jinja2 settings.
    pub static fn init(alloc: std.mem.Allocator): Environment {
        return Environment{
            alloc: alloc,
            templates: TemplateStore.init(),
            filters: FilterRegistry.init(),
            tests: TestRegistry.init(),
            functions: FunctionRegistry.init(),
            globals: ManagedVec<LocalBinding>.init(alloc),
            syntax: SyntaxConfig.default(),
            ws_config: WhitespaceConfig.default(),
            auto_escape_cb: defaultAutoEscapeCallback,
            undef_behavior: UndefinedBehavior.Lenient,
            fuel_limit: null,
            recursion_limit: DEFAULT_RECURSION_LIMIT,
            debug_enabled: true,
            loader_fn: null,
        };
    }

    // =========================================================================
    // Configuration setters & getters
    // =========================================================================

    pub fn setSyntax(*_, syntax_cfg: SyntaxConfig): UnitResult {
        if (err := syntax_cfg.validate()) {
            return UnitResult.err(err);
        }
        _.syntax.deinit(_.alloc);
        const cloned = syntax_cfg.clone(_.alloc) catch {
            return UnitResult.err(MjError.new(ErrorKind.InternalError, "out of memory"));
        };
        _.syntax = cloned;
        return UnitResult.ok();
    }

    pub fn syntaxConfig(): SyntaxConfig {
        return _.syntax;
    }

    pub fn setTrimBlocks(*_, yes: bool) {
        _.ws_config.trim_blocks = yes;
    }

    pub fn trimBlocks(): bool {
        return _.ws_config.trim_blocks;
    }

    pub fn setLstripBlocks(*_, yes: bool) {
        _.ws_config.lstrip_blocks = yes;
    }

    pub fn lstripBlocks(): bool {
        return _.ws_config.lstrip_blocks;
    }

    pub fn setKeepTrailingNewline(*_, yes: bool) {
        _.ws_config.keep_trailing_newline = yes;
    }

    pub fn keepTrailingNewline(): bool {
        return _.ws_config.keep_trailing_newline;
    }

    pub fn setAutoEscapeCallback(*_, cb: AutoEscapeCallback) {
        _.auto_escape_cb = cb;
    }

    pub fn setUndefinedBehavior(*_, beh: UndefinedBehavior) {
        _.undef_behavior = beh;
    }

    pub fn undefinedBehavior(): UndefinedBehavior {
        return _.undef_behavior;
    }

    pub fn setFuel(*_, fuel_opt: u64?) {
        _.fuel_limit = fuel_opt;
    }

    pub fn fuel(): u64? {
        return _.fuel_limit;
    }

    pub fn setRecursionLimit(*_, limit: usize) {
        _.recursion_limit = limit;
    }

    pub fn recursionLimit(): usize {
        return _.recursion_limit;
    }

    pub fn setDebug(*_, enabled: bool) {
        _.debug_enabled = enabled;
    }

    pub fn debug(): bool {
        return _.debug_enabled;
    }

    pub fn setLoader(*_, loader: LoaderFn) {
        _.loader_fn = loader;
    }

    // =========================================================================
    // Custom Filters, Tests, Functions, and Globals
    // =========================================================================

    pub fn addFilter(*_, flt_name: []const u8, func: CustomFilterFn)! {
        _.filters.add(_.alloc, flt_name, func)?;
    }

    pub fn addTest(*_, test_name: []const u8, func: CustomTestFn)! {
        _.tests.add(_.alloc, test_name, func)?;
    }

    pub fn addFunction(*_, fn_name: []const u8, func: CustomFunctionFn)! {
        _.functions.add(_.alloc, fn_name, func)?;
    }

    pub fn addGlobal(*_, var_name: []const u8, val: Value)! {
        let i: usize = 0;
        while (i < _.globals.items.len) : (i += 1) {
            if (bytesEq(_.globals.items[i].name, var_name)) {
                _.globals.items[i].val.deinit(_.alloc);
                _.globals.items[i].val = val;
                return;
            }
        }
        const dup = unsafe { _.alloc.dupe(u8, var_name) }?;
        _.globals.push(LocalBinding{
            name: dup,
            name_owned: true,
            val: val,
        }) catch e => {
            unsafe { _.alloc.free(dup); }
            return e;
        };
    }

    pub fn removeGlobal(*_, var_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.globals.items.len) : (i += 1) {
            if (bytesEq(_.globals.items[i].name, var_name)) {
                if (_.globals.items[i].name_owned) unsafe { _.alloc.free(_.globals.items[i].name); }
                _.globals.items[i].val.deinit(_.alloc);
                * = _.globals.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    // =========================================================================
    // Template Registration & Retrieval
    // =========================================================================

    /// Compiles and registers a template under `tpl_name`.
    pub fn addTemplate(*_, tpl_name: []const u8, tpl_source: []const u8): UnitResult {
        const ast_res = parseTemplateSource(_.alloc, tpl_source, _.syntax, _.ws_config);
        if (ast_res.isErr()) {
            let err = ast_res.unwrapErr();
            err.setFilenameAndLineOwned(_.alloc, tpl_name, err.lineno) catch {};
            return UnitResult.err(err);
        }
        let arena = ast_res.unwrap();
        defer arena.deinit(_.alloc);

        const ins_res = compileAstToInstructions(_.alloc, &arena, tpl_name, tpl_source);
        if (ins_res.isErr()) {
            let err = ins_res.unwrapErr();
            err.setFilenameAndLineOwned(_.alloc, tpl_name, err.lineno) catch {};
            return UnitResult.err(err);
        }
        _.templates.put(_.alloc, tpl_name, tpl_source, ins_res.unwrap()) catch {
            return UnitResult.err(MjError.new(ErrorKind.InternalError, "out of memory"));
        };
        return UnitResult.ok();
    }

    /// Removes a template by name.
    pub fn removeTemplate(*_, tpl_name: []const u8): bool {
        return _.templates.remove(_.alloc, tpl_name);
    }

    /// Clears all registered templates.
    pub fn clearTemplates(*_) {
        _.templates.clear(_.alloc);
    }

    /// Returns the number of registered templates.
    pub fn templateCount(): usize {
        return _.templates.len();
    }

    /// Retrieves a compiled `Template` by name (invoking `loader_fn` lazily if configured).
    pub fn getTemplate(*_, tpl_name: []const u8): Result(Template) {
        let idx_opt = _.templates.findIndex(tpl_name);
        if (idx_opt == null) {
            if (ldr := _.loader_fn) {
                const load_res = callLoader(ldr, _.alloc, tpl_name);
                if (load_res.isErr()) return Result(Template){ .Err = load_res.unwrapErr() };
                if (src := load_res.unwrap()) {
                    defer { unsafe { _.alloc.free(src); } }
                    const add_res = _.addTemplate(tpl_name, src);
                    if (add_res.isErr()) return Result(Template){ .Err = add_res.unwrapErr() };
                    idx_opt = _.templates.findIndex(tpl_name);
                }
            }
        }
        if (idx_opt == null) {
            const err = MjError.templateNotFound(_.alloc, tpl_name) catch MjError.new(ErrorKind.TemplateNotFound, "template not found");
            return Result(Template){ .Err = err };
        }
        const entry = &_.templates.entries.items[idx_opt.?];
        return Result(Template){
            .Ok = Template{
                tpl_name: entry.name,
                tpl_source: entry.source,
                instrs: &entry.instrs,
                initial_auto_escape: callAutoEscape(_.auto_escape_cb, entry.name),
                undef_behavior: _.undef_behavior,
                fuel_limit: _.fuel_limit,
                recursion_limit: _.recursion_limit,
                syntax: _.syntax,
                ws_config: _.ws_config,
                templates: &_.templates,
                filters: &_.filters,
                tests: &_.tests,
                functions: &_.functions,
                globals: _.globals.items,
                auto_escape_cb: _.auto_escape_cb,
            },
        };
    }

    /// Compiles and renders an anonymous template string directly against `ctx`.
    pub fn renderStr(*_, tpl_source: []const u8, ctx: Value): Result([]u8) {
        return _.renderNamedStr("<string>", tpl_source, ctx);
    }

    /// Compiles and renders a named template string directly against `ctx`
    /// (allowing filename-based auto-escaping such as `"page.html"` or `"data.json"`).
    pub fn renderNamedStr(*_, tpl_name: []const u8, tpl_source: []const u8, ctx: Value): Result([]u8) {
        const ast_res = parseTemplateSource(_.alloc, tpl_source, _.syntax, _.ws_config);
        if (ast_res.isErr()) {
            let err = ast_res.unwrapErr();
            err.setFilenameAndLineOwned(_.alloc, tpl_name, err.lineno) catch {};
            return Result([]u8){ .Err = err };
        }
        let arena = ast_res.unwrap();
        defer arena.deinit(_.alloc);

        const ins_res = compileAstToInstructions(_.alloc, &arena, tpl_name, tpl_source);
        if (ins_res.isErr()) {
            let err = ins_res.unwrapErr();
            err.setFilenameAndLineOwned(_.alloc, tpl_name, err.lineno) catch {};
            return Result([]u8){ .Err = err };
        }
        let instrs = ins_res.unwrap();
        defer instrs.deinit(_.alloc);

        const tpl = Template{
            tpl_name: tpl_name,
            tpl_source: tpl_source,
            instrs: &instrs,
            initial_auto_escape: callAutoEscape(_.auto_escape_cb, tpl_name),
            undef_behavior: _.undef_behavior,
            fuel_limit: _.fuel_limit,
            recursion_limit: _.recursion_limit,
            syntax: _.syntax,
            ws_config: _.ws_config,
            templates: &_.templates,
            filters: &_.filters,
            tests: &_.tests,
            functions: &_.functions,
            globals: _.globals.items,
            auto_escape_cb: _.auto_escape_cb,
        };
        return tpl.render(_.alloc, ctx);
    }

    /// Compiles a standalone Jinja2 expression inheriting this environment's registries & settings.
    pub fn compileExpression(*_, expr_src: []const u8): Result(CompiledExpression) {
        const res = CompiledExpression.compile(_.alloc, expr_src);
        if (res.isErr()) return res;
        let expr = res.unwrap();
        expr.undef_behavior = _.undef_behavior;
        expr.fuel_limit = _.fuel_limit;
        expr.recursion_limit = _.recursion_limit;
        expr.filters = &_.filters;
        expr.tests = &_.tests;
        expr.functions = &_.functions;
        return Result(CompiledExpression){ .Ok = expr };
    }

    /// Releases all templates, registries, globals, and syntax config owned by this `Environment`.
    pub fn deinit(*_) {
        _.templates.deinit(_.alloc);
        _.filters.deinit(_.alloc);
        _.tests.deinit(_.alloc);
        _.functions.deinit(_.alloc);
        let g: usize = 0;
        while (g < _.globals.items.len) : (g += 1) {
            if (_.globals.items[g].name_owned && _.globals.items[g].name.len > 0) {
                unsafe { _.alloc.free(_.globals.items[g].name); }
            }
            _.globals.items[g].val.deinit(_.alloc);
        }
        _.globals.deinit();
        _.syntax.deinit(_.alloc);
    }
}
