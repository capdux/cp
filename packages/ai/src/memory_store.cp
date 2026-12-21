// Agent Long-Term, Working, Episodic, Semantic & Knowledge-Graph Memory Store
// for ai@7.1.1 autonomous agents. Implements Generative Agents recency-importance-
// relevance exponential decay scoring, top-K recall, BFS knowledge graph traversal
// & shortest path finding, memory consolidation/deduplication, and JSON export/import.

import { strEq } from "cap:ascii";
import { JSONValue, parseJson } from "./types.cp";
import {
    fnv1aHash64,
    currentTimeMs,
    trimWhitespace,
    eqlIgnoreCase,
    containsStr,
    appendEscapedJsonString,
} from "./util.cp";
import { cosineSimilarity } from "./embed.cp";
import { tokenizeForBm25 } from "./embedding_index.cp";
import { TokenizerEncoding, countTokens } from "./tokenizer.cp";
const std = @import("std");

// ============================================================================
// Core Memory Kind, Item & Generative Agents Decay Scoring
// ============================================================================

pub enum MemoryKind {
    Observation,
    Reflection,
    Plan,
    Fact,
    ToolResult,
    UserPreference,
    Summary,
}

pub fn memoryKindName(kind: MemoryKind): string {
    return switch (kind) {
        .Observation => "observation",
        .Reflection => "reflection",
        .Plan => "plan",
        .Fact => "fact",
        .ToolResult => "tool_result",
        .UserPreference => "user_preference",
        .Summary => "summary",
    };
}

pub fn parseMemoryKind(name: string): MemoryKind {
    if (eqlIgnoreCase(name, "reflection")) return .Reflection;
    if (eqlIgnoreCase(name, "plan")) return .Plan;
    if (eqlIgnoreCase(name, "fact")) return .Fact;
    if (eqlIgnoreCase(name, "tool_result")) return .ToolResult;
    if (eqlIgnoreCase(name, "user_preference")) return .UserPreference;
    if (eqlIgnoreCase(name, "summary")) return .Summary;
    return .Observation;
}

pub struct MemoryItem {
    id: string,
    kind: MemoryKind = .Observation,
    content: string,
    actor_id: string = "",
    session_id: string = "",
    tags: []string = [],
    embedding: []f64 = [],
    importance: f64 = 0.5,
    created_at_ms: i64 = 0,
    last_accessed_ms: i64 = 0,
    access_count: u64 = 1,
    decay_rate: f64 = 0.995,
    pinned: bool = false,
    superseded_by: string = "",
    content_hash: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        if (_.content.len > 0) unsafe { allocator.free(_.content); }
        if (_.actor_id.len > 0) unsafe { allocator.free(_.actor_id); }
        if (_.session_id.len > 0) unsafe { allocator.free(_.session_id); }
        for (t of _.tags) unsafe { allocator.free(t); }
        if (_.tags.len > 0) unsafe { allocator.free(_.tags); }
        if (_.embedding.len > 0) unsafe { allocator.free(_.embedding); }
        if (_.superseded_by.len > 0) unsafe { allocator.free(_.superseded_by); }
    }

    pub fn clone(allocator: std.mem.Allocator): !MemoryItem {
        let tags_copy = try unsafe { allocator.alloc(string, _.tags.len) };
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) { unsafe { allocator.free(tags_copy[k]); } k += 1; }
            unsafe { allocator.free(tags_copy); }
        }
        while (built < _.tags.len) {
            tags_copy[built] = try unsafe { allocator.dupe(u8, _.tags[built]) };
            built += 1;
        }

        let emb_copy = if (_.embedding.len > 0) try unsafe { allocator.dupe(f64, _.embedding) } else try unsafe { allocator.alloc(f64, 0) };
        return MemoryItem{
            id: try unsafe { allocator.dupe(u8, _.id) },
            kind: _.kind,
            content: try unsafe { allocator.dupe(u8, _.content) },
            actor_id: if (_.actor_id.len > 0) try unsafe { allocator.dupe(u8, _.actor_id) } else "",
            session_id: if (_.session_id.len > 0) try unsafe { allocator.dupe(u8, _.session_id) } else "",
            tags: tags_copy,
            embedding: emb_copy,
            importance: _.importance,
            created_at_ms: _.created_at_ms,
            last_accessed_ms: _.last_accessed_ms,
            access_count: _.access_count,
            decay_rate: _.decay_rate,
            pinned: _.pinned,
            superseded_by: if (_.superseded_by.len > 0) try unsafe { allocator.dupe(u8, _.superseded_by) } else "",
            content_hash: _.content_hash,
        };
    }

    pub fn hasTag(tag: string): bool {
        for (t of _.tags) {
            if (eqlIgnoreCase(t, tag)) return true;
        }
        return false;
    }

    pub fn markAccessed(*_, now_ms: i64) {
        _.last_accessed_ms = now_ms;
        _.access_count += 1;
    }
}

pub struct MemoryScoreWeights {
    recency_weight: f64 = 1.0,
    importance_weight: f64 = 1.0,
    relevance_weight: f64 = 1.5,
    access_boost_weight: f64 = 0.15,
    recency_half_life_hours: f64 = 24.0,
    min_score_threshold: f64 = 0.0,
}

pub struct MemoryScoreBreakdown {
    recency_score: f64 = 0.0,
    importance_score: f64 = 0.0,
    relevance_score: f64 = 0.0,
    access_boost: f64 = 0.0,
    total_score: f64 = 0.0,
}

pub struct ScoredMemoryHit {
    id: string,
    index: usize,
    breakdown: MemoryScoreBreakdown,
}

pub fn clampUnit(v: f64): f64 {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

pub fn exponentialRecencyDecay(age_ms: i64, half_life_hours: f64): f64 {
    if (age_ms <= 0) return 1.0;
    let hl = if (half_life_hours <= 1e-6) 24.0 else half_life_hours;
    let age_f: f64 = @floatFromInt(age_ms);
    let age_hours = age_f / 3600000.0;
    let lambda = 0.6931471805599453 / hl;
    return clampUnit(@exp(-lambda * age_hours));
}

pub fn lexicalMemoryRelevance(allocator: std.mem.Allocator, query: string, content: string): !f64 {
    let q_trim = trimWhitespace(query);
    if (q_trim.len == 0) return 0.5;
    let q_toks = try tokenizeForBm25(allocator, q_trim);
    defer {
        for (t of q_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(q_toks); }
    }
    let c_toks = try tokenizeForBm25(allocator, content);
    defer {
        for (t of c_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(c_toks); }
    }
    if (q_toks.len == 0 || c_toks.len == 0) return 0.0;

    let hits: usize = 0;
    for (qt of q_toks) {
        for (ct of c_toks) {
            if (strEq(qt, ct)) {
                hits += 1;
                break;
            }
        }
    }
    let hf: f64 = @floatFromInt(hits);
    let qf: f64 = @floatFromInt(q_toks.len);
    return clampUnit(hf / qf);
}

pub fn scoreMemoryItem(
    allocator: std.mem.Allocator,
    item: MemoryItem,
    query_text: string,
    query_embedding: ([]const f64)?,
    now_ms: i64,
    weights: MemoryScoreWeights,
): !MemoryScoreBreakdown {
    let ref_time = if (item.last_accessed_ms > 0) item.last_accessed_ms else item.created_at_ms;
    let age_ms = if (now_ms > ref_time) now_ms - ref_time else 0;
    let recency = if (item.pinned) 1.0 else exponentialRecencyDecay(age_ms, weights.recency_half_life_hours);

    let importance = clampUnit(item.importance);

    let relevance: f64 = 0.0;
    if (q_emb := query_embedding) {
        if (item.embedding.len == q_emb.len && q_emb.len > 0) {
            let cos = cosineSimilarity(q_emb, item.embedding) catch 0.0;
            // Map [-1, 1] -> [0, 1]
            relevance = clampUnit((cos + 1.0) * 0.5);
        } else {
            relevance = try lexicalMemoryRelevance(allocator, query_text, item.content);
        }
    } else {
        relevance = try lexicalMemoryRelevance(allocator, query_text, item.content);
    }

    let acc_f: f64 = @floatFromInt(if (item.access_count > 0) item.access_count else 1);
    let access_boost = clampUnit(@log(1.0 + acc_f) / 5.0);

    let weight_sum = weights.recency_weight + weights.importance_weight + weights.relevance_weight + weights.access_boost_weight;
    let denom = if (weight_sum > 1e-9) weight_sum else 1.0;
    let weighted = (recency * weights.recency_weight +
        importance * weights.importance_weight +
        relevance * weights.relevance_weight +
        access_boost * weights.access_boost_weight) / denom;

    return MemoryScoreBreakdown{
        recency_score: recency,
        importance_score: importance,
        relevance_score: relevance,
        access_boost: access_boost,
        total_score: clampUnit(weighted),
    };
}

fn sortScoredHitsDesc(hits: []ScoredMemoryHit) {
    let i: usize = 1;
    while (i < hits.len) {
        let key = hits[i];
        let j = i;
        while (j > 0 && hits[j - 1].breakdown.total_score < key.breakdown.total_score) {
            hits[j] = hits[j - 1];
            j -= 1;
        }
        hits[j] = key;
        i += 1;
    }
}

// ============================================================================
// Working Memory (Short-Term Token-Budgeted Sliding Window with Pinning)
// ============================================================================

pub struct WorkingMemoryConfig {
    max_items: usize = 32,
    max_tokens: u64 = 4096,
    encoding: TokenizerEncoding = .O200kBase,
}

pub struct WorkingMemory {
    allocator: std.mem.Allocator,
    config: WorkingMemoryConfig,
    items: std.ArrayListUnmanaged(MemoryItem) = std.ArrayListUnmanaged(MemoryItem).empty,
    total_tokens: u64 = 0,
    evictions_count: u64 = 0,

    pub static fn init(allocator: std.mem.Allocator, config: WorkingMemoryConfig): WorkingMemory {
        return WorkingMemory{ allocator: allocator, config: config };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.items.items[i].deinit(_.allocator); i += 1; }
        _.items.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.items.items[i].deinit(_.allocator); i += 1; }
        _.items.clearRetainingCapacity();
        _.total_tokens = 0;
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn tokenCount(): u64 {
        return _.total_tokens;
    }

    fn evictOneUnpinned(*_): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (!_.items.items[i].pinned) {
                let toks = countTokens(_.items.items[i].content, _.config.encoding);
                _.items.items[i].deinit(_.allocator);
                * = _.items.orderedRemove(i);
                if (_.total_tokens >= toks) _.total_tokens -= toks else _.total_tokens = 0;
                _.evictions_count += 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn push(*_, item: MemoryItem): !void {
        let cloned = try item.clone(_.allocator);
        errdefer cloned.deinit(_.allocator);
        if (cloned.created_at_ms == 0) cloned.created_at_ms = currentTimeMs();
        if (cloned.last_accessed_ms == 0) cloned.last_accessed_ms = cloned.created_at_ms;
        if (cloned.content_hash == 0) cloned.content_hash = fnv1aHash64(cloned.content);

        let toks = countTokens(cloned.content, _.config.encoding);
        try _.items.append(_.allocator, cloned);
        _.total_tokens += toks;

        while (_.items.items.len > _.config.max_items || _.total_tokens > _.config.max_tokens) {
            if (!_.evictOneUnpinned()) break;
        }
    }

    pub fn setPinned(*_, id: string, pinned: bool): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (strEq(_.items.items[i].id, id)) {
                _.items.items[i].pinned = pinned;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn remove(*_, id: string): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (strEq(_.items.items[i].id, id)) {
                let toks = countTokens(_.items.items[i].content, _.config.encoding);
                _.items.items[i].deinit(_.allocator);
                * = _.items.orderedRemove(i);
                if (_.total_tokens >= toks) _.total_tokens -= toks else _.total_tokens = 0;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn renderPromptSection(allocator: std.mem.Allocator): !string {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < _.items.items.len) {
            let it = _.items.items[i];
            if (i > 0) try out.append(allocator, '\n');
            let pin_tag = if (it.pinned) "[PINNED] " else "";
            let line = try std.fmt.allocPrint(allocator, "- {s}({s}) {s}", .{ pin_tag, memoryKindName(it.kind), it.content });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(allocator, line);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// Episodic Memory Store (Long-Term Recall, Pruning & Consolidation)
// ============================================================================

pub struct RecallOptions {
    top_k: usize = 8,
    kind_filter: MemoryKind? = null,
    actor_filter: string = "",
    tag_filter: string = "",
    weights: MemoryScoreWeights = MemoryScoreWeights{},
    now_ms: i64 = 0,
    update_access_stats: bool = true,
    include_superseded: bool = false,
}

pub struct ConsolidationOptions {
    lexical_overlap_threshold: f64 = 0.85,
    embedding_cosine_threshold: f64 = 0.94,
    boost_importance_delta: f64 = 0.08,
}

pub struct ConsolidationReport {
    scanned_count: usize = 0,
    merged_count: usize = 0,
    exact_duplicates_removed: usize = 0,
    near_duplicates_merged: usize = 0,
    remaining_active_count: usize = 0,
}

pub struct EpisodicMemoryStore {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(MemoryItem) = std.ArrayListUnmanaged(MemoryItem).empty,

    pub static fn init(allocator: std.mem.Allocator): EpisodicMemoryStore {
        return EpisodicMemoryStore{ allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.items.items[i].deinit(_.allocator); i += 1; }
        _.items.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.items.items[i].deinit(_.allocator); i += 1; }
        _.items.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        for (it of _.items.items) {
            if (it.superseded_by.len == 0) n += 1;
        }
        return n;
    }

    pub fn add(*_, item: MemoryItem): !void {
        let cloned = try item.clone(_.allocator);
        errdefer cloned.deinit(_.allocator);
        if (cloned.created_at_ms == 0) cloned.created_at_ms = currentTimeMs();
        if (cloned.last_accessed_ms == 0) cloned.last_accessed_ms = cloned.created_at_ms;
        if (cloned.content_hash == 0) cloned.content_hash = fnv1aHash64(cloned.content);

        // Upsert by id if already present
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (strEq(_.items.items[i].id, cloned.id)) {
                _.items.items[i].deinit(_.allocator);
                _.items.items[i] = cloned;
                return;
            }
            i += 1;
        }
        try _.items.append(_.allocator, cloned);
    }

    pub fn get(id: string): MemoryItem? {
        for (it of _.items.items) {
            if (strEq(it.id, id)) return it;
        }
        return null;
    }

    pub fn remove(*_, id: string): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (strEq(_.items.items[i].id, id)) {
                _.items.items[i].deinit(_.allocator);
                * = _.items.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn recallTopK(
        *_,
        allocator: std.mem.Allocator,
        query_text: string,
        query_embedding: ([]const f64)?,
        opts: RecallOptions,
    ): ![]ScoredMemoryHit {
        if (_.items.items.len == 0 || opts.top_k == 0) {
            return try unsafe { allocator.alloc(ScoredMemoryHit, 0) };
        }
        let now = if (opts.now_ms > 0) opts.now_ms else currentTimeMs();

        let scored: std.ArrayListUnmanaged(ScoredMemoryHit) = std.ArrayListUnmanaged(ScoredMemoryHit).empty;
        defer scored.deinit(allocator);

        let i: usize = 0;
        while (i < _.items.items.len) {
            let it = _.items.items[i];
            i += 1;

            if (!opts.include_superseded && it.superseded_by.len > 0) continue;
            if (kf := opts.kind_filter) {
                if (it.kind != kf) continue;
            }
            if (opts.actor_filter.len > 0 && !strEq(it.actor_id, opts.actor_filter)) continue;
            if (opts.tag_filter.len > 0 && !it.hasTag(opts.tag_filter)) continue;

            let bd = try scoreMemoryItem(allocator, it, query_text, query_embedding, now, opts.weights);
            if (bd.total_score < opts.weights.min_score_threshold) continue;

            try scored.append(allocator, ScoredMemoryHit{
                id: it.id,
                index: i - 1,
                breakdown: bd,
            });
        }

        sortScoredHitsDesc(scored.items);
        let limit = if (opts.top_k < scored.items.len) opts.top_k else scored.items.len;
        let out = try unsafe { allocator.alloc(ScoredMemoryHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = scored.items[k];
            if (opts.update_access_stats) {
                _.items.items[out[k].index].markAccessed(now);
            }
            k += 1;
        }
        return out;
    }

    pub fn recallByTimeRange(
        allocator: std.mem.Allocator,
        start_ms: i64,
        end_ms: i64,
    ): ![]usize {
        let indices: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty;
        errdefer indices.deinit(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) {
            let ts = _.items.items[i].created_at_ms;
            if (ts >= start_ms && ts <= end_ms && _.items.items[i].superseded_by.len == 0) {
                try indices.append(allocator, i);
            }
            i += 1;
        }
        return try indices.toOwnedSlice(allocator);
    }

    pub fn pruneLowScore(*_, now_ms: i64, min_recency_x_importance: f64): usize {
        let now = if (now_ms > 0) now_ms else currentTimeMs();
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            let it = _.items.items[i];
            if (it.pinned) { i += 1; continue; }
            let ref_t = if (it.last_accessed_ms > 0) it.last_accessed_ms else it.created_at_ms;
            let age = if (now > ref_t) now - ref_t else 0;
            let rec = exponentialRecencyDecay(age, 48.0);
            if (rec * it.importance < min_recency_x_importance) {
                _.items.items[i].deinit(_.allocator);
                * = _.items.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }

    pub fn consolidateDuplicates(*_, opts: ConsolidationOptions): !ConsolidationReport {
        let scanned = _.items.items.len;
        let exact_removed: usize = 0;
        let near_merged: usize = 0;

        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].superseded_by.len > 0) { i += 1; continue; }
            let j = i + 1;
            while (j < _.items.items.len) {
                if (_.items.items[j].superseded_by.len > 0) { j += 1; continue; }
                let same_kind = _.items.items[i].kind == _.items.items[j].kind;
                if (!same_kind) { j += 1; continue; }

                let is_exact = _.items.items[i].content_hash == _.items.items[j].content_hash &&
                    strEq(_.items.items[i].content, _.items.items[j].content);
                let is_near = false;

                if (!is_exact) {
                    if (_.items.items[i].embedding.len > 0 && _.items.items[i].embedding.len == _.items.items[j].embedding.len) {
                        let cos = cosineSimilarity(_.items.items[i].embedding, _.items.items[j].embedding) catch 0.0;
                        if (cos >= opts.embedding_cosine_threshold) is_near = true;
                    } else {
                        let lex = try lexicalMemoryRelevance(_.allocator, _.items.items[i].content, _.items.items[j].content);
                        let lex_rev = try lexicalMemoryRelevance(_.allocator, _.items.items[j].content, _.items.items[i].content);
                        if ((lex + lex_rev) * 0.5 >= opts.lexical_overlap_threshold) is_near = true;
                    }
                }

                if (is_exact || is_near) {
                    // Merge j into i: keep higher importance + boost, sum access counts, latest timestamp
                    let merged_imp = if (_.items.items[j].importance > _.items.items[i].importance)
                        _.items.items[j].importance
                    else
                        _.items.items[i].importance;
                    _.items.items[i].importance = clampUnit(merged_imp + opts.boost_importance_delta);
                    _.items.items[i].access_count += _.items.items[j].access_count;
                    if (_.items.items[j].last_accessed_ms > _.items.items[i].last_accessed_ms) {
                        _.items.items[i].last_accessed_ms = _.items.items[j].last_accessed_ms;
                    }
                    if (_.items.items[j].pinned) _.items.items[i].pinned = true;

                    _.items.items[j].deinit(_.allocator);
                    * = _.items.orderedRemove(j);
                    if (is_exact) exact_removed += 1 else near_merged += 1;
                    continue;
                }
                j += 1;
            }
            i += 1;
        }

        return ConsolidationReport{
            scanned_count: scanned,
            merged_count: exact_removed + near_merged,
            exact_duplicates_removed: exact_removed,
            near_duplicates_merged: near_merged,
            remaining_active_count: _.activeCount(),
        };
    }
}

// ============================================================================
// Semantic Fact Store (Structured Key-Value Facts with Versioning & Confidence)
// ============================================================================

pub struct SemanticFact {
    fact_id: string,
    category: string,
    key: string,
    value: string,
    confidence: f64 = 1.0,
    source_memory_id: string = "",
    updated_at_ms: i64 = 0,
    version: u32 = 1,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.fact_id.len > 0) unsafe { allocator.free(_.fact_id); }
        if (_.category.len > 0) unsafe { allocator.free(_.category); }
        if (_.key.len > 0) unsafe { allocator.free(_.key); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
        if (_.source_memory_id.len > 0) unsafe { allocator.free(_.source_memory_id); }
    }

    pub fn clone(allocator: std.mem.Allocator): !SemanticFact {
        return SemanticFact{
            fact_id: try unsafe { allocator.dupe(u8, _.fact_id) },
            category: try unsafe { allocator.dupe(u8, _.category) },
            key: try unsafe { allocator.dupe(u8, _.key) },
            value: try unsafe { allocator.dupe(u8, _.value) },
            confidence: _.confidence,
            source_memory_id: if (_.source_memory_id.len > 0) try unsafe { allocator.dupe(u8, _.source_memory_id) } else "",
            updated_at_ms: _.updated_at_ms,
            version: _.version,
        };
    }
}

pub struct SemanticFactStore {
    allocator: std.mem.Allocator,
    facts: std.ArrayListUnmanaged(SemanticFact) = std.ArrayListUnmanaged(SemanticFact).empty,

    pub static fn init(allocator: std.mem.Allocator): SemanticFactStore {
        return SemanticFactStore{ allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.facts.items.len) { _.facts.items[i].deinit(_.allocator); i += 1; }
        _.facts.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.facts.items.len) { _.facts.items[i].deinit(_.allocator); i += 1; }
        _.facts.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.facts.items.len;
    }

    pub fn upsertFact(
        *_,
        category: string,
        key: string,
        value: string,
        confidence: f64,
        source_memory_id: string,
    ): !u32 {
        let now = currentTimeMs();
        let conf = clampUnit(confidence);

        let i: usize = 0;
        while (i < _.facts.items.len) {
            if (eqlIgnoreCase(_.facts.items[i].category, category) && eqlIgnoreCase(_.facts.items[i].key, key)) {
                let next_ver = _.facts.items[i].version + 1;
                if (_.facts.items[i].value.len > 0) unsafe { _.allocator.free(_.facts.items[i].value); }
                _.facts.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                _.facts.items[i].confidence = conf;
                if (_.facts.items[i].source_memory_id.len > 0) unsafe { _.allocator.free(_.facts.items[i].source_memory_id); }
                _.facts.items[i].source_memory_id = if (source_memory_id.len > 0) try unsafe { _.allocator.dupe(u8, source_memory_id) } else "";
                _.facts.items[i].updated_at_ms = now;
                _.facts.items[i].version = next_ver;
                return next_ver;
            }
            i += 1;
        }

        let fid = try std.fmt.allocPrint(_.allocator, "fact:{s}:{s}", .{ category, key });
        errdefer { unsafe { _.allocator.free(fid); } }
        try _.facts.append(_.allocator, SemanticFact{
            fact_id: fid,
            category: try unsafe { _.allocator.dupe(u8, category) },
            key: try unsafe { _.allocator.dupe(u8, key) },
            value: try unsafe { _.allocator.dupe(u8, value) },
            confidence: conf,
            source_memory_id: if (source_memory_id.len > 0) try unsafe { _.allocator.dupe(u8, source_memory_id) } else "",
            updated_at_ms: now,
            version: 1,
        });
        return 1;
    }

    pub fn getFact(category: string, key: string): SemanticFact? {
        for (f of _.facts.items) {
            if (eqlIgnoreCase(f.category, category) && eqlIgnoreCase(f.key, key)) return f;
        }
        return null;
    }

    pub fn removeFact(*_, category: string, key: string): bool {
        let i: usize = 0;
        while (i < _.facts.items.len) {
            if (eqlIgnoreCase(_.facts.items[i].category, category) && eqlIgnoreCase(_.facts.items[i].key, key)) {
                _.facts.items[i].deinit(_.allocator);
                * = _.facts.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn listByCategory(allocator: std.mem.Allocator, category: string): ![]SemanticFact {
        let out: std.ArrayListUnmanaged(SemanticFact) = std.ArrayListUnmanaged(SemanticFact).empty;
        errdefer out.deinit(allocator);
        for (f of _.facts.items) {
            if (eqlIgnoreCase(f.category, category)) try out.append(allocator, f);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn searchFacts(allocator: std.mem.Allocator, needle: string): ![]SemanticFact {
        let out: std.ArrayListUnmanaged(SemanticFact) = std.ArrayListUnmanaged(SemanticFact).empty;
        errdefer out.deinit(allocator);
        for (f of _.facts.items) {
            if (containsStr(f.key, needle) || containsStr(f.value, needle) || containsStr(f.category, needle)) {
                try out.append(allocator, f);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn pruneLowConfidence(*_, min_confidence: f64): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.facts.items.len) {
            if (_.facts.items[i].confidence < min_confidence) {
                _.facts.items[i].deinit(_.allocator);
                * = _.facts.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }
}

// ============================================================================
// Knowledge Graph Triple Store (BFS Neighborhood Traversal & Shortest Path)
// ============================================================================

pub struct KnowledgeGraphTriple {
    subject: string,
    predicate: string,
    object: string,
    confidence: f64 = 1.0,
    timestamp_ms: i64 = 0,
    source_id: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.subject.len > 0) unsafe { allocator.free(_.subject); }
        if (_.predicate.len > 0) unsafe { allocator.free(_.predicate); }
        if (_.object.len > 0) unsafe { allocator.free(_.object); }
        if (_.source_id.len > 0) unsafe { allocator.free(_.source_id); }
    }

    pub fn clone(allocator: std.mem.Allocator): !KnowledgeGraphTriple {
        return KnowledgeGraphTriple{
            subject: try unsafe { allocator.dupe(u8, _.subject) },
            predicate: try unsafe { allocator.dupe(u8, _.predicate) },
            object: try unsafe { allocator.dupe(u8, _.object) },
            confidence: _.confidence,
            timestamp_ms: _.timestamp_ms,
            source_id: if (_.source_id.len > 0) try unsafe { allocator.dupe(u8, _.source_id) } else "",
        };
    }
}

pub struct GraphNeighborNode {
    entity: string,
    depth: usize,
    via_predicate: string,
    from_entity: string,
    confidence: f64,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.entity.len > 0) unsafe { allocator.free(_.entity); }
        if (_.via_predicate.len > 0) unsafe { allocator.free(_.via_predicate); }
        if (_.from_entity.len > 0) unsafe { allocator.free(_.from_entity); }
    }
}

pub struct GraphPathResult {
    allocator: std.mem.Allocator,
    found: bool = false,
    hops: usize = 0,
    entities: []string = [],
    predicates: []string = [],
    min_confidence: f64 = 0.0,

    pub fn deinit(*_) {
        for (e of _.entities) unsafe { _.allocator.free(e); }
        if (_.entities.len > 0) unsafe { _.allocator.free(_.entities); }
        for (p of _.predicates) unsafe { _.allocator.free(p); }
        if (_.predicates.len > 0) unsafe { _.allocator.free(_.predicates); }
    }
}

struct BfsQueueEntry {
    entity: string,
    depth: usize,
    parent_idx: usize?,
    via_predicate: string,
    confidence: f64,
}

pub struct KnowledgeGraphStore {
    allocator: std.mem.Allocator,
    triples: std.ArrayListUnmanaged(KnowledgeGraphTriple) = std.ArrayListUnmanaged(KnowledgeGraphTriple).empty,

    pub static fn init(allocator: std.mem.Allocator): KnowledgeGraphStore {
        return KnowledgeGraphStore{ allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.triples.items.len) { _.triples.items[i].deinit(_.allocator); i += 1; }
        _.triples.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.triples.items.len) { _.triples.items[i].deinit(_.allocator); i += 1; }
        _.triples.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.triples.items.len;
    }

    pub fn addTriple(
        *_,
        subject: string,
        predicate: string,
        object: string,
        confidence: f64,
        timestamp_ms: i64,
    ): !void {
        let ts = if (timestamp_ms > 0) timestamp_ms else currentTimeMs();
        let conf = clampUnit(confidence);

        // Update existing matching (s, p, o) if present
        let i: usize = 0;
        while (i < _.triples.items.len) {
            if (eqlIgnoreCase(_.triples.items[i].subject, subject) &&
                eqlIgnoreCase(_.triples.items[i].predicate, predicate) &&
                eqlIgnoreCase(_.triples.items[i].object, object))
            {
                if (conf > _.triples.items[i].confidence) _.triples.items[i].confidence = conf;
                if (ts > _.triples.items[i].timestamp_ms) _.triples.items[i].timestamp_ms = ts;
                return;
            }
            i += 1;
        }

        try _.triples.append(_.allocator, KnowledgeGraphTriple{
            subject: try unsafe { _.allocator.dupe(u8, trimWhitespace(subject)) },
            predicate: try unsafe { _.allocator.dupe(u8, trimWhitespace(predicate)) },
            object: try unsafe { _.allocator.dupe(u8, trimWhitespace(object)) },
            confidence: conf,
            timestamp_ms: ts,
        });
    }

    pub fn removeTriple(*_, subject: string, predicate: string, object: string): bool {
        let i: usize = 0;
        while (i < _.triples.items.len) {
            if (eqlIgnoreCase(_.triples.items[i].subject, subject) &&
                eqlIgnoreCase(_.triples.items[i].predicate, predicate) &&
                eqlIgnoreCase(_.triples.items[i].object, object))
            {
                _.triples.items[i].deinit(_.allocator);
                * = _.triples.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn findBySubject(allocator: std.mem.Allocator, subject: string): ![]KnowledgeGraphTriple {
        let out: std.ArrayListUnmanaged(KnowledgeGraphTriple) = std.ArrayListUnmanaged(KnowledgeGraphTriple).empty;
        errdefer out.deinit(allocator);
        for (t of _.triples.items) {
            if (eqlIgnoreCase(t.subject, subject)) try out.append(allocator, t);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn findByObject(allocator: std.mem.Allocator, object: string): ![]KnowledgeGraphTriple {
        let out: std.ArrayListUnmanaged(KnowledgeGraphTriple) = std.ArrayListUnmanaged(KnowledgeGraphTriple).empty;
        errdefer out.deinit(allocator);
        for (t of _.triples.items) {
            if (eqlIgnoreCase(t.object, object)) try out.append(allocator, t);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn findByPredicate(allocator: std.mem.Allocator, predicate: string): ![]KnowledgeGraphTriple {
        let out: std.ArrayListUnmanaged(KnowledgeGraphTriple) = std.ArrayListUnmanaged(KnowledgeGraphTriple).empty;
        errdefer out.deinit(allocator);
        for (t of _.triples.items) {
            if (eqlIgnoreCase(t.predicate, predicate)) try out.append(allocator, t);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn bfsNeighborhood(
        allocator: std.mem.Allocator,
        start_entity: string,
        max_depth: usize,
        min_confidence: f64,
        undirected: bool,
    ): ![]GraphNeighborNode {
        let result: std.ArrayListUnmanaged(GraphNeighborNode) = std.ArrayListUnmanaged(GraphNeighborNode).empty;
        errdefer {
            let k: usize = 0;
            while (k < result.items.len) { result.items[k].deinit(allocator); k += 1; }
            result.deinit(allocator);
        }
        if (max_depth == 0 || start_entity.len == 0) return try result.toOwnedSlice(allocator);

        let queue: std.ArrayListUnmanaged(BfsQueueEntry) = std.ArrayListUnmanaged(BfsQueueEntry).empty;
        defer queue.deinit(allocator);

        let visited: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
        defer visited.deinit(allocator);

        try queue.append(allocator, BfsQueueEntry{
            entity: start_entity,
            depth: 0,
            parent_idx: null,
            via_predicate: "",
            confidence: 1.0,
        });
        try visited.append(allocator, start_entity);

        let head: usize = 0;
        while (head < queue.items.len) {
            let cur = queue.items[head];
            head += 1;
            if (cur.depth >= max_depth) continue;

            for (tr of _.triples.items) {
                if (tr.confidence < min_confidence) continue;

                let next_entity: string? = null;
                if (eqlIgnoreCase(tr.subject, cur.entity)) {
                    next_entity = tr.object;
                } else if (undirected && eqlIgnoreCase(tr.object, cur.entity)) {
                    next_entity = tr.subject;
                }

                if (ne := next_entity) {
                    if (containsEntityIgnoreCase(visited.items, ne)) continue;
                    try visited.append(allocator, ne);
                    try queue.append(allocator, BfsQueueEntry{
                        entity: ne,
                        depth: cur.depth + 1,
                        parent_idx: head - 1,
                        via_predicate: tr.predicate,
                        confidence: tr.confidence,
                    });
                    try result.append(allocator, GraphNeighborNode{
                        entity: try unsafe { allocator.dupe(u8, ne) },
                        depth: cur.depth + 1,
                        via_predicate: try unsafe { allocator.dupe(u8, tr.predicate) },
                        from_entity: try unsafe { allocator.dupe(u8, cur.entity) },
                        confidence: tr.confidence,
                    });
                }
            }
        }
        return try result.toOwnedSlice(allocator);
    }

    pub fn findShortestPath(
        allocator: std.mem.Allocator,
        start_entity: string,
        target_entity: string,
        max_depth: usize,
        min_confidence: f64,
        undirected: bool,
    ): !GraphPathResult {
        if (eqlIgnoreCase(start_entity, target_entity)) {
            let ents = try unsafe { allocator.alloc(string, 1) };
            ents[0] = try unsafe { allocator.dupe(u8, start_entity) };
            return GraphPathResult{
                allocator: allocator,
                found: true,
                hops: 0,
                entities: ents,
                predicates: try unsafe { allocator.alloc(string, 0) },
                min_confidence: 1.0,
            };
        }

        let queue: std.ArrayListUnmanaged(BfsQueueEntry) = std.ArrayListUnmanaged(BfsQueueEntry).empty;
        defer queue.deinit(allocator);
        let visited: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
        defer visited.deinit(allocator);

        try queue.append(allocator, BfsQueueEntry{
            entity: start_entity,
            depth: 0,
            parent_idx: null,
            via_predicate: "",
            confidence: 1.0,
        });
        try visited.append(allocator, start_entity);

        let found_idx: usize? = null;
        let head: usize = 0;
        while (head < queue.items.len) {
            let cur_idx = head;
            let cur = queue.items[cur_idx];
            head += 1;
            if (cur.depth >= max_depth) continue;

            for (tr of _.triples.items) {
                if (tr.confidence < min_confidence) continue;
                let next_entity: string? = null;
                if (eqlIgnoreCase(tr.subject, cur.entity)) next_entity = tr.object
                else if (undirected && eqlIgnoreCase(tr.object, cur.entity)) next_entity = tr.subject;

                if (ne := next_entity) {
                    if (containsEntityIgnoreCase(visited.items, ne)) continue;
                    try visited.append(allocator, ne);
                    try queue.append(allocator, BfsQueueEntry{
                        entity: ne,
                        depth: cur.depth + 1,
                        parent_idx: cur_idx,
                        via_predicate: tr.predicate,
                        confidence: tr.confidence,
                    });
                    if (eqlIgnoreCase(ne, target_entity)) {
                        found_idx = queue.items.len - 1;
                        break;
                    }
                }
            }
            if (found_idx != null) break;
        }

        let goal_idx = found_idx orelse {
            return GraphPathResult{ allocator: allocator, found: false };
        };

        // Reconstruct path from goal_idx back to root
        let rev_ents: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
        defer rev_ents.deinit(allocator);
        let rev_preds: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
        defer rev_preds.deinit(allocator);

        let min_conf: f64 = 1.0;
        let trace_opt: usize? = goal_idx;
        while (idx := trace_opt) {
            let node = queue.items[idx];
            try rev_ents.append(allocator, node.entity);
            if (node.parent_idx != null) {
                try rev_preds.append(allocator, node.via_predicate);
                if (node.confidence < min_conf) min_conf = node.confidence;
            }
            trace_opt = node.parent_idx;
        }

        let ents = try unsafe { allocator.alloc(string, rev_ents.items.len) };
        let ei: usize = 0;
        while (ei < rev_ents.items.len) {
            ents[ei] = try unsafe { allocator.dupe(u8, rev_ents.items[rev_ents.items.len - 1 - ei]) };
            ei += 1;
        }

        let preds = try unsafe { allocator.alloc(string, rev_preds.items.len) };
        let pi: usize = 0;
        while (pi < rev_preds.items.len) {
            preds[pi] = try unsafe { allocator.dupe(u8, rev_preds.items[rev_preds.items.len - 1 - pi]) };
            pi += 1;
        }

        return GraphPathResult{
            allocator: allocator,
            found: true,
            hops: preds.len,
            entities: ents,
            predicates: preds,
            min_confidence: min_conf,
        };
    }

    pub fn collectUniqueEntities(allocator: std.mem.Allocator): ![]string {
        let out: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
        errdefer {
            for (s of out.items) unsafe { allocator.free(s); }
            out.deinit(allocator);
        }
        for (tr of _.triples.items) {
            if (!containsEntityIgnoreCase(out.items, tr.subject)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, tr.subject) });
            }
            if (!containsEntityIgnoreCase(out.items, tr.object)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, tr.object) });
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn containsEntityIgnoreCase(list: []const string, target: string): bool {
    for (item of list) {
        if (eqlIgnoreCase(item, target)) return true;
    }
    return false;
}

// ============================================================================
// JSON Export / Import (serializeMemoryStoreJson & deserializeMemoryStoreJson)
// ============================================================================

pub fn serializeMemoryStoreJson(
    allocator: std.mem.Allocator,
    episodic: EpisodicMemoryStore,
    facts: SemanticFactStore,
    kg: KnowledgeGraphStore,
): !string {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"version\":1,\"episodic\":[");
    let ei: usize = 0;
    while (ei < episodic.items.items.len) {
        if (ei > 0) try out.append(allocator, ',');
        try appendMemoryItemJson(allocator, &out, episodic.items.items[ei]);
        ei += 1;
    }

    try out.appendSlice(allocator, "],\"facts\":[");
    let fi: usize = 0;
    while (fi < facts.facts.items.len) {
        if (fi > 0) try out.append(allocator, ',');
        try appendSemanticFactJson(allocator, &out, facts.facts.items[fi]);
        fi += 1;
    }

    try out.appendSlice(allocator, "],\"triples\":[");
    let ti: usize = 0;
    while (ti < kg.triples.items.len) {
        if (ti > 0) try out.append(allocator, ',');
        try appendTripleJson(allocator, &out, kg.triples.items[ti]);
        ti += 1;
    }

    try out.appendSlice(allocator, "]}");
    return try out.toOwnedSlice(allocator);
}

fn appendMemoryItemJson(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    item: MemoryItem,
): !void {
    try out.appendSlice(allocator, "{\"id\":\"");
    try appendEscapedJsonString(allocator, out, item.id);
    try out.appendSlice(allocator, "\",\"kind\":\"");
    try out.appendSlice(allocator, memoryKindName(item.kind));
    try out.appendSlice(allocator, "\",\"content\":\"");
    try appendEscapedJsonString(allocator, out, item.content);
    try out.appendSlice(allocator, "\",\"actor_id\":\"");
    try appendEscapedJsonString(allocator, out, item.actor_id);
    try out.appendSlice(allocator, "\",\"session_id\":\"");
    try appendEscapedJsonString(allocator, out, item.session_id);
    try out.appendSlice(allocator, "\",\"tags\":[");
    let ti: usize = 0;
    while (ti < item.tags.len) {
        if (ti > 0) try out.append(allocator, ',');
        try out.append(allocator, '"');
        try appendEscapedJsonString(allocator, out, item.tags[ti]);
        try out.append(allocator, '"');
        ti += 1;
    }
    try out.appendSlice(allocator, "],\"embedding\":[");
    let vi: usize = 0;
    while (vi < item.embedding.len) {
        if (vi > 0) try out.append(allocator, ',');
        let ns = try std.fmt.allocPrint(allocator, "{d:.6}", .{item.embedding[vi]});
        defer { unsafe { allocator.free(ns); } }
        try out.appendSlice(allocator, ns);
        vi += 1;
    }
    let meta = try std.fmt.allocPrint(
        allocator,
        "],\"importance\":{d:.4},\"created_at_ms\":{d},\"last_accessed_ms\":{d},\"access_count\":{d},\"pinned\":{s}}}",
        .{
            item.importance,
            item.created_at_ms,
            item.last_accessed_ms,
            item.access_count,
            if (item.pinned) "true" else "false",
        },
    );
    defer { unsafe { allocator.free(meta); } }
    try out.appendSlice(allocator, meta);
}

fn appendSemanticFactJson(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    fact: SemanticFact,
): !void {
    try out.appendSlice(allocator, "{\"category\":\"");
    try appendEscapedJsonString(allocator, out, fact.category);
    try out.appendSlice(allocator, "\",\"key\":\"");
    try appendEscapedJsonString(allocator, out, fact.key);
    try out.appendSlice(allocator, "\",\"value\":\"");
    try appendEscapedJsonString(allocator, out, fact.value);
    try out.appendSlice(allocator, "\",\"source_memory_id\":\"");
    try appendEscapedJsonString(allocator, out, fact.source_memory_id);
    let tail = try std.fmt.allocPrint(
        allocator,
        "\",\"confidence\":{d:.4},\"updated_at_ms\":{d},\"version\":{d}}}",
        .{ fact.confidence, fact.updated_at_ms, fact.version },
    );
    defer { unsafe { allocator.free(tail); } }
    try out.appendSlice(allocator, tail);
}

fn appendTripleJson(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    tr: KnowledgeGraphTriple,
): !void {
    try out.appendSlice(allocator, "{\"subject\":\"");
    try appendEscapedJsonString(allocator, out, tr.subject);
    try out.appendSlice(allocator, "\",\"predicate\":\"");
    try appendEscapedJsonString(allocator, out, tr.predicate);
    try out.appendSlice(allocator, "\",\"object\":\"");
    try appendEscapedJsonString(allocator, out, tr.object);
    let tail = try std.fmt.allocPrint(
        allocator,
        "\",\"confidence\":{d:.4},\"timestamp_ms\":{d}}}",
        .{ tr.confidence, tr.timestamp_ms },
    );
    defer { unsafe { allocator.free(tail); } }
    try out.appendSlice(allocator, tail);
}

pub struct MemoryImportStats {
    episodic_imported: usize = 0,
    facts_imported: usize = 0,
    triples_imported: usize = 0,
}

pub fn deserializeMemoryStoreJson(
    allocator: std.mem.Allocator,
    json_text: string,
    episodic: *EpisodicMemoryStore,
    facts: *SemanticFactStore,
    kg: *KnowledgeGraphStore,
): !MemoryImportStats {
    let root = try parseJson(allocator, json_text);
    let stats = MemoryImportStats{};

    if (ep_val := root.getField("episodic")) {
        if (arr := ep_val.asArray()) {
            for (entry of arr) {
                let id_s = getJsonStringField(entry, "id") orelse continue;
                let content_s = getJsonStringField(entry, "content") orelse "";
                let kind_s = getJsonStringField(entry, "kind") orelse "observation";
                let actor_s = getJsonStringField(entry, "actor_id") orelse "";
                let session_s = getJsonStringField(entry, "session_id") orelse "";
                let imp = getJsonFloatField(entry, "importance") orelse 0.5;
                let created = getJsonIntField(entry, "created_at_ms") orelse currentTimeMs();
                let accessed = getJsonIntField(entry, "last_accessed_ms") orelse created;
                let acc_cnt_i = getJsonIntField(entry, "access_count") orelse 1;
                let acc_cnt: u64 = if (acc_cnt_i > 0) @intCast(acc_cnt_i) else 1;
                let pinned = getJsonBoolField(entry, "pinned") orelse false;

                let tags_list: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
                defer tags_list.deinit(allocator);
                if (t_val := entry.getField("tags")) {
                    if (t_arr := t_val.asArray()) {
                        for (te of t_arr) {
                            if (ts := te.asString()) try tags_list.append(allocator, ts);
                        }
                    }
                }

                let emb_list: std.ArrayListUnmanaged(f64) = std.ArrayListUnmanaged(f64).empty;
                defer emb_list.deinit(allocator);
                if (e_val := entry.getField("embedding")) {
                    if (e_arr := e_val.asArray()) {
                        for (ee of e_arr) {
                            if (ef := ee.asFloat()) try emb_list.append(allocator, ef);
                        }
                    }
                }

                try episodic.add(MemoryItem{
                    id: id_s,
                    kind: parseMemoryKind(kind_s),
                    content: content_s,
                    actor_id: actor_s,
                    session_id: session_s,
                    tags: tags_list.items,
                    embedding: emb_list.items,
                    importance: imp,
                    created_at_ms: created,
                    last_accessed_ms: accessed,
                    access_count: acc_cnt,
                    pinned: pinned,
                });
                stats.episodic_imported += 1;
            }
        }
    }

    if (f_val := root.getField("facts")) {
        if (arr := f_val.asArray()) {
            for (entry of arr) {
                let cat = getJsonStringField(entry, "category") orelse continue;
                let k = getJsonStringField(entry, "key") orelse continue;
                let v = getJsonStringField(entry, "value") orelse "";
                let conf = getJsonFloatField(entry, "confidence") orelse 1.0;
                let src = getJsonStringField(entry, "source_memory_id") orelse "";
                * = try facts.upsertFact(cat, k, v, conf, src);
                stats.facts_imported += 1;
            }
        }
    }

    if (t_val := root.getField("triples")) {
        if (arr := t_val.asArray()) {
            for (entry of arr) {
                let s = getJsonStringField(entry, "subject") orelse continue;
                let p = getJsonStringField(entry, "predicate") orelse continue;
                let o = getJsonStringField(entry, "object") orelse continue;
                let conf = getJsonFloatField(entry, "confidence") orelse 1.0;
                let ts = getJsonIntField(entry, "timestamp_ms") orelse currentTimeMs();
                try kg.addTriple(s, p, o, conf, ts);
                stats.triples_imported += 1;
            }
        }
    }

    return stats;
}

fn getJsonStringField(obj: JSONValue, key: string): string? {
    if (v := obj.getField(key)) return v.asString();
    return null;
}

fn getJsonFloatField(obj: JSONValue, key: string): f64? {
    if (v := obj.getField(key)) return v.asFloat();
    return null;
}

fn getJsonIntField(obj: JSONValue, key: string): i64? {
    if (v := obj.getField(key)) {
        if (iv := v.asInt()) return iv;
        if (fv := v.asFloat()) return @intFromFloat(fv);
    }
    return null;
}

fn getJsonBoolField(obj: JSONValue, key: string): bool? {
    if (v := obj.getField(key)) return v.asBool();
    return null;
}

// ============================================================================
// Unified Agent Memory Manager (Working + Episodic + Semantic + KG Facade)
// ============================================================================

pub struct AgentMemoryManager {
    allocator: std.mem.Allocator,
    working: WorkingMemory,
    episodic: EpisodicMemoryStore,
    facts: SemanticFactStore,
    graph: KnowledgeGraphStore,

    pub static fn init(allocator: std.mem.Allocator, working_cfg: WorkingMemoryConfig): AgentMemoryManager {
        return AgentMemoryManager{
            allocator: allocator,
            working: WorkingMemory.init(allocator, working_cfg),
            episodic: EpisodicMemoryStore.init(allocator),
            facts: SemanticFactStore.init(allocator),
            graph: KnowledgeGraphStore.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.working.deinit();
        _.episodic.deinit();
        _.facts.deinit();
        _.graph.deinit();
    }

    pub fn remember(*_, item: MemoryItem, promote_to_long_term: bool): !void {
        try _.working.push(item);
        if (promote_to_long_term) {
            try _.episodic.add(item);
        }
    }

    pub fn buildAgentMemoryContext(
        *_,
        allocator: std.mem.Allocator,
        query_text: string,
        query_embedding: ([]const f64)?,
        top_k_episodic: usize,
        entity_focus: string,
    ): !string {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        let wm_text = try _.working.renderPromptSection(allocator);
        defer { unsafe { allocator.free(wm_text); } }
        if (wm_text.len > 0) {
            try out.appendSlice(allocator, "### Working Memory\n");
            try out.appendSlice(allocator, wm_text);
            try out.appendSlice(allocator, "\n\n");
        }

        let hits = try _.episodic.recallTopK(allocator, query_text, query_embedding, RecallOptions{
            top_k: top_k_episodic,
        });
        defer { unsafe { allocator.free(hits); } }
        if (hits.len > 0) {
            try out.appendSlice(allocator, "### Relevant Long-Term Memories\n");
            for (h of hits) {
                let it = _.episodic.items.items[h.index];
                let line = try std.fmt.allocPrint(
                    allocator,
                    "- [{s} score={d:.2}] {s}\n",
                    .{ memoryKindName(it.kind), h.breakdown.total_score, it.content },
                );
                defer { unsafe { allocator.free(line); } }
                try out.appendSlice(allocator, line);
            }
            try out.append(allocator, '\n');
        }

        if (entity_focus.len > 0) {
            let neighbors = try _.graph.bfsNeighborhood(allocator, entity_focus, 2, 0.5, true);
            defer {
                let k: usize = 0;
                while (k < neighbors.len) { neighbors[k].deinit(allocator); k += 1; }
                unsafe { allocator.free(neighbors); }
            }
            if (neighbors.len > 0) {
                try out.appendSlice(allocator, "### Related Knowledge Graph Facts\n");
                for (nb of neighbors) {
                    let line = try std.fmt.allocPrint(
                        allocator,
                        "- {s} --[{s}]--> {s} (conf={d:.2})\n",
                        .{ nb.from_entity, nb.via_predicate, nb.entity, nb.confidence },
                    );
                    defer { unsafe { allocator.free(line); } }
                    try out.appendSlice(allocator, line);
                }
            }
        }

        return try out.toOwnedSlice(allocator);
    }

    pub fn exportJson(allocator: std.mem.Allocator): !string {
        return try serializeMemoryStoreJson(allocator, _.episodic, _.facts, _.graph);
    }

    pub fn importJson(*_, allocator: std.mem.Allocator, json_text: string): !MemoryImportStats {
        return try deserializeMemoryStoreJson(allocator, json_text, &_.episodic, &_.facts, &_.graph);
    }

    pub fn summary(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(
            allocator,
            "working={d} working_tokens={d} episodic={d} facts={d} triples={d}",
            .{
                _.working.count(),
                _.working.tokenCount(),
                _.episodic.count(),
                _.facts.count(),
                _.graph.count(),
            },
        );
    }
}
