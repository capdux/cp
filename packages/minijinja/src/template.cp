// Compiled `Template` handle for rendering and introspecting MiniJinja templates.
// Ported from `minijinja@3.1.0/src/template.rs`.

const std = @import("std");
import { MjError, ErrorKind, Result } from "./error.cp";
import { SyntaxConfig, WhitespaceConfig } from "./syntax.cp";
import { AutoEscape, UndefinedBehavior } from "./utils.cp";
import { Value } from "./value/value_core.cp";
import { parseTemplateSource } from "./compiler/parser.cp";
import { Instructions } from "./compiler/instructions.cp";
import { compileAstToInstructions } from "./compiler/codegen.cp";
import { UndeclaredVars, findUndeclaredInTemplate } from "./compiler/meta.cp";
import { FilterRegistry } from "./filters_format.cp";
import { TestRegistry } from "./tests.cp";
import { FunctionRegistry } from "./functions.cp";
import { AutoEscapeCallback, defaultAutoEscapeCallback, DEFAULT_RECURSION_LIMIT } from "./defaults.cp";
import { LocalBinding } from "./vm/vm_context.cp";
import { State, TemplateStore } from "./vm/vm_state.cp";
import { evalTemplateToString } from "./vm/vm_eval.cp";

/// A compiled template handle referencing compiled bytecode owned by an `Environment`
/// (or standalone via `CompiledTemplate`).
/// Mirrors `minijinja::Template`.
pub struct Template {
    tpl_name: []const u8 = "",
    tpl_source: []const u8 = "",
    instrs: *const Instructions,
    initial_auto_escape: AutoEscape = AutoEscape.none(),
    undef_behavior: UndefinedBehavior = UndefinedBehavior.Lenient,
    fuel_limit: u64? = null,
    recursion_limit: usize = DEFAULT_RECURSION_LIMIT,
    syntax: SyntaxConfig = SyntaxConfig.default(),
    ws_config: WhitespaceConfig = WhitespaceConfig.default(),
    templates: (*const TemplateStore)? = null,
    filters: (*const FilterRegistry)? = null,
    tests: (*const TestRegistry)? = null,
    functions: (*const FunctionRegistry)? = null,
    globals: []const LocalBinding = &.{},
    auto_escape_cb: AutoEscapeCallback = defaultAutoEscapeCallback,

    /// Returns the name of this template.
    pub fn name(): []const u8 {
        return _.tpl_name;
    }

    /// Returns the original source string of this template.
    pub fn source(): []const u8 {
        return _.tpl_source;
    }

    /// Returns the number of named `{% block %}` definitions in this template.
    pub fn blockCount(): usize {
        return _.instrs.blocks.items.len;
    }

    /// Renders the template with `ctx` and returns the owned rendered string.
    pub fn render(alloc: std.mem.Allocator, ctx: Value): Result([]u8) {
        let state = State.init(
            alloc,
            _.tpl_name,
            _.initial_auto_escape,
            _.undef_behavior,
            _.fuel_limit,
            _.recursion_limit,
        ) catch {
            return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer state.deinit();

        state.templates = _.templates;
        state.filters = _.filters;
        state.tests = _.tests;
        state.functions = _.functions;
        state.auto_escape_cb = _.auto_escape_cb;

        // Copy environment globals into state context
        let g: usize = 0;
        while (g < _.globals.len) : (g += 1) {
            const c = _.globals[g].val.clone(alloc) catch {
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            state.ctx.setGlobal(alloc, _.globals[g].name, c) catch {
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }

        return evalTemplateToString(alloc, *state, _.instrs, ctx);
    }

    /// Evaluates the template and returns both the rendered output and final `State`
    /// (useful for inspecting `fuelLevels()`, exported locals, etc.).
    pub fn renderWithState(alloc: std.mem.Allocator, ctx: Value): Result(RenderOutputWithState) {
        let state = State.init(
            alloc,
            _.tpl_name,
            _.initial_auto_escape,
            _.undef_behavior,
            _.fuel_limit,
            _.recursion_limit,
        ) catch {
            return Result(RenderOutputWithState){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        state.templates = _.templates;
        state.filters = _.filters;
        state.tests = _.tests;
        state.functions = _.functions;
        state.auto_escape_cb = _.auto_escape_cb;

        let g: usize = 0;
        while (g < _.globals.len) : (g += 1) {
            const c = _.globals[g].val.clone(alloc) catch {
                state.deinit();
                return Result(RenderOutputWithState){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            state.ctx.setGlobal(alloc, _.globals[g].name, c) catch {
                state.deinit();
                return Result(RenderOutputWithState){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }

        const out_res = evalTemplateToString(alloc, *state, _.instrs, ctx);
        if (out_res.isErr()) {
            state.deinit();
            return Result(RenderOutputWithState){ .Err = out_res.unwrapErr() };
        }
        return Result(RenderOutputWithState){
            .Ok = RenderOutputWithState{
                output: out_res.unwrap(),
                state: state,
            },
        };
    }

    /// Returns all undeclared variable names referenced in this template.
    pub fn undeclaredVariables(alloc: std.mem.Allocator, nested: bool): Result(UndeclaredVars) {
        const ast_res = parseTemplateSource(alloc, _.tpl_source, _.syntax, _.ws_config);
        if (ast_res.isErr()) return Result(UndeclaredVars){ .Err = ast_res.unwrapErr() };
        let arena = ast_res.unwrap();
        defer arena.deinit(alloc);

        const vars = findUndeclaredInTemplate(alloc, &arena, nested) catch {
            return Result(UndeclaredVars){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(UndeclaredVars){ .Ok = vars };
    }

    /// Disassembles the template's bytecode instructions for debugging.
    pub fn dumpBytecodeAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return _.instrs.dumpAlloc(alloc);
    }
}

/// Pair of rendered output string and final VM `State` returned by `Template.renderWithState`.
pub struct RenderOutputWithState {
    output: []u8,
    state: State,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.output); }
        _.state.deinit();
    }
}

/// Standalone owned compiled template that does not require a parent `Environment`.
pub struct CompiledTemplate {
    tpl_name: []u8,
    tpl_source: []u8,
    instrs: Instructions,
    auto_escape: AutoEscape = AutoEscape.none(),
    undef_behavior: UndefinedBehavior = UndefinedBehavior.Lenient,
    fuel_limit: u64? = null,
    recursion_limit: usize = DEFAULT_RECURSION_LIMIT,
    syntax: SyntaxConfig = SyntaxConfig.default(),
    ws_config: WhitespaceConfig = WhitespaceConfig.default(),

    /// Compiles a standalone template directly from source.
    pub static fn compile(
        alloc: std.mem.Allocator,
        tpl_name: []const u8,
        tpl_source: []const u8,
        syntax: SyntaxConfig,
        ws_config: WhitespaceConfig,
    ): Result(CompiledTemplate) {
        const ast_res = parseTemplateSource(alloc, tpl_source, syntax, ws_config);
        if (ast_res.isErr()) return Result(CompiledTemplate){ .Err = ast_res.unwrapErr() };
        let arena = ast_res.unwrap();
        defer arena.deinit(alloc);

        const ins_res = compileAstToInstructions(alloc, &arena, tpl_name, tpl_source);
        if (ins_res.isErr()) return Result(CompiledTemplate){ .Err = ins_res.unwrapErr() };

        const n_copy = unsafe { alloc.dupe(u8, tpl_name) } catch {
            let ins = ins_res.unwrap();
            ins.deinit(alloc);
            return Result(CompiledTemplate){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const s_copy = unsafe { alloc.dupe(u8, tpl_source) } catch {
            unsafe { alloc.free(n_copy); }
            let ins = ins_res.unwrap();
            ins.deinit(alloc);
            return Result(CompiledTemplate){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };

        return Result(CompiledTemplate){
            .Ok = CompiledTemplate{
                tpl_name: n_copy,
                tpl_source: s_copy,
                instrs: ins_res.unwrap(),
                auto_escape: defaultAutoEscapeCallback(tpl_name),
                syntax: syntax,
                ws_config: ws_config,
            },
        };
    }

    pub fn render(*_, alloc: std.mem.Allocator, ctx: Value): Result([]u8) {
        let state = State.init(
            alloc,
            _.tpl_name,
            _.auto_escape,
            _.undef_behavior,
            _.fuel_limit,
            _.recursion_limit,
        ) catch {
            return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer state.deinit();
        return evalTemplateToString(alloc, *state, &_.instrs, ctx);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tpl_name); }
        unsafe { alloc.free(_.tpl_source); }
        _.instrs.deinit(alloc);
    }
}
