// Structured Data Extraction from Text & Documents
// (1:1 port of ai@7.1.1 src/extract/*).

import { AIError } from "./errors.cp";
import {
    JSONValue,
    LanguageModelV2,
    LanguageModelUsage,
    CallWarning,
    CallSettings,
    addLanguageModelUsage,
} from "./types.cp";
import { Schema } from "./schema.cp";
import { generateObject, GenerateObjectOptions } from "./generate_object.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct ExtractExample {
    input: string,
    output_json: string,
}

pub struct ExtractOptions {
    model: LanguageModelV2,
    document: string,
    schema: Schema,
    instructions: string = "",
    examples: []const ExtractExample = [],
    settings: CallSettings = CallSettings{},
    abort_signal: AbortSignal? = null,
}

pub struct ExtractResult {
    data: JSONValue = JSONValue.nil(),
    raw_text: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    err_info: AIError? = null,
}

pub fn extract(allocator: std.mem.Allocator, opts: ExtractOptions): !ExtractResult {
    let sys_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer sys_buf.deinit(allocator);

    try sys_buf.appendSlice(allocator, "Extract structured data from the provided document strictly matching the JSON schema.");
    if (opts.instructions.len > 0) {
        try sys_buf.appendSlice(allocator, "\nInstructions: ");
        try sys_buf.appendSlice(allocator, opts.instructions);
    }
    if (opts.examples.len > 0) {
        try sys_buf.appendSlice(allocator, "\nExamples:\n");
        for (ex of opts.examples) {
            try sys_buf.appendSlice(allocator, "Input: ");
            try sys_buf.appendSlice(allocator, ex.input);
            try sys_buf.appendSlice(allocator, "\nOutput: ");
            try sys_buf.appendSlice(allocator, ex.output_json);
            try sys_buf.append(allocator, '\n');
        }
    }

    let sys_prompt = try sys_buf.toOwnedSlice(allocator);
    let obj_res = try generateObject(allocator, GenerateObjectOptions{
        model: opts.model,
        output: .Object,
        schema: opts.schema,
        schema_name: "extracted_data",
        system: sys_prompt,
        prompt: opts.document,
        settings: opts.settings,
        abort_signal: opts.abort_signal,
    });

    return ExtractResult{
        data: obj_res.object,
        raw_text: obj_res.raw_text,
        usage: obj_res.usage,
        warnings: obj_res.warnings,
        err_info: obj_res.err_info,
    };
}

pub struct ExtractBatchResult {
    items: []const JSONValue = [],
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    failed_count: usize = 0,
}

pub fn extractBatch(
    allocator: std.mem.Allocator,
    model: LanguageModelV2,
    documents: []const string,
    schema: Schema,
    instructions: string
): !ExtractBatchResult {
    let out = try allocator.alloc(JSONValue, documents.len);
    let total_usage = LanguageModelUsage.zero();
    let failed: usize = 0;
    let i: usize = 0;
    while (i < documents.len) {
        let r = try extract(allocator, ExtractOptions{
            model: model,
            document: documents[i],
            schema: schema,
            instructions: instructions,
        });
        total_usage = addLanguageModelUsage(total_usage, r.usage);
        if (r.err_info != null) {
            failed += 1;
            out[i] = JSONValue.nil();
        } else {
            out[i] = r.data;
        }
        i += 1;
    }
    return ExtractBatchResult{
        items: out,
        usage: total_usage,
        failed_count: failed,
    };
}

pub fn chunkDocument(allocator: std.mem.Allocator, text: string, max_chunk_chars: usize, overlap_chars: usize): ![]string {
    if (text.len == 0) return try allocator.alloc(string, 0);
    let chunk_len = if (max_chunk_chars == 0) 4000 else max_chunk_chars;
    let overlap = if (overlap_chars >= chunk_len) chunk_len / 4 else overlap_chars;
    let step = chunk_len - overlap;

    let chunks = std.ArrayListUnmanaged(string).empty;
    errdefer chunks.deinit(allocator);

    let pos: usize = 0;
    while (pos < text.len) {
        let end = pos + chunk_len;
        if (end > text.len) end = text.len;
        try chunks.append(allocator, text[pos..end]);
        if (end >= text.len) break;
        pos += step;
    }
    return try chunks.toOwnedSlice(allocator);
}
