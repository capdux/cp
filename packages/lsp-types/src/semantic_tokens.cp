// LSP Semantic Tokens types & delta encoder/decoder (`lsp-types::semantic_tokens`)

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    PartialResultParams,
    Range,
    StaticRegistrationOptions,
    TextDocumentIdentifier,
    TextDocumentRegistrationOptions,
    WorkDoneProgressOptions,
    WorkDoneProgressParams,
} from "./position.cp";
import {
    JsonObjectBuilder,
    jsonStr,
    jsonU32,
    jsonArray,
    getOptStr,
    getRequiredU32,
} from "./json_helpers.cp";

/// Predefined semantic token types (@since 3.16.0).
pub struct SemanticTokenType {
    value: []const u8 = "",

    pub const NAMESPACE: SemanticTokenType = .{ value: "namespace" };
    pub const TYPE: SemanticTokenType = .{ value: "type" };
    pub const CLASS: SemanticTokenType = .{ value: "class" };
    pub const ENUM: SemanticTokenType = .{ value: "enum" };
    pub const INTERFACE: SemanticTokenType = .{ value: "interface" };
    pub const STRUCT: SemanticTokenType = .{ value: "struct" };
    pub const TYPE_PARAMETER: SemanticTokenType = .{ value: "typeParameter" };
    pub const PARAMETER: SemanticTokenType = .{ value: "parameter" };
    pub const VARIABLE: SemanticTokenType = .{ value: "variable" };
    pub const PROPERTY: SemanticTokenType = .{ value: "property" };
    pub const ENUM_MEMBER: SemanticTokenType = .{ value: "enumMember" };
    pub const EVENT: SemanticTokenType = .{ value: "event" };
    pub const FUNCTION: SemanticTokenType = .{ value: "function" };
    pub const METHOD: SemanticTokenType = .{ value: "method" };
    pub const MACRO: SemanticTokenType = .{ value: "macro" };
    pub const KEYWORD: SemanticTokenType = .{ value: "keyword" };
    pub const MODIFIER: SemanticTokenType = .{ value: "modifier" };
    pub const COMMENT: SemanticTokenType = .{ value: "comment" };
    pub const STRING: SemanticTokenType = .{ value: "string" };
    pub const NUMBER: SemanticTokenType = .{ value: "number" };
    pub const REGEXP: SemanticTokenType = .{ value: "regexp" };
    pub const OPERATOR: SemanticTokenType = .{ value: "operator" };
    /// @since 3.17.0
    pub const DECORATOR: SemanticTokenType = .{ value: "decorator" };

    pub static fn new(tag: []const u8): SemanticTokenType {
        return SemanticTokenType{ value: tag };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: SemanticTokenType): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.value);
    }
}

/// Predefined semantic token modifiers (@since 3.16.0).
pub struct SemanticTokenModifier {
    value: []const u8 = "",

    pub const DECLARATION: SemanticTokenModifier = .{ value: "declaration" };
    pub const DEFINITION: SemanticTokenModifier = .{ value: "definition" };
    pub const READONLY: SemanticTokenModifier = .{ value: "readonly" };
    pub const STATIC: SemanticTokenModifier = .{ value: "static" };
    pub const DEPRECATED: SemanticTokenModifier = .{ value: "deprecated" };
    pub const ABSTRACT: SemanticTokenModifier = .{ value: "abstract" };
    pub const ASYNC: SemanticTokenModifier = .{ value: "async" };
    pub const MODIFICATION: SemanticTokenModifier = .{ value: "modification" };
    pub const DOCUMENTATION: SemanticTokenModifier = .{ value: "documentation" };
    pub const DEFAULT_LIBRARY: SemanticTokenModifier = .{ value: "defaultLibrary" };

    pub static fn new(tag: []const u8): SemanticTokenModifier {
        return SemanticTokenModifier{ value: tag };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn eql(other: SemanticTokenModifier): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    pub fn toJson(): JsonValue {
        return jsonStr(_.value);
    }
}

/// Semantic token format (`"relative"`).
pub struct TokenFormat {
    value: []const u8 = "relative",

    pub const RELATIVE: TokenFormat = .{ value: "relative" };

    pub static fn new(tag: []const u8): TokenFormat {
        return TokenFormat{ value: tag };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }
}

/// Semantic tokens legend (@since 3.16.0).
pub struct SemanticTokensLegend {
    token_types: []const SemanticTokenType = &.{},
    token_modifiers: []const SemanticTokenModifier = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        let types_arr = try unsafe { allocator.alloc(JsonValue, _.token_types.len) };
        let i: usize = 0;
        while (i < _.token_types.len) {
            types_arr[i] = _.token_types[i].toJson();
            i += 1;
        }
        try b.put("tokenTypes", jsonArray(types_arr));

        let mods_arr = try unsafe { allocator.alloc(JsonValue, _.token_modifiers.len) };
        let j: usize = 0;
        while (j < _.token_modifiers.len) {
            mods_arr[j] = _.token_modifiers[j].toJson();
            j += 1;
        }
        try b.put("tokenModifiers", jsonArray(mods_arr));
        return b.build();
    }
}

/// A single delta-encoded semantic token (5 integers in wire format).
pub struct SemanticToken {
    delta_line: u32 = 0,
    delta_start: u32 = 0,
    length: u32 = 0,
    token_type: u32 = 0,
    token_modifiers_bitset: u32 = 0,

    pub fn eql(other: SemanticToken): bool {
        return _.delta_line == other.delta_line &&
            _.delta_start == other.delta_start &&
            _.length == other.length &&
            _.token_type == other.token_type &&
            _.token_modifiers_bitset == other.token_modifiers_bitset;
    }
}

/// An absolute-positioned semantic token before delta encoding.
pub struct AbsoluteSemanticToken {
    line: u32 = 0,
    start: u32 = 0,
    length: u32 = 0,
    token_type: u32 = 0,
    token_modifiers_bitset: u32 = 0,
}

/// Encodes a slice of `SemanticToken` into a flat `[]u32` (5 u32s per token).
pub fn encodeSemanticTokensFlat(allocator: std.mem.Allocator, tokens: []const SemanticToken): ([]u32)! {
    let out = try unsafe { allocator.alloc(u32, tokens.len * 5) };
    let i: usize = 0;
    while (i < tokens.len) {
        const base = i * 5;
        out[base + 0] = tokens[i].delta_line;
        out[base + 1] = tokens[i].delta_start;
        out[base + 2] = tokens[i].length;
        out[base + 3] = tokens[i].token_type;
        out[base + 4] = tokens[i].token_modifiers_bitset;
        i += 1;
    }
    return out;
}

/// Decodes a flat `[]const u32` (length must be divisible by 5) into `[]SemanticToken`.
pub fn decodeSemanticTokensFlat(allocator: std.mem.Allocator, data: []const u32): ([]SemanticToken)! {
    if (data.len % 5 != 0) return error.InvalidVariant;
    const count = data.len / 5;
    let out = try unsafe { allocator.alloc(SemanticToken, count) };
    let i: usize = 0;
    while (i < count) {
        const base = i * 5;
        out[i] = SemanticToken{
            delta_line: data[base + 0],
            delta_start: data[base + 1],
            length: data[base + 2],
            token_type: data[base + 3],
            token_modifiers_bitset: data[base + 4],
        };
        i += 1;
    }
    return out;
}

/// Delta-encodes sorted `AbsoluteSemanticToken`s into relative `SemanticToken`s.
pub fn deltaEncodeSemanticTokens(allocator: std.mem.Allocator, abs_tokens: []const AbsoluteSemanticToken): ([]SemanticToken)! {
    let out = try unsafe { allocator.alloc(SemanticToken, abs_tokens.len) };
    let prev_line: u32 = 0;
    let prev_start: u32 = 0;
    let i: usize = 0;
    while (i < abs_tokens.len) {
        const tok = abs_tokens[i];
        const dl = tok.line - prev_line;
        const ds = if (dl == 0) (tok.start - prev_start) else tok.start;
        out[i] = SemanticToken{
            delta_line: dl,
            delta_start: ds,
            length: tok.length,
            token_type: tok.token_type,
            token_modifiers_bitset: tok.token_modifiers_bitset,
        };
        prev_line = tok.line;
        prev_start = tok.start;
        i += 1;
    }
    return out;
}

/// Delta-decodes relative `SemanticToken`s back into `AbsoluteSemanticToken`s.
pub fn deltaDecodeSemanticTokens(allocator: std.mem.Allocator, rel_tokens: []const SemanticToken): ([]AbsoluteSemanticToken)! {
    let out = try unsafe { allocator.alloc(AbsoluteSemanticToken, rel_tokens.len) };
    let cur_line: u32 = 0;
    let cur_start: u32 = 0;
    let i: usize = 0;
    while (i < rel_tokens.len) {
        const tok = rel_tokens[i];
        cur_line += tok.delta_line;
        cur_start = if (tok.delta_line == 0) (cur_start + tok.delta_start) else tok.delta_start;
        out[i] = AbsoluteSemanticToken{
            line: cur_line,
            start: cur_start,
            length: tok.length,
            token_type: tok.token_type,
            token_modifiers_bitset: tok.token_modifiers_bitset,
        };
        i += 1;
    }
    return out;
}

/// Semantic tokens response payload (@since 3.16.0).
pub struct SemanticTokens {
    result_id: ([]const u8)? = null,
    data: []const SemanticToken = &.{},

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putOptStr("resultId", _.result_id);
        let arr = try unsafe { allocator.alloc(JsonValue, _.data.len * 5) };
        let i: usize = 0;
        while (i < _.data.len) {
            const base = i * 5;
            arr[base + 0] = jsonU32(_.data[i].delta_line);
            arr[base + 1] = jsonU32(_.data[i].delta_start);
            arr[base + 2] = jsonU32(_.data[i].length);
            arr[base + 3] = jsonU32(_.data[i].token_type);
            arr[base + 4] = jsonU32(_.data[i].token_modifiers_bitset);
            i += 1;
        }
        try b.put("data", jsonArray(arr));
        return b.build();
    }

    pub static fn fromJson(allocator: std.mem.Allocator, val: JsonValue): SemanticTokens! {
        const dv = val.get("data") ?? return error.MissingField;
        const arr = dv.asArray() ?? return error.ExpectedArray;
        if (arr.len % 5 != 0) return error.InvalidVariant;
        const count = arr.len / 5;
        let out = try unsafe { allocator.alloc(SemanticToken, count) };
        let i: usize = 0;
        while (i < count) {
            const base = i * 5;
            const d0 = arr[base + 0].asNumber() ?? return error.ExpectedNumber;
            const d1 = arr[base + 1].asNumber() ?? return error.ExpectedNumber;
            const d2 = arr[base + 2].asNumber() ?? return error.ExpectedNumber;
            const d3 = arr[base + 3].asNumber() ?? return error.ExpectedNumber;
            const d4 = arr[base + 4].asNumber() ?? return error.ExpectedNumber;
            out[i] = SemanticToken{
                delta_line: @intFromFloat(d0),
                delta_start: @intFromFloat(d1),
                length: @intFromFloat(d2),
                token_type: @intFromFloat(d3),
                token_modifiers_bitset: @intFromFloat(d4),
            };
            i += 1;
        }
        return SemanticTokens{
            result_id: getOptStr(val, "resultId"),
            data: out,
        };
    }
}

/// Partial semantic tokens result (@since 3.16.0).
pub struct SemanticTokensPartialResult {
    data: []const SemanticToken = &.{},
}

/// Result of `textDocument/semanticTokens/full`.
pub union(enum) SemanticTokensResult {
    Tokens: SemanticTokens,
    Partial: SemanticTokensPartialResult,
}

/// A single edit in a semantic tokens delta (@since 3.16.0).
pub struct SemanticTokensEdit {
    start: u32 = 0,
    delete_count: u32 = 0,
    data: ([]const SemanticToken)? = null,

    pub fn toJson(allocator: std.mem.Allocator): JsonValue! {
        let b = JsonObjectBuilder.init(allocator);
        try b.putU32("start", _.start);
        try b.putU32("deleteCount", _.delete_count);
        if (toks := _.data) {
            let arr = try unsafe { allocator.alloc(JsonValue, toks.len * 5) };
            let i: usize = 0;
            while (i < toks.len) {
                const base = i * 5;
                arr[base + 0] = jsonU32(toks[i].delta_line);
                arr[base + 1] = jsonU32(toks[i].delta_start);
                arr[base + 2] = jsonU32(toks[i].length);
                arr[base + 3] = jsonU32(toks[i].token_type);
                arr[base + 4] = jsonU32(toks[i].token_modifiers_bitset);
                i += 1;
            }
            try b.put("data", jsonArray(arr));
        }
        return b.build();
    }
}

/// Semantic tokens delta response (@since 3.16.0).
pub struct SemanticTokensDelta {
    result_id: ([]const u8)? = null,
    edits: []const SemanticTokensEdit = &.{},
}

/// Partial delta result.
pub struct SemanticTokensDeltaPartialResult {
    edits: []const SemanticTokensEdit = &.{},
}

/// Result of `textDocument/semanticTokens/full/delta`.
pub union(enum) SemanticTokensFullDeltaResult {
    Tokens: SemanticTokens,
    TokensDelta: SemanticTokensDelta,
    PartialTokensDelta: SemanticTokensDeltaPartialResult,
}

/// Full semantic tokens request option (bool or `{ delta?: bool }`).
pub struct SemanticTokensFullDeltaOption {
    delta: bool? = null,
}

pub union(enum) SemanticTokensFullOptions {
    Bool: bool,
    Delta: SemanticTokensFullDeltaOption,
}

/// Client capabilities for semantic token requests.
pub struct SemanticTokensClientCapabilitiesRequests {
    range: bool? = null,
    full: SemanticTokensFullOptions? = null,
}

/// Client capabilities for `textDocument/semanticTokens/*` (@since 3.16.0).
pub struct SemanticTokensClientCapabilities {
    dynamic_registration: bool? = null,
    requests: SemanticTokensClientCapabilitiesRequests = .{},
    token_types: []const SemanticTokenType = &.{},
    token_modifiers: []const SemanticTokenModifier = &.{},
    formats: []const TokenFormat = &.{},
    overlapping_token_support: bool? = null,
    multiline_token_support: bool? = null,
    server_cancel_support: bool? = null,
    augments_syntax_tokens: bool? = null,
}

/// Server options for semantic tokens (@since 3.16.0).
pub struct SemanticTokensOptions {
    work_done_progress_options: WorkDoneProgressOptions = .{},
    legend: SemanticTokensLegend = .{},
    range: bool? = null,
    full: SemanticTokensFullOptions? = null,
}

/// Registration options for semantic tokens.
pub struct SemanticTokensRegistrationOptions {
    text_document_registration_options: TextDocumentRegistrationOptions = .{},
    semantic_tokens_options: SemanticTokensOptions = .{},
    static_registration_options: StaticRegistrationOptions = .{},
}

/// Server capability for semantic tokens provider.
pub union(enum) SemanticTokensServerCapabilities {
    SemanticTokensOptions: SemanticTokensOptions,
    SemanticTokensRegistrationOptions: SemanticTokensRegistrationOptions,
}

/// Workspace client capabilities for semantic tokens refresh.
pub struct SemanticTokensWorkspaceClientCapabilities {
    refresh_support: bool? = null,
}

/// Parameters for `textDocument/semanticTokens/full`.
pub struct SemanticTokensParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
    text_document: TextDocumentIdentifier = .{},
}

/// Parameters for `textDocument/semanticTokens/full/delta`.
pub struct SemanticTokensDeltaParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
    text_document: TextDocumentIdentifier = .{},
    previous_result_id: []const u8 = "",
}

/// Parameters for `textDocument/semanticTokens/range`.
pub struct SemanticTokensRangeParams {
    work_done_progress_params: WorkDoneProgressParams = .{},
    partial_result_params: PartialResultParams = .{},
    text_document: TextDocumentIdentifier = .{},
    range: Range = .{},
}

/// Result of `textDocument/semanticTokens/range`.
pub union(enum) SemanticTokensRangeResult {
    Tokens: SemanticTokens,
    Partial: SemanticTokensPartialResult,
}
