// AST StructureKind enum, Structure descriptor types, and CodeBlockWriter structure printers.
import { Scope, VariableDeclarationKind, ModuleDeclarationKind } from "./syntax_kind.cp";
import { CodeBlockWriter, JsDocTagEntry } from "./code_writer.cp";
const std = @import("std");

/// Enumeration of all ts-morph StructureKind discriminants.
pub enum StructureKind {
    CallSignature,
    Class,
    ClassStaticBlock,
    Constructor,
    ConstructorOverload,
    ConstructSignature,
    Decorator,
    Enum,
    EnumMember,
    ExportAssignment,
    ExportDeclaration,
    ExportSpecifier,
    Function,
    FunctionOverload,
    GetAccessor,
    ImportAttribute,
    ImportDeclaration,
    ImportSpecifier,
    IndexSignature,
    Interface,
    JSDoc,
    JSDocTag,
    JsxAttribute,
    JsxSpreadAttribute,
    Method,
    MethodOverload,
    MethodSignature,
    Module,
    Parameter,
    Property,
    PropertyAssignment,
    PropertySignature,
    SetAccessor,
    ShorthandPropertyAssignment,
    SourceFile,
    SpreadAssignment,
    TypeAlias,
    TypeParameter,
    VariableDeclaration,
    VariableStatement,

    pub fn name(): string {
        return @tagName(_);
    }
}

/// JSDoc tag descriptor.
pub struct JSDocTagStructure {
    kind: StructureKind = .JSDocTag,
    tag_name: string = "",
    text: string = "",
}

/// JSDoc comment descriptor.
pub struct JSDocStructure {
    kind: StructureKind = .JSDoc,
    description: string = "",
    tags: []const JSDocTagStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        try writer.writeLine("/**");
        if (_.description.len > 0) {
            let it = std.mem.splitScalar(u8, _.description, '\n');
            while (line := it.next()) {
                const trimmed = std.mem.trimEnd(u8, line, "\r");
                if (trimmed.len > 0) {
                    try writer.write(" * ");
                    try writer.writeLine(trimmed);
                } else {
                    try writer.writeLine(" *");
                }
            }
        }
        for (tag of _.tags) {
            try writer.write(" * @");
            try writer.write(tag.tag_name);
            if (tag.text.len > 0) {
                try writer.write(" ");
                try writer.write(tag.text);
            }
            try writer.newLine();
        }
        try writer.writeLine(" */");
    }
}

/// Decorator descriptor (`@name(args...)`).
pub struct DecoratorStructure {
    kind: StructureKind = .Decorator,
    name: string = "",
    arguments: []const string = [],
    is_decorator_factory: bool = false,

    pub fn write(writer: *CodeBlockWriter): !void {
        try writer.write("@");
        try writer.write(_.name);
        if (_.is_decorator_factory or _.arguments.len > 0) {
            try writer.write("(");
            try writer.writeSeparated(_.arguments, ", ");
            try writer.write(")");
        }
    }
}

/// Generic type parameter descriptor (`T extends Base = Default`).
pub struct TypeParameterDeclarationStructure {
    kind: StructureKind = .TypeParameter,
    name: string = "",
    constraint: string = "",
    default_type: string = "",
    is_const: bool = false,
    variance_in: bool = false,
    variance_out: bool = false,

    pub fn write(writer: *CodeBlockWriter): !void {
        if (_.is_const) try writer.write("const ");
        if (_.variance_in) try writer.write("in ");
        if (_.variance_out) try writer.write("out ");
        try writer.write(_.name);
        if (_.constraint.len > 0) {
            try writer.write(" extends ");
            try writer.write(_.constraint);
        }
        if (_.default_type.len > 0) {
            try writer.write(" = ");
            try writer.write(_.default_type);
        }
    }
}

/// Function/method/constructor parameter descriptor.
pub struct ParameterDeclarationStructure {
    kind: StructureKind = .Parameter,
    name: string = "",
    type_text: string = "",
    initializer: string = "",
    has_question_token: bool = false,
    is_rest_parameter: bool = false,
    is_readonly: bool = false,
    is_override: bool = false,
    scope: Scope? = null,
    decorators: []const DecoratorStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (d of _.decorators) {
            try d.write(writer);
            try writer.write(" ");
        }
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        if (_.is_override) try writer.write("override ");
        if (_.is_readonly) try writer.write("readonly ");
        if (_.is_rest_parameter) try writer.write("...");
        try writer.write(_.name);
        if (_.has_question_token) try writer.write("?");
        if (_.type_text.len > 0) {
            try writer.write(": ");
            try writer.write(_.type_text);
        }
        if (_.initializer.len > 0) {
            try writer.write(" = ");
            try writer.write(_.initializer);
        }
    }
}

/// Named import specifier descriptor (`import { name as alias }`).
pub struct ImportSpecifierStructure {
    kind: StructureKind = .ImportSpecifier,
    name: string = "",
    alias: string = "",
    is_type_only: bool = false,

    pub fn write(writer: *CodeBlockWriter): !void {
        if (_.is_type_only) try writer.write("type ");
        try writer.write(_.name);
        if (_.alias.len > 0) {
            try writer.write(" as ");
            try writer.write(_.alias);
        }
    }
}

/// Import declaration descriptor.
pub struct ImportDeclarationStructure {
    kind: StructureKind = .ImportDeclaration,
    is_type_only: bool = false,
    default_import: string = "",
    namespace_import: string = "",
    named_imports: []const ImportSpecifierStructure = [],
    module_specifier: string = "",

    pub fn write(writer: *CodeBlockWriter): !void {
        try writer.write("import ");
        if (_.is_type_only) try writer.write("type ");

        let has_clause = false;
        if (_.default_import.len > 0) {
            try writer.write(_.default_import);
            has_clause = true;
        }
        if (_.namespace_import.len > 0) {
            if (has_clause) try writer.write(", ");
            try writer.write("* as ");
            try writer.write(_.namespace_import);
            has_clause = true;
        }
        if (_.named_imports.len > 0) {
            if (has_clause) try writer.write(", ");
            try writer.write("{ ");
            let i: usize = 0;

            while (i < _.named_imports.len) : (i += 1) {

                const spec = _.named_imports[i];
                if (i > 0) try writer.write(", ");
                try spec.write(writer);
            }
            try writer.write(" }");
            has_clause = true;
        }
        if (has_clause) {
            try writer.write(" from ");
        }
        try writer.quote(_.module_specifier);
        try writer.write(";");
    }
}

/// Named export specifier descriptor (`export { name as alias }`).
pub struct ExportSpecifierStructure {
    kind: StructureKind = .ExportSpecifier,
    name: string = "",
    alias: string = "",
    is_type_only: bool = false,

    pub fn write(writer: *CodeBlockWriter): !void {
        if (_.is_type_only) try writer.write("type ");
        try writer.write(_.name);
        if (_.alias.len > 0) {
            try writer.write(" as ");
            try writer.write(_.alias);
        }
    }
}

/// Export declaration descriptor (`export { ... } from "..."`, `export * from "..."`).
pub struct ExportDeclarationStructure {
    kind: StructureKind = .ExportDeclaration,
    is_type_only: bool = false,
    namespace_export: string = "",
    named_exports: []const ExportSpecifierStructure = [],
    module_specifier: string = "",

    pub fn write(writer: *CodeBlockWriter): !void {
        try writer.write("export ");
        if (_.is_type_only) try writer.write("type ");
        if (_.named_exports.len > 0) {
            try writer.write("{ ");
            let i: usize = 0;

            while (i < _.named_exports.len) : (i += 1) {

                const spec = _.named_exports[i];
                if (i > 0) try writer.write(", ");
                try spec.write(writer);
            }
            try writer.write(" }");
        } else {
            try writer.write("*");
            if (_.namespace_export.len > 0) {
                try writer.write(" as ");
                try writer.write(_.namespace_export);
            }
        }
        if (_.module_specifier.len > 0) {
            try writer.write(" from ");
            try writer.quote(_.module_specifier);
        }
        try writer.write(";");
    }
}

/// Export assignment descriptor (`export default expr;` or `export = expr;`).
pub struct ExportAssignmentStructure {
    kind: StructureKind = .ExportAssignment,
    is_export_equals: bool = false,
    expression: string = "",

    pub fn write(writer: *CodeBlockWriter): !void {
        if (_.is_export_equals) {
            try writer.write("export = ");
        } else {
            try writer.write("export default ");
        }
        try writer.write(_.expression);
        try writer.write(";");
    }
}

/// Property declaration descriptor (inside class).
pub struct PropertyDeclarationStructure {
    kind: StructureKind = .Property,
    name: string = "",
    type_text: string = "",
    initializer: string = "",
    has_question_token: bool = false,
    has_exclamation_token: bool = false,
    is_static: bool = false,
    is_readonly: bool = false,
    is_abstract: bool = false,
    is_override: bool = false,
    has_declare_keyword: bool = false,
    scope: Scope? = null,
    decorators: []const DecoratorStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        for (d of _.decorators) {
            try d.write(writer);
            try writer.newLine();
        }
        if (_.has_declare_keyword) try writer.write("declare ");
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        if (_.is_static) try writer.write("static ");
        if (_.is_abstract) try writer.write("abstract ");
        if (_.is_override) try writer.write("override ");
        if (_.is_readonly) try writer.write("readonly ");
        try writer.write(_.name);
        if (_.has_question_token) try writer.write("?");
        if (_.has_exclamation_token) try writer.write("!");
        if (_.type_text.len > 0) {
            try writer.write(": ");
            try writer.write(_.type_text);
        }
        if (_.initializer.len > 0) {
            try writer.write(" = ");
            try writer.write(_.initializer);
        }
        try writer.write(";");
    }
}

/// Property signature descriptor (inside interface / type literal).
pub struct PropertySignatureStructure {
    kind: StructureKind = .PropertySignature,
    name: string = "",
    type_text: string = "",
    has_question_token: bool = false,
    is_readonly: bool = false,
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_readonly) try writer.write("readonly ");
        try writer.write(_.name);
        if (_.has_question_token) try writer.write("?");
        if (_.type_text.len > 0) {
            try writer.write(": ");
            try writer.write(_.type_text);
        }
        try writer.write(";");
    }
}

/// Method signature descriptor (inside interface).
pub struct MethodSignatureStructure {
    kind: StructureKind = .MethodSignature,
    name: string = "",
    has_question_token: bool = false,
    type_parameters: []const TypeParameterDeclarationStructure = [],
    parameters: []const ParameterDeclarationStructure = [],
    return_type: string = "",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        try writer.write(_.name);
        if (_.has_question_token) try writer.write("?");
        try writeTypeParameters(writer, _.type_parameters);
        try writeParameters(writer, _.parameters);
        if (_.return_type.len > 0) {
            try writer.write(": ");
            try writer.write(_.return_type);
        }
        try writer.write(";");
    }
}

/// Method declaration descriptor (inside class).
pub struct MethodDeclarationStructure {
    kind: StructureKind = .Method,
    name: string = "",
    has_question_token: bool = false,
    is_static: bool = false,
    is_async: bool = false,
    is_generator: bool = false,
    is_abstract: bool = false,
    is_override: bool = false,
    scope: Scope? = null,
    type_parameters: []const TypeParameterDeclarationStructure = [],
    parameters: []const ParameterDeclarationStructure = [],
    return_type: string = "",
    statements: string = "",
    decorators: []const DecoratorStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        for (d of _.decorators) {
            try d.write(writer);
            try writer.newLine();
        }
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        if (_.is_static) try writer.write("static ");
        if (_.is_abstract) try writer.write("abstract ");
        if (_.is_override) try writer.write("override ");
        if (_.is_async) try writer.write("async ");
        if (_.is_generator) try writer.write("*");
        try writer.write(_.name);
        if (_.has_question_token) try writer.write("?");
        try writeTypeParameters(writer, _.type_parameters);
        try writeParameters(writer, _.parameters);
        if (_.return_type.len > 0) {
            try writer.write(": ");
            try writer.write(_.return_type);
        }
        if (_.is_abstract) {
            try writer.write(";");
        } else {
            try writer.writeBlockBody(_.statements);
        }
    }
}

/// Constructor declaration descriptor (inside class).
pub struct ConstructorDeclarationStructure {
    kind: StructureKind = .Constructor,
    scope: Scope? = null,
    parameters: []const ParameterDeclarationStructure = [],
    statements: string = "",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        try writer.write("constructor");
        try writeParameters(writer, _.parameters);
        try writer.writeBlockBody(_.statements);
    }
}

/// Get accessor declaration descriptor.
pub struct GetAccessorDeclarationStructure {
    kind: StructureKind = .GetAccessor,
    name: string = "",
    is_static: bool = false,
    is_abstract: bool = false,
    scope: Scope? = null,
    return_type: string = "",
    statements: string = "",
    decorators: []const DecoratorStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        for (d of _.decorators) {
            try d.write(writer);
            try writer.newLine();
        }
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        if (_.is_static) try writer.write("static ");
        if (_.is_abstract) try writer.write("abstract ");
        try writer.write("get ");
        try writer.write(_.name);
        try writer.write("()");
        if (_.return_type.len > 0) {
            try writer.write(": ");
            try writer.write(_.return_type);
        }
        if (_.is_abstract) {
            try writer.write(";");
        } else {
            try writer.writeBlockBody(_.statements);
        }
    }
}

/// Set accessor declaration descriptor.
pub struct SetAccessorDeclarationStructure {
    kind: StructureKind = .SetAccessor,
    name: string = "",
    is_static: bool = false,
    is_abstract: bool = false,
    scope: Scope? = null,
    parameters: []const ParameterDeclarationStructure = [],
    statements: string = "",
    decorators: []const DecoratorStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        for (d of _.decorators) {
            try d.write(writer);
            try writer.newLine();
        }
        if (sc := _.scope) {
            try writer.write(sc.toKeyword());
            try writer.write(" ");
        }
        if (_.is_static) try writer.write("static ");
        if (_.is_abstract) try writer.write("abstract ");
        try writer.write("set ");
        try writer.write(_.name);
        try writeParameters(writer, _.parameters);
        if (_.is_abstract) {
            try writer.write(";");
        } else {
            try writer.writeBlockBody(_.statements);
        }
    }
}

/// Function declaration descriptor.
pub struct FunctionDeclarationStructure {
    kind: StructureKind = .Function,
    name: string = "",
    is_exported: bool = false,
    is_default_export: bool = false,
    has_declare_keyword: bool = false,
    is_async: bool = false,
    is_generator: bool = false,
    is_overload: bool = false,
    type_parameters: []const TypeParameterDeclarationStructure = [],
    parameters: []const ParameterDeclarationStructure = [],
    return_type: string = "",
    statements: string = "",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.is_default_export) try writer.write("default ");
        if (_.has_declare_keyword) try writer.write("declare ");
        if (_.is_async) try writer.write("async ");
        try writer.write("function");
        if (_.is_generator) try writer.write("*");
        if (_.name.len > 0) {
            try writer.write(" ");
            try writer.write(_.name);
        }
        try writeTypeParameters(writer, _.type_parameters);
        try writeParameters(writer, _.parameters);
        if (_.return_type.len > 0) {
            try writer.write(": ");
            try writer.write(_.return_type);
        }
        if (_.is_overload or _.has_declare_keyword) {
            try writer.write(";");
        } else {
            try writer.writeBlockBody(_.statements);
        }
    }
}

/// Class declaration descriptor.
pub struct ClassDeclarationStructure {
    kind: StructureKind = .Class,
    name: string = "",
    is_exported: bool = false,
    is_default_export: bool = false,
    has_declare_keyword: bool = false,
    is_abstract: bool = false,
    extends_clause: string = "",
    implements_clauses: []const string = [],
    type_parameters: []const TypeParameterDeclarationStructure = [],
    decorators: []const DecoratorStructure = [],
    properties: []const PropertyDeclarationStructure = [],
    ctors: []const ConstructorDeclarationStructure = [],
    get_accessors: []const GetAccessorDeclarationStructure = [],
    set_accessors: []const SetAccessorDeclarationStructure = [],
    methods: []const MethodDeclarationStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        for (d of _.decorators) {
            try d.write(writer);
            try writer.newLine();
        }
        if (_.is_exported) try writer.write("export ");
        if (_.is_default_export) try writer.write("default ");
        if (_.has_declare_keyword) try writer.write("declare ");
        if (_.is_abstract) try writer.write("abstract ");
        try writer.write("class");
        if (_.name.len > 0) {
            try writer.write(" ");
            try writer.write(_.name);
        }
        try writeTypeParameters(writer, _.type_parameters);
        if (_.extends_clause.len > 0) {
            try writer.write(" extends ");
            try writer.write(_.extends_clause);
        }
        if (_.implements_clauses.len > 0) {
            try writer.write(" implements ");
            try writer.writeSeparated(_.implements_clauses, ", ");
        }
        try writer.openBlock();
        let wrote_member = false;
        for (prop of _.properties) {
            try prop.write(writer);
            try writer.newLine();
            wrote_member = true;
        }
        for (ctor of _.ctors) {
            if (wrote_member) try writer.blankLineIfLastNot();
            try ctor.write(writer);
            try writer.newLine();
            wrote_member = true;
        }
        for (ga of _.get_accessors) {
            if (wrote_member) try writer.blankLineIfLastNot();
            try ga.write(writer);
            try writer.newLine();
            wrote_member = true;
        }
        for (sa of _.set_accessors) {
            if (wrote_member) try writer.blankLineIfLastNot();
            try sa.write(writer);
            try writer.newLine();
            wrote_member = true;
        }
        for (m of _.methods) {
            if (wrote_member) try writer.blankLineIfLastNot();
            try m.write(writer);
            try writer.newLine();
            wrote_member = true;
        }
        try writer.closeBlock();
    }
}

/// Interface declaration descriptor.
pub struct InterfaceDeclarationStructure {
    kind: StructureKind = .Interface,
    name: string = "",
    is_exported: bool = false,
    is_default_export: bool = false,
    has_declare_keyword: bool = false,
    extends_clauses: []const string = [],
    type_parameters: []const TypeParameterDeclarationStructure = [],
    properties: []const PropertySignatureStructure = [],
    methods: []const MethodSignatureStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.is_default_export) try writer.write("default ");
        if (_.has_declare_keyword) try writer.write("declare ");
        try writer.write("interface ");
        try writer.write(_.name);
        try writeTypeParameters(writer, _.type_parameters);
        if (_.extends_clauses.len > 0) {
            try writer.write(" extends ");
            try writer.writeSeparated(_.extends_clauses, ", ");
        }
        try writer.openBlock();
        for (prop of _.properties) {
            try prop.write(writer);
            try writer.newLine();
        }
        for (m of _.methods) {
            try m.write(writer);
            try writer.newLine();
        }
        try writer.closeBlock();
    }
}

/// Type alias declaration descriptor (`export type Foo<T> = ...;`).
pub struct TypeAliasDeclarationStructure {
    kind: StructureKind = .TypeAlias,
    name: string = "",
    is_exported: bool = false,
    has_declare_keyword: bool = false,
    type_parameters: []const TypeParameterDeclarationStructure = [],
    type_text: string = "unknown",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.has_declare_keyword) try writer.write("declare ");
        try writer.write("type ");
        try writer.write(_.name);
        try writeTypeParameters(writer, _.type_parameters);
        try writer.write(" = ");
        try writer.write(_.type_text);
        try writer.write(";");
    }
}

/// Enum member descriptor (`Key = Value`).
pub struct EnumMemberStructure {
    kind: StructureKind = .EnumMember,
    name: string = "",
    value: string = "",
    initializer: string = "",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        try writer.write(_.name);
        if (_.initializer.len > 0) {
            try writer.write(" = ");
            try writer.write(_.initializer);
        } else if (_.value.len > 0) {
            try writer.write(" = ");
            try writer.quote(_.value);
        }
    }
}

/// Enum declaration descriptor.
pub struct EnumDeclarationStructure {
    kind: StructureKind = .Enum,
    name: string = "",
    is_const: bool = false,
    is_exported: bool = false,
    has_declare_keyword: bool = false,
    members: []const EnumMemberStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.has_declare_keyword) try writer.write("declare ");
        if (_.is_const) try writer.write("const ");
        try writer.write("enum ");
        try writer.write(_.name);
        try writer.openBlock();
        let idx: usize = 0;

        while (idx < _.members.len) : (idx += 1) {

            const m = _.members[idx];
            try m.write(writer);
            if (idx + 1 < _.members.len) try writer.write(",");
            try writer.newLine();
        }
        try writer.closeBlock();
    }
}

/// Single variable declaration descriptor (`name: Type = init`).
pub struct VariableDeclarationStructure {
    kind: StructureKind = .VariableDeclaration,
    name: string = "",
    type_text: string = "",
    initializer: string = "",
    has_exclamation_token: bool = false,

    pub fn write(writer: *CodeBlockWriter): !void {
        try writer.write(_.name);
        if (_.has_exclamation_token) try writer.write("!");
        if (_.type_text.len > 0) {
            try writer.write(": ");
            try writer.write(_.type_text);
        }
        if (_.initializer.len > 0) {
            try writer.write(" = ");
            try writer.write(_.initializer);
        }
    }
}

/// Variable statement descriptor (`export const a = 1, b = 2;`).
pub struct VariableStatementStructure {
    kind: StructureKind = .VariableStatement,
    declaration_kind: VariableDeclarationKind = .Const,
    is_exported: bool = false,
    has_declare_keyword: bool = false,
    declarations: []const VariableDeclarationStructure = [],
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.has_declare_keyword) try writer.write("declare ");
        try writer.write(_.declaration_kind.toKeyword());
        try writer.write(" ");
        let i: usize = 0;

        while (i < _.declarations.len) : (i += 1) {

            const decl = _.declarations[i];
            if (i > 0) try writer.write(", ");
            try decl.write(writer);
        }
        try writer.write(";");
    }
}

/// Module / Namespace declaration descriptor.
pub struct ModuleDeclarationStructure {
    kind: StructureKind = .Module,
    name: string = "",
    declaration_kind: ModuleDeclarationKind = .Namespace,
    is_exported: bool = false,
    has_declare_keyword: bool = false,
    statements: string = "",
    docs: []const JSDocStructure = [],

    pub fn write(writer: *CodeBlockWriter): !void {
        for (doc of _.docs) {
            try doc.write(writer);
        }
        if (_.is_exported) try writer.write("export ");
        if (_.has_declare_keyword) try writer.write("declare ");
        try writer.write(_.declaration_kind.toKeyword());
        if (_.name.len > 0) {
            try writer.write(" ");
            try writer.write(_.name);
        }
        try writer.writeBlockBody(_.statements);
    }
}

/// Source file structure descriptor for creating entire files declaratively.
pub struct SourceFileStructure {
    kind: StructureKind = .SourceFile,
    imports: []const ImportDeclarationStructure = [],
    exports: []const ExportDeclarationStructure = [],
    type_aliases: []const TypeAliasDeclarationStructure = [],
    interfaces: []const InterfaceDeclarationStructure = [],
    enums: []const EnumDeclarationStructure = [],
    classes: []const ClassDeclarationStructure = [],
    functions: []const FunctionDeclarationStructure = [],
    variable_statements: []const VariableStatementStructure = [],
    statements: string = "",

    pub fn write(writer: *CodeBlockWriter): !void {
        let wrote_section = false;
        if (_.imports.len > 0) {
            for (imp of _.imports) {
                try imp.write(writer);
                try writer.newLine();
            }
            wrote_section = true;
        }
        for (ta of _.type_aliases) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try ta.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        for (iface of _.interfaces) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try iface.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        for (en of _.enums) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try en.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        for (cls of _.classes) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try cls.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        for (func of _.functions) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try func.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        for (vs of _.variable_statements) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try vs.write(writer);
            try writer.newLine();
            wrote_section = true;
        }
        if (_.statements.len > 0) {
            if (wrote_section) try writer.blankLineIfLastNot();
            try writer.write(_.statements);
            try writer.newLineIfLastNot();
            wrote_section = true;
        }
        if (_.exports.len > 0) {
            if (wrote_section) try writer.blankLineIfLastNot();
            for (exp of _.exports) {
                try exp.write(writer);
                try writer.newLine();
            }
        }
    }
}

/// Helper: write `<T, U extends V = W>` if non-empty.
pub fn writeTypeParameters(writer: *CodeBlockWriter, type_params: []const TypeParameterDeclarationStructure): !void {
    if (type_params.len == 0) return;
    try writer.write("<");
    let i: usize = 0;

    while (i < type_params.len) : (i += 1) {

        const tp = type_params[i];
        if (i > 0) try writer.write(", ");
        try tp.write(writer);
    }
    try writer.write(">");
}

/// Helper: write `(a: T, b?: U = 1)` parameter list.
pub fn writeParameters(writer: *CodeBlockWriter, params: []const ParameterDeclarationStructure): !void {
    try writer.write("(");
    let i: usize = 0;

    while (i < params.len) : (i += 1) {

        const p = params[i];
        if (i > 0) try writer.write(", ");
        try p.write(writer);
    }
    try writer.write(")");
}
