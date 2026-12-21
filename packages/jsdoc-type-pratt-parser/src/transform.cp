const std = @import("std");
import {
    NodeKind, NodeMeta, AstNode, AstPool, QuoteStyle
} from "./ast.cp";

pub enum CatharsisKind {
    name_expression,
    type_application,
    type_union,
    record_type,
    field_type,
    function_type,
    nullable_type,
    non_nullable_type,
    optional_type,
    rest_type,
    all_literal,
    null_literal,
    undefined_literal,
    unknown_literal,
}

pub fn catharsisKindName(kind: CatharsisKind): []const u8 {
    return switch (kind) {
        .name_expression => "NameExpression",
        .type_application => "TypeApplication",
        .type_union => "TypeUnion",
        .record_type => "RecordType",
        .field_type => "FieldType",
        .function_type => "FunctionType",
        .nullable_type => "NullableType",
        .non_nullable_type => "NonNullableType",
        .optional_type => "OptionalType",
        .rest_type => "RestType",
        .all_literal => "AllLiteral",
        .null_literal => "NullLiteral",
        .undefined_literal => "UndefinedLiteral",
        .unknown_literal => "UnknownLiteral",
    };
}

pub struct CatharsisNode {
    kind: CatharsisKind,
    name: []const u8 = "",
    expression: (*CatharsisNode)? = null,
    result: (*CatharsisNode)? = null,
    elements: []*CatharsisNode = &.{},
    applications: []*CatharsisNode = &.{},
    fields: []*CatharsisNode = &.{},
    params: []*CatharsisNode = &.{},
    optional: bool = false,
    nullable: bool = false,
    repeatable: bool = false,
}

pub fn catharsisTransform(allocator: std.mem.Allocator, node: *const AstNode): !*CatharsisNode {
    let res = try unsafe { allocator.create(CatharsisNode) };
    res.* = CatharsisNode{ kind: .unknown_literal };

    switch (node.kind) {
        .any_type => {
            res.kind = .all_literal;
        },
        .unknown_type => {
            res.kind = .unknown_literal;
        },
        .null_type => {
            res.kind = .null_literal;
        },
        .undefined_type => {
            res.kind = .undefined_literal;
        },
        .name, .number_lit, .string_value, .property, .special_name_path, .symbol_type => {
            res.kind = .name_expression;
            res.name = try unsafe { allocator.dupe(u8, node.text) };
        },
        .nullable => {
            res.kind = .nullable_type;
            res.nullable = true;
            if (el := node.element) {
                res.expression = try catharsisTransform(allocator, el);
            }
        },
        .not_nullable => {
            res.kind = .non_nullable_type;
            res.nullable = false;
            if (el := node.element) {
                res.expression = try catharsisTransform(allocator, el);
            }
        },
        .optional => {
            res.kind = .optional_type;
            res.optional = true;
            if (el := node.element) {
                res.expression = try catharsisTransform(allocator, el);
            }
        },
        .variadic => {
            res.kind = .rest_type;
            res.repeatable = true;
            if (el := node.element) {
                res.expression = try catharsisTransform(allocator, el);
            }
        },
        .parenthesis => {
            if (el := node.element) {
                unsafe { allocator.destroy(res); }
                return try catharsisTransform(allocator, el);
            }
        },
        .union_type, .intersection_type => {
            res.kind = .type_union;
            let elems = try unsafe { allocator.alloc(*CatharsisNode, node.elements.len) };
            for (i of 0..node.elements.len) {
                elems[i] = try catharsisTransform(allocator, node.elements[i]);
            }
            res.elements = elems;
        },
        .generic => {
            res.kind = .type_application;
            if (l := node.left) {
                res.expression = try catharsisTransform(allocator, l);
            }
            let apps = try unsafe { allocator.alloc(*CatharsisNode, node.elements.len) };
            for (i of 0..node.elements.len) {
                apps[i] = try catharsisTransform(allocator, node.elements[i]);
            }
            res.applications = apps;
        },
        .object_type => {
            res.kind = .record_type;
            let flds = try unsafe { allocator.alloc(*CatharsisNode, node.elements.len) };
            for (i of 0..node.elements.len) {
                flds[i] = try catharsisTransform(allocator, node.elements[i]);
            }
            res.fields = flds;
        },
        .object_field, .key_value => {
            res.kind = .field_type;
            res.name = try unsafe { allocator.dupe(u8, node.text) };
            res.optional = node.meta.optional;
            if (r := node.right) {
                res.expression = try catharsisTransform(allocator, r);
            }
        },
        .function_type, .call_signature, .constructor_signature, .method_signature => {
            res.kind = .function_type;
            let ps = try unsafe { allocator.alloc(*CatharsisNode, node.parameters.len) };
            for (i of 0..node.parameters.len) {
                ps[i] = try catharsisTransform(allocator, node.parameters[i]);
            }
            res.params = ps;
            if (ret := node.returnType) {
                res.result = try catharsisTransform(allocator, ret);
            }
        },
        else => {
            res.kind = .name_expression;
            res.name = try unsafe { allocator.dupe(u8, node.text) };
        },
    }
    return res;
}

pub fn identityTransform(pool: *AstPool, node: *const AstNode): !*AstNode {
    let cloned = AstNode{
        kind: node.kind,
        text: try pool.dupeStr(node.text),
        numValue: node.numValue,
        meta: node.meta,
        start: node.start,
        end: node.end,
    };

    if (el := node.element) cloned.element = try identityTransform(pool, el);
    if (l := node.left) cloned.left = try identityTransform(pool, l);
    if (r := node.right) cloned.right = try identityTransform(pool, r);
    if (k := node.keyNode) cloned.keyNode = try identityTransform(pool, k);
    if (v := node.valueNode) cloned.valueNode = try identityTransform(pool, v);
    if (ret := node.returnType) cloned.returnType = try identityTransform(pool, ret);
    if (c := node.checksType) cloned.checksType = try identityTransform(pool, c);
    if (e := node.extendsType) cloned.extendsType = try identityTransform(pool, e);
    if (t := node.trueType) cloned.trueType = try identityTransform(pool, t);
    if (f := node.falseType) cloned.falseType = try identityTransform(pool, f);
    if (con := node.constraint) cloned.constraint = try identityTransform(pool, con);
    if (def := node.defaultValue) cloned.defaultValue = try identityTransform(pool, def);

    if (node.elements.len > 0) {
        let arr = try pool.allocator().alloc(*AstNode, node.elements.len);
        for (i of 0..node.elements.len) arr[i] = try identityTransform(pool, node.elements[i]);
        cloned.elements = arr;
    }
    if (node.parameters.len > 0) {
        let arr = try pool.allocator().alloc(*AstNode, node.parameters.len);
        for (i of 0..node.parameters.len) arr[i] = try identityTransform(pool, node.parameters[i]);
        cloned.parameters = arr;
    }
    if (node.typeParameters.len > 0) {
        let arr = try pool.allocator().alloc(*AstNode, node.typeParameters.len);
        for (i of 0..node.typeParameters.len) arr[i] = try identityTransform(pool, node.typeParameters[i]);
        cloned.typeParameters = arr;
    }
    if (node.literals.len > 0) {
        let arr = try pool.allocator().alloc([]const u8, node.literals.len);
        for (i of 0..node.literals.len) arr[i] = try pool.dupeStr(node.literals[i]);
        cloned.literals = arr;
    }

    return try pool.create(cloned);
}

pub const MaybeConstAstNode = (*const AstNode)?;
pub const TraverseCallback = *const fn (ctx: *anyopaque, node: *const AstNode, parent: MaybeConstAstNode, prop: []const u8) void;

pub fn traverse(
    node: *const AstNode,
    ctx: *anyopaque,
    onEnter: TraverseCallback?,
    onLeave: TraverseCallback?
) {
    traverseInner(node, null, "", ctx, onEnter, onLeave);
}

fn traverseInner(
    node: *const AstNode,
    parent: (*const AstNode)?,
    prop: []const u8,
    ctx: *anyopaque,
    onEnter: TraverseCallback?,
    onLeave: TraverseCallback?
) {
    if (enterFn := onEnter) enterFn(ctx, node, parent, prop);

    if (el := node.element) traverseInner(el, node, "element", ctx, onEnter, onLeave);
    if (l := node.left) traverseInner(l, node, "left", ctx, onEnter, onLeave);
    if (k := node.keyNode) traverseInner(k, node, "key", ctx, onEnter, onLeave);
    if (r := node.right) traverseInner(r, node, "right", ctx, onEnter, onLeave);
    if (v := node.valueNode) traverseInner(v, node, "value", ctx, onEnter, onLeave);
    for (tp of node.typeParameters) traverseInner(tp, node, "typeParameters", ctx, onEnter, onLeave);
    for (p of node.parameters) traverseInner(p, node, "parameters", ctx, onEnter, onLeave);
    if (ret := node.returnType) traverseInner(ret, node, "returnType", ctx, onEnter, onLeave);
    for (el of node.elements) traverseInner(el, node, "elements", ctx, onEnter, onLeave);
    if (c := node.checksType) traverseInner(c, node, "checksType", ctx, onEnter, onLeave);
    if (e := node.extendsType) traverseInner(e, node, "extendsType", ctx, onEnter, onLeave);
    if (t := node.trueType) traverseInner(t, node, "trueType", ctx, onEnter, onLeave);
    if (f := node.falseType) traverseInner(f, node, "falseType", ctx, onEnter, onLeave);
    if (con := node.constraint) traverseInner(con, node, "constraint", ctx, onEnter, onLeave);
    if (def := node.defaultValue) traverseInner(def, node, "defaultValue", ctx, onEnter, onLeave);

    if (leaveFn := onLeave) leaveFn(ctx, node, parent, prop);
}

pub fn countNodes(node: *const AstNode): usize {
    let total: usize = 1;
    if (el := node.element) total += countNodes(el);
    if (l := node.left) total += countNodes(l);
    if (k := node.keyNode) total += countNodes(k);
    if (r := node.right) total += countNodes(r);
    if (v := node.valueNode) total += countNodes(v);
    for (tp of node.typeParameters) total += countNodes(tp);
    for (p of node.parameters) total += countNodes(p);
    if (ret := node.returnType) total += countNodes(ret);
    for (el of node.elements) total += countNodes(el);
    if (c := node.checksType) total += countNodes(c);
    if (e := node.extendsType) total += countNodes(e);
    if (t := node.trueType) total += countNodes(t);
    if (f := node.falseType) total += countNodes(f);
    if (con := node.constraint) total += countNodes(con);
    if (def := node.defaultValue) total += countNodes(def);
    return total;
}

pub fn collectNodeKinds(allocator: std.mem.Allocator, node: *const AstNode): ![]NodeKind {
    let list = std.ArrayList(NodeKind).empty;
    errdefer list.deinit(allocator);
    try collectInner(allocator, &list, node);
    return try list.toOwnedSlice(allocator);
}

fn collectInner(allocator: std.mem.Allocator, list: *std.ArrayList(NodeKind), node: *const AstNode): !void {
    try list.append(allocator, node.kind);
    if (el := node.element) try collectInner(allocator, list, el);
    if (l := node.left) try collectInner(allocator, list, l);
    if (k := node.keyNode) try collectInner(allocator, list, k);
    if (r := node.right) try collectInner(allocator, list, r);
    if (v := node.valueNode) try collectInner(allocator, list, v);
    for (tp of node.typeParameters) try collectInner(allocator, list, tp);
    for (p of node.parameters) try collectInner(allocator, list, p);
    if (ret := node.returnType) try collectInner(allocator, list, ret);
    for (el of node.elements) try collectInner(allocator, list, el);
    if (c := node.checksType) try collectInner(allocator, list, c);
    if (e := node.extendsType) try collectInner(allocator, list, e);
    if (t := node.trueType) try collectInner(allocator, list, t);
    if (f := node.falseType) try collectInner(allocator, list, f);
    if (con := node.constraint) try collectInner(allocator, list, con);
    if (def := node.defaultValue) try collectInner(allocator, list, def);
}
