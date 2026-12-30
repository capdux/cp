// Origin: Promoted from /data/dev/capchat/src/memory/scoped_memory.cp & CAPDUX_UNIVERSAL_AI_COPILOT_SPEC.md (MIT)
//
// @agent/memoryGraph/hypercube — Pure-CP, Zero-FFI Multi-Dimensional Memory Hypercube v2
// Axes: (User / Role / Org) × (Sys / Dom / App) × (Prj / Scene / Topic / Entity)
//
// Capabilities:
//   1. 8-Layer Orthogonal Coordinates (`ScopeLayer`, `HypercubeCoord`) + canonical URI parser/formatter
//   2. Zero-Trust RBAC Visibility (`priv` / `role` / `prj` / `org` / `pub`, `AccessContext`, `canRead`/`canWrite`)
//   3. Exact Reference / Bit-Tag / In-Memory FTS5+BM25 Retrieval + SQLite WAL/FTS5 DDL & Query Builders
//   4. 1-Hop Entity & Cross-App Knowledge Graph Traversal (`memory_edges`) with strict RBAC filtering
//   5. 8-Layer Skill Overlay Resolver (`SkillOverlayResolver` via `registerSkill`/`resolveSkills`)
//   6. Memory Inspector (`inspectMemories`, `pinMemory`, `forgetMemory`, layer stats, RBAC audit, JSON/Markdown export)
//   7. Tiered Compaction (`compactScope`, `compactStaleHot`) with `source_seq` provenance & `superseded_by` audit
//
// 100% Pure Safe CP Zero-FFI Strict-RAII: zero `unsafe`, zero `extern "c"`, zero raw allocators.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import {
    HypercubeError,
    RANK_SYS_PINNED_SAFETY,
    RANK_EXACT_ENTITY,
    RANK_GRAPH_1HOP_FLOOR,
    RANK_PINNED_BOOST,
    ScopeLayer,
    Visibility,
    MemoryTier,
    OverlayCascadeMode,
    HypercubeCoord,
    AccessContext,
    csvHasToken,
    canRead,
    canWrite,
    appendJsonStrField,
    appendJsonIntField,
    appendJsonBoolField,
    SkillOverlayInput,
    SkillResolution,
    SkillOverlayResolver,
} from "./hypercubeOverlay.cp";

export * from "./hypercubeOverlay.cp";

// ============================================================================
// 1. In-Memory FTS5 / BM25 Tokenizer & Query Parser (Zero-FFI Pure-CP)
// ============================================================================

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isTokenChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        if (asciiLower(haystack[i]) != asciiLower(prefix[i])) return false;
    }
    return true;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn countTokensInText(text: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !isTokenChar(text[i])) : (i += 1) {}
        if (i >= text.len) break;
        count += 1;
        while (i < text.len && isTokenChar(text[i])) : (i += 1) {}
    }
    return count;
}

fn countTermHitsInText(text: []const u8, term: []const u8, is_prefix: bool): usize {
    if (term.len == 0 || text.len == 0) return 0;
    let hits: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !isTokenChar(text[i])) : (i += 1) {}
        if (i >= text.len) break;
        const start = i;
        while (i < text.len && isTokenChar(text[i])) : (i += 1) {}
        const tok = text[start..i];
        if (is_prefix) {
            if (startsWithIgnoreCase(tok, term)) hits += 1;
        } else {
            if (eqlIgnoreCase(tok, term)) hits += 1;
        }
    }
    return hits;
}

fn textHasExactToken(text: []const u8, exact_ref: []const u8): bool {
    if (exact_ref.len == 0 || text.len == 0) return false;
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !isTokenChar(text[i])) : (i += 1) {}
        if (i >= text.len) break;
        const start = i;
        while (i < text.len && isTokenChar(text[i])) : (i += 1) {}
        if (std.mem.eql(u8, text[start..i], exact_ref)) return true;
    }
    return false;
}

struct FtsClause {
    term: []const u8,
    field_filter: u8, // 0=any, 1=entity, 2=subject, 3=object, 4=summary, 5=tag
    is_phrase: bool,
    is_prefix: bool,
    negated: bool,
}

fn parseFtsQueryClauses(query: []const u8, out_buf: *[16]FtsClause): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < query.len && count < 16) {
        while (i < query.len && (query[i] == ' ' || query[i] == '\t' || query[i] == '\n' || query[i] == '\r')) : (i += 1) {}
        if (i >= query.len) break;

        let negated = false;
        if (query[i] == '-') {
            negated = true;
            i += 1;
            if (i >= query.len) break;
        }

        if (query[i] == '"') {
            i += 1;
            const start = i;
            while (i < query.len && query[i] != '"') : (i += 1) {}
            const phrase = query[start..i];
            if (i < query.len && query[i] == '"') i += 1;
            if (phrase.len > 0) {
                out_buf[count] = FtsClause {
                    term: phrase,
                    field_filter: 0,
                    is_phrase: true,
                    is_prefix: false,
                    negated: negated,
                };
                count += 1;
            }
            continue;
        }

        const start = i;
        while (i < query.len && query[i] != ' ' && query[i] != '\t' && query[i] != '\n' && query[i] != '\r') : (i += 1) {}
        let tok = query[start..i];
        if (tok.len == 0 || eqlIgnoreCase(tok, "AND")) continue;

        let field_filter: u8 = 0;
        if (colon := std.mem.indexOfScalar(u8, tok, ':')) {
            const fname = tok[0..colon];
            const fval = tok[colon + 1 ..];
            if (fval.len > 0) {
                if (eqlIgnoreCase(fname, "ent") || eqlIgnoreCase(fname, "entity") || eqlIgnoreCase(fname, "entity_id")) {
                    field_filter = 1;
                    tok = fval;
                } else if (eqlIgnoreCase(fname, "subject") || eqlIgnoreCase(fname, "subj")) {
                    field_filter = 2;
                    tok = fval;
                } else if (eqlIgnoreCase(fname, "object") || eqlIgnoreCase(fname, "obj")) {
                    field_filter = 3;
                    tok = fval;
                } else if (eqlIgnoreCase(fname, "summary") || eqlIgnoreCase(fname, "sum")) {
                    field_filter = 4;
                    tok = fval;
                } else if (eqlIgnoreCase(fname, "tag") || eqlIgnoreCase(fname, "tags")) {
                    field_filter = 5;
                    tok = fval;
                }
            }
        }

        let is_prefix = false;
        if (tok.len > 1 && tok[tok.len - 1] == '*') {
            is_prefix = true;
            tok = tok[0 .. tok.len - 1];
        }
        if (tok.len > 0) {
            out_buf[count] = FtsClause {
                term: tok,
                field_filter: field_filter,
                is_phrase: false,
                is_prefix: is_prefix,
                negated: negated,
            };
            count += 1;
        }
    }
    return count;
}

// ============================================================================
// 2. Public Input & View Types
// ============================================================================

pub struct HypercubeMemoryInput {
    memory_id: []const u8 = "",
    layer: ScopeLayer,
    scope_key: []const u8,
    org_id: []const u8 = "self",
    owner_usr: []const u8 = "",
    vis: Visibility? = null,
    role_acl: []const u8 = "",
    entity_id: []const u8 = "",
    subject: []const u8 = "",
    predicate: []const u8 = "",
    object_val: []const u8 = "",
    summary: []const u8 = "",
    tags: []const u8 = "",
    tag_bits: u64 = 0,
    pinned: bool = false,
    confidence: i64 = 100,
    source_seq: i64 = 0,
    tier: MemoryTier = MemoryTier.Hot,
    supersede_id: []const u8 = "",
    now_ms: i64 = 0,
}

pub struct HypercubeEdgeInput {
    org_id: []const u8 = "self",
    prj_key: []const u8 = "",
    src_ent: []const u8,
    rel: []const u8,
    dst_ent: []const u8,
    weight: i64 = 100,
    created_at: i64 = 0,
}

pub struct RecallOptions {
    query: []const u8 = "",
    required_tag_bits: u64 = 0,
    any_tag_bits: u64 = 0,
    exact_tag: []const u8 = "",
    exact_ref: []const u8 = "",
    token_budget: i64 = 2000,
    max_results: usize = 64,
    include_1hop: bool = true,
}

pub struct InspectorOptions {
    layer_filter: ScopeLayer? = null,
    prj_key: []const u8 = "",
    entity_id: []const u8 = "",
    include_forgotten: bool = false,
    limit: usize = 100,
}

pub struct RecallItem {
    memory_id: OwnedBytes,
    layer: ScopeLayer,
    scope_key: OwnedBytes,
    org_id: OwnedBytes,
    vis: Visibility,
    entity_id: OwnedBytes,
    subject: OwnedBytes,
    predicate: OwnedBytes,
    object_val: OwnedBytes,
    summary: OwnedBytes,
    tags: OwnedBytes,
    tag_bits: u64,
    pinned: bool,
    confidence: i64,
    source_seq: i64,
    tier: MemoryTier,
    graph_1hop: bool,
    exact_ref_hit: bool,
    fts_score_bps: i64,
    rank_score: i64,

    pub fn deinit(*_) {
        _.memory_id.~init();
        _.scope_key.~init();
        _.org_id.~init();
        _.entity_id.~init();
        _.subject.~init();
        _.predicate.~init();
        _.object_val.~init();
        _.summary.~init();
        _.tags.~init();
    }
}

pub struct RecallResult {
    items: ManagedVec<RecallItem>,
    graph_hits: usize = 0,
    exact_ref_hits: usize = 0,
    blocked_by_rbac: usize = 0,
    used_tokens: i64 = 0,
    budget_tokens: i64 = 2000,
    truncated: bool = false,

    pub fn count(): usize {
        return _.items.len;
    }

    pub fn containsMemoryId(memory_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].memory_id.asSlice(), memory_id)) return true;
        }
        return false;
    }

    pub fn toJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("{\"ok\":true") catch return HypercubeError.OutOfMemory;
        appendJsonIntField(*out, "count", _.items.len as i64, true)?;
        appendJsonIntField(*out, "graph_hits", _.graph_hits as i64, true)?;
        appendJsonIntField(*out, "exact_ref_hits", _.exact_ref_hits as i64, true)?;
        appendJsonIntField(*out, "blocked_by_rbac", _.blocked_by_rbac as i64, true)?;
        appendJsonIntField(*out, "used_tokens", _.used_tokens, true)?;
        appendJsonIntField(*out, "budget_tokens", _.budget_tokens, true)?;
        appendJsonBoolField(*out, "truncated", _.truncated, true)?;
        out.appendSlice(",\"items\":[") catch return HypercubeError.OutOfMemory;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const it = &_.items.items[i];
            if (i > 0) out.appendByte(',') catch return HypercubeError.OutOfMemory;
            out.appendByte('{') catch return HypercubeError.OutOfMemory;
            appendJsonStrField(*out, "memory_id", it.memory_id.asSlice(), false)?;
            appendJsonStrField(*out, "layer", it.layer.layerName(), true)?;
            appendJsonStrField(*out, "scope_key", it.scope_key.asSlice(), true)?;
            appendJsonStrField(*out, "vis", it.vis.visName(), true)?;
            appendJsonStrField(*out, "entity", it.entity_id.asSlice(), true)?;
            appendJsonBoolField(*out, "graph_1hop", it.graph_1hop, true)?;
            appendJsonBoolField(*out, "exact_ref_hit", it.exact_ref_hit, true)?;
            appendJsonStrField(*out, "subject", it.subject.asSlice(), true)?;
            appendJsonStrField(*out, "predicate", it.predicate.asSlice(), true)?;
            appendJsonStrField(*out, "object_val", it.object_val.asSlice(), true)?;
            appendJsonStrField(*out, "summary", it.summary.asSlice(), true)?;
            appendJsonStrField(*out, "tags", it.tags.asSlice(), true)?;
            appendJsonBoolField(*out, "pinned", it.pinned, true)?;
            appendJsonIntField(*out, "confidence", it.confidence, true)?;
            appendJsonIntField(*out, "source_seq", it.source_seq, true)?;
            appendJsonStrField(*out, "tier", it.tier.tierName(), true)?;
            appendJsonIntField(*out, "fts_score_bps", it.fts_score_bps, true)?;
            appendJsonIntField(*out, "rank_score", it.rank_score, true)?;
            out.appendByte('}') catch return HypercubeError.OutOfMemory;
        }
        out.appendSlice("]}") catch return HypercubeError.OutOfMemory;
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items.items[i].deinit();
        }
        _.items.~init();
    }
}

pub struct OneHopNeighborEdge {
    src_ent: OwnedBytes,
    rel: OwnedBytes,
    dst_ent: OwnedBytes,
    neighbor_ent: OwnedBytes,
    prj_key: OwnedBytes,
    weight: i64,

    pub fn deinit(*_) {
        _.src_ent.~init();
        _.rel.~init();
        _.dst_ent.~init();
        _.neighbor_ent.~init();
        _.prj_key.~init();
    }
}

pub struct OneHopExpansion {
    edges: ManagedVec<OneHopNeighborEdge>,
    memories: ManagedVec<RecallItem>,
    blocked_by_rbac: usize = 0,

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.edges.len) : (i += 1) {
            _.edges.items[i].deinit();
        }
        _.edges.~init();
        let j: usize = 0;
        while (j < _.memories.len) : (j += 1) {
            _.memories.items[j].deinit();
        }
        _.memories.~init();
    }
}

pub struct LayerStat {
    layer: ScopeLayer,
    total: usize = 0,
    active: usize = 0,
    pinned: usize = 0,
    hot: usize = 0,
    warm: usize = 0,
    cold: usize = 0,
    superseded: usize = 0,
    forgotten: usize = 0,
    visible_to_caller: usize = 0,
    blocked_by_rbac: usize = 0,
}

pub struct InspectorSnapshot {
    layers: [8]LayerStat,
    total_memories: usize = 0,
    active_memories: usize = 0,
    visible_count: usize = 0,
    blocked_by_rbac_count: usize = 0,
    total_edges: usize = 0,
    total_skills: usize = 0,
    items: ManagedVec<RecallItem>,

    pub fn containsMemoryId(memory_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].memory_id.asSlice(), memory_id)) return true;
        }
        return false;
    }

    pub fn toJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("{\"ok\":true") catch return HypercubeError.OutOfMemory;
        appendJsonIntField(*out, "total_memories", _.total_memories as i64, true)?;
        appendJsonIntField(*out, "active_memories", _.active_memories as i64, true)?;
        appendJsonIntField(*out, "count", _.items.len as i64, true)?;
        appendJsonIntField(*out, "visible_count", _.visible_count as i64, true)?;
        appendJsonIntField(*out, "blocked_by_rbac_count", _.blocked_by_rbac_count as i64, true)?;
        appendJsonIntField(*out, "total_edges", _.total_edges as i64, true)?;
        appendJsonIntField(*out, "total_skills", _.total_skills as i64, true)?;
        out.appendSlice(",\"layers\":[") catch return HypercubeError.OutOfMemory;
        let li: usize = 0;
        while (li < 8) : (li += 1) {
            const st = _.layers[li];
            if (li > 0) out.appendByte(',') catch return HypercubeError.OutOfMemory;
            out.appendByte('{') catch return HypercubeError.OutOfMemory;
            appendJsonStrField(*out, "layer", st.layer.layerName(), false)?;
            appendJsonIntField(*out, "total", st.total as i64, true)?;
            appendJsonIntField(*out, "active", st.active as i64, true)?;
            appendJsonIntField(*out, "pinned", st.pinned as i64, true)?;
            appendJsonIntField(*out, "hot", st.hot as i64, true)?;
            appendJsonIntField(*out, "warm", st.warm as i64, true)?;
            appendJsonIntField(*out, "cold", st.cold as i64, true)?;
            appendJsonIntField(*out, "visible", st.visible_to_caller as i64, true)?;
            appendJsonIntField(*out, "blocked_by_rbac", st.blocked_by_rbac as i64, true)?;
            out.appendByte('}') catch return HypercubeError.OutOfMemory;
        }
        out.appendSlice("],\"items\":[") catch return HypercubeError.OutOfMemory;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const it = &_.items.items[i];
            if (i > 0) out.appendByte(',') catch return HypercubeError.OutOfMemory;
            out.appendByte('{') catch return HypercubeError.OutOfMemory;
            appendJsonStrField(*out, "memory_id", it.memory_id.asSlice(), false)?;
            appendJsonStrField(*out, "layer", it.layer.layerName(), true)?;
            appendJsonStrField(*out, "scope_key", it.scope_key.asSlice(), true)?;
            appendJsonStrField(*out, "vis", it.vis.visName(), true)?;
            appendJsonStrField(*out, "entity", it.entity_id.asSlice(), true)?;
            appendJsonStrField(*out, "summary", it.summary.asSlice(), true)?;
            appendJsonBoolField(*out, "pinned", it.pinned, true)?;
            appendJsonStrField(*out, "tier", it.tier.tierName(), true)?;
            out.appendByte('}') catch return HypercubeError.OutOfMemory;
        }
        out.appendSlice("]}") catch return HypercubeError.OutOfMemory;
        return out;
    }

    pub fn toMarkdownReport(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("# Memory Hypercube Inspector Report\n\n") catch return HypercubeError.OutOfMemory;
        out.appendFmt(
            "- Total memories: {d} (active: {d})\n- Visible to caller: {d}\n- Blocked by Zero-Trust RBAC: {d}\n- 1-Hop graph edges: {d}\n- Registered skills: {d}\n\n",
            .{ _.total_memories, _.active_memories, _.visible_count, _.blocked_by_rbac_count, _.total_edges, _.total_skills },
        ) catch return HypercubeError.OutOfMemory;
        out.appendSlice("| Layer | Total | Active | Pinned | Hot | Warm | Cold | Visible | RBAC Blocked |\n") catch return HypercubeError.OutOfMemory;
        out.appendSlice("| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n") catch return HypercubeError.OutOfMemory;
        let li: usize = 0;
        while (li < 8) : (li += 1) {
            const st = _.layers[li];
            out.appendFmt(
                "| {s} | {d} | {d} | {d} | {d} | {d} | {d} | {d} | {d} |\n",
                .{ st.layer.layerName(), st.total, st.active, st.pinned, st.hot, st.warm, st.cold, st.visible_to_caller, st.blocked_by_rbac },
            ) catch return HypercubeError.OutOfMemory;
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items.items[i].deinit();
        }
        _.items.~init();
    }
}

pub struct CompactionReport {
    compacted_count: usize,
    target_tier: MemoryTier,
    summary_memory_id: OwnedBytes,
    provenance_seq: i64,

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.summary_memory_id.~init();
    }
}

// ============================================================================
// 3. Internal Storage Records
// ============================================================================

struct MemoryNodeRecord {
    memory_id: OwnedBytes,
    layer: ScopeLayer,
    scope_key: OwnedBytes,
    org_id: OwnedBytes,
    owner_usr: OwnedBytes,
    vis: Visibility,
    role_acl: OwnedBytes,
    entity_id: OwnedBytes,
    subject: OwnedBytes,
    predicate: OwnedBytes,
    object_val: OwnedBytes,
    summary: OwnedBytes,
    tags: OwnedBytes,
    tag_bits: u64,
    pinned: bool,
    confidence: i64,
    source_seq: i64,
    superseded_by: OwnedBytes,
    tier: MemoryTier,
    created_at: i64,
    updated_at: i64,
    doc_token_count: usize,

    fn isActive(): bool {
        return _.superseded_by.len == 0;
    }

    fn isForgotten(): bool {
        return std.mem.eql(u8, _.superseded_by.asSlice(), "__forgotten__");
    }

    fn matchesExactRef(ref_str: []const u8): bool {
        if (ref_str.len == 0) return false;
        if (std.mem.eql(u8, _.entity_id.asSlice(), ref_str)) return true;
        if (csvHasToken(_.tags.asSlice(), ref_str)) return true;
        if (textHasExactToken(_.subject.asSlice(), ref_str)) return true;
        if (textHasExactToken(_.object_val.asSlice(), ref_str)) return true;
        if (textHasExactToken(_.summary.asSlice(), ref_str)) return true;
        return false;
    }

    fn countClauseHits(clause: FtsClause): usize {
        if (clause.is_phrase) {
            if (containsIgnoreCase(_.entity_id.asSlice(), clause.term)) return 1;
            if (containsIgnoreCase(_.subject.asSlice(), clause.term)) return 1;
            if (containsIgnoreCase(_.object_val.asSlice(), clause.term)) return 1;
            if (containsIgnoreCase(_.summary.asSlice(), clause.term)) return 1;
            if (containsIgnoreCase(_.tags.asSlice(), clause.term)) return 1;
            return 0;
        }
        return switch (clause.field_filter) {
            1 => countTermHitsInText(_.entity_id.asSlice(), clause.term, clause.is_prefix),
            2 => countTermHitsInText(_.subject.asSlice(), clause.term, clause.is_prefix),
            3 => countTermHitsInText(_.object_val.asSlice(), clause.term, clause.is_prefix),
            4 => countTermHitsInText(_.summary.asSlice(), clause.term, clause.is_prefix),
            5 => countTermHitsInText(_.tags.asSlice(), clause.term, clause.is_prefix),
            else => countTermHitsInText(_.entity_id.asSlice(), clause.term, clause.is_prefix) * 3 +
                countTermHitsInText(_.tags.asSlice(), clause.term, clause.is_prefix) * 2 +
                countTermHitsInText(_.subject.asSlice(), clause.term, clause.is_prefix) * 2 +
                countTermHitsInText(_.object_val.asSlice(), clause.term, clause.is_prefix) +
                countTermHitsInText(_.summary.asSlice(), clause.term, clause.is_prefix),
        };
    }

    fn deinit(*_) {
        _.memory_id.~init();
        _.scope_key.~init();
        _.org_id.~init();
        _.owner_usr.~init();
        _.role_acl.~init();
        _.entity_id.~init();
        _.subject.~init();
        _.predicate.~init();
        _.object_val.~init();
        _.summary.~init();
        _.tags.~init();
        _.superseded_by.~init();
    }
}

struct MemoryEdgeRecord {
    org_id: OwnedBytes,
    prj_key: OwnedBytes,
    src_ent: OwnedBytes,
    rel: OwnedBytes,
    dst_ent: OwnedBytes,
    weight: i64,
    created_at: i64,

    fn deinit(*_) {
        _.org_id.~init();
        _.prj_key.~init();
        _.src_ent.~init();
        _.rel.~init();
        _.dst_ent.~init();
    }
}

struct ScoredCandidate {
    node_idx: usize,
    rank_score: i64,
    fts_score_bps: i64,
    is_1hop: bool,
    exact_ref_hit: bool,
    confidence: i64,
    updated_at: i64,
}

// ============================================================================
// 4. HypercubeStore — Complete Pure-CP Multi-Dimensional Memory Engine
// ============================================================================

pub struct HypercubeStore {
    alloc: std.mem.Allocator,
    nodes: ManagedVec<MemoryNodeRecord>,
    edges: ManagedVec<MemoryEdgeRecord>,
    skill_resolver: SkillOverlayResolver,
    next_auto_id: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): HypercubeStore {
        return HypercubeStore {
            alloc: alloc,
            nodes: ManagedVec<MemoryNodeRecord>.init(alloc),
            edges: ManagedVec<MemoryEdgeRecord>.init(alloc),
            skill_resolver: SkillOverlayResolver.init(alloc),
            next_auto_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.nodes.len) : (i += 1) {
            _.nodes.items[i].deinit();
        }
        _.nodes.~init();
        let j: usize = 0;
        while (j < _.edges.len) : (j += 1) {
            _.edges.items[j].deinit();
        }
        _.edges.~init();
        _.skill_resolver.~init();
    }

    pub fn nodeCount(): usize {
        return _.nodes.len;
    }

    pub fn edgeCount(): usize {
        return _.edges.len;
    }

    pub fn skillCount(): usize {
        return _.skill_resolver.count();
    }

    fn findNodeIndex(memory_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.len) : (i += 1) {
            if (std.mem.eql(u8, _.nodes.items[i].memory_id.asSlice(), memory_id)) {
                return i;
            }
        }
        return null;
    }

    static fn cloneRecallItem(
        out_alloc: std.mem.Allocator,
        rec: *const MemoryNodeRecord,
        is_1hop: bool,
        exact_ref_hit: bool,
        fts_score_bps: i64,
        rank_score: i64,
    ): RecallItem! {
        let memory_id = OwnedBytes.fromSlice(out_alloc, rec.memory_id.asSlice()) catch return HypercubeError.OutOfMemory;
        let scope_key = OwnedBytes.fromSlice(out_alloc, rec.scope_key.asSlice()) catch return HypercubeError.OutOfMemory;
        let org_id = OwnedBytes.fromSlice(out_alloc, rec.org_id.asSlice()) catch return HypercubeError.OutOfMemory;
        let entity_id = OwnedBytes.fromSlice(out_alloc, rec.entity_id.asSlice()) catch return HypercubeError.OutOfMemory;
        let subject = OwnedBytes.fromSlice(out_alloc, rec.subject.asSlice()) catch return HypercubeError.OutOfMemory;
        let predicate = OwnedBytes.fromSlice(out_alloc, rec.predicate.asSlice()) catch return HypercubeError.OutOfMemory;
        let object_val = OwnedBytes.fromSlice(out_alloc, rec.object_val.asSlice()) catch return HypercubeError.OutOfMemory;
        let summary = OwnedBytes.fromSlice(out_alloc, rec.summary.asSlice()) catch return HypercubeError.OutOfMemory;
        let tags = OwnedBytes.fromSlice(out_alloc, rec.tags.asSlice()) catch return HypercubeError.OutOfMemory;
        return RecallItem {
            memory_id: move memory_id,
            layer: rec.layer,
            scope_key: move scope_key,
            org_id: move org_id,
            vis: rec.vis,
            entity_id: move entity_id,
            subject: move subject,
            predicate: move predicate,
            object_val: move object_val,
            summary: move summary,
            tags: move tags,
            tag_bits: rec.tag_bits,
            pinned: rec.pinned,
            confidence: rec.confidence,
            source_seq: rec.source_seq,
            tier: rec.tier,
            graph_1hop: is_1hop,
            exact_ref_hit: exact_ref_hit,
            fts_score_bps: fts_score_bps,
            rank_score: rank_score,
        };
    }

    /// Inserts or replaces a memory node into the Hypercube with RBAC metadata & optional supersede audit.
    pub fn remember(*_, input: HypercubeMemoryInput): OwnedBytes! {
        if (input.scope_key.len == 0 || (input.summary.len == 0 && input.object_val.len == 0)) {
            return HypercubeError.InvalidArgs;
        }
        let mem_id = OwnedBytes.init(_.alloc);
        if (input.memory_id.len > 0) {
            mem_id.appendSlice(input.memory_id) catch return HypercubeError.OutOfMemory;
        } else {
            mem_id.appendFmt("mem_{s}_{d}_{d}", .{ input.layer.layerName(), input.now_ms, _.next_auto_id }) catch return HypercubeError.OutOfMemory;
            _.next_auto_id += 1;
        }
        const eff_org = if (input.org_id.len > 0) input.org_id else "self";
        const eff_vis = input.vis ?? input.layer.defaultVisibility();
        const tok_cnt = countTokensInText(input.entity_id) +
            countTokensInText(input.subject) +
            countTokensInText(input.object_val) +
            countTokensInText(input.summary) +
            countTokensInText(input.tags);

        let ret_id = OwnedBytes.fromSlice(_.alloc, mem_id.asSlice()) catch return HypercubeError.OutOfMemory;

        let scope_key = OwnedBytes.fromSlice(_.alloc, input.scope_key) catch return HypercubeError.OutOfMemory;
        let org_id = OwnedBytes.fromSlice(_.alloc, eff_org) catch return HypercubeError.OutOfMemory;
        let owner_usr = OwnedBytes.fromSlice(_.alloc, input.owner_usr) catch return HypercubeError.OutOfMemory;
        let role_acl = OwnedBytes.fromSlice(_.alloc, input.role_acl) catch return HypercubeError.OutOfMemory;
        let entity_id = OwnedBytes.fromSlice(_.alloc, input.entity_id) catch return HypercubeError.OutOfMemory;
        let subject = OwnedBytes.fromSlice(_.alloc, input.subject) catch return HypercubeError.OutOfMemory;
        let predicate = OwnedBytes.fromSlice(_.alloc, input.predicate) catch return HypercubeError.OutOfMemory;
        let object_val = OwnedBytes.fromSlice(_.alloc, input.object_val) catch return HypercubeError.OutOfMemory;
        let summary = OwnedBytes.fromSlice(_.alloc, input.summary) catch return HypercubeError.OutOfMemory;
        let tags = OwnedBytes.fromSlice(_.alloc, input.tags) catch return HypercubeError.OutOfMemory;
        let superseded_by = OwnedBytes.init(_.alloc);

        const rec = MemoryNodeRecord {
            memory_id: move mem_id,
            layer: input.layer,
            scope_key: move scope_key,
            org_id: move org_id,
            owner_usr: move owner_usr,
            vis: eff_vis,
            role_acl: move role_acl,
            entity_id: move entity_id,
            subject: move subject,
            predicate: move predicate,
            object_val: move object_val,
            summary: move summary,
            tags: move tags,
            tag_bits: input.tag_bits,
            pinned: input.pinned,
            confidence: input.confidence,
            source_seq: input.source_seq,
            superseded_by: move superseded_by,
            tier: input.tier,
            created_at: input.now_ms,
            updated_at: input.now_ms,
            doc_token_count: if (tok_cnt == 0) 1 else tok_cnt,
        };

        if (existing_idx := _.findNodeIndex(ret_id.asSlice())) {
            _.nodes.items[existing_idx].deinit();
            _.nodes.items[existing_idx] = rec;
        } else {
            _.nodes.push(rec) catch return HypercubeError.OutOfMemory;
        }

        if (input.supersede_id.len > 0) {
            if (old_idx := _.findNodeIndex(input.supersede_id)) {
                _.nodes.items[old_idx].superseded_by.clear();
                _.nodes.items[old_idx].superseded_by.appendSlice(ret_id.asSlice()) catch return HypercubeError.OutOfMemory;
                _.nodes.items[old_idx].updated_at = input.now_ms;
            }
        }
        return ret_id;
    }

    /// RBAC-checked write entry point (`canWrite` must authorize caller).
    pub fn rememberAuthorized(*_, access: AccessContext, input: HypercubeMemoryInput): OwnedBytes! {
        const eff_org = if (input.org_id.len > 0) input.org_id else "self";
        const eff_vis = input.vis ?? input.layer.defaultVisibility();
        if (!canWrite(access, input.layer, eff_vis, eff_org, input.owner_usr, input.role_acl)) {
            return HypercubeError.AccessDenied;
        }
        return _.remember(input);
    }

    /// Inserts or updates a 1-hop entity/topic relation edge (`U3 --powers--> L1`).
    pub fn addEdge(*_, input: HypercubeEdgeInput): ! {
        if (input.src_ent.len == 0 || input.rel.len == 0 || input.dst_ent.len == 0) {
            return HypercubeError.InvalidArgs;
        }
        const eff_org = if (input.org_id.len > 0) input.org_id else "self";
        let i: usize = 0;
        while (i < _.edges.len) : (i += 1) {
            const e = &_.edges.items[i];
            if (std.mem.eql(u8, e.org_id.asSlice(), eff_org) &&
                std.mem.eql(u8, e.prj_key.asSlice(), input.prj_key) &&
                std.mem.eql(u8, e.src_ent.asSlice(), input.src_ent) &&
                std.mem.eql(u8, e.rel.asSlice(), input.rel) &&
                std.mem.eql(u8, e.dst_ent.asSlice(), input.dst_ent))
            {
                _.edges.items[i].weight = input.weight;
                _.edges.items[i].created_at = input.created_at;
                return;
            }
        }
        let org_id = OwnedBytes.fromSlice(_.alloc, eff_org) catch return HypercubeError.OutOfMemory;
        let prj_key = OwnedBytes.fromSlice(_.alloc, input.prj_key) catch return HypercubeError.OutOfMemory;
        let src_ent = OwnedBytes.fromSlice(_.alloc, input.src_ent) catch return HypercubeError.OutOfMemory;
        let rel = OwnedBytes.fromSlice(_.alloc, input.rel) catch return HypercubeError.OutOfMemory;
        let dst_ent = OwnedBytes.fromSlice(_.alloc, input.dst_ent) catch return HypercubeError.OutOfMemory;
        _.edges.push(MemoryEdgeRecord {
            org_id: move org_id,
            prj_key: move prj_key,
            src_ent: move src_ent,
            rel: move rel,
            dst_ent: move dst_ent,
            weight: input.weight,
            created_at: input.created_at,
        }) catch return HypercubeError.OutOfMemory;
    }

    /// Standalone 1-Hop Entity/Topic Knowledge Graph expansion with strict Zero-Trust RBAC filtering.
    pub fn traverse1Hop(
        out_alloc: std.mem.Allocator,
        access: AccessContext,
        entity_id: []const u8,
        max_neighbors: usize,
    ): OneHopExpansion! {
        let edges_out = ManagedVec<OneHopNeighborEdge>.init(out_alloc);
        let mems_out = ManagedVec<RecallItem>.init(out_alloc);
        let neighbors = ManagedStringMap<i64>.init(out_alloc);
        defer neighbors.~init();

        const eff_org = if (access.org_id.len > 0) access.org_id else "self";
        const limit = if (max_neighbors == 0) 32 else max_neighbors;

        if (entity_id.len > 0) {
            let ei: usize = 0;
            while (ei < _.edges.len && edges_out.len < limit) : (ei += 1) {
                const e = &_.edges.items[ei];
                if (!std.mem.eql(u8, e.org_id.asSlice(), eff_org)) continue;
                const match_src = std.mem.eql(u8, e.src_ent.asSlice(), entity_id);
                const match_dst = std.mem.eql(u8, e.dst_ent.asSlice(), entity_id);
                if (!match_src && !match_dst) continue;
                const nb = if (match_src) e.dst_ent.asSlice() else e.src_ent.asSlice();
                if (!std.mem.eql(u8, nb, entity_id)) {
                    neighbors.put(nb, e.weight) catch return HypercubeError.OutOfMemory;
                }
                let src_c = OwnedBytes.fromSlice(out_alloc, e.src_ent.asSlice()) catch return HypercubeError.OutOfMemory;
                let rel_c = OwnedBytes.fromSlice(out_alloc, e.rel.asSlice()) catch return HypercubeError.OutOfMemory;
                let dst_c = OwnedBytes.fromSlice(out_alloc, e.dst_ent.asSlice()) catch return HypercubeError.OutOfMemory;
                let nb_c = OwnedBytes.fromSlice(out_alloc, nb) catch return HypercubeError.OutOfMemory;
                let prj_c = OwnedBytes.fromSlice(out_alloc, e.prj_key.asSlice()) catch return HypercubeError.OutOfMemory;
                edges_out.push(OneHopNeighborEdge {
                    src_ent: move src_c,
                    rel: move rel_c,
                    dst_ent: move dst_c,
                    neighbor_ent: move nb_c,
                    prj_key: move prj_c,
                    weight: e.weight,
                }) catch return HypercubeError.OutOfMemory;
            }
        }

        let blocked: usize = 0;
        let ni: usize = 0;
        while (ni < _.nodes.len) : (ni += 1) {
            const rec = &_.nodes.items[ni];
            if (!rec.isActive() || rec.entity_id.len == 0) continue;
            if (!std.mem.eql(u8, rec.org_id.asSlice(), eff_org)) continue;
            if (neighbors.get(rec.entity_id.asSlice()) == null) continue;
            if (!canRead(access, rec.vis, rec.org_id.asSlice(), rec.owner_usr.asSlice(), rec.role_acl.asSlice())) {
                blocked += 1;
                continue;
            }
            const raw_rank = rec.layer.baseRank() + (if (rec.pinned) RANK_PINNED_BOOST else 0);
            const eff_rank = if (raw_rank < RANK_GRAPH_1HOP_FLOOR) RANK_GRAPH_1HOP_FLOOR else raw_rank;
            const item = HypercubeStore.cloneRecallItem(out_alloc, rec, true, false, 0, eff_rank)?;
            mems_out.push(item) catch return HypercubeError.OutOfMemory;
        }

        return OneHopExpansion {
            edges: move edges_out,
            memories: move mems_out,
            blocked_by_rbac: blocked,
        };
    }

    /// Multi-Dimensional Hybrid Recall:
    /// 8-Layer Orthogonal Coordinate Match + Zero-Trust RBAC + 1-Hop Entity Graph + Exact Ref/Bit-Tag + FTS5/BM25 + Token Budget.
    pub fn recall(
        out_alloc: std.mem.Allocator,
        coord: HypercubeCoord,
        opts: RecallOptions,
    ): RecallResult! {
        const access = coord.toAccessContext();
        const eff_org = access.org_id;
        const token_budget = if (opts.token_budget > 0) opts.token_budget else 2000;
        const char_budget: i64 = token_budget * 4;
        const max_results = if (opts.max_results > 0) opts.max_results else 64;

        let neighbors = ManagedStringMap<i64>.init(out_alloc);
        defer neighbors.~init();
        if (opts.include_1hop && coord.entity_id.len > 0) {
            let ei: usize = 0;
            while (ei < _.edges.len) : (ei += 1) {
                const e = &_.edges.items[ei];
                if (!std.mem.eql(u8, e.org_id.asSlice(), eff_org)) continue;
                if (std.mem.eql(u8, e.src_ent.asSlice(), coord.entity_id) && !std.mem.eql(u8, e.dst_ent.asSlice(), coord.entity_id)) {
                    neighbors.put(e.dst_ent.asSlice(), e.weight) catch return HypercubeError.OutOfMemory;
                } else if (std.mem.eql(u8, e.dst_ent.asSlice(), coord.entity_id) && !std.mem.eql(u8, e.src_ent.asSlice(), coord.entity_id)) {
                    neighbors.put(e.src_ent.asSlice(), e.weight) catch return HypercubeError.OutOfMemory;
                }
            }
        }

        let clauses: [16]FtsClause = undefined;
        const clause_count = parseFtsQueryClauses(opts.query, *clauses);
        let clause_df: [16]usize = [0; 16];
        let active_doc_count: usize = 0;
        let total_doc_tokens: usize = 0;

        if (clause_count > 0) {
            let di: usize = 0;
            while (di < _.nodes.len) : (di += 1) {
                const rec = &_.nodes.items[di];
                if (!rec.isActive()) continue;
                active_doc_count += 1;
                total_doc_tokens += rec.doc_token_count;
                let ci: usize = 0;
                while (ci < clause_count) : (ci += 1) {
                    if (!clauses[ci].negated && rec.countClauseHits(clauses[ci]) > 0) {
                        clause_df[ci] += 1;
                    }
                }
            }
        }
        const avgdl: f64 = if (active_doc_count > 0)
            (@as(f64, @floatFromInt(total_doc_tokens)) / @as(f64, @floatFromInt(active_doc_count)))
        else
            1.0;

        let candidates = ManagedVec<ScoredCandidate>.init(out_alloc);
        defer candidates.~init();
        let blocked_by_rbac: usize = 0;

        let ni: usize = 0;
        while (ni < _.nodes.len) : (ni += 1) {
            const rec = &_.nodes.items[ni];
            if (!rec.isActive()) continue;

            const exact_entity = coord.entity_id.len > 0 && rec.entity_id.len > 0 && std.mem.eql(u8, rec.entity_id.asSlice(), coord.entity_id);
            const is_1hop = opts.include_1hop && rec.entity_id.len > 0 &&
                std.mem.eql(u8, rec.org_id.asSlice(), eff_org) &&
                neighbors.get(rec.entity_id.asSlice()) != null;
            const exact_ref_hit = opts.exact_ref.len > 0 && rec.matchesExactRef(opts.exact_ref);
            const scope_hit = coord.matchesScope(rec.layer, rec.scope_key.asSlice());

            if (!scope_hit && !exact_entity && !is_1hop && !exact_ref_hit) continue;
            if (opts.required_tag_bits != 0 && (rec.tag_bits & opts.required_tag_bits) != opts.required_tag_bits) continue;
            if (opts.any_tag_bits != 0 && (rec.tag_bits & opts.any_tag_bits) == 0) continue;
            if (opts.exact_tag.len > 0 && !csvHasToken(rec.tags.asSlice(), opts.exact_tag)) continue;

            if (!canRead(access, rec.vis, rec.org_id.asSlice(), rec.owner_usr.asSlice(), rec.role_acl.asSlice())) {
                blocked_by_rbac += 1;
                continue;
            }

            let fts_score_bps: i64 = 0;
            if (clause_count > 0) {
                let all_pos_matched = true;
                let any_neg_matched = false;
                let bm25_sum: f64 = 0.0;
                const n_docs_f: f64 = @floatFromInt(if (active_doc_count == 0) 1 else active_doc_count);
                const dl_f: f64 = @floatFromInt(rec.doc_token_count);
                const k1: f64 = 1.2;
                const b_param: f64 = 0.75;

                let ci: usize = 0;
                while (ci < clause_count) : (ci += 1) {
                    const hits = rec.countClauseHits(clauses[ci]);
                    if (clauses[ci].negated) {
                        if (hits > 0) any_neg_matched = true;
                    } else if (hits == 0) {
                        all_pos_matched = false;
                    } else {
                        const df_f: f64 = @floatFromInt(clause_df[ci]);
                        const tf_f: f64 = @floatFromInt(hits);
                        const idf = @log(1.0 + (n_docs_f - df_f + 0.5) / (df_f + 0.5));
                        const denom = tf_f + k1 * (1.0 - b_param + b_param * (dl_f / avgdl));
                        if (denom > 0.0) {
                            bm25_sum += idf * (tf_f * (k1 + 1.0)) / denom;
                        }
                    }
                }
                if (any_neg_matched) continue;
                if (!all_pos_matched && !rec.pinned && !exact_entity && !exact_ref_hit) continue;
                fts_score_bps = @intFromFloat(bm25_sum * 100.0);
            }

            let rank: i64 = if (rec.layer == .Sys && rec.pinned)
                RANK_SYS_PINNED_SAFETY
            else if (exact_entity || exact_ref_hit)
                RANK_EXACT_ENTITY
            else
                rec.layer.baseRank() + (if (rec.pinned) RANK_PINNED_BOOST else 0);

            if (is_1hop && rank < RANK_GRAPH_1HOP_FLOOR) rank = RANK_GRAPH_1HOP_FLOOR;
            if (fts_score_bps > 0 && rank < RANK_SYS_PINNED_SAFETY) {
                const fts_boost: i64 = if (fts_score_bps > 150) 150 else fts_score_bps;
                rank += fts_boost;
            }

            candidates.push(ScoredCandidate {
                node_idx: ni,
                rank_score: rank,
                fts_score_bps: fts_score_bps,
                is_1hop: is_1hop,
                exact_ref_hit: exact_ref_hit,
                confidence: rec.confidence,
                updated_at: rec.updated_at,
            }) catch return HypercubeError.OutOfMemory;
        }

        let a: usize = 0;
        while (a < candidates.len) : (a += 1) {
            let best = a;
            let b = a + 1;
            while (b < candidates.len) : (b += 1) {
                const cb = candidates.items[b];
                const cbest = candidates.items[best];
                const better = (cb.rank_score > cbest.rank_score) ||
                    (cb.rank_score == cbest.rank_score && cb.confidence > cbest.confidence) ||
                    (cb.rank_score == cbest.rank_score && cb.confidence == cbest.confidence && cb.updated_at > cbest.updated_at);
                if (better) best = b;
            }
            if (best != a) {
                const tmp = candidates.items[a];
                candidates.items[a] = candidates.items[best];
                candidates.items[best] = tmp;
            }
        }

        let items_out = ManagedVec<RecallItem>.init(out_alloc);
        let used_chars: i64 = 0;
        let graph_hits: usize = 0;
        let exact_ref_hits: usize = 0;
        let truncated = false;

        let ci: usize = 0;
        while (ci < candidates.len && items_out.len < max_results) : (ci += 1) {
            const c = candidates.items[ci];
            const rec = &_.nodes.items[c.node_idx];
            const est_chars: i64 = (rec.summary.len + rec.object_val.len + 48) as i64;
            if (items_out.len > 0 && used_chars + est_chars > char_budget) {
                truncated = true;
                break;
            }
            used_chars += est_chars;
            if (c.is_1hop) graph_hits += 1;
            if (c.exact_ref_hit) exact_ref_hits += 1;
            const item = HypercubeStore.cloneRecallItem(out_alloc, rec, c.is_1hop, c.exact_ref_hit, c.fts_score_bps, c.rank_score)?;
            items_out.push(item) catch return HypercubeError.OutOfMemory;
        }

        return RecallResult {
            items: move items_out,
            graph_hits: graph_hits,
            exact_ref_hits: exact_ref_hits,
            blocked_by_rbac: blocked_by_rbac,
            used_tokens: @divTrunc(used_chars + 3, 4),
            budget_tokens: token_budget,
            truncated: truncated,
        };
    }

    // ========================================================================
    // 5. Memory Inspector Controls, Tiered Compaction & Skill Overlay Facade
    // ========================================================================

    pub fn pinMemory(*_, memory_id: []const u8, pinned: bool, now_ms: i64): ! {
        if (idx := _.findNodeIndex(memory_id)) {
            _.nodes.items[idx].pinned = pinned;
            _.nodes.items[idx].updated_at = now_ms;
            return;
        }
        return HypercubeError.NotFound;
    }

    pub fn forgetMemory(*_, memory_id: []const u8, now_ms: i64): ! {
        if (idx := _.findNodeIndex(memory_id)) {
            _.nodes.items[idx].superseded_by.clear();
            _.nodes.items[idx].superseded_by.appendSlice("__forgotten__") catch return HypercubeError.OutOfMemory;
            _.nodes.items[idx].updated_at = now_ms;
            return;
        }
        return HypercubeError.NotFound;
    }

    pub fn inspectMemories(
        out_alloc: std.mem.Allocator,
        access: AccessContext,
        opts: InspectorOptions,
    ): InspectorSnapshot! {
        let layers: [8]LayerStat = undefined;
        let li: usize = 0;
        while (li < 8) : (li += 1) {
            const ly = ScopeLayer.fromIndex(li) ?? ScopeLayer.Topic;
            layers[li] = LayerStat { layer: ly };
        }

        const eff_org = if (access.org_id.len > 0) access.org_id else "self";
        let active_total: usize = 0;
        let visible_total: usize = 0;
        let blocked_total: usize = 0;

        let matched_indices = ManagedVec<usize>.init(out_alloc);
        defer matched_indices.~init();

        let ni: usize = 0;
        while (ni < _.nodes.len) : (ni += 1) {
            const rec = &_.nodes.items[ni];
            const idx = rec.layer.asIndex();
            layers[idx].total += 1;
            if (rec.isForgotten()) {
                layers[idx].forgotten += 1;
            } else if (!rec.isActive()) {
                layers[idx].superseded += 1;
            } else {
                layers[idx].active += 1;
                active_total += 1;
                if (rec.pinned) layers[idx].pinned += 1;
                switch (rec.tier) {
                    .Hot => { layers[idx].hot += 1; },
                    .Warm => { layers[idx].warm += 1; },
                    .Cold => { layers[idx].cold += 1; },
                }
            }

            if (!opts.include_forgotten && !rec.isActive()) continue;
            if (lf := opts.layer_filter) {
                if (rec.layer != lf) continue;
            }
            if (opts.prj_key.len > 0 && rec.layer == .Prj && !std.mem.eql(u8, rec.scope_key.asSlice(), opts.prj_key)) continue;
            if (opts.entity_id.len > 0 && !std.mem.eql(u8, rec.entity_id.asSlice(), opts.entity_id)) continue;

            const in_scope = (rec.vis == .Pub) || (rec.vis == .Priv) || std.mem.eql(u8, rec.org_id.asSlice(), eff_org);
            if (!in_scope || !canRead(access, rec.vis, rec.org_id.asSlice(), rec.owner_usr.asSlice(), rec.role_acl.asSlice())) {
                layers[idx].blocked_by_rbac += 1;
                blocked_total += 1;
                continue;
            }
            layers[idx].visible_to_caller += 1;
            visible_total += 1;
            matched_indices.push(ni) catch return HypercubeError.OutOfMemory;
        }

        let a: usize = 0;
        while (a < matched_indices.len) : (a += 1) {
            let best = a;
            let b = a + 1;
            while (b < matched_indices.len) : (b += 1) {
                const rb = &_.nodes.items[matched_indices.items[b]];
                const rbest = &_.nodes.items[matched_indices.items[best]];
                const pb: i64 = if (rb.pinned) 1 else 0;
                const pbest: i64 = if (rbest.pinned) 1 else 0;
                const better = (pb > pbest) ||
                    (pb == pbest && rb.layer.asIndex() < rbest.layer.asIndex()) ||
                    (pb == pbest && rb.layer.asIndex() == rbest.layer.asIndex() && rb.updated_at > rbest.updated_at);
                if (better) best = b;
            }
            if (best != a) {
                const tmp = matched_indices.items[a];
                matched_indices.items[a] = matched_indices.items[best];
                matched_indices.items[best] = tmp;
            }
        }

        const lim = if (opts.limit > 0) opts.limit else 100;
        let items_out = ManagedVec<RecallItem>.init(out_alloc);
        let mi: usize = 0;
        while (mi < matched_indices.len && items_out.len < lim) : (mi += 1) {
            const rec = &_.nodes.items[matched_indices.items[mi]];
            const rank = rec.layer.baseRank() + (if (rec.pinned) RANK_PINNED_BOOST else 0);
            const item = HypercubeStore.cloneRecallItem(out_alloc, rec, false, false, 0, rank)?;
            items_out.push(item) catch return HypercubeError.OutOfMemory;
        }

        return InspectorSnapshot {
            layers: layers,
            total_memories: _.nodes.len,
            active_memories: active_total,
            visible_count: visible_total,
            blocked_by_rbac_count: blocked_total,
            total_edges: _.edges.len,
            total_skills: _.skill_resolver.count(),
            items: move items_out,
        };
    }

    pub fn compactScope(
        *_,
        out_alloc: std.mem.Allocator,
        layer: ScopeLayer,
        scope_key: []const u8,
        target_tier: MemoryTier,
        digest_override: []const u8,
        now_ms: i64,
    ): CompactionReport! {
        if (scope_key.len == 0) return HypercubeError.InvalidArgs;
        let compacted_count: usize = 0;
        let max_seq: i64 = 0;
        let i: usize = 0;
        while (i < _.nodes.len) : (i += 1) {
            const rec = &_.nodes.items[i];
            if (rec.layer == layer && std.mem.eql(u8, rec.scope_key.asSlice(), scope_key) &&
                rec.tier == .Hot && !rec.pinned && rec.isActive())
            {
                compacted_count += 1;
                if (rec.source_seq > max_seq) max_seq = rec.source_seq;
            }
        }
        let sum_id = OwnedBytes.init(out_alloc);
        sum_id.appendFmt("compact_{s}_{d}", .{ layer.layerName(), now_ms }) catch return HypercubeError.OutOfMemory;

        if (compacted_count > 0) {
            let j: usize = 0;
            while (j < _.nodes.len) : (j += 1) {
                const rec = &_.nodes.items[j];
                if (rec.layer == layer && std.mem.eql(u8, rec.scope_key.asSlice(), scope_key) &&
                    rec.tier == .Hot && !rec.pinned && rec.isActive())
                {
                    _.nodes.items[j].tier = target_tier;
                    _.nodes.items[j].superseded_by.clear();
                    _.nodes.items[j].superseded_by.appendSlice(sum_id.asSlice()) catch return HypercubeError.OutOfMemory;
                    _.nodes.items[j].updated_at = now_ms;
                }
            }
            let sum_text = OwnedBytes.init(out_alloc);
            defer sum_text.~init();
            if (digest_override.len > 0) {
                sum_text.appendSlice(digest_override) catch return HypercubeError.OutOfMemory;
            } else {
                sum_text.appendFmt("Compacted {d} episodic entries up to seq {d}", .{ compacted_count, max_seq }) catch return HypercubeError.OutOfMemory;
            }
            let created_id = _.remember(HypercubeMemoryInput {
                memory_id: sum_id.asSlice(),
                layer: layer,
                scope_key: scope_key,
                org_id: "self",
                subject: "compaction",
                predicate: "summarizes",
                summary: sum_text.asSlice(),
                pinned: false,
                confidence: 95,
                source_seq: max_seq,
                tier: target_tier,
                now_ms: now_ms,
            })?;
            created_id.~init();
        }

        return CompactionReport {
            compacted_count: compacted_count,
            target_tier: target_tier,
            summary_memory_id: move sum_id,
            provenance_seq: max_seq,
        };
    }

    pub fn compactStaleHot(*_, cutoff_ms: i64, now_ms: i64): usize {
        let transitioned: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.len) : (i += 1) {
            const rec = &_.nodes.items[i];
            if (rec.tier == .Hot && !rec.pinned && rec.isActive() && rec.updated_at <= cutoff_ms) {
                _.nodes.items[i].tier = MemoryTier.Warm;
                _.nodes.items[i].updated_at = now_ms;
                transitioned += 1;
            }
        }
        return transitioned;
    }

    pub fn registerSkill(*_, input: SkillOverlayInput): ! {
        return _.skill_resolver.register(input);
    }

    pub fn resolveSkills(
        out_alloc: std.mem.Allocator,
        coord: HypercubeCoord,
        mode: OverlayCascadeMode,
    ): SkillResolution! {
        return _.skill_resolver.resolve(out_alloc, coord, mode);
    }
}
