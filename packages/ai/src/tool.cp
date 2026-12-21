// Tool Definitions, Execution, Dynamic Tools, Tool Choice, Approval Flow, Repair & Tool Search
// (1:1 port of ai@7.1.1 @ai-sdk/provider-utils tool + src/generate-text/execute-tool-call.ts + src/tool-search/*).

import { strEq } from "cap:ascii";
import { AIError, noSuchToolError, invalidToolInputError, toolCallRepairError } from "./errors.cp";
import { JSONValue, ModelToolSpec, ModelToolChoice, ModelToolChoiceKind, parseJson, stringifyJson } from "./types.cp";
import { Schema, JsonSchema, safeParseJSON } from "./schema.cp";
import { CoreMessage } from "./prompt.cp";
import { AbortSignal } from "./retry.cp";
import { eqlIgnoreCase, toLowerAlloc, containsStr, generatePrefixedId } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Tool Choice
// ============================================================================

pub enum ToolChoiceKind {
    Auto,
    None,
    Required,
    Tool,
}

pub struct ToolChoice {
    kind: ToolChoiceKind = .Auto,
    tool_name: string = "",

    pub static fn auto(): ToolChoice { return ToolChoice{ kind: .Auto }; }
    pub static fn none(): ToolChoice { return ToolChoice{ kind: .None }; }
    pub static fn required(): ToolChoice { return ToolChoice{ kind: .Required }; }
    pub static fn specific(name: string): ToolChoice { return ToolChoice{ kind: .Tool, tool_name: name }; }

    pub fn toModelToolChoice(): ModelToolChoice {
        switch (_.kind) {
            .Auto => return ModelToolChoice{ kind: .Auto },
            .None => return ModelToolChoice{ kind: .None },
            .Required => return ModelToolChoice{ kind: .Required },
            .Tool => return ModelToolChoice{ kind: .Tool, tool_name: _.tool_name },
        }
    }
}

// ============================================================================
// Tool Execution Context, Definition, ToolCall & ToolResult
// ============================================================================

pub struct ToolExecutionOptions {
    tool_call_id: string = "",
    messages: []const CoreMessage = [],
    abort_signal: AbortSignal? = null,
    ctx_id: usize = 0,
}

pub struct ToolExecOutput {
    value: JSONValue = JSONValue.nil(),
    is_error: bool = false,
    error_message: string = "",
}

pub type ToolExecuteFn = fn (std.mem.Allocator, JSONValue, ToolExecutionOptions) ToolExecOutput ! anyerror;
pub type ToolNeedsApprovalFn = fn (JSONValue, ToolExecutionOptions) bool;

pub struct ToolInputExample {
    input_json: string,
    description: string = "",
}

pub struct ToolDefinition {
    name: string,
    description: string = "",
    input_schema: Schema? = null,
    output_schema: Schema? = null,
    execute: ToolExecuteFn? = null,
    needs_approval: bool = false,
    needs_approval_fn: ToolNeedsApprovalFn? = null,
    strict: bool = false,
    is_dynamic: bool = false,
    provider_defined: bool = false,
    input_examples: []const ToolInputExample = [],
    ctx_id: usize = 0,

    pub fn requiresApproval(input: JSONValue, opts: ToolExecutionOptions): bool {
        if (f := _.needs_approval_fn) {
            return f(input, opts);
        }
        return _.needs_approval;
    }

    pub fn toModelToolSpec(allocator: std.mem.Allocator): !ModelToolSpec {
        let schema_str: string = "{}";
        if (s := _.input_schema) {
            schema_str = try s.toJsonString(allocator);
        }
        return ModelToolSpec{
            name: _.name,
            description: _.description,
            input_schema_json: schema_str,
            strict: _.strict,
        };
    }
}

pub fn defineTool(def: ToolDefinition): ToolDefinition {
    return def;
}

pub fn dynamicTool(
    name: string,
    description: string,
    input_schema: Schema?,
    execute_fn: ToolExecuteFn?
): ToolDefinition {
    return ToolDefinition{
        name: name,
        description: description,
        input_schema: input_schema,
        execute: execute_fn,
        is_dynamic: true,
    };
}

pub struct ToolSet {
    tools: std.ArrayListUnmanaged(ToolDefinition) = std.ArrayListUnmanaged(ToolDefinition).empty,

    pub static fn init(): ToolSet {
        return ToolSet{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tools.deinit(allocator);
    }

    pub fn add(*_, allocator: std.mem.Allocator, def: ToolDefinition)! {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (strEq(_.tools.items[i].name, def.name)) {
                _.tools.items[i] = def;
                return;
            }
            i += 1;
        }
        try _.tools.append(allocator, def);
    }

    pub fn remove(*_, name: string): bool {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (strEq(_.tools.items[i].name, name)) {
                * = _.tools.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn get(name: string): ToolDefinition? {
        for (t of _.tools.items) {
            if (strEq(t.name, name)) return t;
        }
        return null;
    }

    pub fn has(name: string): bool {
        return _.get(name) != null;
    }

    pub fn len(): usize {
        return _.tools.items.len;
    }

    pub fn names(allocator: std.mem.Allocator): ![]string {
        let out = try unsafe { allocator.alloc(string, _.tools.items.len) };
        let i: usize = 0;
        while (i < _.tools.items.len) {
            out[i] = _.tools.items[i].name;
            i += 1;
        }
        return out;
    }

    pub fn toModelToolSpecs(allocator: std.mem.Allocator, active_tools: ([]const string)?): ![]ModelToolSpec {
        let out = std.ArrayListUnmanaged(ModelToolSpec).empty;
        errdefer out.deinit(allocator);
        for (t of _.tools.items) {
            if (act := active_tools) {
                let allowed: bool = false;
                for (an of act) {
                    if (strEq(an, t.name)) {
                        allowed = true;
                        break;
                    }
                }
                if (!allowed) continue;
            }
            try out.append(allocator, try t.toModelToolSpec(allocator));
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct ToolCall {
    tool_call_id: string = "",
    tool_name: string = "",
    input: JSONValue = JSONValue.nil(),
    raw_input: string = "",
    provider_executed: bool = false,
    dynamic: bool = false,
    invalid: bool = false,
    error_message: string = "",
}

pub struct ToolResult {
    tool_call_id: string = "",
    tool_name: string = "",
    input: JSONValue = JSONValue.nil(),
    output: JSONValue = JSONValue.nil(),
    output_json: string = "",
    is_error: bool = false,
    error_message: string = "",
    provider_executed: bool = false,
    dynamic: bool = false,
    preliminary: bool = false,
}

pub enum ToolApprovalStatus {
    Pending,
    Approved,
    Denied,
}

pub struct ToolApprovalRequest {
    approval_id: string = "",
    tool_call: ToolCall = ToolCall{},
}

pub struct ToolApprovalResponse {
    approval_id: string = "",
    approved: bool = false,
    reason: string = "",
}

// ============================================================================
// Tool Call Parsing, Validation, Repair & Execution
// ============================================================================

pub struct RepairToolCallContext {
    tool_call_id: string,
    tool_name: string,
    raw_input: string,
    err_info: AIError,
}

pub struct RepairedToolCall {
    repaired: bool = false,
    tool_name: string = "",
    raw_input: string = "",
}

pub type RepairToolCallFn = fn (std.mem.Allocator, RepairToolCallContext) RepairedToolCall ! anyerror;

pub fn parseToolCall(
    allocator: std.mem.Allocator,
    tool_call_id: string,
    tool_name: string,
    raw_input: string,
    tools: *const ToolSet,
    repair_fn: RepairToolCallFn?
): !ToolCall {
    let maybe_tool = tools.get(tool_name);
    if (maybe_tool == null) {
        let avail = try tools.names(allocator);
        defer { unsafe { allocator.free(avail); } }
        let nst = try noSuchToolError(allocator, tool_name, avail);
        if (rf := repair_fn) {
            let rep = try rf(allocator, RepairToolCallContext{
                tool_call_id: tool_call_id,
                tool_name: tool_name,
                raw_input: raw_input,
                err_info: nst,
            });
            if (rep.repaired) {
                return try parseToolCall(allocator, tool_call_id, rep.tool_name, rep.raw_input, tools, null);
            }
        }
        return ToolCall{
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            raw_input: raw_input,
            invalid: true,
            error_message: nst.message,
        };
    }

    let t = maybe_tool.?;
    let input_str = if (raw_input.len == 0) "{}" else raw_input;
    let parsed = try safeParseJSON(allocator, input_str, t.input_schema);
    if (!parsed.success) {
        let err_msg = if (ei := parsed.err_info) ei.message else "Invalid tool input";
        let iti = try invalidToolInputError(allocator, tool_name, input_str, err_msg);
        if (rf := repair_fn) {
            let rep = try rf(allocator, RepairToolCallContext{
                tool_call_id: tool_call_id,
                tool_name: tool_name,
                raw_input: input_str,
                err_info: iti,
            });
            if (rep.repaired) {
                return try parseToolCall(allocator, tool_call_id, rep.tool_name, rep.raw_input, tools, null);
            }
        }
        return ToolCall{
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            raw_input: input_str,
            dynamic: t.is_dynamic,
            invalid: true,
            error_message: iti.message,
        };
    }

    return ToolCall{
        tool_call_id: tool_call_id,
        tool_name: tool_name,
        input: parsed.value,
        raw_input: input_str,
        dynamic: t.is_dynamic,
        invalid: false,
    };
}

pub struct ExecuteToolCallResult {
    tool_result: ToolResult? = null,
    approval_request: ToolApprovalRequest? = null,
}

pub fn executeToolCall(
    allocator: std.mem.Allocator,
    call: ToolCall,
    tools: *const ToolSet,
    messages: []const CoreMessage,
    abort_signal: AbortSignal?,
    approvals: []const ToolApprovalResponse
): !ExecuteToolCallResult {
    if (call.invalid) {
        let err_val = JSONValue.fromString(call.error_message);
        let err_json = try stringifyJson(allocator, err_val);
        return ExecuteToolCallResult{
            tool_result: ToolResult{
                tool_call_id: call.tool_call_id,
                tool_name: call.tool_name,
                input: call.input,
                output: err_val,
                output_json: err_json,
                is_error: true,
                error_message: call.error_message,
                dynamic: call.dynamic,
            },
        };
    }

    let maybe_tool = tools.get(call.tool_name);
    if (maybe_tool == null) {
        let msg = try std.fmt.allocPrint(allocator, "Tool '{s}' not found", .{call.tool_name});
        let err_val = JSONValue.fromString(msg);
        let err_json = try stringifyJson(allocator, err_val);
        return ExecuteToolCallResult{
            tool_result: ToolResult{
                tool_call_id: call.tool_call_id,
                tool_name: call.tool_name,
                input: call.input,
                output: err_val,
                output_json: err_json,
                is_error: true,
                error_message: msg,
            },
        };
    }

    let t = maybe_tool.?;
    let exec_opts = ToolExecutionOptions{
        tool_call_id: call.tool_call_id,
        messages: messages,
        abort_signal: abort_signal,
        ctx_id: t.ctx_id,
    };

    // Check approval flow
    if (t.requiresApproval(call.input, exec_opts)) {
        let found_approval: ToolApprovalResponse? = null;
        for (ap of approvals) {
            if (strEq(ap.approval_id, call.tool_call_id)) {
                found_approval = ap;
                break;
            }
        }
        if (found_approval == null) {
            let aid = if (call.tool_call_id.len > 0) call.tool_call_id else try generatePrefixedId(allocator, "appr", 12);
            return ExecuteToolCallResult{
                approval_request: ToolApprovalRequest{
                    approval_id: aid,
                    tool_call: call,
                },
            };
        }
        let ap = found_approval.?;
        if (!ap.approved) {
            let deny_msg = if (ap.reason.len > 0) ap.reason else "Tool execution denied by user";
            let err_val = JSONValue.fromString(deny_msg);
            let err_json = try stringifyJson(allocator, err_val);
            return ExecuteToolCallResult{
                tool_result: ToolResult{
                    tool_call_id: call.tool_call_id,
                    tool_name: call.tool_name,
                    input: call.input,
                    output: err_val,
                    output_json: err_json,
                    is_error: true,
                    error_message: deny_msg,
                    dynamic: t.is_dynamic,
                },
            };
        }
    }

    if (exec_fn := t.execute) {
        let exec_out = try exec_fn(allocator, call.input, exec_opts);
        let out_json = try stringifyJson(allocator, exec_out.value);
        return ExecuteToolCallResult{
            tool_result: ToolResult{
                tool_call_id: call.tool_call_id,
                tool_name: call.tool_name,
                input: call.input,
                output: exec_out.value,
                output_json: out_json,
                is_error: exec_out.is_error,
                error_message: exec_out.error_message,
                dynamic: t.is_dynamic,
            },
        };
    }

    return ExecuteToolCallResult{};
}

// ============================================================================
// Tool Search (1:1 port of ai@7.1.1 src/tool-search/tool-search.ts)
// ============================================================================

pub struct ToolSearchResult {
    tool_name: string,
    description: string,
    score: f64,
}

pub fn toolSearch(
    allocator: std.mem.Allocator,
    tools: *const ToolSet,
    query: string,
    max_results: usize
): ![]ToolSearchResult {
    let q_lower = try toLowerAlloc(allocator, query);
    defer { unsafe { allocator.free(q_lower); } }

    let results = ManagedVec<ToolSearchResult>.init(allocator);

    for (t of tools.tools.items) {
        let score = try scoreToolMatch(allocator, t.name, t.description, q_lower);
        if (score > 0.0) {
            try results.push(ToolSearchResult{
                tool_name: t.name,
                description: t.description,
                score: score,
            });
        }
    }

    // Insertion sort descending by score
    let i: usize = 1;
    while (i < results.items.len) {
        let key = results.items[i];
        let j: usize = i;
        while (j > 0 && results.items[j - 1].score < key.score) {
            results.items[j] = results.items[j - 1];
            j -= 1;
        }
        results.items[j] = key;
        i += 1;
    }

    let limit = if (max_results > 0 && max_results < results.items.len) max_results else results.items.len;
    let out = try unsafe { allocator.alloc(ToolSearchResult, limit) };
    let k: usize = 0;
    while (k < limit) {
        out[k] = results.items[k];
        k += 1;
    }
    return out;
}

fn scoreToolMatch(
    allocator: std.mem.Allocator,
    name: string,
    description: string,
    query_lower: string
): !f64 {
    if (query_lower.len == 0) return 1.0;
    let name_l = try toLowerAlloc(allocator, name);
    defer { unsafe { allocator.free(name_l); } }
    let desc_l = try toLowerAlloc(allocator, description);
    defer { unsafe { allocator.free(desc_l); } }

    let score: f64 = 0.0;
    if (strEq(name_l, query_lower)) score += 10.0;
    if (containsStr(name_l, query_lower)) score += 5.0;
    if (containsStr(desc_l, query_lower)) score += 2.0;

    // Token-level overlap
    let start: usize = 0;
    let i: usize = 0;
    while (i <= query_lower.len) {
        if (i == query_lower.len || query_lower[i] == ' ' || query_lower[i] == '_' || query_lower[i] == '-') {
            if (i > start) {
                let tok = query_lower[start..i];
                if (containsStr(name_l, tok)) score += 2.5;
                if (containsStr(desc_l, tok)) score += 1.0;
            }
            start = i + 1;
        }
        i += 1;
    }
    return score;
}
