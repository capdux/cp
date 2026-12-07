// GraphQL Schema Definition Language (SDL) AST matching upstream `graphql_parser::schema::ast`.

const std = @import("std");
import { Pos } from "./position.cp";
import { Value, Type, Directive } from "./common.cp";

/// Root of a parsed GraphQL schema document (owns a heap-allocated ArenaAllocator for all AST nodes).
pub struct SchemaDocument {
    backing: std.mem.Allocator;
    arena: *std.heap.ArenaAllocator;
    definitions: []SchemaDefinitionItem;

    pub fn deinit(*_) {
        _.arena.deinit();
        _.backing.destroy(_.arena);
    }

    pub fn definitionCount(): usize {
        return _.definitions.len;
    }

    pub fn findType(name: []const u8): TypeDefinition? {
        for (def of _.definitions) {
            switch (def) {
                .TypeDefinition => |td| {
                    if (std.mem.eql(u8, td.typeName(), name)) return td;
                },
                else => {},
            }
        }
        return null;
    }

    pub fn findDirective(name: []const u8): DirectiveDefinition? {
        for (def of _.definitions) {
            switch (def) {
                .DirectiveDefinition => |dd| {
                    if (std.mem.eql(u8, dd.name, name)) return dd;
                },
                else => {},
            }
        }
        return null;
    }

    pub fn schemaDefinition(): SchemaDefinition? {
        for (def of _.definitions) {
            switch (def) {
                .SchemaDefinition => |sd| return sd,
                else => {},
            }
        }
        return null;
    }
}

/// Top-level definition inside a GraphQL schema document.
pub union(enum) SchemaDefinitionItem {
    SchemaDefinition: SchemaDefinition,
    TypeDefinition: TypeDefinition,
    TypeExtension: TypeExtension,
    DirectiveDefinition: DirectiveDefinition,
}

/// `schema @dirs { query: Query, mutation: Mutation, subscription: Subscription }`
pub struct SchemaDefinition {
    position: Pos;
    directives: []Directive;
    query: ([]const u8)?;
    mutation: ([]const u8)?;
    subscription: ([]const u8)?;

    pub fn hasRootTypes(): bool {
        return _.query != null or _.mutation != null or _.subscription != null;
    }
}

/// All standard GraphQL directive locations (executable and type system).
pub enum DirectiveLocation {
    // Executable directive locations
    Query,
    Mutation,
    Subscription,
    Field,
    FragmentDefinition,
    FragmentSpread,
    InlineFragment,
    VariableDefinition,
    // Type system directive locations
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
        if (std.mem.eql(u8, s, "QUERY")) return .Query;
        if (std.mem.eql(u8, s, "MUTATION")) return .Mutation;
        if (std.mem.eql(u8, s, "SUBSCRIPTION")) return .Subscription;
        if (std.mem.eql(u8, s, "FIELD")) return .Field;
        if (std.mem.eql(u8, s, "FRAGMENT_DEFINITION")) return .FragmentDefinition;
        if (std.mem.eql(u8, s, "FRAGMENT_SPREAD")) return .FragmentSpread;
        if (std.mem.eql(u8, s, "INLINE_FRAGMENT")) return .InlineFragment;
        if (std.mem.eql(u8, s, "VARIABLE_DEFINITION")) return .VariableDefinition;
        if (std.mem.eql(u8, s, "SCHEMA")) return .Schema;
        if (std.mem.eql(u8, s, "SCALAR")) return .Scalar;
        if (std.mem.eql(u8, s, "OBJECT")) return .Object;
        if (std.mem.eql(u8, s, "FIELD_DEFINITION")) return .FieldDefinition;
        if (std.mem.eql(u8, s, "ARGUMENT_DEFINITION")) return .ArgumentDefinition;
        if (std.mem.eql(u8, s, "INTERFACE")) return .Interface;
        if (std.mem.eql(u8, s, "UNION")) return .Union;
        if (std.mem.eql(u8, s, "ENUM")) return .Enum;
        if (std.mem.eql(u8, s, "ENUM_VALUE")) return .EnumValue;
        if (std.mem.eql(u8, s, "INPUT_OBJECT")) return .InputObject;
        if (std.mem.eql(u8, s, "INPUT_FIELD_DEFINITION")) return .InputFieldDefinition;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Query => "QUERY",
            .Mutation => "MUTATION",
            .Subscription => "SUBSCRIPTION",
            .Field => "FIELD",
            .FragmentDefinition => "FRAGMENT_DEFINITION",
            .FragmentSpread => "FRAGMENT_SPREAD",
            .InlineFragment => "INLINE_FRAGMENT",
            .VariableDefinition => "VARIABLE_DEFINITION",
            .Schema => "SCHEMA",
            .Scalar => "SCALAR",
            .Object => "OBJECT",
            .FieldDefinition => "FIELD_DEFINITION",
            .ArgumentDefinition => "ARGUMENT_DEFINITION",
            .Interface => "INTERFACE",
            .Union => "UNION",
            .Enum => "ENUM",
            .EnumValue => "ENUM_VALUE",
            .InputObject => "INPUT_OBJECT",
            .InputFieldDefinition => "INPUT_FIELD_DEFINITION",
        };
    }

    pub fn isExecutable(): bool {
        return switch (_) {
            .Query, .Mutation, .Subscription, .Field, .FragmentDefinition, .FragmentSpread, .InlineFragment, .VariableDefinition => true,
            else => false,
        };
    }

    pub fn isTypeSystem(): bool {
        return !_.isExecutable();
    }
}

/// `directive @name(args...) repeatable? on LOC1 | LOC2`
pub struct DirectiveDefinition {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    arguments: []InputValue;
    repeatable: bool;
    locations: []DirectiveLocation;
}

/// Type system type definitions (`scalar`, `type`, `interface`, `union`, `enum`, `input`).
pub union(enum) TypeDefinition {
    Scalar: ScalarType,
    Object: ObjectType,
    Interface: InterfaceType,
    Union: UnionType,
    Enum: EnumType,
    InputObject: InputObjectType,

    pub fn typeName(): []const u8 {
        return switch (_) {
            .Scalar => |s| s.name,
            .Object => |o| o.name,
            .Interface => |i| i.name,
            .Union => |u| u.name,
            .Enum => |e| e.name,
            .InputObject => |io| io.name,
        };
    }

    pub fn descriptionText(): ([]const u8)? {
        return switch (_) {
            .Scalar => |s| s.description,
            .Object => |o| o.description,
            .Interface => |i| i.description,
            .Union => |u| u.description,
            .Enum => |e| e.description,
            .InputObject => |io| io.description,
        };
    }
}

/// `scalar Name @dirs`
pub struct ScalarType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    directives: []Directive;
}

/// `type Name implements A & B @dirs { fields... }`
pub struct ObjectType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    implements_interfaces: [][]const u8;
    directives: []Directive;
    fields: []FieldDef;

    pub fn findField(field_name: []const u8): FieldDef? {
        for (f of _.fields) {
            if (std.mem.eql(u8, f.name, field_name)) return f;
        }
        return null;
    }
}

/// `interface Name implements A @dirs { fields... }`
pub struct InterfaceType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    implements_interfaces: [][]const u8;
    directives: []Directive;
    fields: []FieldDef;

    pub fn findField(field_name: []const u8): FieldDef? {
        for (f of _.fields) {
            if (std.mem.eql(u8, f.name, field_name)) return f;
        }
        return null;
    }
}

/// `union Name @dirs = A | B`
pub struct UnionType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    directives: []Directive;
    types: [][]const u8;

    pub fn containsType(type_name: []const u8): bool {
        for (t of _.types) {
            if (std.mem.eql(u8, t, type_name)) return true;
        }
        return false;
    }
}

/// `enum Name @dirs { VALUE1 VALUE2 }`
pub struct EnumType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    directives: []Directive;
    values: []EnumValue;

    pub fn containsValue(val_name: []const u8): bool {
        for (v of _.values) {
            if (std.mem.eql(u8, v.name, val_name)) return true;
        }
        return false;
    }
}

/// An individual value inside an `enum` definition.
pub struct EnumValue {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    directives: []Directive;
}

/// `input Name @dirs { fields... }`
pub struct InputObjectType {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    directives: []Directive;
    fields: []InputValue;

    pub fn findField(field_name: []const u8): InputValue? {
        for (f of _.fields) {
            if (std.mem.eql(u8, f.name, field_name)) return f;
        }
        return null;
    }
}

/// Field definition on an object or interface type.
pub struct FieldDef {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    arguments: []InputValue;
    field_type: Type;
    directives: []Directive;
}

/// Input value definition (field argument, directive argument, or input object field).
pub struct InputValue {
    position: Pos;
    description: ([]const u8)?;
    name: []const u8;
    value_type: Type;
    default_value: Value?;
    directives: []Directive;
}

/// Type system extensions (`extend schema/scalar/type/interface/union/enum/input`).
pub union(enum) TypeExtension {
    Schema: SchemaExtension,
    Scalar: ScalarTypeExtension,
    Object: ObjectTypeExtension,
    Interface: InterfaceTypeExtension,
    Union: UnionTypeExtension,
    Enum: EnumTypeExtension,
    InputObject: InputObjectTypeExtension,
}

/// `extend schema @dirs { query: Q }`
pub struct SchemaExtension {
    position: Pos;
    directives: []Directive;
    query: ([]const u8)?;
    mutation: ([]const u8)?;
    subscription: ([]const u8)?;
}

/// `extend scalar Name @dirs`
pub struct ScalarTypeExtension {
    position: Pos;
    name: []const u8;
    directives: []Directive;
}

/// `extend type Name implements ... @dirs { fields... }`
pub struct ObjectTypeExtension {
    position: Pos;
    name: []const u8;
    implements_interfaces: [][]const u8;
    directives: []Directive;
    fields: []FieldDef;
}

/// `extend interface Name implements ... @dirs { fields... }`
pub struct InterfaceTypeExtension {
    position: Pos;
    name: []const u8;
    implements_interfaces: [][]const u8;
    directives: []Directive;
    fields: []FieldDef;
}

/// `extend union Name @dirs = A | B`
pub struct UnionTypeExtension {
    position: Pos;
    name: []const u8;
    directives: []Directive;
    types: [][]const u8;
}

/// `extend enum Name @dirs { VALUES... }`
pub struct EnumTypeExtension {
    position: Pos;
    name: []const u8;
    directives: []Directive;
    values: []EnumValue;
}

/// `extend input Name @dirs { fields... }`
pub struct InputObjectTypeExtension {
    position: Pos;
    name: []const u8;
    directives: []Directive;
    fields: []InputValue;
}
