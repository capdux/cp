// deepmerge-ts/src/fast.cp — Zero-metadata fast/unsafe deepmerge & deepmergeInto engines
const std = @import("std");
import {
    MergeValue,
    MergeError,
    ObjectType,
    getObjectType,
    getKeysOfObjects,
    emptyLike,
    cloneValue,
    deinitValue,
    valuesEqual,
} from "./value.cp";
import {
    MergeOptions,
    applyFilterValues,
    shouldFallbackToDefault,
} from "./meta.cp";
import {
    defaultMergeArrays,
    defaultMergeSets,
    defaultMergeOthers,
} from "./merge.cp";
import {
    defaultMergeArraysInto,
    defaultMergeSetsInto,
    defaultMergeOthersInto,
} from "./merge_into.cp";

fn mergeRecordsFastPair(alloc: std.mem.Allocator, first: *MergeValue, second: *MergeValue, opts: *const MergeOptions, depth: usize): anyerror!*MergeValue {
    let result = try MergeValue.makeRecord(alloc);
    for (i of 0..first.record_val.items.len) {
        const entry = first.record_val.items[i];
        if (sv := second.getProp(entry.key)) {
            const pair: [2]*MergeValue = [ entry.value, sv ];
            const merged = try mergeUnknownsFast(alloc, &pair, opts, depth + 1);
            if (merged.action == .skip) deinitValue(alloc, merged) else try result.setProp(alloc, entry.key, merged);
        } else {
            const single: [1]*MergeValue = [ entry.value ];
            const merged = try mergeUnknownsFast(alloc, &single, opts, depth + 1);
            if (merged.action == .skip) deinitValue(alloc, merged) else try result.setProp(alloc, entry.key, merged);
        }
    }
    for (i of 0..second.record_val.items.len) {
        const entry = second.record_val.items[i];
        if (first.getProp(entry.key) != null) continue;
        const single: [1]*MergeValue = [ entry.value ];
        const merged = try mergeUnknownsFast(alloc, &single, opts, depth + 1);
        if (merged.action == .skip) deinitValue(alloc, merged) else try result.setProp(alloc, entry.key, merged);
    }
    return result;
}

fn mergeRecordsFastGeneral(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, depth: usize): anyerror!*MergeValue {
    let result = try MergeValue.makeRecord(alloc);
    const keys = try getKeysOfObjects(alloc, values);
    defer alloc.free(keys);
    let prop_vals: std.ArrayList(*MergeValue) = .empty;
    defer prop_vals.deinit(alloc);

    for (ki of 0..keys.len) {
        const key = keys[ki];
        prop_vals.clearRetainingCapacity();
        for (vi of 0..values.len) {
            if (pv := values[vi].getProp(key)) try prop_vals.append(alloc, pv);
        }
        if (prop_vals.items.len == 0) continue;
        const merged = try mergeUnknownsFast(alloc, prop_vals.items, opts, depth + 1);
        if (merged.action == .skip) deinitValue(alloc, merged) else try result.setProp(alloc, key, merged);
    }
    return result;
}

fn mergeMapsFastDefault(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, depth: usize): anyerror!*MergeValue {
    let result = try MergeValue.makeMap(alloc);
    let all_keys: std.ArrayList(*MergeValue) = .empty;
    defer all_keys.deinit(alloc);
    for (vi of 0..values.len) {
        const m = values[vi];
        if (m.kind != .Map) continue;
        for (ei of 0..m.map_val.items.len) {
            const k = m.map_val.items[ei].key;
            let exists = false;
            for (ki of 0..all_keys.items.len) {
                if (valuesEqual(all_keys.items[ki], k)) { exists = true; break; }
            }
            if (!exists) try all_keys.append(alloc, k);
        }
    }
    let vals: std.ArrayList(*MergeValue) = .empty;
    defer vals.deinit(alloc);
    for (ki of 0..all_keys.items.len) {
        const k = all_keys.items[ki];
        vals.clearRetainingCapacity();
        for (vi of 0..values.len) {
            if (ev := values[vi].getMapEntry(k)) try vals.append(alloc, ev);
        }
        const mv = try mergeUnknownsFast(alloc, vals.items, opts, depth + 1);
        if (mv.action == .skip) deinitValue(alloc, mv) else try result.putMapEntry(alloc, try cloneValue(alloc, k), mv);
    }
    return result;
}

pub fn mergeUnknownsFast(alloc: std.mem.Allocator, raw_values: []const *MergeValue, opts: *const MergeOptions, depth: usize): anyerror!*MergeValue {
    if (depth > opts.max_depth) return MergeError.MaxDepthExceeded;
    const values = try applyFilterValues(alloc, opts, raw_values, null);
    defer alloc.free(values);
    if (values.len == 0) return MergeValue.makeUndefined(alloc);
    if (values.len == 1) return cloneValue(alloc, values[0]);

    const first_type = getObjectType(values[0]);
    if (first_type != .Not and first_type != .Other) {
        let all_same = true;
        for (i of 1..values.len) {
            if (getObjectType(values[i]) != first_type) { all_same = false; break; }
        }
        if (all_same) {
            switch (first_type) {
                .Record => {
                    if (opts.merge_records == .disable_merge) return defaultMergeOthers(alloc, values);
                    if (opts.merge_records == .custom) {
                        if (cf := opts.custom_merge_records) {
                            const r = try cf(alloc, values, opts, null);
                            if (!shouldFallbackToDefault(opts, r, true)) return r;
                            deinitValue(alloc, r);
                        }
                    }
                    if (values.len == 2) return mergeRecordsFastPair(alloc, values[0], values[1], opts, depth);
                    return mergeRecordsFastGeneral(alloc, values, opts, depth);
                },
                .Array => {
                    if (opts.merge_arrays == .disable_merge) return defaultMergeOthers(alloc, values);
                    if (opts.merge_arrays == .custom) {
                        if (cf := opts.custom_merge_arrays) {
                            const r = try cf(alloc, values, opts, null);
                            if (!shouldFallbackToDefault(opts, r, true)) return r;
                            deinitValue(alloc, r);
                        }
                    }
                    return defaultMergeArrays(alloc, values);
                },
                .Set => {
                    if (opts.merge_sets == .disable_merge) return defaultMergeOthers(alloc, values);
                    if (opts.merge_sets == .custom) {
                        if (cf := opts.custom_merge_sets) {
                            const r = try cf(alloc, values, opts, null);
                            if (!shouldFallbackToDefault(opts, r, true)) return r;
                            deinitValue(alloc, r);
                        }
                    }
                    return defaultMergeSets(alloc, values);
                },
                .Map => {
                    if (opts.merge_maps == .disable_merge) return defaultMergeOthers(alloc, values);
                    if (opts.merge_maps == .custom) {
                        if (cf := opts.custom_merge_maps) {
                            const r = try cf(alloc, values, opts, null);
                            if (!shouldFallbackToDefault(opts, r, true)) return r;
                            deinitValue(alloc, r);
                        }
                    }
                    return mergeMapsFastDefault(alloc, values, opts, depth);
                },
                else => {},
            }
        }
    }
    if (opts.merge_others == .custom) {
        if (cf := opts.custom_merge_others) {
            const r = try cf(alloc, values, opts, null);
            if (!shouldFallbackToDefault(opts, r, true)) return r;
            deinitValue(alloc, r);
        }
    }
    return defaultMergeOthers(alloc, values);
}

fn canMergeInPlaceFast(a: *const MergeValue, b: *const MergeValue): bool {
    const ta = getObjectType(a);
    const tb = getObjectType(b);
    return ta == tb and (ta == .Record or ta == .Array or ta == .Set or ta == .Map);
}

pub fn mergeUnknownsIntoFast(alloc: std.mem.Allocator, mut_target: *MergeValue, raw_values: []const *MergeValue, opts: *const MergeOptions, depth: usize): anyerror!void {
    if (depth > opts.max_depth) return MergeError.MaxDepthExceeded;
    const values = try applyFilterValues(alloc, opts, raw_values, null);
    defer alloc.free(values);
    if (values.len == 0) return;

    const target_type = getObjectType(mut_target);
    let all_same = (target_type != .Not and target_type != .Other);
    if (all_same) {
        for (i of 0..values.len) {
            if (getObjectType(values[i]) != target_type) { all_same = false; break; }
        }
    }
    if (all_same) {
        switch (target_type) {
            .Record => {
                if (opts.merge_records == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                for (vi of 0..values.len) {
                    const src = values[vi];
                    for (ei of 0..src.record_val.items.len) {
                        const entry = src.record_val.items[ei];
                        if (entry.value.kind == .Undefined and !opts.disable_filter_values) continue;
                        if (existing := mut_target.getProp(entry.key)) {
                            if (canMergeInPlaceFast(existing, entry.value)) {
                                const single: [1]*MergeValue = [ entry.value ];
                                try mergeUnknownsIntoFast(alloc, existing, &single, opts, depth + 1);
                            } else {
                                const cloned = try cloneValue(alloc, entry.value);
                                try mut_target.setProp(alloc, entry.key, cloned);
                                deinitValue(alloc, existing);
                            }
                        } else {
                            const fresh = try emptyLike(alloc, entry.value);
                            if (canMergeInPlaceFast(fresh, entry.value)) {
                                const single: [1]*MergeValue = [ entry.value ];
                                try mergeUnknownsIntoFast(alloc, fresh, &single, opts, depth + 1);
                            }
                            try mut_target.setProp(alloc, entry.key, fresh);
                        }
                    }
                }
                return;
            },
            .Array => {
                if (opts.merge_arrays == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeArraysInto(alloc, mut_target, values);
            },
            .Set => {
                if (opts.merge_sets == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeSetsInto(alloc, mut_target, values);
            },
            .Map => {
                if (opts.merge_maps == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                for (vi of 0..values.len) {
                    const m = values[vi];
                    if (m == mut_target) continue;
                    for (ei of 0..m.map_val.items.len) {
                        const entry = m.map_val.items[ei];
                        if (existing := mut_target.getMapEntry(entry.key)) {
                            if (canMergeInPlaceFast(existing, entry.value)) {
                                const single: [1]*MergeValue = [ entry.value ];
                                try mergeUnknownsIntoFast(alloc, existing, &single, opts, depth + 1);
                            } else {
                                const cloned = try cloneValue(alloc, entry.value);
                                try mut_target.putMapEntry(alloc, entry.key, cloned);
                                deinitValue(alloc, existing);
                            }
                        } else {
                            try mut_target.putMapEntry(alloc, try cloneValue(alloc, entry.key), try cloneValue(alloc, entry.value));
                        }
                    }
                }
                return;
            },
            else => {},
        }
    }
    return defaultMergeOthersInto(alloc, mut_target, values);
}

pub struct FastDeepmerger {
    options: MergeOptions,
    pub fn merge(alloc: std.mem.Allocator, objects: []const *MergeValue): anyerror!*MergeValue {
        const opts = _.options;
        return mergeUnknownsFast(alloc, objects, &opts, 0);
    }
}

pub struct FastDeepmergerInto {
    options: MergeOptions,
    pub fn mergeInto(alloc: std.mem.Allocator, mut_target: *MergeValue, objects: []const *MergeValue): anyerror!void {
        const opts = _.options;
        return mergeUnknownsIntoFast(alloc, mut_target, objects, &opts, 0);
    }
}

pub fn deepmergeFastUnsafeCustom(options: MergeOptions): FastDeepmerger {
    return FastDeepmerger { options: options };
}

pub fn deepmergeFastUnsafe(alloc: std.mem.Allocator, objects: []const *MergeValue): anyerror!*MergeValue {
    const opts = MergeOptions {};
    return mergeUnknownsFast(alloc, objects, &opts, 0);
}

pub fn deepmergeIntoFastUnsafeCustom(options: MergeOptions): FastDeepmergerInto {
    return FastDeepmergerInto { options: options };
}

pub fn deepmergeIntoFastUnsafe(alloc: std.mem.Allocator, mut_target: *MergeValue, objects: []const *MergeValue): anyerror!void {
    const opts = MergeOptions {};
    return mergeUnknownsIntoFast(alloc, mut_target, objects, &opts, 0);
}
