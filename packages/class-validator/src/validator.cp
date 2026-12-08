// ValidationError, ValidationExecutor, Validator, container, and top-level validate APIs.
import { isDigit, strEq } from "cap:ascii";
import { Value, convertToArray } from "./value.cp";
import {
    ValidationTypes,
    ContextEntry,
    ValidationArguments,
    DefaultMessageFn,
    ValidatorOptions,
    ConstraintMetadata,
    ValidationMetadata,
    PropertyMetadataGroup,
    ValidationSchema,
    MetadataStorage,
    getMetadataStorage,
    ValidationUtils,
} from "./metadata.cp";
const std = @import("std");

pub struct ConstraintEntry {
    key: string,
    message: string,
}

pub struct ContextMapEntry {
    constraint_key: string,
    entries: []const ContextEntry,
}

pub struct ValidationError {
    target_name: string = "",
    target: Value? = null,
    property: string = "",
    value: Value? = null,
    constraints: []const ConstraintEntry = [],
    children: []const ValidationError = [],
    contexts: []const ContextMapEntry = [],

    fn hasConstraint(key: string): bool {
        for (c of _.constraints) {
            if (strEq(c.key, key)) return true;
        }
        return false;
    }

    fn getConstraint(key: string): string? {
        for (c of _.constraints) {
            if (strEq(c.key, key)) return c.message;
        }
        return null;
    }

    fn getContext(constraint_key: string): ([]const ContextEntry)? {
        for (ctx of _.contexts) {
            if (strEq(ctx.constraint_key, constraint_key)) return ctx.entries;
        }
        return null;
    }

    fn toString(
        allocator: std.mem.Allocator,
        shouldDecorate: bool,
        hasParent: bool,
        parentPath: string,
        showConstraintMessages: bool,
    ): string! {
        let bold_start = if (shouldDecorate) "\x1b[1m" else "";
        let bold_end = if (shouldDecorate) "\x1b[22m" else "";

        let c_buf = std.ArrayList(u8).empty;
        let ci: usize = 0;
        while (ci < _.constraints.len) : (ci += 1) {
            if (ci > 0) try c_buf.appendSlice(allocator, ", ");
            if (showConstraintMessages) {
                try c_buf.appendSlice(allocator, _.constraints[ci].message);
            } else {
                try c_buf.appendSlice(allocator, _.constraints[ci].key);
            }
        }
        let constraints_str = try c_buf.toOwnedSlice(allocator);

        let out = std.ArrayList(u8).empty;
        if (!hasParent) {
            let tname = if (_.target_name.len > 0) _.target_name else "an object";
            let hdr = try std.fmt.allocPrint(
                allocator,
                "An instance of {s}{s}{s} has failed the validation:\n",
                .{ bold_start, tname, bold_end },
            );
            try out.appendSlice(allocator, hdr);
            if (_.constraints.len > 0) {
                let line = try std.fmt.allocPrint(
                    allocator,
                    " - property {s}{s}{s}{s} has failed the following constraints: {s}{s}{s} \n",
                    .{ bold_start, parentPath, _.property, bold_end, bold_start, constraints_str, bold_end },
                );
                try out.appendSlice(allocator, line);
            }
            for (child of _.children) {
                let cs = try child.toString(allocator, shouldDecorate, true, _.property, showConstraintMessages);
                try out.appendSlice(allocator, cs);
            }
            return try out.toOwnedSlice(allocator);
        }

        let formatted_prop: string = "";
        if (isNonNegativeIntStr(_.property)) {
            formatted_prop = try std.fmt.allocPrint(allocator, "[{s}]", .{_.property});
        } else if (parentPath.len > 0) {
            formatted_prop = try std.fmt.allocPrint(allocator, ".{s}", .{_.property});
        } else {
            formatted_prop = try allocator.dupe(u8, _.property);
        }

        if (_.constraints.len > 0) {
            let line = try std.fmt.allocPrint(
                allocator,
                " - property {s}{s}{s}{s} has failed the following constraints: {s}{s}{s} \n",
                .{ bold_start, parentPath, formatted_prop, bold_end, bold_start, constraints_str, bold_end },
            );
            try out.appendSlice(allocator, line);
            return try out.toOwnedSlice(allocator);
        }

        let next_path = try std.fmt.allocPrint(allocator, "{s}{s}", .{ parentPath, formatted_prop });
        for (child of _.children) {
            let cs = try child.toString(allocator, shouldDecorate, true, next_path, showConstraintMessages);
            try out.appendSlice(allocator, cs);
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn isNonNegativeIntStr(s: string): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (!isDigit(c)) return false;
    }
    return true;
}

struct MutableError {
    target_name: string = "",
    target: Value? = null,
    property: string = "",
    value: Value? = null,
    constraints: std.ArrayList(ConstraintEntry) = std.ArrayList(ConstraintEntry).empty,
    children: std.ArrayList(MutableError) = std.ArrayList(MutableError).empty,
    contexts: std.ArrayList(ContextMapEntry) = std.ArrayList(ContextMapEntry).empty,

    fn setConstraint(*_, allocator: std.mem.Allocator, key: string, message: string)! {
        let i: usize = 0;
        while (i < _.constraints.items.len) : (i += 1) {
            if (strEq(_.constraints.items[i].key, key)) {
                _.constraints.items[i].message = message;
                return;
            }
        }
        try _.constraints.append(allocator, ConstraintEntry{ key: key, message: message });
    }

    fn hasConstraint(key: string): bool {
        for (c of _.constraints.items) {
            if (strEq(c.key, key)) return true;
        }
        return false;
    }

    fn mergeContext(*_, allocator: std.mem.Allocator, constraint_key: string, entries: []const ContextEntry)! {
        if (entries.len == 0) return;
        let i: usize = 0;
        while (i < _.contexts.items.len) : (i += 1) {
            if (strEq(_.contexts.items[i].constraint_key, constraint_key)) {
                let merged = std.ArrayList(ContextEntry).empty;
                for (old_e of _.contexts.items[i].entries) {
                    try merged.append(allocator, old_e);
                }
                for (new_e of entries) {
                    let updated = false;
                    let j: usize = 0;
                    while (j < merged.items.len) : (j += 1) {
                        if (strEq(merged.items[j].key, new_e.key)) {
                            merged.items[j].value = new_e.value;
                            updated = true;
                            break;
                        }
                    }
                    if (!updated) {
                        try merged.append(allocator, new_e);
                    }
                }
                _.contexts.items[i].entries = try merged.toOwnedSlice(allocator);
                return;
            }
        }
        try _.contexts.append(allocator, ContextMapEntry{
            constraint_key: constraint_key,
            entries: entries,
        });
    }
}

pub struct ValidationExecutor {
    options: ValidatorOptions = ValidatorOptions{},
    ignoreAsyncValidations: bool = false,

    static fn init(options: ValidatorOptions): ValidationExecutor {
        return ValidationExecutor{
            options: options,
            ignoreAsyncValidations: false,
        };
    }

    fn execute(
        allocator: std.mem.Allocator,
        storage: *MetadataStorage,
        object: Value,
        targetSchema: string?,
        errors: *std.ArrayList(MutableError),
    )! {
        let target_name = object.getTypeName();
        let target_metas = try storage.getTargetValidationMetadatas(
            allocator,
            target_name,
            targetSchema,
            _.options.always,
            _.options.strictGroups,
            _.options.groups,
        );
        let grouped = try storage.groupByPropertyName(allocator, target_metas);

        if (_.options.forbidUnknownValues && target_metas.len == 0) {
            let err_item = MutableError{
                target_name: target_name,
                target: if (_.options.validationErrorTarget) object else null,
                property: "",
                value: null,
            };
            try err_item.setConstraint(
                allocator,
                "unknownValue",
                "an unknown value was passed to the validate function",
            );
            try errors.append(allocator, err_item);
            return;
        }

        if (_.options.whitelist) {
            try _.whitelist(allocator, object, grouped, errors);
        }

        for (grp of grouped) {
            let prop_name = grp.propertyName;
            let value = object.getFieldOrUndefined(prop_name);

            let defined_metas = std.ArrayList(ValidationMetadata).empty;
            let other_metas = std.ArrayList(ValidationMetadata).empty;
            for (m of grp.metadatas) {
                if (strEq(m.type_name, ValidationTypes.IS_DEFINED)) {
                    try defined_metas.append(allocator, m);
                } else if (!strEq(m.type_name, ValidationTypes.WHITELIST)) {
                    try other_metas.append(allocator, m);
                }
            }

            try _.performValidations(
                allocator,
                storage,
                object,
                value,
                prop_name,
                defined_metas.items,
                other_metas.items,
                errors,
            );
        }
    }

    fn whitelist(
        allocator: std.mem.Allocator,
        object: Value,
        grouped: []const PropertyMetadataGroup,
        errors: *std.ArrayList(MutableError),
    )! {
        if (object.kind != .Object) return;
        for (entry of object.obj_val) {
            let allowed = false;
            for (grp of grouped) {
                if (strEq(grp.propertyName, entry.key) && grp.metadatas.len > 0) {
                    allowed = true;
                    break;
                }
            }
            if (!allowed && _.options.forbidNonWhitelisted) {
                let err_item = _.generateValidationError(object, entry.value, entry.key);
                let msg = try std.fmt.allocPrint(allocator, "property {s} should not exist", .{entry.key});
                try err_item.setConstraint(allocator, ValidationTypes.WHITELIST, msg);
                try errors.append(allocator, err_item);
            }
        }
    }

    fn performValidations(
        allocator: std.mem.Allocator,
        storage: *MetadataStorage,
        object: Value,
        value: Value,
        propertyName: string,
        definedMetadatas: []const ValidationMetadata,
        metadatas: []const ValidationMetadata,
        errors: *std.ArrayList(MutableError),
    )! {
        let custom_metas = std.ArrayList(ValidationMetadata).empty;
        let nested_metas = std.ArrayList(ValidationMetadata).empty;
        let cond_metas = std.ArrayList(ValidationMetadata).empty;
        for (m of metadatas) {
            if (strEq(m.type_name, ValidationTypes.CUSTOM_VALIDATION)) {
                try custom_metas.append(allocator, m);
            } else if (strEq(m.type_name, ValidationTypes.NESTED_VALIDATION)) {
                try nested_metas.append(allocator, m);
            } else if (strEq(m.type_name, ValidationTypes.CONDITIONAL_VALIDATION)) {
                try cond_metas.append(allocator, m);
            }
        }

        let err_item = _.generateValidationError(object, value, propertyName);

        let can_validate = _.conditionalValidations(object, value, cond_metas.items);
        if (!can_validate) {
            return;
        }

        try _.customValidations(allocator, storage, object, value, definedMetadatas, *err_item);
        try _.mapContexts(allocator, storage, definedMetadatas, *err_item);

        if (value.isUndefined() && _.options.skipUndefinedProperties) {
            try errors.append(allocator, err_item);
            return;
        }
        if (value.isNull() && _.options.skipNullProperties) {
            try errors.append(allocator, err_item);
            return;
        }
        if (value.isNullOrUndefined() && _.options.skipMissingProperties) {
            try errors.append(allocator, err_item);
            return;
        }

        try _.customValidations(allocator, storage, object, value, custom_metas.items, *err_item);
        try _.nestedValidations(allocator, storage, value, nested_metas.items, *err_item);
        try _.mapContexts(allocator, storage, metadatas, *err_item);
        try _.mapContexts(allocator, storage, custom_metas.items, *err_item);

        try errors.append(allocator, err_item);
    }

    fn generateValidationError(object: Value, value: Value, propertyName: string): MutableError {
        return MutableError{
            target_name: object.getTypeName(),
            target: if (_.options.validationErrorTarget) object else null,
            property: propertyName,
            value: if (_.options.validationErrorValue) value else null,
        };
    }

    fn conditionalValidations(object: Value, value: Value, metadatas: []const ValidationMetadata): bool {
        for (m of metadatas) {
            if (cond := m.validateIf) {
                if (!cond(object, value)) return false;
            }
        }
        return true;
    }

    fn customValidations(
        allocator: std.mem.Allocator,
        storage: *MetadataStorage,
        object: Value,
        value: Value,
        metadatas: []const ValidationMetadata,
        err_item: *MutableError,
    )! {
        for (m of metadatas) {
            if (cond := m.validateIf) {
                if (!cond(object, value)) continue;
            }
            let constraints = try storage.getTargetValidatorConstraints(allocator, m.constraintCls);
            for (cm of constraints) {
                if (cm.async_flag && _.ignoreAsyncValidations) continue;
                if (_.options.stopAtFirstError && err_item.constraints.items.len > 0) continue;

                let args = ValidationArguments{
                    targetName: object.getTypeName(),
                    property: m.propertyName,
                    object: object,
                    value: value,
                    constraints: m.constraints,
                };

                if (!m.each || value.kind != .Array) {
                    let ok = cm.instance.validate(value, args);
                    if (!ok) {
                        let pair = try _.createValidationError(allocator, object, value, m, cm);
                        try err_item.setConstraint(allocator, pair.key, pair.message);
                    }
                    continue;
                }

                let arr = try convertToArray(allocator, value);
                let all_ok = true;
                for (sub of arr) {
                    if (!cm.instance.validate(sub, args)) {
                        all_ok = false;
                        break;
                    }
                }
                if (!all_ok) {
                    let pair = try _.createValidationError(allocator, object, value, m, cm);
                    try err_item.setConstraint(allocator, pair.key, pair.message);
                }
            }
        }
    }

    fn nestedValidations(
        allocator: std.mem.Allocator,
        storage: *MetadataStorage,
        value: Value,
        metadatas: []const ValidationMetadata,
        err_item: *MutableError,
    )! {
        if (value.isUndefined()) return;
        for (m of metadatas) {
            if (!strEq(m.type_name, ValidationTypes.NESTED_VALIDATION) &&
                !strEq(m.type_name, ValidationTypes.PROMISE_VALIDATION))
            {
                continue;
            }
            if (_.options.stopAtFirstError && err_item.constraints.items.len > 0) {
                continue;
            }
            if (value.kind == .Array) {
                let idx: usize = 0;
                while (idx < value.arr_val.len) : (idx += 1) {
                    let idx_str = try std.fmt.allocPrint(allocator, "{d}", .{idx});
                    let sub_list: [1]ValidationMetadata = [m];
                    try _.performValidations(
                        allocator,
                        storage,
                        value,
                        value.arr_val[idx],
                        idx_str,
                        [],
                        sub_list[0..1],
                        *err_item.children,
                    );
                }
            } else if (value.kind == .Object) {
                let target_schema: string? = if (value.type_name.len > 0) value.type_name else null;
                try _.execute(allocator, storage, value, target_schema, *err_item.children);
            } else {
                let pair = try _.createValidationError(allocator, value, value, m, null);
                try err_item.setConstraint(allocator, pair.key, pair.message);
            }
        }
    }

    fn mapContexts(
        allocator: std.mem.Allocator,
        storage: *MetadataStorage,
        metadatas: []const ValidationMetadata,
        err_item: *MutableError,
    )! {
        for (m of metadatas) {
            if (m.context.len == 0) continue;
            let cm_opt: ConstraintMetadata? = null;
            if (strEq(m.type_name, ValidationTypes.CUSTOM_VALIDATION) ||
                strEq(m.type_name, ValidationTypes.IS_DEFINED))
            {
                let list = try storage.getTargetValidatorConstraints(allocator, m.constraintCls);
                if (list.len > 0) {
                    cm_opt = list[0];
                }
            }
            let key = _.getConstraintType(m, cm_opt);
            if (err_item.hasConstraint(key)) {
                try err_item.mergeContext(allocator, key, m.context);
            }
        }
    }

    fn createValidationError(
        allocator: std.mem.Allocator,
        object: Value,
        value: Value,
        metadata: ValidationMetadata,
        customMeta: ConstraintMetadata?,
    ): ConstraintEntry! {
        let key = _.getConstraintType(metadata, customMeta);
        let args = ValidationArguments{
            targetName: object.getTypeName(),
            property: metadata.propertyName,
            object: object,
            value: value,
            constraints: metadata.constraints,
        };
        let msg: string? = metadata.message;
        let msg_fn: DefaultMessageFn? = metadata.message_fn;
        if (msg == null && msg_fn == null && !_.options.dismissDefaultMessages) {
            if (cm := customMeta) {
                if (cm.instance.default_message_fn != null) {
                    msg_fn = cm.instance.default_message_fn;
                } else if (cm.instance.default_message.len > 0) {
                    msg = cm.instance.default_message;
                }
            } else if (strEq(metadata.type_name, ValidationTypes.NESTED_VALIDATION)) {
                msg = "nested property $property must be either object or array";
            }
        }
        let resolved = try ValidationUtils.replaceMessageSpecialTokens(allocator, msg, msg_fn, args);
        return ConstraintEntry{ key: key, message: resolved };
    }

    fn getConstraintType(metadata: ValidationMetadata, customMeta: ConstraintMetadata?): string {
        if (cm := customMeta) {
            if (cm.name.len > 0) return cm.name;
        }
        return metadata.type_name;
    }

    fn stripEmptyErrors(allocator: std.mem.Allocator, raw: []const MutableError): ([]ValidationError)! {
        let out = std.ArrayList(ValidationError).empty;
        for (item of raw) {
            let stripped_children = try _.stripEmptyErrors(allocator, item.children.items);
            if (item.constraints.items.len == 0 && stripped_children.len == 0) {
                continue;
            }
            let ve = ValidationError{
                target_name: item.target_name,
                target: item.target,
                property: item.property,
                value: item.value,
                constraints: try allocator.dupe(ConstraintEntry, item.constraints.items),
                children: stripped_children,
                contexts: try allocator.dupe(ContextMapEntry, item.contexts.items),
            };
            try out.append(allocator, ve);
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct Validator {
    fn validate(
        allocator: std.mem.Allocator,
        object: Value,
        options: ValidatorOptions,
    ): ([]ValidationError)! {
        return try _.validateWithSchema(allocator, null, object, options);
    }

    fn validateWithSchema(
        allocator: std.mem.Allocator,
        schemaName: string?,
        object: Value,
        options: ValidatorOptions,
    ): ([]ValidationError)! {
        let storage = getMetadataStorage();
        let executor = ValidationExecutor.init(options);
        let raw_errors = std.ArrayList(MutableError).empty;
        try executor.execute(allocator, storage, object, schemaName, *raw_errors);
        return try executor.stripEmptyErrors(allocator, raw_errors.items);
    }

    fn validateSync(
        allocator: std.mem.Allocator,
        object: Value,
        options: ValidatorOptions,
    ): ([]ValidationError)! {
        return try _.validateSyncWithSchema(allocator, null, object, options);
    }

    fn validateSyncWithSchema(
        allocator: std.mem.Allocator,
        schemaName: string?,
        object: Value,
        options: ValidatorOptions,
    ): ([]ValidationError)! {
        let storage = getMetadataStorage();
        let executor = ValidationExecutor.init(options);
        executor.ignoreAsyncValidations = true;
        let raw_errors = std.ArrayList(MutableError).empty;
        try executor.execute(allocator, storage, object, schemaName, *raw_errors);
        return try executor.stripEmptyErrors(allocator, raw_errors.items);
    }

    fn validateOrReject(
        allocator: std.mem.Allocator,
        object: Value,
        options: ValidatorOptions,
    ): ([]ValidationError)! {
        let errs = try _.validate(allocator, object, options);
        if (errs.len > 0) return err.ValidationFailed;
        return errs;
    }
}

let g_default_validator: Validator = Validator{};

pub fn getValidator(): *Validator {
    return *g_default_validator;
}

pub fn validate(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ([]ValidationError)! {
    return try g_default_validator.validate(allocator, object, options);
}

pub fn validateSchema(
    allocator: std.mem.Allocator,
    schemaName: string,
    object: Value,
    options: ValidatorOptions,
): ([]ValidationError)! {
    return try g_default_validator.validateWithSchema(allocator, schemaName, object, options);
}

pub fn validateSync(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ([]ValidationError)! {
    return try g_default_validator.validateSync(allocator, object, options);
}

pub fn validateSyncSchema(
    allocator: std.mem.Allocator,
    schemaName: string,
    object: Value,
    options: ValidatorOptions,
): ([]ValidationError)! {
    return try g_default_validator.validateSyncWithSchema(allocator, schemaName, object, options);
}

pub fn validateOrReject(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ([]ValidationError)! {
    return try g_default_validator.validateOrReject(allocator, object, options);
}

pub fn registerSchema(allocator: std.mem.Allocator, schema: ValidationSchema)! {
    try getMetadataStorage().addValidationSchema(allocator, schema);
}
