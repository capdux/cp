// packages/referencing/src/vocabularies.cp
// JSON Schema Draft 2019-09 & Draft 2020-12 vocabularies and `VocabularySet`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { RefError } from "./error.cp";
import { fromStr } from "./uri.cp";

// Standard Draft 2020-12 vocabulary URIs
pub const VOCAB_2020_12_CORE: []const u8 = "https://json-schema.org/draft/2020-12/vocab/core";
pub const VOCAB_2020_12_APPLICATOR: []const u8 = "https://json-schema.org/draft/2020-12/vocab/applicator";
pub const VOCAB_2020_12_UNEVALUATED: []const u8 = "https://json-schema.org/draft/2020-12/vocab/unevaluated";
pub const VOCAB_2020_12_VALIDATION: []const u8 = "https://json-schema.org/draft/2020-12/vocab/validation";
pub const VOCAB_2020_12_META_DATA: []const u8 = "https://json-schema.org/draft/2020-12/vocab/meta-data";
pub const VOCAB_2020_12_FORMAT_ANNOTATION: []const u8 = "https://json-schema.org/draft/2020-12/vocab/format-annotation";
pub const VOCAB_2020_12_FORMAT_ASSERTION: []const u8 = "https://json-schema.org/draft/2020-12/vocab/format-assertion";
pub const VOCAB_2020_12_CONTENT: []const u8 = "https://json-schema.org/draft/2020-12/vocab/content";

// Standard Draft 2019-09 vocabulary URIs
pub const VOCAB_2019_09_CORE: []const u8 = "https://json-schema.org/draft/2019-09/vocab/core";
pub const VOCAB_2019_09_APPLICATOR: []const u8 = "https://json-schema.org/draft/2019-09/vocab/applicator";
pub const VOCAB_2019_09_VALIDATION: []const u8 = "https://json-schema.org/draft/2019-09/vocab/validation";
pub const VOCAB_2019_09_META_DATA: []const u8 = "https://json-schema.org/draft/2019-09/vocab/meta-data";
pub const VOCAB_2019_09_FORMAT: []const u8 = "https://json-schema.org/draft/2019-09/vocab/format";
pub const VOCAB_2019_09_CONTENT: []const u8 = "https://json-schema.org/draft/2019-09/vocab/content";

// Bitmask constants matching upstream `referencing::vocabularies`
// Core (0), Applicator (1), Unevaluated (2), Validation (3), Metadata (4),
// Format (5), FormatAnnotation (6), Content (7), FormatAssertion (8)
pub const VOCAB_BIT_CORE: u16 = 1 << 0;
pub const VOCAB_BIT_APPLICATOR: u16 = 1 << 1;
pub const VOCAB_BIT_UNEVALUATED: u16 = 1 << 2;
pub const VOCAB_BIT_VALIDATION: u16 = 1 << 3;
pub const VOCAB_BIT_METADATA: u16 = 1 << 4;
pub const VOCAB_BIT_FORMAT: u16 = 1 << 5;
pub const VOCAB_BIT_FORMAT_ANNOTATION: u16 = 1 << 6;
pub const VOCAB_BIT_CONTENT: u16 = 1 << 7;
pub const VOCAB_BIT_FORMAT_ASSERTION: u16 = 1 << 8;

/// Core, Applicator, Unevaluated, Validation, Metadata, FormatAnnotation, Content
pub const DRAFT_2020_12_VOCABULARIES: u16 = 0b1101_1111;
/// Core, Applicator, Validation, Metadata, Content
pub const DRAFT_2019_09_VOCABULARIES: u16 = 0b1001_1011;

/// Standard or custom JSON Schema vocabulary kind.
pub enum VocabularyKind {
    Core,
    Applicator,
    Unevaluated,
    Validation,
    Metadata,
    Format,
    FormatAnnotation,
    FormatAssertion,
    Content,
    Custom,
}

/// A JSON Schema vocabulary identifier.
pub struct Vocabulary {
    kind: VocabularyKind = .Core,
    custom_uri: []const u8 = "",
    owned_uri: bool = false,

    pub static fn core(): Vocabulary {
        return Vocabulary{ kind: .Core };
    }

    pub static fn applicator(): Vocabulary {
        return Vocabulary{ kind: .Applicator };
    }

    pub static fn unevaluated(): Vocabulary {
        return Vocabulary{ kind: .Unevaluated };
    }

    pub static fn validation(): Vocabulary {
        return Vocabulary{ kind: .Validation };
    }

    pub static fn metadata(): Vocabulary {
        return Vocabulary{ kind: .Metadata };
    }

    pub static fn formatVocab(): Vocabulary {
        return Vocabulary{ kind: .Format };
    }

    pub static fn formatAnnotation(): Vocabulary {
        return Vocabulary{ kind: .FormatAnnotation };
    }

    pub static fn formatAssertion(): Vocabulary {
        return Vocabulary{ kind: .FormatAssertion };
    }

    pub static fn content(): Vocabulary {
        return Vocabulary{ kind: .Content };
    }

    pub static fn custom(uri: []const u8): Vocabulary {
        return Vocabulary{
            kind: .Custom,
            custom_uri: uri,
            owned_uri: false,
        };
    }

    /// Parse a vocabulary URI string into a `Vocabulary`.
    pub static fn parse(allocator: std.mem.Allocator, s: []const u8): VocabularyResult {
        if (std.mem.eql(u8, s, VOCAB_2020_12_CORE) || std.mem.eql(u8, s, VOCAB_2019_09_CORE)) {
            return VocabularyResult.success(Vocabulary.core());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_APPLICATOR) || std.mem.eql(u8, s, VOCAB_2019_09_APPLICATOR)) {
            return VocabularyResult.success(Vocabulary.applicator());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_UNEVALUATED)) {
            return VocabularyResult.success(Vocabulary.unevaluated());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_VALIDATION) || std.mem.eql(u8, s, VOCAB_2019_09_VALIDATION)) {
            return VocabularyResult.success(Vocabulary.validation());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_META_DATA) || std.mem.eql(u8, s, VOCAB_2019_09_META_DATA)) {
            return VocabularyResult.success(Vocabulary.metadata());
        }
        if (std.mem.eql(u8, s, "https://json-schema.org/draft/2020-12/vocab/format") ||
            std.mem.eql(u8, s, VOCAB_2019_09_FORMAT))
        {
            return VocabularyResult.success(Vocabulary.formatVocab());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_FORMAT_ANNOTATION)) {
            return VocabularyResult.success(Vocabulary.formatAnnotation());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_FORMAT_ASSERTION)) {
            return VocabularyResult.success(Vocabulary.formatAssertion());
        }
        if (std.mem.eql(u8, s, VOCAB_2020_12_CONTENT) || std.mem.eql(u8, s, VOCAB_2019_09_CONTENT)) {
            return VocabularyResult.success(Vocabulary.content());
        }
        const parsed = fromStr(allocator, s);
        if (parsed.isErr()) {
            return VocabularyResult.failure(parsed.err);
        }
        return VocabularyResult.success(Vocabulary{
            kind: .Custom,
            custom_uri: parsed.value,
            owned_uri: true,
        });
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_uri && _.custom_uri.len > 0) {
            allocator.free(_.custom_uri);
            _.custom_uri = "";
            _.owned_uri = false;
        }
    }

    pub fn name(): []const u8 {
        return switch (_.kind) {
            .Core => "core",
            .Applicator => "applicator",
            .Unevaluated => "unevaluated",
            .Validation => "validation",
            .Metadata => "meta-data",
            .Format => "format",
            .FormatAnnotation => "format-annotation",
            .FormatAssertion => "format-assertion",
            .Content => "content",
            .Custom => _.custom_uri,
        };
    }

    pub fn equals(other: Vocabulary): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Custom) {
            return std.mem.eql(u8, _.custom_uri, other.custom_uri);
        }
        return true;
    }
}

/// Result of parsing a `Vocabulary`.
pub struct VocabularyResult {
    ok: bool = true,
    value: Vocabulary = .{},
    err: RefError = .{},

    pub static fn success(v: Vocabulary): VocabularyResult {
        return VocabularyResult{ ok: true, value: v, err: RefError.none() };
    }

    pub static fn failure(e: RefError): VocabularyResult {
        return VocabularyResult{ ok: false, value: .{}, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// A set of enabled JSON Schema vocabularies (compact bitmask for known + list for custom URIs).
pub struct VocabularySet {
    allocator: std.mem.Allocator,
    known: u16 = 0,
    custom: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator): VocabularySet {
        return VocabularySet{
            allocator: allocator,
            known: 0,
            custom: std.ArrayList([]const u8).empty,
        };
    }

    pub static fn fromKnown(allocator: std.mem.Allocator, known: u16): VocabularySet {
        return VocabularySet{
            allocator: allocator,
            known: known,
            custom: std.ArrayList([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        for (u of _.custom.items) {
            _.allocator.free(u);
        }
        _.custom.deinit(_.allocator);
    }

    pub fn add(*_, vocab: Vocabulary): void! {
        switch (vocab.kind) {
            .Core => _.known |= VOCAB_BIT_CORE,
            .Applicator => _.known |= VOCAB_BIT_APPLICATOR,
            .Unevaluated => _.known |= VOCAB_BIT_UNEVALUATED,
            .Validation => _.known |= VOCAB_BIT_VALIDATION,
            .Metadata => _.known |= VOCAB_BIT_METADATA,
            .Format => _.known |= VOCAB_BIT_FORMAT,
            .FormatAnnotation => _.known |= VOCAB_BIT_FORMAT_ANNOTATION,
            .Content => _.known |= VOCAB_BIT_CONTENT,
            .FormatAssertion => _.known |= VOCAB_BIT_FORMAT_ASSERTION,
            .Custom => {
                for (existing of _.custom.items) {
                    if (std.mem.eql(u8, existing, vocab.custom_uri)) return;
                }
                const dup = try _.allocator.dupe(u8, vocab.custom_uri);
                try _.custom.append(_.allocator, dup);
            },
        }
    }

    pub fn contains(vocab: Vocabulary): bool {
        return switch (vocab.kind) {
            .Core => (_.known & VOCAB_BIT_CORE) != 0,
            .Applicator => (_.known & VOCAB_BIT_APPLICATOR) != 0,
            .Unevaluated => (_.known & VOCAB_BIT_UNEVALUATED) != 0,
            .Validation => (_.known & VOCAB_BIT_VALIDATION) != 0,
            .Metadata => (_.known & VOCAB_BIT_METADATA) != 0,
            .Format => (_.known & VOCAB_BIT_FORMAT) != 0,
            .FormatAnnotation => (_.known & VOCAB_BIT_FORMAT_ANNOTATION) != 0,
            .Content => (_.known & VOCAB_BIT_CONTENT) != 0,
            .FormatAssertion => (_.known & VOCAB_BIT_FORMAT_ASSERTION) != 0,
            .Custom => {
                for (u of _.custom.items) {
                    if (std.mem.eql(u8, u, vocab.custom_uri)) return true;
                }
                return false;
            },
        };
    }

    pub fn containsKind(kind: VocabularyKind): bool {
        return _.contains(Vocabulary{ kind: kind });
    }

    pub fn customUris(): []const []const u8 {
        return _.custom.items;
    }

    pub fn isEmpty(): bool {
        return _.known == 0 && _.custom.items.len == 0;
    }

    pub fn len(): usize {
        return (@popCount(_.known) as usize) + _.custom.items.len;
    }

    pub fn clone(allocator: std.mem.Allocator): VocabularySet! {
        let out = VocabularySet.fromKnown(allocator, _.known);
        errdefer out.deinit();
        for (u of _.custom.items) {
            const dup = try allocator.dupe(u8, u);
            try out.custom.append(allocator, dup);
        }
        return out;
    }

    pub fn equals(other: VocabularySet): bool {
        if (_.known != other.known) return false;
        if (_.custom.items.len != other.custom.items.len) return false;
        for (u of _.custom.items) {
            let found = false;
            for (o of other.custom.items) {
                if (std.mem.eql(u8, u, o)) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        }
        return true;
    }

    /// Format as debug list `["core", "applicator", ...]`.
    pub fn formatDebug(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.append(allocator, '[');
        let first = true;
        const known_bits = [
            VOCAB_BIT_CORE,
            VOCAB_BIT_APPLICATOR,
            VOCAB_BIT_UNEVALUATED,
            VOCAB_BIT_VALIDATION,
            VOCAB_BIT_METADATA,
            VOCAB_BIT_FORMAT,
            VOCAB_BIT_FORMAT_ANNOTATION,
            VOCAB_BIT_CONTENT,
            VOCAB_BIT_FORMAT_ASSERTION,
        ];
        const known_names = [
            "core",
            "applicator",
            "unevaluated",
            "validation",
            "meta-data",
            "format",
            "format-annotation",
            "content",
            "format-assertion",
        ];
        for (i of 0..9) {
            if ((_.known & known_bits[i]) != 0) {
                if (!first) try buf.appendSlice(allocator, ", ");
                first = false;
                try buf.append(allocator, '"');
                try buf.appendSlice(allocator, known_names[i]);
                try buf.append(allocator, '"');
            }
        }
        for (u of _.custom.items) {
            if (!first) try buf.appendSlice(allocator, ", ");
            first = false;
            try buf.append(allocator, '"');
            try buf.appendSlice(allocator, u);
            try buf.append(allocator, '"');
        }
        try buf.append(allocator, ']');
        return buf.toOwnedSlice(allocator);
    }
}

/// Result of finding vocabularies in a meta-schema document.
pub struct VocabularyFindResult {
    ok: bool = true,
    has_value: bool = false,
    value: VocabularySet = undefined,
    err: RefError = .{},

    pub static fn some(v: VocabularySet): VocabularyFindResult {
        return VocabularyFindResult{ ok: true, has_value: true, value: v, err: RefError.none() };
    }

    pub static fn none(): VocabularyFindResult {
        return VocabularyFindResult{ ok: true, has_value: false, value: undefined, err: RefError.none() };
    }

    pub static fn failure(e: RefError): VocabularyFindResult {
        return VocabularyFindResult{ ok: false, has_value: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Extract declared vocabularies from a JSON Schema meta-schema document.
/// Mirrors upstream `vocabularies::find`.
pub fn findVocabularies(allocator: std.mem.Allocator, document: JsonValue): VocabularyFindResult {
    if (id_val := document.get("$id")) {
        if (id_str := id_val.asString()) {
            if (std.mem.eql(u8, id_str, "https://json-schema.org/schema") ||
                std.mem.eql(u8, id_str, "https://json-schema.org/draft/2020-12/schema"))
            {
                return VocabularyFindResult.some(VocabularySet.fromKnown(allocator, DRAFT_2020_12_VOCABULARIES));
            }
            if (std.mem.eql(u8, id_str, "https://json-schema.org/draft/2019-09/schema")) {
                return VocabularyFindResult.some(VocabularySet.fromKnown(allocator, DRAFT_2019_09_VOCABULARIES));
            }
            if (std.mem.eql(u8, id_str, "https://json-schema.org/draft-07/schema") ||
                std.mem.eql(u8, id_str, "https://json-schema.org/draft-06/schema") ||
                std.mem.eql(u8, id_str, "https://json-schema.org/draft-04/schema"))
            {
                return VocabularyFindResult.none();
            }
        }
    }

    const vocab_val = document.get("$vocabulary") ?? return VocabularyFindResult.none();
    const vocab_fields = vocab_val.asObject() ?? return VocabularyFindResult.none();

    let set = VocabularySet.init(allocator);
    for (field of vocab_fields) {
        let parsed = Vocabulary.parse(allocator, field.key);
        if (parsed.isErr()) {
            set.deinit();
            return VocabularyFindResult.failure(parsed.err);
        }
        defer parsed.value.deinit(allocator);

        const enabled = field.value.asBool() ?? false;
        // Format-Assertion asserts whenever it is declared regardless of its boolean flag.
        if (enabled || parsed.value.kind == .FormatAssertion) {
            set.add(parsed.value) catch {
                set.deinit();
                return VocabularyFindResult.failure(RefError.outOfMemory());
            };
        }
    }
    return VocabularyFindResult.some(set);
}
