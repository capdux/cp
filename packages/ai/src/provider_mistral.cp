// Mistral AI Wire Codec (Chat Completions, Fill-In-The-Middle / Codestral FIM, & Embeddings)
// Pure data transformation bridging Mistral JSON payloads <-> AI SDK V2 types.

import { strEq } from "cap:ascii";
import {
    JSONValue,
    JSONEntry,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamResult,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { serializeToOpenAIChatRequest } from "./prompt_converter.cp";
import { parseOpenAIChatResponse, parseOpenAIChatSseStream } from "./compat_openai.cp";
const std = @import("std");

pub struct MistralFimRequest {
    model: string = "codestral-latest",
    prompt: string,
    suffix: string = "",
    max_tokens: u64? = null,
    temperature: f64? = null,
    top_p: f64? = null,
    stop: []const string = [],
    random_seed: i64? = null,
}

pub fn serializeMistralFimRequest(allocator: std.mem.Allocator, req: MistralFimRequest): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    try entries.append(allocator, JSONEntry{ key: "model", value: JSONValue.fromString(req.model) });
    try entries.append(allocator, JSONEntry{ key: "prompt", value: JSONValue.fromString(req.prompt) });
    if (req.suffix.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "suffix", value: JSONValue.fromString(req.suffix) });
    }
    if (mt := req.max_tokens) {
        try entries.append(allocator, JSONEntry{ key: "max_tokens", value: JSONValue.fromInt(@intCast(mt)) });
    }
    if (temp := req.temperature) {
        try entries.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    }
    if (tp := req.top_p) {
        try entries.append(allocator, JSONEntry{ key: "top_p", value: JSONValue.fromFloat(tp) });
    }
    if (seed := req.random_seed) {
        try entries.append(allocator, JSONEntry{ key: "random_seed", value: JSONValue.fromInt(seed) });
    }
    if (req.stop.len > 0) {
        let sarr = try allocator.alloc(JSONValue, req.stop.len);
        let i: usize = 0;
        while (i < req.stop.len) {
            sarr[i] = JSONValue.fromString(req.stop[i]);
            i += 1;
        }
        try entries.append(allocator, JSONEntry{ key: "stop", value: JSONValue.fromArray(sarr) });
    }
    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub fn serializeMistralChatRequest(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: LanguageModelV2CallOptions,
    stream: bool
): !string {
    return try serializeToOpenAIChatRequest(allocator, model_id, opts, stream);
}

pub fn parseMistralChatResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    return try parseOpenAIChatResponse(allocator, raw_json);
}

pub fn parseMistralSseStream(
    allocator: std.mem.Allocator,
    sse_raw: string
): !LanguageModelV2StreamResult {
    return try parseOpenAIChatSseStream(allocator, sse_raw);
}
