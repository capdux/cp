// GraphQL Query Language AST matching upstream `graphql_parser::query::ast`.

const std = @import("std");
import { Pos, Span } from "./position.cp";
import { Value, Type, Directive, Argument } from "./common.cp";

/// Root of a parsed GraphQL query document (owns a heap-allocated ArenaAllocator for all AST allocations).
pub struct QueryDocument {
    backing: std.mem.Allocator;
    arena: *std.heap.ArenaAllocator;
    definitions: []QueryDefinition;

    pub fn deinit(*_) {
        _.arena.deinit();
        _.backing.destroy(_.arena);
    }

    pub fn definitionCount(): usize {
        return _.definitions.len;
    }
}

/// Top-level definition in a GraphQL query document.
pub union(enum) QueryDefinition {
    Operation: OperationDefinition,
    Fragment: FragmentDefinition,
}

/// Operation definition (shorthand selection set, query, mutation, or subscription).
pub union(enum) OperationDefinition {
    SelectionSet: SelectionSet,
    Query: QueryOp,
    Mutation: MutationOp,
    Subscription: SubscriptionOp,
}

/// `query Name($v: Int = 1) @dir { ... }`
pub struct QueryOp {
    position: Pos;
    name: ([]const u8)?;
    variable_definitions: []VariableDefinition;
    directives: []Directive;
    selection_set: SelectionSet;
}

/// `mutation Name($v: Int) @dir { ... }`
pub struct MutationOp {
    position: Pos;
    name: ([]const u8)?;
    variable_definitions: []VariableDefinition;
    directives: []Directive;
    selection_set: SelectionSet;
}

/// `subscription Name($v: Int) @dir { ... }`
pub struct SubscriptionOp {
    position: Pos;
    name: ([]const u8)?;
    variable_definitions: []VariableDefinition;
    directives: []Directive;
    selection_set: SelectionSet;
}

/// `fragment Name on Type @dir { ... }`
pub struct FragmentDefinition {
    position: Pos;
    name: []const u8;
    type_condition: TypeCondition;
    directives: []Directive;
    selection_set: SelectionSet;
}

/// `$var: Type = defaultValue`
pub struct VariableDefinition {
    position: Pos;
    name: []const u8;
    var_type: Type;
    default_value: Value?;
}

/// `{ selection1 selection2 ... }`
pub struct SelectionSet {
    span: Span;
    items: []Selection;
}

/// An item inside a selection set.
pub union(enum) Selection {
    Field: Field,
    FragmentSpread: FragmentSpread,
    InlineFragment: InlineFragment,
}

/// `alias: name(args...) @dirs { subselections }`
pub struct Field {
    position: Pos;
    alias: ([]const u8)?;
    name: []const u8;
    arguments: []Argument;
    directives: []Directive;
    selection_set: SelectionSet;
}

/// `...FragmentName @dirs`
pub struct FragmentSpread {
    position: Pos;
    fragment_name: []const u8;
    directives: []Directive;
}

/// `on TypeName`
pub union(enum) TypeCondition {
    On: []const u8,
}

/// `... on TypeName @dirs { selections }`
pub struct InlineFragment {
    position: Pos;
    type_condition: TypeCondition?;
    directives: []Directive;
    selection_set: SelectionSet;
}
