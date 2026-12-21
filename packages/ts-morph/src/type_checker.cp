// TypeScript TypeChecker, Type, Symbol, Signature, and Diagnostic static analysis engine.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags, NodeFlags } from "./syntax_kind.cp";
import { AstTree, Node, NodeId, NO_NODE } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, TypeAliasDeclaration,
    EnumDeclaration, VariableStatement, nodeNameText, nodeTypeText,
} from "./ast_declarations.cp";
import { ImportDeclaration, resolveModuleSpecifier } from "./ast_modules.cp";
import { InMemoryFileSystemHost } from "./vfs.cp";
const std = @import("std");

/// TypeScript TypeFlags bitmask mirroring `ts.TypeFlags`.
pub struct TypeFlags {
    pub const Any: u32 = 1 << 0;
    pub const Unknown: u32 = 1 << 1;
    pub const String: u32 = 1 << 2;
    pub const Number: u32 = 1 << 3;
    pub const Boolean: u32 = 1 << 4;
    pub const Enum: u32 = 1 << 5;
    pub const BigInt: u32 = 1 << 6;
    pub const StringLiteral: u32 = 1 << 7;
    pub const NumberLiteral: u32 = 1 << 8;
    pub const BooleanLiteral: u32 = 1 << 9;
    pub const EnumLiteral: u32 = 1 << 10;
    pub const BigIntLiteral: u32 = 1 << 11;
    pub const ESSymbol: u32 = 1 << 12;
    pub const Void: u32 = 1 << 14;
    pub const Undefined: u32 = 1 << 15;
    pub const Null: u32 = 1 << 16;
    pub const Never: u32 = 1 << 17;
    pub const TypeParameter: u32 = 1 << 18;
    pub const Object: u32 = 1 << 19;
    pub const Union: u32 = 1 << 20;
    pub const Intersection: u32 = 1 << 21;
    pub const Array: u32 = 1 << 22;
    pub const Tuple: u32 = 1 << 23;
    pub const Function: u32 = 1 << 24;
    pub const Class: u32 = 1 << 25;
    pub const Interface: u32 = 1 << 26;
}

/// TypeScript SymbolFlags bitmask mirroring `ts.SymbolFlags`.
pub struct SymbolFlags {
    pub const None: u32 = 0;
    pub const FunctionScopedVariable: u32 = 1 << 0;
    pub const BlockScopedVariable: u32 = 1 << 1;
    pub const Property: u32 = 1 << 2;
    pub const EnumMember: u32 = 1 << 3;
    pub const Function: u32 = 1 << 4;
    pub const Class: u32 = 1 << 5;
    pub const Interface: u32 = 1 << 6;
    pub const ConstEnum: u32 = 1 << 7;
    pub const RegularEnum: u32 = 1 << 8;
    pub const ValueModule: u32 = 1 << 9;
    pub const NamespaceModule: u32 = 1 << 10;
    pub const TypeLiteral: u32 = 1 << 11;
    pub const ObjectLiteral: u32 = 1 << 12;
    pub const Method: u32 = 1 << 13;
    pub const Constructor: u32 = 1 << 14;
    pub const GetAccessor: u32 = 1 << 15;
    pub const SetAccessor: u32 = 1 << 16;
    pub const Signature: u32 = 1 << 17;
    pub const TypeParameter: u32 = 1 << 18;
    pub const TypeAlias: u32 = 1 << 19;
    pub const Alias: u32 = 1 << 21;
    pub const Variable: u32 = (1 << 0) | (1 << 1);
    pub const Enum: u32 = (1 << 7) | (1 << 8);
}

/// Diagnostic severity category mirroring `ts.DiagnosticCategory`.
pub enum DiagnosticCategory(u8) {
    Warning = 0,
    Error = 1,
    Suggestion = 2,
    Message = 3,

    pub fn name(): string {
        return switch (_) {
            .Warning => "warning",
            .Error => "error",
            .Suggestion => "suggestion",
            .Message => "message",
        };
    }
}

/// Compiler / static-analysis diagnostic mirroring ts-morph `Diagnostic`.
pub struct Diagnostic {
    file_path: string = "",
    start: usize = 0,
    length: usize = 0,
    line: usize = 1,
    column: usize = 1,
    code: u32 = 0,
    category: DiagnosticCategory = .Error,
    message_text: string = "",

    pub fn getCode(): u32 { return _.code; }
    pub fn getCategory(): DiagnosticCategory { return _.category; }
    pub fn getMessageText(): string { return _.message_text; }
    pub fn getStart(): usize { return _.start; }
    pub fn getLength(): usize { return _.length; }
    pub fn getLineNumber(): usize { return _.line; }
    pub fn getColumnNumber(): usize { return _.column; }
    pub fn getSourceFilePath(): string { return _.file_path; }

    pub fn format(alloc: std.mem.Allocator): string! {
        if (_.file_path.len > 0) {
            return try std.fmt.allocPrint(
                alloc,
                "{s}({d},{d}): {s} TS{d}: {s}",
                .{ _.file_path, _.line, _.column, _.category.name(), _.code, _.message_text },
            );
        }
        return try std.fmt.allocPrint(
            alloc,
            "{s} TS{d}: {s}",
            .{ _.category.name(), _.code, _.message_text },
        );
    }
}

/// TypeScript static type representation mirroring ts-morph `Type`.
pub struct Type {
    text: string = "any",
    flags: u32 = TypeFlags.Any,
    element_type: string = "",

    pub static fn fromText(raw: string): Type {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len == 0 or strEq(t, "any")) return Type{ text: "any", flags: TypeFlags.Any };
        if (strEq(t, "unknown")) return Type{ text: "unknown", flags: TypeFlags.Unknown };
        if (strEq(t, "string")) return Type{ text: "string", flags: TypeFlags.String };
        if (strEq(t, "number")) return Type{ text: "number", flags: TypeFlags.Number };
        if (strEq(t, "boolean")) return Type{ text: "boolean", flags: TypeFlags.Boolean };
        if (strEq(t, "bigint")) return Type{ text: "bigint", flags: TypeFlags.BigInt };
        if (strEq(t, "symbol")) return Type{ text: "symbol", flags: TypeFlags.ESSymbol };
        if (strEq(t, "void")) return Type{ text: "void", flags: TypeFlags.Void };
        if (strEq(t, "undefined")) return Type{ text: "undefined", flags: TypeFlags.Undefined };
        if (strEq(t, "null")) return Type{ text: "null", flags: TypeFlags.Null };
        if (strEq(t, "never")) return Type{ text: "never", flags: TypeFlags.Never };
        if (strEq(t, "object")) return Type{ text: "object", flags: TypeFlags.Object };
        if (strEq(t, "true") or strEq(t, "false")) return Type{ text: t, flags: TypeFlags.BooleanLiteral };

        // String literal type
        if (t.len >= 2 and ((t[0] == '"' and t[t.len - 1] == '"') or (t[0] == '\'' and t[t.len - 1] == '\''))) {
            return Type{ text: t, flags: TypeFlags.StringLiteral };
        }
        // Top-level union
        if (hasTopLevelDelimiter(t, '|')) {
            return Type{ text: t, flags: TypeFlags.Union };
        }
        // Top-level intersection
        if (hasTopLevelDelimiter(t, '&')) {
            return Type{ text: t, flags: TypeFlags.Intersection };
        }
        // Array `T[]`
        if (std.mem.endsWith(u8, t, "[]")) {
            return Type{
                text: t,
                flags: TypeFlags.Array | TypeFlags.Object,
                element_type: t[0 .. t.len - 2],
            };
        }
        // `Array<T>` / `ReadonlyArray<T>`
        if (std.mem.startsWith(u8, t, "Array<") and std.mem.endsWith(u8, t, ">")) {
            return Type{
                text: t,
                flags: TypeFlags.Array | TypeFlags.Object,
                element_type: t[6 .. t.len - 1],
            };
        }
        // Tuple `[A, B]`
        if (t.len >= 2 and t[0] == '[' and t[t.len - 1] == ']') {
            return Type{ text: t, flags: TypeFlags.Tuple | TypeFlags.Object };
        }
        // Function type `(...) => R`
        if (std.mem.indexOf(u8, t, "=>") != null) {
            return Type{ text: t, flags: TypeFlags.Function | TypeFlags.Object };
        }
        return Type{ text: t, flags: TypeFlags.Object };
    }

    pub fn getText(): string { return _.text; }
    pub fn getFlags(): u32 { return _.flags; }
    pub fn isAny(): bool { return (_.flags & TypeFlags.Any) != 0; }
    pub fn isUnknown(): bool { return (_.flags & TypeFlags.Unknown) != 0; }
    pub fn isString(): bool { return (_.flags & TypeFlags.String) != 0; }
    pub fn isStringLiteral(): bool { return (_.flags & TypeFlags.StringLiteral) != 0; }
    pub fn isNumber(): bool { return (_.flags & TypeFlags.Number) != 0; }
    pub fn isNumberLiteral(): bool { return (_.flags & TypeFlags.NumberLiteral) != 0; }
    pub fn isBoolean(): bool { return (_.flags & TypeFlags.Boolean) != 0; }
    pub fn isBooleanLiteral(): bool { return (_.flags & TypeFlags.BooleanLiteral) != 0; }
    pub fn isVoid(): bool { return (_.flags & TypeFlags.Void) != 0; }
    pub fn isUndefined(): bool { return (_.flags & TypeFlags.Undefined) != 0; }
    pub fn isNull(): bool { return (_.flags & TypeFlags.Null) != 0; }
    pub fn isNever(): bool { return (_.flags & TypeFlags.Never) != 0; }
    pub fn isObject(): bool { return (_.flags & TypeFlags.Object) != 0; }
    pub fn isArray(): bool { return (_.flags & TypeFlags.Array) != 0; }
    pub fn isTuple(): bool { return (_.flags & TypeFlags.Tuple) != 0; }
    pub fn isUnion(): bool { return (_.flags & TypeFlags.Union) != 0; }
    pub fn isIntersection(): bool { return (_.flags & TypeFlags.Intersection) != 0; }
    pub fn isClass(): bool { return (_.flags & TypeFlags.Class) != 0; }
    pub fn isInterface(): bool { return (_.flags & TypeFlags.Interface) != 0; }
    pub fn isEnum(): bool { return (_.flags & TypeFlags.Enum) != 0; }

    pub fn isNullable(): bool {
        if (_.isNull() or _.isUndefined()) return true;
        if (_.isUnion()) {
            return std.mem.indexOf(u8, _.text, "null") != null or
                std.mem.indexOf(u8, _.text, "undefined") != null;
        }
        return false;
    }

    pub fn getArrayElementType(): Type? {
        if (!_.isArray() or _.element_type.len == 0) return null;
        return Type.fromText(_.element_type);
    }

    pub fn getUnionTypes(alloc: std.mem.Allocator): ![]Type {
        if (!_.isUnion()) {
            let single = try unsafe { alloc.alloc(Type, 1) };
            single[0] = _;
            return single;
        }
        let parts = std.ArrayListUnmanaged(Type).empty;
        errdefer parts.deinit(alloc);
        let depth: usize = 0;
        let seg_start: usize = 0;
        let i: usize = 0;
        while (i < _.text.len) : (i += 1) {
            const ch = _.text[i];
            if (ch == '(' or ch == '[' or ch == '{' or ch == '<') {
                depth += 1;
            } else if (ch == ')' or ch == ']' or ch == '}' or ch == '>') {
                if (depth > 0) depth -= 1;
            } else if (ch == '|' and depth == 0) {
                try parts.append(alloc, Type.fromText(_.text[seg_start..i]));
                seg_start = i + 1;
            }
        }
        if (seg_start <= _.text.len) {
            try parts.append(alloc, Type.fromText(_.text[seg_start..]));
        }
        return try parts.toOwnedSlice(alloc);
    }

    /// Structural assignability check (`source.isAssignableTo(target)`).
    pub fn isAssignableTo(target: Type): bool {
        if (target.isAny() or target.isUnknown() or _.isAny() or _.isNever()) return true;
        if (strEq(_.text, target.text)) return true;
        if (_.isStringLiteral() and target.isString()) return true;
        if (_.isNumberLiteral() and target.isNumber()) return true;
        if (_.isBooleanLiteral() and target.isBoolean()) return true;
        if (target.isUnion()) {
            // Check if _.text appears as a union member of target
            let it = std.mem.splitScalar(u8, target.text, '|');
            while (member := it.next()) {
                const m = Type.fromText(member);
                if (_.isAssignableTo(m)) return true;
            }
        }
        return false;
    }
}

/// Symbol entry representing a named declaration in the TypeChecker symbol table.
pub struct Symbol {
    name: string = "",
    flags: u32 = SymbolFlags.None,
    file_path: string = "",
    node_id: NodeId = NO_NODE,
    type_text: string = "any",
    is_exported: bool = false,

    pub fn getName(): string { return _.name; }
    pub fn getFlags(): u32 { return _.flags; }
    pub fn getFilePath(): string { return _.file_path; }
    pub fn getDeclaredType(): Type { return Type.fromText(_.type_text); }
    pub fn isExported(): bool { return _.is_exported; }
}

/// Call signature representation for functions and methods.
pub struct Signature {
    name: string = "",
    param_names: []const string = [],
    return_type: Type = Type{ text: "void", flags: TypeFlags.Void },

    pub fn getReturnType(): Type { return _.return_type; }
}

/// Cross-file TypeScript TypeChecker and static diagnostic engine.
pub struct TypeChecker {
    alloc: std.mem.Allocator,
    symbols: std.ArrayListUnmanaged(Symbol) = std.ArrayListUnmanaged(Symbol).empty,

    pub static fn init(alloc: std.mem.Allocator): TypeChecker {
        return TypeChecker{ alloc: alloc };
    }

    pub fn deinit(*_) {
        _.symbols.deinit(_.alloc);
    }

    pub fn clear(*_) {
        _.symbols.clearRetainingCapacity();
    }

    /// Index all top-level declarations from a parsed `AstTree`.
    pub fn indexSourceTree(*_, file_path: string, tree: *AstTree): !void {
        const root = tree.getRootNode() orelse return;
        for (cid of root.getChildIds()) {
            const n = Node{ tree: tree, id: cid };
            const k = n.getKind();
            const is_exp = n.hasModifier(ModifierFlags.Export);
            if (k == .FunctionDeclaration) {
                const f = FunctionDeclaration{ node: n };
                if (name := f.getName()) {
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: SymbolFlags.Function,
                        file_path: file_path,
                        node_id: cid,
                        type_text: f.getReturnTypeText() orelse "void",
                        is_exported: is_exp,
                    });
                }
            } else if (k == .ClassDeclaration) {
                const c = ClassDeclaration{ node: n };
                if (name := c.getName()) {
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: SymbolFlags.Class,
                        file_path: file_path,
                        node_id: cid,
                        type_text: name,
                        is_exported: is_exp,
                    });
                }
            } else if (k == .InterfaceDeclaration) {
                const iface = InterfaceDeclaration{ node: n };
                const name = iface.getName();
                if (name.len > 0) {
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: SymbolFlags.Interface,
                        file_path: file_path,
                        node_id: cid,
                        type_text: name,
                        is_exported: is_exp,
                    });
                }
            } else if (k == .TypeAliasDeclaration) {
                const ta = TypeAliasDeclaration{ node: n };
                const name = ta.getName();
                if (name.len > 0) {
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: SymbolFlags.TypeAlias,
                        file_path: file_path,
                        node_id: cid,
                        type_text: ta.getTypeText(),
                        is_exported: is_exp,
                    });
                }
            } else if (k == .EnumDeclaration) {
                const en = EnumDeclaration{ node: n };
                const name = en.getName();
                if (name.len > 0) {
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: if (en.isConstEnum()) SymbolFlags.ConstEnum else SymbolFlags.RegularEnum,
                        file_path: file_path,
                        node_id: cid,
                        type_text: name,
                        is_exported: is_exp,
                    });
                }
            } else if (k == .VariableStatement) {
                const vs = VariableStatement{ node: n };
                const decls = try vs.getDeclarations(_.alloc);
                defer { unsafe { _.alloc.free(decls); } }
                for (d of decls) {
                    const name = d.getName();
                    if (name.len == 0) continue;
                    const ty_str = d.getTypeText() orelse inferNodeTypeText(d.getInitializer());
                    try _.symbols.append(_.alloc, Symbol{
                        name: name,
                        flags: SymbolFlags.BlockScopedVariable,
                        file_path: file_path,
                        node_id: d.node.id,
                        type_text: ty_str,
                        is_exported: is_exp,
                    });
                }
            }
        }
    }

    /// Look up a symbol by name across all indexed files.
    pub fn getSymbolByName(name: string): Symbol? {
        for (sym of _.symbols.items) {
            if (strEq(sym.name, name)) return sym;
        }
        return null;
    }

    /// Look up a symbol in a specific source file.
    pub fn getSymbolInFile(file_path: string, name: string): Symbol? {
        for (sym of _.symbols.items) {
            if (strEq(sym.file_path, file_path) and strEq(sym.name, name)) return sym;
        }
        return null;
    }

    /// Return all exported symbols of a given file.
    pub fn getExportsOfFile(alloc: std.mem.Allocator, file_path: string): ![]Symbol {
        let out = std.ArrayListUnmanaged(Symbol).empty;
        errdefer out.deinit(alloc);
        for (sym of _.symbols.items) {
            if (sym.is_exported and strEq(sym.file_path, file_path)) {
                try out.append(alloc, sym);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Infer or resolve the `Type` of any AST `Node`.
    pub fn getTypeAtLocation(node: Node): Type {
        // Explicit type annotation on node
        if (t := nodeTypeText(node)) {
            return Type.fromText(t);
        }
        const k = node.getKind();
        if (k == .StringLiteral or k == .NoSubstitutionTemplateLiteral or k == .TemplateExpression) {
            return Type{ text: "string", flags: TypeFlags.String };
        }
        if (k == .NumericLiteral) {
            return Type{ text: "number", flags: TypeFlags.Number };
        }
        if (k == .BigIntLiteral) {
            return Type{ text: "bigint", flags: TypeFlags.BigInt };
        }
        if (k == .TrueKeyword or k == .FalseKeyword) {
            return Type{ text: "boolean", flags: TypeFlags.Boolean };
        }
        if (k == .NullKeyword) {
            return Type{ text: "null", flags: TypeFlags.Null };
        }
        if (k == .Identifier) {
            const name = node.getText();
            if (strEq(name, "undefined")) return Type{ text: "undefined", flags: TypeFlags.Undefined };
            if (sym := _.getSymbolByName(name)) {
                return sym.getDeclaredType();
            }
        }
        if (k == .VariableDeclaration or k == .PropertyDeclaration) {
            if (init_node := node.getExtraNode()) {
                return _.getTypeAtLocation(init_node);
            }
        }
        if (k == .ClassDeclaration) {
            return Type{ text: nodeNameText(node), flags: TypeFlags.Class | TypeFlags.Object };
        }
        if (k == .InterfaceDeclaration) {
            return Type{ text: nodeNameText(node), flags: TypeFlags.Interface | TypeFlags.Object };
        }
        if (k == .EnumDeclaration) {
            return Type{ text: nodeNameText(node), flags: TypeFlags.Enum };
        }
        if (k == .ArrayLiteralExpression) {
            return Type{ text: "any[]", flags: TypeFlags.Array | TypeFlags.Object, element_type: "any" };
        }
        if (k == .ObjectLiteralExpression) {
            return Type{ text: "object", flags: TypeFlags.Object };
        }
        if (k == .ArrowFunction or k == .FunctionDeclaration) {
            return Type{ text: "Function", flags: TypeFlags.Function | TypeFlags.Object };
        }
        if (k == .BinaryExpression) {
            const op = node.raw().operator_kind;
            if (op == .EqualsEqualsToken or op == .EqualsEqualsEqualsToken or
                op == .ExclamationEqualsToken or op == .ExclamationEqualsEqualsToken or
                op == .LessThanToken or op == .GreaterThanToken or
                op == .LessThanEqualsToken or op == .GreaterThanEqualsToken or
                op == .InstanceOfKeyword or op == .InKeyword)
            {
                return Type{ text: "boolean", flags: TypeFlags.Boolean };
            }
            if (op == .MinusToken or op == .AsteriskToken or op == .SlashToken or op == .PercentToken) {
                return Type{ text: "number", flags: TypeFlags.Number };
            }
            if (lhs := node.getAuxNode()) {
                return _.getTypeAtLocation(lhs);
            }
        }
        return Type{ text: "any", flags: TypeFlags.Any };
    }

    /// Run static diagnostics on a parsed `AstTree` (syntax errors, duplicate declarations, unresolved relative imports, noImplicitAny).
    pub fn collectDiagnostics(
        alloc: std.mem.Allocator,
        file_path: string,
        tree: *AstTree,
        fs: *const InMemoryFileSystemHost,
        base_url: string,
        no_implicit_any: bool,
        out: *std.ArrayListUnmanaged(Diagnostic),
    ): !void {
        * = _;
        // 1. Parse diagnostics
        for (pd of tree.diagnostics.items) {
            try out.append(alloc, Diagnostic{
                file_path: file_path,
                start: pd.pos,
                length: pd.length,
                line: pd.line,
                column: pd.column,
                code: pd.code,
                category: .Error,
                message_text: pd.message,
            });
        }

        const root = tree.getRootNode() orelse return;
        let seen_names = std.ArrayListUnmanaged(string).empty;
        defer seen_names.deinit(alloc);

        for (cid of root.getChildIds()) {
            const n = Node{ tree: tree, id: cid };
            const k = n.getKind();

            // 2. Unresolved relative imports
            if (k == .ImportDeclaration) {
                const imp = ImportDeclaration{ node: n };
                if (imp.isModuleSpecifierRelative()) {
                    const spec = imp.getModuleSpecifierValue();
                    const resolved = try resolveModuleSpecifier(alloc, fs, file_path, spec, base_url);
                    if (r := resolved) {
                        unsafe { alloc.free(r); }
                    } else {
                        const lc = tree.getLineAndColumnAtPos(n.getStart());
                        try out.append(alloc, Diagnostic{
                            file_path: file_path,
                            start: n.getStart(),
                            length: n.getWidth(),
                            line: lc.line,
                            column: lc.column,
                            code: 2307,
                            category: .Error,
                            message_text: "Cannot find module or its corresponding type declarations.",
                        });
                    }
                }
            }

            // 3. Duplicate top-level declarations (classes, enums, type aliases, variables)
            if (k == .ClassDeclaration or k == .EnumDeclaration or k == .TypeAliasDeclaration) {
                const name = nodeNameText(n);
                if (name.len > 0) {
                    let is_dup = false;
                    for (prev of seen_names.items) {
                        if (strEq(prev, name)) {
                            is_dup = true;
                            break;
                        }
                    }
                    if (is_dup) {
                        const lc = tree.getLineAndColumnAtPos(n.getStart());
                        try out.append(alloc, Diagnostic{
                            file_path: file_path,
                            start: n.getStart(),
                            length: n.getWidth(),
                            line: lc.line,
                            column: lc.column,
                            code: 2300,
                            category: .Error,
                            message_text: "Duplicate identifier.",
                        });
                    } else {
                        try seen_names.append(alloc, name);
                    }
                }
            }

            // 4. `noImplicitAny` check on function parameters
            if (no_implicit_any and k == .FunctionDeclaration) {
                const f = FunctionDeclaration{ node: n };
                const params = try f.getParameters(alloc);
                defer { unsafe { alloc.free(params); } }
                for (p of params) {
                    if (p.getTypeNode() == null and !p.hasInitializer()) {
                        const lc = tree.getLineAndColumnAtPos(p.node.getStart());
                        try out.append(alloc, Diagnostic{
                            file_path: file_path,
                            start: p.node.getStart(),
                            length: p.node.getWidth(),
                            line: lc.line,
                            column: lc.column,
                            code: 7006,
                            category: .Error,
                            message_text: "Parameter implicitly has an 'any' type.",
                        });
                    }
                }
            }
        }
    }
}

fn inferNodeTypeText(node_opt: Node?): string {
    const n = node_opt orelse return "any";
    return switch (n.getKind()) {
        .StringLiteral, .NoSubstitutionTemplateLiteral, .TemplateExpression => "string",
        .NumericLiteral => "number",
        .BigIntLiteral => "bigint",
        .TrueKeyword, .FalseKeyword => "boolean",
        .NullKeyword => "null",
        .ArrayLiteralExpression => "any[]",
        .ObjectLiteralExpression => "object",
        .ArrowFunction, .FunctionDeclaration => "Function",
        else => "any",
    };
}

fn hasTopLevelDelimiter(text: string, delim: u8): bool {
    let depth: usize = 0;
    for (ch of text) {
        if (ch == '(' or ch == '[' or ch == '{' or ch == '<') {
            depth += 1;
        } else if (ch == ')' or ch == ']' or ch == '}' or ch == '>') {
            if (depth > 0) depth -= 1;
        } else if (ch == delim and depth == 0) {
            return true;
        }
    }
    return false;
}
