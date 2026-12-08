// Stop Conditions & Step Preparation for multi-step AI generation loops
// (1:1 port of ai@7.1.1 src/generate-text/stop-condition.ts & prepare-step.ts).

import { strEq } from "cap:ascii";
import { FinishReason, LanguageModelUsage, CallWarning, LanguageModelV2 } from "./types.cp";
import { CoreMessage } from "./prompt.cp";
import { ToolCall, ToolResult, ToolChoice } from "./tool.cp";
const std = @import("std");

pub struct StepSummary {
    step_number: usize = 0,
    text: string = "",
    reasoning_text: string = "",
    finish_reason: FinishReason = .Stop,
    tool_calls: []const ToolCall = [],
    tool_results: []const ToolResult = [],
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
}

pub enum StopConditionKind {
    StepCountIs,
    HasToolCall,
    MaxTotalTokens,
    FinishReasonIs,
    Custom,
}

pub type CustomStopFn = fn ([]const StepSummary) bool;

pub struct StopCondition {
    kind: StopConditionKind = .StepCountIs,
    step_count: usize = 1,
    tool_name: string = "",
    max_tokens: u64 = 0,
    finish_reason: FinishReason = .Stop,
    custom_fn: CustomStopFn? = null,

    pub fn evaluate(steps: []const StepSummary): bool {
        switch (_.kind) {
            .StepCountIs => return steps.len >= _.step_count,
            .HasToolCall => {
                if (steps.len == 0) return false;
                let last = steps[steps.len - 1];
                for (tc of last.tool_calls) {
                    if (strEq(tc.tool_name, _.tool_name)) return true;
                }
                return false;
            },
            .MaxTotalTokens => {
                let total: u64 = 0;
                for (s of steps) {
                    total += s.usage.total_tokens;
                }
                return total >= _.max_tokens;
            },
            .FinishReasonIs => {
                if (steps.len == 0) return false;
                return steps[steps.len - 1].finish_reason == _.finish_reason;
            },
            .Custom => {
                if (f := _.custom_fn) {
                    return f(steps);
                }
                return false;
            },
        }
    }
}

pub fn stepCountIs(count: usize): StopCondition {
    return StopCondition{ kind: .StepCountIs, step_count: count };
}

pub fn hasToolCall(tool_name: string): StopCondition {
    return StopCondition{ kind: .HasToolCall, tool_name: tool_name };
}

pub fn maxTotalTokens(max_tokens: u64): StopCondition {
    return StopCondition{ kind: .MaxTotalTokens, max_tokens: max_tokens };
}

pub fn finishReasonIs(reason: FinishReason): StopCondition {
    return StopCondition{ kind: .FinishReasonIs, finish_reason: reason };
}

pub fn customStopCondition(func: CustomStopFn): StopCondition {
    return StopCondition{ kind: .Custom, custom_fn: func };
}

pub fn isStopConditionMet(conditions: []const StopCondition, steps: []const StepSummary): bool {
    if (conditions.len == 0) {
        return steps.len >= 1;
    }
    for (cond of conditions) {
        if (cond.evaluate(steps)) return true;
    }
    return false;
}

pub fn defaultStopConditions(): [1]StopCondition {
    return [stepCountIs(1)];
}

pub fn defaultAgentStopConditions(): [1]StopCondition {
    return [stepCountIs(20)];
}

// ============================================================================
// PrepareStep (Dynamic per-step model, system, messages, tools, temperature)
// ============================================================================

pub struct PrepareStepContext {
    step_number: usize = 0,
    steps: []const StepSummary = [],
    messages: []const CoreMessage = [],
    model: LanguageModelV2 = LanguageModelV2{},
}

pub struct PrepareStepResult {
    model: LanguageModelV2? = null,
    tool_choice: ToolChoice? = null,
    active_tools: ([]const string)? = null,
    system: string? = null,
    messages: ([]const CoreMessage)? = null,
    temperature: f64? = null,
    max_output_tokens: u64? = null,
}

pub type PrepareStepFn = fn (std.mem.Allocator, PrepareStepContext) PrepareStepResult ! anyerror;
