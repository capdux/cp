// Expression, Literal, TypeNode, and JSDoc AST wrappers mirroring ts-morph.
import { strEq } from "cap:ascii";
import { SyntaxKind, ModifierFlags, NodeFlags, textFromSyntaxKind } from "./syntax_kind.cp";
import { Node, NO_NODE } from "./ast_node.cp";
import { stripQuotes } from "./ast_modules.cp";
import { ParameterDeclaration } from "./ast_declarations.cp";
const std = @import("std");

/// Wrapper for Identifier node.
pub struct Identifier {
    node: Node,

    pub fn getText(): string { return _.node.getText(); }
    pub fn getName(): string { return _.node.getText(); }
    pub fn getStart(): usize { return _.node.getStart(); }
    pub fn getEnd(): usize { return _.node.getEnd(); }
}

/// Wrapper for StringLiteral node.
pub struct StringLiteral {
    node: Node,

    pub fn getText(): string { return _.node.getText(); }
    pub fn getLiteralValue(): string { return stripQuotes(_.node.getText()); }
    pub fn isSingleQuoted(): bool {
        const t = _.node.getText();
        return t.len >= 2 and t[0] == '\'';
    }
}

/// Wrapper for NumericLiteral node.
pub struct NumericLiteral {
    node: Node,

    pub fn getText(): string { return _.node.getText(); }
    pub fn getLiteralValue(): f64? {
        const t = _.node.getText();
        return std.fmt.parseFloat(f64, t) catch null;
    }
    pub fn getIntValue(): i64? {
        const t = _.node.getText();
        return std.fmt.parseInt(i64, t, 0) catch null;
    }
}

/// Wrapper for CallExpression (`callee(arg1, arg2)`).
pub struct CallExpression {
    node: Node,

    pub fn getExpression(): Node? { return _.node.getAuxNode(); }
    pub fn getCalleeText(): string {
        if (c := _.getExpression()) return c.getText();
        return "";
    }
    pub fn getArguments(alloc: std.mem.Allocator): ![]Node {
        const ids = _.node.getChildIds();
        if (ids.len <= 1) return try unsafe { alloc.alloc(Node, 0) };
        let out = try unsafe { alloc.alloc(Node, ids.len - 1) };
        let i: usize = 1;
        while (i < ids.len) : (i += 1) {
            out[i - 1] = Node{ tree: _.node.tree, id: ids[i] };
        }
        return out;
    }
    pub fn getArgumentCount(): usize {
        const c = _.node.getChildCount();
        return if (c > 0) (c - 1) else 0;
    }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for NewExpression (`new Foo(arg1, arg2)`).
pub struct NewExpression {
    node: Node,

    pub fn getExpression(): Node? { return _.node.getAuxNode(); }
    pub fn getArguments(alloc: std.mem.Allocator): ![]Node {
        const ids = _.node.getChildIds();
        if (ids.len <= 1) return try unsafe { alloc.alloc(Node, 0) };
        let out = try unsafe { alloc.alloc(Node, ids.len - 1) };
        let i: usize = 1;
        while (i < ids.len) : (i += 1) {
            out[i - 1] = Node{ tree: _.node.tree, id: ids[i] };
        }
        return out;
    }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for PropertyAccessExpression (`obj.prop` or `obj?.prop`).
pub struct PropertyAccessExpression {
    node: Node,

    pub fn getExpression(): Node? { return _.node.getAuxNode(); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn getName(): string {
        if (n := _.getNameNode()) return n.getText();
        return "";
    }
    pub fn hasQuestionDotToken(): bool { return _.node.hasNodeFlag(NodeFlags.OptionalChain); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for ElementAccessExpression (`arr[idx]`).
pub struct ElementAccessExpression {
    node: Node,

    pub fn getExpression(): Node? { return _.node.getAuxNode(); }
    pub fn getArgumentExpression(): Node? { return _.node.getExtraNode(); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for BinaryExpression (`left op right`).
pub struct BinaryExpression {
    node: Node,

    pub fn getLeft(): Node? { return _.node.getAuxNode(); }
    pub fn getRight(): Node? { return _.node.getExtraNode(); }
    pub fn getOperatorKind(): SyntaxKind { return _.node.raw().operator_kind; }
    pub fn getOperatorText(): string { return textFromSyntaxKind(_.getOperatorKind()); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for ArrowFunction (`(a, b) => expr` or `async (a) => { ... }`).
pub struct ArrowFunction {
    node: Node,

    pub fn isAsync(): bool { return _.node.hasModifier(ModifierFlags.Async); }
    pub fn getReturnTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn isExpressionBody(): bool {
        if (b := _.getBody()) return b.getKind() != .Block;
        return false;
    }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration {
        let out = std.ArrayListUnmanaged(ParameterDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .Parameter) {
                try out.append(alloc, ParameterDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for PropertyAssignment (`key: value`) inside ObjectLiteralExpression.
pub struct PropertyAssignment {
    node: Node,

    pub fn getName(): string {
        if (n := _.node.getNameNode()) return n.getText();
        return "";
    }
    pub fn getInitializer(): Node? { return _.node.getExtraNode(); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for ObjectLiteralExpression (`{ a: 1, b }`).
pub struct ObjectLiteralExpression {
    node: Node,

    pub fn getProperties(alloc: std.mem.Allocator): ![]Node {
        return try _.node.getChildren(alloc);
    }

    pub fn getProperty(name: string): Node? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (n := child.getNameNode()) {
                if (strEq(stripQuotes(n.getText()), name)) return child;
            }
        }
        return null;
    }

    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for ArrayLiteralExpression (`[1, 2, 3]`).
pub struct ArrayLiteralExpression {
    node: Node,

    pub fn getElements(alloc: std.mem.Allocator): ![]Node {
        return try _.node.getChildren(alloc);
    }
    pub fn getElementCount(): usize { return _.node.getChildCount(); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for TypeNode (`string`, `T[]`, `A | B`, `Map<K, V>`, etc.).
pub struct TypeNode {
    node: Node,

    pub fn getKind(): SyntaxKind { return _.node.getKind(); }
    pub fn getText(): string { return _.node.getText(); }
    pub fn isUnionType(): bool { return _.getKind() == .UnionType; }
    pub fn isIntersectionType(): bool { return _.getKind() == .IntersectionType; }
    pub fn isArrayType(): bool { return _.getKind() == .ArrayType; }
    pub fn isTupleType(): bool { return _.getKind() == .TupleType; }
    pub fn isTypeReference(): bool { return _.getKind() == .TypeReference; }
    pub fn isFunctionType(): bool { return _.getKind() == .FunctionType; }
    pub fn isTypeLiteral(): bool { return _.getKind() == .TypeLiteral; }
    pub fn isLiteralType(): bool { return _.getKind() == .LiteralType; }

    pub fn getTypeName(): string {
        if (_.isTypeReference()) {
            if (n := _.node.getNameNode()) return n.getText();
        }
        return _.getText();
    }

    pub fn getElementTypeNode(): TypeNode? {
        if (_.isArrayType()) {
            if (t := _.node.getTypeNode()) return TypeNode{ node: t };
        }
        return null;
    }

    pub fn getTypeArguments(alloc: std.mem.Allocator): ![]TypeNode {
        if (!_.isTypeReference()) return try unsafe { alloc.alloc(TypeNode, 0) };
        const ids = _.node.getChildIds();
        if (ids.len <= 1) return try unsafe { alloc.alloc(TypeNode, 0) };
        let out = try unsafe { alloc.alloc(TypeNode, ids.len - 1) };
        let i: usize = 1;
        while (i < ids.len) : (i += 1) {
            out[i - 1] = TypeNode{ node: Node{ tree: _.node.tree, id: ids[i] } };
        }
        return out;
    }

    pub fn getUnionOrIntersectionTypes(alloc: std.mem.Allocator): ![]TypeNode {
        if (!_.isUnionType() and !_.isIntersectionType()) return try unsafe { alloc.alloc(TypeNode, 0) };
        const ids = _.node.getChildIds();
        let out = try unsafe { alloc.alloc(TypeNode, ids.len) };
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            out[i] = TypeNode{ node: Node{ tree: _.node.tree, id: ids[i] } };
        }
        return out;
    }
}
