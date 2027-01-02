// Composite wait strategies (All/Any), wildcard/regex-like log pattern matching, and wait orchestration.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { LogSource, LogStream } from "./logs.cp";
import { HealthStatus } from "./healthcheck.cp";
import { WaitFor, HttpProbeResponse } from "./wait.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Wildcard/glob pattern matcher supporting `*`, `?`, and literal substrings
/// for flexible container log readiness matching.
pub fn wildcardMatch(pattern: []const u8, text: []const u8): bool {
    let p_idx: usize = 0;
    let t_idx: usize = 0;
    let star_idx: usize? = null;
    let match_idx: usize = 0;

    while (t_idx < text.len) {
        if (p_idx < pattern.len && (pattern[p_idx] == '?' || pattern[p_idx] == text[t_idx])) {
            p_idx += 1;
            t_idx += 1;
        } else if (p_idx < pattern.len && pattern[p_idx] == '*') {
            star_idx = p_idx;
            match_idx = t_idx;
            p_idx += 1;
        } else if (si := star_idx) {
            p_idx = si + 1;
            match_idx += 1;
            t_idx = match_idx;
        } else {
            return false;
        }
    }
    while (p_idx < pattern.len && pattern[p_idx] == '*') : (p_idx += 1) {}
    return p_idx == pattern.len;
}

/// Check if any line in `log_bytes` matches `pattern` using wildcard matching.
pub fn matchAnyLogLine(pattern: []const u8, log_bytes: []const u8): bool {
    let pos: usize = 0;
    while (pos < log_bytes.len) {
        let end = pos;
        while (end < log_bytes.len && log_bytes[end] != '\n') : (end += 1) {}
        const line = std.mem.trimEnd(u8, log_bytes[pos..end], "\r");
        if (wildcardMatch(pattern, line)) return true;
        pos = if (end < log_bytes.len) end + 1 else log_bytes.len;
    }
    return false;
}

/// Strategy matching container log lines against a wildcard pattern (`*ready*`, `listening on :????`).
pub struct PatternLogWaitStrategy {
    source: LogSource = .BothStd,
    pattern: []u8 = [],
    min_matches: usize = 1,

    pub static fn init(alloc: std.mem.Allocator, source: LogSource, pattern: []const u8): PatternLogWaitStrategy! {
        return PatternLogWaitStrategy{
            source: source,
            pattern: dupeBytes(alloc, pattern)?,
            min_matches: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pattern.len > 0) { freeBytes(alloc, _.pattern); _.pattern = []; }
    }

    pub fn withMinMatches(*_, n: usize): *PatternLogWaitStrategy {
        _.min_matches = if (n == 0) 1 else n;
        return _;
    }

    pub fn isSatisfied(stream: LogStream): bool {
        let count: usize = 0;
        for (f of stream.frames.items) {
            const ok = switch (_.source) {
                .StdOut => f.source == .StdOut,
                .StdErr => f.source == .StdErr,
                .BothStd => true,
            };
            if (!ok) continue;
            if (matchAnyLogLine(_.pattern, f.payload)) {
                count += 1;
                if (count >= _.min_matches) return true;
            }
        }
        return false;
    }
}

/// Combinator mode for `CompositeWaitStrategy`.
pub enum CompositeWaitMode: u8 {
    All,
    Any,
}

/// Evaluation snapshot provided to `CompositeWaitStrategy.evaluate`.
pub struct WaitEvaluationContext {
    logs: *const LogStream,
    health: HealthStatus = .None,
    exit_code: i64? = null,
    http_probe: HttpProbeResponse? = null,
}

/// Result of evaluating a `CompositeWaitStrategy`.
pub struct WaitEvaluationReport {
    satisfied: bool = false,
    passed_count: usize = 0,
    total_count: usize = 0,
    first_failed_index: usize? = null,
}

/// Combines multiple `WaitFor` conditions using `All` (AND) or `Any` (OR) semantics.
pub struct CompositeWaitStrategy {
    mode: CompositeWaitMode = .All,
    conditions: ManagedVec<WaitFor> = ManagedVec<WaitFor>.init(std.heap.page_allocator),

    pub static fn all(): CompositeWaitStrategy {
        return CompositeWaitStrategy{ mode: .All };
    }

    pub static fn any(): CompositeWaitStrategy {
        return CompositeWaitStrategy{ mode: .Any };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.conditions.items) c.deinit(alloc);
        _.conditions.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, cond: WaitFor): !void {
        if (_.conditions.buf.len == 0) _.conditions.alloc = alloc;
        _.conditions.push(cond)?;
    }

    pub fn len(): usize {
        return _.conditions.items.len;
    }

    pub fn evaluate(ctx: WaitEvaluationContext): WaitEvaluationReport {
        let report = WaitEvaluationReport{ total_count: _.conditions.items.len };
        if (_.conditions.items.len == 0) {
            report.satisfied = true;
            return report;
        }
        for (i of 0.._.conditions.items.len) {
            const c = _.conditions.items[i];
            const ok = switch (c.kind) {
                .Nothing, .DurationMs => true,
                .Log => c.log.isSatisfied(ctx.logs.*),
                .Healthcheck => c.health.isSatisfied(ctx.health),
                .Exit => c.exit_strat.isSatisfied(ctx.exit_code),
                .Http => (ctx.http_probe != null && c.http.matchesResponse(ctx.http_probe.?)),
            };
            if (ok) {
                report.passed_count += 1;
            } else if (report.first_failed_index == null) {
                report.first_failed_index = i;
            }
        }
        report.satisfied = switch (_.mode) {
            .All => report.passed_count == report.total_count,
            .Any => report.passed_count > 0,
        };
        return report;
    }
}
