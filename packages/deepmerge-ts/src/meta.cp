// deepmerge-ts/src/meta.cp — Merge metadata hierarchy, cyclic reference tracking, options & custom strategies
const std = @import("std");
import { MergeValue, MergeAction, DEFAULT_MAX_DEPTH } from "./value.cp";

pub struct MergeInfo {
    key: ([]const u8)? = null,
    parents: []const *MergeValue = &.{},
    values: []const *MergeValue = &.{},
    result: (*MergeValue)? = null,
}

pub struct MetaDataAncestor {
    key: ([]const u8)? = null,
    parents: []const *MergeValue = &.{},
    values: []const *MergeValue = &.{},
    result: (*MergeValue)? = null,
}

pub struct MetaData {
    key: ([]const u8)? = null,
    parents: []const *MergeValue = &.{},
    values: []const *MergeValue = &.{},
    result: (*MergeValue)? = null,
    hierarchy: std.ArrayList(MetaDataAncestor) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.hierarchy.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): MetaData! {
        let copy = MetaData {
            key: _.key,
            parents: _.parents,
            values: _.values,
            result: _.result,
        };
        try copy.hierarchy.appendSlice(alloc, _.hierarchy.items);
        return copy;
    }
}

pub type MetaDataUpdaterFn = *const fn (std.mem.Allocator, (*const MetaData)?, MergeInfo) anyerror!(MetaData?);
pub type FilterValuesFn = *const fn (std.mem.Allocator, []const *MergeValue, (*const MetaData)?) anyerror![]*MergeValue;
pub type CustomMergeFn = *const fn (std.mem.Allocator, []const *MergeValue, *const MergeOptions, (*const MetaData)?) anyerror!*MergeValue;
pub type CustomMergeCircularFn = *const fn (std.mem.Allocator, []const *MergeValue, []const usize, *const MergeOptions, (*const MetaData)?) anyerror!*MergeValue;
pub type CustomMergeIntoFn = *const fn (std.mem.Allocator, *MergeValue, []const *MergeValue, *const MergeOptions, (*const MetaData)?) anyerror!bool;

pub enum MergeStrategy {
    default_strategy,
    disable_merge,
    custom,
}

pub struct MergeOptions {
    merge_records: MergeStrategy = .default_strategy,
    merge_arrays: MergeStrategy = .default_strategy,
    merge_sets: MergeStrategy = .default_strategy,
    merge_maps: MergeStrategy = .default_strategy,
    merge_others: MergeStrategy = .default_strategy,
    merge_circular: MergeStrategy = .default_strategy,

    custom_merge_records: CustomMergeFn? = null,
    custom_merge_arrays: CustomMergeFn? = null,
    custom_merge_sets: CustomMergeFn? = null,
    custom_merge_maps: CustomMergeFn? = null,
    custom_merge_others: CustomMergeFn? = null,
    custom_merge_circular: CustomMergeCircularFn? = null,

    custom_merge_records_into: CustomMergeIntoFn? = null,
    custom_merge_arrays_into: CustomMergeIntoFn? = null,
    custom_merge_sets_into: CustomMergeIntoFn? = null,
    custom_merge_maps_into: CustomMergeIntoFn? = null,
    custom_merge_others_into: CustomMergeIntoFn? = null,

    meta_data_updater: MetaDataUpdaterFn? = null,
    filter_values: FilterValuesFn? = null,
    disable_filter_values: bool = false,
    enable_implicit_default_merging: bool = false,
    max_depth: usize = DEFAULT_MAX_DEPTH,
}

pub fn defaultMetaDataUpdater(alloc: std.mem.Allocator, previous_meta: (*const MetaData)?, merge_info: MergeInfo): anyerror!(MetaData?) {
    let next = MetaData {
        key: merge_info.key,
        parents: merge_info.parents,
        values: merge_info.values,
        result: merge_info.result,
    };
    if (prev := previous_meta) {
        try next.hierarchy.appendSlice(alloc, prev.hierarchy.items);
    }
    try next.hierarchy.append(alloc, MetaDataAncestor {
        key: merge_info.key,
        parents: merge_info.parents,
        values: merge_info.values,
        result: merge_info.result,
    });
    return next;
}

pub fn defaultMetaDataUpdaterFast(_: std.mem.Allocator, _: (*const MetaData)?, _: MergeInfo): anyerror!(MetaData?) {
    return null;
}

pub fn defaultFilterValues(alloc: std.mem.Allocator, values: []const *MergeValue, _: (*const MetaData)?): anyerror![]*MergeValue {
    let has_undef = false;
    for (i of 0..values.len) {
        if (values[i].kind == .Undefined) { has_undef = true; break; }
    }
    if (!has_undef) return try unsafe { alloc.dupe(*MergeValue, values) };
    let out: std.ArrayList(*MergeValue) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..values.len) {
        if (values[i].kind != .Undefined) try out.append(alloc, values[i]);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn applyFilterValues(alloc: std.mem.Allocator, opts: *const MergeOptions, values: []const *MergeValue, meta: (*const MetaData)?): anyerror![]*MergeValue {
    if (opts.disable_filter_values) return try unsafe { alloc.dupe(*MergeValue, values) };
    if (fv := opts.filter_values) return try fv(alloc, values, meta);
    return try defaultFilterValues(alloc, values, meta);
}

pub fn updateMeta(alloc: std.mem.Allocator, opts: *const MergeOptions, prev: (*const MetaData)?, info: MergeInfo): anyerror!(MetaData?) {
    if (updater := opts.meta_data_updater) return try updater(alloc, prev, info);
    return try defaultMetaDataUpdater(alloc, prev, info);
}

pub fn shouldFallbackToDefault(opts: *const MergeOptions, result: *const MergeValue, is_custom: bool): bool {
    if (result.action == .default_merge) return true;
    if (opts.enable_implicit_default_merging and result.kind == .Undefined and result.action == .none and is_custom) {
        return true;
    }
    return false;
}

pub fn getMetaDataHierarchy(meta: (*const MetaData)?): []const MetaDataAncestor {
    if (m := meta) return m.hierarchy.items;
    return &.{};
}

pub fn getCyclicReferenceDepth(obj: *const MergeValue, hierarchy: []const MetaDataAncestor, index: usize): usize? {
    if (hierarchy.len == 0) return null;
    let d: usize = hierarchy.len;
    while (d > 0) {
        d -= 1;
        const anc = hierarchy[d];
        if (index < anc.parents.len and anc.parents[index] == obj) {
            return hierarchy.len - d;
        }
    }
    return null;
}

pub fn getCyclicDepths(alloc: std.mem.Allocator, values: []const *MergeValue, meta: (*const MetaData)?): ([]usize)? {
    const hierarchy = getMetaDataHierarchy(meta);
    if (hierarchy.len == 0) return null;
    let found_any = false;
    let depths = unsafe { alloc.alloc(usize, values.len) } catch return null;
    for (i of 0..values.len) {
        if (d := getCyclicReferenceDepth(values[i], hierarchy, i)) {
            depths[i] = d;
            found_any = true;
        } else {
            depths[i] = 0;
        }
    }
    if (!found_any) {
        unsafe { alloc.free(depths); }
        return null;
    }
    return depths;
}
