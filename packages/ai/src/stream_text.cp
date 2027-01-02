// streamText & Multi-Step Streaming Orchestrator
// (1:1 port of ai@7.1.1 src/generate-text/stream-text.ts).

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
    CallSettings,
    LanguageModelV2,
    LanguageModelV2CallOptions,
    ModelStreamPartKind,
    ModelResponseFormat,
    ModelToolSpec,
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
} from "./stop_condition.cp";
import { OutputSpec, parseCompleteOutput, parsePartialOutput } from "./output.cp";
import { StepResult, OnStepFinishFn } from "./generate_text.cp";
import {
    TextStreamPart,
    TextStreamPartKind,
    SmoothStreamOptions,
    SmoothStream,
    TextStreamResponse,
    createTextStreamResponse,
    filterTextDeltas,
} from "./text_stream.cp";
import { TelemetrySettings, Tracer } from "./telemetry.cp";
import { AbortSignal } from "./retry.cp";
import { currentTimeMs, generatePrefixedId } from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub type OnStreamChunkFn = fn (TextStreamPart) void;
pub type OnStreamErrorFn = fn (string) void;
pub type OnStreamFinishFn = fn (*const StreamTextResult) void;

pub struct StreamTextOptions {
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
    smooth_stream: SmoothStreamOptions? = null,
    include_raw_chunks: bool = false,
    telemetry: TelemetrySettings = TelemetrySettings{},
    tracer: (*Tracer)? = null,
    on_chunk: OnStreamChunkFn? = null,
    on_error: OnStreamErrorFn? = null,
    on_step_finish: OnStepFinishFn? = null,
    on_finish: OnStreamFinishFn? = null,
    max_steps_guard: usize = 100,
}

pub struct StreamTextResult {
    full_stream: []const TextStreamPart = [],
    text_stream: []const string = [],
    partial_output_stream: []const JSONValue = [],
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
    total_duration_ms: i64 = 0,
    err_info: AIError? = null,

    pub fn toTextStreamResponse(allocator: std.mem.Allocator, status: u16): !TextStreamResponse {
        return try createTextStreamResponse(allocator, _.full_stream, status);
    }

    pub fn chunkCount(): usize {
        return _.text_stream.len;
    }

    pub fn partCount(): usize {
        return _.full_stream.len;
    }
}

pub fn streamText(allocator: std.mem.Allocator, opts: StreamTextOptions): !StreamTextResult {
    let start_ms = currentTimeMs();
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }

    let std_prompt = try standardizePrompt(allocator, PromptInput{
        system: opts.system,
        prompt: opts.prompt,
        messages: opts.messages,
    });

    let conversation = ManagedVec<CoreMessage>.init(allocator);
    for (m of std_prompt.messages) {
        try conversation.push(m);
    }

    let response_msgs = ManagedVec<CoreMessage>.init(allocator);
    let full_parts = ManagedVec<TextStreamPart>.init(allocator);
    let partial_outputs = ManagedVec<JSONValue>.init(allocator);
    let steps = ManagedVec<StepResult>.init(allocator);

    let summaries = ManagedVec<StepSummary>.init(allocator);

    try full_parts.push(TextStreamPart{ kind: .Start });

    let total_usage = LanguageModelUsage.zero();
    let step_idx: usize = 0;

    while (step_idx < opts.max_steps_guard) {
        if (sig := opts.abort_signal) {
            if (sig.isAborted()) {
                try full_parts.push(TextStreamPart{ kind: .Abort });
                break;
            }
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
        let stream_res = try step_model.stream(allocator, call_opts);
        if (err_val := stream_res.err_info) {
            if (ecb := opts.on_error) ecb(err_val.message);
            try full_parts.push(TextStreamPart.errPart(err_val.message));
            return StreamTextResult{
                full_stream: try full_parts.toOwnedSlice(),
                err_info: err_val,
                steps: try steps.toOwnedSlice(),
                total_usage: total_usage,
                total_duration_ms: currentTimeMs() - start_ms,
            };
        }

        let step_parts = ManagedVec<TextStreamPart>.init(allocator);
        try step_parts.push(TextStreamPart{ kind: .StartStep });

        let text_buf = OwnedBytes.init(allocator);
        let reasoning_buf = OwnedBytes.init(allocator);
        let files_list = ManagedVec<GeneratedFile>.init(allocator);
        let sources_list = ManagedVec<Source>.init(allocator);
        let tool_calls_list = ManagedVec<ToolCall>.init(allocator);
        let assistant_parts = ManagedVec<ContentPart>.init(allocator);

        let step_finish_reason: FinishReason = .Stop;
        let step_usage = LanguageModelUsage.zero();
        let step_warnings: []const CallWarning = [];
        let step_resp = stream_res.response;

        for (mp of stream_res.parts) {
            switch (mp.kind) {
                .StreamStart => {
                    step_warnings = mp.warnings;
                },
                .ResponseMetadata => {
                    if (rm := mp.response_metadata) step_resp = rm;
                },
                .TextStart => {
                    try step_parts.push(TextStreamPart{ kind: .TextStart, id: mp.id });
                },
                .TextDelta => {
                    try text_buf.appendSlice(mp.delta);
                    try step_parts.push(TextStreamPart.textDelta(mp.id, mp.delta));
                    if (out_spec := opts.output) {
                        let po = try parsePartialOutput(allocator, out_spec, text_buf.items);
                        if (po.has_value) {
                            try partial_outputs.push(po.value);
                        }
                    }
                },
                .TextEnd => {
                    try step_parts.push(TextStreamPart{ kind: .TextEnd, id: mp.id });
                },
                .ReasoningStart => {
                    try step_parts.push(TextStreamPart{ kind: .ReasoningStart, id: mp.id });
                },
                .ReasoningDelta => {
                    try reasoning_buf.appendSlice(mp.delta);
                    try step_parts.push(TextStreamPart.reasoningDelta(mp.id, mp.delta));
                },
                .ReasoningEnd => {
                    try step_parts.push(TextStreamPart{ kind: .ReasoningEnd, id: mp.id });
                },
                .ToolInputStart => {
                    try step_parts.push(TextStreamPart{ kind: .ToolInputStart, id: mp.tool_call_id, text: mp.tool_name });
                },
                .ToolInputDelta => {
                    try step_parts.push(TextStreamPart{ kind: .ToolInputDelta, id: mp.tool_call_id, text: mp.delta });
                },
                .ToolInputEnd => {
                    try step_parts.push(TextStreamPart{ kind: .ToolInputEnd, id: mp.tool_call_id });
                },
                .ToolCall => {
                    let tcid = if (mp.tool_call_id.len > 0) mp.tool_call_id else try generatePrefixedId(allocator, "call", 12);
                    let tc: ToolCall = ToolCall{
                        tool_call_id: tcid,
                        tool_name: mp.tool_name,
                        raw_input: mp.input_json,
                    };
                    if (ts := opts.tools) {
                        tc = try parseToolCall(allocator, tcid, mp.tool_name, mp.input_json, ts, opts.repair_tool_call);
                    }
                    try tool_calls_list.push(tc);
                    try step_parts.push(TextStreamPart{ kind: .ToolCall, tool_call: tc });
                    try assistant_parts.push(ContentPart.toolCallPart(tc.tool_call_id, tc.tool_name, tc.input, tc.raw_input));
                },
                .File => {
                    let gf = try GeneratedFile.fromBytes(allocator, mp.data, mp.media_type);
                    try files_list.push(gf);
                    try step_parts.push(TextStreamPart{ kind: .File, file: gf });
                },
                .Source => {
                    if (src := mp.source) {
                        try sources_list.push(src);
                        try step_parts.push(TextStreamPart{ kind: .Source, source: src });
                    }
                },
                .Finish => {
                    step_finish_reason = mp.finish_reason;
                    step_usage = mp.usage;
                },
                .Raw => {
                    if (opts.include_raw_chunks) {
                        try step_parts.push(TextStreamPart{ kind: .Raw, raw_value: mp.delta });
                    }
                },
                .Error => {
                    if (ecb := opts.on_error) ecb(mp.error_message);
                    try step_parts.push(TextStreamPart.errPart(mp.error_message));
                },
                .ToolResult => {},
            }
        }

        let step_text = try text_buf.toOwnedSlice();
        let step_reasoning = try reasoning_buf.toOwnedSlice();
        if (step_reasoning.len > 0) {
            try assistant_parts.push(ContentPart.reasoningPart(step_reasoning, ""));
        }
        if (step_text.len > 0) {
            try assistant_parts.push(ContentPart.textPart(step_text));
        }
        if (assistant_parts.items.len > 0) {
            let amsg = assistantPartsMessage(try assistant_parts.toOwnedSlice());
            try conversation.push(amsg);
            try response_msgs.push(amsg);
        }

        // Apply optional smooth stream transform to this step's parts
        let raw_step_parts = try step_parts.toOwnedSlice();
        let final_step_parts = if (sm_opts := opts.smooth_stream)
            try SmoothStream.transformParts(allocator, sm_opts, raw_step_parts)
        else
            raw_step_parts;

        for (sp of final_step_parts) {
            try full_parts.push(sp);
            if (ccb := opts.on_chunk) ccb(sp);
        }

        // Execute tool calls
        let step_tool_calls = try tool_calls_list.toOwnedSlice();
        let tool_results_list = ManagedVec<ToolResult>.init(allocator);
        let approval_list = ManagedVec<ToolApprovalRequest>.init(allocator);
        let tool_msg_parts = ManagedVec<ContentPart>.init(allocator);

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
                    try tool_results_list.push(tr);
                    let tr_part = TextStreamPart{ kind: .ToolResult, tool_result: tr };
                    try full_parts.push(tr_part);
                    if (ccb := opts.on_chunk) ccb(tr_part);
                    try tool_msg_parts.push(ContentPart.toolResultPart(
                        tr.tool_call_id,
                        tr.tool_name,
                        tr.output,
                        tr.output_json,
                        tr.is_error
                    ));
                }
                if (ar := exec_res.approval_request) {
                    try approval_list.push(ar);
                    let ar_part = TextStreamPart{ kind: .ToolApprovalRequest, approval_request: ar };
                    try full_parts.push(ar_part);
                    if (ccb := opts.on_chunk) ccb(ar_part);
                }
            }
        }

        let step_tool_results = try tool_results_list.toOwnedSlice();
        let step_approvals = try approval_list.toOwnedSlice();

        if (tool_msg_parts.items.len > 0) {
            let tmsg = toolResultMessage(try tool_msg_parts.toOwnedSlice());
            try conversation.push(tmsg);
            try response_msgs.push(tmsg);
        }

        total_usage = addLanguageModelUsage(total_usage, step_usage);
        let fin_step_part = TextStreamPart.finishStep(step_finish_reason, step_usage);
        try full_parts.push(fin_step_part);

        let step_res = StepResult{
            step_number: step_idx,
            text: step_text,
            reasoning_text: step_reasoning,
            files: try files_list.toOwnedSlice(),
            sources: try sources_list.toOwnedSlice(),
            tool_calls: step_tool_calls,
            tool_results: step_tool_results,
            approval_requests: step_approvals,
            finish_reason: step_finish_reason,
            usage: step_usage,
            warnings: step_warnings,
            request: stream_res.request,
            response: step_resp,
            duration_ms: currentTimeMs() - step_start,
        };

        try steps.push(step_res);
        try summaries.push(step_res.toSummary());
        if (scb := opts.on_step_finish) scb(step_res);

        step_idx += 1;
        let has_client_results = step_tool_results.len > 0 && step_approvals.len == 0;
        if (!has_client_results) break;
        if (isStopConditionMet(opts.stop_when, summaries.items)) break;
    }

    let final_steps = try steps.toOwnedSlice();
    let last_step = if (final_steps.len > 0) final_steps[final_steps.len - 1] else StepResult{};

    try full_parts.push(TextStreamPart.finish(last_step.finish_reason, total_usage));
    let owned_full = try full_parts.toOwnedSlice();
    let owned_text_stream = try filterTextDeltas(allocator, owned_full);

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

    let res = StreamTextResult{
        full_stream: owned_full,
        text_stream: owned_text_stream,
        partial_output_stream: try partial_outputs.toOwnedSlice(),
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
        response_messages: try response_msgs.toOwnedSlice(),
        output: parsed_output,
        total_duration_ms: currentTimeMs() - start_ms,
        err_info: out_err,
    };

    if (fcb := opts.on_finish) fcb(&res);
    return res;
}
