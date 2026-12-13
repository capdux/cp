// Type definitions for CP

export error TransformError { InvalidJson, CircularReference, TypeMismatch, MissingClass, OutOfMemory }

export enum TransformationType {
    PLAIN_TO_CLASS,
    CLASS_TO_PLAIN,
    CLASS_TO_CLASS
}

export enum ExclusionStrategy {
    exposeAll,
    excludeAll
}

export class ClassTransformOptions {
    strategy: ExclusionStrategy?,
    exclude_prefixes: &[]&[]u8,
    ignore_decorators: bool,
    groups: &[]&[]u8,
    version: f64?,
    exclude_extraneous_values: bool,
    enable_implicit_conversion: bool,
    expose_default_values: bool,
    expose_unset_fields: bool,
    enable_circular_check: bool,
    fn defaults(): ClassTransformOptions;
}

export class ExposeOptions {
    name: (&[]u8)?,
    since: f64?,
    until: f64?,
    groups: &[]&[]u8,
    to_class_only: bool,
    to_plain_only: bool,
}

export class ExcludeOptions {
    to_class_only: bool,
    to_plain_only: bool,
}

export class TransformOptions {
    since: f64?,
    until: f64?,
    groups: &[]&[]u8,
    to_class_only: bool,
    to_plain_only: bool,
}

export class DiscriminatorSubType {
    value: &[]u8,
    name: &[]u8,
}

export class TypeDiscriminator {
    property: &[]u8,
    sub_types: &[]DiscriminatorSubType,
    keep_discriminator_property: bool,
}

export class TypeOptions {
    target_type: &[]u8,
    discriminator: TypeDiscriminator?,
}

export enum ValueKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object
}

export class PropEntry {
    key: []u8,
    value: Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: []u8,
    array_items: std.ArrayList(Value),
    object_props: std.ArrayList(PropEntry),
    class_name: ([]u8)?,
    fn nullVal(): Value;
    fn boolVal(b: bool): Value;
    fn intVal(n: i64): Value;
    fn floatVal(f: f64): Value;
    fn stringVal(allocator: std.mem.Allocator, s: &[]u8): !Value;
    fn arrayVal(): Value;
    fn objectVal(allocator: std.mem.Allocator, cls: (&[]u8)?): !Value;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setProp(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: Value): !void;
    fn getProp(_: auto, key: &[]u8): (&Value)?;
    fn hasProp(key: &[]u8): bool;
    fn clone(allocator: std.mem.Allocator): !Value;
    fn fromStdJson(allocator: std.mem.Allocator, jv: std.json.Value): !Value;
    fn parseJson(allocator: std.mem.Allocator, json_text: &[]u8): !Value;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class ExposeMetadata {
    target: &[]u8,
    property_name: (&[]u8)?,
    options: ExposeOptions,
}

export class ExcludeMetadata {
    target: &[]u8,
    property_name: (&[]u8)?,
    options: ExcludeOptions,
}

export class TypeMetadata {
    target: &[]u8,
    property_name: &[]u8,
    options: TypeOptions,
}

export class TransformMetadata {
    target: &[]u8,
    property_name: &[]u8,
    transform_fn: TransformFn,
    options: TransformOptions,
}

export class AncestorLink {
    child: &[]u8,
    parent: &[]u8,
}

export class MetadataStorage {
    exposes: std.ArrayList(ExposeMetadata),
    excludes: std.ArrayList(ExcludeMetadata),
    types: std.ArrayList(TypeMetadata),
    transforms: std.ArrayList(TransformMetadata),
    ancestors: std.ArrayList(AncestorLink),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn registerInheritance(_: auto, allocator: std.mem.Allocator, child: &[]u8, parent: &[]u8): !void;
    fn addExposeMetadata(_: auto, allocator: std.mem.Allocator, m: ExposeMetadata): !void;
    fn addExcludeMetadata(_: auto, allocator: std.mem.Allocator, m: ExcludeMetadata): !void;
    fn addTypeMetadata(_: auto, allocator: std.mem.Allocator, m: TypeMetadata): !void;
    fn addTransformMetadata(_: auto, allocator: std.mem.Allocator, m: TransformMetadata): !void;
    fn getAncestors(allocator: std.mem.Allocator, target: &[]u8): !std.ArrayList([]const u8);
    fn getStrategy(target: &[]u8): ExclusionStrategy?;
    fn findExposeMetadata(target: &[]u8, prop_name: &[]u8): ExposeMetadata?;
    fn findExposeMetadataByCustomName(target: &[]u8, custom_name: &[]u8): ExposeMetadata?;
    fn findExcludeMetadata(target: &[]u8, prop_name: &[]u8): ExcludeMetadata?;
    fn findTypeMetadata(target: &[]u8, prop_name: &[]u8): TypeMetadata?;
    fn findTransformMetadatas(allocator: std.mem.Allocator, target: &[]u8, prop_name: &[]u8, transformation_type: TransformationType): !std.ArrayList(TransformMetadata);
    fn isPropertyKnown(target: &[]u8, prop_name: &[]u8): bool;
}

export fn matchesDirection(to_class_only: bool, to_plain_only: bool, transformation_type: TransformationType): bool;
export fn Expose(storage: &mut MetadataStorage, allocator: std.mem.Allocator, target: &[]u8, prop_name: (&[]u8)?, options: ExposeOptions): !void;
export fn Exclude(storage: &mut MetadataStorage, allocator: std.mem.Allocator, target: &[]u8, prop_name: (&[]u8)?, options: ExcludeOptions): !void;
export fn Type(storage: &mut MetadataStorage, allocator: std.mem.Allocator, target: &[]u8, prop_name: &[]u8, options: TypeOptions): !void;
export fn Transform(storage: &mut MetadataStorage, allocator: std.mem.Allocator, target: &[]u8, prop_name: &[]u8, transform_fn: TransformFn, options: TransformOptions): !void;
export fn checkVersion(since: f64?, until: f64?, version: f64?): bool;
export fn checkGroups(meta_groups: &[]&[]u8, option_groups: &[]&[]u8): bool;
export fn hasExcludedPrefix(key: &[]u8, prefixes: &[]&[]u8): bool;
export class TransformOperationExecutor {
    transformation_type: TransformationType,
    options: ClassTransformOptions,
    storage: &MetadataStorage,
    fn init(transformation_type: TransformationType, options: ClassTransformOptions, storage: &MetadataStorage): TransformOperationExecutor;
    fn transform(allocator: std.mem.Allocator, source: (&Value)?, value: &Value, target_class: (&[]u8)?, level: usize): !Value;
}

export class ClassTransformer {
    storage: &MetadataStorage,
    fn init(storage: &MetadataStorage): ClassTransformer;
    fn instanceToPlain(allocator: std.mem.Allocator, object: &Value, options: ClassTransformOptions): !Value;
    fn classToPlain(allocator: std.mem.Allocator, object: &Value, options: ClassTransformOptions): !Value;
    fn classToPlainFromExist(allocator: std.mem.Allocator, object: &Value, plain_object: &Value, options: ClassTransformOptions): !Value;
    fn plainToInstance(allocator: std.mem.Allocator, cls_name: &[]u8, plain: &Value, options: ClassTransformOptions): !Value;
    fn plainToClass(allocator: std.mem.Allocator, cls_name: &[]u8, plain: &Value, options: ClassTransformOptions): !Value;
    fn plainToClassFromExist(allocator: std.mem.Allocator, cls_object: &Value, plain: &Value, options: ClassTransformOptions): !Value;
    fn instanceToInstance(allocator: std.mem.Allocator, object: &Value, options: ClassTransformOptions): !Value;
    fn classToClassFromExist(allocator: std.mem.Allocator, object: &Value, from_object: &Value, options: ClassTransformOptions): !Value;
    fn serialize(allocator: std.mem.Allocator, object: &Value, options: ClassTransformOptions): ![]u8;
    fn deserialize(allocator: std.mem.Allocator, cls_name: &[]u8, json_text: &[]u8, options: ClassTransformOptions): !Value;
    fn deserializeArray(allocator: std.mem.Allocator, cls_name: &[]u8, json_text: &[]u8, options: ClassTransformOptions): !Value;
}

export fn instanceToPlain(allocator: std.mem.Allocator, storage: &MetadataStorage, object: &Value, options: ClassTransformOptions): !Value;
export fn classToPlain(allocator: std.mem.Allocator, storage: &MetadataStorage, object: &Value, options: ClassTransformOptions): !Value;
export fn plainToInstance(allocator: std.mem.Allocator, storage: &MetadataStorage, cls_name: &[]u8, plain: &Value, options: ClassTransformOptions): !Value;
export fn plainToClass(allocator: std.mem.Allocator, storage: &MetadataStorage, cls_name: &[]u8, plain: &Value, options: ClassTransformOptions): !Value;
export fn instanceToInstance(allocator: std.mem.Allocator, storage: &MetadataStorage, object: &Value, options: ClassTransformOptions): !Value;
export fn serialize(allocator: std.mem.Allocator, storage: &MetadataStorage, object: &Value, options: ClassTransformOptions): ![]u8;
export fn deserialize(allocator: std.mem.Allocator, storage: &MetadataStorage, cls_name: &[]u8, json_text: &[]u8, options: ClassTransformOptions): !Value;
export fn deserializeArray(allocator: std.mem.Allocator, storage: &MetadataStorage, cls_name: &[]u8, json_text: &[]u8, options: ClassTransformOptions): !Value;
