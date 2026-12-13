// Protobuf enum definitions for `google.protobuf`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/google.protobuf.rs

const std = @import("std");

pub const PACKAGE_GOOGLE_PROTOBUF: []const u8 = "google.protobuf";

/// The verification state of the extension range.
pub enum PbWellKnownExtensionRangeOptionsVerificationState {
    Declaration,
    Unverified,

    pub static fn default(): PbWellKnownExtensionRangeOptionsVerificationState {
        return PbWellKnownExtensionRangeOptionsVerificationState.Declaration;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownExtensionRangeOptionsVerificationState.Declaration => return 0,
            PbWellKnownExtensionRangeOptionsVerificationState.Unverified => return 1,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownExtensionRangeOptionsVerificationState? {
        switch (val) {
            0 => return PbWellKnownExtensionRangeOptionsVerificationState.Declaration,
            1 => return PbWellKnownExtensionRangeOptionsVerificationState.Unverified,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownExtensionRangeOptionsVerificationState.Declaration => return "Declaration",
            PbWellKnownExtensionRangeOptionsVerificationState.Unverified => return "Unverified",
        }
    }
}

pub enum PbWellKnownFieldDescriptorProtoType {
    Double,
    Float,
    Int64,
    Uint64,
    Int32,
    Fixed64,
    Fixed32,
    Bool,
    String,
    Group,
    Message,
    Bytes,
    Uint32,
    Enum,
    Sfixed32,
    Sfixed64,
    Sint32,
    Sint64,

    pub static fn default(): PbWellKnownFieldDescriptorProtoType {
        return PbWellKnownFieldDescriptorProtoType.Double;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldDescriptorProtoType.Double => return 1,
            PbWellKnownFieldDescriptorProtoType.Float => return 2,
            PbWellKnownFieldDescriptorProtoType.Int64 => return 3,
            PbWellKnownFieldDescriptorProtoType.Uint64 => return 4,
            PbWellKnownFieldDescriptorProtoType.Int32 => return 5,
            PbWellKnownFieldDescriptorProtoType.Fixed64 => return 6,
            PbWellKnownFieldDescriptorProtoType.Fixed32 => return 7,
            PbWellKnownFieldDescriptorProtoType.Bool => return 8,
            PbWellKnownFieldDescriptorProtoType.String => return 9,
            PbWellKnownFieldDescriptorProtoType.Group => return 10,
            PbWellKnownFieldDescriptorProtoType.Message => return 11,
            PbWellKnownFieldDescriptorProtoType.Bytes => return 12,
            PbWellKnownFieldDescriptorProtoType.Uint32 => return 13,
            PbWellKnownFieldDescriptorProtoType.Enum => return 14,
            PbWellKnownFieldDescriptorProtoType.Sfixed32 => return 15,
            PbWellKnownFieldDescriptorProtoType.Sfixed64 => return 16,
            PbWellKnownFieldDescriptorProtoType.Sint32 => return 17,
            PbWellKnownFieldDescriptorProtoType.Sint64 => return 18,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldDescriptorProtoType? {
        switch (val) {
            1 => return PbWellKnownFieldDescriptorProtoType.Double,
            2 => return PbWellKnownFieldDescriptorProtoType.Float,
            3 => return PbWellKnownFieldDescriptorProtoType.Int64,
            4 => return PbWellKnownFieldDescriptorProtoType.Uint64,
            5 => return PbWellKnownFieldDescriptorProtoType.Int32,
            6 => return PbWellKnownFieldDescriptorProtoType.Fixed64,
            7 => return PbWellKnownFieldDescriptorProtoType.Fixed32,
            8 => return PbWellKnownFieldDescriptorProtoType.Bool,
            9 => return PbWellKnownFieldDescriptorProtoType.String,
            10 => return PbWellKnownFieldDescriptorProtoType.Group,
            11 => return PbWellKnownFieldDescriptorProtoType.Message,
            12 => return PbWellKnownFieldDescriptorProtoType.Bytes,
            13 => return PbWellKnownFieldDescriptorProtoType.Uint32,
            14 => return PbWellKnownFieldDescriptorProtoType.Enum,
            15 => return PbWellKnownFieldDescriptorProtoType.Sfixed32,
            16 => return PbWellKnownFieldDescriptorProtoType.Sfixed64,
            17 => return PbWellKnownFieldDescriptorProtoType.Sint32,
            18 => return PbWellKnownFieldDescriptorProtoType.Sint64,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldDescriptorProtoType.Double => return "Double",
            PbWellKnownFieldDescriptorProtoType.Float => return "Float",
            PbWellKnownFieldDescriptorProtoType.Int64 => return "Int64",
            PbWellKnownFieldDescriptorProtoType.Uint64 => return "Uint64",
            PbWellKnownFieldDescriptorProtoType.Int32 => return "Int32",
            PbWellKnownFieldDescriptorProtoType.Fixed64 => return "Fixed64",
            PbWellKnownFieldDescriptorProtoType.Fixed32 => return "Fixed32",
            PbWellKnownFieldDescriptorProtoType.Bool => return "Bool",
            PbWellKnownFieldDescriptorProtoType.String => return "String",
            PbWellKnownFieldDescriptorProtoType.Group => return "Group",
            PbWellKnownFieldDescriptorProtoType.Message => return "Message",
            PbWellKnownFieldDescriptorProtoType.Bytes => return "Bytes",
            PbWellKnownFieldDescriptorProtoType.Uint32 => return "Uint32",
            PbWellKnownFieldDescriptorProtoType.Enum => return "Enum",
            PbWellKnownFieldDescriptorProtoType.Sfixed32 => return "Sfixed32",
            PbWellKnownFieldDescriptorProtoType.Sfixed64 => return "Sfixed64",
            PbWellKnownFieldDescriptorProtoType.Sint32 => return "Sint32",
            PbWellKnownFieldDescriptorProtoType.Sint64 => return "Sint64",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownFieldDescriptorProtoLabel {
    Optional,
    Repeated,
    Required,

    pub static fn default(): PbWellKnownFieldDescriptorProtoLabel {
        return PbWellKnownFieldDescriptorProtoLabel.Optional;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldDescriptorProtoLabel.Optional => return 1,
            PbWellKnownFieldDescriptorProtoLabel.Repeated => return 3,
            PbWellKnownFieldDescriptorProtoLabel.Required => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldDescriptorProtoLabel? {
        switch (val) {
            1 => return PbWellKnownFieldDescriptorProtoLabel.Optional,
            3 => return PbWellKnownFieldDescriptorProtoLabel.Repeated,
            2 => return PbWellKnownFieldDescriptorProtoLabel.Required,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldDescriptorProtoLabel.Optional => return "Optional",
            PbWellKnownFieldDescriptorProtoLabel.Repeated => return "Repeated",
            PbWellKnownFieldDescriptorProtoLabel.Required => return "Required",
        }
    }
}

/// Generated classes can be optimized for speed or code size.
pub enum PbWellKnownFileOptionsOptimizeMode {
    Speed,
    CodeSize,
    LiteRuntime,

    pub static fn default(): PbWellKnownFileOptionsOptimizeMode {
        return PbWellKnownFileOptionsOptimizeMode.Speed;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFileOptionsOptimizeMode.Speed => return 1,
            PbWellKnownFileOptionsOptimizeMode.CodeSize => return 2,
            PbWellKnownFileOptionsOptimizeMode.LiteRuntime => return 3,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFileOptionsOptimizeMode? {
        switch (val) {
            1 => return PbWellKnownFileOptionsOptimizeMode.Speed,
            2 => return PbWellKnownFileOptionsOptimizeMode.CodeSize,
            3 => return PbWellKnownFileOptionsOptimizeMode.LiteRuntime,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFileOptionsOptimizeMode.Speed => return "Speed",
            PbWellKnownFileOptionsOptimizeMode.CodeSize => return "CodeSize",
            PbWellKnownFileOptionsOptimizeMode.LiteRuntime => return "LiteRuntime",
        }
    }
}

pub enum PbWellKnownFieldOptionsCType {
    String,
    Cord,
    StringPiece,

    pub static fn default(): PbWellKnownFieldOptionsCType {
        return PbWellKnownFieldOptionsCType.String;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldOptionsCType.String => return 0,
            PbWellKnownFieldOptionsCType.Cord => return 1,
            PbWellKnownFieldOptionsCType.StringPiece => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldOptionsCType? {
        switch (val) {
            0 => return PbWellKnownFieldOptionsCType.String,
            1 => return PbWellKnownFieldOptionsCType.Cord,
            2 => return PbWellKnownFieldOptionsCType.StringPiece,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldOptionsCType.String => return "String",
            PbWellKnownFieldOptionsCType.Cord => return "Cord",
            PbWellKnownFieldOptionsCType.StringPiece => return "StringPiece",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownFieldOptionsJsType {
    JsNormal,
    JsString,
    JsNumber,

    pub static fn default(): PbWellKnownFieldOptionsJsType {
        return PbWellKnownFieldOptionsJsType.JsNormal;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldOptionsJsType.JsNormal => return 0,
            PbWellKnownFieldOptionsJsType.JsString => return 1,
            PbWellKnownFieldOptionsJsType.JsNumber => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldOptionsJsType? {
        switch (val) {
            0 => return PbWellKnownFieldOptionsJsType.JsNormal,
            1 => return PbWellKnownFieldOptionsJsType.JsString,
            2 => return PbWellKnownFieldOptionsJsType.JsNumber,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldOptionsJsType.JsNormal => return "JsNormal",
            PbWellKnownFieldOptionsJsType.JsString => return "JsString",
            PbWellKnownFieldOptionsJsType.JsNumber => return "JsNumber",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// If set to RETENTION_SOURCE, the option will be omitted from the binary.
pub enum PbWellKnownFieldOptionsOptionRetention {
    RetentionUnknown,
    RetentionRuntime,
    RetentionSource,

    pub static fn default(): PbWellKnownFieldOptionsOptionRetention {
        return PbWellKnownFieldOptionsOptionRetention.RetentionUnknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldOptionsOptionRetention.RetentionUnknown => return 0,
            PbWellKnownFieldOptionsOptionRetention.RetentionRuntime => return 1,
            PbWellKnownFieldOptionsOptionRetention.RetentionSource => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldOptionsOptionRetention? {
        switch (val) {
            0 => return PbWellKnownFieldOptionsOptionRetention.RetentionUnknown,
            1 => return PbWellKnownFieldOptionsOptionRetention.RetentionRuntime,
            2 => return PbWellKnownFieldOptionsOptionRetention.RetentionSource,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldOptionsOptionRetention.RetentionUnknown => return "RetentionUnknown",
            PbWellKnownFieldOptionsOptionRetention.RetentionRuntime => return "RetentionRuntime",
            PbWellKnownFieldOptionsOptionRetention.RetentionSource => return "RetentionSource",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// This indicates the types of entities that the field may apply to when used
/// as an option. If it is unset, then the field may be freely used as an
/// option on any kind of entity.
pub enum PbWellKnownFieldOptionsOptionTargetType {
    TargetTypeUnknown,
    TargetTypeFile,
    TargetTypeExtensionRange,
    TargetTypeMessage,
    TargetTypeField,
    TargetTypeOneof,
    TargetTypeEnum,
    TargetTypeEnumEntry,
    TargetTypeService,
    TargetTypeMethod,

    pub static fn default(): PbWellKnownFieldOptionsOptionTargetType {
        return PbWellKnownFieldOptionsOptionTargetType.TargetTypeUnknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeUnknown => return 0,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeFile => return 1,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeExtensionRange => return 2,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeMessage => return 3,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeField => return 4,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeOneof => return 5,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnum => return 6,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnumEntry => return 7,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeService => return 8,
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeMethod => return 9,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldOptionsOptionTargetType? {
        switch (val) {
            0 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeUnknown,
            1 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeFile,
            2 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeExtensionRange,
            3 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeMessage,
            4 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeField,
            5 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeOneof,
            6 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnum,
            7 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnumEntry,
            8 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeService,
            9 => return PbWellKnownFieldOptionsOptionTargetType.TargetTypeMethod,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeUnknown => return "TargetTypeUnknown",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeFile => return "TargetTypeFile",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeExtensionRange => return "TargetTypeExtensionRange",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeMessage => return "TargetTypeMessage",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeField => return "TargetTypeField",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeOneof => return "TargetTypeOneof",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnum => return "TargetTypeEnum",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeEnumEntry => return "TargetTypeEnumEntry",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeService => return "TargetTypeService",
            PbWellKnownFieldOptionsOptionTargetType.TargetTypeMethod => return "TargetTypeMethod",
        }
    }
}

/// Is this method side-effect-free (or safe in HTTP parlance), or idempotent,
/// or neither? HTTP based RPC implementation may choose GET verb for safe
/// methods, and PUT verb for idempotent methods instead of the default POST.
pub enum PbWellKnownMethodOptionsIdempotencyLevel {
    IdempotencyUnknown,
    NoSideEffects,
    Idempotent,

    pub static fn default(): PbWellKnownMethodOptionsIdempotencyLevel {
        return PbWellKnownMethodOptionsIdempotencyLevel.IdempotencyUnknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownMethodOptionsIdempotencyLevel.IdempotencyUnknown => return 0,
            PbWellKnownMethodOptionsIdempotencyLevel.NoSideEffects => return 1,
            PbWellKnownMethodOptionsIdempotencyLevel.Idempotent => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownMethodOptionsIdempotencyLevel? {
        switch (val) {
            0 => return PbWellKnownMethodOptionsIdempotencyLevel.IdempotencyUnknown,
            1 => return PbWellKnownMethodOptionsIdempotencyLevel.NoSideEffects,
            2 => return PbWellKnownMethodOptionsIdempotencyLevel.Idempotent,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownMethodOptionsIdempotencyLevel.IdempotencyUnknown => return "IdempotencyUnknown",
            PbWellKnownMethodOptionsIdempotencyLevel.NoSideEffects => return "NoSideEffects",
            PbWellKnownMethodOptionsIdempotencyLevel.Idempotent => return "Idempotent",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownFieldPresence {
    Unknown,
    Explicit,
    Implicit,
    LegacyRequired,

    pub static fn default(): PbWellKnownFieldPresence {
        return PbWellKnownFieldPresence.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownFieldPresence.Unknown => return 0,
            PbWellKnownFieldPresence.Explicit => return 1,
            PbWellKnownFieldPresence.Implicit => return 2,
            PbWellKnownFieldPresence.LegacyRequired => return 3,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownFieldPresence? {
        switch (val) {
            0 => return PbWellKnownFieldPresence.Unknown,
            1 => return PbWellKnownFieldPresence.Explicit,
            2 => return PbWellKnownFieldPresence.Implicit,
            3 => return PbWellKnownFieldPresence.LegacyRequired,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownFieldPresence.Unknown => return "Unknown",
            PbWellKnownFieldPresence.Explicit => return "Explicit",
            PbWellKnownFieldPresence.Implicit => return "Implicit",
            PbWellKnownFieldPresence.LegacyRequired => return "LegacyRequired",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownEnumType {
    Unknown,
    Open,
    Closed,

    pub static fn default(): PbWellKnownEnumType {
        return PbWellKnownEnumType.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownEnumType.Unknown => return 0,
            PbWellKnownEnumType.Open => return 1,
            PbWellKnownEnumType.Closed => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownEnumType? {
        switch (val) {
            0 => return PbWellKnownEnumType.Unknown,
            1 => return PbWellKnownEnumType.Open,
            2 => return PbWellKnownEnumType.Closed,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownEnumType.Unknown => return "Unknown",
            PbWellKnownEnumType.Open => return "Open",
            PbWellKnownEnumType.Closed => return "Closed",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownRepeatedFieldEncoding {
    Unknown,
    Packed,
    Expanded,

    pub static fn default(): PbWellKnownRepeatedFieldEncoding {
        return PbWellKnownRepeatedFieldEncoding.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownRepeatedFieldEncoding.Unknown => return 0,
            PbWellKnownRepeatedFieldEncoding.Packed => return 1,
            PbWellKnownRepeatedFieldEncoding.Expanded => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownRepeatedFieldEncoding? {
        switch (val) {
            0 => return PbWellKnownRepeatedFieldEncoding.Unknown,
            1 => return PbWellKnownRepeatedFieldEncoding.Packed,
            2 => return PbWellKnownRepeatedFieldEncoding.Expanded,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownRepeatedFieldEncoding.Unknown => return "Unknown",
            PbWellKnownRepeatedFieldEncoding.Packed => return "Packed",
            PbWellKnownRepeatedFieldEncoding.Expanded => return "Expanded",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownUtf8Validation {
    Unknown,
    Verify,
    None,

    pub static fn default(): PbWellKnownUtf8Validation {
        return PbWellKnownUtf8Validation.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownUtf8Validation.Unknown => return 0,
            PbWellKnownUtf8Validation.Verify => return 2,
            PbWellKnownUtf8Validation.None => return 3,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownUtf8Validation? {
        switch (val) {
            0 => return PbWellKnownUtf8Validation.Unknown,
            2 => return PbWellKnownUtf8Validation.Verify,
            3 => return PbWellKnownUtf8Validation.None,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownUtf8Validation.Unknown => return "Unknown",
            PbWellKnownUtf8Validation.Verify => return "Verify",
            PbWellKnownUtf8Validation.None => return "None",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownMessageEncoding {
    Unknown,
    LengthPrefixed,
    Delimited,

    pub static fn default(): PbWellKnownMessageEncoding {
        return PbWellKnownMessageEncoding.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownMessageEncoding.Unknown => return 0,
            PbWellKnownMessageEncoding.LengthPrefixed => return 1,
            PbWellKnownMessageEncoding.Delimited => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownMessageEncoding? {
        switch (val) {
            0 => return PbWellKnownMessageEncoding.Unknown,
            1 => return PbWellKnownMessageEncoding.LengthPrefixed,
            2 => return PbWellKnownMessageEncoding.Delimited,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownMessageEncoding.Unknown => return "Unknown",
            PbWellKnownMessageEncoding.LengthPrefixed => return "LengthPrefixed",
            PbWellKnownMessageEncoding.Delimited => return "Delimited",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownJsonFormat {
    Unknown,
    Allow,
    LegacyBestEffort,

    pub static fn default(): PbWellKnownJsonFormat {
        return PbWellKnownJsonFormat.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownJsonFormat.Unknown => return 0,
            PbWellKnownJsonFormat.Allow => return 1,
            PbWellKnownJsonFormat.LegacyBestEffort => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownJsonFormat? {
        switch (val) {
            0 => return PbWellKnownJsonFormat.Unknown,
            1 => return PbWellKnownJsonFormat.Allow,
            2 => return PbWellKnownJsonFormat.LegacyBestEffort,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownJsonFormat.Unknown => return "Unknown",
            PbWellKnownJsonFormat.Allow => return "Allow",
            PbWellKnownJsonFormat.LegacyBestEffort => return "LegacyBestEffort",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum PbWellKnownEnforceNamingStyle {
    Unknown,
    Style2024,
    StyleLegacy,

    pub static fn default(): PbWellKnownEnforceNamingStyle {
        return PbWellKnownEnforceNamingStyle.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownEnforceNamingStyle.Unknown => return 0,
            PbWellKnownEnforceNamingStyle.Style2024 => return 1,
            PbWellKnownEnforceNamingStyle.StyleLegacy => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownEnforceNamingStyle? {
        switch (val) {
            0 => return PbWellKnownEnforceNamingStyle.Unknown,
            1 => return PbWellKnownEnforceNamingStyle.Style2024,
            2 => return PbWellKnownEnforceNamingStyle.StyleLegacy,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownEnforceNamingStyle.Unknown => return "Unknown",
            PbWellKnownEnforceNamingStyle.Style2024 => return "Style2024",
            PbWellKnownEnforceNamingStyle.StyleLegacy => return "StyleLegacy",
        }
    }
}

/// Represents the identified object's effect on the element in the original
/// .proto file.
pub enum PbWellKnownGeneratedCodeInfoAnnotationSemantic {
    None,
    Set,
    Alias,

    pub static fn default(): PbWellKnownGeneratedCodeInfoAnnotationSemantic {
        return PbWellKnownGeneratedCodeInfoAnnotationSemantic.None;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.None => return 0,
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.Set => return 1,
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.Alias => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownGeneratedCodeInfoAnnotationSemantic? {
        switch (val) {
            0 => return PbWellKnownGeneratedCodeInfoAnnotationSemantic.None,
            1 => return PbWellKnownGeneratedCodeInfoAnnotationSemantic.Set,
            2 => return PbWellKnownGeneratedCodeInfoAnnotationSemantic.Alias,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.None => return "None",
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.Set => return "Set",
            PbWellKnownGeneratedCodeInfoAnnotationSemantic.Alias => return "Alias",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// The full set of known editions.
pub enum PbWellKnownEdition {
    Unknown,
    Legacy,
    Proto2,
    Proto3,
    Edition2023,
    Edition2024,
    Edition2026,
    Unstable,
    Edition1TestOnly,
    Edition2TestOnly,
    Edition99997TestOnly,
    Edition99998TestOnly,
    Edition99999TestOnly,
    Max,

    pub static fn default(): PbWellKnownEdition {
        return PbWellKnownEdition.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownEdition.Unknown => return 0,
            PbWellKnownEdition.Legacy => return 900,
            PbWellKnownEdition.Proto2 => return 998,
            PbWellKnownEdition.Proto3 => return 999,
            PbWellKnownEdition.Edition2023 => return 1000,
            PbWellKnownEdition.Edition2024 => return 1001,
            PbWellKnownEdition.Edition2026 => return 1002,
            PbWellKnownEdition.Unstable => return 9999,
            PbWellKnownEdition.Edition1TestOnly => return 1,
            PbWellKnownEdition.Edition2TestOnly => return 2,
            PbWellKnownEdition.Edition99997TestOnly => return 99997,
            PbWellKnownEdition.Edition99998TestOnly => return 99998,
            PbWellKnownEdition.Edition99999TestOnly => return 99999,
            PbWellKnownEdition.Max => return 2147483647,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownEdition? {
        switch (val) {
            0 => return PbWellKnownEdition.Unknown,
            900 => return PbWellKnownEdition.Legacy,
            998 => return PbWellKnownEdition.Proto2,
            999 => return PbWellKnownEdition.Proto3,
            1000 => return PbWellKnownEdition.Edition2023,
            1001 => return PbWellKnownEdition.Edition2024,
            1002 => return PbWellKnownEdition.Edition2026,
            9999 => return PbWellKnownEdition.Unstable,
            1 => return PbWellKnownEdition.Edition1TestOnly,
            2 => return PbWellKnownEdition.Edition2TestOnly,
            99997 => return PbWellKnownEdition.Edition99997TestOnly,
            99998 => return PbWellKnownEdition.Edition99998TestOnly,
            99999 => return PbWellKnownEdition.Edition99999TestOnly,
            2147483647 => return PbWellKnownEdition.Max,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownEdition.Unknown => return "Unknown",
            PbWellKnownEdition.Legacy => return "Legacy",
            PbWellKnownEdition.Proto2 => return "Proto2",
            PbWellKnownEdition.Proto3 => return "Proto3",
            PbWellKnownEdition.Edition2023 => return "Edition2023",
            PbWellKnownEdition.Edition2024 => return "Edition2024",
            PbWellKnownEdition.Edition2026 => return "Edition2026",
            PbWellKnownEdition.Unstable => return "Unstable",
            PbWellKnownEdition.Edition1TestOnly => return "Edition1TestOnly",
            PbWellKnownEdition.Edition2TestOnly => return "Edition2TestOnly",
            PbWellKnownEdition.Edition99997TestOnly => return "Edition99997TestOnly",
            PbWellKnownEdition.Edition99998TestOnly => return "Edition99998TestOnly",
            PbWellKnownEdition.Edition99999TestOnly => return "Edition99999TestOnly",
            PbWellKnownEdition.Max => return "Max",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// Describes the 'visibility' of a symbol with respect to the proto import
/// system. Symbols can only be imported when the visibility rules do not prevent
/// it (ex: local symbols cannot be imported).  Visibility modifiers can only set
/// on `message` and `enum` as they are the only types available to be referenced
/// from other files.
pub enum PbWellKnownSymbolVisibility {
    VisibilityUnset,
    VisibilityLocal,
    VisibilityExport,

    pub static fn default(): PbWellKnownSymbolVisibility {
        return PbWellKnownSymbolVisibility.VisibilityUnset;
    }

    pub fn toI32(): i32 {
        switch (_) {
            PbWellKnownSymbolVisibility.VisibilityUnset => return 0,
            PbWellKnownSymbolVisibility.VisibilityLocal => return 1,
            PbWellKnownSymbolVisibility.VisibilityExport => return 2,
        }
    }

    pub static fn fromI32(val: i32): PbWellKnownSymbolVisibility? {
        switch (val) {
            0 => return PbWellKnownSymbolVisibility.VisibilityUnset,
            1 => return PbWellKnownSymbolVisibility.VisibilityLocal,
            2 => return PbWellKnownSymbolVisibility.VisibilityExport,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            PbWellKnownSymbolVisibility.VisibilityUnset => return "VisibilityUnset",
            PbWellKnownSymbolVisibility.VisibilityLocal => return "VisibilityLocal",
            PbWellKnownSymbolVisibility.VisibilityExport => return "VisibilityExport",
        }
    }
}

