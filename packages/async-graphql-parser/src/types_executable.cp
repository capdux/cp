// Executable GraphQL document AST: operations, variables, selection sets, fields, and fragments.
// Mirrors crates.io/async-graphql-parser types/executable.rs.
const std = @import("std");
import { Name, ConstValue } from "../../async-graphql-value/src/index.cp";
import { Pos } from "./pos.cp";
import { OperationType, GqlType, Argument, Directive, ConstDirective } from "./types_common.cp";

pub struct VariableDefinition {
    pos: Pos,
    name: Name,
    var_type: GqlType,
    directives: std.ArrayListUnmanaged(ConstDirective),
    default_value: ConstValue?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.var_type.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        if (dv := _.default_value) {
            let mut_dv = dv;
            mut_dv.deinit(alloc);
            _.default_value = null;
        }
    }
}

pub struct SelectionSet {
    pos: Pos,
    items: std.ArrayListUnmanaged(Selection),

    pub static fn init(pos: Pos): SelectionSet {
        return SelectionSet { pos: pos, items: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*sel of _.items.items) sel.deinit(alloc);
        _.items.deinit(alloc);
    }
}

pub enum SelectionKind: u8 {
    Field,
    FragmentSpread,
    InlineFragment,
}

pub struct Field {
    pos: Pos,
    alias: Name?,
    name: Name,
    arguments: std.ArrayListUnmanaged(Argument),
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (a := _.alias) {
            let mut_a = a;
            mut_a.deinit(alloc);
            _.alias = null;
        }
        _.name.deinit(alloc);
        for (*arg of _.arguments.items) arg.deinit(alloc);
        _.arguments.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        _.selection_set.deinit(alloc);
    }

    pub fn responseKey(): []const u8 {
        if (a := _.alias) return a.asStr();
        return _.name.asStr();
    }
}

pub struct FragmentSpread {
    pos: Pos,
    fragment_name: Name,
    directives: std.ArrayListUnmanaged(Directive),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.fragment_name.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
    }
}

pub struct InlineFragment {
    pos: Pos,
    type_condition: Name?,
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (tc := _.type_condition) {
            let mut_tc = tc;
            mut_tc.deinit(alloc);
            _.type_condition = null;
        }
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        _.selection_set.deinit(alloc);
    }
}

pub struct Selection {
    kind: SelectionKind,
    field: (*Field)?,
    fragment_spread: (*FragmentSpread)?,
    inline_fragment: (*InlineFragment)?,

    pub static fn fromField(alloc: std.mem.Allocator, f: Field): !Selection {
        let p = try unsafe { alloc.create(Field) };
        p.* = f;
        return Selection { kind: SelectionKind.Field, field: p, fragment_spread: null, inline_fragment: null };
    }

    pub static fn fromFragmentSpread(alloc: std.mem.Allocator, fs: FragmentSpread): !Selection {
        let p = try unsafe { alloc.create(FragmentSpread) };
        p.* = fs;
        return Selection { kind: SelectionKind.FragmentSpread, field: null, fragment_spread: p, inline_fragment: null };
    }

    pub static fn fromInlineFragment(alloc: std.mem.Allocator, inf: InlineFragment): !Selection {
        let p = try unsafe { alloc.create(InlineFragment) };
        p.* = inf;
        return Selection { kind: SelectionKind.InlineFragment, field: null, fragment_spread: null, inline_fragment: p };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.field) {
            p.deinit(alloc);
            unsafe { alloc.destroy(p); }
            _.field = null;
        }
        if (p := _.fragment_spread) {
            p.deinit(alloc);
            unsafe { alloc.destroy(p); }
            _.fragment_spread = null;
        }
        if (p := _.inline_fragment) {
            p.deinit(alloc);
            unsafe { alloc.destroy(p); }
            _.inline_fragment = null;
        }
    }
}

pub struct OperationDefinition {
    pos: Pos,
    ty: OperationType,
    name: Name?,
    variable_definitions: std.ArrayListUnmanaged(VariableDefinition),
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.name) {
            let mut_n = n;
            mut_n.deinit(alloc);
            _.name = null;
        }
        for (*v of _.variable_definitions.items) v.deinit(alloc);
        _.variable_definitions.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        _.selection_set.deinit(alloc);
    }
}

pub struct FragmentDefinition {
    pos: Pos,
    name: Name,
    type_condition: Name,
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.type_condition.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        _.selection_set.deinit(alloc);
    }
}

/// Parsed GraphQL executable document containing operations and fragment definitions.
pub struct ExecutableDocument {
    operations: std.ArrayListUnmanaged(OperationDefinition),
    fragments: std.ArrayListUnmanaged(FragmentDefinition),

    pub static fn init(): ExecutableDocument {
        return ExecutableDocument { operations: .empty, fragments: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*op of _.operations.items) op.deinit(alloc);
        _.operations.deinit(alloc);
        for (*fr of _.fragments.items) fr.deinit(alloc);
        _.fragments.deinit(alloc);
    }

    pub fn findOperation(name_str: ([]const u8)?): (*const OperationDefinition)? {
        const ops = _.operations.items;
        if (ops.len == 0) return null;
        if (target := name_str) {
            let i: usize = 0;
            while (i < ops.len) {
                if (n := ops[i].name) {
                    if (n.eqlStr(target)) return &ops[i];
                }
                i += 1;
            }
            return null;
        }
        if (ops.len == 1) return &ops[0];
        return null;
    }

    pub fn findFragment(name_str: []const u8): (*const FragmentDefinition)? {
        const frags = _.fragments.items;
        let i: usize = 0;
        while (i < frags.len) {
            if (frags[i].name.eqlStr(name_str)) return &frags[i];
            i += 1;
        }
        return null;
    }
}
