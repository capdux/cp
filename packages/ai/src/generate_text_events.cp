// GenerateText Event Lifecycle, Content Conversion, Tool Approval Collection & Active Tool Filtering
// (1:1 port of ai@7.1.1 src/generate-text/generate-text-events.ts, language-model-events.ts,
// convert-language-model-content.ts, collect-tool-approvals.ts, resolve-tool-approval.ts,
// is-tool-execution-allowed-finish-reason.ts, filter-active-tools.ts, extract-reasoning-content.ts,
// extract-text-content.ts, resolve-generated-file-data.ts, output-utils.ts).

import { strEq } from "cap:ascii";
import { AIError } from "./errors.cp";
import {
    JSONValue,
    FinishReason,
    LanguageModelUsage,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
    RequestMetadata,
    Source,
    GeneratedFile,
    ModelContentPart,
    ModelContentKind,
    ModelToolSpec,
    finishReasonName,
} from "./types.cp";
import { CoreMessage, ContentPart, ContentPartKind, MessageRole } from "./prompt.cp";
import { ToolSet, ToolDefinition, ToolCall, ToolResult, ToolApprovalRequest, ToolApprovalResponse } from "./tool.cp";
import { StepResult } from "./generate_text.cp";
import { currentTimeMs, eqlIgnoreCase, encodeBase64, decodeBase64, detectMediaType } from "./util.cp";
const std = @import("std");

// ============================================================================
// GenerateText Lifecycle Events (onStart, onStepStart, onToolCallStart/Finish, onStepFinish, onFinish)
// ============================================================================

pub enum GenerateEventKind {
    Start,
    StepStart,
    ModelCallStart,
    ModelCallFinish,
    ToolCallStart,
    ToolCallFinish,
    ToolApprovalRequested,
    ToolApprovalResolved,
    StepFinish,
    Finish,
    Error,
}

pub fn generateEventKindName(kind: GenerateEventKind): string {
    switch (kind) {
        .Start => return "start",
        .StepStart => return "step-start",
        .ModelCallStart => return "model-call-start",
        .ModelCallFinish => return "model-call-finish",
        .ToolCallStart => return "tool-call-start",
        .ToolCallFinish => return "tool-call-finish",
        .ToolApprovalRequested => return "tool-approval-requested",
        .ToolApprovalResolved => return "tool-approval-resolved",
        .StepFinish => return "step-finish",
        .Finish => return "finish",
        .Error => return "error",
    }
}

pub struct GenerateLifecycleEvent {
    kind: GenerateEventKind = .Start,
    timestamp_ms: i64 = 0,
    step_number: usize = 0,
    model_id: string = "",
    provider_id: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    finish_reason: FinishReason = .Unknown,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    duration_ms: i64 = 0,
    success: bool = true,
    error_message: string = "",
    metadata: JSONValue = JSONValue.nil(),
}

pub type GenerateEventListenerFn = fn (GenerateLifecycleEvent) void;

pub struct GenerateEventBus {
    listeners: std.ArrayListUnmanaged(GenerateEventListenerFn) = std.ArrayListUnmanaged(GenerateEventListenerFn).empty,
    history: std.ArrayListUnmanaged(GenerateLifecycleEvent) = std.ArrayListUnmanaged(GenerateLifecycleEvent).empty,
    record_history: bool = true,

    pub static fn init(record_history: bool): GenerateEventBus {
        return GenerateEventBus{ record_history: record_history };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.listeners.deinit(allocator);
        _.history.deinit(allocator);
    }

    pub fn subscribe(*_, allocator: std.mem.Allocator, listener: GenerateEventListenerFn)! {
        try _.listeners.append(allocator, listener);
    }

    pub fn emit(*_, allocator: std.mem.Allocator, ev: GenerateLifecycleEvent)! {
        let stamped = GenerateLifecycleEvent{
            kind: ev.kind,
            timestamp_ms: if (ev.timestamp_ms == 0) currentTimeMs() else ev.timestamp_ms,
            step_number: ev.step_number,
            model_id: ev.model_id,
            provider_id: ev.provider_id,
            tool_call_id: ev.tool_call_id,
            tool_name: ev.tool_name,
            finish_reason: ev.finish_reason,
            usage: ev.usage,
            duration_ms: ev.duration_ms,
            success: ev.success,
            error_message: ev.error_message,
            metadata: ev.metadata,
        };
        if (_.record_history) {
            try _.history.append(allocator, stamped);
        }
        for (l of _.listeners.items) {
            l(stamped);
        }
    }

    pub fn emitStart(*_, allocator: std.mem.Allocator, provider_id: string, model_id: string)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .Start,
            provider_id: provider_id,
            model_id: model_id,
        });
    }

    pub fn emitStepStart(*_, allocator: std.mem.Allocator, step_number: usize, model_id: string)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .StepStart,
            step_number: step_number,
            model_id: model_id,
        });
    }

    pub fn emitToolCallStart(*_, allocator: std.mem.Allocator, step_number: usize, tc: ToolCall)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .ToolCallStart,
            step_number: step_number,
            tool_call_id: tc.tool_call_id,
            tool_name: tc.tool_name,
        });
    }

    pub fn emitToolCallFinish(*_, allocator: std.mem.Allocator, step_number: usize, tr: ToolResult, duration_ms: i64)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .ToolCallFinish,
            step_number: step_number,
            tool_call_id: tr.tool_call_id,
            tool_name: tr.tool_name,
            duration_ms: duration_ms,
            success: !tr.is_error,
            error_message: tr.error_message,
        });
    }

    pub fn emitStepFinish(*_, allocator: std.mem.Allocator, step: StepResult)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .StepFinish,
            step_number: step.step_number,
            finish_reason: step.finish_reason,
            usage: step.usage,
            duration_ms: step.duration_ms,
        });
    }

    pub fn emitFinish(*_, allocator: std.mem.Allocator, finish_reason: FinishReason, total_usage: LanguageModelUsage, total_duration_ms: i64)! {
        try _.emit(allocator, GenerateLifecycleEvent{
            kind: .Finish,
            finish_reason: finish_reason,
            usage: total_usage,
            duration_ms: total_duration_ms,
        });
    }

    pub fn countByKind(kind: GenerateEventKind): usize {
        let c: usize = 0;
        for (ev of _.history.items) {
            if (ev.kind == kind) c += 1;
        }
        return c;
    }

    pub fn totalToolCallDurationMs(): i64 {
        let total: i64 = 0;
        for (ev of _.history.items) {
            if (ev.kind == .ToolCallFinish) total += ev.duration_ms;
        }
        return total;
    }

    pub fn events(): []const GenerateLifecycleEvent {
        return _.history.items;
    }

    pub fn clear(*_) {
        _.history.clearRetainingCapacity();
    }
}

// ============================================================================
// Language Model Content Extraction & Conversion Utilities
// ============================================================================

pub fn extractTextContent(allocator: std.mem.Allocator, content: []const ModelContentPart): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (p of content) {
        if (p.kind == .Text && p.text.len > 0) {
            try buf.appendSlice(allocator, p.text);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub struct ReasoningOutputPart {
    text: string = "",
    signature: string = "",
    is_redacted: bool = false,
}

pub fn extractReasoningParts(allocator: std.mem.Allocator, content: []const ModelContentPart): ![]ReasoningOutputPart {
    let out = std.ArrayListUnmanaged(ReasoningOutputPart).empty;
    errdefer out.deinit(allocator);
    for (p of content) {
        if (p.kind == .Reasoning && p.text.len > 0) {
            try out.append(allocator, ReasoningOutputPart{
                text: p.text,
                is_redacted: false,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn extractReasoningText(allocator: std.mem.Allocator, content: []const ModelContentPart, separator: string): !string {
    let sep = if (separator.len > 0) separator else "\n";
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let count: usize = 0;
    for (p of content) {
        if (p.kind == .Reasoning && p.text.len > 0) {
            if (count > 0) try buf.appendSlice(allocator, sep);
            try buf.appendSlice(allocator, p.text);
            count += 1;
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn extractFilesFromContent(allocator: std.mem.Allocator, content: []const ModelContentPart): ![]GeneratedFile {
    let out = std.ArrayListUnmanaged(GeneratedFile).empty;
    errdefer out.deinit(allocator);
    for (p of content) {
        if (p.kind == .File && p.data.len > 0) {
            try out.append(allocator, try GeneratedFile.fromBytes(allocator, p.data, p.media_type));
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn extractSourcesFromContent(allocator: std.mem.Allocator, content: []const ModelContentPart): ![]Source {
    let out = std.ArrayListUnmanaged(Source).empty;
    errdefer out.deinit(allocator);
    for (p of content) {
        if (p.kind == .Source) {
            if (src := p.source) {
                try out.append(allocator, src);
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn isToolExecutionAllowedForFinishReason(reason: FinishReason): bool {
    switch (reason) {
        .ToolCalls, .Stop, .Other, .Unknown => return true,
        .Length, .ContentFilter, .Error => return false,
    }
}

// ============================================================================
// Active Tools Filtering & Tool Approval Collection / Resolution
// ============================================================================

pub fn filterActiveTools(
    allocator: std.mem.Allocator,
    tools: *const ToolSet,
    active_names: ([]const string)?
): ![]ToolDefinition {
    let out = std.ArrayListUnmanaged(ToolDefinition).empty;
    errdefer out.deinit(allocator);
    for (t of tools.tools.items) {
        if (act := active_names) {
            let found: bool = false;
            for (n of act) {
                if (strEq(n, t.name)) {
                    found = true;
                    break;
                }
            }
            if (!found) continue;
        }
        try out.append(allocator, t);
    }
    return try out.toOwnedSlice(allocator);
}

pub struct CollectedToolApprovals {
    approved_calls: []const ToolCall = [],
    denied_calls: []const ToolCall = [],
    pending_calls: []const ToolCall = [],
    denial_reasons: []const string = [],
}

pub fn collectToolApprovalsFromMessages(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage
): ![]ToolApprovalResponse {
    let out = std.ArrayListUnmanaged(ToolApprovalResponse).empty;
    errdefer out.deinit(allocator);
    for (m of messages) {
        for (p of m.parts) {
            if (p.kind == .ToolApprovalResponse) {
                try out.append(allocator, ToolApprovalResponse{
                    approval_id: p.approval_id,
                    approved: p.approved,
                    reason: p.approval_reason,
                });
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn partitionToolCallsByApproval(
    allocator: std.mem.Allocator,
    calls: []const ToolCall,
    tools: *const ToolSet,
    responses: []const ToolApprovalResponse
): !CollectedToolApprovals {
    let approved = std.ArrayListUnmanaged(ToolCall).empty;
    errdefer approved.deinit(allocator);
    let denied = std.ArrayListUnmanaged(ToolCall).empty;
    errdefer denied.deinit(allocator);
    let pending = std.ArrayListUnmanaged(ToolCall).empty;
    errdefer pending.deinit(allocator);
    let reasons = std.ArrayListUnmanaged(string).empty;
    errdefer reasons.deinit(allocator);

    for (tc of calls) {
        let needs_appr: bool = false;
        if (t := tools.get(tc.tool_name)) {
            needs_appr = t.needs_approval;
        }
        if (!needs_appr) {
            try approved.append(allocator, tc);
            continue;
        }
        let matched: ToolApprovalResponse? = null;
        for (r of responses) {
            if (strEq(r.approval_id, tc.tool_call_id)) {
                matched = r;
                break;
            }
        }
        if (mr := matched) {
            if (mr.approved) {
                try approved.append(allocator, tc);
            } else {
                try denied.append(allocator, tc);
                try reasons.append(allocator, if (mr.reason.len > 0) mr.reason else "Denied");
            }
        } else {
            try pending.append(allocator, tc);
        }
    }

    return CollectedToolApprovals{
        approved_calls: try approved.toOwnedSlice(allocator),
        denied_calls: try denied.toOwnedSlice(allocator),
        pending_calls: try pending.toOwnedSlice(allocator),
        denial_reasons: try reasons.toOwnedSlice(allocator),
    };
}

// ============================================================================
// Step Aggregation & Statistics Utilities
// ============================================================================

pub struct GenerationMetricsSummary {
    step_count: usize = 0,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_reasoning_tokens: u64 = 0,
    total_cached_tokens: u64 = 0,
    total_tool_calls: usize = 0,
    total_tool_errors: usize = 0,
    total_duration_ms: i64 = 0,
    avg_step_duration_ms: f64 = 0.0,
    tokens_per_second: f64 = 0.0,
}

pub fn summarizeGenerationSteps(steps: []const StepResult): GenerationMetricsSummary {
    let summary = GenerationMetricsSummary{ step_count: steps.len };
    for (s of steps) {
        summary.total_input_tokens += s.usage.input_tokens;
        summary.total_output_tokens += s.usage.output_tokens;
        summary.total_reasoning_tokens += s.usage.reasoning_tokens;
        summary.total_cached_tokens += s.usage.cached_input_tokens;
        summary.total_tool_calls += s.tool_calls.len;
        for (tr of s.tool_results) {
            if (tr.is_error) summary.total_tool_errors += 1;
        }
        summary.total_duration_ms += s.duration_ms;
    }
    if (steps.len > 0) {
        summary.avg_step_duration_ms = @as(f64, @floatFromInt(summary.total_duration_ms)) / @as(f64, @floatFromInt(steps.len));
    }
    if (summary.total_duration_ms > 0 && summary.total_output_tokens > 0) {
        let secs = @as(f64, @floatFromInt(summary.total_duration_ms)) / 1000.0;
        summary.tokens_per_second = @as(f64, @floatFromInt(summary.total_output_tokens)) / secs;
    }
    return summary;
}

pub fn resolveGeneratedFileData(allocator: std.mem.Allocator, raw: []const u8, base64_in: string, media_type_hint: string): !GeneratedFile {
    if (raw.len > 0) {
        return try GeneratedFile.fromBytes(allocator, raw, media_type_hint);
    }
    if (base64_in.len > 0) {
        return try GeneratedFile.fromBase64(allocator, base64_in, media_type_hint);
    }
    return GeneratedFile{ media_type: if (media_type_hint.len > 0) media_type_hint else "application/octet-stream" };
}

pub fn formatStepReport(allocator: std.mem.Allocator, steps: []const StepResult): !string {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let m = summarizeGenerationSteps(steps);
    let head = try std.fmt.allocPrint(
        allocator,
        "Steps: {d} | In: {d} tok | Out: {d} tok | Tools: {d} (err: {d}) | Duration: {d}ms\n",
        .{
            m.step_count,
            m.total_input_tokens,
            m.total_output_tokens,
            m.total_tool_calls,
            m.total_tool_errors,
            m.total_duration_ms,
        }
    );
    defer allocator.free(head);
    try buf.appendSlice(allocator, head);
    for (s of steps) {
        let line = try std.fmt.allocPrint(
            allocator,
            "  Step {d}: finish={s} text_len={d} tools={d} dur={d}ms\n",
            .{ s.step_number, finishReasonName(s.finish_reason), s.text.len, s.tool_calls.len, s.duration_ms }
        );
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
    }
    return try buf.toOwnedSlice(allocator);
}
