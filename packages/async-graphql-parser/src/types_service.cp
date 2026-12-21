// GraphQL Service/Schema document (SDL) AST types.
// Mirrors crates.io/async-graphql-parser types/service.rs.
const std = @import("std");
import { Name, ConstValue } from "../../async-graphql-value/src/index.cp";
import { Pos } from "./pos.cp";
import { GqlType, ConstDirective } from "./types_common.cp";

/// All 19 standard GraphQL directive locations.
pub enum DirectiveLocation: u8 {
    Query,
    Mutation,
    Subscription,
    Field,
    FragmentDefinition,
    FragmentSpread,
    InlineFragment,
    VariableDefinition,
    Schema,
    Scalar,
    Object,
    FieldDefinition,
    ArgumentDefinition,
    Interface,
    Union,
    Enum,
    EnumValue,
    InputObject,
    InputFieldDefinition,

    pub static fn fromStr(s: []const u8): DirectiveLocation? {
        if (std.mem.eql(u8, s, "QUERY")) return DirectiveLocation.Query;
        if (std.mem.eql(u8, s, "MUTATION")) return DirectiveLocation.Mutation;
        if (std.mem.eql(u8, s, "SUBSCRIPTION")) return DirectiveLocation.Subscription;
        if (std.mem.eql(u8, s, "FIELD")) return DirectiveLocation.Field;
        if (std.mem.eql(u8, s, "FRAGMENT_DEFINITION")) return DirectiveLocation.FragmentDefinition;
        if (std.mem.eql(u8, s, "FRAGMENT_SPREAD")) return DirectiveLocation.FragmentSpread;
        if (std.mem.eql(u8, s, "INLINE_FRAGMENT")) return DirectiveLocation.InlineFragment;
        if (std.mem.eql(u8, s, "VARIABLE_DEFINITION")) return DirectiveLocation.VariableDefinition;
        if (std.mem.eql(u8, s, "SCHEMA")) return DirectiveLocation.Schema;
        if (std.mem.eql(u8, s, "SCALAR")) return DirectiveLocation.Scalar;
        if (std.mem.eql(u8, s, "OBJECT")) return DirectiveLocation.Object;
        if (std.mem.eql(u8, s, "FIELD_DEFINITION")) return DirectiveLocation.FieldDefinition;
        if (std.mem.eql(u8, s, "ARGUMENT_DEFINITION")) return DirectiveLocation.ArgumentDefinition;
        if (std.mem.eql(u8, s, "INTERFACE")) return DirectiveLocation.Interface;
        if (std.mem.eql(u8, s, "UNION")) return DirectiveLocation.Union;
        if (std.mem.eql(u8, s, "ENUM")) return DirectiveLocation.Enum;
        if (std.mem.eql(u8, s, "ENUM_VALUE")) return DirectiveLocation.EnumValue;
        if (std.mem.eql(u8, s, "INPUT_OBJECT")) return DirectiveLocation.InputObject;
        if (std.mem.eql(u8, s, "INPUT_FIELD_DEFINITION")) return DirectiveLocation.InputFieldDefinition;
        return null;
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            DirectiveLocation.Query => "QUERY",
            DirectiveLocation.Mutation => "MUTATION",
            DirectiveLocation.Subscription => "SUBSCRIPTION",
            DirectiveLocation.Field => "FIELD",
            DirectiveLocation.FragmentDefinition => "FRAGMENT_DEFINITION",
            DirectiveLocation.FragmentSpread => "FRAGMENT_SPREAD",
            DirectiveLocation.InlineFragment => "INLINE_FRAGMENT",
            DirectiveLocation.VariableDefinition => "VARIABLE_DEFINITION",
            DirectiveLocation.Schema => "SCHEMA",
            DirectiveLocation.Scalar => "SCALAR",
            DirectiveLocation.Object => "OBJECT",
            DirectiveLocation.FieldDefinition => "FIELD_DEFINITION",
            DirectiveLocation.ArgumentDefinition => "ARGUMENT_DEFINITION",
            DirectiveLocation.Interface => "INTERFACE",
            DirectiveLocation.Union => "UNION",
            DirectiveLocation.Enum => "ENUM",
            DirectiveLocation.EnumValue => "ENUM_VALUE",
            DirectiveLocation.InputObject => "INPUT_OBJECT",
            DirectiveLocation.InputFieldDefinition => "INPUT_FIELD_DEFINITION",
        };
    }
}

pub struct InputValueDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    ty: GqlType,
    default_value: ConstValue?,
    directives: std.ArrayListUnmanaged(ConstDirective),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        _.name.deinit(alloc);
        _.ty.deinit(alloc);
        if (dv := _.default_value) {
            let mut_dv = dv;
            mut_dv.deinit(alloc);
            _.default_value = null;
        }
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
    }
}

pub struct FieldDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    arguments: std.ArrayListUnmanaged(InputValueDefinition),
    ty: GqlType,
    directives: std.ArrayListUnmanaged(ConstDirective),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        _.name.deinit(alloc);
        for (*a of _.arguments.items) a.deinit(alloc);
        _.arguments.deinit(alloc);
        _.ty.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
    }
}

pub struct EnumValueDefinition {
    pos: Pos,
    description: ([]u8)?,
    value: Name,
    directives: std.ArrayListUnmanaged(ConstDirective),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        _.value.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
    }
}

pub enum TypeKindTag: u8 {
    Scalar,
    Object,
    Interface,
    Union,
    Enum,
    InputObject,
}

pub struct TypeDefinition {
    pos: Pos,
    extend: bool,
    description: ([]u8)?,
    name: Name,
    directives: std.ArrayListUnmanaged(ConstDirective),
    kind: TypeKindTag,
    implements: std.ArrayListUnmanaged(Name),
    fields: std.ArrayListUnmanaged(FieldDefinition),
    members: std.ArrayListUnmanaged(Name),
    enum_values: std.ArrayListUnmanaged(EnumValueDefinition),
    input_fields: std.ArrayListUnmanaged(InputValueDefinition),

    pub static fn init(alloc: std.mem.Allocator, pos: Pos, extend: bool, name_str: []const u8, kind: TypeKindTag): !TypeDefinition {
        return TypeDefinition {
            pos: pos,
            extend: extend,
            description: null,
            name: try Name.init(alloc, name_str),
            directives: .empty,
            kind: kind,
            implements: .empty,
            fields: .empty,
            members: .empty,
            enum_values: .empty,
            input_fields: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        _.name.deinit(alloc);
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        for (*imp of _.implements.items) imp.deinit(alloc);
        _.implements.deinit(alloc);
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
        for (*m of _.members.items) m.deinit(alloc);
        _.members.deinit(alloc);
        for (*ev of _.enum_values.items) ev.deinit(alloc);
        _.enum_values.deinit(alloc);
        for (*inp of _.input_fields.items) inp.deinit(alloc);
        _.input_fields.deinit(alloc);
    }
}

pub struct SchemaDefinition {
    pos: Pos,
    extend: bool,
    description: ([]u8)?,
    directives: std.ArrayListUnmanaged(ConstDirective),
    query: Name?,
    mutation: Name?,
    subscription: Name?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        for (*d of _.directives.items) d.deinit(alloc);
        _.directives.deinit(alloc);
        if (q := _.query) { let mq = q; mq.deinit(alloc); _.query = null; }
        if (m := _.mutation) { let mm = m; mm.deinit(alloc); _.mutation = null; }
        if (s := _.subscription) { let ms = s; ms.deinit(alloc); _.subscription = null; }
    }
}

pub struct DirectiveDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    arguments: std.ArrayListUnmanaged(InputValueDefinition),
    is_repeatable: bool,
    locations: std.ArrayListUnmanaged(DirectiveLocation),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (desc := _.description) unsafe { alloc.free(desc); }
        _.description = null;
        _.name.deinit(alloc);
        for (*a of _.arguments.items) a.deinit(alloc);
        _.arguments.deinit(alloc);
        _.locations.deinit(alloc);
    }
}

pub enum TypeSystemDefinitionKind: u8 {
    Schema,
    Type,
    Directive,
}

pub struct TypeSystemDefinition {
    kind: TypeSystemDefinitionKind,
    schema: (*SchemaDefinition)?,
    type_def: (*TypeDefinition)?,
    directive: (*DirectiveDefinition)?,

    pub static fn fromSchema(alloc: std.mem.Allocator, s: SchemaDefinition): !TypeSystemDefinition {
        let p = try unsafe { alloc.create(SchemaDefinition) };
        p.* = s;
        return TypeSystemDefinition { kind: TypeSystemDefinitionKind.Schema, schema: p, type_def: null, directive: null };
    }

    pub static fn fromType(alloc: std.mem.Allocator, t: TypeDefinition): !TypeSystemDefinition {
        let p = try unsafe { alloc.create(TypeDefinition) };
        p.* = t;
        return TypeSystemDefinition { kind: TypeSystemDefinitionKind.Type, schema: null, type_def: p, directive: null };
    }

    pub static fn fromDirective(alloc: std.mem.Allocator, d: DirectiveDefinition): !TypeSystemDefinition {
        let p = try unsafe { alloc.create(DirectiveDefinition) };
        p.* = d;
        return TypeSystemDefinition { kind: TypeSystemDefinitionKind.Directive, schema: null, type_def: null, directive: p };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.schema) { p.deinit(alloc); unsafe { alloc.destroy(p); } _.schema = null; }
        if (p := _.type_def) { p.deinit(alloc); unsafe { alloc.destroy(p); } _.type_def = null; }
        if (p := _.directive) { p.deinit(alloc); unsafe { alloc.destroy(p); } _.directive = null; }
    }
}

/// Parsed GraphQL schema / service document (SDL).
pub struct ServiceDocument {
    definitions: std.ArrayListUnmanaged(TypeSystemDefinition),

    pub static fn init(): ServiceDocument {
        return ServiceDocument { definitions: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*def of _.definitions.items) def.deinit(alloc);
        _.definitions.deinit(alloc);
    }

    pub fn findType(name_str: []const u8): (*const TypeDefinition)? {
        const defs = _.definitions.items;
        let i: usize = 0;
        while (i < defs.len) {
            if (defs[i].kind == TypeSystemDefinitionKind.Type) {
                if (td := defs[i].type_def) {
                    if (td.name.eqlStr(name_str)) return td;
                }
            }
            i += 1;
        }
        return null;
    }
}
