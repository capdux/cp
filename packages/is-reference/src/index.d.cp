// Type definitions for CP

export enum NodeType {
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
    Other
}

export class Node {
    node_type: NodeType,
    name: &[]u8,
    computed: bool,
    object: (&Node)?,
    property: (&Node)?,
    meta: (&Node)?,
    value: (&Node)?,
    local: (&Node)?,
}

export fn isReference(node: &Node, parent: (&Node)?): bool;
