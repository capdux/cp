// packages/askama-parser/src/validator.cp — Static AST validation, dependency extraction, and variable collector
const std = @import("std");
import {
    Span,
    isRustKeyword,
    lineColAt,
} from "./span.cp";
import {
    ExprId,
    ExprKind,
} from "./expr.cp";
import {
    TargetId,
    TargetKind,
} from "./target.cp";
import {
    NodeId,
    NodeKind,
} from "./node.cp";
import {
    Ast,
} from "./parser.cp";

/// Severity of a static template validation diagnostic.
pub enum ValidationSeverity {
    Error,
    Warning,
}

/// Static validation finding on a parsed `Ast`.
pub struct ValidationDiagnostic {
    pub severity: ValidationSeverity,
    pub message: []const u8,
    pub span: Span,
    pub line: usize,
    pub col: usize,
}

/// Result of running `validateAst` on an `Ast`.
pub struct ValidationReport {
    pub diagnostics: std.ArrayListUnmanaged(ValidationDiagnostic),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ValidationReport {
        return ValidationReport {
            diagnostics: std.ArrayListUnmanaged(ValidationDiagnostic).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.diagnostics.deinit(_.allocator);
    }

    pub fn add(*_, severity: ValidationSeverity, message: []const u8, source: []const u8, span: Span) {
        const lc = lineColAt(source, span.start);
        _.diagnostics.append(_.allocator, ValidationDiagnostic {
            severity: severity,
            message: message,
            span: span,
            line: lc.line,
            col: lc.col,
        }) catch {};
    }

    pub fn errorCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) {
            if (_.diagnostics.items[i].severity == .Error) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn warningCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) {
            if (_.diagnostics.items[i].severity == .Warning) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn isValid(): bool {
        return _.errorCount() == 0;
    }
}

/// Collected template file dependencies (`extends`, `include`, `import`).
pub struct TemplateDependencies {
    pub extendsPath: ([]const u8)?,
    pub includes: std.ArrayListUnmanaged([]const u8),
    pub imports: std.ArrayListUnmanaged([]const u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): TemplateDependencies {
        return TemplateDependencies {
            extendsPath: null,
            includes: std.ArrayListUnmanaged([]const u8).empty,
            imports: std.ArrayListUnmanaged([]const u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.includes.deinit(_.allocator);
        _.imports.deinit(_.allocator);
    }

    pub fn totalDeps(): usize {
        let n = _.includes.items.len + _.imports.items.len;
        if (_.extendsPath != null) n += 1;
        return n;
    }
}

/// Run semantic validation passes over `ast`.
pub fn validateAst(ast: *const Ast, allocator: std.mem.Allocator): ValidationReport {
    let report = ValidationReport.init(allocator);
    let seenBlocks = std.ArrayListUnmanaged([]const u8).empty;
    defer seenBlocks.deinit(allocator);
    let seenMacros = std.ArrayListUnmanaged([]const u8).empty;
    defer seenMacros.deinit(allocator);

    let extendsCount: usize = 0;
    let i: usize = 0;
    while (i < ast.rootNodes.items.len) {
        const nid = ast.rootNodes.items[i];
        const node = ast.nodes.get(nid);
        if (node.kind == .Extends) {
            extendsCount += 1;
            if (extendsCount > 1) {
                report.add(.Error, "duplicate {% extends %} tag in template", ast.source, node.span);
            }
        }
        validateNode(ast, nid, false, &seenBlocks, &seenMacros, &report, allocator);
        i += 1;
    }

    return report;
}

fn validateNode(
    ast: *const Ast,
    nid: NodeId,
    inLoop: bool,
    seenBlocks: *std.ArrayListUnmanaged([]const u8),
    seenMacros: *std.ArrayListUnmanaged([]const u8),
    report: *ValidationReport,
    allocator: std.mem.Allocator,
) {
    const node = ast.nodes.get(nid);
    switch (node.kind) {
        .Break => {
            if (!inLoop) {
                report.add(.Error, "{% break %} used outside of a {% for %} loop", ast.source, node.span);
            }
        },
        .Continue => {
            if (!inLoop) {
                report.add(.Error, "{% continue %} used outside of a {% for %} loop", ast.source, node.span);
            }
        },
        .BlockDef => {
            if (containsSlice(seenBlocks.items, node.text)) {
                report.add(.Error, "duplicate {% block %} definition name", ast.source, node.span);
            } else {
                seenBlocks.append(allocator, node.text) catch {};
            }
            if (isRustKeyword(node.text)) {
                report.add(.Warning, "block name is a reserved Rust keyword", ast.source, node.span);
            }
            const body = ast.nodes.bodyOf(nid);
            let i: usize = 0;
            while (i < body.len) {
                validateNode(ast, body[i], inLoop, seenBlocks, seenMacros, report, allocator);
                i += 1;
            }
        },
        .Macro => {
            if (containsSlice(seenMacros.items, node.text)) {
                report.add(.Error, "duplicate {% macro %} definition name", ast.source, node.span);
            } else {
                seenMacros.append(allocator, node.text) catch {};
            }
            const args = ast.nodes.macroArgsOf(nid);
            let a: usize = 0;
            while (a < args.len) {
                let b = a + 1;
                while (b < args.len) {
                    if (std.mem.eql(u8, args[a].name, args[b].name)) {
                        report.add(.Error, "duplicate macro parameter name", ast.source, args[b].span);
                    }
                    b += 1;
                }
                a += 1;
            }
            const body = ast.nodes.bodyOf(nid);
            let i: usize = 0;
            while (i < body.len) {
                validateNode(ast, body[i], false, seenBlocks, seenMacros, report, allocator);
                i += 1;
            }
        },
        .If => {
            const branches = ast.nodes.branchesOf(nid);
            let i: usize = 0;
            while (i < branches.len) {
                const body = ast.nodes.branchBody(branches[i]);
                let j: usize = 0;
                while (j < body.len) {
                    validateNode(ast, body[j], inLoop, seenBlocks, seenMacros, report, allocator);
                    j += 1;
                }
                i += 1;
            }
        },
        .Loop => {
            const body = ast.nodes.bodyOf(nid);
            let i: usize = 0;
            while (i < body.len) {
                validateNode(ast, body[i], true, seenBlocks, seenMacros, report, allocator);
                i += 1;
            }
            const elseBody = ast.nodes.elseBodyOf(nid);
            let j: usize = 0;
            while (j < elseBody.len) {
                validateNode(ast, elseBody[j], inLoop, seenBlocks, seenMacros, report, allocator);
                j += 1;
            }
        },
        .Match => {
            const arms = ast.nodes.armsOf(nid);
            if (arms.len == 0) {
                report.add(.Warning, "{% match %} has no {% when %} arms", ast.source, node.span);
            }
            let i: usize = 0;
            while (i < arms.len) {
                const body = ast.nodes.armBody(arms[i]);
                let j: usize = 0;
                while (j < body.len) {
                    validateNode(ast, body[j], inLoop, seenBlocks, seenMacros, report, allocator);
                    j += 1;
                }
                i += 1;
            }
        },
        .FilterBlock => {
            const body = ast.nodes.bodyOf(nid);
            let i: usize = 0;
            while (i < body.len) {
                validateNode(ast, body[i], inLoop, seenBlocks, seenMacros, report, allocator);
                i += 1;
            }
        },
        .Let => {
            if (tid := node.targetId) {
                validateTargetIdentifiers(ast, tid, report);
            }
        },
        else => {},
    }
}

fn validateTargetIdentifiers(ast: *const Ast, tid: TargetId, report: *ValidationReport) {
    const t = ast.targets.get(tid);
    if (t.kind == .Name and isRustKeyword(t.text)) {
        report.add(.Error, "cannot bind reserved Rust keyword in {% let %}", ast.source, t.span);
    }
    const ch = ast.targets.childrenOf(tid);
    let i: usize = 0;
    while (i < ch.len) {
        validateTargetIdentifiers(ast, ch[i], report);
        i += 1;
    }
}

/// Extract all external template dependencies (`extends`, `include`, `import`) from `ast`.
pub fn collectDependencies(ast: *const Ast, allocator: std.mem.Allocator): TemplateDependencies {
    let deps = TemplateDependencies.init(allocator);
    let i: usize = 0;
    while (i < ast.nodes.nodes.items.len) {
        const n = ast.nodes.nodes.items[i];
        switch (n.kind) {
            .Extends => {
                if (deps.extendsPath == null) deps.extendsPath = n.text;
            },
            .Include => {
                if (!containsSlice(deps.includes.items, n.text)) {
                    deps.includes.append(allocator, n.text) catch {};
                }
            },
            .Import => {
                if (!containsSlice(deps.imports.items, n.text)) {
                    deps.imports.append(allocator, n.text) catch {};
                }
            },
            else => {},
        }
        i += 1;
    }
    return deps;
}

/// Collect all unique variable identifiers (`ExprKind.Var`) referenced anywhere in `ast`.
pub fn collectVariables(ast: *const Ast, allocator: std.mem.Allocator): std.ArrayListUnmanaged([]const u8) {
    let vars = std.ArrayListUnmanaged([]const u8).empty;
    let i: usize = 0;
    while (i < ast.exprs.nodes.items.len) {
        const e = ast.exprs.nodes.items[i];
        if (e.kind == .Var and !containsSlice(vars.items, e.text)) {
            vars.append(allocator, e.text) catch {};
        }
        i += 1;
    }
    return vars;
}

fn containsSlice(list: []const []const u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}
