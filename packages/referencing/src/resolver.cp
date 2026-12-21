// packages/referencing/src/resolver.cp
// `Resolver`, `Resolved`, and `Target` for resolving `$ref`, `$dynamicRef`, `$recursiveRef`,
// JSON Pointers, and subresources against a prepared `Registry`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JsonValue } from "cap:json";
import { Draft } from "./draft.cp";
import { Anchor, AnchorKind } from "./anchor.cp";
import { ResourceRef } from "./resource.cp";
import { RefError } from "./error.cp";
import { List } from "./list.cp";
import { Segments } from "./segments.cp";
import { unescapeSegment, parseIndex } from "./pointer.cp";
import { VocabularySet } from "./vocabularies.cp";
import {
    fromStr,
    splitFragment,
    trimTrailingHash,
    percentDecodeUtf8,
    UriStringResult,
} from "./uri.cp";
import { Registry } from "./registry/mod.cp";

/// Discriminant for a pre-resolved `Target` before entering dynamic scope.
pub enum TargetKind {
    Resolved,
    DynamicAnchor,
}

/// A reference resolved by `Resolver.lookupTarget`, before entering the dynamic scope.
pub struct Target {
    allocator: std.mem.Allocator,
    document: []const u8 = "",
    kind: TargetKind = .Resolved,
    contents: JsonValue = .{},
    base_uri: []const u8 = "",
    draft: Draft = .Draft202012,
    anchor_name: []const u8 = "",
    anchor_resource: ResourceRef = .{},

    pub fn deinit(*_) {
        if (_.document.len > 0) {
            unsafe { _.allocator.free(_.document); }
            _.document = "";
        }
        if (_.base_uri.len > 0) {
            unsafe { _.allocator.free(_.base_uri); }
            _.base_uri = "";
        }
        if (_.anchor_name.len > 0) {
            unsafe { _.allocator.free(_.anchor_name); }
            _.anchor_name = "";
        }
    }

    pub fn getDocument(): []const u8 {
        return _.document;
    }

    pub fn isDynamicAnchor(): bool {
        return _.kind == .DynamicAnchor;
    }
}

/// Result of `Resolver.lookupTarget`.
pub struct TargetResult {
    ok: bool = true,
    value: Target = undefined,
    err: RefError = .{},

    pub static fn success(t: Target): TargetResult {
        return TargetResult{ ok: true, value: t, err: RefError.none() };
    }

    pub static fn failure(e: RefError): TargetResult {
        return TargetResult{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// A reference resolved to its JSON contents, updated `Resolver`, and active `Draft`.
pub struct Resolved {
    contents: JsonValue = .{},
    resolver: Resolver = undefined,
    draft: Draft = .Draft202012,

    pub static fn init(contents: JsonValue, resolver: Resolver, draft: Draft): Resolved {
        return Resolved{
            contents: contents,
            resolver: resolver,
            draft: draft,
        };
    }

    pub fn deinit(*_) {
        _.resolver.deinit();
    }

    pub fn getContents(): JsonValue {
        return _.contents;
    }

    pub fn getResolver(*_): *const Resolver {
        return &_.resolver;
    }

    pub fn getDraft(): Draft {
        return _.draft;
    }
}

/// Result of resolving a reference (`lookup`, `lookupDynamicRef`, `lookupRecursiveRef`, `pointerResolve`).
pub struct ResolvedResult {
    ok: bool = true,
    value: Resolved = undefined,
    err: RefError = .{},

    pub static fn success(r: Resolved): ResolvedResult {
        return ResolvedResult{ ok: true, value: r, err: RefError.none() };
    }

    pub static fn failure(e: RefError): ResolvedResult {
        return ResolvedResult{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Result of creating or descending into a subresource `Resolver`.
pub struct ResolverResult {
    ok: bool = true,
    value: Resolver = undefined,
    err: RefError = .{},

    pub static fn success(r: Resolver): ResolverResult {
        return ResolverResult{ ok: true, value: r, err: RefError.none() };
    }

    pub static fn failure(e: RefError): ResolverResult {
        return ResolverResult{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Check if a schema object declares `"$recursiveAnchor": true` (Draft 2019-09).
pub fn hasRecursiveAnchor(contents: JsonValue): bool {
    if (!contents.isObject()) return false;
    const val = contents.get("$recursiveAnchor") ?? return false;
    return (val.asBool() ?? false) == true;
}

/// A JSON Schema reference resolver bound to a `Registry`, base URI, and dynamic scope stack.
pub struct Resolver {
    allocator: std.mem.Allocator,
    registry: *const Registry,
    base_uri: []const u8 = "",
    scopes: List,

    /// Create a new `Resolver` rooted at `base_uri` (normalizes `base_uri` against `json-schema:///`).
    pub static fn init(
        allocator: std.mem.Allocator,
        registry: *const Registry,
        base_uri: []const u8,
    ): ResolverResult {
        const parsed = fromStr(allocator, trimTrailingHash(base_uri));
        if (parsed.isErr()) {
            return ResolverResult.failure(parsed.err);
        }
        return ResolverResult.success(Resolver{
            allocator: allocator,
            registry: registry,
            base_uri: parsed.value,
            scopes: List.init(allocator),
        });
    }

    /// Create a new `Resolver` with a pre-normalized `base_uri` and explicit `scopes` list.
    static fn initRaw(
        allocator: std.mem.Allocator,
        registry: *const Registry,
        owned_base_uri: []const u8,
        scopes: List,
    ): Resolver {
        return Resolver{
            allocator: allocator,
            registry: registry,
            base_uri: owned_base_uri,
            scopes: scopes,
        };
    }

    pub fn deinit(*_) {
        if (_.base_uri.len > 0) {
            unsafe { _.allocator.free(_.base_uri); }
            _.base_uri = "";
        }
        _.scopes.deinit();
    }

    pub fn clone(): Resolver! {
        const uri_dup = try unsafe { _.allocator.dupe(u8, _.base_uri) };
        errdefer { unsafe { _.allocator.free(uri_dup); } }
        const scopes_dup = try _.scopes.clone();
        return Resolver{
            allocator: _.allocator,
            registry: _.registry,
            base_uri: uri_dup,
            scopes: scopes_dup,
        };
    }

    pub fn equals(other: Resolver): bool {
        return std.mem.eql(u8, _.base_uri, other.base_uri);
    }

    /// Returns the current base URI of this resolver.
    pub fn baseUri(): []const u8 {
        return _.base_uri;
    }

    /// Returns a cloned copy of the dynamic scope list (innermost first).
    pub fn dynamicScope(): List! {
        return _.scopes.clone();
    }

    /// Returns a borrowed view of the dynamic scope list.
    pub fn dynamicScopeRef(*_): *const List {
        return &_.scopes;
    }

    /// Resolve a `$ref` reference to the resource it points to.
    pub fn lookup(reference: []const u8): ResolvedResult {
        let target_res = _.lookupTarget(reference);
        if (target_res.isErr()) {
            return ResolvedResult.failure(target_res.err);
        }
        defer target_res.value.deinit();
        return _.enter(target_res.value);
    }

    /// Resolve a `$dynamicRef` to the resource it points to, honoring dynamic scope.
    pub fn lookupDynamicRef(reference: []const u8): ResolvedResult {
        let target_res = _.lookupTarget(reference);
        if (target_res.isErr()) {
            return ResolvedResult.failure(target_res.err);
        }
        defer target_res.value.deinit();
        return _.enterDynamicRef(target_res.value);
    }

    /// Convenience helper: resolve a `$dynamicAnchor` by bare anchor name (e.g. `"node"` or `"#node"`).
    pub fn lookupDynamicAnchor(name: []const u8): ResolvedResult {
        if (name.len > 0 && name[0] == '#') {
            return _.lookupDynamicRef(name);
        }
        let buf = OwnedBytes.init(_.allocator);
        buf.appendByte('#') catch return ResolvedResult.failure(RefError.outOfMemory());
        buf.appendSlice(name) catch return ResolvedResult.failure(RefError.outOfMemory());
        return _.lookupDynamicRef(buf.items);
    }

    /// Resolve a reference to an intermediate `Target` before entering dynamic scope.
    pub fn lookupTarget(reference: []const u8): TargetResult {
        let doc_uri: []u8 = "";
        let fragment: []const u8 = "";

        if (reference.len > 0 && reference[0] == '#') {
            doc_uri = unsafe { _.allocator.dupe(u8, _.base_uri) } catch {
                return TargetResult.failure(RefError.outOfMemory());
            };
            fragment = reference[1..];
        } else {
            const split = splitFragment(reference);
            const resolved_uri = _.registry.resolveUri(_.allocator, _.base_uri, split.uri);
            if (resolved_uri.isErr()) {
                return TargetResult.failure(resolved_uri.err);
            }
            doc_uri = resolved_uri.value;
            fragment = split.fragment;
        }
        errdefer { unsafe { _.allocator.free(doc_uri); } }

        const retrieved_opt = _.registry.resourceByUri(doc_uri);
        if (retrieved_opt == null) {
            const err = RefError.unretrievable(
                doc_uri,
                "Retrieving external resources is not supported once the registry is populated",
            );
            unsafe { _.allocator.free(doc_uri); }
            return TargetResult.failure(err);
        }
        const retrieved = retrieved_opt.?;

        // Under its retrieval URI, a resource is based at its canonical `$id` if registered.
        if (id_str := retrieved.id()) {
            const canonical_res = _.registry.resolveUri(_.allocator, doc_uri, id_str);
            if (canonical_res.isOk()) {
                const canonical = canonical_res.value;
                if (canon_res := _.registry.resourceByUri(canonical)) {
                    if (canon_res.contents.equals(retrieved.contents)) {
                        unsafe { _.allocator.free(doc_uri); }
                        doc_uri = canonical;
                    } else {
                        unsafe { _.allocator.free(canonical); }
                    }
                } else {
                    unsafe { _.allocator.free(canonical); }
                }
            }
        }

        // Case 1: JSON Pointer fragment (`#/foo/bar`)
        if (fragment.len > 0 && fragment[0] == '/') {
            let evolved = _.evolve(doc_uri) catch {
                unsafe { _.allocator.free(doc_uri); }
                return TargetResult.failure(RefError.outOfMemory());
            };
            defer evolved.deinit();

            let ptr_res = evolved.pointerResolve(retrieved, fragment);
            if (ptr_res.isErr()) {
                unsafe { _.allocator.free(doc_uri); }
                return TargetResult.failure(ptr_res.err);
            }
            defer ptr_res.value.deinit();

            const base_copy = unsafe { _.allocator.dupe(u8, ptr_res.value.resolver.base_uri) } catch {
                unsafe { _.allocator.free(doc_uri); }
                return TargetResult.failure(RefError.outOfMemory());
            };
            return TargetResult.success(Target{
                allocator: _.allocator,
                document: doc_uri,
                kind: .Resolved,
                contents: ptr_res.value.contents,
                base_uri: base_copy,
                draft: ptr_res.value.draft,
                anchor_name: "",
                anchor_resource: .{},
            });
        }

        // Case 2: Named anchor fragment (`#myAnchor`)
        if (fragment.len > 0) {
            const anchor_res = _.registry.anchor(_.allocator, doc_uri, fragment);
            if (anchor_res.isErr()) {
                unsafe { _.allocator.free(doc_uri); }
                return TargetResult.failure(anchor_res.err);
            }
            const a = anchor_res.value;
            if (a.kind == .Default) {
                const base_copy = unsafe { _.allocator.dupe(u8, doc_uri) } catch {
                    unsafe { _.allocator.free(doc_uri); }
                    return TargetResult.failure(RefError.outOfMemory());
                };
                return TargetResult.success(Target{
                    allocator: _.allocator,
                    document: doc_uri,
                    kind: .Resolved,
                    contents: a.contents,
                    base_uri: base_copy,
                    draft: a.draft,
                    anchor_name: "",
                    anchor_resource: .{},
                });
            }
            // Dynamic anchor
            const name_copy = unsafe { _.allocator.dupe(u8, a.name) } catch {
                unsafe { _.allocator.free(doc_uri); }
                return TargetResult.failure(RefError.outOfMemory());
            };
            return TargetResult.success(Target{
                allocator: _.allocator,
                document: doc_uri,
                kind: .DynamicAnchor,
                contents: a.contents,
                base_uri: "",
                draft: a.draft,
                anchor_name: name_copy,
                anchor_resource: ResourceRef.init(a.contents, a.draft),
            });
        }

        // Case 3: Whole document (empty fragment)
        const base_copy = unsafe { _.allocator.dupe(u8, doc_uri) } catch {
            unsafe { _.allocator.free(doc_uri); }
            return TargetResult.failure(RefError.outOfMemory());
        };
        return TargetResult.success(Target{
            allocator: _.allocator,
            document: doc_uri,
            kind: .Resolved,
            contents: retrieved.contents,
            base_uri: base_copy,
            draft: retrieved.draft,
            anchor_name: "",
            anchor_resource: .{},
        });
    }

    /// Enter a `Target` as `$ref` does (ignores dynamic scope for dynamic anchors).
    pub fn enter(target: Target): ResolvedResult {
        if (target.kind == .Resolved) {
            const leaves = !std.mem.eql(u8, target.document, _.base_uri) ||
                !std.mem.eql(u8, target.base_uri, target.document);
            const next_resolver = _.moved(target.base_uri, leaves) catch {
                return ResolvedResult.failure(RefError.outOfMemory());
            };
            return ResolvedResult.success(Resolved.init(target.contents, next_resolver, target.draft));
        }

        // DynamicAnchor entered via plain `$ref` resolves lexically
        const next_resolver = _.evolve(target.document) catch {
            return ResolvedResult.failure(RefError.outOfMemory());
        };
        return ResolvedResult.success(Resolved.init(
            target.anchor_resource.contents,
            next_resolver,
            target.anchor_resource.draft,
        ));
    }

    /// Enter a `Target` as `$dynamicRef` does: resolves dynamic anchors to the outermost
    /// resource in the dynamic scope declaring a `$dynamicAnchor` of the same name.
    pub fn enterDynamicRef(target: Target): ResolvedResult {
        if (target.kind == .Resolved) {
            return _.enter(target);
        }

        let last_resource = target.anchor_resource;
        let found_in: ([]const u8)? = null;

        // Check current base URI first (innermost), then walk scopes from innermost to outermost.
        // The last match encountered is the outermost matching `$dynamicAnchor`.
        const self_anchor = _.registry.anchor(_.allocator, _.base_uri, target.anchor_name);
        if (self_anchor.isOk()) {
            if (self_anchor.value.kind == .Dynamic) {
                last_resource = ResourceRef.init(self_anchor.value.contents, self_anchor.value.draft);
                found_in = _.base_uri;
            }
        } else if (!self_anchor.err.isNoSuchAnchor()) {
            return ResolvedResult.failure(self_anchor.err);
        }

        let it = _.scopes.iter();
        while (scope_uri := it.next()) {
            const a_res = _.registry.anchor(_.allocator, scope_uri, target.anchor_name);
            if (a_res.isOk()) {
                if (a_res.value.kind == .Dynamic) {
                    last_resource = ResourceRef.init(a_res.value.contents, a_res.value.draft);
                    found_in = scope_uri;
                }
            } else if (!a_res.err.isNoSuchAnchor()) {
                return ResolvedResult.failure(a_res.err);
            }
        }

        const landed_uri = found_in ?? target.document;
        let landed_resolver = _.dynamicRefLandsIn(landed_uri) catch {
            return ResolvedResult.failure(RefError.outOfMemory());
        };
        defer landed_resolver.deinit();

        const final_resolver = landed_resolver.inSubresource(last_resource);
        if (final_resolver.isErr()) {
            return ResolvedResult.failure(final_resolver.err);
        }

        return ResolvedResult.success(Resolved.init(
            last_resource.contents,
            final_resolver.value,
            last_resource.draft,
        ));
    }

    /// Resolve a `$recursiveRef` (`#`) per JSON Schema Draft 2019-09.
    /// Resolves `"#"`, and if that resource has `$recursiveAnchor: true`, walks the dynamic scope
    /// to find the outermost resource with `$recursiveAnchor: true`.
    pub fn lookupRecursiveRef(): ResolvedResult {
        let resolved = _.lookup("#");
        if (resolved.isErr()) return resolved;

        if (hasRecursiveAnchor(resolved.value.contents)) {
            let it = _.scopes.iter();
            while (scope_uri := it.next()) {
                const next = _.lookup(scope_uri);
                if (next.isErr()) {
                    resolved.value.deinit();
                    return next;
                }
                if (hasRecursiveAnchor(next.value.contents)) {
                    resolved.value.deinit();
                    resolved = next;
                } else {
                    let drop_next = next.value;
                    drop_next.deinit();
                }
            }
        }
        return resolved;
    }

    /// Create a resolver for a subresource (updating `base_uri` if it declares an `$id`/`id`).
    pub fn inSubresource(subresource: ResourceRef): ResolverResult {
        if (id_str := subresource.id()) {
            const next_uri = _.registry.resolveUri(_.allocator, _.base_uri, id_str);
            if (next_uri.isErr()) {
                return ResolverResult.failure(next_uri.err);
            }
            const scopes_dup = _.scopes.clone() catch {
                unsafe { _.allocator.free(next_uri.value); }
                return ResolverResult.failure(RefError.outOfMemory());
            };
            return ResolverResult.success(Resolver.initRaw(
                _.allocator,
                _.registry,
                next_uri.value,
                scopes_dup,
            ));
        }
        const cloned = _.clone() catch return ResolverResult.failure(RefError.outOfMemory());
        return ResolverResult.success(cloned);
    }

    /// Descend into a subschema during evaluation; if its `$id` starts a new resource,
    /// the enclosing resource joins the dynamic scope.
    pub fn descendInto(subresource: ResourceRef): ResolverResult {
        const id_opt = subresource.id();
        if (id_opt == null) {
            const cloned = _.clone() catch return ResolverResult.failure(RefError.outOfMemory());
            return ResolverResult.success(cloned);
        }
        const id_str = id_opt.?;
        const next_uri = _.registry.resolveUri(_.allocator, _.base_uri, id_str);
        if (next_uri.isErr()) {
            return ResolverResult.failure(next_uri.err);
        }

        const same_uri = std.mem.eql(u8, next_uri.value, _.base_uri);
        const already_head = if (h := _.scopes.head()) std.mem.eql(u8, h, _.base_uri) else false;

        let next_scopes = if (same_uri || already_head)
            (_.scopes.clone() catch {
                unsafe { _.allocator.free(next_uri.value); }
                return ResolverResult.failure(RefError.outOfMemory());
            })
        else
            (_.scopes.pushFront(_.base_uri) catch {
                unsafe { _.allocator.free(next_uri.value); }
                return ResolverResult.failure(RefError.outOfMemory());
            });

        return ResolverResult.success(Resolver.initRaw(
            _.allocator,
            _.registry,
            next_uri.value,
            next_scopes,
        ));
    }

    /// Enter this resolver's own resource into an empty dynamic scope.
    pub fn inDynamicScope(): Resolver! {
        return _.evolve(_.base_uri);
    }

    /// Resolver for a `$dynamicRef` that landed in `landed_uri`.
    fn dynamicRefLandsIn(landed_uri: []const u8): Resolver! {
        const leaves = !std.mem.eql(u8, landed_uri, _.base_uri) && _.addsDynamicAnchors();
        return _.moved(landed_uri, leaves);
    }

    /// Whether the resource at `_.base_uri` declares a `$dynamicAnchor` not yet declared in `_.scopes`.
    fn addsDynamicAnchors(): bool {
        const names = _.registry.dynamicAnchorNames(_.allocator, _.base_uri) catch return false;
        defer { unsafe { _.allocator.free(names); } }
        for (name of names) {
            if (!_.declaresDynamicAnchor(_.scopes, name)) {
                return true;
            }
        }
        return false;
    }

    /// Whether any resource in `scope` declares a `$dynamicAnchor` named `name`.
    fn declaresDynamicAnchor(scope: List, name: []const u8): bool {
        let it = scope.iter();
        while (uri := it.next()) {
            const res = _.registry.anchor(_.allocator, uri, name);
            if (res.isOk() && res.value.kind == .Dynamic) {
                return true;
            }
        }
        return false;
    }

    /// Whether every `$dynamicRef` resolves alike in `outer` and in this resolver's dynamic scope.
    pub fn bindsDynamicAnchorsLike(outer: List): bool {
        let added = _.scopes.prefixBefore(outer) ?? return false;
        while (uri := added.next()) {
            if (outer.contains(uri)) continue;
            const names = _.registry.dynamicAnchorNames(_.allocator, uri) catch return false;
            defer { unsafe { _.allocator.free(names); } }
            for (name of names) {
                if (!_.declaresDynamicAnchor(outer, name)) {
                    return false;
                }
            }
        }
        return true;
    }

    fn evolve(next_base_uri: []const u8): Resolver! {
        const leaves = !std.mem.eql(u8, next_base_uri, _.base_uri);
        return _.moved(next_base_uri, leaves);
    }

    fn moved(next_base_uri: []const u8, leaves: bool): Resolver! {
        const uri_dup = try unsafe { _.allocator.dupe(u8, next_base_uri) };
        errdefer { unsafe { _.allocator.free(uri_dup); } }
        if (_.base_uri.len > 0 && (_.scopes.isEmpty() || leaves)) {
            const next_scopes = try _.scopes.pushFront(_.base_uri);
            return Resolver.initRaw(_.allocator, _.registry, uri_dup, next_scopes);
        }
        const next_scopes = try _.scopes.clone();
        return Resolver.initRaw(_.allocator, _.registry, uri_dup, next_scopes);
    }

    /// Resolve a URI reference against `base` via the underlying registry cache.
    pub fn resolveUri(base: []const u8, uri: []const u8): UriStringResult {
        return _.registry.resolveUri(_.allocator, base, uri);
    }

    /// Find the active `VocabularySet` for `contents` under `draft`.
    pub fn findVocabularies(draft: Draft, contents: JsonValue): VocabularySet {
        if (contents.isObject() && contents.get("$schema") != null) {
            return _.registry.findVocabulariesFor(_.allocator, draft, contents);
        }
        if (res := _.registry.resourceByUri(_.base_uri)) {
            return _.registry.findVocabulariesFor(_.allocator, draft, res.contents);
        }
        return _.registry.findVocabulariesFor(_.allocator, draft, contents);
    }

    /// Resolve an RFC 6901 JSON Pointer (`ptr`, starting with `/`) against `resource`,
    /// tracking `$schema` draft switches and embedded `$id`/`id` subresources along the way.
    /// Mirrors upstream `ResourceRef::pointer`.
    pub fn pointerResolve(resource: ResourceRef, ptr: []const u8): ResolvedResult {
        if (ptr.len == 0) {
            const cloned = _.clone() catch return ResolvedResult.failure(RefError.outOfMemory());
            return ResolvedResult.success(Resolved.init(resource.contents, cloned, resource.draft));
        }
        if (ptr[0] != '/') {
            return ResolvedResult.failure(RefError.pointerToNowhere(ptr));
        }

        const decoded_res = percentDecodeUtf8(_.allocator, ptr, ptr[1..]);
        if (decoded_res.isErr()) {
            return ResolvedResult.failure(decoded_res.err);
        }
        const decoded = decoded_res.value;
        defer { unsafe { _.allocator.free(decoded); } }

        let contents = resource.contents;
        let draft = resource.draft;
        let cur_resolver = _.clone() catch return ResolvedResult.failure(RefError.outOfMemory());
        let segments = Segments.init(_.allocator);
        defer segments.deinit();

        let pos: usize = 0;
        while (true) {
            let next_slash = pos;
            while (next_slash < decoded.len && decoded[next_slash] != '/') {
                next_slash += 1;
            }
            const raw_seg = decoded[pos..next_slash];

            if (contents.isArray()) {
                const idx_opt = parseIndex(raw_seg);
                if (idx_opt == null) {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(
                        RefError.invalidArrayIndex(ptr, raw_seg, "invalid integer array index"),
                    );
                }
                const idx = idx_opt.?;
                const next_opt = contents.getIndex(idx);
                if (next_opt == null) {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(RefError.pointerToNowhere(ptr));
                }
                contents = next_opt.?;
                segments.pushIndex(idx) catch {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(RefError.outOfMemory());
                };
            } else {
                const unescaped = unescapeSegment(_.allocator, raw_seg) catch {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(RefError.outOfMemory());
                };
                defer { unsafe { _.allocator.free(unescaped); } }
                const next_opt = contents.get(unescaped);
                if (next_opt == null) {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(RefError.pointerToNowhere(ptr));
                }
                contents = next_opt.?;
                segments.pushKeyCopy(unescaped) catch {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(RefError.outOfMemory());
                };
            }

            if (draft.isSubschema(segments, contents)) {
                const own_draft = draft.detect(contents);
                const sub_res = cur_resolver.inSubresource(ResourceRef.init(contents, own_draft));
                if (sub_res.isErr()) {
                    cur_resolver.deinit();
                    return ResolvedResult.failure(sub_res.err);
                }
                const new_resolver = sub_res.value;
                if (!new_resolver.equals(cur_resolver) || own_draft != draft) {
                    segments.clear();
                }
                cur_resolver.deinit();
                cur_resolver = new_resolver;
                draft = own_draft;
            }

            if (next_slash >= decoded.len) break;
            pos = next_slash + 1;
        }

        return ResolvedResult.success(Resolved.init(contents, cur_resolver, draft));
    }

    /// Format debug representation matching upstream `Resolver` Debug output:
    /// `Resolver { base_uri: "...", scopes: "[...]" }`.
    pub fn formatDebug(allocator: std.mem.Allocator): ([]u8)! {
        const scopes_str = try _.scopes.formatAlloc(allocator);
        defer { unsafe { allocator.free(scopes_str); } }
        return std.fmt.allocPrint(
            allocator,
            "Resolver {{ base_uri: \"{s}\", scopes: \"{s}\" }}",
            .{ _.base_uri, scopes_str },
        );
    }
}

/// Convenience helper: create a `Resolver` for `registry` rooted at `base_uri`.
pub fn resolverWithBaseUri(
    allocator: std.mem.Allocator,
    registry: *const Registry,
    base_uri: []const u8,
): ResolverResult {
    return Resolver.init(allocator, registry, base_uri);
}

/// Convenience helper: create a `Resolver` for `registry` rooted at the default URI (`json-schema:///`).
pub fn resolverFor(allocator: std.mem.Allocator, registry: *const Registry): ResolverResult {
    return Resolver.init(allocator, registry, "json-schema:///");
}
