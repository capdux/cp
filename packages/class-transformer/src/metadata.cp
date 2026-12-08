// class-transformer/src/metadata.cp — MetadataStorage & Decorator Registration (@Expose, @Exclude, @Type, @Transform)
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    TransformationType,
    ExclusionStrategy,
    ExposeOptions,
    ExcludeOptions,
    TransformOptions,
    TypeOptions,
    Value,
} from "./types.cp";

pub type TransformFn = *const fn (std.mem.Allocator, *const Value, []const u8, TransformationType) anyerror!Value;

pub struct ExposeMetadata {
    pub target: []const u8,
    pub property_name: ([]const u8)? = null,
    pub options: ExposeOptions = .{},
}

pub struct ExcludeMetadata {
    pub target: []const u8,
    pub property_name: ([]const u8)? = null,
    pub options: ExcludeOptions = .{},
}

pub struct TypeMetadata {
    pub target: []const u8,
    pub property_name: []const u8,
    pub options: TypeOptions,
}

pub struct TransformMetadata {
    pub target: []const u8,
    pub property_name: []const u8,
    pub transform_fn: TransformFn,
    pub options: TransformOptions = .{},
}

pub struct AncestorLink {
    pub child: []const u8,
    pub parent: []const u8,
}

pub struct MetadataStorage {
    pub exposes: std.ArrayList(ExposeMetadata) = .empty,
    pub excludes: std.ArrayList(ExcludeMetadata) = .empty,
    pub types: std.ArrayList(TypeMetadata) = .empty,
    pub transforms: std.ArrayList(TransformMetadata) = .empty,
    pub ancestors: std.ArrayList(AncestorLink) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.exposes.deinit(allocator);
        _.excludes.deinit(allocator);
        _.types.deinit(allocator);
        _.transforms.deinit(allocator);
        _.ancestors.deinit(allocator);
    }

    pub fn clear(*_) {
        _.exposes.clearRetainingCapacity();
        _.excludes.clearRetainingCapacity();
        _.types.clearRetainingCapacity();
        _.transforms.clearRetainingCapacity();
        _.ancestors.clearRetainingCapacity();
    }

    pub fn registerInheritance(*_, allocator: std.mem.Allocator, child: []const u8, parent: []const u8): !void {
        try _.ancestors.append(allocator, AncestorLink{ child: child, parent: parent });
    }

    pub fn addExposeMetadata(*_, allocator: std.mem.Allocator, m: ExposeMetadata): !void {
        try _.exposes.append(allocator, m);
    }

    pub fn addExcludeMetadata(*_, allocator: std.mem.Allocator, m: ExcludeMetadata): !void {
        try _.excludes.append(allocator, m);
    }

    pub fn addTypeMetadata(*_, allocator: std.mem.Allocator, m: TypeMetadata): !void {
        try _.types.append(allocator, m);
    }

    pub fn addTransformMetadata(*_, allocator: std.mem.Allocator, m: TransformMetadata): !void {
        try _.transforms.append(allocator, m);
    }

    pub fn getAncestors(allocator: std.mem.Allocator, target: []const u8): !std.ArrayList([]const u8) {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        let cur: ([]const u8)? = target;
        let depth: usize = 0;
        while (cur != null && depth < 16) {
            let found_parent: ([]const u8)? = null;
            for (link of _.ancestors.items) {
                if (strEq(link.child, cur.?)) {
                    found_parent = link.parent;
                    break;
                }
            }
            if (p := found_parent) {
                try out.append(allocator, p);
                cur = p;
            } else {
                break;
            }
            depth += 1;
        }
        return out;
    }

    pub fn getStrategy(target: []const u8): ExclusionStrategy? {
        for (ex of _.excludes.items) {
            if (strEq(ex.target, target) && ex.property_name == null) return .excludeAll;
        }
        for (ep of _.exposes.items) {
            if (strEq(ep.target, target) && ep.property_name == null) return .exposeAll;
        }
        return null;
    }

    pub fn findExposeMetadata(target: []const u8, prop_name: []const u8): ExposeMetadata? {
        for (m of _.exposes.items) {
            if (strEq(m.target, target)) {
                if (pn := m.property_name) {
                    if (strEq(pn, prop_name)) return m;
                }
            }
        }
        for (link of _.ancestors.items) {
            if (strEq(link.child, target)) {
                if (found := _.findExposeMetadata(link.parent, prop_name)) return found;
            }
        }
        return null;
    }

    pub fn findExposeMetadataByCustomName(target: []const u8, custom_name: []const u8): ExposeMetadata? {
        for (m of _.exposes.items) {
            if (strEq(m.target, target) && m.property_name != null) {
                if (nm := m.options.name) {
                    if (strEq(nm, custom_name)) return m;
                }
            }
        }
        for (link of _.ancestors.items) {
            if (strEq(link.child, target)) {
                if (found := _.findExposeMetadataByCustomName(link.parent, custom_name)) return found;
            }
        }
        return null;
    }

    pub fn findExcludeMetadata(target: []const u8, prop_name: []const u8): ExcludeMetadata? {
        for (m of _.excludes.items) {
            if (strEq(m.target, target)) {
                if (pn := m.property_name) {
                    if (strEq(pn, prop_name)) return m;
                }
            }
        }
        for (link of _.ancestors.items) {
            if (strEq(link.child, target)) {
                if (found := _.findExcludeMetadata(link.parent, prop_name)) return found;
            }
        }
        return null;
    }

    pub fn findTypeMetadata(target: []const u8, prop_name: []const u8): TypeMetadata? {
        for (m of _.types.items) {
            if (strEq(m.target, target) && strEq(m.property_name, prop_name)) return m;
        }
        for (link of _.ancestors.items) {
            if (strEq(link.child, target)) {
                if (found := _.findTypeMetadata(link.parent, prop_name)) return found;
            }
        }
        return null;
    }

    pub fn findTransformMetadatas(
        allocator: std.mem.Allocator,
        target: []const u8,
        prop_name: []const u8,
        transformation_type: TransformationType,
    ): !std.ArrayList(TransformMetadata) {
        let out: std.ArrayList(TransformMetadata) = .empty;
        errdefer out.deinit(allocator);
        for (m of _.transforms.items) {
            if (!strEq(m.target, target) || !strEq(m.property_name, prop_name)) continue;
            if (matchesDirection(m.options.to_class_only, m.options.to_plain_only, transformation_type)) {
                try out.append(allocator, m);
            }
        }
        return out;
    }

    pub fn isPropertyKnown(target: []const u8, prop_name: []const u8): bool {
        if (_.findExposeMetadata(target, prop_name) != null) return true;
        if (_.findTypeMetadata(target, prop_name) != null) return true;
        return false;
    }
}

pub fn matchesDirection(to_class_only: bool, to_plain_only: bool, transformation_type: TransformationType): bool {
    if (to_class_only && to_plain_only) return true;
    if (to_class_only) {
        return transformation_type == .PLAIN_TO_CLASS || transformation_type == .CLASS_TO_CLASS;
    }
    if (to_plain_only) {
        return transformation_type == .CLASS_TO_PLAIN;
    }
    return true;
}

// Decorator-style registration helpers matching class-transformer API
pub fn Expose(storage: *MetadataStorage, allocator: std.mem.Allocator, target: []const u8, prop_name: ([]const u8)?, options: ExposeOptions): !void {
    try storage.addExposeMetadata(allocator, ExposeMetadata{
        target: target,
        property_name: prop_name,
        options: options,
    });
}

pub fn Exclude(storage: *MetadataStorage, allocator: std.mem.Allocator, target: []const u8, prop_name: ([]const u8)?, options: ExcludeOptions): !void {
    try storage.addExcludeMetadata(allocator, ExcludeMetadata{
        target: target,
        property_name: prop_name,
        options: options,
    });
}

pub fn Type(storage: *MetadataStorage, allocator: std.mem.Allocator, target: []const u8, prop_name: []const u8, options: TypeOptions): !void {
    try storage.addTypeMetadata(allocator, TypeMetadata{
        target: target,
        property_name: prop_name,
        options: options,
    });
}

pub fn Transform(
    storage: *MetadataStorage,
    allocator: std.mem.Allocator,
    target: []const u8,
    prop_name: []const u8,
    transform_fn: TransformFn,
    options: TransformOptions,
): !void {
    try storage.addTransformMetadata(allocator, TransformMetadata{
        target: target,
        property_name: prop_name,
        transform_fn: transform_fn,
        options: options,
    });
}
