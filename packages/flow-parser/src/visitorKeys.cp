// flow-parser/src/visitorKeys.cp — Complete ESTree/Flow/Hermes visitor keys table and node classifiers
const std = @import("std");
import { AstNode, NodeKind, FlowParserError } from "./types.cp";

pub struct VisitorKeyEntry {
    pub nodeType: []const u8,
    pub keys: []const []const u8,
}

pub struct CustomVisitorKeys {
    pub entries: []const VisitorKeyEntry = &.{},

    pub fn lookup(nodeType: []const u8): ([]const []const u8)? {
        for (entry of _.entries) {
            if (std.mem.eql(u8, entry.nodeType, nodeType)) {
                return entry.keys;
            }
        }
        return null;
    }
}

const EMPTY_KEYS_ARR: [1][]const u8 = .{""};
pub const EMPTY_KEYS: []const []const u8 = EMPTY_KEYS_ARR[0..0];
pub const KEYS_KEY_VALUE: [2][]const u8 = .{ "key", "value" };
pub const KEYS_ABSTRACT_PROP: [4][]const u8 = .{ "key", "value", "typeAnnotation", "variance" };
pub const KEYS_ELEMENTS: [1][]const u8 = .{ "elements" };
pub const KEYS_ELEMENTS_TYPE: [2][]const u8 = .{ "elements", "typeAnnotation" };
pub const KEYS_ELEMENT_TYPE: [1][]const u8 = .{ "elementType" };
pub const KEYS_ARROW_FN: [5][]const u8 = .{ "params", "body", "typeParameters", "returnType", "predicate" };
pub const KEYS_EXPRESSION: [1][]const u8 = .{ "expression" };
pub const KEYS_EXPR_TYPE: [2][]const u8 = .{ "expression", "typeAnnotation" };
pub const KEYS_LEFT_RIGHT: [2][]const u8 = .{ "left", "right" };
pub const KEYS_ARGUMENT: [1][]const u8 = .{ "argument" };
pub const KEYS_BODY: [1][]const u8 = .{ "body" };
pub const KEYS_LABEL: [1][]const u8 = .{ "label" };
pub const KEYS_CALL: [3][]const u8 = .{ "callee", "typeArguments", "arguments" };
pub const KEYS_PARAM_BODY: [2][]const u8 = .{ "param", "body" };
pub const KEYS_CLASS: [7][]const u8 = .{ "id", "typeParameters", "superClass", "superTypeArguments", "implements", "decorators", "body" };
pub const KEYS_ID_TYPE_ARGS: [2][]const u8 = .{ "id", "typeArguments" };
pub const KEYS_COMPONENT_DECL: [5][]const u8 = .{ "id", "params", "body", "typeParameters", "rendersType" };
pub const KEYS_NAME_LOCAL: [2][]const u8 = .{ "name", "local" };
pub const KEYS_COMPONENT_TYPE: [4][]const u8 = .{ "params", "rest", "typeParameters", "rendersType" };
pub const KEYS_NAME_TYPE: [2][]const u8 = .{ "name", "typeAnnotation" };
pub const KEYS_COND_EXPR: [3][]const u8 = .{ "test", "consequent", "alternate" };
pub const KEYS_COND_TYPE: [4][]const u8 = .{ "checkType", "extendsType", "trueType", "falseType" };
pub const KEYS_CTOR_TYPE: [4][]const u8 = .{ "params", "returnType", "rest", "typeParameters" };
pub const KEYS_DECLARE_CLASS: [6][]const u8 = .{ "id", "typeParameters", "extends", "implements", "mixins", "body" };
pub const KEYS_CALLEE_ARG: [2][]const u8 = .{ "callee", "argument" };
pub const KEYS_DECLARE_COMP: [5][]const u8 = .{ "id", "params", "rest", "typeParameters", "rendersType" };
pub const KEYS_ID_BODY: [2][]const u8 = .{ "id", "body" };
pub const KEYS_SOURCE: [1][]const u8 = .{ "source" };
pub const KEYS_DECLARE_EXPORT: [3][]const u8 = .{ "declaration", "specifiers", "source" };
pub const KEYS_DECLARE_FN: [3][]const u8 = .{ "id", "typeAnnotation", "predicate" };
pub const KEYS_ID: [1][]const u8 = .{ "id" };
pub const KEYS_INTERFACE: [4][]const u8 = .{ "id", "typeParameters", "extends", "body" };
pub const KEYS_TYPE_ANNOTATION: [1][]const u8 = .{ "typeAnnotation" };
pub const KEYS_OPAQUE: [6][]const u8 = .{ "id", "typeParameters", "impltype", "lowerBound", "upperBound", "supertype" };
pub const KEYS_TYPE_ALIAS: [3][]const u8 = .{ "id", "typeParameters", "right" };
pub const KEYS_DECLARATIONS: [1][]const u8 = .{ "declarations" };
pub const KEYS_VALUE: [1][]const u8 = .{ "value" };
pub const KEYS_BODY_TEST: [2][]const u8 = .{ "body", "test" };
pub const KEYS_ID_INIT: [2][]const u8 = .{ "id", "init" };
pub const KEYS_MEMBERS: [1][]const u8 = .{ "members" };
pub const KEYS_EXPORT_ALL: [3][]const u8 = .{ "exported", "source", "attributes" };
pub const KEYS_DECLARATION: [1][]const u8 = .{ "declaration" };
pub const KEYS_EXPORT_NAMED: [4][]const u8 = .{ "declaration", "specifiers", "source", "attributes" };
pub const KEYS_EXPORTED: [1][]const u8 = .{ "exported" };
pub const KEYS_EXPORTED_LOCAL: [2][]const u8 = .{ "exported", "local" };
pub const KEYS_FOR_IN_OF: [3][]const u8 = .{ "left", "right", "body" };
pub const KEYS_FOR: [4][]const u8 = .{ "init", "test", "update", "body" };
pub const KEYS_FUNCTION: [6][]const u8 = .{ "id", "params", "body", "typeParameters", "returnType", "predicate" };
pub const KEYS_FN_TYPE: [5][]const u8 = .{ "params", "this", "returnType", "rest", "typeParameters" };
pub const KEYS_HOOK_DECL: [5][]const u8 = .{ "id", "params", "body", "typeParameters", "returnType" };
pub const KEYS_IMPORT_DECL: [3][]const u8 = .{ "specifiers", "source", "attributes" };
pub const KEYS_LOCAL: [1][]const u8 = .{ "local" };
pub const KEYS_IMPORT_EQUALS: [2][]const u8 = .{ "id", "moduleReference" };
pub const KEYS_SOURCE_OPTIONS: [2][]const u8 = .{ "source", "options" };
pub const KEYS_IMPORTED_LOCAL: [2][]const u8 = .{ "imported", "local" };
pub const KEYS_INDEXED_ACCESS: [2][]const u8 = .{ "objectType", "indexType" };
pub const KEYS_TYPE_PARAM: [1][]const u8 = .{ "typeParameter" };
pub const KEYS_EXTENDS_BODY: [2][]const u8 = .{ "extends", "body" };
pub const KEYS_TYPES: [1][]const u8 = .{ "types" };
pub const KEYS_NAME_VALUE: [2][]const u8 = .{ "name", "value" };
pub const KEYS_NAME: [1][]const u8 = .{ "name" };
pub const KEYS_JSX_ELEM: [3][]const u8 = .{ "openingElement", "children", "closingElement" };
pub const KEYS_JSX_FRAG: [3][]const u8 = .{ "openingFragment", "children", "closingFragment" };
pub const KEYS_OBJ_PROP: [2][]const u8 = .{ "object", "property" };
pub const KEYS_NS_NAME: [2][]const u8 = .{ "namespace", "name" };
pub const KEYS_JSX_OPEN: [3][]const u8 = .{ "name", "attributes", "typeArguments" };
pub const KEYS_LABEL_BODY: [2][]const u8 = .{ "label", "body" };
pub const KEYS_ELEMENTS_REST: [2][]const u8 = .{ "elements", "rest" };
pub const KEYS_PATTERN_TARGET: [2][]const u8 = .{ "pattern", "target" };
pub const KEYS_ARG_CASES: [2][]const u8 = .{ "argument", "cases" };
pub const KEYS_MATCH_CASE: [3][]const u8 = .{ "pattern", "body", "guard" };
pub const KEYS_PROPS_REST: [2][]const u8 = .{ "properties", "rest" };
pub const KEYS_MATCH_INSTANCE: [2][]const u8 = .{ "targetConstructor", "properties" };
pub const KEYS_LITERAL: [1][]const u8 = .{ "literal" };
pub const KEYS_BASE_PROP: [2][]const u8 = .{ "base", "property" };
pub const KEYS_KEY_PATTERN: [2][]const u8 = .{ "key", "pattern" };
pub const KEYS_PATTERNS: [1][]const u8 = .{ "patterns" };
pub const KEYS_META_PROP: [2][]const u8 = .{ "meta", "property" };
pub const KEYS_METHOD_DEF: [3][]const u8 = .{ "key", "value", "decorators" };
pub const KEYS_PROPERTIES: [1][]const u8 = .{ "properties" };
pub const KEYS_PROPS_TYPE: [2][]const u8 = .{ "properties", "typeAnnotation" };
pub const KEYS_OBJ_TYPE: [4][]const u8 = .{ "properties", "indexers", "callProperties", "internalSlots" };
pub const KEYS_OBJ_INDEXER: [4][]const u8 = .{ "id", "key", "value", "variance" };
pub const KEYS_ID_VALUE: [2][]const u8 = .{ "id", "value" };
pub const KEYS_MAPPED_TYPE: [5][]const u8 = .{ "keyTparam", "propType", "sourceType", "nameType", "variance" };
pub const KEYS_KEY: [1][]const u8 = .{ "key" };
pub const KEYS_OBJ_TYPE_PROP: [4][]const u8 = .{ "key", "value", "variance", "init" };
pub const KEYS_PARAM_PROP: [5][]const u8 = .{ "key", "value", "typeAnnotation", "variance", "decorators" };
pub const KEYS_PROP_DEF: [5][]const u8 = .{ "key", "value", "decorators", "variance", "typeAnnotation" };
pub const KEYS_QUAL_ID: [2][]const u8 = .{ "qualification", "id" };
pub const KEYS_RECORD_DECL: [4][]const u8 = .{ "id", "typeParameters", "implements", "body" };
pub const KEYS_RECORD_PROP: [3][]const u8 = .{ "key", "typeAnnotation", "defaultValue" };
pub const KEYS_RECORD_STATIC_PROP: [3][]const u8 = .{ "key", "typeAnnotation", "value" };
pub const KEYS_RECORD_EXPR: [3][]const u8 = .{ "recordConstructor", "typeArguments", "properties" };
pub const KEYS_EXPRESSIONS: [1][]const u8 = .{ "expressions" };
pub const KEYS_SWITCH_CASE: [2][]const u8 = .{ "test", "consequent" };
pub const KEYS_SWITCH: [2][]const u8 = .{ "discriminant", "cases" };
pub const KEYS_TAGGED_TPL: [3][]const u8 = .{ "tag", "typeArguments", "quasi" };
pub const KEYS_QUASIS_EXPRS: [2][]const u8 = .{ "quasis", "expressions" };
pub const KEYS_QUASIS_TYPES: [2][]const u8 = .{ "quasis", "types" };
pub const KEYS_TRY: [3][]const u8 = .{ "block", "handler", "finalizer" };
pub const KEYS_ELEMENT_TYPES: [1][]const u8 = .{ "elementTypes" };
pub const KEYS_TUPLE_LABELED: [3][]const u8 = .{ "label", "elementType", "variance" };
pub const KEYS_TUPLE_SPREAD: [2][]const u8 = .{ "label", "typeAnnotation" };
pub const KEYS_TYPE_PARAM_FIELDS: [3][]const u8 = .{ "bound", "variance", "default" };
pub const KEYS_PARAMS: [1][]const u8 = .{ "params" };
pub const KEYS_TYPE_PRED: [2][]const u8 = .{ "parameterName", "typeAnnotation" };
pub const KEYS_ARG_TYPE_ARGS: [2][]const u8 = .{ "argument", "typeArguments" };
pub const KEYS_TEST_BODY: [2][]const u8 = .{ "test", "body" };
pub const KEYS_OBJ_BODY: [2][]const u8 = .{ "object", "body" };

pub struct VisitorKeyList {
    pub items: []const []const u8 = EMPTY_KEYS,
}

pub fn getVisitorKeysForKind(kind: NodeKind): VisitorKeyList {
    let result: []const []const u8 = EMPTY_KEYS;
    switch (kind) {
        .AbstractMethodDefinition => result = &KEYS_KEY_VALUE,
        .AbstractPropertyDefinition => result = &KEYS_ABSTRACT_PROP,
        .AnyTypeAnnotation => result = EMPTY_KEYS,
        .ArrayExpression => result = &KEYS_ELEMENTS,
        .ArrayPattern => result = &KEYS_ELEMENTS_TYPE,
        .ArrayTypeAnnotation => result = &KEYS_ELEMENT_TYPE,
        .ArrowFunctionExpression => result = &KEYS_ARROW_FN,
        .AsConstExpression => result = &KEYS_EXPRESSION,
        .AsExpression => result = &KEYS_EXPR_TYPE,
        .AssignmentExpression => result = &KEYS_LEFT_RIGHT,
        .AssignmentPattern => result = &KEYS_LEFT_RIGHT,
        .AwaitExpression => result = &KEYS_ARGUMENT,
        .BigIntLiteralTypeAnnotation => result = EMPTY_KEYS,
        .BigIntTypeAnnotation => result = EMPTY_KEYS,
        .BinaryExpression => result = &KEYS_LEFT_RIGHT,
        .BlockStatement => result = &KEYS_BODY,
        .BooleanLiteralTypeAnnotation => result = EMPTY_KEYS,
        .BooleanTypeAnnotation => result = EMPTY_KEYS,
        .BreakStatement => result = &KEYS_LABEL,
        .CallExpression => result = &KEYS_CALL,
        .CatchClause => result = &KEYS_PARAM_BODY,
        .ChainExpression => result = &KEYS_EXPRESSION,
        .ClassBody => result = &KEYS_BODY,
        .ClassDeclaration => result = &KEYS_CLASS,
        .ClassExpression => result = &KEYS_CLASS,
        .ClassImplements => result = &KEYS_ID_TYPE_ARGS,
        .ComponentDeclaration => result = &KEYS_COMPONENT_DECL,
        .ComponentParameter => result = &KEYS_NAME_LOCAL,
        .ComponentTypeAnnotation => result = &KEYS_COMPONENT_TYPE,
        .ComponentTypeParameter => result = &KEYS_NAME_TYPE,
        .ConditionalExpression => result = &KEYS_COND_EXPR,
        .ConditionalTypeAnnotation => result = &KEYS_COND_TYPE,
        .ConstructorTypeAnnotation => result = &KEYS_CTOR_TYPE,
        .ContinueStatement => result = &KEYS_LABEL,
        .DebuggerStatement => result = EMPTY_KEYS,
        .DeclareClass => result = &KEYS_DECLARE_CLASS,
        .DeclareClassExtendsCall => result = &KEYS_CALLEE_ARG,
        .DeclareComponent => result = &KEYS_DECLARE_COMP,
        .DeclareEnum => result = &KEYS_ID_BODY,
        .DeclareExportAllDeclaration => result = &KEYS_SOURCE,
        .DeclareExportDeclaration => result = &KEYS_DECLARE_EXPORT,
        .DeclareFunction => result = &KEYS_DECLARE_FN,
        .DeclareHook => result = &KEYS_ID,
        .DeclareInterface => result = &KEYS_INTERFACE,
        .DeclareMethodDefinition => result = &KEYS_KEY_VALUE,
        .DeclareModule => result = &KEYS_ID_BODY,
        .DeclareModuleExports => result = &KEYS_TYPE_ANNOTATION,
        .DeclareNamespace => result = &KEYS_ID_BODY,
        .DeclareOpaqueType => result = &KEYS_OPAQUE,
        .DeclareTypeAlias => result = &KEYS_TYPE_ALIAS,
        .DeclareVariable => result = &KEYS_DECLARATIONS,
        .DeclaredPredicate => result = &KEYS_VALUE,
        .Decorator => result = &KEYS_EXPRESSION,
        .DoWhileStatement => result = &KEYS_BODY_TEST,
        .EmptyStatement => result = EMPTY_KEYS,
        .EmptyTypeAnnotation => result = EMPTY_KEYS,
        .EnumBigIntMember => result = &KEYS_ID_INIT,
        .EnumBody => result = &KEYS_MEMBERS,
        .EnumBooleanMember => result = &KEYS_ID_INIT,
        .EnumDeclaration => result = &KEYS_ID_BODY,
        .EnumDefaultedMember => result = &KEYS_ID,
        .EnumNumberMember => result = &KEYS_ID_INIT,
        .EnumStringMember => result = &KEYS_ID_INIT,
        .ExistsTypeAnnotation => result = EMPTY_KEYS,
        .ExportAllDeclaration => result = &KEYS_EXPORT_ALL,
        .ExportAssignment => result = &KEYS_EXPRESSION,
        .ExportDefaultDeclaration => result = &KEYS_DECLARATION,
        .ExportNamedDeclaration => result = &KEYS_EXPORT_NAMED,
        .ExportNamespaceSpecifier => result = &KEYS_EXPORTED,
        .ExportSpecifier => result = &KEYS_EXPORTED_LOCAL,
        .ExpressionStatement => result = &KEYS_EXPRESSION,
        .ExternalModuleReference => result = &KEYS_EXPRESSION,
        .ForInStatement => result = &KEYS_FOR_IN_OF,
        .ForOfStatement => result = &KEYS_FOR_IN_OF,
        .ForStatement => result = &KEYS_FOR,
        .FunctionDeclaration => result = &KEYS_FUNCTION,
        .FunctionExpression => result = &KEYS_FUNCTION,
        .FunctionTypeAnnotation => result = &KEYS_FN_TYPE,
        .FunctionTypeParam => result = &KEYS_NAME_TYPE,
        .GenericTypeAnnotation => result = &KEYS_ID_TYPE_ARGS,
        .HookDeclaration => result = &KEYS_HOOK_DECL,
        .HookTypeAnnotation => result = &KEYS_CTOR_TYPE,
        .Identifier => result = &KEYS_TYPE_ANNOTATION,
        .IfStatement => result = &KEYS_COND_EXPR,
        .ImportAttribute => result = &KEYS_KEY_VALUE,
        .ImportDeclaration => result = &KEYS_IMPORT_DECL,
        .ImportDefaultSpecifier => result = &KEYS_LOCAL,
        .ImportEqualsDeclaration => result = &KEYS_IMPORT_EQUALS,
        .ImportExpression => result = &KEYS_SOURCE_OPTIONS,
        .ImportNamespaceSpecifier => result = &KEYS_LOCAL,
        .ImportSpecifier => result = &KEYS_IMPORTED_LOCAL,
        .ImportType => result = &KEYS_SOURCE,
        .IndexedAccessType => result = &KEYS_INDEXED_ACCESS,
        .InferTypeAnnotation => result = &KEYS_TYPE_PARAM,
        .InferredPredicate => result = EMPTY_KEYS,
        .InterfaceDeclaration => result = &KEYS_INTERFACE,
        .InterfaceExtends => result = &KEYS_ID_TYPE_ARGS,
        .InterfaceTypeAnnotation => result = &KEYS_EXTENDS_BODY,
        .InterpreterDirective => result = EMPTY_KEYS,
        .IntersectionTypeAnnotation => result = &KEYS_TYPES,
        .JSXAttribute => result = &KEYS_NAME_VALUE,
        .JSXClosingElement => result = &KEYS_NAME,
        .JSXClosingFragment => result = EMPTY_KEYS,
        .JSXElement => result = &KEYS_JSX_ELEM,
        .JSXEmptyExpression => result = EMPTY_KEYS,
        .JSXExpressionContainer => result = &KEYS_EXPRESSION,
        .JSXFragment => result = &KEYS_JSX_FRAG,
        .JSXIdentifier => result = EMPTY_KEYS,
        .JSXMemberExpression => result = &KEYS_OBJ_PROP,
        .JSXNamespacedName => result = &KEYS_NS_NAME,
        .JSXOpeningElement => result = &KEYS_JSX_OPEN,
        .JSXOpeningFragment => result = EMPTY_KEYS,
        .JSXSpreadAttribute => result = &KEYS_ARGUMENT,
        .JSXSpreadChild => result = &KEYS_EXPRESSION,
        .JSXText => result = EMPTY_KEYS,
        .KeyofTypeAnnotation => result = &KEYS_ARGUMENT,
        .LabeledStatement => result = &KEYS_LABEL_BODY,
        .Literal => result = EMPTY_KEYS,
        .LogicalExpression => result = &KEYS_LEFT_RIGHT,
        .MatchArrayPattern => result = &KEYS_ELEMENTS_REST,
        .MatchAsPattern => result = &KEYS_PATTERN_TARGET,
        .MatchBindingPattern => result = &KEYS_ID,
        .MatchExpression => result = &KEYS_ARG_CASES,
        .MatchExpressionCase => result = &KEYS_MATCH_CASE,
        .MatchIdentifierPattern => result = &KEYS_ID,
        .MatchInstanceObjectPattern => result = &KEYS_PROPS_REST,
        .MatchInstancePattern => result = &KEYS_MATCH_INSTANCE,
        .MatchLiteralPattern => result = &KEYS_LITERAL,
        .MatchMemberPattern => result = &KEYS_BASE_PROP,
        .MatchObjectPattern => result = &KEYS_PROPS_REST,
        .MatchObjectPatternProperty => result = &KEYS_KEY_PATTERN,
        .MatchOrPattern => result = &KEYS_PATTERNS,
        .MatchRestPattern => result = &KEYS_ARGUMENT,
        .MatchStatement => result = &KEYS_ARG_CASES,
        .MatchStatementCase => result = &KEYS_MATCH_CASE,
        .MatchUnaryPattern => result = &KEYS_ARGUMENT,
        .MatchWildcardPattern => result = EMPTY_KEYS,
        .MemberExpression => result = &KEYS_OBJ_PROP,
        .MetaProperty => result = &KEYS_META_PROP,
        .MethodDefinition => result = &KEYS_METHOD_DEF,
        .MixedTypeAnnotation => result = EMPTY_KEYS,
        .NamespaceExportDeclaration => result = &KEYS_ID,
        .NeverTypeAnnotation => result = EMPTY_KEYS,
        .NewExpression => result = &KEYS_CALL,
        .NonNullExpression => result = &KEYS_EXPRESSION,
        .NullLiteralTypeAnnotation => result = EMPTY_KEYS,
        .NullableTypeAnnotation => result = &KEYS_TYPE_ANNOTATION,
        .NumberLiteralTypeAnnotation => result = EMPTY_KEYS,
        .NumberTypeAnnotation => result = EMPTY_KEYS,
        .ObjectExpression => result = &KEYS_PROPERTIES,
        .ObjectPattern => result = &KEYS_PROPS_TYPE,
        .ObjectTypeAnnotation => result = &KEYS_OBJ_TYPE,
        .ObjectTypeCallProperty => result = &KEYS_VALUE,
        .ObjectTypeIndexer => result = &KEYS_OBJ_INDEXER,
        .ObjectTypeInternalSlot => result = &KEYS_ID_VALUE,
        .ObjectTypeMappedTypeProperty => result = &KEYS_MAPPED_TYPE,
        .ObjectTypePrivateField => result = &KEYS_KEY,
        .ObjectTypeProperty => result = &KEYS_OBJ_TYPE_PROP,
        .ObjectTypeSpreadProperty => result = &KEYS_ARGUMENT,
        .OpaqueType => result = &KEYS_OPAQUE,
        .OptionalCallExpression => result = &KEYS_CALL,
        .OptionalIndexedAccessType => result = &KEYS_INDEXED_ACCESS,
        .OptionalMemberExpression => result = &KEYS_OBJ_PROP,
        .ParameterProperty => result = &KEYS_PARAM_PROP,
        .PrivateIdentifier => result = EMPTY_KEYS,
        .Program => result = &KEYS_BODY,
        .Property => result = &KEYS_KEY_VALUE,
        .PropertyDefinition => result = &KEYS_PROP_DEF,
        .QualifiedTypeIdentifier => result = &KEYS_QUAL_ID,
        .QualifiedTypeofIdentifier => result = &KEYS_QUAL_ID,
        .RecordDeclaration => result = &KEYS_RECORD_DECL,
        .RecordDeclarationBody => result = &KEYS_ELEMENTS,
        .RecordDeclarationImplements => result = &KEYS_ID_TYPE_ARGS,
        .RecordDeclarationProperty => result = &KEYS_RECORD_PROP,
        .RecordDeclarationStaticProperty => result = &KEYS_RECORD_STATIC_PROP,
        .RecordExpression => result = &KEYS_RECORD_EXPR,
        .RecordExpressionProperties => result = &KEYS_PROPERTIES,
        .RestElement => result = &KEYS_ARGUMENT,
        .ReturnStatement => result = &KEYS_ARGUMENT,
        .SatisfiesExpression => result = &KEYS_EXPR_TYPE,
        .SequenceExpression => result = &KEYS_EXPRESSIONS,
        .SpreadElement => result = &KEYS_ARGUMENT,
        .StaticBlock => result = &KEYS_BODY,
        .StringLiteralTypeAnnotation => result = EMPTY_KEYS,
        .StringTypeAnnotation => result = EMPTY_KEYS,
        .Super => result = EMPTY_KEYS,
        .SwitchCase => result = &KEYS_SWITCH_CASE,
        .SwitchStatement => result = &KEYS_SWITCH,
        .SymbolTypeAnnotation => result = EMPTY_KEYS,
        .TaggedTemplateExpression => result = &KEYS_TAGGED_TPL,
        .TemplateElement => result = EMPTY_KEYS,
        .TemplateLiteral => result = &KEYS_QUASIS_EXPRS,
        .TemplateLiteralTypeAnnotation => result = &KEYS_QUASIS_TYPES,
        .ThisExpression => result = EMPTY_KEYS,
        .ThisTypeAnnotation => result = EMPTY_KEYS,
        .ThrowStatement => result = &KEYS_ARGUMENT,
        .TryStatement => result = &KEYS_TRY,
        .TupleTypeAnnotation => result = &KEYS_ELEMENT_TYPES,
        .TupleTypeElement => result = &KEYS_ELEMENT_TYPE,
        .TupleTypeLabeledElement => result = &KEYS_TUPLE_LABELED,
        .TupleTypeSpreadElement => result = &KEYS_TUPLE_SPREAD,
        .TypeAlias => result = &KEYS_TYPE_ALIAS,
        .TypeAnnotation => result = &KEYS_TYPE_ANNOTATION,
        .TypeCastExpression => result = &KEYS_EXPR_TYPE,
        .TypeOperator => result = &KEYS_TYPE_ANNOTATION,
        .TypeParameter => result = &KEYS_TYPE_PARAM_FIELDS,
        .TypeParameterDeclaration => result = &KEYS_PARAMS,
        .TypeParameterInstantiation => result = &KEYS_PARAMS,
        .TypePredicate => result = &KEYS_TYPE_PRED,
        .TypeofTypeAnnotation => result = &KEYS_ARG_TYPE_ARGS,
        .UnaryExpression => result = &KEYS_ARGUMENT,
        .UndefinedTypeAnnotation => result = EMPTY_KEYS,
        .UnionTypeAnnotation => result = &KEYS_TYPES,
        .UnknownTypeAnnotation => result = EMPTY_KEYS,
        .UpdateExpression => result = &KEYS_ARGUMENT,
        .VariableDeclaration => result = &KEYS_DECLARATIONS,
        .VariableDeclarator => result = &KEYS_ID_INIT,
        .Variance => result = EMPTY_KEYS,
        .VoidTypeAnnotation => result = EMPTY_KEYS,
        .WhileStatement => result = &KEYS_TEST_BODY,
        .WithStatement => result = &KEYS_OBJ_BODY,
        .YieldExpression => result = &KEYS_ARGUMENT,
    }
    return VisitorKeyList{ items: result };
}

pub fn isNode(node: (*AstNode)?): bool {
    return node != null;
}

pub fn getVisitorKeys(node: *const AstNode, customKeys: CustomVisitorKeys?): VisitorKeyList {
    if (ck := customKeys) {
        if (found := ck.lookup(node.typeName())) {
            return VisitorKeyList{ items: found };
        }
    }
    return getVisitorKeysForKind(node.kind);
}

pub fn getVisitorKeysByName(nodeType: []const u8, customKeys: CustomVisitorKeys?): !VisitorKeyList {
    if (ck := customKeys) {
        if (found := ck.lookup(nodeType)) {
            return VisitorKeyList{ items: found };
        }
    }
    if (kind := NodeKind.fromName(nodeType)) {
        return getVisitorKeysForKind(kind);
    }
    return FlowParserError.UnknownNodeType;
}

pub fn isFlowTypeNode(kind: NodeKind): bool {
    return switch (kind) {
        .AnyTypeAnnotation,
        .ArrayTypeAnnotation,
        .BigIntLiteralTypeAnnotation,
        .BigIntTypeAnnotation,
        .BooleanLiteralTypeAnnotation,
        .BooleanTypeAnnotation,
        .ComponentTypeAnnotation,
        .ComponentTypeParameter,
        .ConditionalTypeAnnotation,
        .ConstructorTypeAnnotation,
        .EmptyTypeAnnotation,
        .ExistsTypeAnnotation,
        .FunctionTypeAnnotation,
        .FunctionTypeParam,
        .GenericTypeAnnotation,
        .HookTypeAnnotation,
        .IndexedAccessType,
        .InferTypeAnnotation,
        .InterfaceTypeAnnotation,
        .IntersectionTypeAnnotation,
        .KeyofTypeAnnotation,
        .MixedTypeAnnotation,
        .NeverTypeAnnotation,
        .NullLiteralTypeAnnotation,
        .NullableTypeAnnotation,
        .NumberLiteralTypeAnnotation,
        .NumberTypeAnnotation,
        .ObjectTypeAnnotation,
        .ObjectTypeCallProperty,
        .ObjectTypeIndexer,
        .ObjectTypeInternalSlot,
        .ObjectTypeMappedTypeProperty,
        .ObjectTypePrivateField,
        .ObjectTypeProperty,
        .ObjectTypeSpreadProperty,
        .OptionalIndexedAccessType,
        .QualifiedTypeIdentifier,
        .QualifiedTypeofIdentifier,
        .StringLiteralTypeAnnotation,
        .StringTypeAnnotation,
        .SymbolTypeAnnotation,
        .TemplateLiteralTypeAnnotation,
        .ThisTypeAnnotation,
        .TupleTypeAnnotation,
        .TupleTypeElement,
        .TupleTypeLabeledElement,
        .TupleTypeSpreadElement,
        .TypeAnnotation,
        .TypeOperator,
        .TypeParameter,
        .TypeParameterDeclaration,
        .TypeParameterInstantiation,
        .TypePredicate,
        .TypeofTypeAnnotation,
        .UndefinedTypeAnnotation,
        .UnionTypeAnnotation,
        .UnknownTypeAnnotation,
        .Variance,
        .VoidTypeAnnotation,
        => true,
        else => false,
    };
}

pub fn isFlowDeclarationNode(kind: NodeKind): bool {
    return switch (kind) {
        .DeclareClass,
        .DeclareComponent,
        .DeclareEnum,
        .DeclareExportAllDeclaration,
        .DeclareExportDeclaration,
        .DeclareFunction,
        .DeclareHook,
        .DeclareInterface,
        .DeclareModule,
        .DeclareModuleExports,
        .DeclareNamespace,
        .DeclareOpaqueType,
        .DeclareTypeAlias,
        .DeclareVariable,
        .InterfaceDeclaration,
        .OpaqueType,
        .TypeAlias,
        => true,
        else => false,
    };
}

pub fn isJSXNode(kind: NodeKind): bool {
    return switch (kind) {
        .JSXAttribute,
        .JSXClosingElement,
        .JSXClosingFragment,
        .JSXElement,
        .JSXEmptyExpression,
        .JSXExpressionContainer,
        .JSXFragment,
        .JSXIdentifier,
        .JSXMemberExpression,
        .JSXNamespacedName,
        .JSXOpeningElement,
        .JSXOpeningFragment,
        .JSXSpreadAttribute,
        .JSXSpreadChild,
        .JSXText,
        => true,
        else => false,
    };
}

pub fn isMatchPatternNode(kind: NodeKind): bool {
    return switch (kind) {
        .MatchArrayPattern,
        .MatchAsPattern,
        .MatchBindingPattern,
        .MatchIdentifierPattern,
        .MatchInstanceObjectPattern,
        .MatchInstancePattern,
        .MatchLiteralPattern,
        .MatchMemberPattern,
        .MatchObjectPattern,
        .MatchObjectPatternProperty,
        .MatchOrPattern,
        .MatchRestPattern,
        .MatchUnaryPattern,
        .MatchWildcardPattern,
        => true,
        else => false,
    };
}
