// Automated TypeScript codemod & AST transformation pipeline (ESM migration, var->let, specifier rewrite, etc.).
import { strEq } from "cap:ascii";
import { SyntaxKind, VariableDeclarationKind } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { Node } from "./ast_node.cp";
import { VariableStatement, EnumDeclaration } from "./ast_declarations.cp";
import { ImportDeclaration, ExportDeclaration, stripQuotes } from "./ast_modules.cp";
import { BinaryExpression } from "./ast_expressions.cp";
import { TextChange } from "./manipulation.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
const std = @import("std");

/// Statistics reported by a codemod transformation run.
pub struct TransformStats {
    files_visited: usize = 0,
    files_modified: usize = 0,
    edits_applied: usize = 0,
}

/// Rewrite relative import & export module specifiers by appending `.js` (NodeNext / ESM migration codemod).
pub fn addJsExtensionsToRelativeImports(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer {
        for (c of changes.items) alloc.free(c.new_text);
        changes.deinit(alloc);
    }

    const imps = try sf.getImportDeclarations(alloc);
    defer alloc.free(imps);
    for (imp of imps) {
        if (!imp.isModuleSpecifierRelative()) continue;
        const spec_node = imp.getModuleSpecifier() orelse continue;
        const raw = spec_node.getText();
        const val = stripQuotes(raw);
        if (std.mem.endsWith(u8, val, ".js") or std.mem.endsWith(u8, val, ".mjs") or
            std.mem.endsWith(u8, val, ".cjs") or std.mem.endsWith(u8, val, ".json"))
        {
            continue;
        }
        const quote_ch: u8 = if (raw.len > 0 and raw[0] == '\'') '\'' else '"';
        let stem = val;
        if (std.mem.endsWith(u8, stem, ".ts")) stem = stem[0 .. stem.len - 3];
        if (std.mem.endsWith(u8, stem, ".tsx")) stem = stem[0 .. stem.len - 4];
        const new_lit = try std.fmt.allocPrint(alloc, "{c}{s}.js{c}", .{ quote_ch, stem, quote_ch });
        try changes.append(alloc, TextChange{
            start: spec_node.getStart(),
            end: spec_node.getEnd(),
            new_text: new_lit,
        });
    }

    const exps = try sf.getExportDeclarations(alloc);
    defer alloc.free(exps);
    for (exp of exps) {
        const spec_node = exp.getModuleSpecifier() orelse continue;
        const raw = spec_node.getText();
        const val = stripQuotes(raw);
        if (!std.mem.startsWith(u8, val, "./") and !std.mem.startsWith(u8, val, "../")) continue;
        if (std.mem.endsWith(u8, val, ".js") or std.mem.endsWith(u8, val, ".mjs")) continue;
        const quote_ch: u8 = if (raw.len > 0 and raw[0] == '\'') '\'' else '"';
        let stem = val;
        if (std.mem.endsWith(u8, stem, ".ts")) stem = stem[0 .. stem.len - 3];
        const new_lit = try std.fmt.allocPrint(alloc, "{c}{s}.js{c}", .{ quote_ch, stem, quote_ch });
        try changes.append(alloc, TextChange{
            start: spec_node.getStart(),
            end: spec_node.getEnd(),
            new_text: new_lit,
        });
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Rewrite all imports/exports matching `old_specifier` to `new_specifier` (e.g. package rename codemod).
pub fn rewriteModuleSpecifier(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    old_specifier: string,
    new_specifier: string,
): usize! {
    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer {
        for (c of changes.items) alloc.free(c.new_text);
        changes.deinit(alloc);
    }

    const imps = try sf.getImportDeclarations(alloc);
    defer alloc.free(imps);
    for (imp of imps) {
        if (!strEq(imp.getModuleSpecifierValue(), old_specifier)) continue;
        const spec_node = imp.getModuleSpecifier() orelse continue;
        const raw = spec_node.getText();
        const q: u8 = if (raw.len > 0 and raw[0] == '\'') '\'' else '"';
        const repl = try std.fmt.allocPrint(alloc, "{c}{s}{c}", .{ q, new_specifier, q });
        try changes.append(alloc, TextChange{
            start: spec_node.getStart(),
            end: spec_node.getEnd(),
            new_text: repl,
        });
    }

    const exps = try sf.getExportDeclarations(alloc);
    defer alloc.free(exps);
    for (exp of exps) {
        const val = exp.getModuleSpecifierValue() orelse continue;
        if (!strEq(val, old_specifier)) continue;
        const spec_node = exp.getModuleSpecifier() orelse continue;
        const raw = spec_node.getText();
        const q: u8 = if (raw.len > 0 and raw[0] == '\'') '\'' else '"';
        const repl = try std.fmt.allocPrint(alloc, "{c}{s}{c}", .{ q, new_specifier, q });
        try changes.append(alloc, TextChange{
            start: spec_node.getStart(),
            end: spec_node.getEnd(),
            new_text: repl,
        });
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Codemod: replace all `var` declarations with `let` across a `SourceFile`.
pub fn convertVarToLet(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const vss = try sf.getDescendantsOfKind(alloc, .VariableStatement);
    defer alloc.free(vss);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    for (n of vss) {
        const vs = VariableStatement{ node: n };
        if (vs.getDeclarationKind() != .Var) continue;
        const list = vs.getDeclarationList() orelse continue;
        if (std.mem.startsWith(u8, list.getText(), "var")) {
            try changes.append(alloc, TextChange{
                start: list.getStart(),
                end: list.getStart() + 3,
                new_text: "let",
            });
        }
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Codemod: upgrade loose equality operators (`==` -> `===`, `!=` -> `!==`) across a `SourceFile`.
pub fn upgradeLooseEquality(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const bins = try sf.getDescendantsOfKind(alloc, .BinaryExpression);
    defer alloc.free(bins);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    const src = sf.getFullText();
    for (n of bins) {
        const be = BinaryExpression{ node: n };
        const op = be.getOperatorKind();
        if (op != .EqualsEqualsToken and op != .ExclamationEqualsToken) continue;
        const lhs = be.getLeft() orelse continue;
        const rhs = be.getRight() orelse continue;
        const between = src[lhs.getEnd()..rhs.getStart()];
        const needle: string = if (op == .EqualsEqualsToken) "==" else "!=";
        if (rel_idx := std.mem.indexOf(u8, between, needle)) {
            const abs_pos = lhs.getEnd() + rel_idx;
            try changes.append(alloc, TextChange{
                start: abs_pos,
                end: abs_pos + 2,
                new_text: if (op == .EqualsEqualsToken) "===" else "!==",
            });
        }
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Codemod: remove all `debugger;` statements from a `SourceFile`.
pub fn stripDebuggerStatements(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const nodes = try sf.getDescendantsOfKind(alloc, .DebuggerStatement);
    defer alloc.free(nodes);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    for (n of nodes) {
        try changes.append(alloc, TextChange{
            start: n.getStart(),
            end: n.getEnd(),
            new_text: "",
        });
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Codemod: convert `const enum Foo { A = 1, B = "x" }` into `export const Foo = { A: 1, B: "x" } as const;`.
pub fn convertEnumsToConstObjects(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const enums = try sf.getEnums(alloc);
    defer alloc.free(enums);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer {
        for (c of changes.items) alloc.free(c.new_text);
        changes.deinit(alloc);
    }

    for (en of enums) {
        let w = CodeBlockWriter.init(alloc, sf.manipulation_settings.toWriterOptions());
        defer w.deinit();

        if (en.isExported()) try w.write("export ");
        try w.write("const ");
        try w.write(en.getName());
        try w.write(" = ");
        try w.openInlineBlock();

        const members = try en.getMembers(alloc);
        defer alloc.free(members);
        let next_num: i64 = 0;
        for (m of members) {
            try w.write(m.getName());
            try w.write(": ");
            if (vt := m.getValueText()) {
                try w.write(vt);
                if (parsed := std.fmt.parseInt(i64, vt, 0) catch null) {
                    next_num = parsed + 1;
                }
            } else {
                try w.writeInt(next_num);
                next_num += 1;
            }
            try w.writeLine(",");
        }
        try w.closeBlockWith(" as const;");

        const repl = try w.toOwnedSlice();
        try changes.append(alloc, TextChange{
            start: en.node.getStart(),
            end: en.node.getEnd(),
            new_text: repl,
        });
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Configurable multi-pass codemod pipeline runnable across an entire `Project`.
pub struct TransformPipeline {
    convert_var_to_let: bool = false,
    upgrade_loose_equality: bool = false,
    strip_debugger: bool = false,
    add_js_extensions: bool = false,
    organize_imports: bool = false,
    format_text: bool = false,
    rewrite_from: string = "",
    rewrite_to: string = "",

    /// Execute all enabled codemods across every `SourceFile` in `project`.
    pub fn run(alloc: std.mem.Allocator, project: *Project): TransformStats! {
        let stats = TransformStats{};
        for (sf of project.getSourceFiles()) {
            stats.files_visited += 1;
            let file_edits: usize = 0;

            if (_.convert_var_to_let) {
                file_edits += try convertVarToLet(alloc, sf);
            }
            if (_.upgrade_loose_equality) {
                file_edits += try upgradeLooseEquality(alloc, sf);
            }
            if (_.strip_debugger) {
                file_edits += try stripDebuggerStatements(alloc, sf);
            }
            if (_.rewrite_from.len > 0) {
                file_edits += try rewriteModuleSpecifier(alloc, sf, _.rewrite_from, _.rewrite_to);
            }
            if (_.add_js_extensions) {
                file_edits += try addJsExtensionsToRelativeImports(alloc, sf);
            }
            if (_.organize_imports) {
                try sf.organizeImports();
                file_edits += 1;
            }
            if (_.format_text) {
                try sf.formatText(null);
                file_edits += 1;
            }

            if (file_edits > 0) {
                stats.files_modified += 1;
                stats.edits_applied += file_edits;
            }
        }
        return stats;
    }
}
