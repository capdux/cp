// Batch Processing Engine (BatchJob, BatchRequestItem, BatchResultItem, JSONL, progress)
// (1:1 port of ai@7.1.1 src/batch/*).

import { AIError } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    LanguageModelV2,
    LanguageModelUsage,
    CallSettings,
    addLanguageModelUsage,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { CoreMessage } from "./prompt.cp";
import { generateText, GenerateTextOptions } from "./generate_text.cp";
import { AbortSignal } from "./retry.cp";
import { generatePrefixedId, currentTimeMs, trimWhitespace } from "./util.cp";
const std = @import("std");

pub enum BatchStatus {
    Pending,
    Validating,
    InProgress,
    Completed,
    Failed,
    Cancelled,
}

pub fn batchStatusName(s: BatchStatus): string {
    switch (s) {
        .Pending => return "pending",
        .Validating => return "validating",
        .InProgress => return "in_progress",
        .Completed => return "completed",
        .Failed => return "failed",
        .Cancelled => return "cancelled",
    }
}

pub struct BatchRequestItem {
    custom_id: string,
    system: string? = null,
    prompt: string? = null,
    messages: []const CoreMessage = [],
    settings: CallSettings = CallSettings{},
}

pub struct BatchResultItem {
    custom_id: string,
    succeeded: bool = false,
    text: string = "",
    error_message: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    latency_ms: i64 = 0,
}

pub struct BatchProgress {
    total: usize = 0,
    completed: usize = 0,
    succeeded: usize = 0,
    failed: usize = 0,

    pub fn percentComplete(): f64 {
        if (_.total == 0) return 100.0;
        return (@as(f64, @floatFromInt(_.completed)) * 100.0) / @as(f64, @floatFromInt(_.total));
    }
}

pub type OnBatchProgressFn = fn (BatchProgress) void;

pub struct BatchOptions {
    model: LanguageModelV2,
    requests: []const BatchRequestItem = [],
    stop_on_error: bool = false,
    abort_signal: AbortSignal? = null,
    on_progress: OnBatchProgressFn? = null,
}

pub struct BatchJobResult {
    batch_id: string = "",
    status: BatchStatus = .Pending,
    results: []const BatchResultItem = [],
    progress: BatchProgress = BatchProgress{},
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
    total_duration_ms: i64 = 0,
}

pub fn runBatch(allocator: std.mem.Allocator, opts: BatchOptions): !BatchJobResult {
    let start_ms = currentTimeMs();
    let bid = try generatePrefixedId(allocator, "batch", 12);

    let results = std.ArrayListUnmanaged(BatchResultItem).empty;
    errdefer results.deinit(allocator);

    let prog = BatchProgress{ total: opts.requests.len };
    let total_usage = LanguageModelUsage.zero();
    let status: BatchStatus = .InProgress;

    for (req of opts.requests) {
        if (sig := opts.abort_signal) {
            if (sig.isAborted()) {
                status = .Cancelled;
                break;
            }
        }
        let item_start = currentTimeMs();
        let gen = generateText(allocator, GenerateTextOptions{
            model: opts.model,
            system: req.system,
            prompt: req.prompt,
            messages: req.messages,
            settings: req.settings,
            abort_signal: opts.abort_signal,
        }) catch {
            let item_res = BatchResultItem{
                custom_id: req.custom_id,
                succeeded: false,
                error_message: "Batch item execution error",
                latency_ms: currentTimeMs() - item_start,
            };
            try results.append(allocator, item_res);
            prog.completed += 1;
            prog.failed += 1;
            if (cb := opts.on_progress) cb(prog);
            if (opts.stop_on_error) {
                status = .Failed;
                break;
            }
            continue;
        };

        total_usage = addLanguageModelUsage(total_usage, gen.total_usage);
        if (ei := gen.err_info) {
            try results.append(allocator, BatchResultItem{
                custom_id: req.custom_id,
                succeeded: false,
                error_message: ei.message,
                usage: gen.total_usage,
                latency_ms: currentTimeMs() - item_start,
            });
            prog.completed += 1;
            prog.failed += 1;
            if (cb := opts.on_progress) cb(prog);
            if (opts.stop_on_error) {
                status = .Failed;
                break;
            }
        } else {
            try results.append(allocator, BatchResultItem{
                custom_id: req.custom_id,
                succeeded: true,
                text: gen.text,
                usage: gen.total_usage,
                latency_ms: currentTimeMs() - item_start,
            });
            prog.completed += 1;
            prog.succeeded += 1;
            if (cb := opts.on_progress) cb(prog);
        }
    }

    if (status == .InProgress) {
        status = if (prog.failed > 0 && prog.succeeded == 0) .Failed else .Completed;
    }

    return BatchJobResult{
        batch_id: bid,
        status: status,
        results: try results.toOwnedSlice(allocator),
        progress: prog,
        total_usage: total_usage,
        total_duration_ms: currentTimeMs() - start_ms,
    };
}

pub fn serializeBatchRequestsJsonl(allocator: std.mem.Allocator, requests: []const BatchRequestItem): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (req of requests) {
        let entries = [
            JSONEntry{ key: "custom_id", value: JSONValue.fromString(req.custom_id) },
            JSONEntry{ key: "prompt", value: JSONValue.fromString(req.prompt orelse "") },
            JSONEntry{ key: "system", value: JSONValue.fromString(req.system orelse "") },
        ];
        let line = try stringifyJson(allocator, JSONValue.fromObject(&entries));
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
        try buf.append(allocator, '\n');
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn parseBatchResultsJsonl(allocator: std.mem.Allocator, jsonl: string): ![]BatchResultItem {
    let out = std.ArrayListUnmanaged(BatchResultItem).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= jsonl.len) {
        if (i == jsonl.len || jsonl[i] == '\n') {
            let line = trimWhitespace(jsonl[start..i]);
            if (line.len > 0) {
                let obj = try parseJson(allocator, line);
                let cid = obj.getStringField("custom_id") orelse "";
                let text = obj.getStringField("text") orelse "";
                let err_msg = obj.getStringField("error") orelse "";
                try out.append(allocator, BatchResultItem{
                    custom_id: cid,
                    succeeded: err_msg.len == 0,
                    text: text,
                    error_message: err_msg,
                });
            }
            start = i + 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
