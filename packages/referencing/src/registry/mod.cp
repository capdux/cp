// packages/referencing/src/registry/mod.cp
// `Registry` and `RegistryBuilder` for managing and querying JSON Schema resources.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Draft } from "../draft.cp";
import { Anchor, AnchorResult } from "../anchor.cp";
import { Resource, ResourceRef } from "../resource.cp";
import { Retriever } from "../retriever.cp";
import { RefError, VoidResult } from "../error.cp";
import { SharedUriCache } from "../cache.cp";
import { fromStr, stripFragmentStr, trimTrailingHash, UriStringResult } from "../uri.cp";
import { VocabularySet, findVocabularies } from "../vocabularies.cp";
import { PendingResource, ResourcePair, RegistryOptions } from "./input.cp";
import { RegistryIndex } from "./index.cp";
import { BuildState, indexResources, injectBundledDraft, injectAllMetaSchemas } from "./build.cp";

/// Result of preparing a `Registry`.
pub struct RegistryResult {
    ok: bool = true,
    value: Registry = undefined,
    err: RefError = .{},

    pub static fn success(reg: Registry): RegistryResult {
        return RegistryResult{
            ok: true,
            value: reg,
            err: RefError.none(),
        };
    }

    pub static fn failure(e: RefError): RegistryResult {
        return RegistryResult{
            ok: false,
            value: undefined,
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Builder for assembling a `Registry` before crawling and indexing via `prepare()`.
pub struct RegistryBuilder {
    allocator: std.mem.Allocator,
    baseline: (*const Registry)? = null,
    pending: std.ArrayList(PendingResource),
    options: RegistryOptions = RegistryOptions.defaultOptions(),

    pub static fn init(allocator: std.mem.Allocator): RegistryBuilder {
        return RegistryBuilder{
            allocator: allocator,
            baseline: null,
            pending: std.ArrayList(PendingResource).empty,
            options: RegistryOptions.defaultOptions(),
        };
    }

    pub static fn withOptions(allocator: std.mem.Allocator, opts: RegistryOptions): RegistryBuilder {
        return RegistryBuilder{
            allocator: allocator,
            baseline: null,
            pending: std.ArrayList(PendingResource).empty,
            options: opts,
        };
    }

    pub static fn fromRegistry(allocator: std.mem.Allocator, baseline: *const Registry): RegistryBuilder {
        return RegistryBuilder{
            allocator: allocator,
            baseline: baseline,
            pending: std.ArrayList(PendingResource).empty,
            options: RegistryOptions.defaultOptions(),
        };
    }

    pub fn deinit(*_) {
        for (item of _.pending.items) {
            if (item.uri.len > 0) {
                unsafe { _.allocator.free(item.uri); }
            }
            if (item.json_text.len > 0) {
                unsafe { _.allocator.free(item.json_text); }
            }
        }
        _.pending.deinit(_.allocator);
    }

    /// Set the default draft used when a schema omits `$schema`.
    pub fn draft(*_, d: Draft): *RegistryBuilder {
        _.options.draft = d;
        return _;
    }

    /// Skip reference discovery in `then` / `else` branches without a sibling `if`.
    pub fn skipIgnoredConditionals(*_): *RegistryBuilder {
        _.options.skip_ignored_conditionals = true;
        return _;
    }

    /// Configure whether to retrieve `$schema` URIs for known drafts.
    pub fn retrieveKnownDraftMetaSchemas(*_, retrieve: bool): *RegistryBuilder {
        _.options.retrieve_known_draft_meta_schemas = retrieve;
        return _;
    }

    /// Pre-load all 19 built-in JSON Schema meta-schemas into the registry.
    pub fn withMetaSchemas(*_): *RegistryBuilder {
        _.options.include_meta_schemas = true;
        return _;
    }

    /// Configure an external resource retriever.
    pub fn withRetriever(*_, r: Retriever): *RegistryBuilder {
        _.options.retriever = r;
        return _;
    }

    /// Add a `Resource` under `uri`.
    pub fn withResource(*_, uri: []const u8, resource: Resource): VoidResult {
        const clean = trimTrailingHash(uri);
        const parsed = fromStr(_.allocator, clean);
        if (parsed.isErr()) {
            return VoidResult.failure(parsed.err);
        }
        _.pending.append(_.allocator, PendingResource.fromResource(parsed.value, resource)) catch {
            unsafe { _.allocator.free(parsed.value); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        return VoidResult.success();
    }

    /// Alias for `withResource` matching upstream `try_with_resource` / `add`.
    pub fn tryWithResource(*_, uri: []const u8, resource: Resource): VoidResult {
        return _.withResource(uri, resource);
    }

    /// Alias for `withResource` matching upstream `RegistryBuilder::add`.
    pub fn add(*_, uri: []const u8, resource: Resource): VoidResult {
        return _.withResource(uri, resource);
    }

    /// Add a raw `JsonValue` under `uri` (draft will be detected from `$schema` or default).
    pub fn addValue(*_, uri: []const u8, value: JsonValue): VoidResult {
        const clean = trimTrailingHash(uri);
        const parsed = fromStr(_.allocator, clean);
        if (parsed.isErr()) {
            return VoidResult.failure(parsed.err);
        }
        _.pending.append(_.allocator, PendingResource.fromValue(parsed.value, value)) catch {
            unsafe { _.allocator.free(parsed.value); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        return VoidResult.success();
    }

    /// Add a raw JSON string under `uri` (parsed into the registry's internal arena on `prepare()`).
    pub fn addJson(*_, uri: []const u8, json_src: []const u8): VoidResult {
        const clean = trimTrailingHash(uri);
        const parsed = fromStr(_.allocator, clean);
        if (parsed.isErr()) {
            return VoidResult.failure(parsed.err);
        }
        const src_dup = unsafe { _.allocator.dupe(u8, json_src) } catch {
            unsafe { _.allocator.free(parsed.value); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        _.pending.append(_.allocator, PendingResource.fromJsonText(parsed.value, src_dup)) catch {
            unsafe { _.allocator.free(parsed.value); }
            unsafe { _.allocator.free(src_dup); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        return VoidResult.success();
    }

    /// Add a raw JSON string with an explicit `Draft` under `uri`.
    pub fn addJsonWithDraft(*_, uri: []const u8, json_src: []const u8, d: Draft): VoidResult {
        const clean = trimTrailingHash(uri);
        const parsed = fromStr(_.allocator, clean);
        if (parsed.isErr()) {
            return VoidResult.failure(parsed.err);
        }
        const src_dup = unsafe { _.allocator.dupe(u8, json_src) } catch {
            unsafe { _.allocator.free(parsed.value); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        _.pending.append(_.allocator, PendingResource.fromJsonTextWithDraft(parsed.value, src_dup, d)) catch {
            unsafe { _.allocator.free(parsed.value); }
            unsafe { _.allocator.free(src_dup); }
            return VoidResult.failure(RefError.outOfMemory());
        };
        return VoidResult.success();
    }

    /// Batch-add multiple `(uri, Resource)` pairs.
    pub fn withResources(*_, pairs: []const ResourcePair): VoidResult {
        for (pair of pairs) {
            const res = _.withResource(pair.uri, pair.resource);
            if (res.isErr()) return res;
        }
        return VoidResult.success();
    }

    /// Number of pending resources currently queued in this builder.
    pub fn pendingLen(): usize {
        return _.pending.items.len;
    }

    /// Crawl all added resources, fetch external references, and build a prepared `Registry`.
    pub fn prepare(*_): RegistryResult {
        let arena_ptr = unsafe { _.allocator.create(std.heap.ArenaAllocator) } catch {
            return RegistryResult.failure(RefError.outOfMemory());
        };
        arena_ptr.* = std.heap.ArenaAllocator.init(_.allocator);

        let state = BuildState.init(
            arena_ptr.allocator(),
            _.allocator,
            _.options.draft,
            _.options.retrieve_known_draft_meta_schemas,
            _.options.skip_ignored_conditionals,
        );
        defer state.deinitScratch();

        // Seed known resources from baseline if extending an existing registry
        if (base := _.baseline) {
            const keys = base.index.resources.keysAlloc(_.allocator) catch {
                arena_ptr.deinit();
                unsafe { _.allocator.destroy(arena_ptr); }
                return RegistryResult.failure(RefError.outOfMemory());
            };
            defer { unsafe { _.allocator.free(keys); } }
            for (k of keys) {
                state.markKnown(k) catch {
                    arena_ptr.deinit();
                    unsafe { _.allocator.destroy(arena_ptr); }
                    return RegistryResult.failure(RefError.outOfMemory());
                };
            }
        }

        const build_res = indexResources(
            &state,
            _.pending.items,
            _.options.retriever,
            _.options.include_meta_schemas,
        );
        if (build_res.isErr()) {
            arena_ptr.deinit();
            unsafe { _.allocator.destroy(arena_ptr); }
            return RegistryResult.failure(build_res.err);
        }

        return RegistryResult.success(Registry{
            parent_allocator: _.allocator,
            arena: arena_ptr,
            baseline: _.baseline,
            resolution_cache: SharedUriCache.fromCache(state.cache),
            index: state.index,
        });
    }
}

/// A prepared registry of JSON Schema resources, each indexed by its canonical URI
/// along with all nested subresources and anchors.
pub struct Registry {
    parent_allocator: std.mem.Allocator,
    arena: *std.heap.ArenaAllocator,
    baseline: (*const Registry)? = null,
    resolution_cache: SharedUriCache,
    index: RegistryIndex,

    /// Create a new `RegistryBuilder` for building a `Registry`.
    pub static fn new(allocator: std.mem.Allocator): RegistryBuilder {
        return RegistryBuilder.init(allocator);
    }

    /// Create a new `RegistryBuilder` configured with `opts`.
    pub static fn withOptions(allocator: std.mem.Allocator, opts: RegistryOptions): RegistryBuilder {
        return RegistryBuilder.withOptions(allocator, opts);
    }

    /// Create a prepared `Registry` pre-loaded with all 19 official JSON Schema meta-schemas
    /// (mirrors upstream `SPECIFICATIONS`).
    pub static fn fromMetaSchemas(allocator: std.mem.Allocator): RegistryResult {
        let builder = RegistryBuilder.init(allocator);
        defer builder.deinit();
        * = builder.withMetaSchemas();
        return builder.prepare();
    }

    /// Create a prepared `Registry` pre-loaded with the built-in meta-schemas for a single `Draft`.
    pub static fn fromDraftMetaSchemas(allocator: std.mem.Allocator, d: Draft): RegistryResult {
        let arena_ptr = unsafe { allocator.create(std.heap.ArenaAllocator) } catch {
            return RegistryResult.failure(RefError.outOfMemory());
        };
        arena_ptr.* = std.heap.ArenaAllocator.init(allocator);

        let state = BuildState.init(arena_ptr.allocator(), allocator, d, false, false);
        defer state.deinitScratch();

        const inj = injectBundledDraft(&state, d);
        if (inj.isErr()) {
            arena_ptr.deinit();
            unsafe { allocator.destroy(arena_ptr); }
            return RegistryResult.failure(inj.err);
        }

        return RegistryResult.success(Registry{
            parent_allocator: allocator,
            arena: arena_ptr,
            baseline: null,
            resolution_cache: SharedUriCache.fromCache(state.cache),
            index: state.index,
        });
    }

    /// Free all memory owned by this registry (index, URI cache, and internal arena).
    pub fn deinit(*_) {
        _.arena.deinit();
        _.parent_allocator.destroy(_.arena);
    }

    /// Start a builder that extends this registry as a read-only baseline.
    pub fn extend(*_, allocator: std.mem.Allocator): RegistryBuilder {
        return RegistryBuilder.fromRegistry(allocator, _);
    }

    /// Returns `true` if the registry contains a resource at `uri` (normalizing `uri` first).
    pub fn containsResource(allocator: std.mem.Allocator, uri: []const u8): bool {
        const parsed = fromStr(allocator, trimTrailingHash(uri));
        if (parsed.isErr()) return false;
        defer { unsafe { allocator.free(parsed.value); } }
        return _.resourceByUri(parsed.value) != null;
    }

    /// Look up a resource by its normalized canonical URI.
    pub fn resourceByUri(uri: []const u8): ResourceRef? {
        if (res := _.index.getResource(uri)) {
            return res;
        }
        if (base := _.baseline) {
            return base.resourceByUri(uri);
        }
        return null;
    }

    /// Look up an anchor by resource URI and anchor name.
    pub fn anchor(allocator: std.mem.Allocator, uri: []const u8, name: []const u8): AnchorResult {
        if (a := _.anchorExact(uri, name)) {
            return AnchorResult.success(a);
        }

        if (res := _.resourceByUri(uri)) {
            if (id_str := res.id()) {
                const canonical = fromStr(allocator, id_str);
                if (canonical.isErr()) {
                    return AnchorResult.failure(canonical.err);
                }
                defer { unsafe { allocator.free(canonical.value); } }
                if (a := _.anchorExact(canonical.value, name)) {
                    return AnchorResult.success(a);
                }
            }
        }

        if (std.mem.indexOfScalar(u8, name, '/') != null) {
            return AnchorResult.failure(RefError.invalidAnchor(name));
        }
        return AnchorResult.failure(RefError.noSuchAnchor(name));
    }

    fn anchorExact(uri: []const u8, name: []const u8): Anchor? {
        if (a := _.index.getAnchor(uri, name)) {
            return a;
        }
        if (base := _.baseline) {
            return base.anchorExact(uri, name);
        }
        return null;
    }

    /// Collect all dynamic anchor names visible at `uri` (including under its `$id` and baseline).
    pub fn dynamicAnchorNames(allocator: std.mem.Allocator, uri: []const u8): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);

        try _.collectDynamicAnchorsInto(allocator, uri, *out);

        if (res := _.resourceByUri(uri)) {
            if (id_str := res.id()) {
                if (!std.mem.eql(u8, id_str, uri)) {
                    const canonical = fromStr(allocator, id_str);
                    if (canonical.isOk()) {
                        defer { unsafe { allocator.free(canonical.value); } }
                        try _.collectDynamicAnchorsInto(allocator, canonical.value, *out);
                    }
                }
            }
        }

        return out.toOwnedSlice(allocator);
    }

    fn collectDynamicAnchorsInto(
        allocator: std.mem.Allocator,
        uri: []const u8,
        out: *std.ArrayList([]const u8),
    ): void! {
        const local = try _.index.dynamicAnchorNamesForUri(allocator, uri);
        defer { unsafe { allocator.free(local); } }
        for (name of local) {
            let exists = false;
            for (prev of out.items) {
                if (std.mem.eql(u8, prev, name)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try out.append(allocator, name);
            }
        }
        if (base := _.baseline) {
            try base.collectDynamicAnchorsInto(allocator, uri, out);
        }
    }

    /// Resolve `uri` against `base_uri` using the registry's URI resolution cache.
    pub fn resolveUri(allocator: std.mem.Allocator, base_uri: []const u8, uri: []const u8): UriStringResult {
        return _.resolution_cache.resolveAgainstAlloc(allocator, base_uri, uri);
    }

    /// Determine the `VocabularySet` active for `contents` under `draft`.
    pub fn findVocabulariesFor(allocator: std.mem.Allocator, draft: Draft, contents: JsonValue): VocabularySet {
        let declared: ([]const u8)? = null;
        if (contents.isObject()) {
            if (schema_val := contents.get("$schema")) {
                declared = schema_val.asString();
            }
        }
        return _.vocabulariesDeclared(allocator, draft, declared);
    }

    /// Determine the `VocabularySet` active for a declared `$schema` URI under `draft`.
    pub fn vocabulariesDeclared(
        allocator: std.mem.Allocator,
        draft: Draft,
        declared: ([]const u8)?,
    ): VocabularySet {
        const effective = if (decl := declared) Draft.fromSchemaUri(decl) else draft;
        if (effective == .Unknown) {
            if (spec_uri := declared) {
                const parsed = fromStr(allocator, stripFragmentStr(spec_uri));
                if (parsed.isOk()) {
                    defer { unsafe { allocator.free(parsed.value); } }
                    if (res := _.resourceByUri(parsed.value)) {
                        const found = findVocabularies(allocator, res.contents);
                        if (found.isOk() && found.has_value) {
                            return found.value;
                        }
                    }
                }
            }
            return Draft.Unknown.defaultVocabularies(allocator);
        }
        return draft.defaultVocabularies(allocator);
    }

    /// Number of resources indexed directly in this registry (excluding baseline).
    pub fn resourceCount(): usize {
        return _.index.resourceCount();
    }
}
