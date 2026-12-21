// Source: crates.io/graphql-introspection-query@0.3.0 (https://github.com/graphql-rust/graphql-client, MIT OR Apache-2.0) | Upstream LOC: 307 -> CP LOC: 291 (94.8%)
const std = @import("std");

pub enum DirectiveLocationKind {
    query,
    mutation,
    subscription,
    field,
    fragment_definition,
    fragment_spread,
    inline_fragment,
    schema,
    scalar,
    object,
    field_definition,
    argument_definition,
    interface_loc,
    union_loc,
    enum_loc,
    enum_value,
    input_object,
    input_field_definition,
    other,
}

pub struct DirectiveLocation {
    pub kind: DirectiveLocationKind,
    pub custom: []const u8 = "",

    pub fn asStr(): []const u8 {
        return switch (_.kind) {
            .query => "QUERY",
            .mutation => "MUTATION",
            .subscription => "SUBSCRIPTION",
            .field => "FIELD",
            .fragment_definition => "FRAGMENT_DEFINITION",
            .fragment_spread => "FRAGMENT_SPREAD",
            .inline_fragment => "INLINE_FRAGMENT",
            .schema => "SCHEMA",
            .scalar => "SCALAR",
            .object => "OBJECT",
            .field_definition => "FIELD_DEFINITION",
            .argument_definition => "ARGUMENT_DEFINITION",
            .interface_loc => "INTERFACE",
            .union_loc => "UNION",
            .enum_loc => "ENUM",
            .enum_value => "ENUM_VALUE",
            .input_object => "INPUT_OBJECT",
            .input_field_definition => "INPUT_FIELD_DEFINITION",
            .other => _.custom,
        };
    }

    pub static fn fromStr(s: []const u8): DirectiveLocation {
        if (std.mem.eql(u8, s, "QUERY")) return DirectiveLocation { kind: .query };
        if (std.mem.eql(u8, s, "MUTATION")) return DirectiveLocation { kind: .mutation };
        if (std.mem.eql(u8, s, "SUBSCRIPTION")) return DirectiveLocation { kind: .subscription };
        if (std.mem.eql(u8, s, "FIELD")) return DirectiveLocation { kind: .field };
        if (std.mem.eql(u8, s, "FRAGMENT_DEFINITION")) return DirectiveLocation { kind: .fragment_definition };
        if (std.mem.eql(u8, s, "FRAGMENT_SPREAD")) return DirectiveLocation { kind: .fragment_spread };
        if (std.mem.eql(u8, s, "INLINE_FRAGMENT")) return DirectiveLocation { kind: .inline_fragment };
        if (std.mem.eql(u8, s, "SCHEMA")) return DirectiveLocation { kind: .schema };
        if (std.mem.eql(u8, s, "SCALAR")) return DirectiveLocation { kind: .scalar };
        if (std.mem.eql(u8, s, "OBJECT")) return DirectiveLocation { kind: .object };
        if (std.mem.eql(u8, s, "FIELD_DEFINITION")) return DirectiveLocation { kind: .field_definition };
        if (std.mem.eql(u8, s, "ARGUMENT_DEFINITION")) return DirectiveLocation { kind: .argument_definition };
        if (std.mem.eql(u8, s, "INTERFACE")) return DirectiveLocation { kind: .interface_loc };
        if (std.mem.eql(u8, s, "UNION")) return DirectiveLocation { kind: .union_loc };
        if (std.mem.eql(u8, s, "ENUM")) return DirectiveLocation { kind: .enum_loc };
        if (std.mem.eql(u8, s, "ENUM_VALUE")) return DirectiveLocation { kind: .enum_value };
        if (std.mem.eql(u8, s, "INPUT_OBJECT")) return DirectiveLocation { kind: .input_object };
        if (std.mem.eql(u8, s, "INPUT_FIELD_DEFINITION")) return DirectiveLocation { kind: .input_field_definition };
        return DirectiveLocation { kind: .other, custom: s };
    }
}

pub enum TypeKindTag {
    scalar,
    object,
    interface_loc,
    union_kind,
    enum_kind,
    input_object,
    list,
    non_null,
    other,
}

pub struct TypeKind {
    pub tag: TypeKindTag,
    pub custom: []const u8 = "",

    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            .scalar => "SCALAR",
            .object => "OBJECT",
            .interface_loc => "INTERFACE",
            .union_kind => "UNION",
            .enum_kind => "ENUM",
            .input_object => "INPUT_OBJECT",
            .list => "LIST",
            .non_null => "NON_NULL",
            .other => _.custom,
        };
    }

    pub static fn fromStr(s: []const u8): TypeKind {
        if (std.mem.eql(u8, s, "SCALAR")) return TypeKind { tag: .scalar };
        if (std.mem.eql(u8, s, "OBJECT")) return TypeKind { tag: .object };
        if (std.mem.eql(u8, s, "INTERFACE")) return TypeKind { tag: .interface_loc };
        if (std.mem.eql(u8, s, "UNION")) return TypeKind { tag: .union_kind };
        if (std.mem.eql(u8, s, "ENUM")) return TypeKind { tag: .enum_kind };
        if (std.mem.eql(u8, s, "INPUT_OBJECT")) return TypeKind { tag: .input_object };
        if (std.mem.eql(u8, s, "LIST")) return TypeKind { tag: .list };
        if (std.mem.eql(u8, s, "NON_NULL")) return TypeKind { tag: .non_null };
        return TypeKind { tag: .other, custom: s };
    }
}

pub struct TypeRef {
    pub kind: TypeKind? = null,
    pub name: ([]const u8)? = null,
    pub ofType: (*TypeRef)? = null,
}

pub struct InputValue {
    pub name: []const u8,
    pub description: ([]const u8)? = null,
    pub typeRef: TypeRef = TypeRef {},
    pub defaultValue: ([]const u8)? = null,
    pub isDeprecated: bool? = null,
    pub deprecationReason: ([]const u8)? = null,
}

pub struct FullTypeField {
    pub name: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub args: []const InputValue = &.{},
    pub typeRef: TypeRef? = null,
    pub isDeprecated: bool? = null,
    pub deprecationReason: ([]const u8)? = null,
}

pub struct FullTypeEnumValue {
    pub name: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub isDeprecated: bool? = null,
    pub deprecationReason: ([]const u8)? = null,
}

pub struct FullType {
    pub kind: TypeKind? = null,
    pub name: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub fields: []const FullTypeField = &.{},
    pub inputFields: []const InputValue = &.{},
    pub interfaces: []const TypeRef = &.{},
    pub enumValues: []const FullTypeEnumValue = &.{},
    pub possibleTypes: []const TypeRef = &.{},
}

pub struct SchemaDirective {
    pub name: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub locations: []const DirectiveLocation = &.{},
    pub args: []const InputValue = &.{},
}

pub struct SchemaTypeName {
    pub name: ([]const u8)? = null,
}

pub struct Schema {
    pub queryType: SchemaTypeName? = null,
    pub mutationType: SchemaTypeName? = null,
    pub subscriptionType: SchemaTypeName? = null,
    pub types: []const FullType = &.{},
    pub directives: []const SchemaDirective = &.{},
}

pub struct SchemaContainer {
    pub schema: Schema? = null,
}

pub struct IntrospectionResponse {
    pub isFullResponse: bool,
    pub container: SchemaContainer,

    pub fn asSchema(*_): *const SchemaContainer {
        return &_.container;
    }

    pub fn intoSchema(): SchemaContainer {
        return _.container;
    }
}

fn getOptStr(obj: std.json.ObjectMap, key: []const u8): ([]const u8)? {
    const v = obj.get(key) orelse return null;
    if (v == .string) return v.string;
    return null;
}

fn getOptBool(obj: std.json.ObjectMap, key: []const u8): bool? {
    const v = obj.get(key) orelse return null;
    if (v == .bool) return v.bool;
    return null;
}

fn parseTypeRef(allocator: std.mem.Allocator, val: std.json.Value): !TypeRef {
    if (val != .object) return TypeRef {};
    const obj = val.object;
    let tr = TypeRef {};
    if (k := getOptStr(obj, "kind")) tr.kind = TypeKind.fromStr(k);
    tr.name = getOptStr(obj, "name");
    if (inner := obj.get("ofType")) {
        if (inner == .object) {
            let child = try unsafe { allocator.create(TypeRef) };
            child.* = try parseTypeRef(allocator, inner);
            tr.ofType = child;
        }
    }
    return tr;
}

fn parseFullType(allocator: std.mem.Allocator, val: std.json.Value): !FullType {
    if (val != .object) return FullType {};
    const obj = val.object;
    let ft = FullType {
        name: getOptStr(obj, "name"),
        description: getOptStr(obj, "description"),
    };
    if (k := getOptStr(obj, "kind")) ft.kind = TypeKind.fromStr(k);
    if (fArr := obj.get("fields")) {
        if (fArr == .array) {
            let flist = std.ArrayList(FullTypeField).empty;
            for (item of fArr.array.items) {
                if (item != .object) continue;
                const fo = item.object;
                let f = FullTypeField {
                    name: getOptStr(fo, "name"),
                    description: getOptStr(fo, "description"),
                    isDeprecated: getOptBool(fo, "isDeprecated"),
                    deprecationReason: getOptStr(fo, "deprecationReason"),
                };
                if (tv := fo.get("type")) f.typeRef = try parseTypeRef(allocator, tv);
                try flist.append(allocator, f);
            }
            ft.fields = try flist.toOwnedSlice(allocator);
        }
    }
    return ft;
}

fn parseSchemaContainer(allocator: std.mem.Allocator, obj: std.json.ObjectMap): !SchemaContainer {
    const scVal = obj.get("__schema") orelse return SchemaContainer { schema: null };
    if (scVal != .object) return SchemaContainer { schema: null };
    const so = scVal.object;
    let sc = Schema {};
    if (qt := so.get("queryType")) {
        if (qt == .object) sc.queryType = SchemaTypeName { name: getOptStr(qt.object, "name") };
    }
    if (mt := so.get("mutationType")) {
        if (mt == .object) sc.mutationType = SchemaTypeName { name: getOptStr(mt.object, "name") };
    }
    if (st := so.get("subscriptionType")) {
        if (st == .object) sc.subscriptionType = SchemaTypeName { name: getOptStr(st.object, "name") };
    }
    if (tArr := so.get("types")) {
        if (tArr == .array) {
            let tlist = std.ArrayList(FullType).empty;
            for (item of tArr.array.items) {
                if (item == .object) try tlist.append(allocator, try parseFullType(allocator, item));
            }
            sc.types = try tlist.toOwnedSlice(allocator);
        }
    }
    return SchemaContainer { schema: sc };
}

pub fn parseIntrospectionJson(allocator: std.mem.Allocator, rawJson: []const u8): !IntrospectionResponse {
    const parsed = try std.json.parseFromSlice(std.json.Value, allocator, rawJson, .{});
    if (parsed.value != .object) return error.InvalidIntrospectionJson;
    const root = parsed.value.object;
    if (dataVal := root.get("data")) {
        if (dataVal == .object) {
            return IntrospectionResponse { isFullResponse: true, container: try parseSchemaContainer(allocator, dataVal.object) };
        }
    }
    return IntrospectionResponse { isFullResponse: false, container: try parseSchemaContainer(allocator, root) };
}
