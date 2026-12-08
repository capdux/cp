// generateText & Multi-Step Tool Execution Engine
// (1:1 port of ai@7.1.1 src/generate-text/generate-text.ts & helpers).

import { strEq } from "cap:ascii";
import { AIError, noOutputGeneratedError } from "./errors.cp";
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
    CallSettings,
    LanguageModelV2,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    ModelContentPart,
    ModelContentKind,
    ModelResponseFormat,
    ModelToolSpec,
    finishReasonName,
    addLanguageModelUsage,
} from "./types.cp";
import {
    CoreMessage,
    ContentPart,
    PromptInput,
    standardizePrompt,
    convertToModelMessages,
    assistantPartsMessage,
    toolResultMessage,
} from "./prompt.cp";
import {
    ToolSet,
    ToolChoice,
    ToolCall,
    ToolResult,
    ToolApprovalRequest,
    ToolApprovalResponse,
    RepairToolCallFn,
    parseToolCall,
    executeToolCall,
} from "./tool.cp";
import {
    StepSummary,
    StopCondition,
    PrepareStepContext,
    PrepareStepFn,
    isStopConditionMet,
    stepCountIs,
} from "./stop_condition.cp";
import { OutputSpec, parseCompleteOutput } from "./output.cp";
import { TelemetrySettings, Tracer, Span, SpanKind, assembleOperationName } from "./telemetry.cp";
import { AbortSignal } from "./retry.cp";
import { currentTimeMs, generatePrefixedId } from "./util.cp";
const std = @import("std");

pub struct StepResult {
    step_number: usize = 0,
    text: string = "",
    reasoning_text: string = "",
    files: []const GeneratedFile = [],
    sources: []const Source = [],
    tool_calls: []const ToolCall = [],
    tool_results: []const ToolResult = [],
    approval_requests: []const ToolApprovalRequest = [],
    finish_reason: FinishReason = .Stop,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    request: RequestMetadata = RequestMetadata{},
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    duration_ms: i64 = 0,

    pub fn toSummary(): StepSummary {
        return StepSummary{
            step_number: _.step_number,
            text: _.text,
            reasoning_text: _.reasoning_text,
            finish_reason: _.finish_reason,
            tool_calls: _.tool_calls,
            tool_results: _.tool_results,
            usage: _.usage,
            warnings: _.warnings,
        };
    }

    pub fn tokensPerSecond(): f64 {
        return calculateTokensPerSecond(_.usage.output_tokens, _.duration_ms);
    }
}

pub type OnStepFinishFn = fn (StepResult) void;
pub type OnGenerateFinishFn = fn (*const GenerateTextResult) void;

pub struct GenerateTextOptions {
    model: LanguageModelV2,
    system: string? = null,
    prompt: string? = null,
    messages: []const CoreMessage = [],
    tools: (*const ToolSet)? = null,
    tool_choice: ToolChoice = ToolChoice.auto(),
    active_tools: ([]const string)? = null,
    stop_when: []const StopCondition = [],
    prepare_step: PrepareStepFn? = null,
    repair_tool_call: RepairToolCallFn? = null,
    approvals: []const ToolApprovalResponse = [],
    output: OutputSpec? = null,
    settings: CallSettings = CallSettings{},
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
    telemetry: TelemetrySettings = TelemetrySettings{},
    tracer: (*Tracer)? = null,
    on_step_finish: OnStepFinishFn? = null,
    on_finish: OnGenerateFinishFn? = null,
    max_steps_guard: usize = 100,
}

pub struct GenerateTextResult {
    text: string = "",
    reasoning_text: string = "",
    files: []const GeneratedFile = [],
    sources: []const Source = [],
    tool_calls: []const ToolCall = [],
    tool_results: []const ToolResult = [],
    approval_requests: []const ToolApprovalRequest = [],
    finish_reason: FinishReason = .Stop,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    steps: []const StepResult = [],
    response_messages: []const CoreMessage = [],
    output: JSONValue? = null,
    request: RequestMetadata = RequestMetadata{},
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    total_duration_ms: i64 = 0,
    err_info: AIError? = null,

    pub fn stepCount(): usize {
        return _.steps.len;
    }

    pub fn hasToolCalls(): bool {
        return _.tool_calls.len > 0;
    }

    pub fn hasPendingApprovals(): bool {
        return _.approval_requests.len > 0;
    }

    pub fn tokensPerSecond(): f64 {
        return calculateTokensPerSecond(_.total_usage.output_tokens, _.total_duration_ms);
    }
}

pub fn calculateTokensPerSecond(output_tokens: u64, duration_ms: i64): f64 {
    if (duration_ms <= 0 || output_tokens == 0) return 0.0;
    let secs: f64 = @as(f64, @floatFromInt(duration_ms)) / 1000.0;
    return @as(f64, @floatFromInt(output_tokens)) / secs;
}

pub fn generateText(allocator: std.mem.Allocator, opts: GenerateTextOptions): !GenerateTextResult {
    let start_ms = currentTimeMs();
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }

    let std_prompt = try standardizePrompt(allocator, PromptInput{
        system: opts.system,
        prompt: opts.prompt,
        messages: opts.messages,
    });

    let conversation = std.ArrayListUnmanaged(CoreMessage).empty;
    errdefer conversation.deinit(allocator);
    for (m of std_prompt.messages) {
        try conversation.append(allocator, m);
    }

    let response_msgs = std.ArrayListUnmanaged(CoreMessage).empty;
    errdefer response_msgs.deinit(allocator);

    let steps = std.ArrayListUnmanaged(StepResult).empty;
    errdefer steps.deinit(allocator);

    let summaries = std.ArrayListUnmanaged(StepSummary).empty;
    defer summaries.deinit(allocator);

    let total_usage = LanguageModelUsage.zero();
    let step_idx: usize = 0;

    let root_span: Span? = null;
    if (opts.telemetry.is_enabled && opts.tracer != null) {
        let op_name = try assembleOperationName(allocator, "ai.generateText", opts.telemetry);
        let sp = try Span.start(allocator, op_name, .Client, "", "");
        try sp.setStringAttribute(allocator, "ai.model.id", opts.model.model_id);
        try sp.setStringAttribute(allocator, "ai.model.provider", opts.model.provider);
        root_span = sp;
    }

    while (step_idx < opts.max_steps_guard) {
        if (sig := opts.abort_signal) {
            try sig.checkAborted();
        }

        let step_model = opts.model;
        let step_system = std_prompt.system;
        let step_messages: []const CoreMessage = conversation.items;
        let step_tool_choice = opts.tool_choice;
        let step_active_tools = opts.active_tools;
        let step_temp = opts.settings.temperature;
        let step_max_tokens = opts.settings.max_output_tokens;

        if (prep := opts.prepare_step) {
            let pr = try prep(allocator, PrepareStepContext{
                step_number: step_idx,
                steps: summaries.items,
                messages: conversation.items,
                model: step_model,
            });
            if (m := pr.model) step_model = m;
            if (tc := pr.tool_choice) step_tool_choice = tc;
            if (at := pr.active_tools) step_active_tools = at;
            if (sys := pr.system) step_system = sys;
            if (msgs := pr.messages) step_messages = msgs;
            if (t := pr.temperature) step_temp = t;
            if (mt := pr.max_output_tokens) step_max_tokens = mt;
        }

        let model_msgs = try convertToModelMessages(allocator, step_messages);
        let model_tools: []const ModelToolSpec = [];
        if (ts := opts.tools) {
            model_tools = try ts.toModelToolSpecs(allocator, step_active_tools);
        }

        let resp_fmt = ModelResponseFormat{};
        if (out_spec := opts.output) {
            resp_fmt = try out_spec.toResponseFormat(allocator);
        }

        let call_opts = LanguageModelV2CallOptions{
            system: step_system,
            prompt_messages: model_msgs,
            max_output_tokens: step_max_tokens,
            temperature: step_temp,
            top_p: opts.settings.top_p,
            top_k: opts.settings.top_k,
            presence_penalty: opts.settings.presence_penalty,
            frequency_penalty: opts.settings.frequency_penalty,
            stop_sequences: opts.settings.stop_sequences,
            seed: opts.settings.seed,
            tools: model_tools,
            tool_choice: step_tool_choice.toModelToolChoice(),
            response_format: resp_fmt,
            headers: opts.settings.headers,
            provider_options: opts.provider_options,
        };

        let step_start = currentTimeMs();
        let gen_res = try step_model.generate(allocator, call_opts);
        let step_dur = currentTimeMs() - step_start;

        if (err_val := gen_res.err_info) {
            return GenerateTextResult{
                err_info: err_val,
                steps: try steps.toOwnedSlice(allocator),
                total_usage: total_usage,
                total_duration_ms: currentTimeMs() - start_ms,
            };
        }

        // Extract text, reasoning, files, sources, and tool calls from model content parts
        let text_buf = std.ArrayListUnmanaged(u8).empty;
        let reasoning_buf = std.ArrayListUnmanaged(u8).empty;
        let files_list = std.ArrayListUnmanaged(GeneratedFile).empty;
        let sources_list = std.ArrayListUnmanaged(Source).empty;
        let tool_calls_list = std.ArrayListUnmanaged(ToolCall).empty;
        let assistant_parts = std.ArrayListUnmanaged(ContentPart).empty;

        for (part of gen_res.content) {
            switch (part.kind) {
                .Text => {
                    try text_buf.appendSlice(allocator, part.text);
                    try assistant_parts.append(allocator, ContentPart.textPart(part.text));
                },
                .Reasoning => {
                    try reasoning_buf.appendSlice(allocator, part.text);
                    try assistant_parts.append(allocator, ContentPart.reasoningPart(part.text, ""));
                },
                .File => {
                    let gf = try GeneratedFile.fromBytes(allocator, part.data, part.media_type);
                    try files_list.append(allocator, gf);
                    try assistant_parts.append(allocator, ContentPart.filePart(part.data, part.media_type, ""));
                },
                .Source => {
                    if (src := part.source) {
                        try sources_list.append(allocator, src);
                    }
                },
                .ToolCall => {
                    let tcid = if (part.tool_call_id.len > 0) part.tool_call_id else try generatePrefixedId(allocator, "call", 12);
                    let tc: ToolCall = ToolCall{
                        tool_call_id: tcid,
                        tool_name: part.tool_name,
                        raw_input: part.input_json,
                        provider_executed: part.provider_executed,
                    };
                    if (ts := opts.tools) {
                        tc = try parseToolCall(allocator, tcid, part.tool_name, part.input_json, ts, opts.repair_tool_call);
                    }
                    try tool_calls_list.append(allocator, tc);
                    try assistant_parts.append(allocator, ContentPart.toolCallPart(tc.tool_call_id, tc.tool_name, tc.input, tc.raw_input));
                },
                .ToolResult => {},
            }
        }

        let step_text = try text_buf.toOwnedSlice(allocator);
        let step_reasoning = try reasoning_buf.toOwnedSlice(allocator);
        let step_files = try files_list.toOwnedSlice(allocator);
        let step_sources = try sources_list.toOwnedSlice(allocator);
        let step_tool_calls = try tool_calls_list.toOwnedSlice(allocator);

        // Append assistant message to conversation & response messages
        if (assistant_parts.items.len > 0) {
            let amsg = assistantPartsMessage(try assistant_parts.toOwnedSlice(allocator));
            try conversation.append(allocator, amsg);
            try response_msgs.append(allocator, amsg);
        }

        // Execute client tool calls if tools are provided
        let tool_results_list = std.ArrayListUnmanaged(ToolResult).empty;
        let approval_list = std.ArrayListUnmanaged(ToolApprovalRequest).empty;
        let tool_msg_parts = std.ArrayListUnmanaged(ContentPart).empty;

        if (ts := opts.tools) {
            for (tc of step_tool_calls) {
                if (tc.provider_executed) continue;
                let exec_res = try executeToolCall(
                    allocator,
                    tc,
                    ts,
                    conversation.items,
                    opts.abort_signal,
                    opts.approvals
                );
                if (tr := exec_res.tool_result) {
                    try tool_results_list.append(allocator, tr);
                    try tool_msg_parts.append(allocator, ContentPart.toolResultPart(
                        tr.tool_call_id,
                        tr.tool_name,
                        tr.output,
                        tr.output_json,
                        tr.is_error
                    ));
                }
                if (ar := exec_res.approval_request) {
                    try approval_list.append(allocator, ar);
                }
            }
        }

        let step_tool_results = try tool_results_list.toOwnedSlice(allocator);
        let step_approvals = try approval_list.toOwnedSlice(allocator);

        if (tool_msg_parts.items.len > 0) {
            let tmsg = toolResultMessage(try tool_msg_parts.toOwnedSlice(allocator));
            try conversation.append(allocator, tmsg);
            try response_msgs.append(allocator, tmsg);
        }

        total_usage = addLanguageModelUsage(total_usage, gen_res.usage);

        let step_res = StepResult{
            step_number: step_idx,
            text: step_text,
            reasoning_text: step_reasoning,
            files: step_files,
            sources: step_sources,
            tool_calls: step_tool_calls,
            tool_results: step_tool_results,
            approval_requests: step_approvals,
            finish_reason: gen_res.finish_reason,
            usage: gen_res.usage,
            warnings: gen_res.warnings,
            request: gen_res.request,
            response: gen_res.response,
            provider_metadata: gen_res.provider_metadata,
            duration_ms: step_dur,
        };

        try steps.append(allocator, step_res);
        try summaries.append(allocator, step_res.toSummary());

        if (cb := opts.on_step_finish) {
            cb(step_res);
        }

        step_idx += 1;

        // Continue loop only if we executed client tool calls and stop conditions are not met
        let has_client_results = step_tool_results.len > 0 && step_approvals.len == 0;
        if (!has_client_results) break;
        if (isStopConditionMet(opts.stop_when, summaries.items)) break;
    }

    let final_steps = try steps.toOwnedSlice(allocator);
    let last_step = if (final_steps.len > 0) final_steps[final_steps.len - 1] else StepResult{};

    let parsed_output: JSONValue? = null;
    let out_err: AIError? = null;
    if (out_spec := opts.output) {
        let opr = try parseCompleteOutput(allocator, out_spec, last_step.text);
        if (opr.success) {
            parsed_output = opr.value;
        } else {
            out_err = opr.err_info;
        }
    }

    if (sp := root_span) {
        if (tr := opts.tracer) {
            let mut_sp = sp;
            try mut_sp.setIntAttribute(allocator, "ai.usage.promptTokens", @intCast(total_usage.input_tokens));
            try mut_sp.setIntAttribute(allocator, "ai.usage.completionTokens", @intCast(total_usage.output_tokens));
            try mut_sp.setStringAttribute(allocator, "ai.response.finishReason", finishReasonName(last_step.finish_reason));
            try tr.recordFinishedSpan(allocator, &mut_sp);
        }
    }

    let result = GenerateTextResult{
        text: last_step.text,
        reasoning_text: last_step.reasoning_text,
        files: last_step.files,
        sources: last_step.sources,
        tool_calls: last_step.tool_calls,
        tool_results: last_step.tool_results,
        approval_requests: last_step.approval_requests,
        finish_reason: last_step.finish_reason,
        usage: last_step.usage,
        total_usage: total_usage,
        warnings: last_step.warnings,
        steps: final_steps,
        response_messages: try response_msgs.toOwnedSlice(allocator),
        output: parsed_output,
        request: last_step.request,
        response: last_step.response,
        provider_metadata: last_step.provider_metadata,
        total_duration_ms: currentTimeMs() - start_ms,
        err_info: out_err,
    };

    if (fin_cb := opts.on_finish) {
        fin_cb(&result);
    }

    return result;
}
