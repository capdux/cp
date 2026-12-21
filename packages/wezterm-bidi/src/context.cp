// packages/wezterm-bidi/src/context.cp
// Complete Unicode Bidirectional Algorithm (UAX #9) engine: P1-P3, X1-X10, W1-W7, N0-N2, I1-I2, L1-L4

import { BidiClass } from "./bidi_class.cp";
import { bidiClassForChar } from "./bidi_lookup.cp";
import { Direction } from "./direction.cp";
import { Level, MAX_DEPTH, NO_LEVEL } from "./level.cp";
import { Override, LevelStack } from "./level_stack.cp";
import { ParagraphDirectionHint, BidiRun, ReorderedRun, BracketPair, findBracketPairs, paragraphLevel, spanLen } from "./types.cp";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Represents a maximal level run `[start, end)` after X9 removal.
struct LevelRun {
    start: usize,
    end: usize,
    level: Level,
}

/// An isolating run sequence (UAX #9 BD13) connecting level runs across isolate pairs.
struct IsolatingRunSeq {
    indices: std.ArrayListUnmanaged(usize),
    level: Level,
    sos: BidiClass,
    eos: BidiClass,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.indices.deinit(alloc);
    }
}

/// Stateful UAX #9 Bidirectional Algorithm processor.
/// Reusable across paragraphs to minimize heap reallocations.
pub struct BidiContext {
    alloc: std.mem.Allocator,
    codepoints: std.ArrayListUnmanaged(u32),
    orig_types: std.ArrayListUnmanaged(BidiClass),
    types: std.ArrayListUnmanaged(BidiClass),
    levels: std.ArrayListUnmanaged(Level),
    para_level: Level,
    stack: LevelStack,

    static fn init(alloc: std.mem.Allocator): BidiContext {
        return BidiContext {
            alloc: alloc,
            codepoints: std.ArrayListUnmanaged(u32).empty,
            orig_types: std.ArrayListUnmanaged(BidiClass).empty,
            types: std.ArrayListUnmanaged(BidiClass).empty,
            levels: std.ArrayListUnmanaged(Level).empty,
            para_level: Level.defaultLevel(),
            stack: LevelStack.init(),
        };
    }

    fn deinit(*_) {
        _.codepoints.deinit(_.alloc);
        _.orig_types.deinit(_.alloc);
        _.types.deinit(_.alloc);
        _.levels.deinit(_.alloc);
    }

    fn paragraphDirection(): Direction {
        return _.para_level.direction();
    }

    fn paragraphLevelVal(): Level {
        return _.para_level;
    }

    fn resolvedLevels(): []const Level {
        return _.levels.items;
    }

    fn resolvedTypes(): []const BidiClass {
        return _.types.items;
    }

    fn len(): usize {
        return _.codepoints.items.len;
    }

    /// Resolves a UTF-8 string paragraph according to UAX #9.
    fn resolveParagraphStr(*_, text: []const u8, hint: ParagraphDirectionHint): !void {
        _.codepoints.clearRetainingCapacity();
        let off: usize = 0;
        while (off < text.len) {
            const d = decodeCodepoint(text, off);
            if (d.len == 0) break;
            try _.codepoints.append(_.alloc, d.codepoint);
            off += d.len;
        }
        try _.resolveInternal(hint);
    }

    /// Resolves a slice of Unicode scalar codepoints according to UAX #9.
    fn resolveParagraph(*_, cps: []const u32, hint: ParagraphDirectionHint): !void {
        _.codepoints.clearRetainingCapacity();
        try _.codepoints.appendSlice(_.alloc, cps);
        try _.resolveInternal(hint);
    }

    fn resolveInternal(*_, hint: ParagraphDirectionHint): !void {
        const n = _.codepoints.items.len;
        _.orig_types.clearRetainingCapacity();
        _.types.clearRetainingCapacity();
        _.levels.clearRetainingCapacity();
        if (n == 0) {
            _.para_level = if (hint.eql(ParagraphDirectionHint.RightToLeft) || hint.eql(ParagraphDirectionHint.AutoRightToLeft)) Level.init(1) else Level.init(0);
            return;
        }

        try _.orig_types.ensureTotalCapacity(_.alloc, n);
        try _.types.ensureTotalCapacity(_.alloc, n);
        try _.levels.ensureTotalCapacity(_.alloc, n);

        // Classify each codepoint via DerivedBidiClass
        for (cp of _.codepoints.items) {
            const cls = bidiClassForChar(cp);
            _.orig_types.appendAssumeCapacity(cls);
            _.types.appendAssumeCapacity(cls);
            _.levels.appendAssumeCapacity(Level.defaultLevel());
        }

        // Rules P2-P3: Determine paragraph embedding level
        _.para_level = hint.computeLevel(_.orig_types.items);

        // Rules X1-X8: Explicit levels and directions
        _.resolveExplicit();

        // Rules X9-X10: Build isolating run sequences
        let seqs = try _.buildIsolatingRunSequences();
        defer {
            for (i of 0..seqs.items.len) {
                seqs.items[i].deinit(_.alloc);
            }
            seqs.deinit(_.alloc);
        }

        // Rules W1-W7, N0-N2, I1-I2 per isolating run sequence
        for (i of 0..seqs.items.len) {
            const seq = &seqs.items[i];
            _.resolveWeakTypes(seq);
            try _.resolveNeutralTypes(seq);
            _.resolveImplicitLevels(seq);
        }
    }

    /// UAX #9 Rules X1-X8: Explicit embeddings, overrides, and isolates.
    fn resolveExplicit(*_) {
        _.stack.clear();
        _.stack.push(_.para_level, Override.Neutral, false);

        let overflow_isolate_count: usize = 0;
        let overflow_embedding_count: usize = 0;
        let valid_isolate_count: usize = 0;

        const n = _.types.items.len;
        for (i of 0..n) {
            const iu: usize = @intCast(i);
            const cls = _.orig_types.items[iu];
            const cur_level = _.stack.embeddingLevel();

            if (cls.eql(BidiClass.RightToLeftEmbedding)) {
                // X2
                _.levels.items[iu] = Level.noLevel();
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterOdd()) {
                        _.stack.push(next, Override.Neutral, false);
                    } else {
                        overflow_embedding_count += 1;
                    }
                } else if (overflow_isolate_count == 0) {
                    overflow_embedding_count += 1;
                }
            } else if (cls.eql(BidiClass.LeftToRightEmbedding)) {
                // X3
                _.levels.items[iu] = Level.noLevel();
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterEven()) {
                        _.stack.push(next, Override.Neutral, false);
                    } else {
                        overflow_embedding_count += 1;
                    }
                } else if (overflow_isolate_count == 0) {
                    overflow_embedding_count += 1;
                }
            } else if (cls.eql(BidiClass.RightToLeftOverride)) {
                // X4
                _.levels.items[iu] = Level.noLevel();
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterOdd()) {
                        _.stack.push(next, Override.RTL, false);
                    } else {
                        overflow_embedding_count += 1;
                    }
                } else if (overflow_isolate_count == 0) {
                    overflow_embedding_count += 1;
                }
            } else if (cls.eql(BidiClass.LeftToRightOverride)) {
                // X5
                _.levels.items[iu] = Level.noLevel();
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterEven()) {
                        _.stack.push(next, Override.LTR, false);
                    } else {
                        overflow_embedding_count += 1;
                    }
                } else if (overflow_isolate_count == 0) {
                    overflow_embedding_count += 1;
                }
            } else if (cls.eql(BidiClass.RightToLeftIsolate)) {
                // X5a
                _.levels.items[iu] = cur_level;
                _.types.items[iu] = _.stack.applyOverride(cls);
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterOdd()) {
                        valid_isolate_count += 1;
                        _.stack.push(next, Override.Neutral, true);
                    } else {
                        overflow_isolate_count += 1;
                    }
                } else {
                    overflow_isolate_count += 1;
                }
            } else if (cls.eql(BidiClass.LeftToRightIsolate)) {
                // X5b
                _.levels.items[iu] = cur_level;
                _.types.items[iu] = _.stack.applyOverride(cls);
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    if (next := cur_level.leastGreaterEven()) {
                        valid_isolate_count += 1;
                        _.stack.push(next, Override.Neutral, true);
                    } else {
                        overflow_isolate_count += 1;
                    }
                } else {
                    overflow_isolate_count += 1;
                }
            } else if (cls.eql(BidiClass.FirstStrongIsolate)) {
                // X5c
                _.levels.items[iu] = cur_level;
                _.types.items[iu] = _.stack.applyOverride(cls);
                const sub_level = if (iu + 1 < n) paragraphLevel(_.orig_types.items[iu + 1 ..], true, Direction.LeftToRight) else Level.init(0);
                if (overflow_isolate_count == 0 && overflow_embedding_count == 0) {
                    const next_opt = if (sub_level.isRtl()) cur_level.leastGreaterOdd() else cur_level.leastGreaterEven();
                    if (next := next_opt) {
                        valid_isolate_count += 1;
                        _.stack.push(next, Override.Neutral, true);
                    } else {
                        overflow_isolate_count += 1;
                    }
                } else {
                    overflow_isolate_count += 1;
                }
            } else if (cls.eql(BidiClass.PopDirectionalIsolate)) {
                // X6a
                if (overflow_isolate_count > 0) {
                    overflow_isolate_count -= 1;
                } else if (valid_isolate_count == 0) {
                    // Unmatched PDI: do nothing
                } else {
                    overflow_embedding_count = 0;
                    while (_.stack.depth() > 1 && !_.stack.isolateStatus()) {
                        _.stack.pop();
                    }
                    if (_.stack.depth() > 1) {
                        _.stack.pop();
                    }
                    valid_isolate_count -= 1;
                }
                _.levels.items[iu] = _.stack.embeddingLevel();
                _.types.items[iu] = _.stack.applyOverride(cls);
            } else if (cls.eql(BidiClass.PopDirectionalFormat)) {
                // X7
                _.levels.items[iu] = Level.noLevel();
                if (overflow_isolate_count == 0) {
                    if (overflow_embedding_count > 0) {
                        overflow_embedding_count -= 1;
                    } else if (!_.stack.isolateStatus() && _.stack.depth() >= 2) {
                        _.stack.pop();
                    }
                }
            } else if (cls.eql(BidiClass.ParagraphSeparator)) {
                // X8
                _.levels.items[iu] = _.para_level;
            } else if (cls.eql(BidiClass.BoundaryNeutral)) {
                // X9
                _.levels.items[iu] = Level.noLevel();
            } else {
                // X6: All other characters
                _.levels.items[iu] = cur_level;
                _.types.items[iu] = _.stack.applyOverride(cls);
            }
        }
    }

    /// UAX #9 Rules X9-X10: Partition non-removed characters into isolating run sequences.
    fn buildIsolatingRunSequences(*_): !std.ArrayListUnmanaged(IsolatingRunSeq) {
        let runs = std.ArrayListUnmanaged(LevelRun).empty;
        defer runs.deinit(_.alloc);

        const n = _.levels.items.len;
        let pos: usize = 0;
        while (pos < n) {
            if (_.levels.items[pos].removedByX9() || _.orig_types.items[pos].eql(BidiClass.ParagraphSeparator)) {
                pos += 1;
                continue;
            }
            const lvl = _.levels.items[pos];
            const start = pos;
            pos += 1;
            while (pos < n) {
                if (_.orig_types.items[pos].eql(BidiClass.ParagraphSeparator)) break;
                if (_.levels.items[pos].removedByX9()) {
                    pos += 1;
                    continue;
                }
                if (!_.levels.items[pos].eql(lvl)) break;
                pos += 1;
            }
            try runs.append(_.alloc, LevelRun { start: start, end: pos, level: lvl });
        }

        let seqs = std.ArrayListUnmanaged(IsolatingRunSeq).empty;
        errdefer {
            for (i of 0..seqs.items.len) {
                seqs.items[i].deinit(_.alloc);
            }
            seqs.deinit(_.alloc);
        }

        if (runs.items.len == 0) return seqs;

        // Track which runs have been consumed into a sequence
        let consumed = try unsafe { _.alloc.alloc(bool, runs.items.len) };
        defer { unsafe { _.alloc.free(consumed); } }
        for (i of 0..consumed.len) {
            consumed[i] = false;
        }

        for (ri of 0..runs.items.len) {
            const r_idx: usize = @intCast(ri);
            if (consumed[r_idx]) continue;

            // Only start a new sequence if this run does not start with a PDI that has a matching initiator
            let seq = IsolatingRunSeq {
                indices: std.ArrayListUnmanaged(usize).empty,
                level: runs.items[r_idx].level,
                sos: BidiClass.LeftToRight,
                eos: BidiClass.LeftToRight,
            };
            errdefer seq.deinit(_.alloc);

            let cur_run_idx = r_idx;
            let last_run_idx = r_idx;
            while (true) {
                consumed[cur_run_idx] = true;
                last_run_idx = cur_run_idx;
                const run = runs.items[cur_run_idx];
                let last_valid_idx: usize? = null;
                let idx = run.start;
                while (idx < run.end) {
                    if (!_.levels.items[idx].removedByX9()) {
                        try seq.indices.append(_.alloc, idx);
                        last_valid_idx = idx;
                    }
                    idx += 1;
                }

                // Check if the run ends with an isolate initiator; if so, find matching PDI run at same level
                let found_next: usize? = null;
                if (lvi := last_valid_idx) {
                    if (_.orig_types.items[lvi].isIsolateInitiator()) {
                        let depth: usize = 1;
                        let scan = cur_run_idx + 1;
                        while (scan < runs.items.len) {
                            const srun = runs.items[scan];
                            let sidx = srun.start;
                            while (sidx < srun.end) {
                                if (!_.levels.items[sidx].removedByX9()) {
                                    const st = _.orig_types.items[sidx];
                                    if (st.isIsolateInitiator()) {
                                        depth += 1;
                                    } else if (st.eql(BidiClass.PopDirectionalIsolate)) {
                                        depth -= 1;
                                        if (depth == 0) {
                                            if (!consumed[scan] && srun.level.eql(seq.level)) {
                                                found_next = scan;
                                            }
                                            break;
                                        }
                                    }
                                }
                                sidx += 1;
                            }
                            if (depth == 0) break;
                            scan += 1;
                        }
                    }
                }
                if (nxt := found_next) {
                    cur_run_idx = nxt;
                } else {
                    break;
                }
            }

            // Compute sos from preceding non-removed character before first run
            const first_run = runs.items[r_idx];
            let prev_level = _.para_level;
            if (first_run.start > 0) {
                let p = first_run.start;
                while (p > 0) {
                    p -= 1;
                    if (!_.levels.items[p].removedByX9()) {
                        prev_level = _.levels.items[p];
                        break;
                    }
                }
            }
            seq.sos = seq.level.max(prev_level).asBidiClass();

            // Compute eos from following non-removed character after last run
            const last_run = runs.items[last_run_idx];
            let next_level = _.para_level;
            const ends_with_iso = seq.indices.items.len > 0 && _.orig_types.items[seq.indices.items[seq.indices.items.len - 1]].isIsolateInitiator();
            if (!ends_with_iso && last_run.end < n) {
                let p = last_run.end;
                while (p < n) {
                    if (!_.levels.items[p].removedByX9()) {
                        next_level = _.levels.items[p];
                        break;
                    }
                    p += 1;
                }
            }
            seq.eos = seq.level.max(next_level).asBidiClass();

            try seqs.append(_.alloc, seq);
        }
        return seqs;
    }

    /// UAX #9 Rules W1-W7: Resolving weak types within an isolating run sequence.
    fn resolveWeakTypes(*_, seq: *const IsolatingRunSeq) {
        const idxs = seq.indices.items;
        const m = idxs.len;
        if (m == 0) return;

        // W1: Examine each NSM; change to type of previous character (or sos), or ON if prev is isolate/PDI.
        let prev_type = seq.sos;
        for (i of 0..m) {
            const idx = idxs[i];
            const t = _.types.items[idx];
            if (t.eql(BidiClass.NonspacingMark)) {
                if (prev_type.isIsolateInitiator() || prev_type.eql(BidiClass.PopDirectionalIsolate)) {
                    _.types.items[idx] = BidiClass.OtherNeutral;
                } else {
                    _.types.items[idx] = prev_type;
                }
            }
            prev_type = _.types.items[idx];
        }

        // W2: Search backward from each EN until first strong type (R, L, AL, or sos). If AL, change EN to AN.
        let last_strong = seq.sos;
        for (i of 0..m) {
            const idx = idxs[i];
            const t = _.types.items[idx];
            if (t.isStrong()) {
                last_strong = t;
            } else if (t.eql(BidiClass.EuropeanNumber) && last_strong.eql(BidiClass.ArabicLetter)) {
                _.types.items[idx] = BidiClass.ArabicNumber;
            }
        }

        // W3: Change all ALs to R.
        for (i of 0..m) {
            const idx = idxs[i];
            if (_.types.items[idx].eql(BidiClass.ArabicLetter)) {
                _.types.items[idx] = BidiClass.RightToLeft;
            }
        }

        // W4: A single ES between two ENs changes to EN; a single CS between two of the same (EN or AN) changes to that type.
        if (m >= 3) {
            let i: usize = 1;
            while (i + 1 < m) {
                const idx = idxs[i];
                const t = _.types.items[idx];
                const pt = _.types.items[idxs[i - 1]];
                const nt = _.types.items[idxs[i + 1]];
                if (t.eql(BidiClass.EuropeanSeparator) && pt.eql(BidiClass.EuropeanNumber) && nt.eql(BidiClass.EuropeanNumber)) {
                    _.types.items[idx] = BidiClass.EuropeanNumber;
                } else if (t.eql(BidiClass.CommonSeparator)) {
                    if (pt.eql(BidiClass.EuropeanNumber) && nt.eql(BidiClass.EuropeanNumber)) {
                        _.types.items[idx] = BidiClass.EuropeanNumber;
                    } else if (pt.eql(BidiClass.ArabicNumber) && nt.eql(BidiClass.ArabicNumber)) {
                        _.types.items[idx] = BidiClass.ArabicNumber;
                    }
                }
                i += 1;
            }
        }

        // W5: A sequence of ETs adjacent to ENs changes to all ENs.
        {
            let i: usize = 0;
            while (i < m) {
                if (_.types.items[idxs[i]].eql(BidiClass.EuropeanTerminator)) {
                    const run_start = i;
                    while (i < m && _.types.items[idxs[i]].eql(BidiClass.EuropeanTerminator)) {
                        i += 1;
                    }
                    const prev_en = run_start > 0 && _.types.items[idxs[run_start - 1]].eql(BidiClass.EuropeanNumber);
                    const next_en = i < m && _.types.items[idxs[i]].eql(BidiClass.EuropeanNumber);
                    if (prev_en || next_en) {
                        let k = run_start;
                        while (k < i) {
                            _.types.items[idxs[k]] = BidiClass.EuropeanNumber;
                            k += 1;
                        }
                    }
                } else {
                    i += 1;
                }
            }
        }

        // W6: Otherwise, separators and terminators (ES, ET, CS) change to ON.
        for (i of 0..m) {
            const idx = idxs[i];
            const t = _.types.items[idx];
            if (t.eql(BidiClass.EuropeanSeparator) || t.eql(BidiClass.EuropeanTerminator) || t.eql(BidiClass.CommonSeparator)) {
                _.types.items[idx] = BidiClass.OtherNeutral;
            }
        }

        // W7: Search backward from each EN until first strong type (R, L, or sos). If L, change EN to L.
        last_strong = seq.sos;
        for (i of 0..m) {
            const idx = idxs[i];
            const t = _.types.items[idx];
            if (t.eql(BidiClass.LeftToRight) || t.eql(BidiClass.RightToLeft)) {
                last_strong = t;
            } else if (t.eql(BidiClass.EuropeanNumber) && last_strong.eql(BidiClass.LeftToRight)) {
                _.types.items[idx] = BidiClass.LeftToRight;
            }
        }
    }

    /// UAX #9 Rules N0-N2: Paired brackets and neutral/isolate resolution.
    fn resolveNeutralTypes(*_, seq: *const IsolatingRunSeq): !void {
        const idxs = seq.indices.items;
        const m = idxs.len;
        if (m == 0) return;

        const emb_dir = seq.level.asBidiClass();

        // N0: Paired bracket resolution (BD16)
        let pairs = try findBracketPairs(_.alloc, _.codepoints.items, _.types.items, idxs);
        defer pairs.deinit(_.alloc);

        for (pair of pairs.items) {
            let found_emb = false;
            let found_opp = false;
            let k = pair.open_pos + 1;
            while (k < pair.close_pos) {
                const ct = _.types.items[idxs[k]];
                if (ct.isStrongForN0()) {
                    const effective = if (ct.eql(BidiClass.LeftToRight)) BidiClass.LeftToRight else BidiClass.RightToLeft;
                    if (effective.eql(emb_dir)) {
                        found_emb = true;
                        break;
                    } else {
                        found_opp = true;
                    }
                }
                k += 1;
            }

            let resolved: BidiClass? = null;
            if (found_emb) {
                resolved = emb_dir;
            } else if (found_opp) {
                // Search backward before open_pos for context strong type (or sos)
                let ctx_type = seq.sos;
                let p = pair.open_pos;
                while (p > 0) {
                    p -= 1;
                    const pt = _.types.items[idxs[p]];
                    if (pt.isStrongForN0()) {
                        ctx_type = if (pt.eql(BidiClass.LeftToRight)) BidiClass.LeftToRight else BidiClass.RightToLeft;
                        break;
                    }
                }
                resolved = ctx_type;
            }

            if (res := resolved) {
                _.types.items[idxs[pair.open_pos]] = res;
                _.types.items[idxs[pair.close_pos]] = res;
                // Also resolve trailing NSMs originally following open/close brackets
                let o_nsm = pair.open_pos + 1;
                while (o_nsm < m && _.orig_types.items[idxs[o_nsm]].eql(BidiClass.NonspacingMark)) {
                    _.types.items[idxs[o_nsm]] = res;
                    o_nsm += 1;
                }
                let c_nsm = pair.close_pos + 1;
                while (c_nsm < m && _.orig_types.items[idxs[c_nsm]].eql(BidiClass.NonspacingMark)) {
                    _.types.items[idxs[c_nsm]] = res;
                    c_nsm += 1;
                }
            }
        }

        // N1 & N2: Resolve sequences of Neutral/Isolate characters
        let i: usize = 0;
        while (i < m) {
            if (_.types.items[idxs[i]].isNeutralOrIsolate()) {
                const run_start = i;
                while (i < m && _.types.items[idxs[i]].isNeutralOrIsolate()) {
                    i += 1;
                }
                const left_strong = if (run_start == 0) seq.sos else blk: {
                    const lt = _.types.items[idxs[run_start - 1]];
                    break :blk if (lt.eql(BidiClass.LeftToRight)) BidiClass.LeftToRight else BidiClass.RightToLeft;
                };
                const right_strong = if (i >= m) seq.eos else blk: {
                    const rt = _.types.items[idxs[i]];
                    break :blk if (rt.eql(BidiClass.LeftToRight)) BidiClass.LeftToRight else BidiClass.RightToLeft;
                };
                const fill_type = if (left_strong.eql(right_strong)) left_strong else emb_dir;
                let k = run_start;
                while (k < i) {
                    _.types.items[idxs[k]] = fill_type;
                    k += 1;
                }
            } else {
                i += 1;
            }
        }
    }

    /// UAX #9 Rules I1-I2: Resolving implicit embedding levels.
    fn resolveImplicitLevels(*_, seq: *const IsolatingRunSeq) {
        const is_even = seq.level.isLtr();
        for (idx of seq.indices.items) {
            const t = _.types.items[idx];
            if (is_even) {
                // I1: Even level
                if (t.eql(BidiClass.RightToLeft)) {
                    _.levels.items[idx] = Level.init(_.levels.items[idx].val + 1);
                } else if (t.eql(BidiClass.ArabicNumber) || t.eql(BidiClass.EuropeanNumber)) {
                    _.levels.items[idx] = Level.init(_.levels.items[idx].val + 2);
                }
            } else {
                // I2: Odd level
                if (t.eql(BidiClass.LeftToRight) || t.eql(BidiClass.EuropeanNumber) || t.eql(BidiClass.ArabicNumber)) {
                    _.levels.items[idx] = Level.init(_.levels.items[idx].val + 1);
                }
            }
        }
    }

    /// Applies UAX #9 Rule L1 to reset trailing whitespace/separators on line `[line_start, line_end)`.
    fn computeLineLevels(*_, alloc: std.mem.Allocator, line_start: usize, line_end: usize): ![]Level {
        const line_len = line_end - line_start;
        let line_levels = try unsafe { alloc.alloc(Level, line_len) };
        for (i of 0..line_len) {
            const iu: usize = @intCast(i);
            const orig_i = line_start + iu;
            line_levels[iu] = _.levels.items[orig_i];
            const ot = _.orig_types.items[orig_i];
            // L1.1 & L1.2: Segment separators and Paragraph separators reset to paragraph level
            if (ot.eql(BidiClass.SegmentSeparator) || ot.eql(BidiClass.ParagraphSeparator)) {
                line_levels[iu] = _.para_level;
                // L1.3: Preceding WS/isolates before S or B reset to paragraph level (skipping X9-removed)
                let back = iu;
                while (back > 0) {
                    back -= 1;
                    const bot = _.orig_types.items[line_start + back];
                    if (_.levels.items[line_start + back].removedByX9()) {
                        continue;
                    }
                    if (bot.isResetOnL1()) {
                        line_levels[back] = _.para_level;
                    } else {
                        break;
                    }
                }
            }
        }
        // L1.4: Trailing WS/isolates at end of line reset to paragraph level (skipping X9-removed)
        let tail = line_len;
        while (tail > 0) {
            tail -= 1;
            const tot = _.orig_types.items[line_start + tail];
            if (_.levels.items[line_start + tail].removedByX9()) {
                continue;
            }
            if (tot.isResetOnL1()) {
                line_levels[tail] = _.para_level;
            } else {
                break;
            }
        }
        return line_levels;
    }

    /// UAX #9 Rule L2: Computes visually reordered runs for logical line range `[line_start, line_end)`.
    fn reorderedRuns(*_, alloc: std.mem.Allocator, line_start: usize, line_end: usize): !std.ArrayListUnmanaged(ReorderedRun) {
        let out = std.ArrayListUnmanaged(ReorderedRun).empty;
        errdefer out.deinit(alloc);
        if (line_start >= line_end || line_end > _.levels.items.len) return out;

        const line_levels = try _.computeLineLevels(alloc, line_start, line_end);
        defer { unsafe { alloc.free(line_levels); } }

        // Group into contiguous level runs (skipping removed-by-X9 entries)
        let pos: usize = 0;
        let max_level: i8 = 0;
        let min_odd_level: i8 = @intCast(MAX_DEPTH + 2);
        while (pos < line_levels.len) {
            if (line_levels[pos].removedByX9()) {
                pos += 1;
                continue;
            }
            const lvl = line_levels[pos];
            const run_start = pos;
            pos += 1;
            while (pos < line_levels.len && line_levels[pos].eql(lvl)) {
                pos += 1;
            }
            if (lvl.val > max_level) max_level = lvl.val;
            if (lvl.isRtl() && lvl.val < min_odd_level) min_odd_level = lvl.val;
            try out.append(alloc, ReorderedRun {
                start: line_start + run_start,
                end: line_start + pos,
                direction: lvl.direction(),
                level: lvl,
            });
        }

        // L2: From highest level down to lowest odd level, reverse any contiguous sequence of runs at >= level
        if (min_odd_level <= max_level) {
            let lvl = max_level;
            while (lvl >= min_odd_level) {
                let i: usize = 0;
                while (i < out.items.len) {
                    if (out.items[i].level.val >= lvl) {
                        const seg_start = i;
                        while (i < out.items.len && out.items[i].level.val >= lvl) {
                            i += 1;
                        }
                        // Reverse out.items[seg_start..i]
                        let lo = seg_start;
                        let hi = i - 1;
                        while (lo < hi) {
                            const tmp = out.items[lo];
                            out.items[lo] = out.items[hi];
                            out.items[hi] = tmp;
                            lo += 1;
                            hi -= 1;
                        }
                    } else {
                        i += 1;
                    }
                }
                lvl -= 1;
            }
        }
        return out;
    }

    /// Convenience helper: reorders the resolved paragraph into a visually ordered UTF-8 string.
    fn reorderToVisualString(*_, alloc: std.mem.Allocator): ![]u8 {
        let runs = try _.reorderedRuns(alloc, 0, _.codepoints.items.len);
        defer runs.deinit(alloc);

        let buf = OwnedBytes.init(alloc);
        let enc: [4]u8 = undefined;

        for (run of runs.items) {
            if (run.isRtl()) {
                let idx = run.end;
                while (idx > run.start) {
                    idx -= 1;
                    const n = encodeCodepoint(_.codepoints.items[idx], &enc);
                    try buf.appendSlice(enc[0..n]);
                }
            } else {
                let idx = run.start;
                while (idx < run.end) {
                    const n = encodeCodepoint(_.codepoints.items[idx], &enc);
                    try buf.appendSlice(enc[0..n]);
                    idx += 1;
                }
            }
        }
        return buf.toOwnedSlice();
    }
}
