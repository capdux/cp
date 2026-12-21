// BPE-Inspired Tokenizer, Special Token Handler, Context Window Registry & Message Trimmer
// Provides accurate token counting, context window budgeting, and sliding-window truncation
// for all AI SDK models (OpenAI cl100k/o200k, Anthropic Claude, Google Gemini, Llama, DeepSeek).

import { strEq } from "cap:ascii";
import { CoreMessage, MessageRole } from "./prompt.cp";
import { eqlIgnoreCase, startsWith } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub enum TokenizerEncoding {
    Cl100kBase,
    O200kBase,
    Claude,
    Gemini,
    Llama3,
}

pub struct ModelContextSpec {
    model_prefix: string,
    context_window: u64,
    max_output_tokens: u64,
    encoding: TokenizerEncoding,
    tokens_per_message: u64 = 3,
}

pub const MODEL_CONTEXT_SPECS: []const ModelContextSpec = &.{
    ModelContextSpec{ model_prefix: "gpt-4o", context_window: 128000, max_output_tokens: 16384, encoding: .O200kBase, tokens_per_message: 3 },
    ModelContextSpec{ model_prefix: "o3", context_window: 200000, max_output_tokens: 100000, encoding: .O200kBase, tokens_per_message: 3 },
    ModelContextSpec{ model_prefix: "o1", context_window: 200000, max_output_tokens: 100000, encoding: .O200kBase, tokens_per_message: 3 },
    ModelContextSpec{ model_prefix: "gpt-4-turbo", context_window: 128000, max_output_tokens: 4096, encoding: .Cl100kBase, tokens_per_message: 3 },
    ModelContextSpec{ model_prefix: "gpt-3.5", context_window: 16385, max_output_tokens: 4096, encoding: .Cl100kBase, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "claude-3", context_window: 200000, max_output_tokens: 8192, encoding: .Claude, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "claude-4", context_window: 200000, max_output_tokens: 16384, encoding: .Claude, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "gemini-2.5", context_window: 1048576, max_output_tokens: 65536, encoding: .Gemini, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "gemini-2.0", context_window: 1048576, max_output_tokens: 8192, encoding: .Gemini, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "deepseek", context_window: 65536, max_output_tokens: 8192, encoding: .Cl100kBase, tokens_per_message: 3 },
    ModelContextSpec{ model_prefix: "llama-3", context_window: 131072, max_output_tokens: 8192, encoding: .Llama3, tokens_per_message: 4 },
    ModelContextSpec{ model_prefix: "mistral", context_window: 128000, max_output_tokens: 8192, encoding: .Cl100kBase, tokens_per_message: 3 },
};

pub fn lookupModelContextSpec(model_id: string): ModelContextSpec {
    for (spec of MODEL_CONTEXT_SPECS) {
        if (model_id.len >= spec.model_prefix.len && eqlIgnoreCase(model_id[0..spec.model_prefix.len], spec.model_prefix)) {
            return spec;
        }
    }
    return ModelContextSpec{
        model_prefix: "default",
        context_window: 128000,
        max_output_tokens: 4096,
        encoding: .O200kBase,
        tokens_per_message: 4,
    };
}

pub const SPECIAL_TOKENS: []const string = &.{
    "<|endoftext|>",
    "<|fim_prefix|>",
    "<|fim_middle|>",
    "<|fim_suffix|>",
    "<|im_start|>",
    "<|im_end|>",
    "<|endofprompt|>",
};

pub struct TokenSegment {
    text: string,
    is_special: bool = false,
    estimated_tokens: u64 = 1,
}

pub fn countTokens(text: string, encoding: TokenizerEncoding): u64 {
    if (text.len == 0) return 0;
    let total: u64 = 0;
    let i: usize = 0;
    let chars_per_tok: u64 = switch (encoding) {
        .O200kBase => 4,
        .Cl100kBase => 4,
        .Claude => 4,
        .Gemini => 4,
        .Llama3 => 4,
    };

    while (i < text.len) {
        // Check special tokens first
        if (text[i] == '<' && i + 2 < text.len && text[i + 1] == '|') {
            let matched_special: bool = false;
            for (st of SPECIAL_TOKENS) {
                if (i + st.len <= text.len && strEq(text[i .. i + st.len], st)) {
                    total += 1;
                    i += st.len;
                    matched_special = true;
                    break;
                }
            }
            if (matched_special) continue;
        }

        let b = text[i];
        // Non-ASCII UTF-8 (CJK, emoji, etc.)
        if (b >= 0x80) {
            let seq = std.unicode.utf8ByteSequenceLength(b) catch 1;
            let step = if (i + seq <= text.len) seq else 1;
            // CJK characters are typically ~1-2 tokens each
            total += if (step >= 3) 2 else 1;
            i += step;
            continue;
        }

        // ASCII word run
        if (tokIsAlpha(b)) {
            let start = i;
            while (i < text.len && tokIsAlpha(text[i])) i += 1;
            let word_len: u64 = @intCast(i - start);
            total += (word_len + chars_per_tok - 1) / chars_per_tok;
            continue;
        }

        // Digit run (cl100k/o200k chunks numbers in groups of 1-3 digits)
        if (b >= '0' && b <= '9') {
            let start = i;
            while (i < text.len && text[i] >= '0' && text[i] <= '9') i += 1;
            let num_len: u64 = @intCast(i - start);
            total += (num_len + 2) / 3;
            continue;
        }

        // Whitespace run
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r') {
            let start = i;
            while (i < text.len && (text[i] == ' ' || text[i] == '\t')) i += 1;
            if (i == start) {
                // Newline
                total += 1;
                i += 1;
            } else {
                let ws_len: u64 = @intCast(i - start);
                if (ws_len > 1) total += (ws_len + 3) / 4;
            }
            continue;
        }

        // Punctuation / operator
        total += 1;
        i += 1;
    }

    return if (total == 0) 1 else total;
}

fn tokIsAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\'';
}

pub fn countMessagesTokens(
    messages: []const CoreMessage,
    system: string,
    model_id: string
): u64 {
    let spec = lookupModelContextSpec(model_id);
    let total: u64 = 3; // reply priming
    if (system.len > 0) {
        total += spec.tokens_per_message + countTokens(system, spec.encoding);
    }
    for (m of messages) {
        total += spec.tokens_per_message;
        if (m.content_text.len > 0) {
            total += countTokens(m.content_text, spec.encoding);
        }
        for (p of m.parts) {
            switch (p.kind) {
                .Text, .Reasoning => total += countTokens(p.text, spec.encoding),
                .ToolCall => total += countTokens(p.tool_name, spec.encoding) + countTokens(p.tool_input_json, spec.encoding) + 6,
                .ToolResult => total += countTokens(p.tool_name, spec.encoding) + countTokens(p.tool_output_json, spec.encoding) + 6,
                .Image => total += 256,
                .File => total += 128,
                else => {},
            }
        }
    }
    return total;
}

// ============================================================================
// Context Window Budget & Message Trimmer
// ============================================================================

pub struct TokenBudgetReport {
    context_window: u64 = 128000,
    reserved_output_tokens: u64 = 4096,
    available_input_tokens: u64 = 123904,
    used_input_tokens: u64 = 0,
    remaining_input_tokens: u64 = 123904,
    fits_in_window: bool = true,
}

pub fn computeTokenBudget(
    model_id: string,
    system: string,
    messages: []const CoreMessage,
    reserved_output: u64?
): TokenBudgetReport {
    let spec = lookupModelContextSpec(model_id);
    let res_out = reserved_output orelse spec.max_output_tokens;
    let avail = if (spec.context_window > res_out) spec.context_window - res_out else 0;
    let used = countMessagesTokens(messages, system, model_id);
    return TokenBudgetReport{
        context_window: spec.context_window,
        reserved_output_tokens: res_out,
        available_input_tokens: avail,
        used_input_tokens: used,
        remaining_input_tokens: if (avail > used) avail - used else 0,
        fits_in_window: used <= avail,
    };
}

pub fn trimMessagesToTokenBudget(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage,
    system: string,
    model_id: string,
    max_input_tokens: u64,
    keep_min_recent: usize
): ![]CoreMessage {
    if (messages.len == 0) return try unsafe { allocator.alloc(CoreMessage, 0) };
    let spec = lookupModelContextSpec(model_id);
    let sys_cost: u64 = if (system.len > 0) spec.tokens_per_message + countTokens(system, spec.encoding) else 0;
    let budget = if (max_input_tokens > sys_cost + 3) max_input_tokens - sys_cost - 3 else 0;

    // Walk backwards from most recent message and keep as many as fit
    let kept_rev = ManagedVec<CoreMessage>.init(allocator);

    let used: u64 = 0;
    let idx = messages.len;
    while (idx > 0) {
        idx -= 1;
        let m = messages[idx];
        let cost = spec.tokens_per_message + countTokens(m.content_text, spec.encoding);
        if (kept_rev.items.len >= keep_min_recent && used + cost > budget) {
            break;
        }
        try kept_rev.push(m);
        used += cost;
    }

    // Reverse into chronological order
    let out = try unsafe { allocator.alloc(CoreMessage, kept_rev.items.len) };
    let i: usize = 0;
    while (i < kept_rev.items.len) {
        out[i] = kept_rev.items[kept_rev.items.len - 1 - i];
        i += 1;
    }
    return out;
}
