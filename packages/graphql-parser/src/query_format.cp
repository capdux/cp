// GraphQL Query AST pretty-printer and minifier matching `graphql_parser::query::{format, minify}`.

const std = @import("std");
import { Style, Formatter } from "./format.cp";
import { TokenStream, Kind } from "./tokenizer.cp";
import { ParseError, mapTokenErr } from "./common.cp";
import {
    QueryDocument,
    QueryDefinition,
    OperationDefinition,
    QueryOp,
    MutationOp,
    SubscriptionOp,
    FragmentDefinition,
    VariableDefinition,
    SelectionSet,
    Selection,
    Field,
    FragmentSpread,
    TypeCondition,
    InlineFragment,
} from "./query_ast.cp";

/// Formats a parsed `QueryDocument` using the default 2-space style.
pub fn formatQuery(allocator: std.mem.Allocator, doc: *const QueryDocument): ([]u8)! {
    return formatQueryWithStyle(allocator, doc, Style.defaultStyle());
}

/// Formats a parsed `QueryDocument` using a custom `Style`.
pub fn formatQueryWithStyle(allocator: std.mem.Allocator, doc: *const QueryDocument, style: Style): ([]u8)! {
    let f = Formatter.init(allocator, style);
    errdefer f.deinit();

    for (i of 0..doc.definitions.len) {
        if (i > 0) try f.margin();
        try formatDefinition(&f, doc.definitions[i]);
    }
    return f.toOwnedSlice();
}

fn formatDefinition(f: *Formatter, def: QueryDefinition): (void)! {
    switch (def) {
        .Operation => |op| try formatOperation(f, op),
        .Fragment => |frag| try formatFragmentDefinition(f, frag),
    }
}

fn formatOperation(f: *Formatter, op: OperationDefinition): (void)! {
    switch (op) {
        .SelectionSet => |ss| {
            try f.startLine();
            try formatSelectionSet(f, ss);
        },
        .Query => |q| try formatNamedOp(f, "query", q.name, q.variable_definitions, q.directives, q.selection_set),
        .Mutation => |m| try formatNamedOp(f, "mutation", m.name, m.variable_definitions, m.directives, m.selection_set),
        .Subscription => |s| try formatNamedOp(f, "subscription", s.name, s.variable_definitions, s.directives, s.selection_set),
    }
}

fn formatNamedOp(
    f: *Formatter,
    kw: []const u8,
    name: ([]const u8)?,
    vars: []const VariableDefinition,
    dirs: []const @import("./common.cp").Directive,
    ss: SelectionSet,
): (void)! {
    try f.startLine();
    try f.writeStr(kw);
    if (n := name) {
        try f.writeByte(' ');
        try f.writeStr(n);
    }
    if (vars.len > 0) {
        try f.writeByte('(');
        for (i of 0..vars.len) {
            if (i > 0) try f.writeStr(", ");
            try formatVariableDefinition(f, vars[i]);
        }
        try f.writeByte(')');
    }
    try f.formatDirectives(dirs);
    try f.writeByte(' ');
    try formatSelectionSet(f, ss);
}

fn formatVariableDefinition(f: *Formatter, v: VariableDefinition): (void)! {
    try f.writeByte('$');
    try f.writeStr(v.name);
    try f.writeStr(": ");
    try f.formatType(v.var_type);
    if (def_val := v.default_value) {
        try f.writeStr(" = ");
        try f.formatValue(def_val);
    }
}

fn formatFragmentDefinition(f: *Formatter, frag: FragmentDefinition): (void)! {
    try f.startLine();
    try f.writeStr("fragment ");
    try f.writeStr(frag.name);
    try f.writeByte(' ');
    try formatTypeCondition(f, frag.type_condition);
    try f.formatDirectives(frag.directives);
    try f.writeByte(' ');
    try formatSelectionSet(f, frag.selection_set);
}

fn formatTypeCondition(f: *Formatter, tc: TypeCondition): (void)! {
    switch (tc) {
        .On => |name| {
            try f.writeStr("on ");
            try f.writeStr(name);
        },
    }
}

fn formatSelectionSet(f: *Formatter, ss: SelectionSet): (void)! {
    try f.startBlock();
    for (item of ss.items) {
        try formatSelection(f, item);
    }
    try f.endBlock();
}

fn formatSelection(f: *Formatter, sel: Selection): (void)! {
    switch (sel) {
        .Field => |fld| try formatField(f, fld),
        .FragmentSpread => |sp| try formatFragmentSpread(f, sp),
        .InlineFragment => |inf| try formatInlineFragment(f, inf),
    }
}

fn formatField(f: *Formatter, fld: Field): (void)! {
    try f.startLine();
    if (a := fld.alias) {
        try f.writeStr(a);
        try f.writeStr(": ");
    }
    try f.writeStr(fld.name);
    try f.formatArguments(fld.arguments);
    try f.formatDirectives(fld.directives);
    if (fld.selection_set.items.len > 0) {
        try f.writeByte(' ');
        try formatSelectionSet(f, fld.selection_set);
    } else {
        try f.endLine();
    }
}

fn formatFragmentSpread(f: *Formatter, sp: FragmentSpread): (void)! {
    try f.startLine();
    try f.writeStr("...");
    try f.writeStr(sp.fragment_name);
    try f.formatDirectives(sp.directives);
    try f.endLine();
}

fn formatInlineFragment(f: *Formatter, inf: InlineFragment): (void)! {
    try f.startLine();
    try f.writeStr("...");
    if (tc := inf.type_condition) {
        try f.writeByte(' ');
        try formatTypeCondition(f, tc);
    }
    try f.formatDirectives(inf.directives);
    try f.writeByte(' ');
    try formatSelectionSet(f, inf.selection_set);
}

/// Minifies a GraphQL query string by stripping comments and unnecessary whitespace
/// while preserving a single space between adjacent non-punctuator tokens.
pub fn minifyQuery(allocator: std.mem.Allocator, src: []const u8): ParseError![]u8 {
    let ts = TokenStream.init(src);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let prev_was_punct = true;
    while (!ts.isEof()) {
        const tok = ts.nextToken() catch |e| return mapTokenErr(e);
        const is_punct = tok.kind == .Punctuator;
        if (!prev_was_punct and !is_punct) {
            out.append(allocator, ' ') catch return ParseError.OutOfMemory;
        }
        out.appendSlice(allocator, tok.value) catch return ParseError.OutOfMemory;
        prev_was_punct = is_punct;
    }
    return out.toOwnedSlice(allocator) catch return ParseError.OutOfMemory;
}
