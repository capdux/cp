// packages/referencing/src/registry/index.cp
// Lookup index structures (`RegistryIndex`, `IndexedResource`, `IndexedAnchor`) produced by the build pass.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Draft } from "../draft.cp";
import { Anchor, AnchorKind, anchorsIn } from "../anchor.cp";
import { ResourceRef } from "../resource.cp";
import { SmallMap } from "../small_map.cp";

/// A schema resource entry stored in the registry index.
pub struct IndexedResource {
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn init(contents: JsonValue, draft: Draft): IndexedResource {
        return IndexedResource{
            contents: contents,
            draft: draft,
        };
    }

    pub fn resolve(): ResourceRef {
        return ResourceRef.init(_.contents, _.draft);
    }
}

/// An anchor entry stored in the registry index.
pub struct IndexedAnchor {
    kind: AnchorKind = .Default,
    name: []const u8 = "",
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn fromAnchor(a: Anchor, owned_name: []const u8): IndexedAnchor {
        return IndexedAnchor{
            kind: a.kind,
            name: owned_name,
            contents: a.contents,
            draft: a.draft,
        };
    }

    pub fn resolve(): Anchor {
        return switch (_.kind) {
            .Default => Anchor.initDefault(_.name, _.contents, _.draft),
            .Dynamic => Anchor.initDynamic(_.name, _.contents, _.draft),
        };
    }
}

/// Per-URI table of anchors (mapping anchor name -> `IndexedAnchor`).
pub struct AnchorBucket {
    entries: SmallMap(IndexedAnchor),

    pub static fn init(allocator: std.mem.Allocator): AnchorBucket {
        return AnchorBucket{
            entries: SmallMap(IndexedAnchor).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn insert(*_, name: []const u8, anchor_entry: IndexedAnchor): void! {
        try _.entries.insert(name, anchor_entry);
    }

    pub fn get(name: []const u8): IndexedAnchor? {
        return _.entries.get(name);
    }

    pub fn len(): usize {
        return _.entries.len();
    }

    pub fn keysAlloc(allocator: std.mem.Allocator): ([][]const u8)! {
        return _.entries.keysAlloc(allocator);
    }
}

/// Lookup tables mapping canonical URIs to indexed resources and anchors.
/// All URI keys and anchor names are allocated inside `arena_allocator` (owned by `Registry`).
pub struct RegistryIndex {
    allocator: std.mem.Allocator,
    resources: SmallMap(IndexedResource),
    anchors: std.StringHashMap(AnchorBucket),
    /// Maps subschema pointer/id key to its inherited `$schema` dialect URI when needed.
    nested_dialects: std.StringHashMap([]const u8),

    pub static fn init(allocator: std.mem.Allocator): RegistryIndex {
        return RegistryIndex{
            allocator: allocator,
            resources: SmallMap(IndexedResource).init(allocator),
            anchors: std.StringHashMap(AnchorBucket).init(allocator),
            nested_dialects: std.StringHashMap([]const u8).init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.resources.deinit();
        let it = _.anchors.iterator();
        while (kv := it.next()) {
            kv.value_ptr.deinit();
            unsafe { _.allocator.free(kv.key_ptr.*); }
        }
        _.anchors.deinit();
        let dit = _.nested_dialects.iterator();
        while (kv := dit.next()) {
            unsafe { _.allocator.free(kv.key_ptr.*); }
            unsafe { _.allocator.free(kv.value_ptr.*); }
        }
        _.nested_dialects.deinit();
    }

    /// Register a root document: its resource entry and any anchors on its root object.
    pub fn registerDocument(
        *_,
        uri: []const u8,
        contents: JsonValue,
        draft: Draft,
    ): void! {
        try _.registerSubresource(uri, draft, true, contents);
    }

    /// Register a subresource discovered during BFS/DFS crawl.
    /// If `has_id` is true, also registers a resource entry under `uri`.
    pub fn registerSubresource(
        *_,
        uri: []const u8,
        draft: Draft,
        has_id: bool,
        contents: JsonValue,
    ): void! {
        if (has_id) {
            try _.resources.insert(uri, IndexedResource.init(contents, draft));
        }

        let alist = anchorsIn(draft, contents);
        if (alist.isEmpty()) return;

        let bucket_ptr = _.anchors.getPtr(uri);
        if (bucket_ptr == null) {
            const key_dup = try unsafe { _.allocator.dupe(u8, uri) };
            errdefer { unsafe { _.allocator.free(key_dup); } }
            try _.anchors.put(key_dup, AnchorBucket.init(_.allocator));
            bucket_ptr = _.anchors.getPtr(key_dup);
        }

        if (bptr := bucket_ptr) {
            while (a := alist.next()) {
                const name_dup = try unsafe { _.allocator.dupe(u8, a.name) };
                try bptr.insert(name_dup, IndexedAnchor.fromAnchor(a, name_dup));
            }
        }
    }

    /// Register a nested dialect override for a subschema key.
    pub fn registerNestedDialect(*_, schema_key: []const u8, dialect_uri: []const u8): void! {
        if (existing := _.nested_dialects.getPtr(schema_key)) {
            unsafe { _.allocator.free(existing.*); }
            existing.* = try unsafe { _.allocator.dupe(u8, dialect_uri) };
            return;
        }
        const k = try unsafe { _.allocator.dupe(u8, schema_key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, dialect_uri) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.nested_dialects.put(k, v);
    }

    /// Look up a resource by its canonical URI.
    pub fn getResource(uri: []const u8): ResourceRef? {
        if (entry := _.resources.get(uri)) {
            return entry.resolve();
        }
        return null;
    }

    /// Look up an anchor by its canonical resource URI and anchor name.
    pub fn getAnchor(uri: []const u8, name: []const u8): Anchor? {
        if (bucket := _.anchors.get(uri)) {
            if (entry := bucket.get(name)) {
                return entry.resolve();
            }
        }
        return null;
    }

    /// Collect all anchor names registered under `uri`.
    pub fn anchorNamesForUri(allocator: std.mem.Allocator, uri: []const u8): ([][]const u8)! {
        if (bucket := _.anchors.get(uri)) {
            return bucket.keysAlloc(allocator);
        }
        return unsafe { allocator.alloc([]const u8, 0) };
    }

    /// Collect all dynamic anchor names registered under `uri`.
    pub fn dynamicAnchorNamesForUri(allocator: std.mem.Allocator, uri: []const u8): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        if (bucket := _.anchors.get(uri)) {
            const entries = try bucket.entries.entriesAlloc(allocator);
            defer { unsafe { allocator.free(entries); } }
            for (e of entries) {
                if (e.value.kind == .Dynamic) {
                    try out.append(allocator, e.value.name);
                }
            }
        }
        return out.toOwnedSlice(allocator);
    }

    /// Number of indexed resources.
    pub fn resourceCount(): usize {
        return _.resources.len();
    }

    /// Number of URIs that have at least one indexed anchor.
    pub fn anchorUriCount(): usize {
        return _.anchors.count();
    }

    /// Check if a resource exists at `uri`.
    pub fn containsResource(uri: []const u8): bool {
        return _.resources.contains(uri);
    }

    /// Look up nested dialect URI if recorded.
    pub fn getNestedDialect(schema_key: []const u8): ([]const u8)? {
        return _.nested_dialects.get(schema_key);
    }
}
