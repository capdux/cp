const std = @import("std");

pub enum ParseMode {
    jsdoc,
    closure,
    typescript,
    permissive,
}

pub enum QuoteStyle {
    none,
    single,
    double,
    backtick,
}

pub enum ModifierPosition {
    prefix,
    suffix,
}

pub enum PathType {
    property,
    inner,
    instance,
}

pub enum SpecialNamePathType {
    event,
    external,
    module,
}

pub enum BracketStyle {
    angle,
    square,
    none,
}

pub enum NodeKind {
    any_type,
    unknown_type,
    undefined_type,
    null_type,
    name,
    number_lit,
    string_value,
    generic,
    union_type,
    intersection_type,
    nullable,
    not_nullable,
    optional,
    variadic,
    function_type,
    object_type,
    object_field,
    object_square_bracket_property,
    key_value,
    parameter_list,
    parenthesis,
    tuple_type,
    typeof_type,
    keyof_type,
    import_type,
    infer_type,
    name_path,
    property,
    special_name_path,
    predicate,
    asserts_type,
    asserts_plain,
    readonly_property,
    readonly_array,
    conditional,
    type_parameter,
    call_signature,
    constructor_signature,
    method_signature,
    indexed_access_index,
    template_literal,
    computed_property,
    computed_method,
    symbol_type,
    index_signature,
}

pub fn nodeTypeName(kind: NodeKind): []const u8 {
    return switch (kind) {
        .any_type => "JsdocTypeAny",
        .unknown_type => "JsdocTypeUnknown",
        .undefined_type => "JsdocTypeUndefined",
        .null_type => "JsdocTypeNull",
        .name => "JsdocTypeName",
        .number_lit => "JsdocTypeNumber",
        .string_value => "JsdocTypeStringValue",
        .generic => "JsdocTypeGeneric",
        .union_type => "JsdocTypeUnion",
        .intersection_type => "JsdocTypeIntersection",
        .nullable => "JsdocTypeNullable",
        .not_nullable => "JsdocTypeNotNullable",
        .optional => "JsdocTypeOptional",
        .variadic => "JsdocTypeVariadic",
        .function_type => "JsdocTypeFunction",
        .object_type => "JsdocTypeObject",
        .object_field => "JsdocTypeObjectField",
        .object_square_bracket_property => "JsdocTypeObjectSquareBracketProperty",
        .key_value => "JsdocTypeKeyValue",
        .parameter_list => "JsdocTypeParameterList",
        .parenthesis => "JsdocTypeParenthesis",
        .tuple_type => "JsdocTypeTuple",
        .typeof_type => "JsdocTypeTypeof",
        .keyof_type => "JsdocTypeKeyof",
        .import_type => "JsdocTypeImport",
        .infer_type => "JsdocTypeInfer",
        .name_path => "JsdocTypeNamePath",
        .property => "JsdocTypeProperty",
        .special_name_path => "JsdocTypeSpecialNamePath",
        .predicate => "JsdocTypePredicate",
        .asserts_type => "JsdocTypeAsserts",
        .asserts_plain => "JsdocTypeAssertsPlain",
        .readonly_property => "JsdocTypeReadonlyProperty",
        .readonly_array => "JsdocTypeReadonlyArray",
        .conditional => "JsdocTypeConditional",
        .type_parameter => "JsdocTypeTypeParameter",
        .call_signature => "JsdocTypeCallSignature",
        .constructor_signature => "JsdocTypeConstructorSignature",
        .method_signature => "JsdocTypeMethodSignature",
        .indexed_access_index => "JsdocTypeIndexedAccessIndex",
        .template_literal => "JsdocTypeTemplateLiteral",
        .computed_property => "JsdocTypeComputedProperty",
        .computed_method => "JsdocTypeComputedMethod",
        .symbol_type => "JsdocTypeSymbol",
        .index_signature => "JsdocTypeIndexSignature",
    };
}

const KEYS_EMPTY: [0][]const u8 = [];
const KEYS_ELEMENT: [1][]const u8 = ["element"];
const KEYS_ELEMENTS: [1][]const u8 = ["elements"];
const KEYS_LEFT_RIGHT: [2][]const u8 = ["left", "right"];
const KEYS_LEFT_ELEMENTS: [2][]const u8 = ["left", "elements"];
const KEYS_FUNC: [3][]const u8 = ["typeParameters", "parameters", "returnType"];
const KEYS_OBJ_FIELD: [2][]const u8 = ["key", "right"];
const KEYS_KEY_VALUE: [1][]const u8 = ["right"];
const KEYS_COND: [4][]const u8 = ["checksType", "extendsType", "trueType", "falseType"];
const KEYS_TPARAM: [3][]const u8 = ["name", "constraint", "defaultValue"];
const KEYS_VALUE: [1][]const u8 = ["value"];

pub fn visitorKeys(kind: NodeKind): []const []const u8 {
    return switch (kind) {
        .any_type, .unknown_type, .undefined_type, .null_type, .name, .number_lit,
        .string_value, .property, .special_name_path, .symbol_type => &KEYS_EMPTY,

        .nullable, .not_nullable, .optional, .variadic, .parenthesis,
        .typeof_type, .keyof_type, .import_type, .infer_type,
        .readonly_property, .readonly_array, .asserts_plain => &KEYS_ELEMENT,

        .union_type, .intersection_type, .object_type, .parameter_list,
        .tuple_type, .template_literal => &KEYS_ELEMENTS,

        .generic => &KEYS_LEFT_ELEMENTS,

        .name_path, .predicate, .asserts_type, .indexed_access_index => &KEYS_LEFT_RIGHT,

        .function_type, .call_signature, .constructor_signature,
        .method_signature, .computed_method => &KEYS_FUNC,

        .object_field, .object_square_bracket_property, .index_signature => &KEYS_OBJ_FIELD,
        .key_value => &KEYS_KEY_VALUE,
        .conditional => &KEYS_COND,
        .type_parameter => &KEYS_TPARAM,
        .computed_property => &KEYS_VALUE,
    };
}

pub struct NodeMeta {
    brackets: BracketStyle = .none,
    dot: bool = false,
    quote: QuoteStyle = .none,
    position: ModifierPosition = .prefix,
    pathType: PathType = .property,
    specialType: SpecialNamePathType = .module,
    optional: bool = false,
    readonlyFlag: bool = false,
    variadic: bool = false,
    hasSquareBrackets: bool = false,
    arrow: bool = false,
    constructorFlag: bool = false,
    hasParenthesis: bool = true,
    hasReturnType: bool = false,
    uniqueFlag: bool = false,
    separator: u8 = ',',
}

pub struct AstNode {
    kind: NodeKind,
    text: []const u8 = "",
    numValue: f64 = 0.0,
    meta: NodeMeta = NodeMeta{},
    start: usize = 0,
    end: usize = 0,

    // Child slots
    element: (*AstNode)? = null,
    left: (*AstNode)? = null,
    right: (*AstNode)? = null,
    keyNode: (*AstNode)? = null,
    valueNode: (*AstNode)? = null,
    returnType: (*AstNode)? = null,
    checksType: (*AstNode)? = null,
    extendsType: (*AstNode)? = null,
    trueType: (*AstNode)? = null,
    falseType: (*AstNode)? = null,
    constraint: (*AstNode)? = null,
    defaultValue: (*AstNode)? = null,

    elements: []*AstNode = &.{},
    parameters: []*AstNode = &.{},
    typeParameters: []*AstNode = &.{},
    literals: [][]const u8 = &.{},

    pub fn typeName(): []const u8 {
        return nodeTypeName(_.kind);
    }

    pub fn childCount(): usize {
        let n: usize = 0;
        if (_.element != null) n += 1;
        if (_.left != null) n += 1;
        if (_.right != null) n += 1;
        if (_.keyNode != null) n += 1;
        if (_.valueNode != null) n += 1;
        if (_.returnType != null) n += 1;
        if (_.checksType != null) n += 1;
        if (_.extendsType != null) n += 1;
        if (_.trueType != null) n += 1;
        if (_.falseType != null) n += 1;
        if (_.constraint != null) n += 1;
        if (_.defaultValue != null) n += 1;
        n += _.elements.len + _.parameters.len + _.typeParameters.len;
        return n;
    }
}

pub struct AstPool {
    arena: std.heap.ArenaAllocator,

    pub static fn init(childAllocator: std.mem.Allocator): AstPool {
        return AstPool{
            arena: std.heap.ArenaAllocator.init(childAllocator),
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn create(*_, node: AstNode): !*AstNode {
        let ptr = try _.arena.allocator().create(AstNode);
        ptr.* = node;
        return ptr;
    }

    pub fn dupeNodes(*_, items: []const *AstNode): ![]*AstNode {
        return try _.arena.allocator().dupe(*AstNode, items);
    }

    pub fn dupeStrings(*_, items: []const []const u8): ![][]const u8 {
        return try _.arena.allocator().dupe([]const u8, items);
    }

    pub fn dupeStr(*_, s: []const u8): ![]u8 {
        return try _.arena.allocator().dupe(u8, s);
    }

    pub fn makeName(*_, name: []const u8, start: usize, end: usize): !*AstNode {
        return try _.create(AstNode{
            kind: .name,
            text: try _.dupeStr(name),
            start: start,
            end: end,
        });
    }

    pub fn makeSimple(*_, kind: NodeKind, start: usize, end: usize): !*AstNode {
        return try _.create(AstNode{
            kind: kind,
            start: start,
            end: end,
        });
    }

    pub fn makeUnary(*_, kind: NodeKind, elem: (*AstNode)?, meta: NodeMeta, start: usize, end: usize): !*AstNode {
        return try _.create(AstNode{
            kind: kind,
            element: elem,
            meta: meta,
            start: start,
            end: end,
        });
    }

    pub fn makeBinary(*_, kind: NodeKind, left: *AstNode, right: *AstNode, meta: NodeMeta): !*AstNode {
        return try _.create(AstNode{
            kind: kind,
            left: left,
            right: right,
            meta: meta,
            start: left.start,
            end: right.end,
        });
    }

    pub fn makeList(*_, kind: NodeKind, items: []const *AstNode, meta: NodeMeta, start: usize, end: usize): !*AstNode {
        return try _.create(AstNode{
            kind: kind,
            elements: try _.dupeNodes(items),
            meta: meta,
            start: start,
            end: end,
        });
    }
}
