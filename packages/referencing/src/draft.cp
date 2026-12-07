// packages/referencing/src/draft.cp
// JSON Schema specification versions (`Draft`) and draft-specific dispatch.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Segments } from "./segments.cp";
import { trimTrailingHash } from "./uri.cp";
import {
    VocabularySet,
    DRAFT_2019_09_VOCABULARIES,
    DRAFT_2020_12_VOCABULARIES,
} from "./vocabularies.cp";
import {
    Children,
    ObjectAnalysis,
    ChildEntry,
    analyzeObjectClassic,
    analyzeObjectModern,
    collectChildEntries,
} from "./spec/mod.cp";
import {
    DRAFT4,
    DRAFT6,
    DRAFT7,
    DRAFT201909,
    DRAFT202012,
    dollarId,
    legacyDollarId,
    legacyId,
} from "./spec/ids.cp";
import * as draft4 from "./spec/draft4.cp";
import * as draft6 from "./spec/draft6.cp";
import * as draft7 from "./spec/draft7.cp";
import * as draft201909 from "./spec/draft201909.cp";
import * as draft202012 from "./spec/draft202012.cp";

/// JSON Schema specification versions.
pub enum Draft {
    /// JSON Schema Draft 4
    Draft4,
    /// JSON Schema Draft 6
    Draft6,
    /// JSON Schema Draft 7
    Draft7,
    /// JSON Schema Draft 2019-09
    Draft201909,
    /// JSON Schema Draft 2020-12 (default)
    Draft202012,
    /// A `$schema` naming a custom/unknown meta-schema; handled with Draft 2020-12 rules.
    Unknown,

    /// Default JSON Schema draft (Draft 2020-12).
    pub static fn defaultDraft(): Draft {
        return .Draft202012;
    }

    /// Numeric ordering of draft versions (Draft4=0 .. Draft202012=4, Unknown=5).
    pub fn ord(): u8 {
        return switch (_) {
            .Draft4 => 0,
            .Draft6 => 1,
            .Draft7 => 2,
            .Draft201909 => 3,
            .Draft202012 => 4,
            .Unknown => 5,
        };
    }

    /// Human-readable draft name.
    pub fn name(): []const u8 {
        return switch (_) {
            .Draft4 => "Draft4",
            .Draft6 => "Draft6",
            .Draft7 => "Draft7",
            .Draft201909 => "Draft201909",
            .Draft202012 => "Draft202012",
            .Unknown => "Unknown",
        };
    }

    /// Canonical `$schema` URI for this draft.
    pub fn schemaUri(): []const u8 {
        return switch (_) {
            .Draft4 => DRAFT4,
            .Draft6 => DRAFT6,
            .Draft7 => DRAFT7,
            .Draft201909 => DRAFT201909,
            .Draft202012, .Unknown => DRAFT202012,
        };
    }

    /// Detect a draft from a `$schema` URI string.
    /// Accepts both HTTP and HTTPS, with or without a trailing `#`.
    /// Returns `Draft.Unknown` for custom/unknown meta-schema URIs.
    pub static fn fromSchemaUri(uri: []const u8): Draft {
        const trimmed = trimTrailingHash(uri);
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/draft/2020-12/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/draft/2020-12/schema"))
        {
            return .Draft202012;
        }
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/draft/2019-09/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/draft/2019-09/schema"))
        {
            return .Draft201909;
        }
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/draft-07/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/draft-07/schema"))
        {
            return .Draft7;
        }
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/draft-06/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/draft-06/schema"))
        {
            return .Draft6;
        }
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/draft-04/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/draft-04/schema"))
        {
            return .Draft4;
        }
        // Version-less URI names the current default draft (Draft 2020-12)
        if (std.mem.eql(u8, trimmed, "https://json-schema.org/schema") ||
            std.mem.eql(u8, trimmed, "http://json-schema.org/schema"))
        {
            return Draft.defaultDraft();
        }
        return .Unknown;
    }

    /// Detect the draft of `contents` from its `$schema` property.
    /// Without a string `$schema`, returns `_` (this draft).
    pub fn detect(contents: JsonValue): Draft {
        if (!contents.isObject()) return _;
        const schema_val = contents.get("$schema") ?? return _;
        const uri = schema_val.asString() ?? return _;
        return Draft.fromSchemaUri(uri);
    }

    /// Returns the schema identifier keyword used by this draft (`"id"` or `"$id"`).
    pub fn idKeyword(): []const u8 {
        return switch (_) {
            .Draft4 => "id",
            .Draft6, .Draft7, .Draft201909, .Draft202012, .Unknown => "$id",
        };
    }

    /// Extract the identifier of a schema object according to this draft's rules.
    pub fn idOf(contents: JsonValue): ([]const u8)? {
        return switch (_) {
            .Draft4 => legacyId(contents),
            .Draft6, .Draft7 => legacyDollarId(contents),
            .Draft201909, .Draft202012, .Unknown => dollarId(contents),
        };
    }

    /// Collect direct subresources of `contents` according to this draft.
    pub fn subresourcesOf(allocator: std.mem.Allocator, contents: JsonValue): ([]JsonValue)! {
        return switch (_) {
            .Draft4 => draft4.subresourcesOf(allocator, contents),
            .Draft6 => draft6.subresourcesOf(allocator, contents),
            .Draft7 => draft7.subresourcesOf(allocator, contents),
            .Draft201909 => draft201909.subresourcesOf(allocator, contents),
            .Draft202012, .Unknown => draft202012.subresourcesOf(allocator, contents),
        };
    }

    /// Collect child subschema entries (keyword + segment + value) of `contents`.
    pub fn childEntriesOf(allocator: std.mem.Allocator, contents: JsonValue): ([]ChildEntry)! {
        return switch (_) {
            .Draft4 => collectChildEntries(allocator, contents, draft4.children),
            .Draft6 => collectChildEntries(allocator, contents, draft6.children),
            .Draft7 => collectChildEntries(allocator, contents, draft7.children),
            .Draft201909 => collectChildEntries(allocator, contents, draft201909.children),
            .Draft202012, .Unknown => collectChildEntries(allocator, contents, draft202012.children),
        };
    }

    /// Analyze a schema object for `$id`/`id`, anchors, `$ref`, and `$schema`.
    pub fn analyzeObject(contents: JsonValue): ObjectAnalysis {
        return switch (_) {
            .Draft4 => analyzeObjectClassic(contents, "id"),
            .Draft6, .Draft7 => analyzeObjectClassic(contents, "$id"),
            .Draft201909 => analyzeObjectModern(contents, false),
            .Draft202012, .Unknown => analyzeObjectModern(contents, true),
        };
    }

    /// How the value of `key` holds subschemas in a schema object of this draft.
    pub fn children(key: []const u8, value: JsonValue): Children {
        return switch (_) {
            .Draft4 => draft4.children(key, value),
            .Draft6 => draft6.children(key, value),
            .Draft7 => draft7.children(key, value),
            .Draft201909 => draft201909.children(key, value),
            .Draft202012, .Unknown => draft202012.children(key, value),
        };
    }

    /// Whether `contents`, at `segments` below a schema in this draft, is a subschema.
    pub fn isSubschema(segments: Segments, contents: JsonValue): bool {
        return switch (_) {
            .Draft4 => draft4.isSubschema(segments, contents),
            .Draft6 => draft6.isSubschema(segments, contents),
            .Draft7 => draft7.isSubschema(segments, contents),
            .Draft201909 => draft201909.isSubschema(segments, contents),
            .Draft202012, .Unknown => draft202012.isSubschema(segments),
        };
    }

    /// Alias for `isSubschema` matching `maybeInSubresource`.
    pub fn maybeInSubresource(segments: Segments, contents: JsonValue): bool {
        return _.isSubschema(segments, contents);
    }

    /// Whether this draft defines `keyword`; `$comment` and meta-data keywords such as `title`
    /// return `false`. Mirrors upstream `Draft::is_known_keyword`.
    pub fn isKnownKeyword(keyword: []const u8): bool {
        if (std.mem.eql(u8, keyword, "$ref") ||
            std.mem.eql(u8, keyword, "$schema") ||
            std.mem.eql(u8, keyword, "additionalItems") ||
            std.mem.eql(u8, keyword, "additionalProperties") ||
            std.mem.eql(u8, keyword, "allOf") ||
            std.mem.eql(u8, keyword, "anyOf") ||
            std.mem.eql(u8, keyword, "definitions") ||
            std.mem.eql(u8, keyword, "dependencies") ||
            std.mem.eql(u8, keyword, "enum") ||
            std.mem.eql(u8, keyword, "exclusiveMaximum") ||
            std.mem.eql(u8, keyword, "exclusiveMinimum") ||
            std.mem.eql(u8, keyword, "format") ||
            std.mem.eql(u8, keyword, "items") ||
            std.mem.eql(u8, keyword, "maxItems") ||
            std.mem.eql(u8, keyword, "maxLength") ||
            std.mem.eql(u8, keyword, "maxProperties") ||
            std.mem.eql(u8, keyword, "maximum") ||
            std.mem.eql(u8, keyword, "minItems") ||
            std.mem.eql(u8, keyword, "minLength") ||
            std.mem.eql(u8, keyword, "minProperties") ||
            std.mem.eql(u8, keyword, "minimum") ||
            std.mem.eql(u8, keyword, "multipleOf") ||
            std.mem.eql(u8, keyword, "not") ||
            std.mem.eql(u8, keyword, "oneOf") ||
            std.mem.eql(u8, keyword, "pattern") ||
            std.mem.eql(u8, keyword, "patternProperties") ||
            std.mem.eql(u8, keyword, "properties") ||
            std.mem.eql(u8, keyword, "required") ||
            std.mem.eql(u8, keyword, "type") ||
            std.mem.eql(u8, keyword, "uniqueItems"))
        {
            return true;
        }

        if (std.mem.eql(u8, keyword, "id")) {
            return _ == .Draft4;
        }

        const o = _.ord();

        if (std.mem.eql(u8, keyword, "$id") ||
            std.mem.eql(u8, keyword, "const") ||
            std.mem.eql(u8, keyword, "contains") ||
            std.mem.eql(u8, keyword, "propertyNames"))
        {
            return o >= 1;
        }

        if (std.mem.eql(u8, keyword, "contentEncoding") ||
            std.mem.eql(u8, keyword, "contentMediaType"))
        {
            return o >= 2;
        }

        if (std.mem.eql(u8, keyword, "contentSchema")) {
            return o >= 3;
        }

        if (std.mem.eql(u8, keyword, "else") ||
            std.mem.eql(u8, keyword, "if") ||
            std.mem.eql(u8, keyword, "then"))
        {
            return o >= 2;
        }

        if (std.mem.eql(u8, keyword, "$anchor") ||
            std.mem.eql(u8, keyword, "$defs") ||
            std.mem.eql(u8, keyword, "$recursiveAnchor") ||
            std.mem.eql(u8, keyword, "$recursiveRef") ||
            std.mem.eql(u8, keyword, "dependentRequired") ||
            std.mem.eql(u8, keyword, "dependentSchemas") ||
            std.mem.eql(u8, keyword, "maxContains") ||
            std.mem.eql(u8, keyword, "minContains") ||
            std.mem.eql(u8, keyword, "unevaluatedItems") ||
            std.mem.eql(u8, keyword, "unevaluatedProperties"))
        {
            return o >= 3;
        }

        if (std.mem.eql(u8, keyword, "$dynamicAnchor") ||
            std.mem.eql(u8, keyword, "$dynamicRef") ||
            std.mem.eql(u8, keyword, "prefixItems"))
        {
            return _ == .Draft202012 || _ == .Unknown;
        }

        return false;
    }

    /// Default vocabulary set for this draft.
    pub fn defaultVocabularies(allocator: std.mem.Allocator): VocabularySet {
        return switch (_) {
            .Draft4, .Draft6, .Draft7 => VocabularySet.init(allocator),
            .Draft201909 => VocabularySet.fromKnown(allocator, DRAFT_2019_09_VOCABULARIES),
            .Draft202012, .Unknown => VocabularySet.fromKnown(allocator, DRAFT_2020_12_VOCABULARIES),
        };
    }
}
