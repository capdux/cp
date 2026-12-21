// Standalone compiled Jinja2 expression (`CompiledExpression`) for MiniJinja.
// Ported from `minijinja@3.1.0/src/expression.rs`.

const std = @import("std");
import { MjError, ErrorKind, Result } from "./error.cp";
import { AutoEscape, UndefinedBehavior } from "./utils.cp";
import { Value } from "./value/value_core.cp";
import { parseExpressionSource } from "./compiler/parser.cp";
import { Instructions } from "./compiler/instructions.cp";
import { compileExprAstToInstructions } from "./compiler/codegen.cp";
import { UndeclaredVars, findUndeclaredInExpr } from "./compiler/meta.cp";
import { FilterRegistry } from "./filters_format.cp";
import { TestRegistry } from "./tests.cp";
import { FunctionRegistry } from "./functions.cp";
import { DEFAULT_RECURSION_LIMIT } from "./defaults.cp";
import { State } from "./vm/vm_state.cp";
import { evalExpressionToValue } from "./vm/vm_eval.cp";

/// A compiled standalone Jinja2 expression (e.g. `a + b * 2`, `items | length > 0`).
/// Mirrors `minijinja::Expression`.
pub struct CompiledExpression {
    source_str: []u8,
    instrs: Instructions,
    undef_behavior: UndefinedBehavior = UndefinedBehavior.Lenient,
    fuel_limit: u64? = null,
    recursion_limit: usize = DEFAULT_RECURSION_LIMIT,
    filters: (*const FilterRegistry)? = null,
    tests: (*const TestRegistry)? = null,
    functions: (*const FunctionRegistry)? = null,

    /// Compiles a standalone Jinja2 expression string.
    pub static fn compile(alloc: std.mem.Allocator, expr_src: []const u8): Result(CompiledExpression) {
        const ast_res = parseExpressionSource(alloc, expr_src);
        if (ast_res.isErr()) return Result(CompiledExpression){ .Err = ast_res.unwrapErr() };
        let arena = ast_res.unwrap();
        defer arena.deinit(alloc);

        const instr_res = compileExprAstToInstructions(alloc, &arena, expr_src);
        if (instr_res.isErr()) return Result(CompiledExpression){ .Err = instr_res.unwrapErr() };

        const src_copy = unsafe { alloc.dupe(u8, expr_src) } catch {
            let ins = instr_res.unwrap();
            ins.deinit(alloc);
            return Result(CompiledExpression){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(CompiledExpression){
            .Ok = CompiledExpression{
                .source_str = src_copy,
                .instrs = instr_res.unwrap(),
            },
        };
    }

    /// Evaluates this compiled expression against `ctx` and returns the resulting `Value`.
    pub fn eval(*_, alloc: std.mem.Allocator, ctx: Value): Result(Value) {
        let state = State.init(
            alloc,
            "<expression>",
            AutoEscape.none(),
            _.undef_behavior,
            _.fuel_limit,
            _.recursion_limit,
        ) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer state.deinit();
        state.filters = _.filters;
        state.tests = _.tests;
        state.functions = _.functions;

        return evalExpressionToValue(alloc, *state, &_.instrs, ctx);
    }

    /// Returns all undeclared variables referenced in this expression.
    pub fn undeclaredVariables(alloc: std.mem.Allocator, nested: bool): Result(UndeclaredVars) {
        const ast_res = parseExpressionSource(alloc, _.source_str);
        if (ast_res.isErr()) return Result(UndeclaredVars){ .Err = ast_res.unwrapErr() };
        let arena = ast_res.unwrap();
        defer arena.deinit(alloc);

        const vars = findUndeclaredInExpr(alloc, &arena, nested) catch {
            return Result(UndeclaredVars){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(UndeclaredVars){ .Ok = vars };
    }

    /// Returns the original expression source string.
    pub fn source(): []const u8 {
        return _.source_str;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.source_str); }
        _.instrs.deinit(alloc);
    }
}
