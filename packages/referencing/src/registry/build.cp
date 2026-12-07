// packages/referencing/src/registry/build.cp
// Schema crawling, subresource/anchor discovery, external `$ref`/`$schema` retrieval,
// and bundled meta-schema injection during `RegistryBuilder.prepare()`.

const std = @import("std");
import { JsonValue, JSON } from "cap:json";
import { Draft } from "../draft.cp";
import { RefError, VoidResult } from "../error.cp";
import { Retriever } from "../retriever.cp";
import { UriCache } from "../cache.cp";
import { fromStr, resolveAgainst, splitFragment, trimTrailingHash, stripFragmentStr } from "../uri.cp";
import { isIgnoredConditionalBranch } from "../spec/mod.cp";
import { metasForDraft, bundledMetaSchemaDraft, allMetaSchemas, MetaSchemaEntry } from "../meta.cp";
import { PendingResource } from "./input.cp";
import { RegistryIndex } from "./index.cp";

/// Reason an external URI was queued for retrieval.
pub enum ReferenceKind {
    /// Referenced via `$ref` or `$dynamicRef` (retrieval failure is fatal).
    Ref,
    /// Referenced via `$schema` (retrieval failure may be tolerated for known drafts).
    Schema,
}

/// An external resource URI discovered during crawling that needs to be fetched.
pub struct CrawlTask {
    uri: []const u8 = "",
    kind: ReferenceKind = .Ref,
}

/// Stored document record in the build pass.
pub struct StoredDoc {
    uri: []const u8 = "",
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,
}

/// Mutable build state used during `indexResources`.
pub struct BuildState {
    /// Arena allocator owned by the resulting `Registry` (holds parsed JSON & canonical URIs).
    arena: std.mem.Allocator,
    /// Scratch allocator for temporary crawl queues.
    scratch: std.mem.Allocator,
    /// Known resource URIs (already indexed or queued).
    known_resources: std.StringHashMap(void),
    /// Discovered external URIs to fetch via `Retriever` or bundled meta-schemas.
    external_queue: std.ArrayList(CrawlTask),
    /// Custom `$schema` URIs encountered (validated after retrieval).
    custom_metaschemas: std.ArrayList([]const u8),
    /// Set of bundled drafts already injected.
    injected_drafts: u8 = 0,
    /// Resulting lookup index.
    index: RegistryIndex,
    /// URI resolution cache.
    cache: UriCache,
    /// Options.
    default_draft: Draft? = null,
    retrieve_known_draft_meta_schemas: bool = true,
    skip_ignored_conditionals: bool = false,

    pub static fn init(
        arena: std.mem.Allocator,
        scratch: std.mem.Allocator,
        default_draft: Draft?,
        retrieve_known_draft_meta_schemas: bool,
        skip_ignored_conditionals: bool,
    ): BuildState {
        return BuildState{
            arena: arena,
            scratch: scratch,
            known_resources: std.StringHashMap(void).init(scratch),
            external_queue: std.ArrayList(CrawlTask).empty,
            custom_metaschemas: std.ArrayList([]const u8).empty,
            injected_drafts: 0,
            index: RegistryIndex.init(arena),
            cache: UriCache.init(arena),
            default_draft: default_draft,
            retrieve_known_draft_meta_schemas: retrieve_known_draft_meta_schemas,
            skip_ignored_conditionals: skip_ignored_conditionals,
        };
    }

    pub fn deinitScratch(*_) {
        _.known_resources.deinit();
        _.external_queue.deinit(_.scratch);
        _.custom_metaschemas.deinit(_.scratch);
    }

    pub fn isKnown(uri: []const u8): bool {
        return _.known_resources.contains(uri);
    }

    pub fn markKnown(*_, uri: []const u8): void! {
        if (_.known_resources.contains(uri)) return;
        const dup = try _.arena.dupe(u8, uri);
        try _.known_resources.put(dup, {});
    }

    pub fn enqueueExternal(*_, uri: []const u8, kind: ReferenceKind): void! {
        if (_.known_resources.contains(uri)) return;
        const dup = try _.arena.dupe(u8, uri);
        try _.external_queue.append(_.scratch, CrawlTask{
            uri: dup,
            kind: kind,
        });
    }

    pub fn recordCustomMetaschema(*_, uri: []const u8): void! {
        for (existing of _.custom_metaschemas.items) {
            if (std.mem.eql(u8, existing, uri)) return;
        }
        const dup = try _.arena.dupe(u8, uri);
        try _.custom_metaschemas.append(_.scratch, dup);
    }

    pub fn isDraftInjected(draft: Draft): bool {
        const bit: u8 = (@as(u8, 1)) << @as(u3, @truncate(draft.ord()));
        return (_.injected_drafts & bit) != 0;
    }

    pub fn markDraftInjected(*_, draft: Draft) {
        const bit: u8 = (@as(u8, 1)) << @as(u3, @truncate(draft.ord()));
        _.injected_drafts |= bit;
    }
}

/// Resolve a subresource `$id` / `id` against `base_uri` using the build cache.
pub fn resolveSubresourceId(
    state: *BuildState,
    base_uri: []const u8,
    raw_id: []const u8,
): ResolvedIdResult {
    const trimmed = trimTrailingHash(raw_id);
    const res = state.cache.resolveAgainst(base_uri, trimmed);
    if (res.isErr()) {
        return ResolvedIdResult.failure(res.err);
    }
    const clean = trimTrailingHash(res.uri);
    return ResolvedIdResult.success(clean);
}

/// Result of resolving a subresource identifier.
pub struct ResolvedIdResult {
    ok: bool = true,
    uri: []const u8 = "",
    err: RefError = .{},

    pub static fn success(u: []const u8): ResolvedIdResult {
        return ResolvedIdResult{ ok: true, uri: u, err: RefError.none() };
    }

    pub static fn failure(e: RefError): ResolvedIdResult {
        return ResolvedIdResult{ ok: false, uri: "", err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Recursively crawl a JSON Schema value, registering all embedded subresources (`$id`/`id`),
/// anchors (`$anchor`, `$dynamicAnchor`, legacy `#anchor`), and discovering external `$ref`/`$schema` URIs.
pub fn crawlSchema(
    state: *BuildState,
    base_uri: []const u8,
    contents: JsonValue,
    parent_draft: Draft,
    is_root: bool,
): VoidResult {
    if (!contents.isObject()) {
        return VoidResult.success();
    }

    // Detect draft for this schema object (a `$schema` switches draft)
    const draft = parent_draft.detect(contents);
    const analysis = draft.analyzeObject(contents);

    let current_base = base_uri;
    let has_new_id = false;

    if (raw_id := analysis.id) {
        const resolved = resolveSubresourceId(state, base_uri, raw_id);
        if (resolved.isErr()) {
            return VoidResult.failure(resolved.err);
        }
        current_base = resolved.uri;
        has_new_id = true;
        state.markKnown(current_base) catch return VoidResult.failure(RefError.outOfMemory());
    }

    // Register subresource if it introduced a new ID (or is root, or has anchors)
    if (has_new_id || analysis.has_anchor) {
        state.index.registerSubresource(current_base, draft, has_new_id, contents) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };
    }

    // Also register root if this is the top-level document and its `$id` differed from retrieval URI
    if (is_root && !has_new_id) {
        state.index.registerDocument(current_base, contents, draft) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };
    }

    // Handle `$schema` meta-schema reference
    if (meta_uri := analysis.meta_schema) {
        const meta_draft = Draft.fromSchemaUri(meta_uri);
        if (meta_draft == .Unknown) {
            const parsed_meta = fromStr(state.arena, stripFragmentStr(meta_uri));
            if (parsed_meta.isOk()) {
                state.recordCustomMetaschema(parsed_meta.value) catch return VoidResult.failure(RefError.outOfMemory());
                state.enqueueExternal(parsed_meta.value, .Schema) catch return VoidResult.failure(RefError.outOfMemory());
            }
        } else if (state.retrieve_known_draft_meta_schemas) {
            const parsed_meta = fromStr(state.arena, stripFragmentStr(meta_uri));
            if (parsed_meta.isOk()) {
                state.enqueueExternal(parsed_meta.value, .Schema) catch return VoidResult.failure(RefError.outOfMemory());
            }
        }
    }

    // Handle `$ref` and `$dynamicRef` external URI discovery
    if (ref_str := analysis.dollar_ref) {
        const ref_res = recordRefTarget(state, current_base, ref_str);
        if (ref_res.isErr()) return ref_res;
    }
    if (dyn_val := contents.get("$dynamicRef")) {
        if (dyn_str := dyn_val.asString()) {
            const dyn_res = recordRefTarget(state, current_base, dyn_str);
            if (dyn_res.isErr()) return dyn_res;
        }
    }

    // Traverse child subschemas according to draft rules
    const child_entries = draft.childEntriesOf(state.scratch, contents) catch {
        return VoidResult.failure(RefError.outOfMemory());
    };
    defer state.scratch.free(child_entries);

    for (entry of child_entries) {
        if (state.skip_ignored_conditionals && isIgnoredConditionalBranch(contents, entry.keyword)) {
            continue;
        }
        const child_res = crawlSchema(state, current_base, entry.value, draft, false);
        if (child_res.isErr()) return child_res;
    }

    return VoidResult.success();
}

/// Inspect a `$ref` or `$dynamicRef` target and queue its document URI if external.
fn recordRefTarget(
    state: *BuildState,
    base_uri: []const u8,
    ref_str: []const u8,
): VoidResult {
    // Fragment-only reference stays within current document
    if (ref_str.len == 0 || ref_str[0] == '#') {
        return VoidResult.success();
    }

    const split = splitFragment(ref_str);
    if (split.uri.len == 0) {
        return VoidResult.success();
    }

    const resolved = state.cache.resolveAgainst(base_uri, split.uri);
    if (resolved.isErr()) {
        return VoidResult.failure(resolved.err);
    }

    const target_uri = stripFragmentStr(resolved.uri);
    if (!std.mem.eql(u8, target_uri, base_uri) && !state.isKnown(target_uri)) {
        state.enqueueExternal(target_uri, .Ref) catch return VoidResult.failure(RefError.outOfMemory());
    }
    return VoidResult.success();
}

/// Inject all bundled meta-schemas for `draft` into `state` and crawl them.
pub fn injectBundledDraft(state: *BuildState, draft: Draft): VoidResult {
    if (state.isDraftInjected(draft)) return VoidResult.success();
    state.markDraftInjected(draft);

    const metas = metasForDraft(draft);
    return injectMetaEntries(state, metas);
}

/// Inject all 19 bundled meta-schemas across all drafts.
pub fn injectAllMetaSchemas(state: *BuildState): VoidResult {
    const entries = allMetaSchemas();
    state.markDraftInjected(.Draft4);
    state.markDraftInjected(.Draft6);
    state.markDraftInjected(.Draft7);
    state.markDraftInjected(.Draft201909);
    state.markDraftInjected(.Draft202012);
    return injectMetaEntries(state, entries);
}

/// Parse, register, and crawl a slice of `MetaSchemaEntry` items.
fn injectMetaEntries(state: *BuildState, entries: []const MetaSchemaEntry): VoidResult {
    for (entry of entries) {
        const clean_uri = trimTrailingHash(entry.uri);
        const parsed_uri = fromStr(state.arena, clean_uri);
        if (parsed_uri.isErr()) return VoidResult.failure(parsed_uri.err);

        if (state.isKnown(parsed_uri.value)) continue;

        const doc = JSON.parse(state.arena, entry.json_src) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };
        state.markKnown(parsed_uri.value) catch return VoidResult.failure(RefError.outOfMemory());
        state.index.registerDocument(parsed_uri.value, doc, entry.draft) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };
        const crawl_res = crawlSchema(state, parsed_uri.value, doc, entry.draft, true);
        if (crawl_res.isErr()) return crawl_res;
    }
    return VoidResult.success();
}

/// Drain the external URI queue, injecting bundled meta-schemas or invoking `retriever`.
pub fn fetchExternalResources(
    state: *BuildState,
    retriever: Retriever,
): VoidResult {
    let idx: usize = 0;
    while (idx < state.external_queue.items.len) {
        const task = state.external_queue.items[idx];
        idx += 1;

        if (state.isKnown(task.uri)) continue;

        // 1. Check if this URI belongs to a bundled JSON Schema meta-schema
        if (bundled_draft := bundledMetaSchemaDraft(task.uri)) {
            const inj = injectBundledDraft(state, bundled_draft);
            if (inj.isErr()) return inj;
            if (state.isKnown(task.uri)) continue;
        }

        // 2. Otherwise attempt external retrieval
        const fetched = retriever.retrieve(state.arena, task.uri);
        if (fetched.isErr()) {
            // For `$schema` on known drafts, retrieval failure is ignored (mirrors upstream)
            if (task.kind == .Schema) {
                continue;
            }
            return VoidResult.failure(RefError.unretrievable(task.uri, fetched.err_msg));
        }

        const base_draft = state.default_draft ?? Draft.defaultDraft();
        const detected_draft = base_draft.detect(fetched.value);
        state.markKnown(task.uri) catch return VoidResult.failure(RefError.outOfMemory());
        state.index.registerDocument(task.uri, fetched.value, detected_draft) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };
        const crawl_res = crawlSchema(state, task.uri, fetched.value, detected_draft, true);
        if (crawl_res.isErr()) return crawl_res;
    }
    return VoidResult.success();
}

/// Validate that every custom `$schema` URI encountered during crawling was resolved into the registry.
pub fn validateCustomMetaschemas(state: *const BuildState): VoidResult {
    for (spec_uri of state.custom_metaschemas.items) {
        if (!state.isKnown(spec_uri)) {
            return VoidResult.failure(RefError.unknownSpecification(spec_uri));
        }
    }
    return VoidResult.success();
}

/// Full build pass: normalize pending resources, crawl subresources & anchors,
/// fetch external references, and validate custom meta-schemas.
pub fn indexResources(
    state: *BuildState,
    pending: []const PendingResource,
    retriever: Retriever,
    include_meta_schemas: bool,
): VoidResult {
    if (include_meta_schemas) {
        const meta_res = injectAllMetaSchemas(state);
        if (meta_res.isErr()) return meta_res;
    }

    // 1. Normalize and register all directly supplied resources first
    let docs = std.ArrayList(StoredDoc).empty;
    defer docs.deinit(state.scratch);

    for (item of pending) {
        const clean_uri = trimTrailingHash(item.uri);
        const parsed_uri = fromStr(state.arena, clean_uri);
        if (parsed_uri.isErr()) return VoidResult.failure(parsed_uri.err);

        let contents = item.value;
        if (item.kind == .JsonText) {
            contents = JSON.parse(state.arena, item.json_text) catch {
                return VoidResult.failure(RefError.cannotDetermineSpecification("invalid JSON document"));
            };
        }

        let draft = Draft.defaultDraft();
        if (item.has_explicit_draft) {
            draft = item.draft;
        } else {
            const base_draft = state.default_draft ?? Draft.defaultDraft();
            draft = base_draft.detect(contents);
        }

        state.markKnown(parsed_uri.value) catch return VoidResult.failure(RefError.outOfMemory());
        state.index.registerDocument(parsed_uri.value, contents, draft) catch {
            return VoidResult.failure(RefError.outOfMemory());
        };

        docs.append(state.scratch, StoredDoc{
            uri: parsed_uri.value,
            contents: contents,
            draft: draft,
        }) catch return VoidResult.failure(RefError.outOfMemory());
    }

    // 2. Crawl every registered root document
    for (doc of docs.items) {
        const crawl_res = crawlSchema(state, doc.uri, doc.contents, doc.draft, true);
        if (crawl_res.isErr()) return crawl_res;
    }

    // 3. Fetch any discovered external resources / bundled meta-schemas
    const fetch_res = fetchExternalResources(state, retriever);
    if (fetch_res.isErr()) return fetch_res;

    // 4. Validate custom meta-schemas
    return validateCustomMetaschemas(state);
}
