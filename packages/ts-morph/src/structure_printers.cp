// AST-to-Structure extraction, PrintNodeOptions, and AST pretty-printing mirroring ts-morph.
import { strEq } from "cap:ascii";
import {
    SyntaxKind, ModifierFlags, NodeFlags, IndentationText, NewLineKind, QuoteKind, Scope,
    VariableDeclarationKind, ModuleDeclarationKind,
} from "./syntax_kind.cp";
import { CodeBlockWriter, CodeBlockWriterOptions } from "./code_writer.cp";
import { AstTree, Node } from "./ast_node.cp";
import {
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration, TypeAliasDeclaration,
    EnumDeclaration, EnumMember, VariableStatement, VariableDeclaration, ModuleDeclaration,
    PropertyDeclaration, PropertySignature, MethodDeclaration, MethodSignature,
    ConstructorDeclaration, GetAccessorDeclaration, SetAccessorDeclaration,
    ParameterDeclaration, TypeParameterDeclaration, Decorator, nodeNameText, nodeTypeText,
} from "./ast_declarations.cp";
import {
    ImportDeclaration, ImportSpecifier, ExportDeclaration, ExportSpecifier, ExportAssignment,
} from "./ast_modules.cp";
import {
    StructureKind, JSDocStructure, JSDocTagStructure, DecoratorStructure,
    TypeParameterDeclarationStructure, ParameterDeclarationStructure,
    ImportSpecifierStructure, ImportDeclarationStructure,
    ExportSpecifierStructure, ExportDeclarationStructure, ExportAssignmentStructure,
    PropertyDeclarationStructure, PropertySignatureStructure,
    MethodSignatureStructure, MethodDeclarationStructure, ConstructorDeclarationStructure,
    GetAccessorDeclarationStructure, SetAccessorDeclarationStructure,
    FunctionDeclarationStructure, ClassDeclarationStructure, InterfaceDeclarationStructure,
    TypeAliasDeclarationStructure, EnumMemberStructure, EnumDeclarationStructure,
    VariableDeclarationStructure, VariableStatementStructure, ModuleDeclarationStructure,
    SourceFileStructure,
} from "./structures.cp";
import { SourceFile } from "./source_file.cp";
const std = @import("std");

/// Options for `printNode` / `AstPrinter` mirroring ts-morph `PrintNodeOptions`.
pub struct PrintNodeOptions {
    new_line_kind: NewLineKind = .LineFeed,
    indentation_text: IndentationText = .FourSpaces,
    quote_kind: QuoteKind = .Double,
    remove_comments: bool = false,
    omit_trailing_semicolon: bool = false,

    pub fn toWriterOptions(): CodeBlockWriterOptions {
        return CodeBlockWriterOptions.fromSettings(_.indentation_text, _.new_line_kind, _.quote_kind);
    }
}

/// Arena-backed extraction context so extracted Structure slices can be freed in one call.
pub struct StructureExtractor {
    arena: std.heap.ArenaAllocator,

    pub static fn init(backing_alloc: std.mem.Allocator): StructureExtractor {
        return StructureExtractor{
            arena: std.heap.ArenaAllocator.init(backing_alloc),
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    /// Extract DecoratorStructure slice from a parent declaration node.
    pub fn extractDecorators(*_, node: Node): ![]DecoratorStructure {
        const alloc = _.allocator();
        let out = std.ArrayListUnmanaged(DecoratorStructure).empty;
        for (cid of node.getChildIds()) {
            const ch = Node{ tree: node.tree, id: cid };
            if (ch.getKind() != .Decorator) continue;
            const dec_wrap = Decorator{ node: ch };
            const arg_nodes = try dec_wrap.getArguments(alloc);
            let args = try unsafe { alloc.alloc(string, arg_nodes.len) };
            let i: usize = 0;
            while (i < arg_nodes.len) : (i += 1) {
                args[i] = arg_nodes[i].getText();
            }
            try out.append(alloc, DecoratorStructure{
                name: dec_wrap.getFullName(),
                arguments: args,
                is_decorator_factory: dec_wrap.isDecoratorFactory(),
            });
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Extract TypeParameterDeclarationStructure slice from a declaration node.
    pub fn extractTypeParameters(*_, node: Node): ![]TypeParameterDeclarationStructure {
        const alloc = _.allocator();
        let out = std.ArrayListUnmanaged(TypeParameterDeclarationStructure).empty;
        for (cid of node.getChildIds()) {
            const ch = Node{ tree: node.tree, id: cid };
            if (ch.getKind() != .TypeParameter) continue;
            const tp = TypeParameterDeclaration{ node: ch };
            try out.append(alloc, TypeParameterDeclarationStructure{
                name: tp.getName(),
                constraint: if (c := tp.getConstraint()) c.getText() else "",
                default_type: if (d := tp.getDefault()) d.getText() else "",
                is_const: tp.isConst(),
                variance_in: tp.hasInModifier(),
                variance_out: tp.hasOutModifier(),
            });
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Extract ParameterDeclarationStructure slice from a function/method/constructor node.
    pub fn extractParameters(*_, node: Node): ![]ParameterDeclarationStructure {
        const alloc = _.allocator();
        let out = std.ArrayListUnmanaged(ParameterDeclarationStructure).empty;
        for (cid of node.getChildIds()) {
            const ch = Node{ tree: node.tree, id: cid };
            if (ch.getKind() != .Parameter) continue;
            const p = ParameterDeclaration{ node: ch };
            const decs = try _.extractDecorators(ch);
            try out.append(alloc, ParameterDeclarationStructure{
                name: p.getName(),
                type_text: p.getTypeText() orelse "",
                initializer: if (in_node := p.getInitializer()) in_node.getText() else "",
                has_question_token: p.hasQuestionToken(),
                is_rest_parameter: p.isRestParameter(),
                is_readonly: p.isReadonly(),
                is_override: p.isOverride(),
                scope: p.getScope(),
                decorators: decs,
            });
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Extract ImportDeclarationStructure from an ImportDeclaration node.
    pub fn extractImport(*_, imp: ImportDeclaration): ImportDeclarationStructure! {
        const alloc = _.allocator();
        const named_nodes = try imp.getNamedImports(alloc);
        let named = try unsafe { alloc.alloc(ImportSpecifierStructure, named_nodes.len) };
        let i: usize = 0;
        while (i < named_nodes.len) : (i += 1) {
            named[i] = ImportSpecifierStructure{
                name: named_nodes[i].getName(),
                alias: named_nodes[i].getAlias() orelse "",
                is_type_only: named_nodes[i].isTypeOnly(),
            };
        }
        return ImportDeclarationStructure{
            is_type_only: imp.isTypeOnly(),
            default_import: imp.getDefaultImportName() orelse "",
            namespace_import: imp.getNamespaceImportName() orelse "",
            named_imports: named,
            module_specifier: imp.getModuleSpecifierValue(),
        };
    }

    /// Extract ExportDeclarationStructure from an ExportDeclaration node.
    pub fn extractExport(*_, exp: ExportDeclaration): ExportDeclarationStructure! {
        const alloc = _.allocator();
        const named_nodes = try exp.getNamedExports(alloc);
        let named = try unsafe { alloc.alloc(ExportSpecifierStructure, named_nodes.len) };
        let i: usize = 0;
        while (i < named_nodes.len) : (i += 1) {
            named[i] = ExportSpecifierStructure{
                name: named_nodes[i].getName(),
                alias: named_nodes[i].getAlias() orelse "",
                is_type_only: named_nodes[i].isTypeOnly(),
            };
        }
        return ExportDeclarationStructure{
            is_type_only: exp.isTypeOnly(),
            namespace_export: if (ns := exp.getNamespaceExport()) ns.getText() else "",
            named_exports: named,
            module_specifier: exp.getModuleSpecifierValue() orelse "",
        };
    }

    /// Extract ExportAssignmentStructure from an ExportAssignment node.
    pub fn extractExportAssignment(*_, ea: ExportAssignment): ExportAssignmentStructure {
        * = _;
        return ExportAssignmentStructure{
            is_export_equals: ea.isExportEquals(),
            expression: ea.getExpressionText(),
        };
    }

    /// Extract PropertyDeclarationStructure from a class PropertyDeclaration.
    pub fn extractProperty(*_, prop: PropertyDeclaration): PropertyDeclarationStructure! {
        const decs = try _.extractDecorators(prop.node);
        return PropertyDeclarationStructure{
            name: prop.getName(),
            type_text: prop.getTypeText() orelse "",
            initializer: if (in_node := prop.getInitializer()) in_node.getText() else "",
            has_question_token: prop.hasQuestionToken(),
            has_exclamation_token: prop.hasExclamationToken(),
            is_static: prop.isStatic(),
            is_readonly: prop.isReadonly(),
            is_abstract: prop.isAbstract(),
            is_override: prop.isOverride(),
            has_declare_keyword: prop.hasDeclareKeyword(),
            scope: prop.getScope(),
            decorators: decs,
        };
    }

    /// Extract PropertySignatureStructure from an interface PropertySignature.
    pub fn extractPropertySignature(*_, prop: PropertySignature): PropertySignatureStructure {
        * = _;
        return PropertySignatureStructure{
            name: prop.getName(),
            type_text: prop.getTypeText() orelse "",
            has_question_token: prop.hasQuestionToken(),
            is_readonly: prop.isReadonly(),
        };
    }

    /// Extract MethodSignatureStructure from an interface MethodSignature.
    pub fn extractMethodSignature(*_, m: MethodSignature): MethodSignatureStructure! {
        const tps = try _.extractTypeParameters(m.node);
        const params = try _.extractParameters(m.node);
        return MethodSignatureStructure{
            name: m.getName(),
            has_question_token: m.hasQuestionToken(),
            type_parameters: tps,
            parameters: params,
            return_type: m.getReturnTypeText() orelse "",
        };
    }

    /// Extract MethodDeclarationStructure from a class MethodDeclaration.
    pub fn extractMethod(*_, m: MethodDeclaration): MethodDeclarationStructure! {
        const decs = try _.extractDecorators(m.node);
        const tps = try _.extractTypeParameters(m.node);
        const params = try _.extractParameters(m.node);
        return MethodDeclarationStructure{
            name: m.getName(),
            has_question_token: m.hasQuestionToken(),
            is_static: m.isStatic(),
            is_async: m.isAsync(),
            is_generator: m.isGenerator(),
            is_abstract: m.isAbstract(),
            is_override: m.isOverride(),
            scope: m.getScope(),
            type_parameters: tps,
            parameters: params,
            return_type: m.getReturnTypeText() orelse "",
            statements: m.getBodyText() orelse "",
            decorators: decs,
        };
    }

    /// Extract ConstructorDeclarationStructure from a class ConstructorDeclaration.
    pub fn extractConstructor(*_, ctor: ConstructorDeclaration): ConstructorDeclarationStructure! {
        const params = try _.extractParameters(ctor.node);
        return ConstructorDeclarationStructure{
            scope: ctor.getScope(),
            parameters: params,
            statements: ctor.getBodyText() orelse "",
        };
    }

    /// Extract GetAccessorDeclarationStructure from a class GetAccessorDeclaration.
    pub fn extractGetAccessor(*_, ga: GetAccessorDeclaration): GetAccessorDeclarationStructure! {
        const decs = try _.extractDecorators(ga.node);
        return GetAccessorDeclarationStructure{
            name: ga.getName(),
            is_static: ga.isStatic(),
            is_abstract: ga.isAbstract(),
            scope: ga.getScope(),
            return_type: ga.getReturnTypeText() orelse "",
            statements: ga.getBodyText() orelse "",
            decorators: decs,
        };
    }

    /// Extract SetAccessorDeclarationStructure from a class SetAccessorDeclaration.
    pub fn extractSetAccessor(*_, sa: SetAccessorDeclaration): SetAccessorDeclarationStructure! {
        const decs = try _.extractDecorators(sa.node);
        const params = try _.extractParameters(sa.node);
        return SetAccessorDeclarationStructure{
            name: sa.getName(),
            is_static: sa.isStatic(),
            is_abstract: sa.isAbstract(),
            scope: sa.getScope(),
            parameters: params,
            statements: sa.getBodyText() orelse "",
            decorators: decs,
        };
    }

    /// Extract FunctionDeclarationStructure from a FunctionDeclaration.
    pub fn extractFunction(*_, f: FunctionDeclaration): FunctionDeclarationStructure! {
        const tps = try _.extractTypeParameters(f.node);
        const params = try _.extractParameters(f.node);
        return FunctionDeclarationStructure{
            name: f.getName() orelse "",
            is_exported: f.isExported(),
            is_default_export: f.isDefaultExport(),
            has_declare_keyword: f.hasDeclareKeyword(),
            is_async: f.isAsync(),
            is_generator: f.isGenerator(),
            is_overload: f.isOverload(),
            type_parameters: tps,
            parameters: params,
            return_type: f.getReturnTypeText() orelse "",
            statements: f.getBodyText() orelse "",
        };
    }

    /// Extract ClassDeclarationStructure from a ClassDeclaration.
    pub fn extractClass(*_, cls: ClassDeclaration): ClassDeclarationStructure! {
        const alloc = _.allocator();
        const decs = try _.extractDecorators(cls.node);
        const tps = try _.extractTypeParameters(cls.node);

        const impl_nodes = try cls.getImplements(alloc);
        let impls = try unsafe { alloc.alloc(string, impl_nodes.len) };
        let ii: usize = 0;
        while (ii < impl_nodes.len) : (ii += 1) {
            impls[ii] = impl_nodes[ii].getText();
        }

        const prop_nodes = try cls.getProperties(alloc);
        let props = try unsafe { alloc.alloc(PropertyDeclarationStructure, prop_nodes.len) };
        let pi: usize = 0;
        while (pi < prop_nodes.len) : (pi += 1) {
            props[pi] = try _.extractProperty(prop_nodes[pi]);
        }

        const ctor_nodes = try cls.getConstructors(alloc);
        let ctors = try unsafe { alloc.alloc(ConstructorDeclarationStructure, ctor_nodes.len) };
        let ci: usize = 0;
        while (ci < ctor_nodes.len) : (ci += 1) {
            ctors[ci] = try _.extractConstructor(ctor_nodes[ci]);
        }

        const ga_nodes = try cls.getGetAccessors(alloc);
        let gas = try unsafe { alloc.alloc(GetAccessorDeclarationStructure, ga_nodes.len) };
        let gi: usize = 0;
        while (gi < ga_nodes.len) : (gi += 1) {
            gas[gi] = try _.extractGetAccessor(ga_nodes[gi]);
        }

        const sa_nodes = try cls.getSetAccessors(alloc);
        let sas = try unsafe { alloc.alloc(SetAccessorDeclarationStructure, sa_nodes.len) };
        let si: usize = 0;
        while (si < sa_nodes.len) : (si += 1) {
            sas[si] = try _.extractSetAccessor(sa_nodes[si]);
        }

        const m_nodes = try cls.getMethods(alloc);
        let methods = try unsafe { alloc.alloc(MethodDeclarationStructure, m_nodes.len) };
        let mi: usize = 0;
        while (mi < m_nodes.len) : (mi += 1) {
            methods[mi] = try _.extractMethod(m_nodes[mi]);
        }

        return ClassDeclarationStructure{
            name: cls.getName() orelse "",
            is_exported: cls.isExported(),
            is_default_export: cls.isDefaultExport(),
            has_declare_keyword: cls.hasDeclareKeyword(),
            is_abstract: cls.isAbstract(),
            extends_clause: if (ext := cls.getExtends()) ext.getText() else "",
            implements_clauses: impls,
            type_parameters: tps,
            decorators: decs,
            properties: props,
            ctors: ctors,
            get_accessors: gas,
            set_accessors: sas,
            methods: methods,
        };
    }

    /// Extract InterfaceDeclarationStructure from an InterfaceDeclaration.
    pub fn extractInterface(*_, iface: InterfaceDeclaration): InterfaceDeclarationStructure! {
        const alloc = _.allocator();
        const tps = try _.extractTypeParameters(iface.node);

        const ext_nodes = try iface.getExtends(alloc);
        let exts = try unsafe { alloc.alloc(string, ext_nodes.len) };
        let ei: usize = 0;
        while (ei < ext_nodes.len) : (ei += 1) {
            exts[ei] = ext_nodes[ei].getText();
        }

        const prop_nodes = try iface.getProperties(alloc);
        let props = try unsafe { alloc.alloc(PropertySignatureStructure, prop_nodes.len) };
        let pi: usize = 0;
        while (pi < prop_nodes.len) : (pi += 1) {
            props[pi] = _.extractPropertySignature(prop_nodes[pi]);
        }

        const m_nodes = try iface.getMethods(alloc);
        let methods = try unsafe { alloc.alloc(MethodSignatureStructure, m_nodes.len) };
        let mi: usize = 0;
        while (mi < m_nodes.len) : (mi += 1) {
            methods[mi] = try _.extractMethodSignature(m_nodes[mi]);
        }

        return InterfaceDeclarationStructure{
            name: iface.getName(),
            is_exported: iface.isExported(),
            is_default_export: iface.isDefaultExport(),
            has_declare_keyword: iface.hasDeclareKeyword(),
            extends_clauses: exts,
            type_parameters: tps,
            properties: props,
            methods: methods,
        };
    }

    /// Extract TypeAliasDeclarationStructure from a TypeAliasDeclaration.
    pub fn extractTypeAlias(*_, ta: TypeAliasDeclaration): TypeAliasDeclarationStructure! {
        const tps = try _.extractTypeParameters(ta.node);
        return TypeAliasDeclarationStructure{
            name: ta.getName(),
            is_exported: ta.isExported(),
            has_declare_keyword: ta.hasDeclareKeyword(),
            type_parameters: tps,
            type_text: ta.getTypeText(),
        };
    }

    /// Extract EnumDeclarationStructure from an EnumDeclaration.
    pub fn extractEnum(*_, en: EnumDeclaration): EnumDeclarationStructure! {
        const alloc = _.allocator();
        const m_nodes = try en.getMembers(alloc);
        let members = try unsafe { alloc.alloc(EnumMemberStructure, m_nodes.len) };
        let i: usize = 0;
        while (i < m_nodes.len) : (i += 1) {
            members[i] = EnumMemberStructure{
                name: m_nodes[i].getName(),
                initializer: m_nodes[i].getValueText() orelse "",
            };
        }
        return EnumDeclarationStructure{
            name: en.getName(),
            is_const: en.isConstEnum(),
            is_exported: en.isExported(),
            has_declare_keyword: en.hasDeclareKeyword(),
            members: members,
        };
    }

    /// Extract VariableStatementStructure from a VariableStatement.
    pub fn extractVariableStatement(*_, vs: VariableStatement): VariableStatementStructure! {
        const alloc = _.allocator();
        const d_nodes = try vs.getDeclarations(alloc);
        let decls = try unsafe { alloc.alloc(VariableDeclarationStructure, d_nodes.len) };
        let i: usize = 0;
        while (i < d_nodes.len) : (i += 1) {
            decls[i] = VariableDeclarationStructure{
                name: d_nodes[i].getName(),
                type_text: d_nodes[i].getTypeText() orelse "",
                initializer: if (in_node := d_nodes[i].getInitializer()) in_node.getText() else "",
                has_exclamation_token: d_nodes[i].hasExclamationToken(),
            };
        }
        return VariableStatementStructure{
            declaration_kind: vs.getDeclarationKind(),
            is_exported: vs.isExported(),
            has_declare_keyword: vs.hasDeclareKeyword(),
            declarations: decls,
        };
    }

    /// Extract a full `SourceFileStructure` from a `SourceFile`.
    pub fn extractSourceFile(*_, sf: *SourceFile): SourceFileStructure! {
        const alloc = _.allocator();

        const imp_nodes = try sf.getImportDeclarations(alloc);
        let imps = try unsafe { alloc.alloc(ImportDeclarationStructure, imp_nodes.len) };
        let i: usize = 0;
        while (i < imp_nodes.len) : (i += 1) imps[i] = try _.extractImport(imp_nodes[i]);

        const exp_nodes = try sf.getExportDeclarations(alloc);
        let exps = try unsafe { alloc.alloc(ExportDeclarationStructure, exp_nodes.len) };
        i = 0;
        while (i < exp_nodes.len) : (i += 1) exps[i] = try _.extractExport(exp_nodes[i]);

        const ta_nodes = try sf.getTypeAliases(alloc);
        let tas = try unsafe { alloc.alloc(TypeAliasDeclarationStructure, ta_nodes.len) };
        i = 0;
        while (i < ta_nodes.len) : (i += 1) tas[i] = try _.extractTypeAlias(ta_nodes[i]);

        const iface_nodes = try sf.getInterfaces(alloc);
        let ifaces = try unsafe { alloc.alloc(InterfaceDeclarationStructure, iface_nodes.len) };
        i = 0;
        while (i < iface_nodes.len) : (i += 1) ifaces[i] = try _.extractInterface(iface_nodes[i]);

        const enum_nodes = try sf.getEnums(alloc);
        let enums = try unsafe { alloc.alloc(EnumDeclarationStructure, enum_nodes.len) };
        i = 0;
        while (i < enum_nodes.len) : (i += 1) enums[i] = try _.extractEnum(enum_nodes[i]);

        const cls_nodes = try sf.getClasses(alloc);
        let classes = try unsafe { alloc.alloc(ClassDeclarationStructure, cls_nodes.len) };
        i = 0;
        while (i < cls_nodes.len) : (i += 1) classes[i] = try _.extractClass(cls_nodes[i]);

        const fn_nodes = try sf.getFunctions(alloc);
        let funcs = try unsafe { alloc.alloc(FunctionDeclarationStructure, fn_nodes.len) };
        i = 0;
        while (i < fn_nodes.len) : (i += 1) funcs[i] = try _.extractFunction(fn_nodes[i]);

        const vs_nodes = try sf.getVariableStatements(alloc);
        let vss = try unsafe { alloc.alloc(VariableStatementStructure, vs_nodes.len) };
        i = 0;
        while (i < vs_nodes.len) : (i += 1) vss[i] = try _.extractVariableStatement(vs_nodes[i]);

        return SourceFileStructure{
            imports: imps,
            exports: exps,
            type_aliases: tas,
            interfaces: ifaces,
            enums: enums,
            classes: classes,
            functions: funcs,
            variable_statements: vss,
        };
    }
}

/// Pretty-print any AST `Node` into normalized TypeScript source using `PrintNodeOptions`.
pub fn printNode(alloc: std.mem.Allocator, node: Node, opts: PrintNodeOptions): []u8! {
    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();

    let writer = CodeBlockWriter.init(alloc, opts.toWriterOptions());
    defer writer.deinit();

    const k = node.getKind();
    if (k == .ImportDeclaration) {
        const s = try ext.extractImport(ImportDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .ExportDeclaration) {
        const s = try ext.extractExport(ExportDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .ExportAssignment) {
        const s = ext.extractExportAssignment(ExportAssignment{ node: node });
        try s.write(&writer);
    } else if (k == .FunctionDeclaration) {
        const s = try ext.extractFunction(FunctionDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .ClassDeclaration) {
        const s = try ext.extractClass(ClassDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .InterfaceDeclaration) {
        const s = try ext.extractInterface(InterfaceDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .TypeAliasDeclaration) {
        const s = try ext.extractTypeAlias(TypeAliasDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .EnumDeclaration) {
        const s = try ext.extractEnum(EnumDeclaration{ node: node });
        try s.write(&writer);
    } else if (k == .VariableStatement) {
        const s = try ext.extractVariableStatement(VariableStatement{ node: node });
        try s.write(&writer);
    } else {
        try writer.write(node.getText());
    }

    if (opts.omit_trailing_semicolon) {
        let slice = writer.buf.items;
        if (slice.len > 0 and slice[slice.len - 1] == ';') {
            writer.buf.items.len -= 1;
        }
    }
    return try writer.toOwnedSlice();
}

/// Pretty-print an entire `SourceFile` by round-tripping through `SourceFileStructure`.
pub fn printSourceFile(alloc: std.mem.Allocator, sf: *SourceFile, opts: PrintNodeOptions): []u8! {
    let ext = StructureExtractor.init(alloc);
    defer ext.deinit();
    const s = try ext.extractSourceFile(sf);
    let writer = CodeBlockWriter.init(alloc, opts.toWriterOptions());
    defer writer.deinit();
    try s.write(&writer);
    return try writer.toOwnedSlice();
}
