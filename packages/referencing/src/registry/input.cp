// packages/referencing/src/registry/input.cp
// Input normalization types (`PendingResource`, `ResourcePair`, `RegistryOptions`) for resources entering a registry.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Draft } from "../draft.cp";
import { Resource, ResourceRef } from "../resource.cp";
import { Retriever } from "../retriever.cp";

/// Kind of pending resource waiting to be indexed into a `Registry`.
pub enum PendingResourceKind {
    /// Raw JSON value whose draft will be detected from `$schema` (or default draft).
    Value,
    /// Pre-tagged `Resource` with an explicit `Draft`.
    Resource,
    /// Raw JSON text to be parsed during `prepare()`.
    JsonText,
}

/// A resource waiting to enter the registry during `RegistryBuilder.prepare()`.
pub struct PendingResource {
    kind: PendingResourceKind = .Value,
    uri: []const u8 = "",
    value: JsonValue = .{},
    draft: Draft = .Draft202012,
    has_explicit_draft: bool = false,
    json_text: []const u8 = "",

    pub static fn fromValue(uri: []const u8, val: JsonValue): PendingResource {
        return PendingResource{
            kind: .Value,
            uri: uri,
            value: val,
            draft: .Draft202012,
            has_explicit_draft: false,
            json_text: "",
        };
    }

    pub static fn fromResource(uri: []const u8, res: Resource): PendingResource {
        return PendingResource{
            kind: .Resource,
            uri: uri,
            value: res.contents,
            draft: res.draft,
            has_explicit_draft: true,
            json_text: "",
        };
    }

    pub static fn fromResourceRef(uri: []const u8, res: ResourceRef): PendingResource {
        return PendingResource{
            kind: .Resource,
            uri: uri,
            value: res.contents,
            draft: res.draft,
            has_explicit_draft: true,
            json_text: "",
        };
    }

    pub static fn fromJsonText(uri: []const u8, json_src: []const u8): PendingResource {
        return PendingResource{
            kind: .JsonText,
            uri: uri,
            value: .{},
            draft: .Draft202012,
            has_explicit_draft: false,
            json_text: json_src,
        };
    }

    pub static fn fromJsonTextWithDraft(uri: []const u8, json_src: []const u8, draft: Draft): PendingResource {
        return PendingResource{
            kind: .JsonText,
            uri: uri,
            value: .{},
            draft: draft,
            has_explicit_draft: true,
            json_text: json_src,
        };
    }
}

/// Pair of `(uri, Resource)` for batch insertion via `withResources`.
pub struct ResourcePair {
    uri: []const u8 = "",
    resource: Resource = .{},

    pub static fn init(uri: []const u8, resource: Resource): ResourcePair {
        return ResourcePair{
            uri: uri,
            resource: resource,
        };
    }

    pub static fn fromValue(uri: []const u8, val: JsonValue): ResourcePair {
        return ResourcePair{
            uri: uri,
            resource: Resource.fromContents(val),
        };
    }
}

/// Configuration options for building a `Registry`.
pub struct RegistryOptions {
    /// Optional default draft override when a schema omits `$schema`.
    draft: Draft? = null,
    /// Skip reference discovery in `then` and `else` without a sibling `if`.
    skip_ignored_conditionals: bool = false,
    /// Whether to retrieve the `$schema` of a resource whose draft is known.
    retrieve_known_draft_meta_schemas: bool = true,
    /// Pre-load all 19 built-in JSON Schema meta-schemas into the registry.
    include_meta_schemas: bool = false,
    /// External resource retriever.
    retriever: Retriever = Retriever.defaultRetriever(),

    pub static fn defaultOptions(): RegistryOptions {
        return RegistryOptions{};
    }

    pub static fn withDraft(d: Draft): RegistryOptions {
        return RegistryOptions{ draft: d };
    }

    pub static fn withMetaSchemas(): RegistryOptions {
        return RegistryOptions{ include_meta_schemas: true };
    }

    pub static fn withRetriever(r: Retriever): RegistryOptions {
        return RegistryOptions{ retriever: r };
    }
}
