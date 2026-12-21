// Typed AST declaration wrappers mirroring ts-morph's declaration & class-member classes.
import { strEq } from "cap:ascii";
import {
    SyntaxKind, ModifierFlags, NodeFlags, Scope, VariableDeclarationKind, ModuleDeclarationKind,
} from "./syntax_kind.cp";
import { CommentRange } from "./scanner.cp";
import { Node, AstTree, NodeId, NO_NODE } from "./ast_node.cp";
import { ParsedJsDoc, parseJsDocComment } from "./parser_types.cp";
const std = @import("std");

/// Helper: extract text of a node's `name_node`, or empty string if absent.
pub fn nodeNameText(node: Node): string {
    if (n := node.getNameNode()) {
        return n.getText();
    }
    return "";
}

/// Helper: extract text of a node's `type_node`, or null if absent.
pub fn nodeTypeText(node: Node): string? {
    if (t := node.getTypeNode()) {
        return t.getText();
    }
    return null;
}

/// Helper: extract Scope (public/protected/private) from a node's modifier flags.
pub fn nodeScope(node: Node): Scope? {
    const flags = node.getModifierFlags();
    if ((flags & ModifierFlags.Private) != 0) return .Private;
    if ((flags & ModifierFlags.Protected) != 0) return .Protected;
    if ((flags & ModifierFlags.Public) != 0) return .Public;
    return null;
}

/// Helper: collect leading JSDoc comments for any declaration node.
pub fn collectJsDocs(alloc: std.mem.Allocator, node: Node): ![]ParsedJsDoc {
    const leading = try node.getLeadingCommentRanges(alloc);
    defer { unsafe { alloc.free(leading); } }
    let docs = std.ArrayListUnmanaged(ParsedJsDoc).empty;
    errdefer {
        for (d of docs.items) {
            let dm = d;
            dm.deinit(alloc);
        }
        docs.deinit(alloc);
    }
    for (c of leading) {
        if (c.is_jsdoc) {
            const parsed = try parseJsDocComment(alloc, node.tree.source_text, c);
            try docs.append(alloc, parsed);
        }
    }
    return try docs.toOwnedSlice(alloc);
}

/// Wrapper for `@decorator` / `@decorator(args...)`.
pub struct Decorator {
    node: Node,

    pub fn getText(): string { return _.node.getText(); }
    pub fn getExpression(): Node? { return _.node.getExtraNode(); }

    pub fn isDecoratorFactory(): bool {
        if (expr := _.getExpression()) {
            return expr.getKind() == .CallExpression;
        }
        return false;
    }

    pub fn getName(): string {
        const expr = _.getExpression() orelse return "";
        if (expr.getKind() == .CallExpression) {
            if (callee := expr.getAuxNode()) {
                if (callee.getKind() == .PropertyAccessExpression) {
                    return nodeNameText(callee);
                }
                return callee.getText();
            }
        }
        if (expr.getKind() == .PropertyAccessExpression) {
            return nodeNameText(expr);
        }
        return expr.getText();
    }

    pub fn getFullName(): string {
        const expr = _.getExpression() orelse return "";
        if (expr.getKind() == .CallExpression) {
            if (callee := expr.getAuxNode()) {
                return callee.getText();
            }
        }
        return expr.getText();
    }

    pub fn getArguments(alloc: std.mem.Allocator): ![]Node {
        const expr = _.getExpression() orelse return try unsafe { alloc.alloc(Node, 0) };
        if (expr.getKind() != .CallExpression) return try unsafe { alloc.alloc(Node, 0) };
        const ids = expr.getChildIds();
        if (ids.len <= 1) return try unsafe { alloc.alloc(Node, 0) };
        let out = try unsafe { alloc.alloc(Node, ids.len - 1) };
        let i: usize = 1;
        while (i < ids.len) : (i += 1) {
            out[i - 1] = Node{ tree: _.node.tree, id: ids[i] };
        }
        return out;
    }
}

/// Wrapper for generic type parameter `<T extends Base = Default>`.
pub struct TypeParameterDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getConstraint(): Node? { return _.node.getTypeNode(); }
    pub fn getDefault(): Node? { return _.node.getExtraNode(); }
    pub fn isConst(): bool { return _.node.hasModifier(ModifierFlags.Const); }
    pub fn hasInModifier(): bool { return _.node.hasModifier(ModifierFlags.In); }
    pub fn hasOutModifier(): bool { return _.node.hasModifier(ModifierFlags.Out); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for function/method/constructor parameter.
pub struct ParameterDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn getTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getInitializer(): Node? { return _.node.getExtraNode(); }
    pub fn hasInitializer(): bool { return _.getInitializer() != null; }
    pub fn hasQuestionToken(): bool { return _.node.hasNodeFlag(NodeFlags.QuestionToken); }
    pub fn isOptional(): bool { return _.hasQuestionToken() or _.hasInitializer() or _.isRestParameter(); }
    pub fn isRestParameter(): bool { return _.node.hasNodeFlag(NodeFlags.DotDotDotToken); }
    pub fn isReadonly(): bool { return _.node.hasModifier(ModifierFlags.Readonly); }
    pub fn isOverride(): bool { return _.node.hasModifier(ModifierFlags.Override); }
    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn isParameterProperty(): bool {
        return (_.node.getModifierFlags() & ModifierFlags.ParameterPropertyModifier) != 0;
    }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator {
        return collectDecorators(alloc, _.node);
    }
}

/// Wrapper for class property declaration.
pub struct PropertyDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn getTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getInitializer(): Node? { return _.node.getExtraNode(); }
    pub fn hasInitializer(): bool { return _.getInitializer() != null; }
    pub fn hasQuestionToken(): bool { return _.node.hasNodeFlag(NodeFlags.QuestionToken); }
    pub fn hasExclamationToken(): bool { return _.node.hasNodeFlag(NodeFlags.ExclamationToken); }
    pub fn isStatic(): bool { return _.node.hasModifier(ModifierFlags.Static); }
    pub fn isReadonly(): bool { return _.node.hasModifier(ModifierFlags.Readonly); }
    pub fn isAbstract(): bool { return _.node.hasModifier(ModifierFlags.Abstract); }
    pub fn isOverride(): bool { return _.node.hasModifier(ModifierFlags.Override); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn getText(): string { return _.node.getText(); }
    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator { return collectDecorators(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
}

/// Wrapper for interface/type-literal property signature.
pub struct PropertySignature {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getTypeText(): string? { return nodeTypeText(_.node); }
    pub fn hasQuestionToken(): bool { return _.node.hasNodeFlag(NodeFlags.QuestionToken); }
    pub fn isReadonly(): bool { return _.node.hasModifier(ModifierFlags.Readonly); }
    pub fn getText(): string { return _.node.getText(); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
}

/// Wrapper for interface/type-literal method signature.
pub struct MethodSignature {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn hasQuestionToken(): bool { return _.node.hasNodeFlag(NodeFlags.QuestionToken); }
    pub fn getReturnTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getReturnTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration { return collectParameters(alloc, _.node); }
    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
}

/// Wrapper for class method declaration.
pub struct MethodDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getReturnTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getReturnTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn getBodyText(): string? { return extractBlockInnerText(_.getBody()); }
    pub fn hasQuestionToken(): bool { return _.node.hasNodeFlag(NodeFlags.QuestionToken); }
    pub fn isStatic(): bool { return _.node.hasModifier(ModifierFlags.Static); }
    pub fn isAsync(): bool { return _.node.hasModifier(ModifierFlags.Async); }
    pub fn isGenerator(): bool { return _.node.hasNodeFlag(NodeFlags.Generator); }
    pub fn isAbstract(): bool { return _.node.hasModifier(ModifierFlags.Abstract); }
    pub fn isOverride(): bool { return _.node.hasModifier(ModifierFlags.Override); }
    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration { return collectParameters(alloc, _.node); }
    pub fn getParameter(name: string): ParameterDeclaration? { return findParameterByName(_.node, name); }
    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator { return collectDecorators(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for class constructor declaration.
pub struct ConstructorDeclaration {
    node: Node,

    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn getBodyText(): string? { return extractBlockInnerText(_.getBody()); }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration { return collectParameters(alloc, _.node); }
    pub fn getParameter(name: string): ParameterDeclaration? { return findParameterByName(_.node, name); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for class `get foo()` accessor.
pub struct GetAccessorDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getReturnTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getReturnTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn getBodyText(): string? { return extractBlockInnerText(_.getBody()); }
    pub fn isStatic(): bool { return _.node.hasModifier(ModifierFlags.Static); }
    pub fn isAbstract(): bool { return _.node.hasModifier(ModifierFlags.Abstract); }
    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator { return collectDecorators(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for class `set foo(v)` accessor.
pub struct SetAccessorDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn getBodyText(): string? { return extractBlockInnerText(_.getBody()); }
    pub fn isStatic(): bool { return _.node.hasModifier(ModifierFlags.Static); }
    pub fn isAbstract(): bool { return _.node.hasModifier(ModifierFlags.Abstract); }
    pub fn getScope(): Scope? { return nodeScope(_.node); }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration { return collectParameters(alloc, _.node); }
    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator { return collectDecorators(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for `function name(...) { ... }` declaration.
pub struct FunctionDeclaration {
    node: Node,

    pub fn getName(): string? {
        const s = nodeNameText(_.node);
        return if (s.len > 0) s else null;
    }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn isDefaultExport(): bool { return _.node.hasModifier(ModifierFlags.Default); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn isAsync(): bool { return _.node.hasModifier(ModifierFlags.Async); }
    pub fn isGenerator(): bool { return _.node.hasNodeFlag(NodeFlags.Generator); }
    pub fn isOverload(): bool { return _.getBody() == null; }
    pub fn getReturnTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getReturnTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getBody(): Node? { return _.node.getExtraNode(); }
    pub fn getBodyText(): string? { return extractBlockInnerText(_.getBody()); }
    pub fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration { return collectParameters(alloc, _.node); }
    pub fn getParameter(name: string): ParameterDeclaration? { return findParameterByName(_.node, name); }
    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for `class Name extends Base implements I1, I2 { ... }` declaration.
pub struct ClassDeclaration {
    node: Node,

    pub fn getName(): string? {
        const s = nodeNameText(_.node);
        return if (s.len > 0) s else null;
    }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn isDefaultExport(): bool { return _.node.hasModifier(ModifierFlags.Default); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn isAbstract(): bool { return _.node.hasModifier(ModifierFlags.Abstract); }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getExtends(): Node? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .HeritageClause and child.raw().operator_kind == .ExtendsKeyword) {
                return child.getFirstChild();
            }
        }
        return null;
    }

    pub fn getImplements(alloc: std.mem.Allocator): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .HeritageClause and child.raw().operator_kind == .ImplementsKeyword) {
                for (tid of child.getChildIds()) {
                    try out.append(alloc, Node{ tree: _.node.tree, id: tid });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getDecorators(alloc: std.mem.Allocator): ![]Decorator { return collectDecorators(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }

    pub fn getConstructors(alloc: std.mem.Allocator): ![]ConstructorDeclaration {
        let out = std.ArrayListUnmanaged(ConstructorDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .Constructor) {
                try out.append(alloc, ConstructorDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration {
        let out = std.ArrayListUnmanaged(PropertyDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertyDeclaration) {
                try out.append(alloc, PropertyDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getProperty(name: string): PropertyDeclaration? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertyDeclaration and strEq(nodeNameText(child), name)) {
                return PropertyDeclaration{ node: child };
            }
        }
        return null;
    }

    pub fn getInstanceProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration {
        let out = std.ArrayListUnmanaged(PropertyDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertyDeclaration and !child.hasModifier(ModifierFlags.Static)) {
                try out.append(alloc, PropertyDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getStaticProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration {
        let out = std.ArrayListUnmanaged(PropertyDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertyDeclaration and child.hasModifier(ModifierFlags.Static)) {
                try out.append(alloc, PropertyDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getMethods(alloc: std.mem.Allocator): ![]MethodDeclaration {
        let out = std.ArrayListUnmanaged(MethodDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodDeclaration) {
                try out.append(alloc, MethodDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getMethod(name: string): MethodDeclaration? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodDeclaration and strEq(nodeNameText(child), name)) {
                return MethodDeclaration{ node: child };
            }
        }
        return null;
    }

    pub fn getStaticMethods(alloc: std.mem.Allocator): ![]MethodDeclaration {
        let out = std.ArrayListUnmanaged(MethodDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodDeclaration and child.hasModifier(ModifierFlags.Static)) {
                try out.append(alloc, MethodDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getInstanceMethods(alloc: std.mem.Allocator): ![]MethodDeclaration {
        let out = std.ArrayListUnmanaged(MethodDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodDeclaration and !child.hasModifier(ModifierFlags.Static)) {
                try out.append(alloc, MethodDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getGetAccessors(alloc: std.mem.Allocator): ![]GetAccessorDeclaration {
        let out = std.ArrayListUnmanaged(GetAccessorDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .GetAccessor) {
                try out.append(alloc, GetAccessorDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getSetAccessors(alloc: std.mem.Allocator): ![]SetAccessorDeclaration {
        let out = std.ArrayListUnmanaged(SetAccessorDeclaration).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .SetAccessor) {
                try out.append(alloc, SetAccessorDeclaration{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Wrapper for `interface Name<T> extends Base { ... }` declaration.
pub struct InterfaceDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn isDefaultExport(): bool { return _.node.hasModifier(ModifierFlags.Default); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getExtends(alloc: std.mem.Allocator): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .HeritageClause) {
                for (tid of child.getChildIds()) {
                    try out.append(alloc, Node{ tree: _.node.tree, id: tid });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }

    pub fn getProperties(alloc: std.mem.Allocator): ![]PropertySignature {
        let out = std.ArrayListUnmanaged(PropertySignature).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertySignature) {
                try out.append(alloc, PropertySignature{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getProperty(name: string): PropertySignature? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .PropertySignature and strEq(nodeNameText(child), name)) {
                return PropertySignature{ node: child };
            }
        }
        return null;
    }

    pub fn getMethods(alloc: std.mem.Allocator): ![]MethodSignature {
        let out = std.ArrayListUnmanaged(MethodSignature).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodSignature) {
                try out.append(alloc, MethodSignature{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getMethod(name: string): MethodSignature? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .MethodSignature and strEq(nodeNameText(child), name)) {
                return MethodSignature{ node: child };
            }
        }
        return null;
    }
}

/// Wrapper for `type Name<T> = Type;`.
pub struct TypeAliasDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getTypeText(): string { return nodeTypeText(_.node) orelse ""; }
    pub fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration { return collectTypeParameters(alloc, _.node); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for `Key = Value` inside an enum.
pub struct EnumMember {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getInitializer(): Node? { return _.node.getExtraNode(); }
    pub fn hasInitializer(): bool { return _.getInitializer() != null; }
    pub fn getValueText(): string? {
        if (init_node := _.getInitializer()) return init_node.getText();
        return null;
    }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for `[const] enum Name { ... }`.
pub struct EnumDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn isConstEnum(): bool { return _.node.hasModifier(ModifierFlags.Const); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getMembers(alloc: std.mem.Allocator): ![]EnumMember {
        let out = std.ArrayListUnmanaged(EnumMember).empty;
        errdefer out.deinit(alloc);
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .EnumMember) {
                try out.append(alloc, EnumMember{ node: child });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getMember(name: string): EnumMember? {
        for (cid of _.node.getChildIds()) {
            const child = Node{ tree: _.node.tree, id: cid };
            if (child.getKind() == .EnumMember and strEq(nodeNameText(child), name)) {
                return EnumMember{ node: child };
            }
        }
        return null;
    }
}

/// Wrapper for `name: Type = init` inside a VariableStatement.
pub struct VariableDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn getNameNode(): Node? { return _.node.getNameNode(); }
    pub fn getTypeNode(): Node? { return _.node.getTypeNode(); }
    pub fn getTypeText(): string? { return nodeTypeText(_.node); }
    pub fn getInitializer(): Node? { return _.node.getExtraNode(); }
    pub fn hasInitializer(): bool { return _.getInitializer() != null; }
    pub fn hasExclamationToken(): bool { return _.node.hasNodeFlag(NodeFlags.ExclamationToken); }
    pub fn getText(): string { return _.node.getText(); }
}

/// Wrapper for `export const/let/var ...;`.
pub struct VariableStatement {
    node: Node,

    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getDeclarationList(): Node? { return _.node.getExtraNode(); }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getDeclarationKind(): VariableDeclarationKind {
        if (list := _.getDeclarationList()) {
            if (list.hasNodeFlag(NodeFlags.Const)) return .Const;
            if (list.hasNodeFlag(NodeFlags.Let)) return .Let;
            if (list.hasNodeFlag(NodeFlags.Using)) return .Using;
        }
        return .Var;
    }

    pub fn getDeclarationKindKeyword(): string {
        return _.getDeclarationKind().toKeyword();
    }

    pub fn getDeclarations(alloc: std.mem.Allocator): ![]VariableDeclaration {
        let out = std.ArrayListUnmanaged(VariableDeclaration).empty;
        errdefer out.deinit(alloc);
        if (list := _.getDeclarationList()) {
            for (cid of list.getChildIds()) {
                const child = Node{ tree: _.node.tree, id: cid };
                if (child.getKind() == .VariableDeclaration) {
                    try out.append(alloc, VariableDeclaration{ node: child });
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc { return collectJsDocs(alloc, _.node); }
}

/// Wrapper for `namespace Foo { ... }` / `module "foo" { ... }`.
pub struct ModuleDeclaration {
    node: Node,

    pub fn getName(): string { return nodeNameText(_.node); }
    pub fn isExported(): bool { return _.node.hasModifier(ModifierFlags.Export); }
    pub fn hasDeclareKeyword(): bool { return _.node.hasModifier(ModifierFlags.Ambient); }
    pub fn getDeclarationKind(): ModuleDeclarationKind {
        return if (_.node.hasNodeFlag(NodeFlags.Namespace)) .Namespace else .Module;
    }
    pub fn getBody(): Node? { return _.node.getFirstChildByKind(.ModuleBlock); }
    pub fn getText(): string { return _.node.getText(); }

    pub fn getStatements(alloc: std.mem.Allocator): ![]Node {
        if (body := _.getBody()) {
            return try body.getChildren(alloc);
        }
        return try unsafe { alloc.alloc(Node, 0) };
    }
}

// ==================== Internal Collection Helpers ====================

fn collectDecorators(alloc: std.mem.Allocator, parent: Node): ![]Decorator {
    let out = std.ArrayListUnmanaged(Decorator).empty;
    errdefer out.deinit(alloc);
    for (cid of parent.getChildIds()) {
        const child = Node{ tree: parent.tree, id: cid };
        if (child.getKind() == .Decorator) {
            try out.append(alloc, Decorator{ node: child });
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn collectParameters(alloc: std.mem.Allocator, parent: Node): ![]ParameterDeclaration {
    let out = std.ArrayListUnmanaged(ParameterDeclaration).empty;
    errdefer out.deinit(alloc);
    for (cid of parent.getChildIds()) {
        const child = Node{ tree: parent.tree, id: cid };
        if (child.getKind() == .Parameter) {
            try out.append(alloc, ParameterDeclaration{ node: child });
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn findParameterByName(parent: Node, name: string): ParameterDeclaration? {
    for (cid of parent.getChildIds()) {
        const child = Node{ tree: parent.tree, id: cid };
        if (child.getKind() == .Parameter and strEq(nodeNameText(child), name)) {
            return ParameterDeclaration{ node: child };
        }
    }
    return null;
}

fn collectTypeParameters(alloc: std.mem.Allocator, parent: Node): ![]TypeParameterDeclaration {
    let out = std.ArrayListUnmanaged(TypeParameterDeclaration).empty;
    errdefer out.deinit(alloc);
    for (cid of parent.getChildIds()) {
        const child = Node{ tree: parent.tree, id: cid };
        if (child.getKind() == .TypeParameter) {
            try out.append(alloc, TypeParameterDeclaration{ node: child });
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn extractBlockInnerText(body_opt: Node?): string? {
    const body = body_opt orelse return null;
    const raw = body.getText();
    if (raw.len >= 2 and raw[0] == '{' and raw[raw.len - 1] == '}') {
        return std.mem.trim(u8, raw[1 .. raw.len - 1], " \t\r\n");
    }
    return raw;
}
