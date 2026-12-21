// Static lint & correctness rule engine built on ts-morph AST traversal.
import { strEq, isUpper } from "cap:ascii";
import { SyntaxKind, ModifierFlags, VariableDeclarationKind } from "./syntax_kind.cp";
import { AstTree, Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, EnumDeclaration,
    TypeAliasDeclaration, VariableStatement, MethodDeclaration, nodeNameText,
} from "./ast_declarations.cp";
import { ImportDeclaration } from "./ast_modules.cp";
import { CallExpression, BinaryExpression } from "./ast_expressions.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Severity level for static lint issues.
pub enum LintSeverity {
    Off,
    Warning,
    Error,

    pub fn name(): string {
        return switch (_) {
            .Off => "off",
            .Warning => "warning",
            .Error => "error",
        };
    }
}

/// Built-in TypeScript static analysis rule identifiers.
pub enum LintRuleId {
    NoExplicitAny,
    NoVar,
    NoEmptyBlock,
    NoDuplicateImports,
    NoDebugger,
    NoConsole,
    ExplicitReturnType,
    MaxParameters,
    MaxFileLines,
    NamingConvention,
    NoDoubleEquals,
    NoNonNullAssertion,
    NoEmptyInterface,
    NoNestedTernary,

    pub fn code(): string {
        return switch (_) {
            .NoExplicitAny => "no-explicit-any",
            .NoVar => "no-var",
            .NoEmptyBlock => "no-empty-block",
            .NoDuplicateImports => "no-duplicate-imports",
            .NoDebugger => "no-debugger",
            .NoConsole => "no-console",
            .ExplicitReturnType => "explicit-function-return-type",
            .MaxParameters => "max-params",
            .MaxFileLines => "max-lines",
            .NamingConvention => "naming-convention",
            .NoDoubleEquals => "eqeqeq",
            .NoNonNullAssertion => "no-non-null-assertion",
            .NoEmptyInterface => "no-empty-interface",
            .NoNestedTernary => "no-nested-ternary",
        };
    }
}

/// Single lint finding with exact source location.
pub struct LintIssue {
    rule: LintRuleId,
    severity: LintSeverity = .Warning,
    file_path: string = "",
    line: usize = 1,
    column: usize = 1,
    start: usize = 0,
    end: usize = 0,
    message: string = "",

    pub fn format(alloc: std.mem.Allocator): string! {
        return try std.fmt.allocPrint(
            alloc,
            "{s}:{d}:{d} [{s}] ({s}): {s}",
            .{ _.file_path, _.line, _.column, _.severity.name(), _.rule.code(), _.message },
        );
    }
}

/// Configuration selecting active lint rules and thresholds.
pub struct LintConfig {
    no_explicit_any: LintSeverity = .Warning,
    no_var: LintSeverity = .Error,
    no_empty_block: LintSeverity = .Warning,
    no_duplicate_imports: LintSeverity = .Error,
    no_debugger: LintSeverity = .Error,
    no_console: LintSeverity = .Warning,
    explicit_return_type: LintSeverity = .Off,
    max_parameters: LintSeverity = .Warning,
    max_parameters_limit: usize = 5,
    max_file_lines: LintSeverity = .Off,
    max_file_lines_limit: usize = 500,
    naming_convention: LintSeverity = .Warning,
    no_double_equals: LintSeverity = .Warning,
    no_non_null_assertion: LintSeverity = .Off,
    no_empty_interface: LintSeverity = .Warning,
    no_nested_ternary: LintSeverity = .Warning,

    pub static fn strict(): LintConfig {
        return LintConfig{
            no_explicit_any: .Error,
            no_var: .Error,
            no_empty_block: .Error,
            no_duplicate_imports: .Error,
            no_debugger: .Error,
            no_console: .Error,
            explicit_return_type: .Warning,
            max_parameters: .Warning,
            max_parameters_limit: 4,
            max_file_lines: .Warning,
            max_file_lines_limit: 400,
            naming_convention: .Error,
            no_double_equals: .Error,
            no_non_null_assertion: .Warning,
            no_empty_interface: .Warning,
            no_nested_ternary: .Warning,
        };
    }

    pub static fn recommended(): LintConfig {
        return LintConfig{};
    }
}

/// Aggregated lint report across one or more SourceFiles.
pub struct LintReport {
    alloc: std.mem.Allocator,
    issues: std.ArrayListUnmanaged(LintIssue) = std.ArrayListUnmanaged(LintIssue).empty,
    error_count: usize = 0,
    warning_count: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): LintReport {
        return LintReport{ alloc: alloc };
    }

    pub fn deinit(*_) {
        _.issues.deinit(_.alloc);
    }

    pub fn add(*_, issue: LintIssue): !void {
        if (issue.severity == .Off) return;
        if (issue.severity == .Error) _.error_count += 1;
        if (issue.severity == .Warning) _.warning_count += 1;
        try _.issues.append(_.alloc, issue);
    }

    pub fn getIssues(): []const LintIssue { return _.issues.items; }
    pub fn getErrorCount(): usize { return _.error_count; }
    pub fn getWarningCount(): usize { return _.warning_count; }
    pub fn hasErrors(): bool { return _.error_count > 0; }
    pub fn isClean(): bool { return _.issues.items.len == 0; }

    pub fn countByRule(rule: LintRuleId): usize {
        let count: usize = 0;
        for (item of _.issues.items) {
            if (item.rule == rule) count += 1;
        }
        return count;
    }

    pub fn formatAll(alloc: std.mem.Allocator): string! {
        let buf = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.issues.items.len) : (i += 1) {
            if (i > 0) try buf.appendByte('\n');
            const line = try _.issues.items[i].format(alloc);
            defer { unsafe { alloc.free(line); } }
            try buf.appendSlice(line);
        }
        return try buf.toOwnedSlice();
    }
}

/// Run all enabled lint rules against a single `SourceFile`.
pub fn lintSourceFile(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    cfg: LintConfig,
    report: *LintReport,
): !void {
    const fp = sf.getFilePath();

    // File-level rule: max-lines
    if (cfg.max_file_lines != .Off) {
        const lines = sf.getLineCount();
        if (lines > cfg.max_file_lines_limit) {
            try report.add(LintIssue{
                rule: .MaxFileLines,
                severity: cfg.max_file_lines,
                file_path: fp,
                line: lines,
                column: 1,
                message: "Source file exceeds maximum allowed line count.",
            });
        }
    }

    // Rule: no-duplicate-imports
    if (cfg.no_duplicate_imports != .Off) {
        const imps = try sf.getImportDeclarations(alloc);
        defer { unsafe { alloc.free(imps); } }
        let seen_specs = ManagedVec<string>.init(alloc);
        for (imp of imps) {
            const spec = imp.getModuleSpecifierValue();
            let dup = false;
            for (prev of seen_specs.items) {
                if (strEq(prev, spec)) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                const lc = sf.getLineAndColumnAtPos(imp.node.getStart());
                try report.add(LintIssue{
                    rule: .NoDuplicateImports,
                    severity: cfg.no_duplicate_imports,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: imp.node.getStart(),
                    end: imp.node.getEnd(),
                    message: "Duplicate import from the same module specifier.",
                });
            } else {
                try seen_specs.push(spec);
            }
        }
    }

    const root = sf.getRootNode() orelse return;
    const nodes = try root.getDescendants(alloc);
    defer { unsafe { alloc.free(nodes); } }

    for (n of nodes) {
        const k = n.getKind();
        const lc = sf.getLineAndColumnAtPos(n.getStart());

        // Rule: no-explicit-any
        if (cfg.no_explicit_any != .Off and k == .AnyKeyword) {
            try report.add(LintIssue{
                rule: .NoExplicitAny,
                severity: cfg.no_explicit_any,
                file_path: fp,
                line: lc.line,
                column: lc.column,
                start: n.getStart(),
                end: n.getEnd(),
                message: "Unexpected 'any'. Specify a more precise type or use 'unknown'.",
            });
        }

        // Rule: no-var
        if (cfg.no_var != .Off and k == .VariableStatement) {
            const vs = VariableStatement{ node: n };
            if (vs.getDeclarationKind() == .Var) {
                try report.add(LintIssue{
                    rule: .NoVar,
                    severity: cfg.no_var,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Unexpected 'var', use 'let' or 'const' instead.",
                });
            }
        }

        // Rule: no-debugger
        if (cfg.no_debugger != .Off and k == .DebuggerStatement) {
            try report.add(LintIssue{
                rule: .NoDebugger,
                severity: cfg.no_debugger,
                file_path: fp,
                line: lc.line,
                column: lc.column,
                start: n.getStart(),
                end: n.getEnd(),
                message: "Unexpected 'debugger' statement.",
            });
        }

        // Rule: no-empty-block
        if (cfg.no_empty_block != .Off and k == .Block and n.getChildCount() == 0) {
            // Allow empty constructor blocks
            const is_ctor = if (p := n.getParent()) (p.getKind() == .Constructor) else false;
            if (!is_ctor) {
                try report.add(LintIssue{
                    rule: .NoEmptyBlock,
                    severity: cfg.no_empty_block,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Empty block statement.",
                });
            }
        }

        // Rule: no-console
        if (cfg.no_console != .Off and k == .CallExpression) {
            const ce = CallExpression{ node: n };
            const callee = ce.getCalleeText();
            if (std.mem.startsWith(u8, callee, "console.")) {
                try report.add(LintIssue{
                    rule: .NoConsole,
                    severity: cfg.no_console,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Unexpected console statement.",
                });
            }
        }

        // Rule: eqeqeq (no `==` or `!=`)
        if (cfg.no_double_equals != .Off and k == .BinaryExpression) {
            const be = BinaryExpression{ node: n };
            const op = be.getOperatorKind();
            if (op == .EqualsEqualsToken or op == .ExclamationEqualsToken) {
                try report.add(LintIssue{
                    rule: .NoDoubleEquals,
                    severity: cfg.no_double_equals,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Expected strict equality ('===' or '!==') instead of loose equality.",
                });
            }
        }

        // Rule: no-non-null-assertion
        if (cfg.no_non_null_assertion != .Off and k == .NonNullExpression) {
            try report.add(LintIssue{
                rule: .NoNonNullAssertion,
                severity: cfg.no_non_null_assertion,
                file_path: fp,
                line: lc.line,
                column: lc.column,
                start: n.getStart(),
                end: n.getEnd(),
                message: "Forbidden non-null assertion ('!').",
            });
        }

        // Rule: no-nested-ternary
        if (cfg.no_nested_ternary != .Off and k == .ConditionalExpression) {
            if (p := n.getParent()) {
                if (p.getKind() == .ConditionalExpression) {
                    try report.add(LintIssue{
                        rule: .NoNestedTernary,
                        severity: cfg.no_nested_ternary,
                        file_path: fp,
                        line: lc.line,
                        column: lc.column,
                        start: n.getStart(),
                        end: n.getEnd(),
                        message: "Do not nest ternary expressions.",
                    });
                }
            }
        }

        // Rule: explicit-function-return-type & max-params
        if (k == .FunctionDeclaration) {
            const f = FunctionDeclaration{ node: n };
            if (cfg.explicit_return_type != .Off and f.getReturnTypeNode() == null) {
                try report.add(LintIssue{
                    rule: .ExplicitReturnType,
                    severity: cfg.explicit_return_type,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Missing return type on function.",
                });
            }
            if (cfg.max_parameters != .Off) {
                const params = try f.getParameters(alloc);
                defer { unsafe { alloc.free(params); } }
                if (params.len > cfg.max_parameters_limit) {
                    try report.add(LintIssue{
                        rule: .MaxParameters,
                        severity: cfg.max_parameters,
                        file_path: fp,
                        line: lc.line,
                        column: lc.column,
                        start: n.getStart(),
                        end: n.getEnd(),
                        message: "Function has too many parameters.",
                    });
                }
            }
        }

        if (k == .MethodDeclaration) {
            const m = MethodDeclaration{ node: n };
            if (cfg.explicit_return_type != .Off and m.getReturnTypeNode() == null) {
                try report.add(LintIssue{
                    rule: .ExplicitReturnType,
                    severity: cfg.explicit_return_type,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Missing return type on method.",
                });
            }
            if (cfg.max_parameters != .Off) {
                const params = try m.getParameters(alloc);
                defer { unsafe { alloc.free(params); } }
                if (params.len > cfg.max_parameters_limit) {
                    try report.add(LintIssue{
                        rule: .MaxParameters,
                        severity: cfg.max_parameters,
                        file_path: fp,
                        line: lc.line,
                        column: lc.column,
                        start: n.getStart(),
                        end: n.getEnd(),
                        message: "Method has too many parameters.",
                    });
                }
            }
        }

        // Rule: no-empty-interface
        if (cfg.no_empty_interface != .Off and k == .InterfaceDeclaration) {
            const iface = InterfaceDeclaration{ node: n };
            const props = try iface.getProperties(alloc);
            defer { unsafe { alloc.free(props); } }
            const methods = try iface.getMethods(alloc);
            defer { unsafe { alloc.free(methods); } }
            const exts = try iface.getExtends(alloc);
            defer { unsafe { alloc.free(exts); } }
            if (props.len == 0 and methods.len == 0 and exts.len == 0) {
                try report.add(LintIssue{
                    rule: .NoEmptyInterface,
                    severity: cfg.no_empty_interface,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "An empty interface is equivalent to '{}'.",
                });
            }
        }

        // Rule: naming-convention (Classes, Interfaces, Enums, TypeAliases should be PascalCase)
        if (cfg.naming_convention != .Off and
            (k == .ClassDeclaration or k == .InterfaceDeclaration or k == .EnumDeclaration or k == .TypeAliasDeclaration))
        {
            const name = nodeNameText(n);
            if (name.len > 0 and std.ascii.isLower(name[0])) {
                try report.add(LintIssue{
                    rule: .NamingConvention,
                    severity: cfg.naming_convention,
                    file_path: fp,
                    line: lc.line,
                    column: lc.column,
                    start: n.getStart(),
                    end: n.getEnd(),
                    message: "Type declaration name should start with an uppercase letter (PascalCase).",
                });
            }
        }
    }
}

/// Lint all SourceFiles in a `Project` and return a `LintReport`.
pub fn lintProject(alloc: std.mem.Allocator, project: *Project, cfg: LintConfig): LintReport! {
    let report = LintReport.init(alloc);
    errdefer report.deinit();
    for (sf of project.getSourceFiles()) {
        try lintSourceFile(alloc, sf, cfg, &report);
    }
    return report;
}
