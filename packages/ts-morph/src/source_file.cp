// SourceFile wrapper providing full ts-morph AST querying, mutation, formatting, and emit APIs.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags, ScriptKind, scriptKindFromPath } from "./syntax_kind.cp";
import { TsMorphErr } from "./errors.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { InMemoryFileSystemHost, getBaseName as vfsBaseName, getBaseNameWithoutExtension as vfsBaseNameNoExt, getExtension as vfsExtension, getDirName } from "./vfs.cp";
import { LineAndColumn } from "./scanner.cp";
import { AstTree, Node } from "./ast_node.cp";
import { parseSourceFile } from "./parser.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, TypeAliasDeclaration,
    EnumDeclaration, VariableStatement, VariableDeclaration, ModuleDeclaration,
} from "./ast_declarations.cp";
import { ImportDeclaration, ExportDeclaration, ExportAssignment } from "./ast_modules.cp";
import {
    ImportDeclarationStructure, ExportDeclarationStructure, ExportAssignmentStructure,
    FunctionDeclarationStructure, ClassDeclarationStructure, InterfaceDeclarationStructure,
    TypeAliasDeclarationStructure, EnumDeclarationStructure, VariableStatementStructure,
    ModuleDeclarationStructure, PropertyDeclarationStructure, MethodDeclarationStructure,
    PropertySignatureStructure, EnumMemberStructure,
} from "./structures.cp";
import {
    ManipulationSettings, FormatCodeSettings, TextChange,
    replaceTextRange, insertTextAt, removeTextRange, applyTextChanges as manipApplyTextChanges,
    removeNodeFromText, insertInsideBlockNode, renameSymbolInText,
    formatSourceText, organizeImportsInText,
} from "./manipulation.cp";
import {
    CompilerOptions, EmittedFile, MemoryEmitResult, computeEmitFilePath,
    emitJavaScript, emitDeclarationFile,
} from "./emit.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Exported declaration summary entry returned by `SourceFile.getExportedDeclarations`.
pub struct ExportedDeclarationEntry {
    name: string,
    node: Node,
}

/// TypeScript SourceFile owning its virtual path, parsed AST tree, and manipulation state.
pub struct SourceFile {
    alloc: std.mem.Allocator,
    file_path: []u8,
    tree: AstTree,
    script_kind: ScriptKind = .TS,
    is_saved: bool = false,
    manipulation_settings: ManipulationSettings = ManipulationSettings{},

    pub static fn init(
        alloc: std.mem.Allocator,
        file_path: string,
        source_text: string,
        settings: ManipulationSettings,
    ): SourceFile! {
        const dup_path = try unsafe { alloc.dupe(u8, file_path) };
        errdefer { unsafe { alloc.free(dup_path); } }
        let tree = try parseSourceFile(alloc, source_text);
        errdefer tree.deinit();
        return SourceFile{
            alloc: alloc,
            file_path: dup_path,
            tree: tree,
            script_kind: scriptKindFromPath(dup_path),
            is_saved: false,
            manipulation_settings: settings,
        };
    }

    pub fn deinit(*_) {
        _.tree.deinit();
        unsafe { _.alloc.free(_.file_path); }
    }

    // ==================== Path & Metadata ====================

    pub fn getFilePath(): string { return _.file_path; }
    pub fn getBaseName(): string { return vfsBaseName(_.file_path); }
    pub fn getBaseNameWithoutExtension(): string { return vfsBaseNameNoExt(_.file_path); }
    pub fn getExtension(): string { return vfsExtension(_.file_path); }
    pub fn getDirectoryPath(): string { return getDirName(_.file_path); }
    pub fn getScriptKind(): ScriptKind { return _.script_kind; }
    pub fn isDeclarationFile(): bool { return std.mem.endsWith(u8, _.file_path, ".d.ts"); }
    pub fn isSaved(): bool { return _.is_saved; }
    pub fn getFullText(): string { return _.tree.source_text; }
    pub fn getText(): string { return std.mem.trim(u8, _.tree.source_text, " \t\r\n"); }
    pub fn getLineCount(): usize { return _.tree.line_map.getLineCount(); }
    pub fn getLineAndColumnAtPos(pos: usize): LineAndColumn { return _.tree.getLineAndColumnAtPos(pos); }
    pub fn getPosOfLineAndColumn(line: usize, col: usize): usize { return _.tree.getPosOfLineAndColumn(line, col); }

    pub fn getRootNode(*_): Node? { return _.tree.getRootNode(); }

    // ==================== AST Queries ====================

    pub fn getStatements(*_, alloc: std.mem.Allocator): ![]Node {
        const root = _.tree.getRootNode() orelse return try unsafe { alloc.alloc(Node, 0) };
        return try root.getChildren(alloc);
    }

    pub fn getDescendantsOfKind(*_, alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node {
        const root = _.tree.getRootNode() orelse return try unsafe { alloc.alloc(Node, 0) };
        return try root.getDescendantsOfKind(alloc, kind);
    }

    pub fn getFirstDescendantByKind(*_, kind: SyntaxKind): Node? {
        const root = _.tree.getRootNode() orelse return null;
        return root.getFirstDescendantByKind(kind);
    }

    pub fn getImportDeclarations(*_, alloc: std.mem.Allocator): ![]ImportDeclaration {
        let out = std.ArrayListUnmanaged(ImportDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ImportDeclaration) try out.append(alloc, ImportDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getImportDeclaration(*_, module_specifier: string): ImportDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ImportDeclaration) {
                const imp = ImportDeclaration{ node: n };
                if (strEq(imp.getModuleSpecifierValue(), module_specifier)) return imp;
            }
        }
        return null;
    }

    pub fn getExportDeclarations(*_, alloc: std.mem.Allocator): ![]ExportDeclaration {
        let out = std.ArrayListUnmanaged(ExportDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ExportDeclaration) try out.append(alloc, ExportDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getExportAssignments(*_, alloc: std.mem.Allocator): ![]ExportAssignment {
        let out = std.ArrayListUnmanaged(ExportAssignment).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ExportAssignment) try out.append(alloc, ExportAssignment{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getClasses(*_, alloc: std.mem.Allocator): ![]ClassDeclaration {
        let out = std.ArrayListUnmanaged(ClassDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ClassDeclaration) try out.append(alloc, ClassDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getClass(*_, name: string): ClassDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ClassDeclaration) {
                const c = ClassDeclaration{ node: n };
                if (cn := c.getName()) {
                    if (strEq(cn, name)) return c;
                }
            }
        }
        return null;
    }

    pub fn getClassOrThrow(*_, name: string): TsMorphErr!ClassDeclaration {
        return _.getClass(name) orelse TsMorphErr.InvalidOperationError;
    }

    pub fn getInterfaces(*_, alloc: std.mem.Allocator): ![]InterfaceDeclaration {
        let out = std.ArrayListUnmanaged(InterfaceDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .InterfaceDeclaration) try out.append(alloc, InterfaceDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getInterface(*_, name: string): InterfaceDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .InterfaceDeclaration) {
                const iface = InterfaceDeclaration{ node: n };
                if (strEq(iface.getName(), name)) return iface;
            }
        }
        return null;
    }

    pub fn getInterfaceOrThrow(*_, name: string): TsMorphErr!InterfaceDeclaration {
        return _.getInterface(name) orelse TsMorphErr.InvalidOperationError;
    }

    pub fn getFunctions(*_, alloc: std.mem.Allocator): ![]FunctionDeclaration {
        let out = std.ArrayListUnmanaged(FunctionDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .FunctionDeclaration) try out.append(alloc, FunctionDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getFunction(*_, name: string): FunctionDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .FunctionDeclaration) {
                const f = FunctionDeclaration{ node: n };
                if (fn_name := f.getName()) {
                    if (strEq(fn_name, name)) return f;
                }
            }
        }
        return null;
    }

    pub fn getFunctionOrThrow(*_, name: string): TsMorphErr!FunctionDeclaration {
        return _.getFunction(name) orelse TsMorphErr.InvalidOperationError;
    }

    pub fn getEnums(*_, alloc: std.mem.Allocator): ![]EnumDeclaration {
        let out = std.ArrayListUnmanaged(EnumDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .EnumDeclaration) try out.append(alloc, EnumDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getEnum(*_, name: string): EnumDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .EnumDeclaration) {
                const en = EnumDeclaration{ node: n };
                if (strEq(en.getName(), name)) return en;
            }
        }
        return null;
    }

    pub fn getEnumOrThrow(*_, name: string): TsMorphErr!EnumDeclaration {
        return _.getEnum(name) orelse TsMorphErr.InvalidOperationError;
    }

    pub fn getTypeAliases(*_, alloc: std.mem.Allocator): ![]TypeAliasDeclaration {
        let out = std.ArrayListUnmanaged(TypeAliasDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .TypeAliasDeclaration) try out.append(alloc, TypeAliasDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getTypeAlias(*_, name: string): TypeAliasDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .TypeAliasDeclaration) {
                const ta = TypeAliasDeclaration{ node: n };
                if (strEq(ta.getName(), name)) return ta;
            }
        }
        return null;
    }

    pub fn getTypeAliasOrThrow(*_, name: string): TsMorphErr!TypeAliasDeclaration {
        return _.getTypeAlias(name) orelse TsMorphErr.InvalidOperationError;
    }

    pub fn getVariableStatements(*_, alloc: std.mem.Allocator): ![]VariableStatement {
        let out = std.ArrayListUnmanaged(VariableStatement).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .VariableStatement) try out.append(alloc, VariableStatement{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getVariableDeclarations(*_, alloc: std.mem.Allocator): ![]VariableDeclaration {
        let out = std.ArrayListUnmanaged(VariableDeclaration).empty;
        errdefer out.deinit(alloc);
        const stmts = try _.getVariableStatements(alloc);
        defer { unsafe { alloc.free(stmts); } }
        for (vs of stmts) {
            const decls = try vs.getDeclarations(alloc);
            defer { unsafe { alloc.free(decls); } }
            for (d of decls) {
                try out.append(alloc, d);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getVariableDeclaration(*_, name: string): VariableDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() != .VariableStatement) continue;
            const vs = VariableStatement{ node: n };
            if (list := vs.getDeclarationList()) {
                for (did of list.getChildIds()) {
                    const dn = Node{ tree: &_.tree, id: did };
                    if (dn.getKind() == .VariableDeclaration) {
                        const vd = VariableDeclaration{ node: dn };
                        if (strEq(vd.getName(), name)) return vd;
                    }
                }
            }
        }
        return null;
    }

    pub fn getModules(*_, alloc: std.mem.Allocator): ![]ModuleDeclaration {
        let out = std.ArrayListUnmanaged(ModuleDeclaration).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ModuleDeclaration) try out.append(alloc, ModuleDeclaration{ node: n });
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getModule(*_, name: string): ModuleDeclaration? {
        const root = _.tree.getRootNode() orelse return null;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (n.getKind() == .ModuleDeclaration) {
                const m = ModuleDeclaration{ node: n };
                if (strEq(m.getName(), name)) return m;
            }
        }
        return null;
    }

    /// Collect all exported top-level declarations (classes, interfaces, functions, enums, type aliases, variables).
    pub fn getExportedDeclarations(*_, alloc: std.mem.Allocator): ![]ExportedDeclarationEntry {
        let out = std.ArrayListUnmanaged(ExportedDeclarationEntry).empty;
        errdefer out.deinit(alloc);
        const root = _.tree.getRootNode() orelse return try out.toOwnedSlice(alloc);
        for (cid of root.getChildIds()) {
            const n = Node{ tree: &_.tree, id: cid };
            if (!n.hasModifier(ModifierFlags.Export)) continue;
            const k = n.getKind();
            if (k == .VariableStatement) {
                const vs = VariableStatement{ node: n };
                const decls = try vs.getDeclarations(alloc);
                defer { unsafe { alloc.free(decls); } }
                for (d of decls) {
                    try out.append(alloc, ExportedDeclarationEntry{ name: d.getName(), node: d.node });
                }
            } else if (name_node := n.getNameNode()) {
                try out.append(alloc, ExportedDeclarationEntry{ name: name_node.getText(), node: n });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    // ==================== Text & AST Mutations ====================

    /// Replace the entire file content and re-parse the AST.
    pub fn replaceWithText(*_, new_text: string): !void {
        let new_tree = try parseSourceFile(_.alloc, new_text);
        _.tree.deinit();
        _.tree = new_tree;
        _.is_saved = false;
    }

    /// Insert text at byte offset `pos`.
    pub fn insertText(*_, pos: usize, text: string): !void {
        const updated = try insertTextAt(_.alloc, _.tree.source_text, pos, text);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
    }

    /// Replace byte range `[start, end)` with `text`.
    pub fn replaceText(*_, start: usize, end: usize, text: string): !void {
        const updated = try replaceTextRange(_.alloc, _.tree.source_text, start, end, text);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
    }

    /// Remove byte range `[start, end)`.
    pub fn removeText(*_, start: usize, end: usize): !void {
        const updated = try removeTextRange(_.alloc, _.tree.source_text, start, end);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
    }

    /// Apply a batch of non-overlapping text changes.
    pub fn applyTextChanges(*_, changes: []const TextChange): !void {
        const updated = try manipApplyTextChanges(_.alloc, _.tree.source_text, changes);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
    }

    /// Append raw statement text to the end of the file.
    pub fn addStatements(*_, statements_text: string): !void {
        const nl = _.manipulation_settings.getNewLineKindAsString();
        let buf = OwnedBytes.init(_.alloc);
        try buf.appendSlice(_.tree.source_text);
        if (buf.items.len > 0 and !std.mem.endsWith(u8, buf.items, nl)) {
            try buf.appendSlice(nl);
        }
        try buf.appendSlice(statements_text);
        if (!std.mem.endsWith(u8, buf.items, nl)) {
            try buf.appendSlice(nl);
        }
        try _.replaceWithText(buf.items);
    }

    /// Append a declaration with blank-line separation from existing content.
    fn appendDeclarationText(*_, decl_text: string): !void {
        const nl = _.manipulation_settings.getNewLineKindAsString();
        let buf = OwnedBytes.init(_.alloc);
        const existing = std.mem.trimEnd(u8, _.tree.source_text, " \t\r\n");
        if (existing.len > 0) {
            try buf.appendSlice(existing);
            try buf.appendSlice(nl);
            try buf.appendSlice(nl);
        }
        try buf.appendSlice(decl_text);
        if (!std.mem.endsWith(u8, buf.items, nl)) {
            try buf.appendSlice(nl);
        }
        try _.replaceWithText(buf.items);
    }

    /// Add an import declaration (inserted after existing imports, or at top of file).
    pub fn addImportDeclaration(*_, structure: ImportDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        const nl = _.manipulation_settings.getNewLineKindAsString();
        try writer.write(nl);

        // Find end of last existing import
        let insert_pos: usize = 0;
        let has_imports = false;
        if (root := _.tree.getRootNode()) {
            for (cid of root.getChildIds()) {
                const n = Node{ tree: &_.tree, id: cid };
                if (n.getKind() == .ImportDeclaration) {
                    insert_pos = n.getEnd();
                    has_imports = true;
                }
            }
        }
        if (has_imports) {
            while (insert_pos < _.tree.source_text.len and
                (_.tree.source_text[insert_pos] == ' ' or _.tree.source_text[insert_pos] == '\t'))
            {
                insert_pos += 1;
            }
            if (insert_pos < _.tree.source_text.len and _.tree.source_text[insert_pos] == '\r') insert_pos += 1;
            if (insert_pos < _.tree.source_text.len and _.tree.source_text[insert_pos] == '\n') insert_pos += 1;
        } else if (_.tree.source_text.len > 0) {
            try writer.write(nl);
        }

        try _.insertText(insert_pos, writer.getText());
    }

    pub fn removeImportDeclaration(*_, module_specifier: string): !bool {
        const imp = _.getImportDeclaration(module_specifier) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, imp.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addExportDeclaration(*_, structure: ExportDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn addExportAssignment(*_, structure: ExportAssignmentStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn addFunction(*_, structure: FunctionDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn removeFunction(*_, name: string): !bool {
        const f = _.getFunction(name) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, f.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addClass(*_, structure: ClassDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn removeClass(*_, name: string): !bool {
        const cls = _.getClass(name) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, cls.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addClassProperty(*_, class_name: string, prop: PropertyDeclarationStructure): !bool {
        const cls = _.getClass(class_name) orelse return false;
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try prop.write(&writer);
        const updated = try insertInsideBlockNode(_.alloc, _.tree.source_text, cls.node, writer.getText(), _.manipulation_settings);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addClassMethod(*_, class_name: string, method: MethodDeclarationStructure): !bool {
        const cls = _.getClass(class_name) orelse return false;
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try method.write(&writer);
        const updated = try insertInsideBlockNode(_.alloc, _.tree.source_text, cls.node, writer.getText(), _.manipulation_settings);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addInterface(*_, structure: InterfaceDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn removeInterface(*_, name: string): !bool {
        const iface = _.getInterface(name) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, iface.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addInterfaceProperty(*_, interface_name: string, prop: PropertySignatureStructure): !bool {
        const iface = _.getInterface(interface_name) orelse return false;
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try prop.write(&writer);
        const updated = try insertInsideBlockNode(_.alloc, _.tree.source_text, iface.node, writer.getText(), _.manipulation_settings);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addTypeAlias(*_, structure: TypeAliasDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn removeTypeAlias(*_, name: string): !bool {
        const ta = _.getTypeAlias(name) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, ta.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addEnum(*_, structure: EnumDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn removeEnum(*_, name: string): !bool {
        const en = _.getEnum(name) orelse return false;
        const updated = try removeNodeFromText(_.alloc, _.tree.source_text, en.node);
        defer { unsafe { _.alloc.free(updated); } }
        try _.replaceWithText(updated);
        return true;
    }

    pub fn addVariableStatement(*_, structure: VariableStatementStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    pub fn addModule(*_, structure: ModuleDeclarationStructure): !void {
        let writer = CodeBlockWriter.init(_.alloc, _.manipulation_settings.toWriterOptions());
        defer writer.deinit();
        try structure.write(&writer);
        try _.appendDeclarationText(writer.getText());
    }

    /// Rename all occurrences of identifier `old_name` to `new_name` in this file.
    pub fn renameSymbol(*_, old_name: string, new_name: string): usize! {
        const res = try renameSymbolInText(_.alloc, _.tree.source_text, old_name, new_name);
        defer { unsafe { _.alloc.free(res.new_text); } }
        if (res.occurrences_renamed > 0) {
            try _.replaceWithText(res.new_text);
        }
        return res.occurrences_renamed;
    }

    /// Organize, merge, sort, and prune unused imports in this file.
    pub fn organizeImports(*_): !void {
        const organized = try organizeImportsInText(_.alloc, _.tree.source_text, _.manipulation_settings);
        defer { unsafe { _.alloc.free(organized); } }
        try _.replaceWithText(organized);
    }

    /// Format this file's text using `FormatCodeSettings`.
    pub fn formatText(*_, settings_opt: FormatCodeSettings?): !void {
        const fmt = settings_opt orelse FormatCodeSettings.fromManipulationSettings(_.manipulation_settings);
        const formatted = try formatSourceText(_.alloc, _.tree.source_text, fmt);
        defer { unsafe { _.alloc.free(formatted); } }
        try _.replaceWithText(formatted);
    }

    /// Persist this file's current text into an `InMemoryFileSystemHost`.
    pub fn saveToHost(*_, fs: *InMemoryFileSystemHost): !void {
        try fs.writeFileSync(_.file_path, _.tree.source_text);
        _.is_saved = true;
    }

    /// Emit JS and/or `.d.ts` for this file into a `MemoryEmitResult`.
    pub fn emitToMemory(*_, alloc: std.mem.Allocator, opts: CompilerOptions): MemoryEmitResult! {
        let res = MemoryEmitResult.init(alloc);
        errdefer res.deinit();
        if (opts.no_emit or _.isDeclarationFile()) {
            res.emit_skipped = true;
            return res;
        }
        if (!opts.emit_declaration_only) {
            const js_path = try computeEmitFilePath(alloc, _.file_path, opts, ".js");
            errdefer { unsafe { alloc.free(js_path); } }
            const js_text = try emitJavaScript(alloc, &_.tree, opts);
            try res.files.append(alloc, EmittedFile{
                file_path: js_path,
                text: js_text,
            });
        }
        if (opts.declaration or opts.emit_declaration_only) {
            const dts_path = try computeEmitFilePath(alloc, _.file_path, opts, ".d.ts");
            errdefer { unsafe { alloc.free(dts_path); } }
            const dts_text = try emitDeclarationFile(alloc, &_.tree);
            try res.files.append(alloc, EmittedFile{
                file_path: dts_path,
                text: dts_text,
            });
        }
        return res;
    }
}
