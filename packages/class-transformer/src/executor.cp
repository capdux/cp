// class-transformer/src/executor.cp — TransformOperationExecutor: strategy, groups, version, rename, @Type & @Transform
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";
import {
    TransformationType,
    ExclusionStrategy,
    ClassTransformOptions,
    Value,
} from "./types.cp";
import { MetadataStorage, matchesDirection } from "./metadata.cp";

pub fn checkVersion(since: f64?, until: f64?, version: f64?): bool {
    const v = version orelse return true;
    if (s := since) {
        if (v < s) return false;
    }
    if (u := until) {
        if (v >= u) return false;
    }
    return true;
}

pub fn checkGroups(meta_groups: []const []const u8, option_groups: []const []const u8): bool {
    if (meta_groups.len == 0) return true;
    if (option_groups.len == 0) return false;
    for (mg of meta_groups) {
        for (og of option_groups) {
            if (strEq(mg, og)) return true;
        }
    }
    return false;
}

pub fn hasExcludedPrefix(key: []const u8, prefixes: []const []const u8): bool {
    for (p of prefixes) {
        if (p.len > 0 && key.len >= p.len && strEq(key[0..p.len], p)) return true;
    }
    return false;
}

fn implicitConvert(allocator: std.mem.Allocator, val: *const Value, target_type: []const u8): !Value {
    if (eqIgnoreCase(target_type, "string")) {
        return switch (val.kind) {
            .String => try val.clone(allocator),
            .Int => {
                let buf: [32]u8 = undefined;
                const s = try std.fmt.bufPrint(&buf, "{d}", .{val.int_val});
                return try Value.stringVal(allocator, s);
            },
            .Float => {
                let buf: [64]u8 = undefined;
                const s = try std.fmt.bufPrint(&buf, "{d}", .{val.float_val});
                return try Value.stringVal(allocator, s);
            },
            .Bool => try Value.stringVal(allocator, if (val.bool_val) "true" else "false"),
            else => try val.clone(allocator),
        };
    }
    if (eqIgnoreCase(target_type, "number") || eqIgnoreCase(target_type, "int") || eqIgnoreCase(target_type, "i64")) {
        if (val.kind == .String) {
            if (iv := std.fmt.parseInt(i64, val.str_val, 10) catch null) return Value.intVal(iv);
            if (fv := std.fmt.parseFloat(f64, val.str_val) catch null) return Value.floatVal(fv);
        }
        if (val.kind == .Bool) return Value.intVal(if (val.bool_val) 1 else 0);
        return try val.clone(allocator);
    }
    if (eqIgnoreCase(target_type, "boolean") || eqIgnoreCase(target_type, "bool")) {
        if (val.kind == .String) {
            if (eqIgnoreCase(val.str_val, "true") || strEq(val.str_val, "1")) return Value.boolVal(true);
            if (eqIgnoreCase(val.str_val, "false") || strEq(val.str_val, "0") || val.str_val.len == 0) return Value.boolVal(false);
        }
        if (val.kind == .Int) return Value.boolVal(val.int_val != 0);
        return try val.clone(allocator);
    }
    return try val.clone(allocator);
}

fn isPrimitiveTypeName(t: []const u8): bool {
    return eqIgnoreCase(t, "string") || eqIgnoreCase(t, "number") ||
        eqIgnoreCase(t, "int") || eqIgnoreCase(t, "i64") ||
        eqIgnoreCase(t, "boolean") || eqIgnoreCase(t, "bool");
}

pub struct TransformOperationExecutor {
    pub transformation_type: TransformationType,
    pub options: ClassTransformOptions,
    pub storage: *const MetadataStorage,

    pub static fn init(
        transformation_type: TransformationType,
        options: ClassTransformOptions,
        storage: *const MetadataStorage,
    ): TransformOperationExecutor {
        return TransformOperationExecutor{
            transformation_type: transformation_type,
            options: options,
            storage: storage,
        };
    }

    pub fn transform(
        allocator: std.mem.Allocator,
        source: (*const Value)?,
        value: *const Value,
        target_class: ([]const u8)?,
        level: usize,
    ): !Value {
        if (_.options.enable_circular_check && level > 64) {
            return error.CircularReference;
        }

        if (value.kind == .Array) {
            let out = Value.arrayVal();
            errdefer out.deinit(allocator);
            for (item of value.array_items.items) {
                const sub = try _.transform(allocator, null, &item, target_class, level + 1);
                try out.array_items.append(allocator, sub);
            }
            return out;
        }

        if (value.kind != .Object) {
            return try value.clone(allocator);
        }

        const effective_cls: ([]const u8)? = target_class orelse value.class_name;
        const out_cls: ([]const u8)? = if (_.transformation_type == .CLASS_TO_PLAIN) null else effective_cls;

        let result: Value = undefined;
        if (src := source) {
            result = try src.clone(allocator);
        } else {
            result = try Value.objectVal(allocator, out_cls);
        }
        errdefer result.deinit(allocator);

        if (effective_cls == null || _.options.ignore_decorators) {
            for (p of value.object_props.items) {
                if (hasExcludedPrefix(p.key, _.options.exclude_prefixes)) continue;
                const sub = try _.transform(allocator, null, &p.value, null, level + 1);
                try result.setProp(allocator, p.key, sub);
            }
            return result;
        }

        const cls = effective_cls.?;
        let strategy: ExclusionStrategy = .exposeAll;
        if (s := _.options.strategy) {
            strategy = s;
        } else if (cs := _.storage.getStrategy(cls)) {
            strategy = cs;
        }

        for (p of value.object_props.items) {
            const raw_key = p.key;
            if (hasExcludedPrefix(raw_key, _.options.exclude_prefixes)) continue;

            // Resolve property name <-> custom exposed name
            let prop_name: []const u8 = raw_key;
            let dest_key: []const u8 = raw_key;

            if (_.transformation_type == .PLAIN_TO_CLASS) {
                if (ex_by_name := _.storage.findExposeMetadataByCustomName(cls, raw_key)) {
                    if (pn := ex_by_name.property_name) {
                        prop_name = pn;
                        dest_key = pn;
                    }
                }
            }

            const expose_meta = _.storage.findExposeMetadata(cls, prop_name);
            const exclude_meta = _.storage.findExcludeMetadata(cls, prop_name);

            if (_.transformation_type == .CLASS_TO_PLAIN) {
                if (em := expose_meta) {
                    if (custom := em.options.name) dest_key = custom;
                }
            }

            // Exclusion / Strategy / Extraneous checks
            if (exm := exclude_meta) {
                if (matchesDirection(exm.options.to_class_only, exm.options.to_plain_only, _.transformation_type)) {
                    continue;
                }
            }

            if (strategy == .excludeAll && expose_meta == null) {
                continue;
            }

            if (_.options.exclude_extraneous_values && !_.storage.isPropertyKnown(cls, prop_name)) {
                continue;
            }

            if (em := expose_meta) {
                if (!matchesDirection(em.options.to_class_only, em.options.to_plain_only, _.transformation_type)) {
                    if (strategy == .excludeAll) continue;
                }
                if (!checkVersion(em.options.since, em.options.until, _.options.version)) continue;
                if (!checkGroups(em.options.groups, _.options.groups)) continue;
            }

            // Determine nested target type or implicit conversion
            let transformed_val: Value = undefined;
            if (tm := _.storage.findTypeMetadata(cls, prop_name)) {
                if (isPrimitiveTypeName(tm.options.target_type)) {
                    if (_.options.enable_implicit_conversion) {
                        transformed_val = try implicitConvert(allocator, &p.value, tm.options.target_type);
                    } else {
                        transformed_val = try p.value.clone(allocator);
                    }
                } else {
                    let sub_cls = tm.options.target_type;
                    let drop_disc_prop: ([]const u8)? = null;
                    if (disc := tm.options.discriminator) {
                        if (p.value.kind == .Object) {
                            let mut_v = p.value;
                            if (dv := mut_v.getProp(disc.property)) {
                                if (dv.kind == .String) {
                                    for (st of disc.sub_types) {
                                        if (strEq(st.name, dv.str_val)) {
                                            sub_cls = st.value;
                                            break;
                                        }
                                    }
                                }
                            }
                            if (!disc.keep_discriminator_property) {
                                drop_disc_prop = disc.property;
                            }
                        }
                    }
                    transformed_val = try _.transform(allocator, null, &p.value, sub_cls, level + 1);
                    if (dp := drop_disc_prop) {
                        if (transformed_val.kind == .Object) {
                            let idx: usize = 0;
                            while (idx < transformed_val.object_props.items.len) {
                                if (strEq(transformed_val.object_props.items[idx].key, dp)) {
                                    unsafe { allocator.free(transformed_val.object_props.items[idx].key); }
                                    transformed_val.object_props.items[idx].value.deinit(allocator);
                                    * = transformed_val.object_props.orderedRemove(idx);
                                    break;
                                }
                                idx += 1;
                            }
                        }
                    }
                }
            } else {
                transformed_val = try _.transform(allocator, null, &p.value, null, level + 1);
            }
            errdefer transformed_val.deinit(allocator);

            // Apply @Transform hooks
            let tfms = try _.storage.findTransformMetadatas(allocator, cls, prop_name, _.transformation_type);
            defer tfms.deinit(allocator);
            for (tf of tfms.items) {
                if (!checkVersion(tf.options.since, tf.options.until, _.options.version)) continue;
                if (!checkGroups(tf.options.groups, _.options.groups)) continue;
                const next_v = try tf.transform_fn(allocator, &transformed_val, prop_name, _.transformation_type);
                transformed_val.deinit(allocator);
                transformed_val = next_v;
            }

            try result.setProp(allocator, dest_key, transformed_val);
        }

        return result;
    }
}
