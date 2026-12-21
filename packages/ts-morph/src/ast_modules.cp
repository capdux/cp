// Import/Export AST node wrappers and module specifier resolution across VFS.
import { strEq } from "cap:ascii";
import { SyntaxKind, NodeFlags } from "./syntax_kind.cp";
import { Node, NO_NODE } from "./ast_node.cp";
import { InMemoryFileSystemHost, getDirName, resolvePath, standardizePath } from "./vfs.cp";
const std = @import("std");

/// Strip surrounding quotes from a string literal token text.
pub fn stripQuotes(raw: string): string {
    if (raw.len >= 2) {
        const first = raw[0];
        const last = raw[raw.len - 1];
        if ((first == '\'' and last == '\'') or (first == '"' and last == '"') or (first == '`' and last == '`')) {
            return raw[1 .. raw.len - 1];
        }
    }
    return raw;
}

/// Wrapper for named import specifier (`import { Foo as Bar }`).
pub struct ImportSpecifier {
    node: Node,

    pub fn getName(): string {
        if (n := _.node.getNameNode()) return n.getText();
        return "";
    }

    pub fn getAliasNode(): Node? {
        return _.node.getAuxNode();
    }

    pub fn getAlias(): string? {
        if (a := _.getAliasNode()) return a.getText();
        return null;
    }

    /// Return the local binding name (alias if present, otherwise name).
    pub fn getLocalName(): string {
        return _.getAlias() orelse _.getName();
    }

    pub fn isTypeOnly(): bool {
        return _.node.hasNodeFlag(NodeFlags.TypeOnly);
    }

    pub fn getText(): string {
        return _.node.getText();
    }
}

/// Wrapper for `import ... from "specifier";`.
pub struct ImportDeclaration {
    node: Node,

    pub fn getModuleSpecifier(): Node? {
        return _.node.getAuxNode();
    }

    pub fn getModuleSpecifierValue(): string {
        if (ms := _.getModuleSpecifier()) {
            return stripQuotes(ms.getText());
        }
        return "";
    }

    pub fn isModuleSpecifierRelative(): bool {
        const spec = _.getModuleSpecifierValue();
        return std.mem.startsWith(u8, spec, "./") or std.mem.startsWith(u8, spec, "../") or strEq(spec, ".");
    }

    pub fn isTypeOnly(): bool {
        return _.node.hasNodeFlag(NodeFlags.TypeOnly);
    }

    pub fn getDefaultImport(): Node? {
        return _.node.getNameNode();
    }

    pub fn getDefaultImportName(): string? {
        if (d := _.getDefaultImport()) return d.getText();
        return null;
    }

    pub fn hasDefaultImport(): bool {
        return _.getDefaultImport() != null;
    }

    pub fn getNamespaceImport(): Node? {
        if (ns := _.node.getFirstChildByKind(.NamespaceImport)) {
            return ns.getNameNode();
        }
        return null;
    }

    pub fn getNamespaceImportName(): string? {
        if (ns := _.getNamespaceImport()) return ns.getText();
        return null;
    }

    pub fn hasNamespaceImport(): bool {
        return _.getNamespaceImport() != null;
    }

    pub fn getNamedImports(alloc: std.mem.Allocator): ![]ImportSpecifier {
        let out = std.ArrayListUnmanaged(ImportSpecifier).empty;
        errdefer out.deinit(alloc);
        if (named := _.node.getFirstChildByKind(.NamedImports)) {
            for (cid of named.getChildIds()) {
                const child = Node{ tree: _.node.tree, id: cid };
                if (child.getKind() == .ImportSpecifier) {
                    try out.append(alloc, ImportSpecifier{ node: child });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn hasNamedImports(): bool {
        if (named := _.node.getFirstChildByKind(.NamedImports)) {
            return named.getChildCount() > 0;
        }
        return false;
    }

    pub fn isSideEffectOnly(): bool {
        return !_.hasDefaultImport() and !_.hasNamespaceImport() and !_.hasNamedImports();
    }

    pub fn getText(): string {
        return _.node.getText();
    }
}

/// Wrapper for named export specifier (`export { Foo as Bar }`).
pub struct ExportSpecifier {
    node: Node,

    pub fn getName(): string {
        if (n := _.node.getNameNode()) return n.getText();
        return "";
    }

    pub fn getAliasNode(): Node? {
        return _.node.getAuxNode();
    }

    pub fn getAlias(): string? {
        if (a := _.getAliasNode()) return a.getText();
        return null;
    }

    pub fn getExportedName(): string {
        return _.getAlias() orelse _.getName();
    }

    pub fn isTypeOnly(): bool {
        return _.node.hasNodeFlag(NodeFlags.TypeOnly);
    }

    pub fn getText(): string {
        return _.node.getText();
    }
}

/// Wrapper for `export { ... } [from "..."]` or `export * [as ns] from "..."`.
pub struct ExportDeclaration {
    node: Node,

    pub fn getModuleSpecifier(): Node? {
        return _.node.getAuxNode();
    }

    pub fn hasModuleSpecifier(): bool {
        return _.getModuleSpecifier() != null;
    }

    pub fn getModuleSpecifierValue(): string? {
        if (ms := _.getModuleSpecifier()) {
            return stripQuotes(ms.getText());
        }
        return null;
    }

    pub fn isTypeOnly(): bool {
        return _.node.hasNodeFlag(NodeFlags.TypeOnly);
    }

    pub fn getNamespaceExport(): Node? {
        if (ns := _.node.getFirstChildByKind(.NamespaceExport)) {
            return ns.getNameNode();
        }
        return null;
    }

    pub fn isNamespaceExport(): bool {
        return !_.hasNamedExports();
    }

    pub fn hasNamedExports(): bool {
        if (named := _.node.getFirstChildByKind(.NamedExports)) {
            return named.getChildCount() > 0;
        }
        return false;
    }

    pub fn getNamedExports(alloc: std.mem.Allocator): ![]ExportSpecifier {
        let out = std.ArrayListUnmanaged(ExportSpecifier).empty;
        errdefer out.deinit(alloc);
        if (named := _.node.getFirstChildByKind(.NamedExports)) {
            for (cid of named.getChildIds()) {
                const child = Node{ tree: _.node.tree, id: cid };
                if (child.getKind() == .ExportSpecifier) {
                    try out.append(alloc, ExportSpecifier{ node: child });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getText(): string {
        return _.node.getText();
    }
}

/// Wrapper for `export default expr;` or `export = expr;`.
pub struct ExportAssignment {
    node: Node,

    pub fn isExportEquals(): bool {
        return _.node.hasNodeFlag(NodeFlags.ExportEquals);
    }

    pub fn getExpression(): Node? {
        return _.node.getExtraNode();
    }

    pub fn getExpressionText(): string {
        if (expr := _.getExpression()) return expr.getText();
        return "";
    }

    pub fn getText(): string {
        return _.node.getText();
    }
}

/// Resolve a TypeScript module specifier (relative or baseUrl-based) against an `InMemoryFileSystemHost`.
pub fn resolveModuleSpecifier(
    alloc: std.mem.Allocator,
    fs: *const InMemoryFileSystemHost,
    from_file_path: string,
    specifier: string,
    base_url: string,
): !([]u8)? {
    if (specifier.len == 0) return null;

    const is_rel = std.mem.startsWith(u8, specifier, "./") or
        std.mem.startsWith(u8, specifier, "../") or
        strEq(specifier, ".");

    const base_dir = if (is_rel) getDirName(from_file_path) else if (base_url.len > 0) base_url else return null;
    const raw_target = try resolvePath(alloc, base_dir, specifier);
    defer { unsafe { alloc.free(raw_target); } }

    // Candidate extensions in TypeScript resolution priority order
    const exts: [12]string = .{ "", ".ts", ".tsx", ".d.ts", ".mts", ".cts", ".js", ".jsx", "/index.ts", "/index.tsx", "/index.d.ts", "/index.js" };
    for (ext of exts) {
        const candidate = try std.fmt.allocPrint(alloc, "{s}{s}", .{ raw_target, ext });
        if (fs.fileExistsSync(candidate)) {
            return candidate;
        }
        unsafe { alloc.free(candidate); }
    }

    // Handle NodeNext `.js` -> `.ts` remapping
    if (std.mem.endsWith(u8, raw_target, ".js")) {
        const stem = raw_target[0 .. raw_target.len - 3];
        const ts_cand = try std.fmt.allocPrint(alloc, "{s}.ts", .{stem});
        if (fs.fileExistsSync(ts_cand)) return ts_cand;
        unsafe { alloc.free(ts_cand); }
        const tsx_cand = try std.fmt.allocPrint(alloc, "{s}.tsx", .{stem});
        if (fs.fileExistsSync(tsx_cand)) return tsx_cand;
        unsafe { alloc.free(tsx_cand); }
    }

    return null;
}
