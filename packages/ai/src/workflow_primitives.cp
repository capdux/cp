// AI SDK Workflow Patterns: Prompt Chaining, Map-Reduce, Evaluator-Optimizer Loop,
// and Multi-Model Consensus Voting.

import { strEq } from "cap:ascii";
import { LanguageModelV2, LanguageModelUsage, CallSettings, addLanguageModelUsage } from "./types.cp";
import { generateText, GenerateTextOptions } from "./generate_text.cp";
import { trimWhitespace } from "./util.cp";
const std = @import("std");

// ============================================================================
// Prompt Chain (Staged Sequential LLM Pipeline)
// ============================================================================

pub struct ChainStage {
    name: string,
    system_prompt: string = "",
    prompt_template: string = "{{input}}",
    model: LanguageModelV2,
    settings: CallSettings = CallSettings{},
}

pub struct ChainStageOutput {
    stage_name: string = "",
    output_text: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
}

pub struct PromptChainResult {
    final_output: string = "",
    stages: []const ChainStageOutput = [],
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
}

pub fn runPromptChain(
    allocator: std.mem.Allocator,
    stages: []const ChainStage,
    initial_input: string
): !PromptChainResult {
    let outs = try allocator.alloc(ChainStageOutput, stages.len);
    let current = initial_input;
    let total_usage = LanguageModelUsage.zero();

    let i: usize = 0;
    while (i < stages.len) {
        let st = stages[i];
        let prompt = try substituteInputPlaceholder(allocator, st.prompt_template, current);
        let gen = try generateText(allocator, GenerateTextOptions{
            model: st.model,
            system: if (st.system_prompt.len > 0) st.system_prompt else null,
            prompt: prompt,
            settings: st.settings,
        });
        total_usage = addLanguageModelUsage(total_usage, gen.total_usage);
        outs[i] = ChainStageOutput{
            stage_name: st.name,
            output_text: gen.text,
            usage: gen.total_usage,
        };
        current = gen.text;
        i += 1;
    }

    return PromptChainResult{
        final_output: current,
        stages: outs,
        total_usage: total_usage,
    };
}

fn substituteInputPlaceholder(allocator: std.mem.Allocator, tmpl: string, input: string): !string {
    let needle = "{{input}}";
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let pos: usize = 0;
    while (pos < tmpl.len) {
        if (found := std.mem.indexOfPos(u8, tmpl, pos, needle)) {
            try buf.appendSlice(allocator, tmpl[pos..found]);
            try buf.appendSlice(allocator, input);
            pos = found + needle.len;
        } else {
            try buf.appendSlice(allocator, tmpl[pos..]);
            break;
        }
    }
    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// Evaluator-Optimizer Reflection Loop
// ============================================================================

pub struct EvaluatorOptimizerOptions {
    generator_model: LanguageModelV2,
    evaluator_model: LanguageModelV2,
    task_prompt: string,
    generator_system: string = "You are a careful problem solver.",
    evaluator_system: string = "Evaluate the candidate answer. Reply PASS if acceptable, otherwise explain improvements needed.",
    max_iterations: usize = 3,
}

pub struct EvaluatorOptimizerResult {
    final_answer: string = "",
    iterations: usize = 0,
    accepted: bool = false,
    last_feedback: string = "",
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
}

pub fn runEvaluatorOptimizer(
    allocator: std.mem.Allocator,
    opts: EvaluatorOptimizerOptions
): !EvaluatorOptimizerResult {
    let max_iter = if (opts.max_iterations == 0) 1 else opts.max_iterations;
    let total_usage = LanguageModelUsage.zero();
    let candidate: string = "";
    let feedback: string = "";
    let accepted: bool = false;

    let iter: usize = 0;
    while (iter < max_iter) {
        let gen_prompt = if (iter == 0)
            opts.task_prompt
        else
            try std.fmt.allocPrint(
                allocator,
                "Original task: {s}\n\nPrevious draft:\n{s}\n\nFeedback to address:\n{s}\n\nProvide an improved response.",
                .{ opts.task_prompt, candidate, feedback }
            );
        let gen = try generateText(allocator, GenerateTextOptions{
            model: opts.generator_model,
            system: opts.generator_system,
            prompt: gen_prompt,
        });
        total_usage = addLanguageModelUsage(total_usage, gen.total_usage);
        candidate = gen.text;

        let eval_prompt = try std.fmt.allocPrint(
            allocator,
            "Task: {s}\n\nCandidate answer:\n{s}",
            .{ opts.task_prompt, candidate }
        );
        let eval = try generateText(allocator, GenerateTextOptions{
            model: opts.evaluator_model,
            system: opts.evaluator_system,
            prompt: eval_prompt,
        });
        total_usage = addLanguageModelUsage(total_usage, eval.total_usage);
        feedback = trimWhitespace(eval.text);
        iter += 1;

        if (feedback.len >= 4 && strEq(feedback[0..4], "PASS")) {
            accepted = true;
            break;
        }
    }

    return EvaluatorOptimizerResult{
        final_answer: candidate,
        iterations: iter,
        accepted: accepted,
        last_feedback: feedback,
        total_usage: total_usage,
    };
}

// ============================================================================
// Multi-Model Majority Consensus Voter
// ============================================================================

pub struct ConsensusResult {
    winner: string = "",
    winner_votes: usize = 0,
    total_votes: usize = 0,
    all_answers: []const string = [],
    total_usage: LanguageModelUsage = LanguageModelUsage.zero(),
}

pub fn runConsensusVote(
    allocator: std.mem.Allocator,
    models: []const LanguageModelV2,
    system: string?,
    prompt: string
): !ConsensusResult {
    let answers = try allocator.alloc(string, models.len);
    let total_usage = LanguageModelUsage.zero();

    let i: usize = 0;
    while (i < models.len) {
        let g = try generateText(allocator, GenerateTextOptions{
            model: models[i],
            system: system,
            prompt: prompt,
        });
        answers[i] = trimWhitespace(g.text);
        total_usage = addLanguageModelUsage(total_usage, g.total_usage);
        i += 1;
    }

    let best_answer: string = "";
    let best_count: usize = 0;
    let a: usize = 0;
    while (a < answers.len) {
        let count: usize = 0;
        let b: usize = 0;
        while (b < answers.len) {
            if (strEq(answers[a], answers[b])) count += 1;
            b += 1;
        }
        if (count > best_count) {
            best_count = count;
            best_answer = answers[a];
        }
        a += 1;
    }

    return ConsensusResult{
        winner: best_answer,
        winner_votes: best_count,
        total_votes: answers.len,
        all_answers: answers,
        total_usage: total_usage,
    };
}
