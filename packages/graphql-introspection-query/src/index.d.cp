// Type definitions for CP

export enum DirectiveLocationKind {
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
    other
}

export class DirectiveLocation {
    kind: DirectiveLocationKind,
    custom: &[]u8,
    fn asStr(): &[]u8;
    fn fromStr(s: &[]u8): DirectiveLocation;
}

export enum TypeKindTag {
    scalar,
    object,
    interface_loc,
    union_kind,
    enum_kind,
    input_object,
    list,
    non_null,
    other
}

export class TypeKind {
    tag: TypeKindTag,
    custom: &[]u8,
    fn asStr(): &[]u8;
    fn fromStr(s: &[]u8): TypeKind;
}

export class TypeRef {
    kind: TypeKind?,
    name: (&[]u8)?,
    ofType: (&mut TypeRef)?,
}

export class InputValue {
    name: &[]u8,
    description: (&[]u8)?,
    typeRef: TypeRef,
    defaultValue: (&[]u8)?,
    isDeprecated: bool?,
    deprecationReason: (&[]u8)?,
}

export class FullTypeField {
    name: (&[]u8)?,
    description: (&[]u8)?,
    args: &[]InputValue,
    typeRef: TypeRef?,
    isDeprecated: bool?,
    deprecationReason: (&[]u8)?,
}

export class FullTypeEnumValue {
    name: (&[]u8)?,
    description: (&[]u8)?,
    isDeprecated: bool?,
    deprecationReason: (&[]u8)?,
}

export class FullType {
    kind: TypeKind?,
    name: (&[]u8)?,
    description: (&[]u8)?,
    fields: &[]FullTypeField,
    inputFields: &[]InputValue,
    interfaces: &[]TypeRef,
    enumValues: &[]FullTypeEnumValue,
    possibleTypes: &[]TypeRef,
}

export class SchemaDirective {
    name: (&[]u8)?,
    description: (&[]u8)?,
    locations: &[]DirectiveLocation,
    args: &[]InputValue,
}

export class SchemaTypeName {
    name: (&[]u8)?,
}

export class Schema {
    queryType: SchemaTypeName?,
    mutationType: SchemaTypeName?,
    subscriptionType: SchemaTypeName?,
    types: &[]FullType,
    directives: &[]SchemaDirective,
}

export class SchemaContainer {
    schema: Schema?,
}

export class IntrospectionResponse {
    isFullResponse: bool,
    container: SchemaContainer,
    fn asSchema(_: auto): &SchemaContainer;
    fn intoSchema(): SchemaContainer;
}

export fn getOptStr(obj: std.json.ObjectMap, key: &[]u8): (&[]u8)?;
export fn getOptBool(obj: std.json.ObjectMap, key: &[]u8): bool?;
export fn parseTypeRef(allocator: std.mem.Allocator, val: std.json.Value): !TypeRef;
export fn parseFullType(allocator: std.mem.Allocator, val: std.json.Value): !FullType;
export fn parseSchemaContainer(allocator: std.mem.Allocator, obj: std.json.ObjectMap): !SchemaContainer;
export fn parseIntrospectionJson(allocator: std.mem.Allocator, rawJson: &[]u8): !IntrospectionResponse;
