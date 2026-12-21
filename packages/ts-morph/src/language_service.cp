// TypeScript LanguageService mirroring ts-morph's `LanguageService` (definitions, hover, completions, outline, rename, diagnostics).
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags } from "./syntax_kind.cp";
import { Scanner, Token } from "./scanner.cp";
import { AstTree, Node, NodeId, NO_NODE } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, EnumDeclaration,
    TypeAliasDeclaration, VariableStatement, nodeNameText,
} from "./ast_declarations.cp";
import { TypeChecker, Diagnostic, SymbolFlags } from "./type_checker.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
import { ReferenceEntry, findSymbolReferencesInProject } from "./refactor.cp";
const std = @import("std");

/// Symbol classification kind for LanguageService completions, hover, and navigation items.
pub enum ScriptElementKind {
    Unknown,
    Keyword,
    Module,
    Class,
    Interface,
    Type,
    Enum,
    EnumMember,
    Variable,
    Function,
    MemberFunction,
    MemberVariable,
    MemberGetAccessor,
    MemberSetAccessor,
    Constructor,
    Parameter,
    Property,

    pub fn asStr(): string {
        return switch (_) {
            .Unknown => "",
            .Keyword => "keyword",
            .Module => "module",
            .Class => "class",
            .Interface => "interface",
            .Type => "type",
            .Enum => "enum",
            .EnumMember => "enum member",
            .Variable => "var",
            .Function => "function",
            .MemberFunction => "method",
            .MemberVariable => "property",
            .MemberGetAccessor => "getter",
            .MemberSetAccessor => "setter",
            .Constructor => "constructor",
            .Parameter => "parameter",
            .Property => "property",
        };
    }
}

/// Go-to-definition target mirroring ts-morph `DefinitionInfo`.
pub struct DefinitionInfo {
    file_path: string = "",
    name: string = "",
    kind: ScriptElementKind = .Unknown,
    start: usize = 0,
    end: usize = 0,
    line: usize = 1,
    column: usize = 1,
}

/// Hover / quick-info payload mirroring `ts.QuickInfo`.
pub struct QuickInfo {
    kind: ScriptElementKind = .Unknown,
    name: string = "",
    display_text: []u8 = "",
    documentation: []u8 = "",
    start: usize = 0,
    length: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.display_text.len > 0) unsafe { alloc.free(_.display_text); }
        if (_.documentation.len > 0) unsafe { alloc.free(_.documentation); }
    }
}

/// Autocomplete suggestion item mirroring `ts.CompletionEntry`.
pub struct CompletionEntry {
    name: string = "",
    kind: ScriptElementKind = .Unknown,
    sort_text: string = "0",
    detail: string = "",
}

/// Document outline / navigation tree item mirroring `ts.NavigationBarItem`.
pub struct NavigationTreeItem {
    text: string = "",
    kind: ScriptElementKind = .Unknown,
    start: usize = 0,
    end: usize = 0,
    line: usize = 1,
    depth: usize = 0,
}

/// Rename location mirroring ts-morph `RenameLocation`.
pub struct RenameLocation {
    file_path: string = "",
    start: usize = 0,
    end: usize = 0,
    line: usize = 1,
    column: usize = 1,
    prefix_text: string = "",
    suffix_text: string = "",
}

/// Quick-fix / code-action suggestion returned by `LanguageService.getCodeFixesAtPosition`.
pub struct CodeFixAction {
    fix_name: string = "",
    description: string = "",
    file_path: string = "",
    start: usize = 0,
    end: usize = 0,
    replacement: string = "",
}

/// High-level TypeScript LanguageService bound to a `Project`.
pub struct LanguageService {
    project: *Project,

    pub static fn init(project: *Project): LanguageService {
        return LanguageService{ project: project };
    }

    /// Find the identifier token text at byte offset `pos` inside `sf`.
    pub fn getWordAtPosition(alloc: std.mem.Allocator, sf: *SourceFile, pos: usize): !Token? {
        * = _;
        const src = sf.getFullText();
        let scanner = Scanner.init(src);
        let res = try scanner.scanAll(alloc);
        defer res.deinit(alloc);

        for (tok of res.tokens.items) {
            if (pos >= tok.start and pos <= tok.end and tok.kind == .Identifier) {
                return tok;
            }
        }
        return null;
    }

    /// Go to definition for the symbol at `(file_path, pos)`.
    pub fn getDefinitionsAtPosition(
        *_,
        alloc: std.mem.Allocator,
        file_path: string,
        pos: usize,
    ): ![]DefinitionInfo {
        const sf = _.project.getSourceFile(file_path) orelse return try unsafe { alloc.alloc(DefinitionInfo, 0) };
        const tok_opt = try _.getWordAtPosition(alloc, sf, pos);
        const tok = tok_opt orelse return try unsafe { alloc.alloc(DefinitionInfo, 0) };
        const word = tok.getText(sf.getFullText());
        return try _.getDefinitionsByName(alloc, word);
    }

    /// Look up all definitions matching `symbol_name` across the project.
    pub fn getDefinitionsByName(*_, alloc: std.mem.Allocator, symbol_name: string): ![]DefinitionInfo {
        let out = std.ArrayListUnmanaged(DefinitionInfo).empty;
        errdefer out.deinit(alloc);

        for (sf of _.project.getSourceFiles()) {
            const root = sf.getRootNode() orelse continue;
            for (cid of root.getChildIds()) {
                const n = Node{ tree: &sf.tree, id: cid };
                const k = n.getKind();
                if (k == .VariableStatement) {
                    const vs = VariableStatement{ node: n };
                    const decls = try vs.getDeclarations(alloc);
                    defer { unsafe { alloc.free(decls); } }
                    for (d of decls) {
                        if (strEq(d.getName(), symbol_name)) {
                            const lc = sf.getLineAndColumnAtPos(d.node.getStart());
                            try out.append(alloc, DefinitionInfo{
                                file_path: sf.getFilePath(),
                                name: symbol_name,
                                kind: .Variable,
                                start: d.node.getStart(),
                                end: d.node.getEnd(),
                                line: lc.line,
                                column: lc.column,
                            });
                        }
                    }
                    continue;
                }
                const name = nodeNameText(n);
                if (name.len == 0 or !strEq(name, symbol_name)) continue;
                const elem_kind = syntaxKindToScriptElementKind(k);
                const lc = sf.getLineAndColumnAtPos(n.getStart());
                try out.append(alloc, DefinitionInfo{
                    file_path: sf.getFilePath(),
                    name: name,
                    kind: elem_kind,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: lc.line,
                    column: lc.column,
                });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Find all implementations of an interface or abstract class across the project.
    pub fn getImplementationsByName(*_, alloc: std.mem.Allocator, target_name: string): ![]DefinitionInfo {
        let out = std.ArrayListUnmanaged(DefinitionInfo).empty;
        errdefer out.deinit(alloc);

        for (sf of _.project.getSourceFiles()) {
            const classes = try sf.getClasses(alloc);
            defer { unsafe { alloc.free(classes); } }
            for (cls of classes) {
                let matches = false;
                if (ext := cls.getExtends()) {
                    if (strEq(ext.getText(), target_name)) matches = true;
                }
                if (!matches) {
                    const impls = try cls.getImplements(alloc);
                    defer { unsafe { alloc.free(impls); } }
                    for (imp of impls) {
                        if (strEq(imp.getText(), target_name)) {
                            matches = true;
                            break;
                        }
                    }
                }
                if (matches) {
                    const lc = sf.getLineAndColumnAtPos(cls.node.getStart());
                    try out.append(alloc, DefinitionInfo{
                        file_path: sf.getFilePath(),
                        name: cls.getName() orelse "",
                        kind: .Class,
                        start: cls.node.getStart(),
                        end: cls.node.getEnd(),
                        line: lc.line,
                        column: lc.column,
                    });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Compute QuickInfo (hover signature and JSDoc) at `(file_path, pos)`.
    pub fn getQuickInfoAtPosition(*_, alloc: std.mem.Allocator, file_path: string, pos: usize): !QuickInfo? {
        const sf = _.project.getSourceFile(file_path) orelse return null;
        const tok_opt = try _.getWordAtPosition(alloc, sf, pos);
        const tok = tok_opt orelse return null;
        const word = tok.getText(sf.getFullText());

        const tc = try _.project.getTypeChecker();
        const sym = tc.getSymbolByName(word) orelse return null;

        const elem_kind = symbolFlagsToScriptElementKind(sym.flags);
        const display = try std.fmt.allocPrint(
            alloc,
            "({s}) {s}: {s}",
            .{ elem_kind.asStr(), sym.name, sym.type_text },
        );
        return QuickInfo{
            kind: elem_kind,
            name: sym.name,
            display_text: display,
            documentation: "",
            start: tok.start,
            length: tok.end - tok.start,
        };
    }

    /// Compute autocomplete entries at `(file_path, pos)` matching the current identifier prefix.
    pub fn getCompletionsAtPosition(
        *_,
        alloc: std.mem.Allocator,
        file_path: string,
        pos: usize,
    ): ![]CompletionEntry {
        const sf = _.project.getSourceFile(file_path) orelse return try unsafe { alloc.alloc(CompletionEntry, 0) };
        const src = sf.getFullText();

        // Extract identifier prefix ending at `pos`
        const clamped = if (pos > src.len) src.len else pos;
        let p_start = clamped;
        while (p_start > 0) {
            const c = src[p_start - 1];
            if ((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '$') {
                p_start -= 1;
            } else {
                break;
            }
        }
        const prefix = src[p_start..clamped];

        const tc = try _.project.getTypeChecker();
        let entries = std.ArrayListUnmanaged(CompletionEntry).empty;
        errdefer entries.deinit(alloc);

        // 1. Project symbols (prioritize same-file symbols and exported symbols)
        for (sym of tc.symbols.items) {
            if (!sym.is_exported and !strEq(sym.file_path, sf.getFilePath())) continue;
            if (prefix.len > 0 and !std.mem.startsWith(u8, sym.name, prefix)) continue;
            try entries.append(alloc, CompletionEntry{
                name: sym.name,
                kind: symbolFlagsToScriptElementKind(sym.flags),
                sort_text: if (strEq(sym.file_path, sf.getFilePath())) "0" else "1",
                detail: sym.type_text,
            });
        }

        // 2. Common TypeScript keywords
        const keywords: [18]string = .{
            "const", "let", "function", "class", "interface", "type",
            "enum", "export", "import", "return", "async", "await",
            "public", "private", "protected", "readonly", "static", "abstract",
        };
        for (kw of keywords) {
            if (prefix.len > 0 and !std.mem.startsWith(u8, kw, prefix)) continue;
            try entries.append(alloc, CompletionEntry{
                name: kw,
                kind: .Keyword,
                sort_text: "2",
                detail: "keyword",
            });
        }

        return try entries.toOwnedSlice(alloc);
    }

    /// Build a flat document outline / navigation tree for a `SourceFile`.
    pub fn getNavigationTree(*_, alloc: std.mem.Allocator, file_path: string): ![]NavigationTreeItem {
        const sf = _.project.getSourceFile(file_path) orelse return try unsafe { alloc.alloc(NavigationTreeItem, 0) };
        const root = sf.getRootNode() orelse return try unsafe { alloc.alloc(NavigationTreeItem, 0) };

        let items = std.ArrayListUnmanaged(NavigationTreeItem).empty;
        errdefer items.deinit(alloc);

        for (cid of root.getChildIds()) {
            const n = Node{ tree: &sf.tree, id: cid };
            const k = n.getKind();
            if (k == .ClassDeclaration) {
                const cls = ClassDeclaration{ node: n };
                try items.append(alloc, NavigationTreeItem{
                    text: cls.getName() orelse "<anonymous class>",
                    kind: .Class,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: n.getStartLineNumber(),
                    depth: 0,
                });
                const props = try cls.getProperties(alloc);
                defer { unsafe { alloc.free(props); } }
                for (p of props) {
                    try items.append(alloc, NavigationTreeItem{
                        text: p.getName(),
                        kind: .MemberVariable,
                        start: p.node.getStart(),
                        end: p.node.getEnd(),
                        line: p.node.getStartLineNumber(),
                        depth: 1,
                    });
                }
                const methods = try cls.getMethods(alloc);
                defer { unsafe { alloc.free(methods); } }
                for (m of methods) {
                    try items.append(alloc, NavigationTreeItem{
                        text: m.getName(),
                        kind: .MemberFunction,
                        start: m.node.getStart(),
                        end: m.node.getEnd(),
                        line: m.node.getStartLineNumber(),
                        depth: 1,
                    });
                }
            } else if (k == .InterfaceDeclaration) {
                const iface = InterfaceDeclaration{ node: n };
                try items.append(alloc, NavigationTreeItem{
                    text: iface.getName(),
                    kind: .Interface,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: n.getStartLineNumber(),
                    depth: 0,
                });
                const props = try iface.getProperties(alloc);
                defer { unsafe { alloc.free(props); } }
                for (p of props) {
                    try items.append(alloc, NavigationTreeItem{
                        text: p.getName(),
                        kind: .Property,
                        start: p.node.getStart(),
                        end: p.node.getEnd(),
                        line: p.node.getStartLineNumber(),
                        depth: 1,
                    });
                }
            } else if (k == .FunctionDeclaration) {
                const f = FunctionDeclaration{ node: n };
                try items.append(alloc, NavigationTreeItem{
                    text: f.getName() orelse "<anonymous>",
                    kind: .Function,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: n.getStartLineNumber(),
                    depth: 0,
                });
            } else if (k == .EnumDeclaration) {
                const en = EnumDeclaration{ node: n };
                try items.append(alloc, NavigationTreeItem{
                    text: en.getName(),
                    kind: .Enum,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: n.getStartLineNumber(),
                    depth: 0,
                });
            } else if (k == .TypeAliasDeclaration) {
                const ta = TypeAliasDeclaration{ node: n };
                try items.append(alloc, NavigationTreeItem{
                    text: ta.getName(),
                    kind: .Type,
                    start: n.getStart(),
                    end: n.getEnd(),
                    line: n.getStartLineNumber(),
                    depth: 0,
                });
            } else if (k == .VariableStatement) {
                const vs = VariableStatement{ node: n };
                const decls = try vs.getDeclarations(alloc);
                defer { unsafe { alloc.free(decls); } }
                for (d of decls) {
                    try items.append(alloc, NavigationTreeItem{
                        text: d.getName(),
                        kind: .Variable,
                        start: d.node.getStart(),
                        end: d.node.getEnd(),
                        line: d.node.getStartLineNumber(),
                        depth: 0,
                    });
                }
            }
        }
        return try items.toOwnedSlice(alloc);
    }

    /// Find all rename locations across the project for the identifier at `(file_path, pos)`.
    pub fn findRenameLocations(
        *_,
        alloc: std.mem.Allocator,
        file_path: string,
        pos: usize,
    ): ![]RenameLocation {
        const sf = _.project.getSourceFile(file_path) orelse return try unsafe { alloc.alloc(RenameLocation, 0) };
        const tok_opt = try _.getWordAtPosition(alloc, sf, pos);
        const tok = tok_opt orelse return try unsafe { alloc.alloc(RenameLocation, 0) };
        const word = tok.getText(sf.getFullText());

        const refs = try findSymbolReferencesInProject(alloc, _.project, word);
        defer { unsafe { alloc.free(refs); } }

        let out = try unsafe { alloc.alloc(RenameLocation, refs.len) };
        let i: usize = 0;
        while (i < refs.len) : (i += 1) {
            out[i] = RenameLocation{
                file_path: refs[i].file_path,
                start: refs[i].start,
                end: refs[i].end,
                line: refs[i].line,
                column: refs[i].column,
            };
        }
        return out;
    }

    /// Suggest code fixes for diagnostics at a given file path (e.g. adding `: unknown` for TS7006 implicit any).
    pub fn getCodeFixesForFile(*_, alloc: std.mem.Allocator, file_path: string): ![]CodeFixAction {
        const all_diags = try _.project.getPreEmitDiagnostics(alloc);
        defer { unsafe { alloc.free(all_diags); } }

        let fixes = std.ArrayListUnmanaged(CodeFixAction).empty;
        errdefer fixes.deinit(alloc);

        for (d of all_diags) {
            if (!strEq(d.file_path, file_path)) continue;
            if (d.code == 7006) {
                try fixes.append(alloc, CodeFixAction{
                    fix_name: "inferFromUsage",
                    description: "Add explicit ': unknown' type annotation",
                    file_path: file_path,
                    start: d.start + d.length,
                    end: d.start + d.length,
                    replacement: ": unknown",
                });
            }
        }
        return try fixes.toOwnedSlice(alloc);
    }
}

fn syntaxKindToScriptElementKind(k: SyntaxKind): ScriptElementKind {
    return switch (k) {
        .ClassDeclaration => .Class,
        .InterfaceDeclaration => .Interface,
        .FunctionDeclaration => .Function,
        .EnumDeclaration => .Enum,
        .EnumMember => .EnumMember,
        .TypeAliasDeclaration => .Type,
        .VariableDeclaration, .VariableStatement => .Variable,
        .ModuleDeclaration => .Module,
        .MethodDeclaration, .MethodSignature => .MemberFunction,
        .PropertyDeclaration, .PropertySignature => .Property,
        .Constructor => .Constructor,
        .GetAccessor => .MemberGetAccessor,
        .SetAccessor => .MemberSetAccessor,
        .Parameter => .Parameter,
        else => .Unknown,
    };
}

fn symbolFlagsToScriptElementKind(flags: u32): ScriptElementKind {
    if ((flags & SymbolFlags.Class) != 0) return .Class;
    if ((flags & SymbolFlags.Interface) != 0) return .Interface;
    if ((flags & SymbolFlags.Function) != 0) return .Function;
    if ((flags & SymbolFlags.Enum) != 0) return .Enum;
    if ((flags & SymbolFlags.TypeAlias) != 0) return .Type;
    if ((flags & SymbolFlags.Variable) != 0) return .Variable;
    if ((flags & SymbolFlags.Method) != 0) return .MemberFunction;
    if ((flags & SymbolFlags.Property) != 0) return .Property;
    return .Unknown;
}
