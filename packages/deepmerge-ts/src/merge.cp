// deepmerge-ts/src/merge.cp — Full deepmerge & deepmergeCustom engine with metadata & cyclic resolution
const std = @import("std");
import {
    MergeValue,
    MergeError,
    ObjectType,
    RecordEntry,
    MapEntry,
    getObjectType,
    getKeysOfObjects,
    cloneValue,
    deinitValue,
    valuesEqual,
    fromJsonString,
    toJsonString,
} from "./value.cp";
import {
    MergeInfo,
    MetaData,
    MergeOptions,
    MergeStrategy,
    applyFilterValues,
    updateMeta,
    shouldFallbackToDefault,
    getMetaDataHierarchy,
    getCyclicDepths,
} from "./meta.cp";

pub fn defaultMergeArrays(alloc: std.mem.Allocator, values: []const *MergeValue): anyerror!*MergeValue {
    let out = try MergeValue.makeArray(alloc);
    for (i of 0..values.len) {
        const arr = values[i];
        if (arr.kind != .Array) continue;
        for (j of 0..arr.arr_val.items.len) {
            try out.arr_val.append(alloc, try cloneValue(alloc, arr.arr_val.items[j]));
        }
    }
    return out;
}

pub fn defaultMergeSets(alloc: std.mem.Allocator, values: []const *MergeValue): anyerror!*MergeValue {
    let out = try MergeValue.makeSet(alloc);
    for (i of 0..values.len) {
        const set_v = values[i];
        if (set_v.kind != .Set) continue;
        for (j of 0..set_v.arr_val.items.len) {
            const elem = set_v.arr_val.items[j];
            let dup = false;
            for (k of 0..out.arr_val.items.len) {
                if (valuesEqual(out.arr_val.items[k], elem)) { dup = true; break; }
            }
            if (!dup) try out.arr_val.append(alloc, try cloneValue(alloc, elem));
        }
    }
    return out;
}

pub fn defaultMergeOthers(alloc: std.mem.Allocator, values: []const *MergeValue): anyerror!*MergeValue {
    if (values.len == 0) return MergeValue.makeUndefined(alloc);
    return cloneValue(alloc, values[values.len - 1]);
}

pub fn defaultMergeRecords(
    alloc: std.mem.Allocator,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!*MergeValue {
    if (values.len == 2) {
        return mergeRecordsPair(alloc, values[0], values[1], values, opts, meta, depth);
    }
    return mergeRecordsGeneral(alloc, values, opts, meta, depth);
}

fn mergeRecordsPair(
    alloc: std.mem.Allocator,
    first: *MergeValue,
    second: *MergeValue,
    parents: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!*MergeValue {
    let result = try MergeValue.makeRecord(alloc);
    for (i of 0..first.record_val.items.len) {
        const entry = first.record_val.items[i];
        if (second_val := second.getProp(entry.key)) {
            const pair: [2]*MergeValue = [ entry.value, second_val ];
            let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
                key: entry.key,
                parents: parents,
                values: &pair,
                result: result,
            });
            defer if (next_meta != null) next_meta.?.deinit(alloc);
            const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
            const merged = try mergeUnknowns(alloc, &pair, opts, nm_ptr, depth + 1);
            if (merged.action == .skip) {
                deinitValue(alloc, merged);
            } else {
                try result.setProp(alloc, entry.key, merged);
            }
        } else {
            const single: [1]*MergeValue = [ entry.value ];
            let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
                key: entry.key,
                parents: parents,
                values: &single,
                result: result,
            });
            defer if (next_meta != null) next_meta.?.deinit(alloc);
            const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
            const merged = try mergeUnknowns(alloc, &single, opts, nm_ptr, depth + 1);
            if (merged.action == .skip) {
                deinitValue(alloc, merged);
            } else {
                try result.setProp(alloc, entry.key, merged);
            }
        }
    }
    for (i of 0..second.record_val.items.len) {
        const entry = second.record_val.items[i];
        if (first.getProp(entry.key) != null) continue;
        const single: [1]*MergeValue = [ entry.value ];
        let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
            key: entry.key,
            parents: parents,
            values: &single,
            result: result,
        });
        defer if (next_meta != null) next_meta.?.deinit(alloc);
        const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
        const merged = try mergeUnknowns(alloc, &single, opts, nm_ptr, depth + 1);
        if (merged.action == .skip) {
            deinitValue(alloc, merged);
        } else {
            try result.setProp(alloc, entry.key, merged);
        }
    }
    return result;
}

fn mergeRecordsGeneral(
    alloc: std.mem.Allocator,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!*MergeValue {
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
        let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
            key: key,
            parents: values,
            values: prop_vals.items,
            result: result,
        });
        defer if (next_meta != null) next_meta.?.deinit(alloc);
        const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
        const merged = try mergeUnknowns(alloc, prop_vals.items, opts, nm_ptr, depth + 1);
        if (merged.action == .skip) {
            deinitValue(alloc, merged);
        } else {
            try result.setProp(alloc, key, merged);
        }
    }
    return result;
}

pub fn defaultMergeMaps(
    alloc: std.mem.Allocator,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!*MergeValue {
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

    let entry_vals: std.ArrayList(*MergeValue) = .empty;
    defer entry_vals.deinit(alloc);

    for (ki of 0..all_keys.items.len) {
        const key = all_keys.items[ki];
        entry_vals.clearRetainingCapacity();
        for (vi of 0..values.len) {
            if (ev := values[vi].getMapEntry(key)) try entry_vals.append(alloc, ev);
        }
        const merged_val = try mergeUnknowns(alloc, entry_vals.items, opts, meta, depth + 1);
        if (merged_val.action == .skip) {
            deinitValue(alloc, merged_val);
        } else {
            try result.putMapEntry(alloc, try cloneValue(alloc, key), merged_val);
        }
    }
    return result;
}

pub fn defaultMergeCircularReferences(
    alloc: std.mem.Allocator,
    values: []const *MergeValue,
    cyclic_depths: []const usize,
    meta: (*const MetaData)?,
): anyerror!*MergeValue {
    const hierarchy = getMetaDataHierarchy(meta);
    let idx: usize = values.len;
    while (idx > 0) {
        idx -= 1;
        const cd = cyclic_depths[idx];
        if (cd > 0 and cd <= hierarchy.len) {
            const anc = hierarchy[hierarchy.len - cd];
            if (res := anc.result) return res;
        }
    }
    return defaultMergeOthers(alloc, values);
}

pub fn mergeUnknowns(
    alloc: std.mem.Allocator,
    raw_values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!*MergeValue {
    if (depth > opts.max_depth) return MergeError.MaxDepthExceeded;
    const values = try applyFilterValues(alloc, opts, raw_values, meta);
    defer alloc.free(values);

    if (values.len == 0) return MergeValue.makeUndefined(alloc);
    if (values.len == 1) {
        const single_type = getObjectType(values[0]);
        if (single_type == .Not or single_type == .Other) return cloneValue(alloc, values[0]);
        if (single_type == .Record and opts.merge_records == .default_strategy) return cloneValue(alloc, values[0]);
        if (single_type == .Array and opts.merge_arrays == .default_strategy) return cloneValue(alloc, values[0]);
        if (single_type == .Set and opts.merge_sets == .default_strategy) return cloneValue(alloc, values[0]);
        if (single_type == .Map and opts.merge_maps == .default_strategy) return cloneValue(alloc, values[0]);
    }

    if (cdepths := getCyclicDepths(alloc, values, meta)) {
        defer alloc.free(cdepths);
        return mergeCircularReferences(alloc, values, cdepths, opts, meta);
    }

    const first_type = getObjectType(values[0]);
    if (first_type != .Not and first_type != .Other) {
        let all_same = true;
        for (i of 1..values.len) {
            if (getObjectType(values[i]) != first_type) { all_same = false; break; }
        }
        if (all_same) {
            switch (first_type) {
                .Record => return mergeRecords(alloc, values, opts, meta, depth),
                .Array => return mergeArrays(alloc, values, opts, meta),
                .Set => return mergeSets(alloc, values, opts, meta),
                .Map => return mergeMaps(alloc, values, opts, meta, depth),
                else => {},
            }
        }
    }
    return mergeOthers(alloc, values, opts, meta);
}

pub fn mergeRecords(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, meta: (*const MetaData)?, depth: usize): anyerror!*MergeValue {
    if (opts.merge_records == .disable_merge) return defaultMergeOthers(alloc, values);
    if (opts.merge_records == .custom) {
        if (cf := opts.custom_merge_records) {
            const res = try cf(alloc, values, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeRecords(alloc, values, opts, meta, depth);
}

pub fn mergeArrays(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, meta: (*const MetaData)?): anyerror!*MergeValue {
    if (opts.merge_arrays == .disable_merge) return defaultMergeOthers(alloc, values);
    if (opts.merge_arrays == .custom) {
        if (cf := opts.custom_merge_arrays) {
            const res = try cf(alloc, values, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeArrays(alloc, values);
}

pub fn mergeSets(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, meta: (*const MetaData)?): anyerror!*MergeValue {
    if (opts.merge_sets == .disable_merge) return defaultMergeOthers(alloc, values);
    if (opts.merge_sets == .custom) {
        if (cf := opts.custom_merge_sets) {
            const res = try cf(alloc, values, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeSets(alloc, values);
}

pub fn mergeMaps(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, meta: (*const MetaData)?, depth: usize): anyerror!*MergeValue {
    if (opts.merge_maps == .disable_merge) return defaultMergeOthers(alloc, values);
    if (opts.merge_maps == .custom) {
        if (cf := opts.custom_merge_maps) {
            const res = try cf(alloc, values, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeMaps(alloc, values, opts, meta, depth);
}

pub fn mergeCircularReferences(alloc: std.mem.Allocator, values: []const *MergeValue, cyclic_depths: []const usize, opts: *const MergeOptions, meta: (*const MetaData)?): anyerror!*MergeValue {
    if (opts.merge_circular == .disable_merge) return defaultMergeOthers(alloc, values);
    if (opts.merge_circular == .custom) {
        if (cf := opts.custom_merge_circular) {
            const res = try cf(alloc, values, cyclic_depths, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeCircularReferences(alloc, values, cyclic_depths, meta);
}

pub fn mergeOthers(alloc: std.mem.Allocator, values: []const *MergeValue, opts: *const MergeOptions, meta: (*const MetaData)?): anyerror!*MergeValue {
    if (opts.merge_others == .custom) {
        if (cf := opts.custom_merge_others) {
            const res = try cf(alloc, values, opts, meta);
            if (!shouldFallbackToDefault(opts, res, true)) return res;
            deinitValue(alloc, res);
        }
    }
    return defaultMergeOthers(alloc, values);
}

pub struct Deepmerger {
    options: MergeOptions,

    pub fn merge(alloc: std.mem.Allocator, objects: []const *MergeValue): anyerror!*MergeValue {
        const opts = _.options;
        return mergeUnknowns(alloc, objects, &opts, null, 0);
    }

    pub fn mergeJson(alloc: std.mem.Allocator, json_a: []const u8, json_b: []const u8): anyerror![]u8 {
        const va = try fromJsonString(alloc, json_a);
        defer deinitValue(alloc, va);
        const vb = try fromJsonString(alloc, json_b);
        defer deinitValue(alloc, vb);
        const pair: [2]*MergeValue = [ va, vb ];
        const opts = _.options;
        const merged = try mergeUnknowns(alloc, &pair, &opts, null, 0);
        defer deinitValue(alloc, merged);
        return toJsonString(alloc, merged);
    }
}

pub fn deepmergeCustom(options: MergeOptions): Deepmerger {
    return Deepmerger { options: options };
}

pub fn deepmerge(alloc: std.mem.Allocator, objects: []const *MergeValue): anyerror!*MergeValue {
    const opts = MergeOptions {};
    return mergeUnknowns(alloc, objects, &opts, null, 0);
}
