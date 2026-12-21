// LLM Evaluation & Benchmark Harness
// Includes Exact/Normalized Match, Levenshtein Edit Distance, Token Precision/Recall/F1,
// ROUGE-L (LCS), BLEU-1/2 with Brevity Penalty, and EvalDataset/EvalSummary Runner.

import { strEq } from "cap:ascii";
import { toLowerAlloc, trimWhitespace, containsStr } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// String & Edit Distance Metrics
// ============================================================================

pub fn exactMatchScore(prediction: string, reference: string): f64 {
    return if (strEq(prediction, reference)) 1.0 else 0.0;
}

pub fn normalizedMatchScore(allocator: std.mem.Allocator, prediction: string, reference: string): !f64 {
    let p = try normalizeEvalText(allocator, prediction);
    defer { unsafe { allocator.free(p); } }
    let r = try normalizeEvalText(allocator, reference);
    defer { unsafe { allocator.free(r); } }
    return if (strEq(p, r)) 1.0 else 0.0;
}

pub fn normalizeEvalText(allocator: std.mem.Allocator, text: string): !string {
    let lower = try toLowerAlloc(allocator, trimWhitespace(text));
    defer { unsafe { allocator.free(lower); } }
    let buf = OwnedBytes.init(allocator);
    let prev_ws: bool = false;
    for (c of lower) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!prev_ws && buf.items.len > 0) {
                try buf.appendByte(' ');
                prev_ws = true;
            }
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            try buf.appendByte(c);
            prev_ws = false;
        }
    }
    if (buf.items.len > 0 && buf.items[buf.items.len - 1] == ' ') {
        * = buf.pop();
    }
    return try buf.toOwnedSlice();
}

pub fn levenshteinDistance(allocator: std.mem.Allocator, a: string, b: string): !usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    let prev = try unsafe { allocator.alloc(usize, b.len + 1) };
    defer { unsafe { allocator.free(prev); } }
    let curr = try unsafe { allocator.alloc(usize, b.len + 1) };
    defer { unsafe { allocator.free(curr); } }

    let j: usize = 0;
    while (j <= b.len) {
        prev[j] = j;
        j += 1;
    }

    let i: usize = 1;
    while (i <= a.len) {
        curr[0] = i;
        let k: usize = 1;
        while (k <= b.len) {
            let cost: usize = if (a[i - 1] == b[k - 1]) 0 else 1;
            let del = prev[k] + 1;
            let ins = curr[k - 1] + 1;
            let sub = prev[k - 1] + cost;
            let best = if (del < ins) del else ins;
            curr[k] = if (sub < best) sub else best;
            k += 1;
        }
        @memcpy(prev, curr);
        i += 1;
    }
    return prev[b.len];
}

pub fn levenshteinSimilarity(allocator: std.mem.Allocator, a: string, b: string): !f64 {
    let max_len = if (a.len > b.len) a.len else b.len;
    if (max_len == 0) return 1.0;
    let dist = try levenshteinDistance(allocator, a, b);
    return 1.0 - (@as(f64, @floatFromInt(dist)) / @as(f64, @floatFromInt(max_len)));
}

// ============================================================================
// Token Precision / Recall / F1 & ROUGE-L (Longest Common Subsequence)
// ============================================================================

pub struct TokenF1Score {
    precision: f64 = 0.0,
    recall: f64 = 0.0,
    f1: f64 = 0.0,
}

fn splitEvalTokens(allocator: std.mem.Allocator, text: string): ![]string {
    let norm = try normalizeEvalText(allocator, text);
    defer { unsafe { allocator.free(norm); } }
    let out = std.ArrayListUnmanaged(string).empty;
    errdefer out.deinit(allocator);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= norm.len) {
        if (i == norm.len || norm[i] == ' ') {
            if (i > start) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, norm[start..i]) });
            }
            start = i + 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn tokenF1Score(allocator: std.mem.Allocator, prediction: string, reference: string): !TokenF1Score {
    let p_toks = try splitEvalTokens(allocator, prediction);
    defer {
        for (t of p_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(p_toks); }
    }
    let r_toks = try splitEvalTokens(allocator, reference);
    defer {
        for (t of r_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(r_toks); }
    }
    if (p_toks.len == 0 && r_toks.len == 0) return TokenF1Score{ precision: 1.0, recall: 1.0, f1: 1.0 };
    if (p_toks.len == 0 || r_toks.len == 0) return TokenF1Score{};

    let used = try unsafe { allocator.alloc(bool, r_toks.len) };
    defer { unsafe { allocator.free(used); } }
    @memset(used, false);

    let overlap: usize = 0;
    for (pt of p_toks) {
        let j: usize = 0;
        while (j < r_toks.len) {
            if (!used[j] && strEq(pt, r_toks[j])) {
                used[j] = true;
                overlap += 1;
                break;
            }
            j += 1;
        }
    }
    if (overlap == 0) return TokenF1Score{};
    let prec = @as(f64, @floatFromInt(overlap)) / @as(f64, @floatFromInt(p_toks.len));
    let rec = @as(f64, @floatFromInt(overlap)) / @as(f64, @floatFromInt(r_toks.len));
    return TokenF1Score{
        precision: prec,
        recall: rec,
        f1: (2.0 * prec * rec) / (prec + rec),
    };
}

pub fn rougeLScore(allocator: std.mem.Allocator, prediction: string, reference: string): !TokenF1Score {
    let p_toks = try splitEvalTokens(allocator, prediction);
    defer {
        for (t of p_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(p_toks); }
    }
    let r_toks = try splitEvalTokens(allocator, reference);
    defer {
        for (t of r_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(r_toks); }
    }
    if (p_toks.len == 0 && r_toks.len == 0) return TokenF1Score{ precision: 1.0, recall: 1.0, f1: 1.0 };
    if (p_toks.len == 0 || r_toks.len == 0) return TokenF1Score{};

    let prev = try unsafe { allocator.alloc(usize, r_toks.len + 1) };
    defer { unsafe { allocator.free(prev); } }
    let curr = try unsafe { allocator.alloc(usize, r_toks.len + 1) };
    defer { unsafe { allocator.free(curr); } }
    @memset(prev, 0);

    let i: usize = 1;
    while (i <= p_toks.len) {
        curr[0] = 0;
        let j: usize = 1;
        while (j <= r_toks.len) {
            if (strEq(p_toks[i - 1], r_toks[j - 1])) {
                curr[j] = prev[j - 1] + 1;
            } else {
                curr[j] = if (prev[j] > curr[j - 1]) prev[j] else curr[j - 1];
            }
            j += 1;
        }
        @memcpy(prev, curr);
        i += 1;
    }

    let lcs = prev[r_toks.len];
    if (lcs == 0) return TokenF1Score{};
    let prec = @as(f64, @floatFromInt(lcs)) / @as(f64, @floatFromInt(p_toks.len));
    let rec = @as(f64, @floatFromInt(lcs)) / @as(f64, @floatFromInt(r_toks.len));
    return TokenF1Score{
        precision: prec,
        recall: rec,
        f1: (2.0 * prec * rec) / (prec + rec),
    };
}

// ============================================================================
// Eval Case & Summary Aggregator
// ============================================================================

pub struct EvalCaseResult {
    name: string,
    passed: bool = false,
    score: f64 = 0.0,
    prediction: string = "",
    expected: string = "",
}

pub struct EvalSummary {
    total: usize = 0,
    passed: usize = 0,
    failed: usize = 0,
    pass_rate: f64 = 0.0,
    mean_score: f64 = 0.0,
}

pub fn summarizeEvalResults(results: []const EvalCaseResult): EvalSummary {
    if (results.len == 0) return EvalSummary{};
    let passed: usize = 0;
    let sum: f64 = 0.0;
    for (r of results) {
        if (r.passed) passed += 1;
        sum += r.score;
    }
    let total = results.len;
    return EvalSummary{
        total: total,
        passed: passed,
        failed: total - passed,
        pass_rate: @as(f64, @floatFromInt(passed)) / @as(f64, @floatFromInt(total)),
        mean_score: sum / @as(f64, @floatFromInt(total)),
    };
}
