// ToolLoopAgent & Agent Memory / Orchestration
// (1:1 port of ai@7.1.1 src/agent/*).

import {
    LanguageModelV2,
    CallSettings,
    ProviderMetadata,
    JSONValue,
} from "./types.cp";
import { CoreMessage, userMessage, pruneMessages, PruneMessagesOptions, estimatePromptTokens } from "./prompt.cp";
import { ToolSet, ToolDefinition, ToolChoice, ToolApprovalResponse, RepairToolCallFn } from "./tool.cp";
import { StopCondition, PrepareStepFn, stepCountIs } from "./stop_condition.cp";
import { OutputSpec } from "./output.cp";
import { generateText, GenerateTextOptions, GenerateTextResult, OnStepFinishFn, OnGenerateFinishFn } from "./generate_text.cp";
import { streamText, StreamTextOptions, StreamTextResult, OnStreamChunkFn, OnStreamErrorFn, OnStreamFinishFn } from "./stream_text.cp";
import { SmoothStreamOptions } from "./text_stream.cp";
import { TelemetrySettings, Tracer } from "./telemetry.cp";
import { AbortSignal } from "./retry.cp";
import { generatePrefixedId } from "./util.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct AgentSettings {
    id: string = "",
    name: string = "agent",
    instructions: string = "",
    model: LanguageModelV2,
    tools: (*ToolSet)? = null,
    tool_choice: ToolChoice = ToolChoice.auto(),
    active_tools: ([]const string)? = null,
    stop_when: []const StopCondition = [],
    prepare_step: PrepareStepFn? = null,
    repair_tool_call: RepairToolCallFn? = null,
    output: OutputSpec? = null,
    settings: CallSettings = CallSettings{},
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    telemetry: TelemetrySettings = TelemetrySettings{},
    tracer: (*Tracer)? = null,
    max_history_messages: usize = 100,
    max_history_tokens: u64 = 0,
}

pub struct AgentCallParameters {
    prompt: string? = null,
    messages: []const CoreMessage = [],
    approvals: []const ToolApprovalResponse = [],
    abort_signal: AbortSignal? = null,
    smooth_stream: SmoothStreamOptions? = null,
    on_step_finish: OnStepFinishFn? = null,
    on_finish: OnGenerateFinishFn? = null,
    on_stream_chunk: OnStreamChunkFn? = null,
    on_stream_error: OnStreamErrorFn? = null,
    on_stream_finish: OnStreamFinishFn? = null,
}

pub struct AgentMemory {
    messages: ManagedVec<CoreMessage> = ManagedVec<CoreMessage>.init(std.heap.page_allocator),
    max_messages: usize = 100,
    max_tokens: u64 = 0,

    pub static fn init(max_messages: usize, max_tokens: u64): AgentMemory {
        return AgentMemory{
            max_messages: if (max_messages == 0) 100 else max_messages,
            max_tokens: max_tokens,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.messages.deinit();
    }

    pub fn append(*_, allocator: std.mem.Allocator, msg: CoreMessage)! {
        if (_.messages.buf.len == 0) _.messages.alloc = allocator;
        try _.messages.push(msg);
        _.enforceBudget();
    }

    pub fn appendSlice(*_, allocator: std.mem.Allocator, msgs: []const CoreMessage)! {
        if (_.messages.buf.len == 0) _.messages.alloc = allocator;
        for (m of msgs) {
            try _.messages.push(m);
        }
        _.enforceBudget();
    }

    fn enforceBudget(*_) {
        while (_.messages.items.len > _.max_messages) {
            * = _.messages.orderedRemove(0);
        }
        if (_.max_tokens > 0) {
            while (_.messages.items.len > 1 && estimatePromptTokens("", _.messages.items) > _.max_tokens) {
                * = _.messages.orderedRemove(0);
            }
        }
    }

    pub fn prune(*_, allocator: std.mem.Allocator, opts: PruneMessagesOptions)! {
        let pruned = try pruneMessages(allocator, _.messages.items, opts);
        _.messages.clearRetainingCapacity();
        if (_.messages.buf.len == 0) _.messages.alloc = allocator;
        for (m of pruned) {
            try _.messages.push(m);
        }
        unsafe { allocator.free(pruned); }
    }

    pub fn clear(*_) {
        _.messages.clearRetainingCapacity();
    }

    pub fn items(): []const CoreMessage {
        return _.messages.items;
    }

    pub fn len(): usize {
        return _.messages.items.len;
    }
}

pub struct ToolLoopAgent {
    id: string = "",
    name: string = "agent",
    settings: AgentSettings,
    memory: AgentMemory,
    default_stop: [1]StopCondition = [stepCountIs(20)],

    pub static fn init(allocator: std.mem.Allocator, settings: AgentSettings): !ToolLoopAgent {
        let aid = if (settings.id.len > 0) settings.id else try generatePrefixedId(allocator, "agent", 10);
        return ToolLoopAgent{
            id: aid,
            name: settings.name,
            settings: settings,
            memory: AgentMemory.init(settings.max_history_messages, settings.max_history_tokens),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.memory.deinit(allocator);
    }

    pub fn generate(*_, allocator: std.mem.Allocator, params: AgentCallParameters): !GenerateTextResult {
        let stop_conds = if (_.settings.stop_when.len > 0) _.settings.stop_when else &_.default_stop;
        let tools_const: (*const ToolSet)? = null;
        if (ts := _.settings.tools) {
            tools_const = ts;
        }
        return try generateText(allocator, GenerateTextOptions{
            model: _.settings.model,
            system: if (_.settings.instructions.len > 0) _.settings.instructions else null,
            prompt: params.prompt,
            messages: params.messages,
            tools: tools_const,
            tool_choice: _.settings.tool_choice,
            active_tools: _.settings.active_tools,
            stop_when: stop_conds,
            prepare_step: _.settings.prepare_step,
            repair_tool_call: _.settings.repair_tool_call,
            approvals: params.approvals,
            output: _.settings.output,
            settings: _.settings.settings,
            provider_options: _.settings.provider_options,
            abort_signal: params.abort_signal,
            telemetry: _.settings.telemetry,
            tracer: _.settings.tracer,
            on_step_finish: params.on_step_finish,
            on_finish: params.on_finish,
        });
    }

    pub fn stream(*_, allocator: std.mem.Allocator, params: AgentCallParameters): !StreamTextResult {
        let stop_conds = if (_.settings.stop_when.len > 0) _.settings.stop_when else &_.default_stop;
        let tools_const: (*const ToolSet)? = null;
        if (ts := _.settings.tools) {
            tools_const = ts;
        }
        return try streamText(allocator, StreamTextOptions{
            model: _.settings.model,
            system: if (_.settings.instructions.len > 0) _.settings.instructions else null,
            prompt: params.prompt,
            messages: params.messages,
            tools: tools_const,
            tool_choice: _.settings.tool_choice,
            active_tools: _.settings.active_tools,
            stop_when: stop_conds,
            prepare_step: _.settings.prepare_step,
            repair_tool_call: _.settings.repair_tool_call,
            approvals: params.approvals,
            output: _.settings.output,
            settings: _.settings.settings,
            provider_options: _.settings.provider_options,
            abort_signal: params.abort_signal,
            smooth_stream: params.smooth_stream,
            telemetry: _.settings.telemetry,
            tracer: _.settings.tracer,
            on_chunk: params.on_stream_chunk,
            on_error: params.on_stream_error,
            on_step_finish: params.on_step_finish,
            on_finish: params.on_stream_finish,
        });
    }

    pub fn chat(*_, allocator: std.mem.Allocator, user_text: string): !GenerateTextResult {
        try _.memory.append(allocator, userMessage(user_text));
        let res = try _.generate(allocator, AgentCallParameters{
            messages: _.memory.items(),
        });
        if (res.err_info == null && res.response_messages.len > 0) {
            try _.memory.appendSlice(allocator, res.response_messages);
        }
        return res;
    }

    pub fn clearMemory(*_) {
        _.memory.clear();
    }

    pub fn historyCount(): usize {
        return _.memory.len();
    }
}
