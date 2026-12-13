// Protobuf message definitions for `google.protobuf`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/google.protobuf.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

/// The protocol compiler can output a FileDescriptorSet containing the .proto
/// files it parses.
pub struct PbWellKnownFileDescriptorSet {
    pub file: []const []const u8;

    pub static fn default(): PbWellKnownFileDescriptorSet {
        return PbWellKnownFileDescriptorSet{
            .file = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FileDescriptorSet";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes a complete .proto file.
pub struct PbWellKnownFileDescriptorProto {
    /// file name, relative to root of source tree
    pub name: ([]const u8)?;
    /// e.g. "foo", "foo.bar", etc.
    pub package_: ([]const u8)?;
    /// Names of files imported by this file.
    pub dependency: []const []const u8;
    /// Indexes of the public imported files in the dependency list above.
    pub public_dependency: []const []const u8;
    /// Indexes of the weak imported files in the dependency list.
    /// For Google-internal migration only. Do not use.
    pub weak_dependency: []const []const u8;
    /// Names of files imported by this file purely for the purpose of providing
    /// option extensions. These are excluded from the dependency list above.
    pub option_dependency: []const []const u8;
    /// All top-level definitions in this file.
    pub message_type: []const []const u8;
    pub enum_type: []const []const u8;
    pub service: []const []const u8;
    pub extension: []const []const u8;
    pub options: ([]const u8)?;
    /// This field contains optional information about the original source code.
    /// You may safely remove this entire field without harming runtime
    /// functionality of the descriptors -- the information is needed only by
    /// development tools.
    pub source_code_info: ([]const u8)?;
    /// The syntax of the proto file.
    /// The supported values are "proto2", "proto3", and "editions".
    /// 
    /// If `edition` is present, this value must be "editions".
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub syntax: ([]const u8)?;
    /// The edition of the proto file.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub edition: i32?;

    pub static fn default(): PbWellKnownFileDescriptorProto {
        return PbWellKnownFileDescriptorProto{
            .name = null,
            .package_ = null,
            .dependency = &.{},
            .public_dependency = &.{},
            .weak_dependency = &.{},
            .option_dependency = &.{},
            .message_type = &.{},
            .enum_type = &.{},
            .service = &.{},
            .extension = &.{},
            .options = null,
            .source_code_info = null,
            .syntax = null,
            .edition = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FileDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 14;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes a message type.
pub struct PbWellKnownDescriptorProto {
    pub name: ([]const u8)?;
    pub field: []const []const u8;
    pub extension: []const []const u8;
    pub nested_type: []const []const u8;
    pub enum_type: []const []const u8;
    pub extension_range: []const []const u8;
    pub oneof_decl: []const []const u8;
    pub options: ([]const u8)?;
    pub reserved_range: []const []const u8;
    /// Reserved field names, which may not be used by fields in the same message.
    /// A given name may only be reserved once.
    pub reserved_name: []const []const u8;
    /// Support for `export` and `local` keywords on enums.
    pub visibility: i32?;

    pub static fn default(): PbWellKnownDescriptorProto {
        return PbWellKnownDescriptorProto{
            .name = null,
            .field = &.{},
            .extension = &.{},
            .nested_type = &.{},
            .enum_type = &.{},
            .extension_range = &.{},
            .oneof_decl = &.{},
            .options = null,
            .reserved_range = &.{},
            .reserved_name = &.{},
            .visibility = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.DescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 11;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownDescriptorProtoExtensionRange {
    /// Inclusive.
    pub start: i32?;
    /// Exclusive.
    pub end: i32?;
    pub options: ([]const u8)?;

    pub static fn default(): PbWellKnownDescriptorProtoExtensionRange {
        return PbWellKnownDescriptorProtoExtensionRange{
            .start = null,
            .end = null,
            .options = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.ExtensionRange";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Range of reserved tag numbers. Reserved tag numbers may not be used by
/// fields or extension ranges in the same message. Reserved ranges may
/// not overlap.
pub struct PbWellKnownDescriptorProtoReservedRange {
    /// Inclusive.
    pub start: i32?;
    /// Exclusive.
    pub end: i32?;

    pub static fn default(): PbWellKnownDescriptorProtoReservedRange {
        return PbWellKnownDescriptorProtoReservedRange{
            .start = null,
            .end = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.ReservedRange";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownExtensionRangeOptions {
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;
    /// For external users: DO NOT USE. We are in the process of open sourcing
    /// extension declaration and executing internal cleanups before it can be
    /// used externally.
    pub declaration: []const []const u8;
    /// Any features defined in the specific edition.
    pub features: ([]const u8)?;
    /// The verification state of the range.
    /// TODO: flip the default to DECLARATION once all empty ranges
    /// are marked as UNVERIFIED.
    pub verification: i32?;

    pub static fn default(): PbWellKnownExtensionRangeOptions {
        return PbWellKnownExtensionRangeOptions{
            .uninterpreted_option = &.{},
            .declaration = &.{},
            .features = null,
            .verification = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.ExtensionRangeOptions";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownExtensionRangeOptionsDeclaration {
    /// The extension number declared within the extension range.
    pub number: i32?;
    /// The fully-qualified name of the extension field. There must be a leading
    /// dot in front of the full name.
    pub full_name: ([]const u8)?;
    /// The fully-qualified type name of the extension field. Unlike
    /// Metadata.type, Declaration.type must have a leading dot for messages
    /// and enums.
    pub type_: ([]const u8)?;
    /// If true, indicates that the number is reserved in the extension range,
    /// and any extension field with the number will fail to compile. Set this
    /// when a declared extension field is deleted.
    pub reserved: bool?;
    /// If true, indicates that the extension must be defined as repeated.
    /// Otherwise the extension must be defined as optional.
    pub repeated: bool?;

    pub static fn default(): PbWellKnownExtensionRangeOptionsDeclaration {
        return PbWellKnownExtensionRangeOptionsDeclaration{
            .number = null,
            .full_name = null,
            .type_ = null,
            .reserved = null,
            .repeated = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.Declaration";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// Describes a field within a message.
pub struct PbWellKnownFieldDescriptorProto {
    pub name: ([]const u8)?;
    pub number: i32?;
    pub label: i32?;
    /// If type_name is set, this need not be set.  If both this and type_name
    /// are set, this must be one of TYPE_ENUM, TYPE_MESSAGE or TYPE_GROUP.
    pub type_: i32?;
    /// For message and enum types, this is the name of the type.  If the name
    /// starts with a '.', it is fully-qualified.  Otherwise, C++-like scoping
    /// rules are used to find the type (i.e. first the nested types within this
    /// message are searched, then within the parent, on up to the root
    /// namespace).
    pub type_name: ([]const u8)?;
    /// For extensions, this is the name of the type being extended.  It is
    /// resolved in the same manner as type_name.
    pub extendee: ([]const u8)?;
    /// For numeric types, contains the original text representation of the value.
    /// For booleans, "true" or "false".
    /// For strings, contains the default text contents (not escaped in any way).
    /// For bytes, contains the C escaped value.  All bytes >= 128 are escaped.
    pub default_value: ([]const u8)?;
    /// If set, gives the index of a oneof in the containing type's oneof_decl
    /// list.  This field is a member of that oneof.
    pub oneof_index: i32?;
    /// JSON name of this field. The value is set by protocol compiler. If the
    /// user has set a "json_name" option on this field, that option's value
    /// will be used. Otherwise, it's deduced from the field's name by converting
    /// it to camelCase.
    pub json_name: ([]const u8)?;
    pub options: ([]const u8)?;
    /// If true, this is a proto3 "optional". When a proto3 field is optional, it
    /// tracks presence regardless of field type.
    /// 
    /// When proto3_optional is true, this field must belong to a oneof to signal
    /// to old proto3 clients that presence is tracked for this field. This oneof
    /// is known as a "synthetic" oneof, and this field must be its sole member
    /// (each proto3 optional field gets its own synthetic oneof). Synthetic oneofs
    /// exist in the descriptor only, and do not generate any API. Synthetic oneofs
    /// must be ordered after all "real" oneofs.
    /// 
    /// For message fields, proto3_optional doesn't create any semantic change,
    /// since non-repeated message fields always track presence. However it still
    /// indicates the semantic detail of whether the user wrote "optional" or not.
    /// This can be useful for round-tripping the .proto file. For consistency we
    /// give message fields a synthetic oneof also, even though it is not required
    /// to track presence. This is especially important because the parser can't
    /// tell if a field is a message or an enum, so it must always create a
    /// synthetic oneof.
    /// 
    /// Proto2 optional fields do not set this flag, because they already indicate
    /// optional with `LABEL_OPTIONAL`.
    pub proto3_optional: bool?;

    pub static fn default(): PbWellKnownFieldDescriptorProto {
        return PbWellKnownFieldDescriptorProto{
            .name = null,
            .number = null,
            .label = null,
            .type_ = null,
            .type_name = null,
            .extendee = null,
            .default_value = null,
            .oneof_index = null,
            .json_name = null,
            .options = null,
            .proto3_optional = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FieldDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 11;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// Describes a oneof.
pub struct PbWellKnownOneofDescriptorProto {
    pub name: ([]const u8)?;
    pub options: ([]const u8)?;

    pub static fn default(): PbWellKnownOneofDescriptorProto {
        return PbWellKnownOneofDescriptorProto{
            .name = null,
            .options = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.OneofDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes an enum type.
pub struct PbWellKnownEnumDescriptorProto {
    pub name: ([]const u8)?;
    pub value: []const []const u8;
    pub options: ([]const u8)?;
    /// Range of reserved numeric values. Reserved numeric values may not be used
    /// by enum values in the same enum declaration. Reserved ranges may not
    /// overlap.
    pub reserved_range: []const []const u8;
    /// Reserved enum value names, which may not be reused. A given name may only
    /// be reserved once.
    pub reserved_name: []const []const u8;
    /// Support for `export` and `local` keywords on enums.
    pub visibility: i32?;

    pub static fn default(): PbWellKnownEnumDescriptorProto {
        return PbWellKnownEnumDescriptorProto{
            .name = null,
            .value = &.{},
            .options = null,
            .reserved_range = &.{},
            .reserved_name = &.{},
            .visibility = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EnumDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Range of reserved numeric values. Reserved values may not be used by
/// entries in the same enum. Reserved ranges may not overlap.
/// 
/// Note that this is distinct from DescriptorProto.ReservedRange in that it
/// is inclusive such that it can appropriately represent the entire int32
/// domain.
pub struct PbWellKnownEnumDescriptorProtoEnumReservedRange {
    /// Inclusive.
    pub start: i32?;
    /// Inclusive.
    pub end: i32?;

    pub static fn default(): PbWellKnownEnumDescriptorProtoEnumReservedRange {
        return PbWellKnownEnumDescriptorProtoEnumReservedRange{
            .start = null,
            .end = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EnumReservedRange";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes a value within an enum.
pub struct PbWellKnownEnumValueDescriptorProto {
    pub name: ([]const u8)?;
    pub number: i32?;
    pub options: ([]const u8)?;

    pub static fn default(): PbWellKnownEnumValueDescriptorProto {
        return PbWellKnownEnumValueDescriptorProto{
            .name = null,
            .number = null,
            .options = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EnumValueDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes a service.
pub struct PbWellKnownServiceDescriptorProto {
    pub name: ([]const u8)?;
    pub method: []const []const u8;
    pub options: ([]const u8)?;

    pub static fn default(): PbWellKnownServiceDescriptorProto {
        return PbWellKnownServiceDescriptorProto{
            .name = null,
            .method = &.{},
            .options = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.ServiceDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes a method of a service.
pub struct PbWellKnownMethodDescriptorProto {
    pub name: ([]const u8)?;
    /// Input and output type names.  These are resolved in the same way as
    /// FieldDescriptorProto.type_name, but must refer to a message type.
    pub input_type: ([]const u8)?;
    pub output_type: ([]const u8)?;
    pub options: ([]const u8)?;
    /// Identifies if client streams multiple client messages
    pub client_streaming: bool?;
    /// Identifies if server streams multiple server messages
    pub server_streaming: bool?;

    pub static fn default(): PbWellKnownMethodDescriptorProto {
        return PbWellKnownMethodDescriptorProto{
            .name = null,
            .input_type = null,
            .output_type = null,
            .options = null,
            .client_streaming = null,
            .server_streaming = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.MethodDescriptorProto";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownFileOptions {
    /// Sets the Java package where classes generated from this .proto will be
    /// placed.  By default, the proto package is used, but this is often
    /// inappropriate because proto packages do not normally start with backwards
    /// domain names.
    pub java_package: ([]const u8)?;
    /// Controls the name of the wrapper Java class generated for the .proto file.
    /// That class will always contain the .proto file's getDescriptor() method as
    /// well as any top-level extensions defined in the .proto file.
    /// If java_multiple_files is disabled, then all the other classes from the
    /// .proto file will be nested inside the single wrapper outer class.
    pub java_outer_classname: ([]const u8)?;
    /// If enabled, then the Java code generator will generate a separate .java
    /// file for each top-level message, enum, and service defined in the .proto
    /// file.  Thus, these types will *not* be nested inside the wrapper class
    /// named by java_outer_classname.  However, the wrapper class will still be
    /// generated to contain the file's getDescriptor() method as well as any
    /// top-level extensions defined in the file.
    pub java_multiple_files: bool?;
    /// This option does nothing.
    pub java_generate_equals_and_hash: bool?;
    /// A proto2 file can set this to true to opt in to UTF-8 checking for Java,
    /// which will throw an exception if invalid UTF-8 is parsed from the wire or
    /// assigned to a string field.
    /// 
    /// TODO: clarify exactly what kinds of field types this option
    /// applies to, and update these docs accordingly.
    /// 
    /// Proto3 files already perform these checks. Setting the option explicitly to
    /// false has no effect: it cannot be used to opt proto3 files out of UTF-8
    /// checks.
    pub java_string_check_utf8: bool?;
    pub optimize_for: i32?;
    /// Sets the Go package where structs generated from this .proto will be
    /// placed. If omitted, the Go package will be derived from the following:
    /// 
    /// * The basename of the package import path, if provided.
    /// * Otherwise, the package statement in the .proto file, if present.
    /// * Otherwise, the basename of the .proto file, without extension.
    pub go_package: ([]const u8)?;
    /// Should generic services be generated in each language?  "Generic" services
    /// are not specific to any particular RPC system.  They are generated by the
    /// main code generators in each language (without additional plugins).
    /// Generic services were the only kind of service generation supported by
    /// early versions of google.protobuf.
    /// 
    /// Generic services are now considered deprecated in favor of using plugins
    /// that generate code specific to your particular RPC system.  Therefore,
    /// these default to false.  Old code which depends on generic services should
    /// explicitly set them to true.
    pub cc_generic_services: bool?;
    pub java_generic_services: bool?;
    pub py_generic_services: bool?;
    /// Is this file deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for everything in the file, or it will be completely ignored; in the very
    /// least, this is a formalization for deprecating files.
    pub deprecated: bool?;
    /// Enables the use of arenas for the proto messages in this file. This applies
    /// only to generated classes for C++.
    pub cc_enable_arenas: bool?;
    /// Sets the objective c class prefix which is prepended to all objective c
    /// generated classes from this .proto. There is no default.
    pub objc_class_prefix: ([]const u8)?;
    /// Namespace for generated classes; defaults to the package.
    pub csharp_namespace: ([]const u8)?;
    /// By default Swift generators will take the proto package and CamelCase it
    /// replacing '.' with underscore and use that to prefix the types/symbols
    /// defined. When this options is provided, they will use this value instead
    /// to prefix the types/symbols defined.
    pub swift_prefix: ([]const u8)?;
    /// Sets the php class prefix which is prepended to all php generated classes
    /// from this .proto. Default is empty.
    pub php_class_prefix: ([]const u8)?;
    /// Use this option to change the namespace of php generated classes. Default
    /// is empty. When this option is empty, the package name will be used for
    /// determining the namespace.
    pub php_namespace: ([]const u8)?;
    /// Use this option to change the namespace of php generated metadata classes.
    /// Default is empty. When this option is empty, the proto file name will be
    /// used for determining the namespace.
    pub php_metadata_namespace: ([]const u8)?;
    /// Use this option to change the package of ruby generated classes. Default
    /// is empty. When this option is not set, the package name will be used for
    /// determining the ruby package.
    pub ruby_package: ([]const u8)?;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// The parser stores options it doesn't recognize here.
    /// See the documentation for the "Options" section above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownFileOptions {
        return PbWellKnownFileOptions{
            .java_package = null,
            .java_outer_classname = null,
            .java_multiple_files = null,
            .java_generate_equals_and_hash = null,
            .java_string_check_utf8 = null,
            .optimize_for = null,
            .go_package = null,
            .cc_generic_services = null,
            .java_generic_services = null,
            .py_generic_services = null,
            .deprecated = null,
            .cc_enable_arenas = null,
            .objc_class_prefix = null,
            .csharp_namespace = null,
            .swift_prefix = null,
            .php_class_prefix = null,
            .php_namespace = null,
            .php_metadata_namespace = null,
            .ruby_package = null,
            .features = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FileOptions";
    }

    pub static fn fieldCount(): usize {
        return 21;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub struct PbWellKnownMessageOptions {
    /// Set true to use the old proto1 MessageSet wire format for extensions.
    /// This is provided for backwards-compatibility with the MessageSet wire
    /// format.  You should not use this for any other reason:  It's less
    /// efficient, has fewer features, and is more complicated.
    /// 
    /// The message must be defined exactly as follows:
    /// message Foo {
    /// option message_set_wire_format = true;
    /// extensions 4 to max;
    /// }
    /// Note that the message cannot have any defined fields; MessageSets only
    /// have extensions.
    /// 
    /// All extensions of your type must be singular messages; e.g. they cannot
    /// be int32s, enums, or repeated messages.
    /// 
    /// Because this is an option, the above two restrictions are not enforced by
    /// the protocol compiler.
    pub message_set_wire_format: bool?;
    /// Disables the generation of the standard "descriptor()" accessor, which can
    /// conflict with a field of the same name.  This is meant to make migration
    /// from proto1 easier; new code should avoid fields named "descriptor".
    pub no_standard_descriptor_accessor: bool?;
    /// Is this message deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for the message, or it will be completely ignored; in the very least,
    /// this is a formalization for deprecating messages.
    pub deprecated: bool?;
    /// Whether the message is an automatically generated map entry type for the
    /// maps field.
    /// 
    /// For maps fields:
    /// map\<KeyType, ValueType> map_field = 1;
    /// The parsed descriptor looks like:
    /// message MapFieldEntry {
    /// option map_entry = true;
    /// optional KeyType key = 1;
    /// optional ValueType value = 2;
    /// }
    /// repeated MapFieldEntry map_field = 1;
    /// 
    /// Implementations may choose not to generate the map_entry=true message, but
    /// use a native map in the target language to hold the keys and values.
    /// The reflection APIs in such implementations still need to work as
    /// if the field is a repeated message field.
    /// 
    /// NOTE: Do not set the option in .proto files. Always use the maps syntax
    /// instead. The option should only be implicitly set by the proto compiler
    /// parser.
    pub map_entry: bool?;
    /// Enable the legacy handling of JSON field name conflicts.  This lowercases
    /// and strips underscored from the fields before comparison in proto3 only.
    /// The new behavior takes `json_name` into account and applies to proto2 as
    /// well.
    /// 
    /// This should only be used as a temporary measure against broken builds due
    /// to the change in behavior for JSON field name conflicts.
    /// 
    /// TODO This is legacy behavior we plan to remove once downstream
    /// teams have had time to migrate.
    pub deprecated_legacy_json_field_conflicts: bool?;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownMessageOptions {
        return PbWellKnownMessageOptions{
            .message_set_wire_format = null,
            .no_standard_descriptor_accessor = null,
            .deprecated = null,
            .map_entry = null,
            .deprecated_legacy_json_field_conflicts = null,
            .features = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.MessageOptions";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownFieldOptions {
    /// NOTE: ctype is deprecated. Use `features.(pb.cpp).string_type` instead.
    /// The ctype option instructs the C++ code generator to use a different
    /// representation of the field than it normally would.  See the specific
    /// options below.  This option is only implemented to support use of
    /// \[ctype=CORD\] and \[ctype=STRING\] (the default) on non-repeated fields of
    /// type "bytes" in the open source release.
    /// TODO: make ctype actually deprecated.
    pub ctype: i32?;
    /// The packed option can be enabled for repeated primitive fields to enable
    /// a more efficient representation on the wire. Rather than repeatedly
    /// writing the tag and type for each element, the entire array is encoded as
    /// a single length-delimited blob. In proto3, only explicit setting it to
    /// false will avoid using packed encoding.  This option is prohibited in
    /// Editions, but the `repeated_field_encoding` feature can be used to control
    /// the behavior.
    pub packed_: bool?;
    /// The jstype option determines the JavaScript type used for values of the
    /// field.  The option is permitted only for 64 bit integral and fixed types
    /// (int64, uint64, sint64, fixed64, sfixed64).  A field with jstype JS_STRING
    /// is represented as JavaScript string, which avoids loss of precision that
    /// can happen when a large value is converted to a floating point JavaScript.
    /// Specifying JS_NUMBER for the jstype causes the generated JavaScript code to
    /// use the JavaScript "number" type.  The behavior of the default option
    /// JS_NORMAL is implementation dependent.
    /// 
    /// This option is an enum to permit additional types to be added, e.g.
    /// goog.math.Integer.
    pub jstype: i32?;
    /// Should this field be parsed lazily?  Lazy applies only to message-type
    /// fields.  It means that when the outer message is initially parsed, the
    /// inner message's contents will not be parsed but instead stored in encoded
    /// form.  The inner message will actually be parsed when it is first accessed.
    /// 
    /// This is only a hint.  Implementations are free to choose whether to use
    /// eager or lazy parsing regardless of the value of this option.  However,
    /// setting this option true suggests that the protocol author believes that
    /// using lazy parsing on this field is worth the additional bookkeeping
    /// overhead typically needed to implement it.
    /// 
    /// This option does not affect the public interface of any generated code;
    /// all method signatures remain the same.  Furthermore, thread-safety of the
    /// interface is not affected by this option; const methods remain safe to
    /// call from multiple threads concurrently, while non-const methods continue
    /// to require exclusive access.
    /// 
    /// Note that lazy message fields are still eagerly verified to check
    /// ill-formed wireformat or missing required fields. Calling IsInitialized()
    /// on the outer message would fail if the inner message has missing required
    /// fields. Failed verification would result in parsing failure (except when
    /// uninitialized messages are acceptable).
    pub lazy: bool?;
    /// unverified_lazy does no correctness checks on the byte stream. This should
    /// only be used where lazy with verification is prohibitive for performance
    /// reasons.
    pub unverified_lazy: bool?;
    /// Is this field deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for accessors, or it will be completely ignored; in the very least, this
    /// is a formalization for deprecating fields.
    pub deprecated: bool?;
    /// DEPRECATED. DO NOT USE!
    /// For Google-internal migration only. Do not use.
    pub weak: bool?;
    /// Indicate that the field value should not be printed out when using debug
    /// formats, e.g. when the field contains sensitive credentials.
    pub debug_redact: bool?;
    pub retention: i32?;
    pub targets: []const []const u8;
    pub edition_defaults: []const []const u8;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    pub feature_support: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownFieldOptions {
        return PbWellKnownFieldOptions{
            .ctype = null,
            .packed_ = null,
            .jstype = null,
            .lazy = null,
            .unverified_lazy = null,
            .deprecated = null,
            .weak = null,
            .debug_redact = null,
            .retention = null,
            .targets = &.{},
            .edition_defaults = &.{},
            .features = null,
            .feature_support = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FieldOptions";
    }

    pub static fn fieldCount(): usize {
        return 14;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownFieldOptionsEditionDefault {
    pub edition: i32?;
    /// Textproto value.
    pub value: ([]const u8)?;

    pub static fn default(): PbWellKnownFieldOptionsEditionDefault {
        return PbWellKnownFieldOptionsEditionDefault{
            .edition = null,
            .value = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EditionDefault";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Information about the support window of a feature.
pub struct PbWellKnownFieldOptionsFeatureSupport {
    /// The edition that this feature was first available in.  In editions
    /// earlier than this one, the default assigned to EDITION_LEGACY will be
    /// used, and proto files will not be able to override it.
    pub edition_introduced: i32?;
    /// The edition this feature becomes deprecated in.  Using this after this
    /// edition may trigger warnings.
    pub edition_deprecated: i32?;
    /// The deprecation warning text if this feature is used after the edition it
    /// was marked deprecated in.
    pub deprecation_warning: ([]const u8)?;
    /// The edition this feature is no longer available in.  In editions after
    /// this one, the last default assigned will be used, and proto files will
    /// not be able to override it.
    pub edition_removed: i32?;
    /// The removal error text if this feature is used after the edition it was
    /// removed in.
    pub removal_error: ([]const u8)?;

    pub static fn default(): PbWellKnownFieldOptionsFeatureSupport {
        return PbWellKnownFieldOptionsFeatureSupport{
            .edition_introduced = null,
            .edition_deprecated = null,
            .deprecation_warning = null,
            .edition_removed = null,
            .removal_error = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FeatureSupport";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub struct PbWellKnownOneofOptions {
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownOneofOptions {
        return PbWellKnownOneofOptions{
            .features = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.OneofOptions";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownEnumOptions {
    /// Set this option to true to allow mapping different tag names to the same
    /// value.
    pub allow_alias: bool?;
    /// Is this enum deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for the enum, or it will be completely ignored; in the very least, this
    /// is a formalization for deprecating enums.
    pub deprecated: bool?;
    /// Enable the legacy handling of JSON field name conflicts.  This lowercases
    /// and strips underscored from the fields before comparison in proto3 only.
    /// The new behavior takes `json_name` into account and applies to proto2 as
    /// well.
    /// TODO Remove this legacy behavior once downstream teams have
    /// had time to migrate.
    pub deprecated_legacy_json_field_conflicts: bool?;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownEnumOptions {
        return PbWellKnownEnumOptions{
            .allow_alias = null,
            .deprecated = null,
            .deprecated_legacy_json_field_conflicts = null,
            .features = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EnumOptions";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownEnumValueOptions {
    /// Is this enum value deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for the enum value, or it will be completely ignored; in the very least,
    /// this is a formalization for deprecating enum values.
    pub deprecated: bool?;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// Indicate that fields annotated with this enum value should not be printed
    /// out when using debug formats, e.g. when the field contains sensitive
    /// credentials.
    pub debug_redact: bool?;
    /// Information about the support window of a feature value.
    pub feature_support: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownEnumValueOptions {
        return PbWellKnownEnumValueOptions{
            .deprecated = null,
            .features = null,
            .debug_redact = null,
            .feature_support = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.EnumValueOptions";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownServiceOptions {
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// Is this service deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for the service, or it will be completely ignored; in the very least,
    /// this is a formalization for deprecating services.
    pub deprecated: bool?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownServiceOptions {
        return PbWellKnownServiceOptions{
            .features = null,
            .deprecated = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.ServiceOptions";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownMethodOptions {
    /// Is this method deprecated?
    /// Depending on the target platform, this can emit Deprecated annotations
    /// for the method, or it will be completely ignored; in the very least,
    /// this is a formalization for deprecating methods.
    pub deprecated: bool?;
    pub idempotency_level: i32?;
    /// Any features defined in the specific edition.
    /// WARNING: This field should only be used by protobuf plugins or special
    /// cases like the proto compiler. Other uses are discouraged and
    /// developers should rely on the protoreflect APIs for their client language.
    pub features: ([]const u8)?;
    /// The parser stores options it doesn't recognize here. See above.
    pub uninterpreted_option: []const []const u8;

    pub static fn default(): PbWellKnownMethodOptions {
        return PbWellKnownMethodOptions{
            .deprecated = null,
            .idempotency_level = null,
            .features = null,
            .uninterpreted_option = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.MethodOptions";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// A message representing a option the parser does not recognize. This only
/// appears in options protos created by the compiler::Parser class.
/// DescriptorPool resolves these when building Descriptor objects. Therefore,
/// options protos in descriptor objects (e.g. returned by Descriptor::options(),
/// or produced by Descriptor::CopyTo()) will never have UninterpretedOptions
/// in them.
pub struct PbWellKnownUninterpretedOption {
    pub name: []const []const u8;
    /// The value of the uninterpreted option, in whatever type the tokenizer
    /// identified it as during parsing. Exactly one of these should be set.
    pub identifier_value: ([]const u8)?;
    pub positive_int_value: u64?;
    pub negative_int_value: i64?;
    pub double_value: f64?;
    pub string_value: ([]const u8)?;
    pub aggregate_value: ([]const u8)?;

    pub static fn default(): PbWellKnownUninterpretedOption {
        return PbWellKnownUninterpretedOption{
            .name = &.{},
            .identifier_value = null,
            .positive_int_value = null,
            .negative_int_value = null,
            .double_value = null,
            .string_value = null,
            .aggregate_value = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.UninterpretedOption";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// The name of the uninterpreted option.  Each string represents a segment in
/// a dot-separated name.  is_extension is true iff a segment represents an
/// extension (denoted with parentheses in options specs in .proto files).
/// E.g.,{ \["foo", false\], \["bar.baz", true\], \["moo", false\] } represents
/// "foo.(bar.baz).moo".
pub struct PbWellKnownUninterpretedOptionNamePart {
    pub name_part: []const u8;
    pub is_extension: bool;

    pub static fn default(): PbWellKnownUninterpretedOptionNamePart {
        return PbWellKnownUninterpretedOptionNamePart{
            .name_part = "",
            .is_extension = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.NamePart";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name_part);
        try w.writeBoolField(alloc, 2, _.is_extension);
        return try w.toOwnedSlice(alloc);
    }
}

/// TODO Enums in C++ gencode (and potentially other languages) are
/// not well scoped.  This means that each of the feature enums below can clash
/// with each other.  The short names we've chosen maximize call-site
/// readability, but leave us very open to this scenario.  A future feature will
/// be designed and implemented to handle this, hopefully before we ever hit a
/// conflict here.
pub struct PbWellKnownFeatureSet {
    pub field_presence: i32?;
    pub enum_type: i32?;
    pub repeated_field_encoding: i32?;
    pub utf8_validation: i32?;
    pub message_encoding: i32?;
    pub json_format: i32?;
    pub enforce_naming_style: i32?;
    pub default_symbol_visibility: i32?;

    pub static fn default(): PbWellKnownFeatureSet {
        return PbWellKnownFeatureSet{
            .field_presence = null,
            .enum_type = null,
            .repeated_field_encoding = null,
            .utf8_validation = null,
            .message_encoding = null,
            .json_format = null,
            .enforce_naming_style = null,
            .default_symbol_visibility = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FeatureSet";
    }

    pub static fn fieldCount(): usize {
        return 8;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownFeatureSetVisibilityFeature {

    pub static fn default(): PbWellKnownFeatureSetVisibilityFeature {
        return PbWellKnownFeatureSetVisibilityFeature{};
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.VisibilityFeature";
    }

    pub static fn fieldCount(): usize {
        return 0;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// A compiled specification for the defaults of a set of features.  These
/// messages are generated from FeatureSet extensions and can be used to seed
/// feature resolution. The resolution with this object becomes a simple search
/// for the closest matching edition, followed by proto merges.
pub struct PbWellKnownFeatureSetDefaults {
    pub defaults: []const []const u8;
    /// The minimum supported edition (inclusive) when this was constructed.
    /// Editions before this will not have defaults.
    pub minimum_edition: i32?;
    /// The maximum known edition (inclusive) when this was constructed. Editions
    /// after this will not have reliable defaults.
    pub maximum_edition: i32?;

    pub static fn default(): PbWellKnownFeatureSetDefaults {
        return PbWellKnownFeatureSetDefaults{
            .defaults = &.{},
            .minimum_edition = null,
            .maximum_edition = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FeatureSetDefaults";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// A map from every known edition with a unique set of defaults to its
/// defaults. Not all editions may be contained here.  For a given edition,
/// the defaults at the closest matching edition ordered at or before it should
/// be used.  This field must be in strict ascending order by edition.
pub struct PbWellKnownFeatureSetDefaultsFeatureSetEditionDefault {
    pub edition: i32?;
    /// Defaults of features that can be overridden in this edition.
    pub overridable_features: ([]const u8)?;
    /// Defaults of features that can't be overridden in this edition.
    pub fixed_features: ([]const u8)?;

    pub static fn default(): PbWellKnownFeatureSetDefaultsFeatureSetEditionDefault {
        return PbWellKnownFeatureSetDefaultsFeatureSetEditionDefault{
            .edition = null,
            .overridable_features = null,
            .fixed_features = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.FeatureSetEditionDefault";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Encapsulates information about the original source file from which a
/// FileDescriptorProto was generated.
pub struct PbWellKnownSourceCodeInfo {
    /// A Location identifies a piece of source code in a .proto file which
    /// corresponds to a particular definition.  This information is intended
    /// to be useful to IDEs, code indexers, documentation generators, and similar
    /// tools.
    /// 
    /// For example, say we have a file like:
    /// message Foo {
    /// optional string foo = 1;
    /// }
    /// Let's look at just the field definition:
    /// optional string foo = 1;
    /// ^       ^^     ^^  ^  ^^^
    /// a       bc     de  f  ghi
    /// We have the following locations:
    /// span   path               represents
    /// \[a,i)  \[ 4, 0, 2, 0 \]     The whole field definition.
    /// \[a,b)  \[ 4, 0, 2, 0, 4 \]  The label (optional).
    /// \[c,d)  \[ 4, 0, 2, 0, 5 \]  The type (string).
    /// \[e,f)  \[ 4, 0, 2, 0, 1 \]  The name (foo).
    /// \[g,h)  \[ 4, 0, 2, 0, 3 \]  The number (1).
    /// 
    /// Notes:
    /// 
    /// * A location may refer to a repeated field itself (i.e. not to any
    /// particular index within it).  This is used whenever a set of elements are
    /// logically enclosed in a single code segment.  For example, an entire
    /// extend block (possibly containing multiple extension definitions) will
    /// have an outer location whose path refers to the "extensions" repeated
    /// field without an index.
    /// * Multiple locations may have the same path.  This happens when a single
    /// logical declaration is spread out across multiple places.  The most
    /// obvious example is the "extend" block again -- there may be multiple
    /// extend blocks in the same scope, each of which will have the same path.
    /// * A location's span is not always a subset of its parent's span.  For
    /// example, the "extendee" of an extension declaration appears at the
    /// beginning of the "extend" block and is shared by all extensions within
    /// the block.
    /// * Just because a location's span is a subset of some other location's span
    /// does not mean that it is a descendant.  For example, a "group" defines
    /// both a type and a field in a single declaration.  Thus, the locations
    /// corresponding to the type and field and their components will overlap.
    /// * Code which tries to interpret locations should probably be designed to
    /// ignore those that it doesn't understand, as more types of locations could
    /// be recorded in the future.
    pub location: []const []const u8;

    pub static fn default(): PbWellKnownSourceCodeInfo {
        return PbWellKnownSourceCodeInfo{
            .location = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.SourceCodeInfo";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownSourceCodeInfoLocation {
    /// Identifies which part of the FileDescriptorProto was defined at this
    /// location.
    /// 
    /// Each element is a field number or an index.  They form a path from
    /// the root FileDescriptorProto to the place where the definition appears.
    /// For example, this path:
    /// \[ 4, 3, 2, 7, 1 \]
    /// refers to:
    /// file.message_type(3)  // 4, 3
    /// .field(7)         // 2, 7
    /// .name()           // 1
    /// This is because FileDescriptorProto.message_type has field number 4:
    /// repeated DescriptorProto message_type = 4;
    /// and DescriptorProto.field has field number 2:
    /// repeated FieldDescriptorProto field = 2;
    /// and FieldDescriptorProto.name has field number 1:
    /// optional string name = 1;
    /// 
    /// Thus, the above path gives the location of a field name.  If we removed
    /// the last element:
    /// \[ 4, 3, 2, 7 \]
    /// this path refers to the whole field declaration (from the beginning
    /// of the label to the terminating semicolon).
    pub path: []const []const u8;
    /// Always has exactly three or four elements: start line, start column,
    /// end line (optional, otherwise assumed same as start line), end column.
    /// These are packed into a single field for efficiency.  Note that line
    /// and column numbers are zero-based -- typically you will want to add
    /// 1 to each before displaying to a user.
    pub span: []const []const u8;
    /// If this SourceCodeInfo represents a complete declaration, these are any
    /// comments appearing before and after the declaration which appear to be
    /// attached to the declaration.
    /// 
    /// A series of line comments appearing on consecutive lines, with no other
    /// tokens appearing on those lines, will be treated as a single comment.
    /// 
    /// leading_detached_comments will keep paragraphs of comments that appear
    /// before (but not connected to) the current element. Each paragraph,
    /// separated by empty lines, will be one comment element in the repeated
    /// field.
    /// 
    /// Only the comment content is provided; comment markers (e.g. //) are
    /// stripped out.  For block comments, leading whitespace and an asterisk
    /// will be stripped from the beginning of each line other than the first.
    /// Newlines are included in the output.
    /// 
    /// Examples:
    /// 
    /// optional int32 foo = 1;  // Comment attached to foo.
    /// // Comment attached to bar.
    /// optional int32 bar = 2;
    /// 
    /// optional string baz = 3;
    /// // Comment attached to baz.
    /// // Another line attached to baz.
    /// 
    /// // Comment attached to moo.
    /// //
    /// // Another line attached to moo.
    /// optional double moo = 4;
    /// 
    /// // Detached comment for corge. This is not leading or trailing comments
    /// // to moo or corge because there are blank lines separating it from
    /// // both.
    /// 
    /// // Detached comment for corge paragraph 2.
    /// 
    /// optional string corge = 5;
    /// /\* Block comment attached
    /// \* to corge.  Leading asterisks
    /// \* will be removed. */
    /// /* Block comment attached to
    /// \* grault. \*/
    /// optional int32 grault = 6;
    /// 
    /// // ignored detached comments.
    pub leading_comments: ([]const u8)?;
    pub trailing_comments: ([]const u8)?;
    pub leading_detached_comments: []const []const u8;

    pub static fn default(): PbWellKnownSourceCodeInfoLocation {
        return PbWellKnownSourceCodeInfoLocation{
            .path = &.{},
            .span = &.{},
            .leading_comments = null,
            .trailing_comments = null,
            .leading_detached_comments = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.Location";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Describes the relationship between generated code and its original source
/// file. A GeneratedCodeInfo message is associated with only one generated
/// source file, but may contain references to different source .proto files.
pub struct PbWellKnownGeneratedCodeInfo {
    /// An Annotation connects some span of text in generated code to an element
    /// of its generating .proto file.
    pub annotation: []const []const u8;

    pub static fn default(): PbWellKnownGeneratedCodeInfo {
        return PbWellKnownGeneratedCodeInfo{
            .annotation = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.GeneratedCodeInfo";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct PbWellKnownGeneratedCodeInfoAnnotation {
    /// Identifies the element in the original source .proto file. This field
    /// is formatted the same as SourceCodeInfo.Location.path.
    pub path: []const []const u8;
    /// Identifies the filesystem path to the original source .proto.
    pub source_file: ([]const u8)?;
    /// Identifies the starting offset in bytes in the generated code
    /// that relates to the identified object.
    pub begin: i32?;
    /// Identifies the ending offset in bytes in the generated code that
    /// relates to the identified object. The end offset should be one past
    /// the last relevant byte (so the length of the text = end - begin).
    pub end: i32?;
    pub semantic: i32?;

    pub static fn default(): PbWellKnownGeneratedCodeInfoAnnotation {
        return PbWellKnownGeneratedCodeInfoAnnotation{
            .path = &.{},
            .source_file = null,
            .begin = null,
            .end = null,
            .semantic = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.Annotation";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// `Any` contains an arbitrary serialized protocol buffer message along with a
/// URL that describes the type of the serialized message.
/// 
/// In its binary encoding, an `Any` is an ordinary message; but in other wire
/// forms like JSON, it has a special encoding. The format of the type URL is
/// described on the `type_url` field.
/// 
/// Protobuf APIs provide utilities to interact with `Any` values:
/// 
/// * A 'pack' operation accepts a message and constructs a generic `Any` wrapper
/// around it.
/// * An 'unpack' operation reads the content of an `Any` message, either into an
/// existing message or a new one. Unpack operations must check the type of the
/// value they unpack against the declared `type_url`.
/// * An 'is' operation decides whether an `Any` contains a message of the given
/// type, i.e. whether it can 'unpack' that type.
/// 
/// The JSON format representation of an `Any` follows one of these cases:
/// 
/// * For types without special-cased JSON encodings, the JSON format
/// representation of the `Any` is the same as that of the message, with an
/// additional `@type` field which contains the type URL.
/// * For types with special-cased JSON encodings (typically called 'well-known'
/// types, listed in <https://protobuf.dev/programming-guides/json/#any>), the
/// JSON format representation has a key `@type` which contains the type URL
/// and a key `value` which contains the JSON-serialized value.
/// 
/// The text format representation of an `Any` is like a message with one field
/// whose name is the type URL in brackets. For example, an `Any` containing a
/// `foo.Bar` message may be written `\[type.googleapis.com/foo.Bar\] { a: 2 }`.
pub struct PbWellKnownAny {
    /// Identifies the type of the serialized Protobuf message with a URI reference
    /// consisting of a prefix ending in a slash and the fully-qualified type name.
    /// 
    /// Example: type.googleapis.com/google.protobuf.StringValue
    /// 
    /// This string must contain at least one `/` character, and the content after
    /// the last `/` must be the fully-qualified name of the type in canonical
    /// form, without a leading dot. Do not write a scheme on these URI references
    /// so that clients do not attempt to contact them.
    /// 
    /// The prefix is arbitrary and Protobuf implementations are expected to
    /// simply strip off everything up to and including the last `/` to identify
    /// the type. `type.googleapis.com/` is a common default prefix that some
    /// legacy implementations require. This prefix does not indicate the origin of
    /// the type, and URIs containing it are not expected to respond to any
    /// requests.
    /// 
    /// All type URL strings must be legal URI references with the additional
    /// restriction (for the text format) that the content of the reference
    /// must consist only of alphanumeric characters, percent-encoded escapes, and
    /// characters in the following set (not including the outer backticks):
    /// `/-.~_!$&()*+,;=`. Despite our allowing percent encodings, implementations
    /// should not unescape them to prevent confusion with existing parsers. For
    /// example, `type.googleapis.com%2FFoo` should be rejected.
    /// 
    /// In the original design of `Any`, the possibility of launching a type
    /// resolution service at these type URLs was considered but Protobuf never
    /// implemented one and considers contacting these URLs to be problematic and
    /// a potential security issue. Do not attempt to contact type URLs.
    pub type_url: []const u8;
    /// Holds a Protobuf serialization of the type described by type_url.
    pub value: []const u8;

    pub static fn default(): PbWellKnownAny {
        return PbWellKnownAny{
            .type_url = "",
            .value = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.Any";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.type_url);
        try w.writeStringField(alloc, 2, _.value);
        return try w.toOwnedSlice(alloc);
    }
}

/// A Timestamp represents a point in time independent of any time zone or local
/// calendar, encoded as a count of seconds and fractions of seconds at
/// nanosecond resolution. The count is relative to an epoch at UTC midnight on
/// January 1, 1970, in the proleptic Gregorian calendar which extends the
/// Gregorian calendar backwards to year one.
/// 
/// All minutes are 60 seconds long. Leap seconds are "smeared" so that no leap
/// second table is needed for interpretation, using a [24-hour linear
/// smear](<https://developers.google.com/time/smear>).
/// 
/// The range is from 0001-01-01T00:00:00Z to 9999-12-31T23:59:59.999999999Z. By
/// restricting to that range, we ensure that we can convert to and from [RFC
/// 3339](<https://www.ietf.org/rfc/rfc3339.txt>) date strings.
/// 
/// # Examples
/// 
/// Example 1: Compute Timestamp from POSIX `time()`.
/// 
/// ```text
/// Timestamp timestamp;
/// timestamp.set_seconds(time(NULL));
/// timestamp.set_nanos(0);
/// ```
/// 
/// Example 2: Compute Timestamp from POSIX `gettimeofday()`.
/// 
/// ```text
/// struct timeval tv;
/// gettimeofday(&tv, NULL);
/// 
/// Timestamp timestamp;
/// timestamp.set_seconds(tv.tv_sec);
/// timestamp.set_nanos(tv.tv_usec * 1000);
/// ```
/// 
/// Example 3: Compute Timestamp from Win32 `GetSystemTimeAsFileTime()`.
/// 
/// ```text
/// FILETIME ft;
/// GetSystemTimeAsFileTime(&ft);
/// UINT64 ticks = (((UINT64)ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
/// 
/// // A Windows tick is 100 nanoseconds. Windows epoch 1601-01-01T00:00:00Z
/// // is 11644473600 seconds before Unix epoch 1970-01-01T00:00:00Z.
/// Timestamp timestamp;
/// timestamp.set_seconds((INT64) ((ticks / 10000000) - 11644473600LL));
/// timestamp.set_nanos((INT32) ((ticks % 10000000) * 100));
/// ```
/// 
/// Example 4: Compute Timestamp from Java `System.currentTimeMillis()`.
/// 
/// ```text
/// long millis = System.currentTimeMillis();
/// 
/// Timestamp timestamp = Timestamp.newBuilder().setSeconds(millis / 1000)
/// .setNanos((int) ((millis % 1000) * 1000000)).build();
/// ```
/// 
/// Example 5: Compute Timestamp from Java `Instant.now()`.
/// 
/// ```text
/// Instant now = Instant.now();
/// 
/// Timestamp timestamp =
/// Timestamp.newBuilder().setSeconds(now.getEpochSecond())
/// .setNanos(now.getNano()).build();
/// ```
/// 
/// Example 6: Compute Timestamp from current time in Python.
/// 
/// ```text
/// timestamp = Timestamp()
/// timestamp.GetCurrentTime()
/// ```
/// 
/// # JSON Mapping
/// 
/// In JSON format, the Timestamp type is encoded as a string in the
/// [RFC 3339](<https://www.ietf.org/rfc/rfc3339.txt>) format. That is, the
/// format is "{year}-{month}-{day}T{hour}:{min}:{sec}\[.{frac_sec}\]Z"
/// where {year} is always expressed using four digits while {month}, {day},
/// {hour}, {min}, and {sec} are zero-padded to two digits each. The fractional
/// seconds, which can go up to 9 digits (i.e. up to 1 nanosecond resolution),
/// are optional. The "Z" suffix indicates the timezone ("UTC"); the timezone
/// is required. A ProtoJSON serializer should always use UTC (as indicated by
/// "Z") when printing the Timestamp type and a ProtoJSON parser should be
/// able to accept both UTC and other timezones (as indicated by an offset).
/// 
/// For example, "2017-01-15T01:30:15.01Z" encodes 15.01 seconds past
/// 01:30 UTC on January 15, 2017.
/// 
/// In JavaScript, one can convert a Date object to this format using the
/// standard
/// [toISOString()](<https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Date/toISOString>)
/// method. In Python, a standard `datetime.datetime` object can be converted
/// to this format using
/// [`strftime`](<https://docs.python.org/2/library/time.html#time.strftime>) with
/// the time format spec '%Y-%m-%dT%H:%M:%S.%fZ'. Likewise, in Java, one can use
/// the Joda Time's [`ISODateTimeFormat.dateTime()`](<http://joda-time.sourceforge.net/apidocs/org/joda/time/format/ISODateTimeFormat.html#dateTime(>)) to obtain a formatter capable of generating timestamps in this format.
pub struct PbWellKnownTimestamp {
    /// Represents seconds of UTC time since Unix epoch 1970-01-01T00:00:00Z. Must
    /// be between -62135596800 and 253402300799 inclusive (which corresponds to
    /// 0001-01-01T00:00:00Z to 9999-12-31T23:59:59Z).
    pub seconds: i64;
    /// Non-negative fractions of a second at nanosecond resolution. This field is
    /// the nanosecond portion of the duration, not an alternative to seconds.
    /// Negative second values with fractions must still have non-negative nanos
    /// values that count forward in time. Must be between 0 and 999,999,999
    /// inclusive.
    pub nanos: i32;

    pub static fn default(): PbWellKnownTimestamp {
        return PbWellKnownTimestamp{
            .seconds = 0,
            .nanos = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.protobuf.Timestamp";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.seconds);
        try w.writeInt32Field(alloc, 2, _.nanos);
        return try w.toOwnedSlice(alloc);
    }
}

