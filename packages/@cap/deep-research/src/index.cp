// @cap/deep-research — Pure-CP DeepResearch / Long-Horizon Synthesis & Citation Verifier.
// Bridges cap:harness (`initDeepResearch`, `FanOutBatch`, `HarnessRunner`).
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import {
    HarnessGraph,
    HarnessRunner,
    JoinPolicy,
    SubTaskSpec,
    FanOutBatch,
    initDeepResearch,
} from "cap:harness";

pub const DEEP_RESEARCH_VERSION: []const u8 = "1.0.0";

const FNV1A_OFFSET_BASIS: u64 = 0xCBF29CE484222325;
const FNV1A_PRIME: u64 = 0x00000100000001B3;
const DEFAULT_SUBTASK_TIMEOUT_MS: u64 = 30000;

pub err DeepResearchError {
    OutOfMemory,
    EmptyTopic,
    EmptyQuery,
    EmptyUrl,
    QueryNotFound,
    CitationNotFound,
    InvalidQuorum,
}

// ============================================================================
// 1. Low-Level Memory, ASCII & FNV-1a Helpers
// ============================================================================

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return "";
    }
    return alloc.dupe(u8, src) catch return DeepResearchError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, buf: []u8) {
    if (buf.len > 0) {
        alloc.free(buf);
    }
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn asciiStartsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) {
        return false;
    }
    return asciiEqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn appendStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.appendSlice(alloc, s) catch return DeepResearchError.OutOfMemory;
}

fn appendByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), c: u8): void! {
    out.append(alloc, c) catch return DeepResearchError.OutOfMemory;
}

fn appendU32Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: u32): void! {
    if (val == 0) {
        appendByte(alloc, out, '0')?;
        return;
    }
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = '0' + @as(u8, @intCast(v % 10));
        v = v / 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        appendByte(alloc, out, tmp[n])?;
    }
}

/// FNV-1a 64-bit hash over case-folded, whitespace-collapsed text for robust deduplication.
pub fn contentFnv1a64(text: []const u8): u64 {
    let h: u64 = FNV1A_OFFSET_BASIS;
    let i: usize = 0;
    let pending_space = false;
    let emitted = false;
    while (i < text.len) {
        const c = text[i];
        if (isSpace(c)) {
            if (emitted) {
                pending_space = true;
            }
        } else {
            if (pending_space) {
                h = (h ^ (' ' as u64)) *% FNV1A_PRIME;
                pending_space = false;
            }
            const lc = toLowerAscii(c);
            h = (h ^ (lc as u64)) *% FNV1A_PRIME;
            emitted = true;
        }
        i += 1;
    }
    return h;
}

fn normalizedTextEql(a: []const u8, b: []const u8): bool {
    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len && isSpace(a[ia])) ia += 1;
    while (ib < b.len && isSpace(b[ib])) ib += 1;

    while (ia < a.len && ib < b.len) {
        const ca = a[ia];
        const cb = b[ib];
        const sa = isSpace(ca);
        const sb = isSpace(cb);
        if (sa || sb) {
            while (ia < a.len && isSpace(a[ia])) ia += 1;
            while (ib < b.len && isSpace(b[ib])) ib += 1;
            if (ia == a.len && ib == b.len) {
                return true;
            }
            if (sa != sb) {
                return false;
            }
        } else {
            if (toLowerAscii(ca) != toLowerAscii(cb)) {
                return false;
            }
            ia += 1;
            ib += 1;
        }
    }

    while (ia < a.len && isSpace(a[ia])) ia += 1;
    while (ib < b.len && isSpace(b[ib])) ib += 1;
    return ia == a.len && ib == b.len;
}

fn clampScore(score: u8): u8 {
    return if (score > 100) 100 as u8 else score;
}

fn sortU32Asc(slice: []u32) {
    let i: usize = 1;
    while (i < slice.len) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1] > key) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
        i += 1;
    }
}

fn containsU32(slice: []const u32, needle: u32): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == needle) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// 2. Research Query Decomposition (`QueryAngle`, `SubQuery`, `ResearchPlan`)
// ============================================================================

/// Investigation angle for decomposing a complex research topic.
pub enum QueryAngle: u8 {
    Overview = 0,
    PrimarySource = 1,
    Benchmark = 2,
    CounterArgument = 3,
    Implementation = 4,
}

pub fn queryAngleName(angle: QueryAngle): []const u8 {
    return switch (angle) {
        QueryAngle.Overview => "Overview",
        QueryAngle.PrimarySource => "PrimarySource",
        QueryAngle.Benchmark => "Benchmark",
        QueryAngle.CounterArgument => "CounterArgument",
        QueryAngle.Implementation => "Implementation",
    };
}

pub fn queryAngleWorkerName(angle: QueryAngle): []const u8 {
    return switch (angle) {
        QueryAngle.Overview => "research_overview",
        QueryAngle.PrimarySource => "research_primary_source",
        QueryAngle.Benchmark => "research_benchmark",
        QueryAngle.CounterArgument => "research_counter_argument",
        QueryAngle.Implementation => "research_implementation",
    };
}

/// A single decomposed research sub-query owned by `ResearchPlan`.
pub struct SubQuery {
    id: u32 = 0,
    query: []u8 = "",
    angle: QueryAngle = QueryAngle.Overview,
    priority: u8 = 50,
    completed: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.query);
        _.query = "";
    }
}

/// Manages decomposed research sub-queries with deduplication and bridges into
/// `cap:harness` `FanOutBatch` with deterministic `~init()` / `deinit()` RAII.
pub struct ResearchPlan {
    alloc: std.mem.Allocator,
    topic: []u8 = "",
    queries: std.ArrayListUnmanaged(SubQuery) = .empty,
    next_id: u32 = 1,
    dedup_count: u32 = 0,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator, topic: []const u8): ResearchPlan! {
        const trimmed = trimAscii(topic);
        if (trimmed.len == 0) {
            return DeepResearchError.EmptyTopic;
        }
        const owned_topic = dupeBytes(alloc, trimmed)?;
        return ResearchPlan {
            alloc: alloc,
            topic: owned_topic,
            queries: .empty,
            next_id: 1,
            dedup_count: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.queries.items.len) {
                let q = *_.queries.items[i];
                q.deinit(_.alloc);
                i += 1;
            }
            _.queries.deinit(_.alloc);
            freeBytes(_.alloc, _.topic);
            _.topic = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Adds a sub-query with case/whitespace-normalized deduplication.
    /// If an equivalent query already exists, returns its existing `id` (upgrading
    /// `priority` if higher) and increments `dedup_count`.
    pub fn addQuery(*_, query: []const u8, angle: QueryAngle, priority: u8): u32! {
        const trimmed = trimAscii(query);
        if (trimmed.len == 0) {
            return DeepResearchError.EmptyQuery;
        }
        let i: usize = 0;
        while (i < _.queries.items.len) {
            if (normalizedTextEql(_.queries.items[i].query, trimmed)) {
                if (priority > _.queries.items[i].priority) {
                    _.queries.items[i].priority = priority;
                }
                _.dedup_count += 1;
                return _.queries.items[i].id;
            }
            i += 1;
        }

        const owned_q = dupeBytes(_.alloc, trimmed)?;
        errdefer freeBytes(_.alloc, owned_q);

        const id = _.next_id;
        _.next_id += 1;

        const sq = SubQuery {
            id: id,
            query: owned_q,
            angle: angle,
            priority: priority,
            completed: false,
        };
        _.queries.append(_.alloc, sq) catch return DeepResearchError.OutOfMemory;
        return id;
    }

    pub fn queryCount(): usize {
        return _.queries.items.len;
    }

    pub fn deduplicatedCount(): u32 {
        return _.dedup_count;
    }

    pub fn completedCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.queries.items.len) {
            if (_.queries.items[i].completed) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    pub fn getQuery(id: u32): SubQuery? {
        let i: usize = 0;
        while (i < _.queries.items.len) {
            if (_.queries.items[i].id == id) {
                return _.queries.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn markCompleted(*_, id: u32): void! {
        let i: usize = 0;
        while (i < _.queries.items.len) {
            if (_.queries.items[i].id == id) {
                _.queries.items[i].completed = true;
                return;
            }
            i += 1;
        }
        return DeepResearchError.QueryNotFound;
    }

    /// Bridges all pending (incomplete) sub-queries into a `cap:harness` `FanOutBatch`.
    pub fn toFanOutBatch(
        alloc: std.mem.Allocator,
        policy: JoinPolicy,
        quorum: u32,
    ): FanOutBatch! {
        if (policy == JoinPolicy.Quorum && quorum == 0) {
            return DeepResearchError.InvalidQuorum;
        }
        let batch = FanOutBatch.init(alloc, policy, quorum);
        errdefer batch.deinit();

        let i: usize = 0;
        while (i < _.queries.items.len) {
            const q = _.queries.items[i];
            if (!q.completed) {
                const spec = SubTaskSpec {
                    id: q.id,
                    agent_name: queryAngleWorkerName(q.angle),
                    prompt: q.query,
                    timeout_ms: DEFAULT_SUBTASK_TIMEOUT_MS,
                    priority: q.priority,
                };
                batch.addTask(spec) catch return DeepResearchError.OutOfMemory;
            }
            i += 1;
        }
        return batch;
    }
}

fn buildAngleQuery(alloc: std.mem.Allocator, topic: []const u8, suffix: []const u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    appendStr(alloc, *out, topic)?;
    appendByte(alloc, *out, ' ')?;
    appendStr(alloc, *out, suffix)?;
    return out.toOwnedSlice(alloc) catch return DeepResearchError.OutOfMemory;
}

/// Decomposes a research topic into a multi-angle `ResearchPlan` covering
/// `Overview`, `PrimarySource`, `Benchmark`, `CounterArgument`, and `Implementation`.
pub fn decomposeTopic(alloc: std.mem.Allocator, topic: []const u8): ResearchPlan! {
    let plan = ResearchPlan.init(alloc, topic)?;
    errdefer plan.deinit();

    const t = plan.topic;

    const q1 = buildAngleQuery(alloc, t, "overview architecture and core concepts")?;
    defer freeBytes(alloc, q1);
    const _id1 = plan.addQuery(q1, QueryAngle.Overview, 100)?;

    const q2 = buildAngleQuery(alloc, t, "official specification papers and primary sources")?;
    defer freeBytes(alloc, q2);
    const _id2 = plan.addQuery(q2, QueryAngle.PrimarySource, 90)?;

    const q3 = buildAngleQuery(alloc, t, "performance benchmarks latency and throughput comparison")?;
    defer freeBytes(alloc, q3);
    const _id3 = plan.addQuery(q3, QueryAngle.Benchmark, 80)?;

    const q4 = buildAngleQuery(alloc, t, "limitations tradeoffs criticisms and failure modes")?;
    defer freeBytes(alloc, q4);
    const _id4 = plan.addQuery(q4, QueryAngle.CounterArgument, 70)?;

    const q5 = buildAngleQuery(alloc, t, "production implementation patterns and best practices")?;
    defer freeBytes(alloc, q5);
    const _id5 = plan.addQuery(q5, QueryAngle.Implementation, 60)?;

    return plan;
}

/// Convenience bridge creating a `cap:harness` `HarnessRunner` initialized with
/// the built-in `initDeepResearch` preset (`Plan -> FanOut -> Synthesize -> Critique -> Verify`).
pub fn initDeepResearchRunner(
    alloc: std.mem.Allocator,
    task_id: []const u8,
    topic: []const u8,
): HarnessRunner! {
    const trimmed = trimAscii(topic);
    if (trimmed.len == 0) {
        return DeepResearchError.EmptyTopic;
    }
    let graph = initDeepResearch(alloc, task_id, trimmed) catch return DeepResearchError.OutOfMemory;
    return HarnessRunner.fromGraph(alloc, *graph, "");
}

// ============================================================================
// 3. URL Normalization, Evidence Store & Deduplication
// ============================================================================

fn isTrackingParamName(name: []const u8): bool {
    if (asciiStartsWithIgnoreCase(name, "utm_")) {
        return true;
    }
    if (asciiEqlIgnoreCase(name, "fbclid")) return true;
    if (asciiEqlIgnoreCase(name, "gclid")) return true;
    if (asciiEqlIgnoreCase(name, "mc_cid")) return true;
    if (asciiEqlIgnoreCase(name, "mc_eid")) return true;
    if (asciiEqlIgnoreCase(name, "ref_src")) return true;
    return false;
}

/// Normalizes a URL for deduplication:
/// - Trims whitespace
/// - Lowercases scheme and host
/// - Strips default ports (`:80` for http, `:443` for https)
/// - Strips URL fragment (`#...`)
/// - Strips tracking query params (`utm_*`, `fbclid`, `gclid`, `mc_cid`, `mc_eid`, `ref_src`)
/// - Strips trailing `/` on path
pub fn normalizeUrl(alloc: std.mem.Allocator, raw_url: []const u8): []u8! {
    const trimmed = trimAscii(raw_url);
    if (trimmed.len == 0) {
        return DeepResearchError.EmptyUrl;
    }

    // Strip fragment `#...`
    let no_frag = trimmed;
    let fi: usize = 0;
    while (fi < trimmed.len) {
        if (trimmed[fi] == '#') {
            no_frag = trimmed[0..fi];
            break;
        }
        fi += 1;
    }

    // Split into base (before `?`) and query (after `?`)
    let base = no_frag;
    let query_part: []const u8 = "";
    let qi: usize = 0;
    while (qi < no_frag.len) {
        if (no_frag[qi] == '?') {
            base = no_frag[0..qi];
            query_part = no_frag[qi + 1 .. no_frag.len];
            break;
        }
        qi += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    // Find scheme separator `://`
    let scheme_end: usize = 0;
    let has_scheme = false;
    let si: usize = 0;
    while (si + 2 < base.len) {
        if (base[si] == ':' && base[si + 1] == '/' && base[si + 2] == '/') {
            scheme_end = si;
            has_scheme = true;
            break;
        }
        si += 1;
    }

    let is_http = false;
    let is_https = false;
    let path_start: usize = 0;

    if (has_scheme) {
        const scheme = base[0..scheme_end];
        is_http = asciiEqlIgnoreCase(scheme, "http");
        is_https = asciiEqlIgnoreCase(scheme, "https");

        // Append lowercase scheme + "://"
        let k: usize = 0;
        while (k < scheme.len) {
            appendByte(alloc, *out, toLowerAscii(scheme[k]))?;
            k += 1;
        }
        appendStr(alloc, *out, "://")?;

        // Host runs from scheme_end + 3 to next '/' or end of base
        const host_start = scheme_end + 3;
        let host_end = host_start;
        while (host_end < base.len && base[host_end] != '/') {
            host_end += 1;
        }
        let host_slice = base[host_start..host_end];

        // Strip default port `:80` (http) or `:443` (https)
        if (is_http && host_slice.len > 3 && std.mem.eql(u8, host_slice[host_slice.len - 3 .. host_slice.len], ":80")) {
            host_slice = host_slice[0 .. host_slice.len - 3];
        } else if (is_https && host_slice.len > 4 && std.mem.eql(u8, host_slice[host_slice.len - 4 .. host_slice.len], ":443")) {
            host_slice = host_slice[0 .. host_slice.len - 4];
        }

        let hk: usize = 0;
        while (hk < host_slice.len) {
            appendByte(alloc, *out, toLowerAscii(host_slice[hk]))?;
            hk += 1;
        }
        path_start = host_end;
    }

    // Append path, stripping trailing '/'
    let path_slice = base[path_start..base.len];
    while (path_slice.len > 0 && path_slice[path_slice.len - 1] == '/') {
        path_slice = path_slice[0 .. path_slice.len - 1];
    }
    if (path_slice.len > 0) {
        appendStr(alloc, *out, path_slice)?;
    }

    // Filter query parameters
    if (query_part.len > 0) {
        let first_param = true;
        let pos: usize = 0;
        while (pos < query_part.len) {
            let amp = pos;
            while (amp < query_part.len && query_part[amp] != '&') {
                amp += 1;
            }
            const param = query_part[pos..amp];
            if (param.len > 0) {
                let eq: usize = 0;
                while (eq < param.len && param[eq] != '=') {
                    eq += 1;
                }
                const key = param[0..eq];
                if (!isTrackingParamName(key)) {
                    if (first_param) {
                        appendByte(alloc, *out, '?')?;
                        first_param = false;
                    } else {
                        appendByte(alloc, *out, '&')?;
                    }
                    appendStr(alloc, *out, param)?;
                }
            }
            pos = amp + 1;
        }
    }

    return out.toOwnedSlice(alloc) catch return DeepResearchError.OutOfMemory;
}

/// Extracts the host/domain portion from a normalized or raw URL (without port).
pub fn extractDomain(url: []const u8): []const u8 {
    let start: usize = 0;
    let i: usize = 0;
    while (i + 2 < url.len) {
        if (url[i] == ':' && url[i + 1] == '/' && url[i + 2] == '/') {
            start = i + 3;
            break;
        }
        i += 1;
    }
    let end = start;
    while (end < url.len && url[end] != '/' && url[end] != '?' && url[end] != '#' && url[end] != ':') {
        end += 1;
    }
    return url[start..end];
}

/// A single grounded evidence item stored in `EvidenceStore`.
pub struct EvidenceItem {
    citation_id: u32 = 0,
    url: []u8 = "",
    domain: []u8 = "",
    title: []u8 = "",
    snippet: []u8 = "",
    credibility_score: u8 = 50,
    relevance_score: u8 = 50,
    sub_query_id: u32 = 0,
    content_hash: u64 = 0,

    /// Combined ranking score (`0..=100`): 60% credibility + 40% relevance.
    pub fn rankScore(): u32 {
        return ((_.credibility_score as u32) * 60 + (_.relevance_score as u32) * 40) / 100;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.url);
        _.url = "";
        freeBytes(alloc, _.domain);
        _.domain = "";
        freeBytes(alloc, _.title);
        _.title = "";
        freeBytes(alloc, _.snippet);
        _.snippet = "";
    }
}

/// Deduplicated, credibility-ranked evidence store with token-budgeted LLM brief rendering
/// and deterministic `~init()` / `deinit()` RAII cleanup.
pub struct EvidenceStore {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(EvidenceItem) = .empty,
    next_citation_id: u32 = 1,
    dedup_count: u32 = 0,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator): EvidenceStore {
        return EvidenceStore {
            alloc: alloc,
            items: .empty,
            next_citation_id: 1,
            dedup_count: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.items.items.len) {
                let it = *_.items.items[i];
                it.deinit(_.alloc);
                i += 1;
            }
            _.items.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Adds an evidence item with default relevance (`50`), normalizing its URL and
    /// deduplicating by normalized URL or snippet FNV-1a hash. Returns assigned `citation_id`.
    pub fn addEvidence(
        *_,
        url: []const u8,
        title: []const u8,
        snippet: []const u8,
        credibility_score: u8,
        sub_query_id: u32,
    ): u32! {
        return _.addEvidenceWithRelevance(url, title, snippet, credibility_score, 50, sub_query_id);
    }

    /// Adds an evidence item with explicit credibility (`0..=100`) and relevance (`0..=100`).
    /// Deduplicates by normalized URL or non-empty snippet FNV-1a hash.
    pub fn addEvidenceWithRelevance(
        *_,
        url: []const u8,
        title: []const u8,
        snippet: []const u8,
        credibility_score: u8,
        relevance_score: u8,
        sub_query_id: u32,
    ): u32! {
        const norm_url = normalizeUrl(_.alloc, url)?;
        errdefer freeBytes(_.alloc, norm_url);

        const trimmed_snippet = trimAscii(snippet);
        const c_hash: u64 = if (trimmed_snippet.len > 0) contentFnv1a64(trimmed_snippet) else 0;
        const cred = clampScore(credibility_score);
        const rel = clampScore(relevance_score);

        // Deduplicate by normalized URL or content FNV-1a hash
        let i: usize = 0;
        while (i < _.items.items.len) {
            const existing = _.items.items[i];
            const url_match = std.mem.eql(u8, existing.url, norm_url);
            const hash_match = (c_hash != 0) && (existing.content_hash == c_hash);
            if (url_match || hash_match) {
                if (cred > _.items.items[i].credibility_score) {
                    _.items.items[i].credibility_score = cred;
                }
                if (rel > _.items.items[i].relevance_score) {
                    _.items.items[i].relevance_score = rel;
                }
                freeBytes(_.alloc, norm_url);
                _.dedup_count += 1;
                return existing.citation_id;
            }
            i += 1;
        }

        const dom_slice = extractDomain(norm_url);
        const owned_dom = dupeBytes(_.alloc, dom_slice)?;
        errdefer freeBytes(_.alloc, owned_dom);

        const owned_title = dupeBytes(_.alloc, trimAscii(title))?;
        errdefer freeBytes(_.alloc, owned_title);

        const owned_snippet = dupeBytes(_.alloc, trimmed_snippet)?;
        errdefer freeBytes(_.alloc, owned_snippet);

        const cid = _.next_citation_id;
        _.next_citation_id += 1;

        const item = EvidenceItem {
            citation_id: cid,
            url: norm_url,
            domain: owned_dom,
            title: owned_title,
            snippet: owned_snippet,
            credibility_score: cred,
            relevance_score: rel,
            sub_query_id: sub_query_id,
            content_hash: c_hash,
        };
        _.items.append(_.alloc, item) catch return DeepResearchError.OutOfMemory;
        return cid;
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn deduplicatedCount(): u32 {
        return _.dedup_count;
    }

    pub fn getByCitationId(citation_id: u32): EvidenceItem? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].citation_id == citation_id) {
                return _.items.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn hasCitationId(citation_id: u32): bool {
        return _.getByCitationId(citation_id) != null;
    }

    /// Returns indices into `_.items` sorted descending by `rankScore()`, then
    /// `credibility_score` descending, then `citation_id` ascending.
    pub fn rankedIndices(alloc: std.mem.Allocator): []usize! {
        const n = _.items.items.len;
        if (n == 0) {
            return &.{};
        }
        let idx = alloc.alloc(usize, n) catch return DeepResearchError.OutOfMemory;
        let i: usize = 0;
        while (i < n) {
            idx[i] = i;
            i += 1;
        }

        // Insertion sort (stable & zero extra allocation)
        let k: usize = 1;
        while (k < n) {
            const cur = idx[k];
            const cur_item = _.items.items[cur];
            const cur_score = cur_item.rankScore();
            let j: usize = k;
            while (j > 0) {
                const prev = idx[j - 1];
                const prev_item = _.items.items[prev];
                const prev_score = prev_item.rankScore();
                const should_swap = (cur_score > prev_score) ||
                    (cur_score == prev_score && cur_item.credibility_score > prev_item.credibility_score) ||
                    (cur_score == prev_score && cur_item.credibility_score == prev_item.credibility_score && cur_item.citation_id < prev_item.citation_id);
                if (!should_swap) {
                    break;
                }
                idx[j] = prev;
                j -= 1;
            }
            idx[j] = cur;
            k += 1;
        }
        return idx;
    }

    /// Renders a credibility-ranked, strictly `max_chars`-bounded evidence brief for LLM synthesis.
    pub fn formatEvidenceForLlm(alloc: std.mem.Allocator, max_chars: usize): []u8! {
        if (max_chars == 0 || _.items.items.len == 0) {
            return "";
        }

        const order = _.rankedIndices(alloc)?;
        defer if (order.len > 0) alloc.free(order);

        let full: std.ArrayListUnmanaged(u8) = .empty;
        errdefer full.deinit(alloc);

        let i: usize = 0;
        while (i < order.len) {
            const it = _.items.items[order[i]];
            if (i > 0) {
                appendByte(alloc, *full, '\n')?;
            }
            appendByte(alloc, *full, '[')?;
            appendU32Decimal(alloc, *full, it.citation_id)?;
            appendStr(alloc, *full, "] ")?;
            if (it.title.len > 0) {
                appendStr(alloc, *full, it.title)?;
            } else {
                appendStr(alloc, *full, it.domain)?;
            }
            if (it.domain.len > 0) {
                appendStr(alloc, *full, " (")?;
                appendStr(alloc, *full, it.domain)?;
                appendByte(alloc, *full, ')')?;
            }
            appendStr(alloc, *full, " [credibility=")?;
            appendU32Decimal(alloc, *full, it.credibility_score as u32)?;
            appendStr(alloc, *full, "/100]\nURL: ")?;
            appendStr(alloc, *full, it.url)?;
            if (it.snippet.len > 0) {
                appendStr(alloc, *full, "\nSnippet: ")?;
                appendStr(alloc, *full, it.snippet)?;
            }
            appendByte(alloc, *full, '\n')?;

            // Early exit once we already exceed max_chars
            if (full.items.len > max_chars) {
                break;
            }
            i += 1;
        }

        if (full.items.len <= max_chars) {
            return full.toOwnedSlice(alloc) catch return DeepResearchError.OutOfMemory;
        }

        // Truncate strictly to max_chars with "..." suffix when max_chars >= 3
        let truncated = alloc.alloc(u8, max_chars) catch return DeepResearchError.OutOfMemory;
        if (max_chars < 3) {
            std.mem.copyForwards(u8, truncated, full.items[0..max_chars]);
        } else {
            const keep = max_chars - 3;
            std.mem.copyForwards(u8, truncated[0..keep], full.items[0..keep]);
            truncated[keep] = '.';
            truncated[keep + 1] = '.';
            truncated[keep + 2] = '.';
        }
        full.deinit(alloc);
        return truncated;
    }
}

// ============================================================================
// 4. Citation Grounding Verifier & Bibliography Appender
// ============================================================================

/// Structured audit report produced by `verifyCitations`.
pub struct CitationAudit {
    alloc: std.mem.Allocator,
    total_references: u32 = 0,
    cited_count: u32 = 0,
    valid_citations: std.ArrayListUnmanaged(u32) = .empty,
    invalid_citations: std.ArrayListUnmanaged(u32) = .empty,
    uncited_sources: std.ArrayListUnmanaged(u32) = .empty,
    grounding_score_pct: u8 = 0,
    active: bool = false,

    ~init() {
        if (_.active) {
            _.valid_citations.deinit(_.alloc);
            _.invalid_citations.deinit(_.alloc);
            _.uncited_sources.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn validCount(): usize {
        return _.valid_citations.items.len;
    }

    pub fn invalidCount(): usize {
        return _.invalid_citations.items.len;
    }

    pub fn uncitedCount(): usize {
        return _.uncited_sources.items.len;
    }

    pub fn hasHallucinations(): bool {
        return _.invalid_citations.items.len > 0;
    }

    pub fn isFullyGrounded(): bool {
        return _.invalid_citations.items.len == 0 && _.valid_citations.items.len > 0;
    }
}

fn parseCitationGroup(
    alloc: std.mem.Allocator,
    inner: []const u8,
    ids_out: *std.ArrayListUnmanaged(u32),
): bool! {
    ids_out.clearRetainingCapacity();
    let i: usize = 0;
    let expect_num = true;
    let found_any = false;

    while (i < inner.len) {
        const c = inner[i];
        if (c == ' ' || c == '\t') {
            i += 1;
            continue;
        }
        if (expect_num) {
            if (c < '0' || c > '9') {
                return false;
            }
            let val: u64 = 0;
            while (i < inner.len && inner[i] >= '0' && inner[i] <= '9') {
                val = val * 10 + ((inner[i] - '0') as u64);
                if (val > 0xFFFFFFFF) {
                    return false;
                }
                i += 1;
            }
            ids_out.append(alloc, @as(u32, @intCast(val))) catch return DeepResearchError.OutOfMemory;
            found_any = true;
            expect_num = false;
        } else {
            if (c == ',') {
                expect_num = true;
                i += 1;
            } else {
                return false;
            }
        }
    }

    // Trailing comma like `[1, ]` is not a valid citation group
    if (expect_num || !found_any) {
        return false;
    }
    return true;
}

/// Scans a synthesized Markdown report for inline citations (`[1]`, `[2, 3]`, `[1][4]`),
/// verifies each referenced citation ID against `EvidenceStore`, detects hallucinated
/// out-of-range IDs, identifies uncited sources, and computes `grounding_score_pct` (`0..=100`).
pub fn verifyCitations(
    alloc: std.mem.Allocator,
    report_markdown: []const u8,
    store: *const EvidenceStore,
): CitationAudit! {
    let audit = CitationAudit {
        alloc: alloc,
        total_references: 0,
        cited_count: 0,
        valid_citations: .empty,
        invalid_citations: .empty,
        uncited_sources: .empty,
        grounding_score_pct: 0,
        active: true,
    };
    errdefer audit.deinit();

    let tmp_ids: std.ArrayListUnmanaged(u32) = .empty;
    defer tmp_ids.deinit(alloc);

    let i: usize = 0;
    while (i < report_markdown.len) {
        if (report_markdown[i] == '[') {
            let j: usize = i + 1;
            let closed = false;
            while (j < report_markdown.len) {
                const ch = report_markdown[j];
                if (ch == ']') {
                    closed = true;
                    break;
                }
                if (ch == '[' || ch == '\n' || ch == '\r') {
                    break;
                }
                j += 1;
            }
            if (closed && j > i + 1) {
                // Skip Markdown links like `[1](https://...)`
                const followed_by_paren = (j + 1 < report_markdown.len) && (report_markdown[j + 1] == '(');
                if (!followed_by_paren) {
                    const inner = report_markdown[i + 1 .. j];
                    const is_cit = parseCitationGroup(alloc, inner, *tmp_ids)?;
                    if (is_cit) {
                        let k: usize = 0;
                        while (k < tmp_ids.items.len) {
                            const cid = tmp_ids.items[k];
                            audit.total_references += 1;
                            if (store.hasCitationId(cid)) {
                                if (!containsU32(audit.valid_citations.items, cid)) {
                                    audit.valid_citations.append(alloc, cid) catch return DeepResearchError.OutOfMemory;
                                }
                            } else {
                                if (!containsU32(audit.invalid_citations.items, cid)) {
                                    audit.invalid_citations.append(alloc, cid) catch return DeepResearchError.OutOfMemory;
                                }
                            }
                            k += 1;
                        }
                        i = j + 1;
                        continue;
                    }
                }
            }
        }
        i += 1;
    }

    sortU32Asc(audit.valid_citations.items);
    sortU32Asc(audit.invalid_citations.items);

    // Collect uncited sources from EvidenceStore
    let s_idx: usize = 0;
    while (s_idx < store.items.items.len) {
        const cid = store.items.items[s_idx].citation_id;
        if (!containsU32(audit.valid_citations.items, cid)) {
            audit.uncited_sources.append(alloc, cid) catch return DeepResearchError.OutOfMemory;
        }
        s_idx += 1;
    }
    sortU32Asc(audit.uncited_sources.items);

    const valid_n = audit.valid_citations.items.len;
    const invalid_n = audit.invalid_citations.items.len;
    const total_unique = valid_n + invalid_n;
    audit.cited_count = @as(u32, @intCast(total_unique));

    if (total_unique == 0) {
        audit.grounding_score_pct = if (store.count() == 0) 100 as u8 else 0 as u8;
    } else {
        audit.grounding_score_pct = @as(u8, @intCast((valid_n * 100) / total_unique));
    }

    return audit;
}

/// Appends a clean `## References` Markdown bibliography block to `report_markdown`
/// containing all valid cited sources (or all store sources if none were cited inline).
pub fn appendBibliography(
    alloc: std.mem.Allocator,
    report_markdown: []const u8,
    store: *const EvidenceStore,
): []u8! {
    let audit = verifyCitations(alloc, report_markdown, store)?;
    defer audit.deinit();

    // Trim trailing newlines/spaces from report body
    let body_end = report_markdown.len;
    while (body_end > 0 && (report_markdown[body_end - 1] == '\n' || report_markdown[body_end - 1] == '\r')) {
        body_end -= 1;
    }
    const body = report_markdown[0..body_end];

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    appendStr(alloc, *out, body)?;

    if (store.count() == 0) {
        return out.toOwnedSlice(alloc) catch return DeepResearchError.OutOfMemory;
    }

    appendStr(alloc, *out, "\n\n## References\n")?;

    if (audit.valid_citations.items.len > 0) {
        let i: usize = 0;
        while (i < audit.valid_citations.items.len) {
            const cid = audit.valid_citations.items[i];
            if (it := store.getByCitationId(cid)) {
                appendStr(alloc, *out, "\n- [")?;
                appendU32Decimal(alloc, *out, it.citation_id)?;
                appendStr(alloc, *out, "] ")?;
                if (it.title.len > 0) {
                    appendStr(alloc, *out, it.title)?;
                } else {
                    appendStr(alloc, *out, it.domain)?;
                }
                appendStr(alloc, *out, " — ")?;
                appendStr(alloc, *out, it.url)?;
                if (it.domain.len > 0) {
                    appendStr(alloc, *out, " (")?;
                    appendStr(alloc, *out, it.domain)?;
                    appendByte(alloc, *out, ')')?;
                }
            }
            i += 1;
        }
    } else {
        let i: usize = 0;
        while (i < store.items.items.len) {
            const it = store.items.items[i];
            appendStr(alloc, *out, "\n- [")?;
            appendU32Decimal(alloc, *out, it.citation_id)?;
            appendStr(alloc, *out, "] ")?;
            if (it.title.len > 0) {
                appendStr(alloc, *out, it.title)?;
            } else {
                appendStr(alloc, *out, it.domain)?;
            }
            appendStr(alloc, *out, " — ")?;
            appendStr(alloc, *out, it.url)?;
            if (it.domain.len > 0) {
                appendStr(alloc, *out, " (")?;
                appendStr(alloc, *out, it.domain)?;
                appendByte(alloc, *out, ')')?;
            }
            i += 1;
        }
    }
    appendByte(alloc, *out, '\n')?;

    return out.toOwnedSlice(alloc) catch return DeepResearchError.OutOfMemory;
}
