// AST query engine, module dependency graph, cycle detection, code metrics, and structural API diff.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags } from "./syntax_kind.cp";
import { AstTree, Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, EnumDeclaration,
    TypeAliasDeclaration, VariableStatement, nodeNameText,
} from "./ast_declarations.cp";
import { ImportDeclaration, resolveModuleSpecifier } from "./ast_modules.cp";
import { CallExpression, StringLiteral } from "./ast_expressions.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

/// Declarative filter for searching AST nodes across a SourceFile or Project.
pub struct NodeQueryFilter {
    kind: SyntaxKind? = null,
    name_equals: string = "",
    text_contains: string = "",
    exported_only: bool = false,
    async_only: bool = false,
    static_only: bool = false,
    min_line: usize = 0,
    max_line: usize = 0,

    pub fn matches(node: Node): bool {
        if (k := _.kind) {
            if (node.getKind() != k) return false;
        }
        if (_.exported_only and !node.hasModifier(ModifierFlags.Export)) return false;
        if (_.async_only and !node.hasModifier(ModifierFlags.Async)) return false;
        if (_.static_only and !node.hasModifier(ModifierFlags.Static)) return false;
        if (_.name_equals.len > 0) {
            const n = nodeNameText(node);
            if (!strEq(n, _.name_equals)) return false;
        }
        if (_.text_contains.len > 0) {
            if (std.mem.indexOf(u8, node.getText(), _.text_contains) == null) return false;
        }
        if (_.min_line > 0 and node.getStartLineNumber() < _.min_line) return false;
        if (_.max_line > 0 and node.getStartLineNumber() > _.max_line) return false;
        return true;
    }
}

/// Query all descendants in a `SourceFile` matching `filter`.
pub fn queryNodes(alloc: std.mem.Allocator, sf: *SourceFile, filter: NodeQueryFilter): ![]Node {
    const root = sf.getRootNode() orelse return try unsafe { alloc.alloc(Node, 0) };
    const all = try root.getDescendants(alloc);
    defer { unsafe { alloc.free(all); } }

    let out = std.ArrayListUnmanaged(Node).empty;
    errdefer out.deinit(alloc);
    for (n of all) {
        if (filter.matches(n)) {
            try out.append(alloc, n);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Find all CallExpressions invoking a callee whose text equals `callee_name` (or ends with `.callee_name`).
pub fn findCallsByCallee(alloc: std.mem.Allocator, sf: *SourceFile, callee_name: string): ![]CallExpression {
    const calls = try sf.getDescendantsOfKind(alloc, .CallExpression);
    defer { unsafe { alloc.free(calls); } }

    let out = std.ArrayListUnmanaged(CallExpression).empty;
    errdefer out.deinit(alloc);
    for (n of calls) {
        const ce = CallExpression{ node: n };
        const txt = ce.getCalleeText();
        if (strEq(txt, callee_name) or
            (txt.len > callee_name.len and std.mem.endsWith(u8, txt, callee_name) and
                txt[txt.len - callee_name.len - 1] == '.'))
        {
            try out.append(alloc, ce);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Find all StringLiteral nodes inside a `SourceFile`.
pub fn findAllStringLiterals(alloc: std.mem.Allocator, sf: *SourceFile): ![]StringLiteral {
    const nodes = try sf.getDescendantsOfKind(alloc, .StringLiteral);
    defer { unsafe { alloc.free(nodes); } }

    let out = try unsafe { alloc.alloc(StringLiteral, nodes.len) };
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        out[i] = StringLiteral{ node: nodes[i] };
    }
    return out;
}

// ==================== Module Dependency Graph & Cycle Detection ====================

/// Directed import edge `from_file -> to_file` with raw module specifier.
pub struct ImportEdge {
    from_file: string,
    to_file: []u8,
    specifier: string,
    is_type_only: bool = false,
}

/// Directed cycle of file paths detected in the module dependency graph.
pub struct DependencyCycle {
    files: []string,
}

/// Cross-file module dependency graph built from a `Project`.
pub struct DependencyGraph {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    edges: std.ArrayListUnmanaged(ImportEdge) = std.ArrayListUnmanaged(ImportEdge).empty,

    pub static fn build(alloc: std.mem.Allocator, project: *Project): DependencyGraph! {
        let g = DependencyGraph{ alloc: alloc };
        errdefer g.deinit();

        const base_url = project.compiler_options.base_url;
        const files = project.source_files.items;

        for (sf of files) {
            const fp = sf.getFilePath();
            try g.nodes.append(alloc, fp);

            const imps = try sf.getImportDeclarations(alloc);
            defer { unsafe { alloc.free(imps); } }
            for (imp of imps) {
                const spec = imp.getModuleSpecifierValue();
                const resolved = try resolveModuleSpecifier(alloc, &project.fs, fp, spec, base_url);
                if (target := resolved) {
                    try g.edges.append(alloc, ImportEdge{
                        from_file: fp,
                        to_file: target,
                        specifier: spec,
                        is_type_only: imp.isTypeOnly(),
                    });
                }
            }
        }
        return g;
    }

    pub fn deinit(*_) {
        for (e of _.edges.items) {
            unsafe { _.alloc.free(e.to_file); }
        }
        _.edges.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    pub fn getNodeCount(): usize { return _.nodes.items.len; }
    pub fn getEdgeCount(): usize { return _.edges.items.len; }

    /// Return all files directly imported by `file_path`.
    pub fn getDependenciesOf(alloc: std.mem.Allocator, file_path: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.from_file, file_path)) {
                try out.append(alloc, e.to_file);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return all files that directly import `file_path` (reverse dependencies / fan-in).
    pub fn getDependentsOf(alloc: std.mem.Allocator, file_path: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.to_file, file_path)) {
                try out.append(alloc, e.from_file);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    fn indexOfNode(file_path: string): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (strEq(_.nodes.items[i], file_path)) return i;
        }
        return null;
    }

    /// Detect whether the dependency graph contains any circular import cycle.
    pub fn hasCircularDependency(alloc: std.mem.Allocator): bool! {
        const n = _.nodes.items.len;
        if (n == 0) return false;
        // 0 = unvisited, 1 = visiting, 2 = visited
        let color = try unsafe { alloc.alloc(u8, n) };
        defer { unsafe { alloc.free(color); } }
        @memset(color, 0);

        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (color[i] == 0) {
                if (_.dfsHasCycle(i, color)) return true;
            }
        }
        return false;
    }

    fn dfsHasCycle(u: usize, color: []u8): bool {
        color[u] = 1;
        const src_file = _.nodes.items[u];
        for (e of _.edges.items) {
            if (!strEq(e.from_file, src_file)) continue;
            if (v := _.indexOfNode(e.to_file)) {
                if (color[v] == 1) return true;
                if (color[v] == 0 and _.dfsHasCycle(v, color)) return true;
            }
        }
        color[u] = 2;
        return false;
    }

    /// Compute topological build order (dependencies before dependents) via Kahn's algorithm.
    pub fn getTopologicalOrder(alloc: std.mem.Allocator): ![]string {
        const n = _.nodes.items.len;
        let in_deg = try unsafe { alloc.alloc(usize, n) };
        defer { unsafe { alloc.free(in_deg); } }
        @memset(in_deg, 0);

        for (e of _.edges.items) {
            if (u := _.indexOfNode(e.from_file)) {
                if (_.indexOfNode(e.to_file) != null) {
                    in_deg[u] += 1;
                }
            }
        }

        let queue = ManagedVec<usize>.init(alloc);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (in_deg[i] == 0) try queue.push(i);
        }

        let order = std.ArrayListUnmanaged(string).empty;
        errdefer order.deinit(alloc);
        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const v = queue.items[head];
            const v_path = _.nodes.items[v];
            try order.append(alloc, v_path);

            for (e of _.edges.items) {
                if (!strEq(e.to_file, v_path)) continue;
                if (u := _.indexOfNode(e.from_file)) {
                    if (in_deg[u] > 0) {
                        in_deg[u] -= 1;
                        if (in_deg[u] == 0) try queue.push(u);
                    }
                }
            }
        }
        return try order.toOwnedSlice(alloc);
    }
}

// ==================== Code Complexity & File Metrics ====================

/// Static metrics computed for a single `SourceFile`.
pub struct FileMetrics {
    file_path: string = "",
    total_lines: usize = 0,
    code_lines: usize = 0,
    blank_lines: usize = 0,
    comment_count: usize = 0,
    class_count: usize = 0,
    interface_count: usize = 0,
    function_count: usize = 0,
    enum_count: usize = 0,
    type_alias_count: usize = 0,
    import_count: usize = 0,
    export_count: usize = 0,
    cyclomatic_complexity: usize = 1,
    ast_node_count: usize = 0,
}

/// Aggregated metrics across an entire `Project`.
pub struct ProjectMetrics {
    file_count: usize = 0,
    total_lines: usize = 0,
    code_lines: usize = 0,
    blank_lines: usize = 0,
    total_classes: usize = 0,
    total_interfaces: usize = 0,
    total_functions: usize = 0,
    total_enums: usize = 0,
    total_type_aliases: usize = 0,
    total_cyclomatic_complexity: usize = 0,
    total_ast_nodes: usize = 0,
}

/// Compute detailed static code metrics for a `SourceFile`.
pub fn computeFileMetrics(alloc: std.mem.Allocator, sf: *SourceFile): FileMetrics! {
    let m = FileMetrics{
        file_path: sf.getFilePath(),
        total_lines: sf.getLineCount(),
        comment_count: sf.tree.comments.items.len,
        ast_node_count: sf.tree.getNodeCount(),
    };

    // Count blank vs code lines
    let it = std.mem.splitScalar(u8, sf.getFullText(), '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (trimmed.len == 0) {
            m.blank_lines += 1;
        } else {
            m.code_lines += 1;
        }
    }

    if (root := sf.getRootNode()) {
        const desc = try root.getDescendants(alloc);
        defer { unsafe { alloc.free(desc); } }
        for (n of desc) {
            switch (n.getKind()) {
                .ClassDeclaration => m.class_count += 1,
                .InterfaceDeclaration => m.interface_count += 1,
                .FunctionDeclaration, .MethodDeclaration => m.function_count += 1,
                .EnumDeclaration => m.enum_count += 1,
                .TypeAliasDeclaration => m.type_alias_count += 1,
                .ImportDeclaration => m.import_count += 1,
                .ExportDeclaration, .ExportAssignment => m.export_count += 1,
                .IfStatement, .WhileStatement, .DoStatement, .ForStatement,
                .ForInStatement, .ForOfStatement, .CaseClause, .CatchClause,
                .ConditionalExpression,
                => m.cyclomatic_complexity += 1,
                .BinaryExpression => {
                    const op = n.raw().operator_kind;
                    if (op == .AmpersandAmpersandToken or op == .BarBarToken or op == .QuestionQuestionToken) {
                        m.cyclomatic_complexity += 1;
                    }
                },
                else => {},
            }
            if (n.hasModifier(ModifierFlags.Export) and
                n.getKind() != .ExportDeclaration and n.getKind() != .ExportAssignment)
            {
                m.export_count += 1;
            }
        }
    }
    return m;
}

/// Compute aggregated static metrics across all files in a `Project`.
pub fn computeProjectMetrics(alloc: std.mem.Allocator, project: *Project): ProjectMetrics! {
    let pm = ProjectMetrics{
        file_count: project.getSourceFileCount(),
    };
    for (sf of project.getSourceFiles()) {
        const fm = try computeFileMetrics(alloc, sf);
        pm.total_lines += fm.total_lines;
        pm.code_lines += fm.code_lines;
        pm.blank_lines += fm.blank_lines;
        pm.total_classes += fm.class_count;
        pm.total_interfaces += fm.interface_count;
        pm.total_functions += fm.function_count;
        pm.total_enums += fm.enum_count;
        pm.total_type_aliases += fm.type_alias_count;
        pm.total_cyclomatic_complexity += fm.cyclomatic_complexity;
        pm.total_ast_nodes += fm.ast_node_count;
    }
    return pm;
}

// ==================== Structural Public-API Diff ====================

/// Category of an API change between two versions of a SourceFile.
pub enum ApiDiffKind {
    Added,
    Removed,
    Modified,
}

/// Single exported declaration change entry.
pub struct ApiDiffEntry {
    kind: ApiDiffKind,
    symbol_name: string,
    node_kind: SyntaxKind,
    is_breaking: bool = false,
}

/// Report summarizing public API differences between an old and new `SourceFile`.
pub struct ApiDiffReport {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ApiDiffEntry) = std.ArrayListUnmanaged(ApiDiffEntry).empty,

    pub static fn init(alloc: std.mem.Allocator): ApiDiffReport {
        return ApiDiffReport{ alloc: alloc };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn hasBreakingChanges(): bool {
        for (e of _.entries.items) {
            if (e.is_breaking) return true;
        }
        return false;
    }

    pub fn getEntries(): []const ApiDiffEntry {
        return _.entries.items;
    }
}

/// Compare exported declarations of `old_sf` vs `new_sf` and detect added, removed, and modified APIs.
pub fn diffSourceFileApis(alloc: std.mem.Allocator, old_sf: *SourceFile, new_sf: *SourceFile): ApiDiffReport! {
    let report = ApiDiffReport.init(alloc);
    errdefer report.deinit();

    const old_exports = try old_sf.getExportedDeclarations(alloc);
    defer { unsafe { alloc.free(old_exports); } }
    const new_exports = try new_sf.getExportedDeclarations(alloc);
    defer { unsafe { alloc.free(new_exports); } }

    // Check for removed or modified exports
    for (oe of old_exports) {
        let found = false;
        for (ne of new_exports) {
            if (strEq(oe.name, ne.name)) {
                found = true;
                if (oe.node.getKind() != ne.node.getKind() or !strEq(oe.node.getText(), ne.node.getText())) {
                    try report.entries.append(alloc, ApiDiffEntry{
                        kind: .Modified,
                        symbol_name: oe.name,
                        node_kind: ne.node.getKind(),
                        is_breaking: oe.node.getKind() != ne.node.getKind(),
                    });
                }
                break;
            }
        }
        if (!found) {
            try report.entries.append(alloc, ApiDiffEntry{
                kind: .Removed,
                symbol_name: oe.name,
                node_kind: oe.node.getKind(),
                is_breaking: true,
            });
        }
    }

    // Check for added exports
    for (ne of new_exports) {
        let found = false;
        for (oe of old_exports) {
            if (strEq(oe.name, ne.name)) {
                found = true;
                break;
            }
        }
        if (!found) {
            try report.entries.append(alloc, ApiDiffEntry{
                kind: .Added,
                symbol_name: ne.name,
                node_kind: ne.node.getKind(),
                is_breaking: false,
            });
        }
    }

    return report;
}
