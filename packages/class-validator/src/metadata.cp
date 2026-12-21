// Metadata storage, validation types, options, arguments, constraint registration, and message utilities.
import { strEq } from "cap:ascii";
import { Value } from "./value.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub struct ValidationTypes {
    pub static const CUSTOM_VALIDATION: string = "customValidation";
    pub static const NESTED_VALIDATION: string = "nestedValidation";
    pub static const PROMISE_VALIDATION: string = "promiseValidation";
    pub static const CONDITIONAL_VALIDATION: string = "conditionalValidation";
    pub static const WHITELIST: string = "whitelistValidation";
    pub static const IS_DEFINED: string = "isDefined";

    pub static fn isValid(t: string): bool {
        return strEq(t, ValidationTypes.CUSTOM_VALIDATION) ||
            strEq(t, ValidationTypes.NESTED_VALIDATION) ||
            strEq(t, ValidationTypes.PROMISE_VALIDATION) ||
            strEq(t, ValidationTypes.CONDITIONAL_VALIDATION) ||
            strEq(t, ValidationTypes.WHITELIST) ||
            strEq(t, ValidationTypes.IS_DEFINED);
    }
}

pub struct ContextEntry {
    key: string,
    value: Value,
}

pub struct ValidationArguments {
    value: Value = Value.undef(),
    constraints: []const Value = [],
    targetName: string = "",
    object: Value = Value.undef(),
    property: string = "",
}

pub type ValidatorConstraintFn = fn (value: Value, args: ValidationArguments) bool;
pub type DefaultMessageFn = fn (allocator: std.mem.Allocator, args: ValidationArguments) string ! anyerror;
pub type MessageBuilderFn = fn (allocator: std.mem.Allocator, each_prefix: string, args: ValidationArguments) string ! anyerror;
pub type ConditionalFn = fn (object: Value, value: Value) bool;

pub struct ValidationOptions {
    each: bool = false,
    message: string? = null,
    message_fn: DefaultMessageFn? = null,
    groups: []const string = [],
    always: bool? = null,
    context: []const ContextEntry = [],
}

pub struct ValidatorOptions {
    enableDebugMessages: bool = false,
    skipUndefinedProperties: bool = false,
    skipNullProperties: bool = false,
    skipMissingProperties: bool = false,
    whitelist: bool = false,
    forbidNonWhitelisted: bool = false,
    groups: []const string = [],
    always: bool = false,
    strictGroups: bool = false,
    dismissDefaultMessages: bool = false,
    validationErrorTarget: bool = true,
    validationErrorValue: bool = true,
    forbidUnknownValues: bool = true,
    stopAtFirstError: bool = false,
}

pub struct ValidatorConstraintInterface {
    name: string = "",
    async_flag: bool = false,
    validate_fn: ValidatorConstraintFn,
    default_message_fn: DefaultMessageFn? = null,
    default_message: string = "",

    fn validate(value: Value, args: ValidationArguments): bool {
        return _.validate_fn(value, args);
    }

    fn defaultMessage(allocator: std.mem.Allocator, args: ValidationArguments): string ! anyerror {
        if (f := _.default_message_fn) {
            return try f(allocator, args);
        }
        return try unsafe { allocator.dupe(u8, _.default_message) };
    }
}

pub struct ConstraintMetadata {
    target: string,
    name: string,
    async_flag: bool = false,
    instance: ValidatorConstraintInterface,
}

pub struct ValidationMetadataArgs {
    type_name: string,
    target: string,
    propertyName: string,
    constraintCls: string = "",
    constraints: []const Value = [],
    validationOptions: ValidationOptions = ValidationOptions{},
    validateIf: ConditionalFn? = null,
}

pub struct ValidationMetadata {
    type_name: string,
    target: string,
    propertyName: string,
    constraintCls: string = "",
    constraints: []const Value = [],
    message: string? = null,
    message_fn: DefaultMessageFn? = null,
    groups: []const string = [],
    always: bool? = null,
    each: bool = false,
    context: []const ContextEntry = [],
    validateIf: ConditionalFn? = null,

    static fn fromArgs(args: ValidationMetadataArgs): ValidationMetadata {
        return ValidationMetadata{
            type_name: args.type_name,
            target: args.target,
            propertyName: args.propertyName,
            constraintCls: args.constraintCls,
            constraints: args.constraints,
            message: args.validationOptions.message,
            message_fn: args.validationOptions.message_fn,
            groups: args.validationOptions.groups,
            always: args.validationOptions.always,
            each: args.validationOptions.each,
            context: args.validationOptions.context,
            validateIf: args.validateIf,
        };
    }
}

pub struct ValidationSchemaRule {
    type_name: string,
    constraintCls: string = "",
    constraints: []const Value = [],
    options: ValidationOptions = ValidationOptions{},
}

pub struct ValidationSchemaProperty {
    property: string,
    rules: []const ValidationSchemaRule,
}

pub struct ValidationSchema {
    name: string,
    properties: []const ValidationSchemaProperty,
}

pub struct ValidationSchemaToMetadataTransformer {
    static fn transform(allocator: std.mem.Allocator, schema: ValidationSchema): ([]ValidationMetadata)! {
        let out = std.ArrayList(ValidationMetadata).empty;
        for (prop of schema.properties) {
            for (rule of prop.rules) {
                let cls_name = if (rule.constraintCls.len > 0) rule.constraintCls else rule.type_name;
                let meta_type = if (ValidationTypes.isValid(rule.type_name)) rule.type_name else ValidationTypes.CUSTOM_VALIDATION;
                let args = ValidationMetadataArgs{
                    type_name: meta_type,
                    target: schema.name,
                    propertyName: prop.property,
                    constraintCls: cls_name,
                    constraints: rule.constraints,
                    validationOptions: rule.options,
                };
                try out.append(allocator, ValidationMetadata.fromArgs(args));
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct PropertyMetadataGroup {
    propertyName: string,
    metadatas: []const ValidationMetadata,
}

pub struct InheritanceEdge {
    child: string,
    parent: string,
}

pub struct MetadataStorage {
    validationMetadatas: std.ArrayList(ValidationMetadata) = std.ArrayList(ValidationMetadata).empty,
    constraintMetadatas: std.ArrayList(ConstraintMetadata) = std.ArrayList(ConstraintMetadata).empty,
    inheritanceEdges: std.ArrayList(InheritanceEdge) = std.ArrayList(InheritanceEdge).empty,

    fn hasValidationMetaData(): bool {
        return _.validationMetadatas.items.len > 0;
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        _.validationMetadatas.clearRetainingCapacity();
        _.constraintMetadatas.clearRetainingCapacity();
        _.inheritanceEdges.clearRetainingCapacity();
        * = allocator;
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.validationMetadatas.deinit(allocator);
        _.constraintMetadatas.deinit(allocator);
        _.inheritanceEdges.deinit(allocator);
    }

    fn registerInheritance(*_, allocator: std.mem.Allocator, child: string, parent: string)! {
        for (edge of _.inheritanceEdges.items) {
            if (strEq(edge.child, child) && strEq(edge.parent, parent)) return;
        }
        try _.inheritanceEdges.append(allocator, InheritanceEdge{ child: child, parent: parent });
    }

    fn isDescendantOf(child: string, ancestor: string): bool {
        if (strEq(child, ancestor)) return false;
        let current = child;
        let depth: usize = 0;
        while (depth < 32) : (depth += 1) {
            let found_parent: string? = null;
            for (edge of _.inheritanceEdges.items) {
                if (strEq(edge.child, current)) {
                    found_parent = edge.parent;
                    break;
                }
            }
            if (p := found_parent) {
                if (strEq(p, ancestor)) return true;
                current = p;
            } else {
                return false;
            }
        }
        return false;
    }

    fn addValidationSchema(*_, allocator: std.mem.Allocator, schema: ValidationSchema)! {
        let metas = try ValidationSchemaToMetadataTransformer.transform(allocator, schema);
        for (m of metas) {
            try _.addValidationMetadata(allocator, m);
        }
    }

    fn addValidationMetadata(*_, allocator: std.mem.Allocator, metadata: ValidationMetadata)! {
        try _.validationMetadatas.append(allocator, metadata);
    }

    fn addConstraintMetadata(*_, allocator: std.mem.Allocator, metadata: ConstraintMetadata)! {
        for (existing of _.constraintMetadatas.items) {
            if (strEq(existing.target, metadata.target) && strEq(existing.name, metadata.name)) {
                return;
            }
        }
        try _.constraintMetadatas.append(allocator, metadata);
    }

    fn groupByPropertyName(allocator: std.mem.Allocator, metadatas: []const ValidationMetadata): ([]PropertyMetadataGroup)! {
        let names = ManagedVec<string>.init(allocator);
        for (m of metadatas) {
            let exists = false;
            for (n of names.items) {
                if (strEq(n, m.propertyName)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try names.push(m.propertyName);
            }
        }
        let groups = try unsafe { allocator.alloc(PropertyMetadataGroup, names.items.len) };
        let i: usize = 0;
        while (i < names.items.len) : (i += 1) {
            let prop_name = names.items[i];
            let list = std.ArrayList(ValidationMetadata).empty;
            for (m of metadatas) {
                if (strEq(m.propertyName, prop_name)) {
                    try list.append(allocator, m);
                }
            }
            groups[i] = PropertyMetadataGroup{
                propertyName: prop_name,
                metadatas: try list.toOwnedSlice(allocator),
            };
        }
        return groups;
    }

    fn getTargetValidationMetadatas(
        allocator: std.mem.Allocator,
        targetConstructor: string,
        targetSchema: string?,
        always: bool,
        strictGroups: bool,
        groups: []const string,
    ): ([]ValidationMetadata)! {
        let original = ManagedVec<ValidationMetadata>.init(allocator);
        for (m of _.validationMetadatas.items) {
            let match_target = strEq(m.target, targetConstructor);
            let match_schema = false;
            if (ts := targetSchema) {
                match_schema = strEq(m.target, ts);
            }
            if (!match_target && !match_schema) continue;
            if (shouldIncludeMetadata(m, always, strictGroups, groups)) {
                try original.push(m);
            }
        }

        let inherited = ManagedVec<ValidationMetadata>.init(allocator);
        if (targetConstructor.len > 0) {
            for (m of _.validationMetadatas.items) {
                if (strEq(m.target, targetConstructor)) continue;
                if (!_.isDescendantOf(targetConstructor, m.target)) continue;
                if (!shouldIncludeMetadata(m, always, strictGroups, groups)) continue;
                let overridden = false;
                for (orig of original.items) {
                    if (strEq(orig.propertyName, m.propertyName) &&
                        strEq(orig.type_name, m.type_name) &&
                        strEq(orig.constraintCls, m.constraintCls))
                    {
                        overridden = true;
                        break;
                    }
                }
                if (!overridden) {
                    try inherited.push(m);
                }
            }
        }

        let total = original.items.len + inherited.items.len;
        let out = try unsafe { allocator.alloc(ValidationMetadata, total) };
        let idx: usize = 0;
        for (m of original.items) {
            out[idx] = m;
            idx += 1;
        }
        for (m of inherited.items) {
            out[idx] = m;
            idx += 1;
        }
        return out;
    }

    fn getTargetValidatorConstraints(allocator: std.mem.Allocator, target: string): ([]ConstraintMetadata)! {
        let out = std.ArrayList(ConstraintMetadata).empty;
        for (c of _.constraintMetadatas.items) {
            if (strEq(c.target, target) || strEq(c.name, target)) {
                try out.append(allocator, c);
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn shouldIncludeMetadata(m: ValidationMetadata, always: bool, strictGroups: bool, groups: []const string): bool {
    let include_always = always;
    if (ma := m.always) {
        include_always = ma;
    } else if (m.groups.len > 0) {
        include_always = false;
    }
    if (include_always) return true;

    if (strictGroups && groups.len == 0 && m.groups.len > 0) {
        return false;
    }
    if (groups.len > 0) {
        for (mg of m.groups) {
            for (g of groups) {
                if (strEq(mg, g)) return true;
            }
        }
        return false;
    }
    return true;
}

let g_metadata_storage: MetadataStorage = MetadataStorage{};

pub fn getMetadataStorage(): *MetadataStorage {
    return *g_metadata_storage;
}

pub fn resetMetadataStorage(allocator: std.mem.Allocator) {
    g_metadata_storage.clear(allocator);
}

pub struct ValidationDecoratorOptions {
    target: string,
    propertyName: string,
    name: string = "",
    options: ValidationOptions = ValidationOptions{},
    constraints: []const Value = [],
    validator: ValidatorConstraintInterface,
    async_flag: bool = false,
}

pub fn registerDecorator(allocator: std.mem.Allocator, opts: ValidationDecoratorOptions)! {
    let storage = getMetadataStorage();
    let cname = if (opts.name.len > 0) opts.name else opts.validator.name;
    let constraint_meta = ConstraintMetadata{
        target: cname,
        name: cname,
        async_flag: opts.async_flag || opts.validator.async_flag,
        instance: opts.validator,
    };
    try storage.addConstraintMetadata(allocator, constraint_meta);

    let meta_args = ValidationMetadataArgs{
        type_name: ValidationTypes.CUSTOM_VALIDATION,
        target: opts.target,
        propertyName: opts.propertyName,
        constraintCls: cname,
        constraints: opts.constraints,
        validationOptions: opts.options,
    };
    try storage.addValidationMetadata(allocator, ValidationMetadata.fromArgs(meta_args));
}

pub struct ValidateByOptions {
    name: string,
    constraints: []const Value = [],
    validator: ValidatorConstraintInterface,
    async_flag: bool = false,
}

pub fn ValidateBy(
    allocator: std.mem.Allocator,
    target: string,
    propertyName: string,
    options: ValidateByOptions,
    validationOptions: ValidationOptions,
)! {
    try registerDecorator(allocator, ValidationDecoratorOptions{
        target: target,
        propertyName: propertyName,
        name: options.name,
        options: validationOptions,
        constraints: options.constraints,
        validator: options.validator,
        async_flag: options.async_flag,
    });
}

pub fn ValidatorConstraint(
    allocator: std.mem.Allocator,
    name: string,
    async_flag: bool,
    validate_fn: ValidatorConstraintFn,
    default_message_fn: DefaultMessageFn?,
)! {
    let storage = getMetadataStorage();
    let iface = ValidatorConstraintInterface{
        name: name,
        async_flag: async_flag,
        validate_fn: validate_fn,
        default_message_fn: default_message_fn,
    };
    try storage.addConstraintMetadata(allocator, ConstraintMetadata{
        target: name,
        name: name,
        async_flag: async_flag,
        instance: iface,
    });
}

pub fn registerRule(
    allocator: std.mem.Allocator,
    target: string,
    property: string,
    name: string,
    validate_fn: ValidatorConstraintFn,
    default_message: string,
    constraints: []const Value,
    opts: ValidationOptions,
)! {
    try ValidateBy(allocator, target, property, ValidateByOptions{
        name: name,
        constraints: constraints,
        validator: ValidatorConstraintInterface{
            name: name,
            validate_fn: validate_fn,
            default_message: default_message,
        },
    }, opts);
}

pub fn buildMessageText(allocator: std.mem.Allocator, template: string, each: bool): string! {
    let prefix = if (each) "each value in " else "";
    return try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, template });
}

pub fn constraintToString(allocator: std.mem.Allocator, constraint: Value): string! {
    return try constraint.toString(allocator);
}

pub struct ValidationUtils {
    static fn replaceAll(allocator: std.mem.Allocator, input: string, needle: string, replacement: string): string! {
        if (needle.len == 0) return try unsafe { allocator.dupe(u8, input) };
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < input.len) {
            if (i + needle.len <= input.len && strEq(input[i .. i + needle.len], needle)) {
                try out.appendSlice(replacement);
                i += needle.len;
            } else {
                try out.appendByte(input[i]);
                i += 1;
            }
        }
        return try out.toOwnedSlice();
    }

    static fn replaceMessageSpecialTokens(
        allocator: std.mem.Allocator,
        message: string?,
        message_fn: DefaultMessageFn?,
        args: ValidationArguments,
    ): string! {
        let msg: string = "";
        if (mf := message_fn) {
            msg = try mf(allocator, args);
        } else if (m := message) {
            msg = try unsafe { allocator.dupe(u8, m) };
        } else {
            return try unsafe { allocator.dupe(u8, "") };
        }

        if (msg.len == 0) return msg;

        let idx: usize = 0;
        while (idx < args.constraints.len) : (idx += 1) {
            let token = try std.fmt.allocPrint(allocator, "$constraint{d}", .{idx + 1});
            let cstr = try constraintToString(allocator, args.constraints[idx]);
            msg = try ValidationUtils.replaceAll(allocator, msg, token, cstr);
        }

        if (args.value.kind == .String || args.value.kind == .Boolean || args.value.kind == .Number) {
            let vstr = try args.value.toString(allocator);
            msg = try ValidationUtils.replaceAll(allocator, msg, "$value", vstr);
        }

        msg = try ValidationUtils.replaceAll(allocator, msg, "$property", args.property);
        msg = try ValidationUtils.replaceAll(allocator, msg, "$target", args.targetName);
        return msg;
    }
}
