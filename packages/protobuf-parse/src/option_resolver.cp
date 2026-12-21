// option_resolver.cp — Builtin and custom protobuf option resolution
// Ported from crates.io/protobuf-parse@3.7.2 src/pure/convert/option_resolver.rs

const std = @import("std");
import {
    ProtobufConstant,
    ProtobufConstantTag,
    ProtobufOption,
    ProtobufOptionName,
} from "./model.cp";
import {
    OptimizeMode,
    FieldCType,
    FieldJsType,
    IdempotencyLevel,
    UninterpretedOptionNamePart,
    UninterpretedOption,
    FileOptions,
    MessageOptions,
    FieldOptions,
    OneofOptions,
    EnumOptions,
    EnumValueOptions,
    ServiceOptions,
    MethodOptions,
} from "./descriptor.cp";

pub err OptionError {
    InvalidOptionValue,
    UnknownBuiltinOption,
    InvalidEscapeSequence,
    OutOfMemory,
}

/// Converts any `ProtobufOption` into an `UninterpretedOption` descriptor entry.
pub fn toUninterpretedOption(allocator: std.mem.Allocator, opt: ProtobufOption): UninterpretedOption! {
    let out = UninterpretedOption.empty();
    errdefer out.deinit(allocator);

    if (opt.name.is_builtin) {
        try out.name.append(allocator, UninterpretedOptionNamePart{
            .name_part = try unsafe { allocator.dupe(u8, opt.name.builtin_name) },
            .is_extension = false,
        });
    } else {
        for (part of opt.name.ext_parts.items) {
            try out.name.append(allocator, UninterpretedOptionNamePart{
                .name_part = try unsafe { allocator.dupe(u8, part.name) },
                .is_extension = part.is_extension,
            });
        }
    }

    switch (opt.value.tag) {
        .U64 => out.positive_int_value = opt.value.u64_val,
        .I64 => out.negative_int_value = opt.value.i64_val,
        .F64 => out.double_value = opt.value.f64_val,
        .Bool => out.identifier_value = try unsafe { allocator.dupe(u8, if (opt.value.bool_val) "true" else "false") },
        .Ident => out.identifier_value = try unsafe { allocator.dupe(u8, opt.value.ident_val.?.asStr()) },
        .String => out.string_value = try opt.value.str_val.?.decodeBytes(allocator),
        .ProtoMessage => out.aggregate_value = try opt.value.msg_val.?.format(allocator),
        .Repeated => out.aggregate_value = try opt.value.format(allocator),
    }

    return out;
}

fn expectBool(c: ProtobufConstant): bool! {
    if (c.tag != ProtobufConstantTag.Bool) return error.InvalidOptionValue;
    return c.bool_val;
}

fn expectString(allocator: std.mem.Allocator, c: ProtobufConstant): []u8! {
    if (c.tag != ProtobufConstantTag.String) return error.InvalidOptionValue;
    return c.str_val.?.decodeUtf8(allocator) catch return error.InvalidEscapeSequence;
}

fn expectIdent(c: ProtobufConstant): []const u8! {
    if (c.tag != ProtobufConstantTag.Ident) return error.InvalidOptionValue;
    return c.ident_val.?.asStr();
}

/// Resolves file-level `option` declarations into `FileOptions`.
pub fn resolveFileOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): FileOptions! {
    let out = FileOptions.empty();
    errdefer out.deinit(allocator);

    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        const name = opt.name.builtin_name;
        if (std.mem.eql(u8, name, "java_package")) {
            if (old := out.java_package) unsafe { allocator.free(old); }
            out.java_package = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "java_outer_classname")) {
            if (old := out.java_outer_classname) unsafe { allocator.free(old); }
            out.java_outer_classname = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "java_multiple_files")) {
            out.java_multiple_files = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "java_generate_equals_and_hash")) {
            out.java_generate_equals_and_hash = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "java_string_check_utf8")) {
            out.java_string_check_utf8 = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "optimize_for")) {
            const id = try expectIdent(opt.value);
            if (std.mem.eql(u8, id, "SPEED")) {
                out.optimize_for = OptimizeMode.Speed;
            } else if (std.mem.eql(u8, id, "CODE_SIZE")) {
                out.optimize_for = OptimizeMode.CodeSize;
            } else if (std.mem.eql(u8, id, "LITE_RUNTIME")) {
                out.optimize_for = OptimizeMode.LiteRuntime;
            } else {
                return error.InvalidOptionValue;
            }
        } else if (std.mem.eql(u8, name, "go_package")) {
            if (old := out.go_package) unsafe { allocator.free(old); }
            out.go_package = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "cc_generic_services")) {
            out.cc_generic_services = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "java_generic_services")) {
            out.java_generic_services = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "py_generic_services")) {
            out.py_generic_services = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "cc_enable_arenas")) {
            out.cc_enable_arenas = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "objc_class_prefix")) {
            if (old := out.objc_class_prefix) unsafe { allocator.free(old); }
            out.objc_class_prefix = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "csharp_namespace")) {
            if (old := out.csharp_namespace) unsafe { allocator.free(old); }
            out.csharp_namespace = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "swift_prefix")) {
            if (old := out.swift_prefix) unsafe { allocator.free(old); }
            out.swift_prefix = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "php_class_prefix")) {
            if (old := out.php_class_prefix) unsafe { allocator.free(old); }
            out.php_class_prefix = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "php_namespace")) {
            if (old := out.php_namespace) unsafe { allocator.free(old); }
            out.php_namespace = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "ruby_package")) {
            if (old := out.ruby_package) unsafe { allocator.free(old); }
            out.ruby_package = try expectString(allocator, opt.value);
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }

    return out;
}

/// Resolves message-level `option` declarations into `MessageOptions`.
pub fn resolveMessageOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): MessageOptions! {
    let out = MessageOptions.empty();
    errdefer out.deinit(allocator);

    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        const name = opt.name.builtin_name;
        if (std.mem.eql(u8, name, "message_set_wire_format")) {
            out.message_set_wire_format = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "no_standard_descriptor_accessor")) {
            out.no_standard_descriptor_accessor = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "map_entry")) {
            out.map_entry = try expectBool(opt.value);
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }

    return out;
}

/// Result of resolving field options, including special pseudo-options `default` and `json_name`.
pub struct ResolvedFieldOptions {
    options: FieldOptions,
    default_value: ([]u8)?,
    json_name_override: ([]u8)?,

    pub fn deinit(*_: ResolvedFieldOptions, allocator: std.mem.Allocator) {
        _.options.deinit(allocator);
        if (v := _.default_value) unsafe { allocator.free(v); }
        if (v := _.json_name_override) unsafe { allocator.free(v); }
    }
}

/// Resolves inline field options `[packed = true, default = ..., json_name = "...", deprecated = true]`.
pub fn resolveFieldOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): ResolvedFieldOptions! {
    let res = ResolvedFieldOptions{
        .options = FieldOptions.empty(),
        .default_value = null,
        .json_name_override = null,
    };
    errdefer res.deinit(allocator);

    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try res.options.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        const name = opt.name.builtin_name;
        if (std.mem.eql(u8, name, "default")) {
            if (old := res.default_value) unsafe { allocator.free(old); }
            if (opt.value.tag == ProtobufConstantTag.String) {
                res.default_value = try unsafe { allocator.dupe(u8, opt.value.str_val.?.asEscaped()) };
            } else {
                res.default_value = try opt.value.format(allocator);
            }
        } else if (std.mem.eql(u8, name, "json_name")) {
            if (old := res.json_name_override) unsafe { allocator.free(old); }
            res.json_name_override = try expectString(allocator, opt.value);
        } else if (std.mem.eql(u8, name, "packed")) {
            res.options.is_packed = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "deprecated")) {
            res.options.deprecated = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "lazy")) {
            res.options.lazy = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "unverified_lazy")) {
            res.options.unverified_lazy = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "weak")) {
            res.options.weak = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "ctype")) {
            const id = try expectIdent(opt.value);
            if (std.mem.eql(u8, id, "STRING")) {
                res.options.ctype = FieldCType.String;
            } else if (std.mem.eql(u8, id, "CORD")) {
                res.options.ctype = FieldCType.Cord;
            } else if (std.mem.eql(u8, id, "STRING_PIECE")) {
                res.options.ctype = FieldCType.StringPiece;
            } else {
                return error.InvalidOptionValue;
            }
        } else if (std.mem.eql(u8, name, "jstype")) {
            const id = try expectIdent(opt.value);
            if (std.mem.eql(u8, id, "JS_NORMAL")) {
                res.options.jstype = FieldJsType.JsNormal;
            } else if (std.mem.eql(u8, id, "JS_STRING")) {
                res.options.jstype = FieldJsType.JsString;
            } else if (std.mem.eql(u8, id, "JS_NUMBER")) {
                res.options.jstype = FieldJsType.JsNumber;
            } else {
                return error.InvalidOptionValue;
            }
        } else {
            try res.options.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }

    return res;
}

/// Resolves `oneof` options into `OneofOptions`.
pub fn resolveOneofOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): OneofOptions! {
    let out = OneofOptions.empty();
    errdefer out.deinit(allocator);
    for (opt of opts) {
        try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
    }
    return out;
}

/// Resolves `enum` options into `EnumOptions`.
pub fn resolveEnumOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): EnumOptions! {
    let out = EnumOptions.empty();
    errdefer out.deinit(allocator);
    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        const name = opt.name.builtin_name;
        if (std.mem.eql(u8, name, "allow_alias")) {
            out.allow_alias = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }
    return out;
}

/// Resolves enum value options into `EnumValueOptions`.
pub fn resolveEnumValueOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): EnumValueOptions! {
    let out = EnumValueOptions.empty();
    errdefer out.deinit(allocator);
    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        if (std.mem.eql(u8, opt.name.builtin_name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }
    return out;
}

/// Resolves `service` options into `ServiceOptions`.
pub fn resolveServiceOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): ServiceOptions! {
    let out = ServiceOptions.empty();
    errdefer out.deinit(allocator);
    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        if (std.mem.eql(u8, opt.name.builtin_name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }
    return out;
}

/// Resolves `rpc` method options into `MethodOptions`.
pub fn resolveMethodOptions(allocator: std.mem.Allocator, opts: []const ProtobufOption): MethodOptions! {
    let out = MethodOptions.empty();
    errdefer out.deinit(allocator);
    for (opt of opts) {
        if (!opt.name.is_builtin) {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
            continue;
        }
        const name = opt.name.builtin_name;
        if (std.mem.eql(u8, name, "deprecated")) {
            out.deprecated = try expectBool(opt.value);
        } else if (std.mem.eql(u8, name, "idempotency_level")) {
            const id = try expectIdent(opt.value);
            if (std.mem.eql(u8, id, "IDEMPOTENCY_UNKNOWN")) {
                out.idempotency_level = IdempotencyLevel.IdempotencyUnknown;
            } else if (std.mem.eql(u8, id, "NO_SIDE_EFFECTS")) {
                out.idempotency_level = IdempotencyLevel.NoSideEffects;
            } else if (std.mem.eql(u8, id, "IDEMPOTENT")) {
                out.idempotency_level = IdempotencyLevel.Idempotent;
            } else {
                return error.InvalidOptionValue;
            }
        } else {
            try out.uninterpreted_option.append(allocator, try toUninterpretedOption(allocator, opt));
        }
    }
    return out;
}
