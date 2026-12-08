// Automated AST refactoring, code-action transforms, and cross-file symbol reference finder.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags, NodeFlags, Scope } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { Scanner } from "./scanner.cp";
import { AstTree, Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration,
    PropertyDeclaration, MethodDeclaration, VariableStatement, nodeNameText,
} from "./ast_declarations.cp";
import {
    InterfaceDeclarationStructure, PropertySignatureStructure, MethodSignatureStructure,
    ParameterDeclarationStructure, PropertyDeclarationStructure, MethodDeclarationStructure,
} from "./structures.cp";
import { TextChange, applyTextChanges, removeNodeFromText } from "./manipulation.cp";
import { SourceFile } from "./source_file.cp";
import { Project } from "./project.cp";
import { StructureExtractor } from "./structure_printers.cp";
const std = @import("std");

/// Single symbol reference location mirroring ts-morph `ReferenceEntry`.
pub struct ReferenceEntry {
    file_path: string = "",
    start: usize = 0,
    end: usize = 0,
    line: usize = 1,
    column: usize = 1,
    is_definition: bool = false,
    is_write_access: bool = false,

    pub fn getFilePath(): string { return _.file_path; }
    pub fn getStart(): usize { return _.start; }
    pub fn getEnd(): usize { return _.end; }
    pub fn getLineNumber(): usize { return _.line; }
    pub fn getColumnNumber(): usize { return _.column; }
    pub fn isDefinition(): bool { return _.is_definition; }
    pub fn isWriteAccess(): bool { return _.is_write_access; }
}

/// Find all identifier references to `symbol_name` in a single `SourceFile`.
pub fn findSymbolReferencesInFile(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    symbol_name: string,
): ![]ReferenceEntry {
    let out = std.ArrayListUnmanaged(ReferenceEntry).empty;
    errdefer out.deinit(alloc);

    if (symbol_name.len == 0) return try out.toOwnedSlice(alloc);
    const src = sf.getFullText();

    let scanner = Scanner.init(src);
    let scan_res = try scanner.scanAll(alloc);
    defer scan_res.deinit(alloc);

    const toks = scan_res.tokens.items;
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const tok = toks[i];
        if (tok.kind != .Identifier) continue;
        if (!strEq(tok.getText(src), symbol_name)) continue;

        // Classify definition vs write access vs read access from neighboring tokens
        const prev_kind: SyntaxKind = if (i > 0) toks[i - 1].kind else .Unknown;
        const next_kind: SyntaxKind = if (i + 1 < toks.len) toks[i + 1].kind else .Unknown;

        const is_def = prev_kind == .FunctionKeyword or prev_kind == .ClassKeyword or
            prev_kind == .InterfaceKeyword or prev_kind == .EnumKeyword or
            prev_kind == .TypeKeyword or prev_kind == .ConstKeyword or
            prev_kind == .LetKeyword or prev_kind == .VarKeyword;

        const is_write = is_def or next_kind == .EqualsToken or
            next_kind == .PlusEqualsToken or next_kind == .MinusEqualsToken or
            next_kind == .PlusPlusToken or next_kind == .MinusMinusToken;

        try out.append(alloc, ReferenceEntry{
            file_path: sf.getFilePath(),
            start: tok.start,
            end: tok.end,
            line: @intCast(tok.line),
            column: @intCast(tok.column),
            is_definition: is_def,
            is_write_access: is_write,
        });
    }
    return try out.toOwnedSlice(alloc);
}

/// Find all identifier references to `symbol_name` across every `SourceFile` in a `Project`.
pub fn findSymbolReferencesInProject(
    alloc: std.mem.Allocator,
    project: *Project,
    symbol_name: string,
): ![]ReferenceEntry {
    let all = std.ArrayListUnmanaged(ReferenceEntry).empty;
    errdefer all.deinit(alloc);

    for (sf of project.getSourceFiles()) {
        const file_refs = try findSymbolReferencesInFile(alloc, sf, symbol_name);
        defer alloc.free(file_refs);
        for (r of file_refs) {
            try all.append(alloc, r);
        }
    }
    return try all.toOwnedSlice(alloc);
}

/// Extract a TypeScript `interface` from a class's public properties and methods.
pub fn extractInterfaceFromClass(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    class_name: string,
    interface_name: string,
): !([]u8)? {
    const cls = sf.getClass(class_name) orelse return null;

    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const a = ext.allocator();

    const prop_nodes = try cls.getProperties(a);
    let iface_props = std.ArrayListUnmanaged(PropertySignatureStructure).empty;
    for (p of prop_nodes) {
        if (p.isStatic()) continue;
        if (sc := p.getScope()) {
            if (sc == .Private or sc == .Protected) continue;
        }
        try iface_props.append(a, PropertySignatureStructure{
            name: p.getName(),
            type_text: p.getTypeText() orelse "any",
            has_question_token: p.hasQuestionToken(),
            is_readonly: p.isReadonly(),
        });
    }

    const m_nodes = try cls.getMethods(a);
    let iface_methods = std.ArrayListUnmanaged(MethodSignatureStructure).empty;
    for (m of m_nodes) {
        if (m.isStatic()) continue;
        if (sc := m.getScope()) {
            if (sc == .Private or sc == .Protected) continue;
        }
        const params = try ext.extractParameters(m.node);
        const tps = try ext.extractTypeParameters(m.node);
        try iface_methods.append(a, MethodSignatureStructure{
            name: m.getName(),
            has_question_token: m.hasQuestionToken(),
            type_parameters: tps,
            parameters: params,
            return_type: m.getReturnTypeText() orelse "void",
        });
    }

    const iface_struct = InterfaceDeclarationStructure{
        name: interface_name,
        is_exported: cls.isExported(),
        properties: iface_props.items,
        methods: iface_methods.items,
    };

    let writer = CodeBlockWriter.init(alloc, sf.manipulation_settings.toWriterOptions());
    defer writer.deinit();
    try iface_struct.write(&writer);
    return try writer.toOwnedSlice();
}

/// Toggle `export ` modifier on a top-level named declaration (function, class, interface, enum, type alias).
pub fn setDeclarationExported(sf: *SourceFile, name: string, exported: bool): !bool {
    const root = sf.getRootNode() orelse return false;
    for (cid of root.getChildIds()) {
        const n = Node{ tree: &sf.tree, id: cid };
        const k = n.getKind();
        if (k != .FunctionDeclaration and k != .ClassDeclaration and
            k != .InterfaceDeclaration and k != .EnumDeclaration and
            k != .TypeAliasDeclaration)
        {
            continue;
        }
        if (!strEq(nodeNameText(n), name)) continue;

        const currently_exported = n.hasModifier(ModifierFlags.Export);
        if (currently_exported == exported) return true;

        if (exported) {
            try sf.insertText(n.getStart(), "export ");
        } else {
            const text = n.getText();
            if (std.mem.startsWith(u8, text, "export ")) {
                try sf.removeText(n.getStart(), n.getStart() + "export ".len);
            }
        }
        return true;
    }
    return false;
}

/// Reorder members of a class into canonical ts-morph order:
/// 1. Static properties, 2. Instance properties, 3. Constructors,
/// 4. Getters/Setters, 5. Static methods, 6. Instance methods.
pub fn sortClassMembers(alloc: std.mem.Allocator, sf: *SourceFile, class_name: string): !bool {
    const cls = sf.getClass(class_name) orelse return false;
    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const a = ext.allocator();

    let cls_struct = try ext.extractClass(cls);

    // Sort properties: static first, then alphabetical
    let props_mut = try a.dupe(PropertyDeclarationStructure, cls_struct.properties);
    let i: usize = 1;
    while (i < props_mut.len) : (i += 1) {
        const key = props_mut[i];
        let j = i;
        while (j > 0 and comparePropOrder(props_mut[j - 1], key) == .gt) : (j -= 1) {
            props_mut[j] = props_mut[j - 1];
        }
        props_mut[j] = key;
    }
    cls_struct.properties = props_mut;

    // Sort methods: static first, then alphabetical
    let methods_mut = try a.dupe(MethodDeclarationStructure, cls_struct.methods);
    i = 1;
    while (i < methods_mut.len) : (i += 1) {
        const key = methods_mut[i];
        let j = i;
        while (j > 0 and compareMethodOrder(methods_mut[j - 1], key) == .gt) : (j -= 1) {
            methods_mut[j] = methods_mut[j - 1];
        }
        methods_mut[j] = key;
    }
    cls_struct.methods = methods_mut;

    let writer = CodeBlockWriter.init(alloc, sf.manipulation_settings.toWriterOptions());
    defer writer.deinit();
    try cls_struct.write(&writer);

    try sf.replaceText(cls.node.getStart(), cls.node.getEnd(), writer.getText());
    return true;
}

fn comparePropOrder(a: PropertyDeclarationStructure, b: PropertyDeclarationStructure): std.math.Order {
    if (a.is_static != b.is_static) return if (a.is_static) .lt else .gt;
    return std.mem.order(u8, a.name, b.name);
}

fn compareMethodOrder(a: MethodDeclarationStructure, b: MethodDeclarationStructure): std.math.Order {
    if (a.is_static != b.is_static) return if (a.is_static) .lt else .gt;
    return std.mem.order(u8, a.name, b.name);
}

/// Convert a named `function foo(a: T): R { ... }` into `const foo = (a: T): R => { ... };`.
pub fn convertFunctionToArrow(alloc: std.mem.Allocator, sf: *SourceFile, func_name: string): !bool {
    const f = sf.getFunction(func_name) orelse return false;
    const name = f.getName() orelse return false;

    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const s = try ext.extractFunction(f);

    let writer = CodeBlockWriter.init(alloc, sf.manipulation_settings.toWriterOptions());
    defer writer.deinit();

    if (s.is_exported) try writer.write("export ");
    try writer.write("const ");
    try writer.write(name);
    try writer.write(" = ");
    if (s.is_async) try writer.write("async ");
    try writer.write("(");
    let i: usize = 0;
    while (i < s.parameters.len) : (i += 1) {
        if (i > 0) try writer.write(", ");
        try s.parameters[i].write(&writer);
    }
    try writer.write(")");
    if (s.return_type.len > 0) {
        try writer.write(": ");
        try writer.write(s.return_type);
    }
    try writer.write(" =>");
    try writer.writeBlockBody(s.statements);
    try writer.write(";");

    try sf.replaceText(f.node.getStart(), f.node.getEnd(), writer.getText());
    return true;
}

/// Make all properties in an interface optional (`?`) or required (remove `?`).
pub fn setInterfacePropertiesOptional(
    alloc: std.mem.Allocator,
    sf: *SourceFile,
    interface_name: string,
    optional: bool,
): !bool {
    const iface = sf.getInterface(interface_name) orelse return false;
    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const a = ext.allocator();

    let s = try ext.extractInterface(iface);
    let props_mut = try a.dupe(PropertySignatureStructure, s.properties);
    let i: usize = 0;
    while (i < props_mut.len) : (i += 1) {
        props_mut[i].has_question_token = optional;
    }
    s.properties = props_mut;

    let writer = CodeBlockWriter.init(alloc, sf.manipulation_settings.toWriterOptions());
    defer writer.deinit();
    try s.write(&writer);

    try sf.replaceText(iface.node.getStart(), iface.node.getEnd(), writer.getText());
    return true;
}

/// Infer and insert missing return type annotations on top-level functions in `sf`.
/// Returns the number of functions updated.
pub fn addMissingReturnTypes(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const funcs = try sf.getFunctions(alloc);
    defer alloc.free(funcs);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    for (f of funcs) {
        if (f.getReturnTypeNode() != null) continue;
        const body = f.getBody() orelse continue;

        // Infer return type from first ReturnStatement descendant
        let inferred: string = "void";
        if (ret_node := body.getFirstDescendantByKind(.ReturnStatement)) {
            if (expr := ret_node.getExtraNode()) {
                inferred = switch (expr.getKind()) {
                    .StringLiteral, .NoSubstitutionTemplateLiteral, .TemplateExpression => "string",
                    .NumericLiteral => "number",
                    .TrueKeyword, .FalseKeyword => "boolean",
                    .NullKeyword => "null",
                    .ArrayLiteralExpression => "unknown[]",
                    .ObjectLiteralExpression => "Record<string, unknown>",
                    else => "unknown",
                };
            }
        }
        const final_ret = if (f.isAsync()) (if (strEq(inferred, "void")) "Promise<void>" else "Promise<unknown>") else inferred;
        const insert_pos = body.getStart();

        // Insert `: <type> ` immediately before `{`
        const ann = try std.fmt.allocPrint(alloc, ": {s} ", .{final_ret});
        // Note: trim any space right before `{` by replacing from previous non-space char
        const src = sf.getFullText();
        let pos = insert_pos;
        while (pos > f.node.getStart() and (src[pos - 1] == ' ' or src[pos - 1] == '\t')) {
            pos -= 1;
        }
        try changes.append(alloc, TextChange{
            start: pos,
            end: insert_pos,
            new_text: ann,
        });
    }

    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    for (c of changes.items) {
        alloc.free(c.new_text);
    }
    return count;
}

/// Remove all empty statements (`;`) at the top level of a `SourceFile`.
pub fn removeEmptyStatements(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const root = sf.getRootNode() orelse return 0;
    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    for (cid of root.getChildIds()) {
        const n = Node{ tree: &sf.tree, id: cid };
        if (n.getKind() == .EmptyStatement) {
            try changes.append(alloc, TextChange{
                start: n.getStart(),
                end: n.getEnd(),
                new_text: "",
            });
        }
    }
    const count = changes.items.len;
    if (count > 0) {
        try sf.applyTextChanges(changes.items);
    }
    return count;
}

/// Remove non-exported top-level variable statements whose variable name is never referenced elsewhere in the file.
pub fn removeUnusedTopLevelVariables(alloc: std.mem.Allocator, sf: *SourceFile): usize! {
    const vss = try sf.getVariableStatements(alloc);
    defer alloc.free(vss);

    let removed: usize = 0;
    let to_remove = std.ArrayListUnmanaged(TextChange).empty;
    defer to_remove.deinit(alloc);

    for (vs of vss) {
        if (vs.isExported()) continue;
        const decls = try vs.getDeclarations(alloc);
        defer alloc.free(decls);
        if (decls.len != 1) continue;
        const name = decls[0].getName();
        if (name.len == 0) continue;

        const refs = try findSymbolReferencesInFile(alloc, sf, name);
        defer alloc.free(refs);
        if (refs.len <= 1) {
            try to_remove.append(alloc, TextChange{
                start: vs.node.getStart(),
                end: vs.node.getEnd(),
                new_text: "",
            });
            removed += 1;
        }
    }

    if (to_remove.items.len > 0) {
        try sf.applyTextChanges(to_remove.items);
    }
    return removed;
}
