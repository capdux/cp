const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    QuoteStyle, ModifierPosition, PathType, SpecialNamePathType,
    BracketStyle, NodeKind, AstNode
} from "./ast.cp";

pub struct StringifyOptions {
    spaceAfterComma: bool = true,
    spaceAroundUnion: bool = true,
    spaceAroundIntersection: bool = true,
    preserveDotGeneric: bool = true,
}

pub fn quoteString(allocator: std.mem.Allocator, value: []const u8, style: QuoteStyle): ![]u8 {
    if (style == .none) return try unsafe { allocator.dupe(u8, value) };
    const q: u8 = switch (style) {
        .single => '\'',
        .double => '"',
        .backtick => '`',
        .none => '"',
    };
    let out = OwnedBytes.init(allocator);
    try out.appendByte(q);
    try out.appendSlice(value);
    try out.appendByte(q);
    return try out.toOwnedSlice();
}

fn writeNode(allocator: std.mem.Allocator, out: *std.ArrayList(u8), node: *const AstNode, opts: StringifyOptions): !void {
    switch (node.kind) {
        .any_type => try out.append(allocator, '*'),
        .unknown_type => try out.append(allocator, '?'),
        .undefined_type => try out.appendSlice(allocator, "undefined"),
        .null_type => try out.appendSlice(allocator, "null"),
        .name => try out.appendSlice(allocator, node.text),
        .number_lit => try out.appendSlice(allocator, node.text),
        .string_value => {
            const q = try quoteString(allocator, node.text, node.meta.quote);
            defer { unsafe { allocator.free(q); } }
            try out.appendSlice(allocator, q);
        },
        .property => {
            if (node.meta.quote != .none) {
                const q = try quoteString(allocator, node.text, node.meta.quote);
                defer { unsafe { allocator.free(q); } }
                try out.appendSlice(allocator, q);
            } else {
                try out.appendSlice(allocator, node.text);
            }
        },
        .special_name_path => {
            const prefix = switch (node.meta.specialType) {
                .event => "event:",
                .external => "external:",
                .module => "module:",
            };
            try out.appendSlice(allocator, prefix);
            if (node.meta.quote != .none) {
                const q = try quoteString(allocator, node.text, node.meta.quote);
                defer { unsafe { allocator.free(q); } }
                try out.appendSlice(allocator, q);
            } else {
                try out.appendSlice(allocator, node.text);
            }
        },
        .nullable => {
            if (node.meta.position == .prefix) try out.append(allocator, '?');
            if (el := node.element) try writeNode(allocator, out, el, opts);
            if (node.meta.position == .suffix) try out.append(allocator, '?');
        },
        .not_nullable => {
            if (node.meta.position == .prefix) try out.append(allocator, '!');
            if (el := node.element) try writeNode(allocator, out, el, opts);
            if (node.meta.position == .suffix) try out.append(allocator, '!');
        },
        .optional => {
            if (el := node.element) try writeNode(allocator, out, el, opts);
            try out.append(allocator, '=');
        },
        .variadic => {
            if (node.meta.hasSquareBrackets) try out.append(allocator, '[');
            if (node.meta.position == .prefix) try out.appendSlice(allocator, "...");
            if (el := node.element) try writeNode(allocator, out, el, opts);
            if (node.meta.position == .suffix) try out.appendSlice(allocator, "...");
            if (node.meta.hasSquareBrackets) try out.append(allocator, ']');
        },
        .parenthesis => {
            try out.append(allocator, '(');
            if (el := node.element) try writeNode(allocator, out, el, opts);
            try out.append(allocator, ')');
        },
        .parameter_list => {
            try out.append(allocator, '(');
            try writeNodeList(allocator, out, node.elements, if (opts.spaceAfterComma) ", " else ",", opts);
            try out.append(allocator, ')');
        },
        .union_type => {
            const sep = if (opts.spaceAroundUnion) " | " else "|";
            try writeNodeList(allocator, out, node.elements, sep, opts);
        },
        .intersection_type => {
            const sep = if (opts.spaceAroundIntersection) " & " else "&";
            try writeNodeList(allocator, out, node.elements, sep, opts);
        },
        .generic => {
            if (node.meta.brackets == .square && node.elements.len == 1) {
                try writeNode(allocator, out, node.elements[0], opts);
                try out.appendSlice(allocator, "[]");
            } else {
                if (l := node.left) try writeNode(allocator, out, l, opts);
                if (node.meta.dot && opts.preserveDotGeneric) try out.append(allocator, '.');
                try out.append(allocator, '<');
                try writeNodeList(allocator, out, node.elements, if (opts.spaceAfterComma) ", " else ",", opts);
                try out.append(allocator, '>');
            }
        },
        .tuple_type => {
            try out.append(allocator, '[');
            try writeNodeList(allocator, out, node.elements, if (opts.spaceAfterComma) ", " else ",", opts);
            try out.append(allocator, ']');
        },
        .object_type => {
            try out.append(allocator, '{');
            if (node.elements.len > 0) {
                try out.append(allocator, ' ');
                const sep = if (node.meta.separator == ';') "; " else ", ";
                try writeNodeList(allocator, out, node.elements, sep, opts);
                try out.append(allocator, ' ');
            }
            try out.append(allocator, '}');
        },
        .object_field => {
            if (node.meta.readonlyFlag) try out.appendSlice(allocator, "readonly ");
            if (k := node.keyNode) {
                try writeNode(allocator, out, k, opts);
            } else {
                try out.appendSlice(allocator, node.text);
            }
            if (node.meta.optional) try out.append(allocator, '?');
            if (r := node.right) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, r, opts);
            }
        },
        .object_square_bracket_property, .index_signature => {
            if (node.meta.readonlyFlag) try out.appendSlice(allocator, "readonly ");
            try out.append(allocator, '[');
            try out.appendSlice(allocator, node.text);
            if (k := node.keyNode) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, k, opts);
            }
            try out.append(allocator, ']');
            if (node.meta.optional) try out.append(allocator, '?');
            if (r := node.right) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, r, opts);
            }
        },
        .key_value => {
            if (node.meta.variadic) try out.appendSlice(allocator, "...");
            try out.appendSlice(allocator, node.text);
            if (node.meta.optional) try out.append(allocator, '?');
            if (r := node.right) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, r, opts);
            }
        },
        .function_type => {
            if (node.meta.arrow) {
                if (node.typeParameters.len > 0) {
                    try out.append(allocator, '<');
                    try writeNodeList(allocator, out, node.typeParameters, ", ", opts);
                    try out.append(allocator, '>');
                }
                if (node.meta.hasParenthesis) try out.append(allocator, '(');
                try writeNodeList(allocator, out, node.parameters, ", ", opts);
                if (node.meta.hasParenthesis) try out.append(allocator, ')');
                try out.appendSlice(allocator, " => ");
                if (ret := node.returnType) try writeNode(allocator, out, ret, opts);
            } else {
                try out.appendSlice(allocator, if (node.meta.constructorFlag) "new" else "function");
                if (node.typeParameters.len > 0) {
                    try out.append(allocator, '<');
                    try writeNodeList(allocator, out, node.typeParameters, ", ", opts);
                    try out.append(allocator, '>');
                }
                if (node.meta.hasParenthesis) {
                    try out.append(allocator, '(');
                    try writeNodeList(allocator, out, node.parameters, ", ", opts);
                    try out.append(allocator, ')');
                }
                if (ret := node.returnType) {
                    try out.appendSlice(allocator, ": ");
                    try writeNode(allocator, out, ret, opts);
                }
            }
        },
        .call_signature => {
            if (node.typeParameters.len > 0) {
                try out.append(allocator, '<');
                try writeNodeList(allocator, out, node.typeParameters, ", ", opts);
                try out.append(allocator, '>');
            }
            try out.append(allocator, '(');
            try writeNodeList(allocator, out, node.parameters, ", ", opts);
            try out.append(allocator, ')');
            if (ret := node.returnType) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, ret, opts);
            }
        },
        .constructor_signature => {
            try out.appendSlice(allocator, "new ");
            if (node.typeParameters.len > 0) {
                try out.append(allocator, '<');
                try writeNodeList(allocator, out, node.typeParameters, ", ", opts);
                try out.append(allocator, '>');
            }
            try out.append(allocator, '(');
            try writeNodeList(allocator, out, node.parameters, ", ", opts);
            try out.append(allocator, ')');
            if (ret := node.returnType) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, ret, opts);
            }
        },
        .method_signature, .computed_method => {
            try out.appendSlice(allocator, node.text);
            if (node.meta.optional) try out.append(allocator, '?');
            if (node.typeParameters.len > 0) {
                try out.append(allocator, '<');
                try writeNodeList(allocator, out, node.typeParameters, ", ", opts);
                try out.append(allocator, '>');
            }
            try out.append(allocator, '(');
            try writeNodeList(allocator, out, node.parameters, ", ", opts);
            try out.append(allocator, ')');
            if (ret := node.returnType) {
                try out.appendSlice(allocator, ": ");
                try writeNode(allocator, out, ret, opts);
            }
        },
        .type_parameter => {
            try out.appendSlice(allocator, node.text);
            if (c := node.constraint) {
                try out.appendSlice(allocator, " extends ");
                try writeNode(allocator, out, c, opts);
            }
            if (d := node.defaultValue) {
                try out.appendSlice(allocator, " = ");
                try writeNode(allocator, out, d, opts);
            }
        },
        .typeof_type => {
            try out.appendSlice(allocator, "typeof ");
            if (el := node.element) try writeNode(allocator, out, el, opts);
        },
        .keyof_type => {
            try out.appendSlice(allocator, "keyof ");
            if (el := node.element) try writeNode(allocator, out, el, opts);
        },
        .readonly_property, .readonly_array => {
            try out.appendSlice(allocator, "readonly ");
            if (el := node.element) try writeNode(allocator, out, el, opts);
        },
        .import_type => {
            try out.appendSlice(allocator, "import(");
            if (el := node.element) try writeNode(allocator, out, el, opts);
            try out.append(allocator, ')');
        },
        .infer_type => {
            try out.appendSlice(allocator, "infer ");
            if (el := node.element) try writeNode(allocator, out, el, opts);
        },
        .name_path => {
            if (l := node.left) try writeNode(allocator, out, l, opts);
            const ch: u8 = switch (node.meta.pathType) {
                .property => '.',
                .inner => '~',
                .instance => '#',
            };
            try out.append(allocator, ch);
            if (r := node.right) try writeNode(allocator, out, r, opts);
        },
        .indexed_access_index => {
            if (l := node.left) try writeNode(allocator, out, l, opts);
            try out.append(allocator, '[');
            if (r := node.right) try writeNode(allocator, out, r, opts);
            try out.append(allocator, ']');
        },
        .predicate => {
            if (l := node.left) try writeNode(allocator, out, l, opts);
            try out.appendSlice(allocator, " is ");
            if (r := node.right) try writeNode(allocator, out, r, opts);
        },
        .asserts_type => {
            try out.appendSlice(allocator, "asserts ");
            if (l := node.left) try writeNode(allocator, out, l, opts);
            try out.appendSlice(allocator, " is ");
            if (r := node.right) try writeNode(allocator, out, r, opts);
        },
        .asserts_plain => {
            try out.appendSlice(allocator, "asserts ");
            if (el := node.element) try writeNode(allocator, out, el, opts);
        },
        .conditional => {
            if (c := node.checksType) try writeNode(allocator, out, c, opts);
            try out.appendSlice(allocator, " extends ");
            if (e := node.extendsType) try writeNode(allocator, out, e, opts);
            try out.appendSlice(allocator, " ? ");
            if (t := node.trueType) try writeNode(allocator, out, t, opts);
            try out.appendSlice(allocator, " : ");
            if (f := node.falseType) try writeNode(allocator, out, f, opts);
        },
        .template_literal => {
            try out.append(allocator, '`');
            for (i of 0..node.literals.len) {
                try out.appendSlice(allocator, node.literals[i]);
                if (i < node.elements.len) {
                    try out.appendSlice(allocator, "${");
                    try writeNode(allocator, out, node.elements[i], opts);
                    try out.append(allocator, '}');
                }
            }
            try out.append(allocator, '`');
        },
        .symbol_type => {
            if (node.meta.uniqueFlag) try out.appendSlice(allocator, "unique ");
            try out.appendSlice(allocator, "symbol");
            if (el := node.element) {
                try out.append(allocator, '(');
                try writeNode(allocator, out, el, opts);
                try out.append(allocator, ')');
            }
        },
        .computed_property => {
            try out.append(allocator, '[');
            if (v := node.valueNode) try writeNode(allocator, out, v, opts);
            try out.append(allocator, ']');
        },
    }
}

fn writeNodeList(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    items: []const *AstNode,
    sep: []const u8,
    opts: StringifyOptions
): !void {
    for (i of 0..items.len) {
        if (i > 0) try out.appendSlice(allocator, sep);
        try writeNode(allocator, out, items[i], opts);
    }
}

pub fn stringify(allocator: std.mem.Allocator, node: *const AstNode): ![]u8 {
    return try stringifyWithOptions(allocator, node, StringifyOptions{});
}

pub fn stringifyWithOptions(allocator: std.mem.Allocator, node: *const AstNode, opts: StringifyOptions): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try writeNode(allocator, &out, node, opts);
    return try out.toOwnedSlice(allocator);
}
