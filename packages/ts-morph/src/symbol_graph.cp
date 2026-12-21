// Class inheritance hierarchy, call graph, unused-export analyzer, and auto-import resolver across a Project.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags } from "./syntax_kind.cp";
import { Scanner } from "./scanner.cp";
import { Node } from "./ast_node.cp";
import {
    ClassDeclaration, InterfaceDeclaration, FunctionDeclaration, MethodDeclaration,
    nodeNameText,
} from "./ast_declarations.cp";
import { ImportDeclaration } from "./ast_modules.cp";
import { CallExpression } from "./ast_expressions.cp";
import { ImportDeclarationStructure, ImportSpecifierStructure } from "./structures.cp";
import { getRelativePathAsModuleSpecifier } from "./vfs.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ==================== Class & Interface Inheritance Hierarchy ====================

/// Inheritance edge `child_name extends/implements parent_name`.
pub struct InheritanceEdge {
    file_path: string = "",
    child_name: string = "",
    parent_name: string = "",
    is_implements: bool = false,
}

/// Inheritance hierarchy graph across all classes and interfaces in a `Project`.
pub struct InheritanceGraph {
    alloc: std.mem.Allocator,
    edges: std.ArrayListUnmanaged(InheritanceEdge) = std.ArrayListUnmanaged(InheritanceEdge).empty,

    pub static fn build(alloc: std.mem.Allocator, project: *Project): InheritanceGraph! {
        let g = InheritanceGraph{ alloc: alloc };
        errdefer g.deinit();

        for (sf of project.getSourceFiles()) {
            const fp = sf.getFilePath();

            const classes = try sf.getClasses(alloc);
            defer { unsafe { alloc.free(classes); } }
            for (cls of classes) {
                const cname = cls.getName() orelse continue;
                if (ext := cls.getExtends()) {
                    try g.edges.append(alloc, InheritanceEdge{
                        file_path: fp,
                        child_name: cname,
                        parent_name: stripTypeArgs(ext.getText()),
                        is_implements: false,
                    });
                }
                const impls = try cls.getImplements(alloc);
                defer { unsafe { alloc.free(impls); } }
                for (imp of impls) {
                    try g.edges.append(alloc, InheritanceEdge{
                        file_path: fp,
                        child_name: cname,
                        parent_name: stripTypeArgs(imp.getText()),
                        is_implements: true,
                    });
                }
            }

            const ifaces = try sf.getInterfaces(alloc);
            defer { unsafe { alloc.free(ifaces); } }
            for (iface of ifaces) {
                const iname = iface.getName();
                if (iname.len == 0) continue;
                const exts = try iface.getExtends(alloc);
                defer { unsafe { alloc.free(exts); } }
                for (ext of exts) {
                    try g.edges.append(alloc, InheritanceEdge{
                        file_path: fp,
                        child_name: iname,
                        parent_name: stripTypeArgs(ext.getText()),
                        is_implements: false,
                    });
                }
            }
        }
        return g;
    }

    pub fn deinit(*_) {
        _.edges.deinit(_.alloc);
    }

    pub fn getEdgeCount(): usize { return _.edges.items.len; }

    /// Return all direct base classes/interfaces of `type_name`.
    pub fn getDirectBases(alloc: std.mem.Allocator, type_name: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.child_name, type_name)) {
                try out.append(alloc, e.parent_name);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return all direct subtypes (derived classes/implementors/sub-interfaces) of `base_name`.
    pub fn getDirectSubtypes(alloc: std.mem.Allocator, base_name: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.parent_name, base_name)) {
                try out.append(alloc, e.child_name);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Check if `derived` transitively inherits from or implements `base`.
    pub fn isSubtypeOf(derived: string, base: string): bool {
        if (strEq(derived, base)) return true;
        return _.isSubtypeRec(derived, base, 0);
    }

    fn isSubtypeRec(current: string, target: string, depth: usize): bool {
        if (depth > 32) return false;
        for (e of _.edges.items) {
            if (!strEq(e.child_name, current)) continue;
            if (strEq(e.parent_name, target)) return true;
            if (_.isSubtypeRec(e.parent_name, target, depth + 1)) return true;
        }
        return false;
    }

    /// Collect all transitive ancestors of `type_name`.
    pub fn getAllAncestors(alloc: std.mem.Allocator, type_name: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        try _.collectAncestorsRec(alloc, type_name, &out, 0);
        return try out.toOwnedSlice(alloc);
    }

    fn collectAncestorsRec(
        alloc: std.mem.Allocator,
        current: string,
        out: *std.ArrayListUnmanaged(string),
        depth: usize,
    ): !void {
        if (depth > 32) return;
        for (e of _.edges.items) {
            if (!strEq(e.child_name, current)) continue;
            let seen = false;
            for (prev of out.items) {
                if (strEq(prev, e.parent_name)) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                try out.append(alloc, e.parent_name);
                try _.collectAncestorsRec(alloc, e.parent_name, out, depth + 1);
            }
        }
    }
}

fn stripTypeArgs(raw: string): string {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (lt := std.mem.indexOfScalar(u8, trimmed, '<')) {
        return std.mem.trimEnd(u8, trimmed[0..lt], " \t");
    }
    return trimmed;
}

// ==================== Function & Method Call Graph ====================

/// Directed call edge `caller -> callee` within a Project.
pub struct CallEdge {
    file_path: string = "",
    caller: string = "",
    callee: string = "",
    line: usize = 1,
}

/// Static function/method call graph extracted from AST CallExpressions.
pub struct CallGraph {
    alloc: std.mem.Allocator,
    edges: std.ArrayListUnmanaged(CallEdge) = std.ArrayListUnmanaged(CallEdge).empty,

    pub static fn build(alloc: std.mem.Allocator, project: *Project): CallGraph! {
        let g = CallGraph{ alloc: alloc };
        errdefer g.deinit();

        for (sf of project.getSourceFiles()) {
            const fp = sf.getFilePath();

            // Top-level functions
            const funcs = try sf.getFunctions(alloc);
            defer { unsafe { alloc.free(funcs); } }
            for (f of funcs) {
                const caller = f.getName() orelse "<anonymous>";
                const calls = try f.node.getDescendantsOfKind(alloc, .CallExpression);
                defer { unsafe { alloc.free(calls); } }
                for (cn of calls) {
                    const ce = CallExpression{ node: cn };
                    const callee = ce.getCalleeText();
                    if (callee.len > 0) {
                        try g.edges.append(alloc, CallEdge{
                            file_path: fp,
                            caller: caller,
                            callee: callee,
                            line: cn.getStartLineNumber(),
                        });
                    }
                }
            }

            // Class methods
            const classes = try sf.getClasses(alloc);
            defer { unsafe { alloc.free(classes); } }
            for (cls of classes) {
                const methods = try cls.getMethods(alloc);
                defer { unsafe { alloc.free(methods); } }
                for (m of methods) {
                    const caller = m.getName();
                    const calls = try m.node.getDescendantsOfKind(alloc, .CallExpression);
                    defer { unsafe { alloc.free(calls); } }
                    for (cn of calls) {
                        const ce = CallExpression{ node: cn };
                        const callee = ce.getCalleeText();
                        if (callee.len > 0) {
                            try g.edges.append(alloc, CallEdge{
                                file_path: fp,
                                caller: caller,
                                callee: callee,
                                line: cn.getStartLineNumber(),
                            });
                        }
                    }
                }
            }
        }
        return g;
    }

    pub fn deinit(*_) {
        _.edges.deinit(_.alloc);
    }

    pub fn getEdgeCount(): usize { return _.edges.items.len; }

    /// Return all callees invoked by `caller_name`.
    pub fn getCalleesOf(alloc: std.mem.Allocator, caller_name: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.caller, caller_name)) {
                try out.append(alloc, e.callee);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return all callers that invoke `callee_name`.
    pub fn getCallersOf(alloc: std.mem.Allocator, callee_name: string): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(alloc);
        for (e of _.edges.items) {
            if (strEq(e.callee, callee_name) or std.mem.endsWith(u8, e.callee, callee_name)) {
                try out.append(alloc, e.caller);
            }
        }
        return try out.toOwnedSlice(alloc);
    }
}

// ==================== Unused Export Detector ====================

/// Exported symbol that is not imported by any other SourceFile in the Project.
pub struct UnusedExportEntry {
    file_path: string = "",
    symbol_name: string = "",
    line: usize = 1,
}

/// Find all exported declarations in `project` that are never imported by any other file.
pub fn findUnusedExportsInProject(alloc: std.mem.Allocator, project: *Project): ![]UnusedExportEntry {
    // Pass 1: collect all imported symbol names across all files
    let imported_names = ManagedVec<string>.init(alloc);

    for (sf of project.getSourceFiles()) {
        const imps = try sf.getImportDeclarations(alloc);
        defer { unsafe { alloc.free(imps); } }
        for (imp of imps) {
            if (def_name := imp.getDefaultImportName()) {
                try imported_names.push(def_name);
            }
            const named = try imp.getNamedImports(alloc);
            defer { unsafe { alloc.free(named); } }
            for (sp of named) {
                try imported_names.push(sp.getName());
            }
        }
    }

    // Pass 2: check every exported declaration against imported_names
    let unused = std.ArrayListUnmanaged(UnusedExportEntry).empty;
    errdefer unused.deinit(alloc);

    for (sf of project.getSourceFiles()) {
        const exports = try sf.getExportedDeclarations(alloc);
        defer { unsafe { alloc.free(exports); } }
        for (exp of exports) {
            let is_used = false;
            for (imp_name of imported_names.items) {
                if (strEq(imp_name, exp.name)) {
                    is_used = true;
                    break;
                }
            }
            if (!is_used) {
                try unused.append(alloc, UnusedExportEntry{
                    file_path: sf.getFilePath(),
                    symbol_name: exp.name,
                    line: exp.node.getStartLineNumber(),
                });
            }
        }
    }
    return try unused.toOwnedSlice(alloc);
}

// ==================== Missing Import Auto-Fixer ====================

/// Scan `target_sf` for identifier references to exported symbols defined in other files of `project`,
/// and automatically insert the missing `import { ... } from "...";` declarations.
/// Returns the number of missing imports added.
pub fn fixMissingImportsInFile(
    alloc: std.mem.Allocator,
    project: *Project,
    target_sf: *SourceFile,
): usize! {
    const target_path = target_sf.getFilePath();
    const src = target_sf.getFullText();

    // 1. Collect all locally declared or already-imported identifiers in target_sf
    let local_names = ManagedVec<string>.init(alloc);

    const existing_imps = try target_sf.getImportDeclarations(alloc);
    defer { unsafe { alloc.free(existing_imps); } }
    for (imp of existing_imps) {
        if (dn := imp.getDefaultImportName()) try local_names.push(dn);
        if (nn := imp.getNamespaceImportName()) try local_names.push(nn);
        const named = try imp.getNamedImports(alloc);
        defer { unsafe { alloc.free(named); } }
        for (sp of named) try local_names.push(sp.getLocalName());
    }

    const tc = try project.getTypeChecker();
    for (sym of tc.symbols.items) {
        if (strEq(sym.file_path, target_path)) {
            try local_names.push(sym.name);
        }
    }

    // 2. Scan identifier tokens used in target_sf
    let scanner = Scanner.init(src);
    let scan_res = try scanner.scanAll(alloc);
    defer scan_res.deinit(alloc);

    // 3. Match missing identifiers against exported symbols in other project files
    let added_names = ManagedVec<string>.init(alloc);
    let added_count: usize = 0;

    for (tok of scan_res.tokens.items) {
        if (tok.kind != .Identifier) continue;
        const ident = tok.getText(src);
        if (containsStr(local_names.items, ident) or containsStr(added_names.items, ident)) continue;

        // Look up exported symbol in another file
        for (sym of tc.symbols.items) {
            if (!sym.is_exported or strEq(sym.file_path, target_path)) continue;
            if (!strEq(sym.name, ident)) continue;

            const rel_spec = try getRelativePathAsModuleSpecifier(alloc, target_path, sym.file_path);
            defer { unsafe { alloc.free(rel_spec); } }

            const spec_arr: [1]ImportSpecifierStructure = .{
                ImportSpecifierStructure{ name: sym.name },
            };
            try target_sf.addImportDeclaration(ImportDeclarationStructure{
                named_imports: &spec_arr,
                module_specifier: rel_spec,
            });
            try added_names.push(sym.name);
            added_count += 1;
            break;
        }
    }
    return added_count;
}

fn containsStr(list: []const string, target: string): bool {
    for (item of list) {
        if (strEq(item, target)) return true;
    }
    return false;
}
