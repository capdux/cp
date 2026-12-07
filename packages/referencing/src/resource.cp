// packages/referencing/src/resource.cp
// JSON Schema `Resource`, `ResourceRef`, and `InnerResource` representations.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Draft } from "./draft.cp";
import { AnchorList, anchorsIn } from "./anchor.cp";
import { trimTrailingHash } from "./uri.cp";
import { pointerResolve } from "./pointer.cp";

/// Inner representation of a schema document paired with its JSON Schema draft.
pub struct InnerResource {
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn init(contents: JsonValue, draft: Draft): InnerResource {
        return InnerResource{
            contents: contents,
            draft: draft,
        };
    }

    pub fn getContents(): JsonValue {
        return _.contents;
    }

    pub fn getDraft(): Draft {
        return _.draft;
    }

    pub fn id(): ([]const u8)? {
        if (raw := _.draft.idOf(_.contents)) {
            if (raw.len > 0 && raw[raw.len - 1] == '#') {
                return raw[0..raw.len - 1];
            }
            return raw;
        }
        return null;
    }

    pub fn equals(other: InnerResource): bool {
        return _.draft == other.draft && _.contents.equals(other.contents);
    }
}

/// An owned document with a concrete interpretation under a JSON Schema specification.
pub struct Resource {
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn init(contents: JsonValue, draft: Draft): Resource {
        return Resource{
            contents: contents,
            draft: draft,
        };
    }

    /// Create a resource whose draft comes from `$schema`, defaulting to Draft 2020-12 without one.
    /// Unknown `$schema` values are tagged as `Draft.Unknown`.
    pub static fn fromContents(contents: JsonValue): Resource {
        const detected = Draft.defaultDraft().detect(contents);
        return Resource{
            contents: contents,
            draft: detected,
        };
    }

    /// Create a resource explicitly tagged with `draft`.
    pub static fn withDraft(contents: JsonValue, draft: Draft): Resource {
        return Resource{
            contents: contents,
            draft: draft,
        };
    }

    /// Resource contents.
    pub fn getContents(): JsonValue {
        return _.contents;
    }

    /// JSON Schema draft under which this contents is interpreted.
    pub fn getDraft(): Draft {
        return _.draft;
    }

    /// Extract the canonical identifier (`id` or `$id`) with trailing `#` trimmed.
    pub fn id(): ([]const u8)? {
        if (raw := _.draft.idOf(_.contents)) {
            if (raw.len > 0 && raw[raw.len - 1] == '#') {
                return raw[0..raw.len - 1];
            }
            return raw;
        }
        return null;
    }

    /// Collect direct subresources of this resource under its draft.
    pub fn subresources(allocator: std.mem.Allocator): ([]JsonValue)! {
        return _.draft.subresourcesOf(allocator, _.contents);
    }

    /// Extract all anchors declared on this resource's root object.
    pub fn anchors(): AnchorList {
        return anchorsIn(_.draft, _.contents);
    }

    /// Resolve a simple RFC 6901 JSON Pointer directly against this resource's contents.
    pub fn pointer(ptr: []const u8): JsonValue? {
        return pointerResolve(_.contents, ptr);
    }

    /// Borrow as a lightweight `ResourceRef`.
    pub fn asRef(): ResourceRef {
        return ResourceRef.init(_.contents, _.draft);
    }

    /// Convert to `InnerResource`.
    pub fn intoInner(): InnerResource {
        return InnerResource.init(_.contents, _.draft);
    }

    pub fn equals(other: Resource): bool {
        return _.draft == other.draft && _.contents.equals(other.contents);
    }
}

/// A lightweight borrowed view of a JSON Schema document paired with its draft.
pub struct ResourceRef {
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn init(contents: JsonValue, draft: Draft): ResourceRef {
        return ResourceRef{
            contents: contents,
            draft: draft,
        };
    }

    /// Create a resource reference whose draft comes from `$schema`, Draft 2020-12 without one.
    pub static fn fromContents(contents: JsonValue): ResourceRef {
        const detected = Draft.defaultDraft().detect(contents);
        return ResourceRef{
            contents: contents,
            draft: detected,
        };
    }

    /// Create a resource reference explicitly tagged with `draft`.
    pub static fn withDraft(contents: JsonValue, draft: Draft): ResourceRef {
        return ResourceRef{
            contents: contents,
            draft: draft,
        };
    }

    pub fn getContents(): JsonValue {
        return _.contents;
    }

    pub fn getDraft(): Draft {
        return _.draft;
    }

    /// Extract the canonical identifier (`id` or `$id`) with trailing `#` trimmed.
    pub fn id(): ([]const u8)? {
        if (raw := _.draft.idOf(_.contents)) {
            if (raw.len > 0 && raw[raw.len - 1] == '#') {
                return raw[0..raw.len - 1];
            }
            return raw;
        }
        return null;
    }

    /// Collect direct subresources of this resource under its draft.
    pub fn subresources(allocator: std.mem.Allocator): ([]JsonValue)! {
        return _.draft.subresourcesOf(allocator, _.contents);
    }

    /// Extract all anchors declared on this resource's root object.
    pub fn anchors(): AnchorList {
        return anchorsIn(_.draft, _.contents);
    }

    /// Resolve a simple RFC 6901 JSON Pointer directly against this resource's contents.
    pub fn pointer(ptr: []const u8): JsonValue? {
        return pointerResolve(_.contents, ptr);
    }

    pub fn toOwned(): Resource {
        return Resource.init(_.contents, _.draft);
    }

    pub fn equals(other: ResourceRef): bool {
        return _.draft == other.draft && _.contents.equals(other.contents);
    }
}

/// Convenience helper: wrap `contents` in a `Resource` tagged with `draft`.
pub fn createResource(draft: Draft, contents: JsonValue): Resource {
    return Resource.withDraft(contents, draft);
}

/// Convenience helper: wrap `contents` in a `ResourceRef` tagged with `draft`.
pub fn createResourceRef(draft: Draft, contents: JsonValue): ResourceRef {
    return ResourceRef.withDraft(contents, draft);
}
