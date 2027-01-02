// Multi-Agent Orchestrator: Handoff Router, Sequential Pipeline, Supervisor Coordinator,
// Tool Budget Guard & Agent Checkpoint Serialization
// (Extends ai@7.1.1 src/agent/*).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, LanguageModelUsage, addLanguageModelUsage, stringifyJson, parseJson } from "./types.cp";
import { CoreMessage, MessageRole, messageRoleName, parseMessageRole, userMessage, assistantMessage } from "./prompt.cp";
import { ToolLoopAgent, AgentCallParameters } from "./agent.cp";
import { GenerateTextResult } from "./generate_text.cp";
import { UIMessageStream, UIMessageStreamResponse, createUIMessageStreamResponse, textStreamPartsToUIMessageStream } from "./ui_message_stream.cp";
import { generatePrefixedId, currentTimeMs } from "./util.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// Agent UI Stream Response Bridge (create-agent-ui-stream-response.ts)
// ============================================================================

pub fn createAgentUIStreamResponse(
    allocator: std.mem.Allocator,
    agent: *ToolLoopAgent,
    params: AgentCallParameters
): !UIMessageStreamResponse {
    let stream_res = try agent.stream(allocator, params);
    let mid = try generatePrefixedId(allocator, "msg", 12);
    let ui_stream = try textStreamPartsToUIMessageStream(allocator, stream_res.full_stream, mid);
    defer ui_stream.deinit(allocator);
    return try createUIMessageStreamResponse(allocator, &ui_stream, 200);
}

// ============================================================================
// Sequential Multi-Agent Pipeline (Output of Agent[i] -> Input of Agent[i+1])
// ============================================================================

pub struct PipelineStageTrace {
    agent_name: string = "",
    output_text: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    duration_ms: i64 = 0,
}

pub struct SequentialPipelineResult {
    final_text: string = "",
    stages: []const PipelineStageTrace = [],
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
    total_duration_ms: i64 = 0,
}

pub fn runSequentialAgentPipeline(
    allocator: std.mem.Allocator,
    agents: []*ToolLoopAgent,
    initial_prompt: string
): !SequentialPipelineResult {
    let start_ms = currentTimeMs();
    let traces = ManagedVec<PipelineStageTrace>.init(allocator);

    let current_input = initial_prompt;
    let total_usage = LanguageModelUsage.zero();

    for (ag of agents) {
        let stage_start = currentTimeMs();
        let res = try ag.generate(allocator, AgentCallParameters{
            prompt: current_input,
        });
        total_usage = addLanguageModelUsage(total_usage, res.total_usage);
        try traces.push(PipelineStageTrace{
            agent_name: ag.name,
            output_text: res.text,
            usage: res.total_usage,
            duration_ms: currentTimeMs() - stage_start,
        });
        current_input = res.text;
    }

    return SequentialPipelineResult{
        final_text: current_input,
        stages: try traces.toOwnedSlice(),
        total_usage: total_usage,
        total_duration_ms: currentTimeMs() - start_ms,
    };
}

// ============================================================================
// Tool Call Budget Guard (Prevents Runaway Tool Loops)
// ============================================================================

pub struct ToolBudgetGuard {
    max_total_calls: usize = 25,
    max_calls_per_tool: usize = 10,
    total_calls: usize = 0,
    per_tool_names: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    per_tool_counts: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub static fn init(max_total_calls: usize, max_calls_per_tool: usize): ToolBudgetGuard {
        return ToolBudgetGuard{
            max_total_calls: max_total_calls,
            max_calls_per_tool: max_calls_per_tool,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.per_tool_names.deinit();
        _.per_tool_counts.deinit();
    }

    pub fn canCall(tool_name: string): bool {
        if (_.total_calls >= _.max_total_calls) return false;
        let i: usize = 0;
        while (i < _.per_tool_names.items.len) {
            if (strEq(_.per_tool_names.items[i], tool_name)) {
                return _.per_tool_counts.items[i] < _.max_calls_per_tool;
            }
            i += 1;
        }
        return true;
    }

    pub fn recordCall(*_, allocator: std.mem.Allocator, tool_name: string): !bool {
        if (!_.canCall(tool_name)) return false;
        _.total_calls += 1;
        let i: usize = 0;
        while (i < _.per_tool_names.items.len) {
            if (strEq(_.per_tool_names.items[i], tool_name)) {
                _.per_tool_counts.items[i] += 1;
                return true;
            }
            i += 1;
        }
        if (_.per_tool_names.buf.len == 0) _.per_tool_names.alloc = allocator;
        if (_.per_tool_counts.buf.len == 0) _.per_tool_counts.alloc = allocator;
        try _.per_tool_names.push(tool_name);
        try _.per_tool_counts.push(1);
        return true;
    }

    pub fn remainingTotal(): usize {
        if (_.total_calls >= _.max_total_calls) return 0;
        return _.max_total_calls - _.total_calls;
    }
}

// ============================================================================
// Agent State Checkpoint Serialization & Restoration
// ============================================================================

pub struct AgentCheckpoint {
    agent_id: string = "",
    agent_name: string = "",
    saved_at_ms: i64 = 0,
    messages: []const CoreMessage = [],
}

pub fn serializeAgentCheckpoint(allocator: std.mem.Allocator, agent: *const ToolLoopAgent): !string {
    let msgs = agent.memory.items();
    let msg_vals = try unsafe { allocator.alloc(JSONValue, msgs.len) };
    let i: usize = 0;
    while (i < msgs.len) {
        let txt = try msgs[i].extractText(allocator);
        let me = try unsafe { allocator.alloc(JSONEntry, 2) };
        me[0] = JSONEntry{ key: "role", value: JSONValue.fromString(messageRoleName(msgs[i].role)) };
        me[1] = JSONEntry{ key: "content", value: JSONValue.fromString(txt) };
        msg_vals[i] = JSONValue.fromObject(me);
        i += 1;
    }

    const root: [4]JSONEntry = .{
        JSONEntry{ key: "agentId", value: JSONValue.fromString(agent.id) },
        JSONEntry{ key: "agentName", value: JSONValue.fromString(agent.name) },
        JSONEntry{ key: "savedAtMs", value: JSONValue.fromInt(currentTimeMs()) },
        JSONEntry{ key: "messages", value: JSONValue.fromArray(msg_vals) },
    };
    return try stringifyJson(allocator, JSONValue.fromObject(&root));
}

pub fn restoreAgentCheckpoint(allocator: std.mem.Allocator, raw_json: string): !AgentCheckpoint {
    let root = try parseJson(allocator, raw_json);
    let msgs = ManagedVec<CoreMessage>.init(allocator);

    if (m_jv := root.getField("messages")) {
        if (arr := m_jv.asArray()) {
            for (item of arr) {
                let role_str = item.getStringField("role") orelse "user";
                let content = item.getStringField("content") orelse "";
                let role = parseMessageRole(role_str) orelse .User;
                try msgs.push(CoreMessage{ role: role, content_text: content });
            }
        }
    }

    return AgentCheckpoint{
        agent_id: root.getStringField("agentId") orelse "",
        agent_name: root.getStringField("agentName") orelse "",
        saved_at_ms: root.getIntField("savedAtMs") orelse 0,
        messages: try msgs.toOwnedSlice(),
    };
}
