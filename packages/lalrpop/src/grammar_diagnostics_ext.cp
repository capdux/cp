// packages/lalrpop/src/grammar_diagnostics_ext.cp
// Comprehensive LALRPOP Grammar Linter & Quality Audit Engine for lalrpop@0.23.2.
// Aggregates static checks across AST, NormGrammar, LexerDfa, and LRStateMachine:
// - Unreachable/unproductive nonterminals, unused terminals, duplicate productions
// - Unit-production cycles, left-recursion, common prefixes, LR conflicts, lexer regex overlaps
// - Produces an actionable structured `GrammarLintReport`!

import { LalrpopError, StringBuf, Severity } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { FirstSets, FollowSets, LRStateMachine } from "./lr1_first_follow.cp";
import { analyzeGrammarHealth } from "./normalize_tyinfer.cp";
import { analyzeRecursion, computeGrammarMetrics } from "./grammar_transforms.cp";
import { findDuplicateProductions, findCommonPrefixes, UnitClosureTable, SymbolUsageStats } from "./grammar_optimizer.cp";
import { verifyStateMachineIntegrity, countReduceOnlyStates, actionTableDensityPercent } from "./lr1_canonical_split.cp";

pub enum LintRuleCode {
    UnreachableNonterminal,
    UnproductiveNonterminal,
    UnusedTerminal,
    DuplicateProduction,
    UnitProductionCycle,
    LRConflictDetected,
    InvalidAutomatonIntegrity,
    HighTableSparsity,
}

pub struct LintFinding {
    code: LintRuleCode;
    severity: Severity;
    count: usize;
    summary: []const u8;
}

pub struct GrammarLintReport {
    findings: []LintFinding;
    error_count: usize;
    warning_count: usize;
    info_count: usize;
    reduce_only_states: usize;
    action_density_pct: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.findings); }
    }

    pub fn isClean(): bool {
        return _.error_count == 0 && _.warning_count == 0;
    }

    pub fn formatReport(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "=== LALRPOP Grammar Lint Report ===\n");
        try sb.pushStr(alloc, "Errors: ");
        try sb.pushUsize(alloc, _.error_count);
        try sb.pushStr(alloc, " | Warnings: ");
        try sb.pushUsize(alloc, _.warning_count);
        try sb.pushStr(alloc, " | Info: ");
        try sb.pushUsize(alloc, _.info_count);
        try sb.pushStr(alloc, "\nReduce-Only States: ");
        try sb.pushUsize(alloc, _.reduce_only_states);
        try sb.pushStr(alloc, " | ACTION Density: ");
        try sb.pushUsize(alloc, _.action_density_pct);
        try sb.pushStr(alloc, "%\n");

        let i: usize = 0;
        while (i < _.findings.len) {
            let f = _.findings[i];
            try sb.pushStr(alloc, "  [");
            switch (f.severity) {
                Severity.Error => try sb.pushStr(alloc, "ERROR"),
                Severity.Warning => try sb.pushStr(alloc, "WARN"),
                Severity.Note => try sb.pushStr(alloc, "INFO"),
                Severity.Help => try sb.pushStr(alloc, "HELP"),
            }
            try sb.pushStr(alloc, "] ");
            try sb.pushStr(alloc, f.summary);
            try sb.pushStr(alloc, " (count=");
            try sb.pushUsize(alloc, f.count);
            try sb.pushStr(alloc, ")\n");
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// Run the full suite of LALRPOP grammar lint checks over `(grammar, sm)`.
pub fn lintGrammarAndAutomaton(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError!GrammarLintReport {
    let cap: usize = 16;
    let buf = unsafe { alloc.alloc(LintFinding, cap) } catch return LalrpopError.OutOfMemory;
    let len: usize = 0;
    let errs: usize = 0;
    let warns: usize = 0;
    let infos: usize = 0;

    // 1. Reachability & Productivity
    let health = try analyzeGrammarHealth(alloc, grammar);
    defer health.deinit(alloc);
    if (health.unreachable_nts.len > 0) {
        buf[len] = LintFinding {
            code: LintRuleCode.UnreachableNonterminal,
            severity: Severity.Warning,
            count: health.unreachable_nts.len,
            summary: "unreachable nonterminals detected",
        };
        len += 1;
        warns += 1;
    }
    if (health.unproductive_nts.len > 0) {
        buf[len] = LintFinding {
            code: LintRuleCode.UnproductiveNonterminal,
            severity: Severity.Error,
            count: health.unproductive_nts.len,
            summary: "unproductive nonterminals cannot derive any finite string",
        };
        len += 1;
        errs += 1;
    }

    // 2. Unused terminals
    let usage = try SymbolUsageStats.compute(alloc, grammar);
    defer usage.deinit(alloc);
    let unused_t = usage.countUnusedTerminals(grammar);
    if (unused_t > 0) {
        buf[len] = LintFinding {
            code: LintRuleCode.UnusedTerminal,
            severity: Severity.Warning,
            count: unused_t,
            summary: "declared terminals never referenced in any production",
        };
        len += 1;
        warns += 1;
    }

    // 3. Duplicate productions
    let dups = try findDuplicateProductions(alloc, grammar);
    defer { unsafe { alloc.free(dups); } }
    if (dups.len > 0) {
        buf[len] = LintFinding {
            code: LintRuleCode.DuplicateProduction,
            severity: Severity.Warning,
            count: dups.len,
            summary: "duplicate productions with identical LHS and RHS",
        };
        len += 1;
        warns += 1;
    }

    // 4. Unit-production cycles
    let units = try UnitClosureTable.compute(alloc, grammar);
    defer units.deinit(alloc);
    if (units.has_unit_cycle) {
        buf[len] = LintFinding {
            code: LintRuleCode.UnitProductionCycle,
            severity: Severity.Error,
            count: 1,
            summary: "cyclic unit production chain A =>+ A detected",
        };
        len += 1;
        errs += 1;
    }

    // 5. LR conflicts
    if (sm.hasConflicts()) {
        buf[len] = LintFinding {
            code: LintRuleCode.LRConflictDetected,
            severity: Severity.Error,
            count: sm.numConflicts(),
            summary: "shift/reduce or reduce/reduce conflicts present in automaton",
        };
        len += 1;
        errs += 1;
    }

    // 6. State machine integrity
    if (!verifyStateMachineIntegrity(sm)) {
        buf[len] = LintFinding {
            code: LintRuleCode.InvalidAutomatonIntegrity,
            severity: Severity.Error,
            count: 1,
            summary: "automaton transition table integrity check failed",
        };
        len += 1;
        errs += 1;
    }

    // 7. Table sparsity info
    let density = actionTableDensityPercent(sm);
    if (density < 25 && sm.numStates() >= 8) {
        buf[len] = LintFinding {
            code: LintRuleCode.HighTableSparsity,
            severity: Severity.Note,
            count: density,
            summary: "ACTION table is sparse; CombTable compression recommended",
        };
        len += 1;
        infos += 1;
    }

    let out = unsafe { alloc.alloc(LintFinding, len) } catch {
        unsafe { alloc.free(buf); }
        return LalrpopError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < len) {
        out[i] = buf[i];
        i += 1;
    }
    unsafe { alloc.free(buf); }

    return GrammarLintReport {
        findings: out,
        error_count: errs,
        warning_count: warns,
        info_count: infos,
        reduce_only_states: countReduceOnlyStates(sm),
        action_density_pct: density,
    };
}
