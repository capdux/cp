// Source: npm/is-reference@3.0.3 (https://github.com/Rich-Harris/is-reference, MIT) | Upstream LOC: 51 -> CP LOC: 52 (102.0%)
// Determine whether an ESTree AST node is a variable reference.

pub enum NodeType {
    Identifier,
    MemberExpression,
    MethodDefinition,
    MetaProperty,
    PropertyDefinition,
    Property,
    ExportSpecifier,
    ImportSpecifier,
    LabeledStatement,
    BreakStatement,
    ContinueStatement,
    Other,
}

pub struct Node {
    node_type: NodeType = .Other,
    name: []const u8 = "",
    computed: bool = false,
    object: (*const Node)? = null,
    property: (*const Node)? = null,
    meta: (*const Node)? = null,
    value: (*const Node)? = null,
    local: (*const Node)? = null,
}

pub fn isReference(node: *const Node, parent: (*const Node)?): bool {
    if (node.node_type == .MemberExpression) {
        if (node.computed) return false;
        const obj = node.object ?? return false;
        return isReference(obj, node);
    }

    if (node.node_type != .Identifier) return false;
    const p = parent ?? return true;

    return switch (p.node_type) {
        .MemberExpression => p.computed || node == p.object,
        .MethodDefinition => p.computed,
        .MetaProperty => p.meta == node,
        .PropertyDefinition => p.computed || node == p.value,
        .Property => p.computed || node == p.value,
        .ExportSpecifier, .ImportSpecifier => node == p.local,
        .LabeledStatement, .BreakStatement, .ContinueStatement => false,
        else => true,
    };
}

pub const is_reference = isReference;
