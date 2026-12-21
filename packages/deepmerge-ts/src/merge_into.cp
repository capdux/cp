// deepmerge-ts/src/merge_into.cp — In-place deepmergeInto & deepmergeIntoCustom engine
const std = @import("std");
import { ManagedVec } from "cap:col";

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
    MergeInfo,
    MetaData,
    MergeOptions,
    applyFilterValues,
    updateMeta,
    getMetaDataHierarchy,
    getCyclicDepths,
} from "./meta.cp";

pub fn defaultMergeArraysInto(alloc: std.mem.Allocator, mut_target: *MergeValue, values: []const *MergeValue): anyerror!void {
    if (mut_target.kind != .Array) return MergeError.InvalidTarget;
    for (i of 0..values.len) {
        const arr = values[i];
        if (arr.kind != .Array or arr == mut_target) continue;
        for (j of 0..arr.arr_val.items.len) {
            try mut_target.arr_val.append(alloc, try cloneValue(alloc, arr.arr_val.items[j]));
        }
    }
}

pub fn defaultMergeSetsInto(alloc: std.mem.Allocator, mut_target: *MergeValue, values: []const *MergeValue): anyerror!void {
    if (mut_target.kind != .Set) return MergeError.InvalidTarget;
    for (i of 0..values.len) {
        const set_v = values[i];
        if (set_v.kind != .Set or set_v == mut_target) continue;
        for (j of 0..set_v.arr_val.items.len) {
            const elem = set_v.arr_val.items[j];
            let dup = false;
            for (k of 0..mut_target.arr_val.items.len) {
                if (valuesEqual(mut_target.arr_val.items[k], elem)) { dup = true; break; }
            }
            if (!dup) try mut_target.arr_val.append(alloc, try cloneValue(alloc, elem));
        }
    }
}

pub fn defaultMergeOthersInto(alloc: std.mem.Allocator, mut_target: *MergeValue, values: []const *MergeValue): anyerror!void {
    if (values.len == 0) return;
    const last = values[values.len - 1];
    if (last == mut_target) return;
    const cloned = try cloneValue(alloc, last);
    mut_target.* = cloned.*;
    unsafe { alloc.destroy(cloned); }
}

fn canMergeInPlace(a: *const MergeValue, b: *const MergeValue): bool {
    const ta = getObjectType(a);
    const tb = getObjectType(b);
    return ta == tb and (ta == .Record or ta == .Array or ta == .Set or ta == .Map);
}

pub fn defaultMergeRecordsInto(
    alloc: std.mem.Allocator,
    mut_target: *MergeValue,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!void {
    if (mut_target.kind != .Record) return MergeError.InvalidTarget;
    if (values.len == 1) {
        return mergeRecordsIntoSingle(alloc, mut_target, values[0], opts, meta, depth);
    }
    return mergeRecordsIntoGeneral(alloc, mut_target, values, opts, meta, depth);
}

fn mergeRecordsIntoSingle(
    alloc: std.mem.Allocator,
    mut_target: *MergeValue,
    src: *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!void {
    const parents: [2]*MergeValue = [ mut_target, src ];
    for (i of 0..src.record_val.items.len) {
        const entry = src.record_val.items[i];
        if (entry.value.kind == .Undefined and !opts.disable_filter_values) continue;
        if (existing := mut_target.getProp(entry.key)) {
            if (canMergeInPlace(existing, entry.value)) {
                const single: [1]*MergeValue = [ entry.value ];
                let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
                    key: entry.key,
                    parents: &parents,
                    values: &single,
                    result: existing,
                });
                defer if (next_meta != null) next_meta.?.deinit(alloc);
                const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
                try mergeUnknownsInto(alloc, existing, &single, opts, nm_ptr, depth + 1);
            } else {
                const cloned = try cloneValue(alloc, entry.value);
                try mut_target.setProp(alloc, entry.key, cloned);
                deinitValue(alloc, existing);
            }
        } else {
            const fresh = try emptyLike(alloc, entry.value);
            if (canMergeInPlace(fresh, entry.value)) {
                const single: [1]*MergeValue = [ entry.value ];
                try mergeUnknownsInto(alloc, fresh, &single, opts, meta, depth + 1);
            }
            try mut_target.setProp(alloc, entry.key, fresh);
        }
    }
}

fn mergeRecordsIntoGeneral(
    alloc: std.mem.Allocator,
    mut_target: *MergeValue,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!void {
    const keys = try getKeysOfObjects(alloc, values);
    defer { unsafe { alloc.free(keys); } }

    let prop_vals = ManagedVec<*MergeValue>.init(alloc);

    for (ki of 0..keys.len) {
        const key = keys[ki];
        prop_vals.clearRetainingCapacity();
        for (vi of 0..values.len) {
            if (pv := values[vi].getProp(key)) try prop_vals.push(pv);
        }
        const filtered = try applyFilterValues(alloc, opts, prop_vals.items, meta);
        defer { unsafe { alloc.free(filtered); } }
        if (filtered.len == 0) continue;

        if (existing := mut_target.getProp(key)) {
            let all_compat = true;
            for (fi of 0..filtered.len) {
                if (!canMergeInPlace(existing, filtered[fi])) { all_compat = false; break; }
            }
            if (all_compat) {
                let next_meta = try updateMeta(alloc, opts, meta, MergeInfo {
                    key: key,
                    parents: values,
                    values: filtered,
                    result: existing,
                });
                defer if (next_meta != null) next_meta.?.deinit(alloc);
                const nm_ptr: (*const MetaData)? = if (next_meta != null) &next_meta.? else null;
                try mergeUnknownsInto(alloc, existing, filtered, opts, nm_ptr, depth + 1);
            } else {
                const cloned = try cloneValue(alloc, filtered[filtered.len - 1]);
                try mut_target.setProp(alloc, key, cloned);
                deinitValue(alloc, existing);
            }
        } else {
            const first = filtered[0];
            let all_compat = true;
            for (fi of 1..filtered.len) {
                if (!canMergeInPlace(first, filtered[fi])) { all_compat = false; break; }
            }
            if (all_compat and (first.kind == .Record or first.kind == .Array or first.kind == .Set or first.kind == .Map)) {
                const fresh = try emptyLike(alloc, first);
                try mergeUnknownsInto(alloc, fresh, filtered, opts, meta, depth + 1);
                try mut_target.setProp(alloc, key, fresh);
            } else {
                try mut_target.setProp(alloc, key, try cloneValue(alloc, filtered[filtered.len - 1]));
            }
        }
    }
}

pub fn defaultMergeMapsInto(
    alloc: std.mem.Allocator,
    mut_target: *MergeValue,
    values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!void {
    if (mut_target.kind != .Map) return MergeError.InvalidTarget;
    for (vi of 0..values.len) {
        const m = values[vi];
        if (m.kind != .Map or m == mut_target) continue;
        for (ei of 0..m.map_val.items.len) {
            const entry = m.map_val.items[ei];
            if (existing := mut_target.getMapEntry(entry.key)) {
                if (canMergeInPlace(existing, entry.value)) {
                    const single: [1]*MergeValue = [ entry.value ];
                    try mergeUnknownsInto(alloc, existing, &single, opts, meta, depth + 1);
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
}

pub fn mergeUnknownsInto(
    alloc: std.mem.Allocator,
    mut_target: *MergeValue,
    raw_values: []const *MergeValue,
    opts: *const MergeOptions,
    meta: (*const MetaData)?,
    depth: usize,
): anyerror!void {
    if (depth > opts.max_depth) return MergeError.MaxDepthExceeded;
    const values = try applyFilterValues(alloc, opts, raw_values, meta);
    defer { unsafe { alloc.free(values); } }
    if (values.len == 0) return;

    if (cdepths := getCyclicDepths(alloc, values, meta)) {
        defer { unsafe { alloc.free(cdepths); } }
        const hierarchy = getMetaDataHierarchy(meta);
        if (hierarchy.len > 0) return;
    }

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
                if (opts.merge_records == .custom) {
                    if (cf := opts.custom_merge_records_into) {
                        const handled = try cf(alloc, mut_target, values, opts, meta);
                        if (handled) return;
                    }
                }
                if (opts.merge_records == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeRecordsInto(alloc, mut_target, values, opts, meta, depth);
            },
            .Array => {
                if (opts.merge_arrays == .custom) {
                    if (cf := opts.custom_merge_arrays_into) {
                        const handled = try cf(alloc, mut_target, values, opts, meta);
                        if (handled) return;
                    }
                }
                if (opts.merge_arrays == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeArraysInto(alloc, mut_target, values);
            },
            .Set => {
                if (opts.merge_sets == .custom) {
                    if (cf := opts.custom_merge_sets_into) {
                        const handled = try cf(alloc, mut_target, values, opts, meta);
                        if (handled) return;
                    }
                }
                if (opts.merge_sets == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeSetsInto(alloc, mut_target, values);
            },
            .Map => {
                if (opts.merge_maps == .custom) {
                    if (cf := opts.custom_merge_maps_into) {
                        const handled = try cf(alloc, mut_target, values, opts, meta);
                        if (handled) return;
                    }
                }
                if (opts.merge_maps == .disable_merge) return defaultMergeOthersInto(alloc, mut_target, values);
                return defaultMergeMapsInto(alloc, mut_target, values, opts, meta, depth);
            },
            else => {},
        }
    }
    if (opts.merge_others == .custom) {
        if (cf := opts.custom_merge_others_into) {
            const handled = try cf(alloc, mut_target, values, opts, meta);
            if (handled) return;
        }
    }
    return defaultMergeOthersInto(alloc, mut_target, values);
}

pub struct DeepmergerInto {
    options: MergeOptions,

    pub fn mergeInto(alloc: std.mem.Allocator, mut_target: *MergeValue, objects: []const *MergeValue): anyerror!void {
        const opts = _.options;
        return mergeUnknownsInto(alloc, mut_target, objects, &opts, null, 0);
    }
}

pub fn deepmergeIntoCustom(options: MergeOptions): DeepmergerInto {
    return DeepmergerInto { options: options };
}

pub fn deepmergeInto(alloc: std.mem.Allocator, mut_target: *MergeValue, objects: []const *MergeValue): anyerror!void {
    const opts = MergeOptions {};
    return mergeUnknownsInto(alloc, mut_target, objects, &opts, null, 0);
}
