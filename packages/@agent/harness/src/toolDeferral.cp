// Source: hermes-agent/tools/tool_search.py (forwarding to tools/deferral.py & tools/tool_search_catalog.py)
//
// @agent/harness/toolDeferral — Deferred Tool Schema Catalog (Hot vs Deferred),
// Multi-Signal `tool_search` (Keyword IDF + Tag + Action Synonym + Fuzzy Bigram/Edit Scoring),
// On-Demand Schema Expansion with State Tracking, and Context Token Savings Telemetry.
//
// 100% Pure Safe CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const DEFERRAL_CHARS_PER_TOKEN: usize = 4;
pub const DEFERRAL_DEFAULT_SEARCH_LIMIT: usize = 5;
pub const DEFERRAL_MAX_SEARCH_LIMIT: usize = 50;
pub const DEFERRAL_DEFAULT_LISTING_MAX_TOKENS: usize = 4000;
pub const DEFERRAL_SUMMARY_MAX_CHARS: usize = 80;
pub const DEFERRAL_STRONG_COVERAGE_BPS: u32 = 6000;
pub const DEFERRAL_PARTIAL_COVERAGE_BPS: u32 = 3400;

const WEIGHT_TEXT: u32 = 1;
const WEIGHT_HINT: u32 = 2;
const WEIGHT_PARAM: u32 = 2;
const WEIGHT_NAME: u32 = 3;
const WEIGHT_TAG: u32 = 3;

pub err ToolDeferralError {
    OutOfMemory,
    EmptyToolName,
    DuplicateTool,
    ToolNotFound,
    ToolNotDeferred,
    InvalidLimit,
}

// ============================================================================
// 0. Internal RAII String, Tokenization, Stemming & Fuzzy Helpers (Zero-Unsafe)
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return ToolDeferralError.OutOfMemory;
}

fn appendStr(out: *OwnedStr, src: []const u8): void! {
    if (src.len == 0) return;
    out.appendSlice(src) catch return ToolDeferralError.OutOfMemory;
}

fn appendByte(out: *OwnedStr, b: u8): void! {
    out.appendByte(b) catch return ToolDeferralError.OutOfMemory;
}

fn appendUsizeDec(out: *OwnedStr, value: usize): void! {
    let buf: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch return ToolDeferralError.OutOfMemory;
    appendStr(out, rendered)?;
}

fn asciiLower(c: u8): u8 { return if (c >= 'A' && c <= 'Z') c + 32 else c; }
fn isAsciiAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }
fn isAsciiAlnum(c: u8): bool { return isAsciiAlpha(c) || isAsciiDigit(c); }
fn isAsciiUpper(c: u8): bool { return c >= 'A' && c <= 'Z'; }
fn isAsciiLower(c: u8): bool { return c >= 'a' && c <= 'z'; }

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

/// Estimates token count via the standard chars/4 ceiling rule.
pub fn estimateSchemaTokens(text: []const u8): usize {
    if (text.len == 0) return 0;
    return (text.len + DEFERRAL_CHARS_PER_TOKEN - 1) / DEFERRAL_CHARS_PER_TOKEN;
}

fn isStopWord(w: []const u8): bool {
    if (w.len <= 1) return true;
    const stops: [34][]const u8 = [
        "an", "the", "my", "our", "your", "this", "that", "to", "of", "for",
        "in", "on", "at", "with", "from", "by", "and", "or", "me", "it",
        "is", "are", "be", "can", "how", "what", "which", "into", "about",
        "via", "using", "use", "mcp", "tool",
    ];
    let i: usize = 0;
    while (i < stops.len) : (i += 1) {
        if (std.mem.eql(u8, w, stops[i])) return true;
    }
    return false;
}

/// Lightweight deterministic English suffix stemmer (zero external C deps).
fn stemWordSlice(w: []const u8): []const u8 {
    if (w.len > 5 && std.mem.endsWith(u8, w, "ing")) return w[0 .. w.len - 3];
    if (w.len > 4 && std.mem.endsWith(u8, w, "ies")) return w[0 .. w.len - 3];
    if (w.len > 4 && std.mem.endsWith(u8, w, "ed")) return w[0 .. w.len - 2];
    if (w.len > 4 && std.mem.endsWith(u8, w, "es")) return w[0 .. w.len - 2];
    if (w.len > 3 && w[w.len - 1] == 's' && w[w.len - 2] != 's') return w[0 .. w.len - 1];
    return w;
}

/// Returns a canonical action synonym group ID (1..10), or 0 if not an action verb.
fn actionGroupId(stem: []const u8): u8 {
    if (std.mem.eql(u8, stem, "list") || std.mem.eql(u8, stem, "show") || std.mem.eql(u8, stem, "enumerat") || std.mem.eql(u8, stem, "brows")) return 1;
    if (std.mem.eql(u8, stem, "get") || std.mem.eql(u8, stem, "fetch") || std.mem.eql(u8, stem, "read") || std.mem.eql(u8, stem, "view") || std.mem.eql(u8, stem, "open")) return 2;
    if (std.mem.eql(u8, stem, "find") || std.mem.eql(u8, stem, "search") || std.mem.eql(u8, stem, "quer") || std.mem.eql(u8, stem, "lookup")) return 3;
    if (std.mem.eql(u8, stem, "creat") || std.mem.eql(u8, stem, "create") || std.mem.eql(u8, stem, "add") || std.mem.eql(u8, stem, "new") || std.mem.eql(u8, stem, "mak") || std.mem.eql(u8, stem, "generat")) return 4;
    if (std.mem.eql(u8, stem, "updat") || std.mem.eql(u8, stem, "update") || std.mem.eql(u8, stem, "edit") || std.mem.eql(u8, stem, "modif") || std.mem.eql(u8, stem, "patch")) return 5;
    if (std.mem.eql(u8, stem, "delet") || std.mem.eql(u8, stem, "delete") || std.mem.eql(u8, stem, "remov") || std.mem.eql(u8, stem, "remove") || std.mem.eql(u8, stem, "trash")) return 6;
    if (std.mem.eql(u8, stem, "send") || std.mem.eql(u8, stem, "post") || std.mem.eql(u8, stem, "deliver")) return 7;
    if (std.mem.eql(u8, stem, "run") || std.mem.eql(u8, stem, "execut") || std.mem.eql(u8, stem, "exec") || std.mem.eql(u8, stem, "invok")) return 8;
    if (std.mem.eql(u8, stem, "download") || std.mem.eql(u8, stem, "pull") || std.mem.eql(u8, stem, "export") || std.mem.eql(u8, stem, "sav")) return 9;
    if (std.mem.eql(u8, stem, "upload") || std.mem.eql(u8, stem, "push") || std.mem.eql(u8, stem, "import") || std.mem.eql(u8, stem, "deploy")) return 10;
    return 0;
}

/// Returns the suffix after the last `"__"` (e.g. `mcp__github__create_issue` -> `create_issue`).
fn toolNameTail(name: []const u8): []const u8 {
    if (name.len < 2) return name;
    let i: usize = name.len - 1;
    while (i > 0) : (i -= 1) {
        if (name[i] == '_' && name[i - 1] == '_') {
            return name[i + 1 .. name.len];
        }
    }
    return name;
}

/// Extracts the first sentence (clipped to `DEFERRAL_SUMMARY_MAX_CHARS`).
fn extractShortDesc(alloc: std.mem.Allocator, desc: []const u8): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    let prev_space = true;
    while (i < desc.len && out.length() < DEFERRAL_SUMMARY_MAX_CHARS) : (i += 1) {
        const c = desc[i];
        const is_sp = c == ' ' || c == '\t' || c == '\r' || c == '\n';
        if (is_sp) {
            if (!prev_space) {
                appendByte(&out, ' ')?;
                prev_space = true;
            }
            continue;
        }
        appendByte(&out, c)?;
        prev_space = false;
        if ((c == '.' || c == '!' || c == '?') && (i + 1 == desc.len || desc[i + 1] == ' ' || desc[i + 1] == '\n')) {
            break;
        }
    }
    return out;
}

/// Bounded Levenshtein edit distance (max 64 bytes per token) for fuzzy matching.
fn boundedEditDistance(a: []const u8, b: []const u8): usize {
    const la = if (a.len > 63) 63 else a.len;
    const lb = if (b.len > 63) 63 else b.len;
    if (la == 0) return lb;
    if (lb == 0) return la;

    let prev: [64]usize = [0; 64];
    let curr: [64]usize = [0; 64];
    let j: usize = 0;
    while (j <= lb) : (j += 1) {
        prev[j] = j;
    }

    let i: usize = 1;
    while (i <= la) : (i += 1) {
        curr[0] = i;
        j = 1;
        while (j <= lb) : (j += 1) {
            const cost: usize = if (a[i - 1] == b[j - 1]) 0 else 1;
            let best = prev[j] + 1;
            if (curr[j - 1] + 1 < best) best = curr[j - 1] + 1;
            if (prev[j - 1] + cost < best) best = prev[j - 1] + cost;
            curr[j] = best;
        }
        j = 0;
        while (j <= lb) : (j += 1) {
            prev[j] = curr[j];
        }
    }
    return prev[lb];
}

/// Fuzzy similarity score in basis points (0..10000) between two lowercase tokens.
fn fuzzyTokenSimilarityBps(query_tok: []const u8, cand_tok: []const u8): u32 {
    if (query_tok.len == 0 || cand_tok.len == 0) return 0;
    if (std.mem.eql(u8, query_tok, cand_tok)) return 10000;
    if (query_tok.len >= 3 && std.mem.startsWith(u8, cand_tok, query_tok)) return 8500;
    if (query_tok.len >= 3 && std.mem.indexOf(u8, cand_tok, query_tok) != null) return 7000;

    const max_len = if (query_tok.len > cand_tok.len) query_tok.len else cand_tok.len;
    if (max_len < 3) return 0;
    const dist = boundedEditDistance(query_tok, cand_tok);
    if (dist > 2 || dist >= max_len) return 0;
    return (((max_len - dist) * 10000) / max_len) as u32;
}

/// Splits camelCase/snake_case/kebab-case text into lowercase stemmed tokens.
fn tokenizeIntoMap(
    alloc: std.mem.Allocator,
    text: []const u8,
    weight: u32,
    field_weights: *ManagedStringMap<u32>,
    token_list: *ManagedVec<OwnedStr>,
): void! {
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !isAsciiAlnum(text[i])) : (i += 1) {}
        if (i >= text.len) break;

        let tok = OwnedStr.init(alloc);
        defer tok.deinit();

        const start = i;
        while (i < text.len && isAsciiAlnum(text[i])) {
            if (i > start && isAsciiUpper(text[i]) && isAsciiLower(text[i - 1])) {
                break;
            }
            appendByte(&tok, asciiLower(text[i]))?;
            i += 1;
        }

        const raw = tok.asSlice();
        if (raw.len == 0 || isStopWord(raw)) continue;
        const stemmed = stemWordSlice(raw);
        if (stemmed.len == 0) continue;

        const existing = field_weights.get(stemmed);
        if (existing == null) {
            field_weights.put(stemmed, weight) catch return ToolDeferralError.OutOfMemory;
            let owned_tok = dupStr(alloc, stemmed)?;
            errdefer owned_tok.deinit();
            token_list.push(move owned_tok) catch return ToolDeferralError.OutOfMemory;
        } else if (weight > existing.?) {
            field_weights.put(stemmed, weight) catch return ToolDeferralError.OutOfMemory;
        }
    }
}

// ============================================================================
// 1. Public Enums, Specs & Result Types
// ============================================================================

pub enum ToolLoadTier: u8 {
    Hot = 0,
    Deferred = 1,
    Bridge = 2,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Hot => "hot",
            .Deferred => "deferred",
            .Bridge => "bridge",
        };
    }
}

pub enum ToolSourceKind: u8 {
    Core = 0,
    Mcp = 1,
    Plugin = 2,
    Connector = 3,
    Other = 4,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Core => "core",
            .Mcp => "mcp",
            .Plugin => "plugin",
            .Connector => "connector",
            .Other => "other",
        };
    }
}

pub enum SearchMatchTier: u8 {
    Exact = 0,
    Strong = 1,
    Partial = 2,
    Fuzzy = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Exact => "exact",
            .Strong => "strong",
            .Partial => "partial",
            .Fuzzy => "fuzzy",
        };
    }
}

pub enum SearchOutcome: u8 {
    Found = 0,
    Partial = 1,
    AlreadyHot = 2,
    None = 3,

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Found => "found",
            .Partial => "partial",
            .AlreadyHot => "already_hot",
            .None => "none",
        };
    }
}

pub enum CatalogListingForm: u8 {
    Full = 0,
    Names = 1,
    Summary = 2,
    None = 3,
}

pub struct ToolSchemaSpec {
    pub name: []const u8,
    pub description: []const u8,
    pub schema_json: []const u8,
    pub source_kind: ToolSourceKind = .Other,
    pub source_name: []const u8 = "",
    pub search_hint: []const u8 = "",
    pub tags: []const []const u8 = &.{},
    pub param_names: []const []const u8 = &.{},
    pub tier: ToolLoadTier = .Deferred,
}

pub struct ToolCatalogEntryView {
    pub name: []const u8,
    pub description: []const u8,
    pub schema_json: []const u8,
    pub source_kind: ToolSourceKind,
    pub source_name: []const u8,
    pub search_hint: []const u8,
    pub tier: ToolLoadTier,
    pub expanded: bool,
    pub schema_tokens: usize,
    pub stub_tokens: usize,
    pub expand_count: u32,
}

pub struct ToolSearchHit {
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub source_name: OwnedStr,
    pub match_tier: SearchMatchTier,
    pub score_bps: u32,
    pub coverage_bps: u32,
    pub fuzzy_bonus_bps: u32,
    pub is_expanded: bool,
    pub schema_tokens: usize,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.name.deinit();
            _.description.deinit();
            _.source_name.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn nameSlice(): []const u8 { return _.name.asSlice(); }
    pub fn descriptionSlice(): []const u8 { return _.description.asSlice(); }
    pub fn sourceSlice(): []const u8 { return _.source_name.asSlice(); }
}

pub struct ToolSearchResult {
    pub outcome: SearchOutcome = .None,
    pub hits: ManagedVec<ToolSearchHit>,
    pub already_hot_names: ManagedVec<OwnedStr>,
    pub total_candidates: usize = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.hits.items.len) : (i += 1) {
                _.hits.items[i].deinit();
            }
            _.hits.deinit();
            let j: usize = 0;
            while (j < _.already_hot_names.items.len) : (j += 1) {
                _.already_hot_names.items[j].deinit();
            }
            _.already_hot_names.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn len(): usize { return _.hits.items.len; }
}

pub struct ExpandedSchemaResult {
    pub name: OwnedStr,
    pub schema_json: OwnedStr,
    pub newly_expanded: bool = false,
    pub schema_tokens: usize = 0,
    pub total_expanded_tools: usize = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.name.deinit();
            _.schema_json.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn nameSlice(): []const u8 { return _.name.asSlice(); }
    pub fn schemaSlice(): []const u8 { return _.schema_json.asSlice(); }
}

pub struct DeferralTokenStats {
    pub total_tools: usize = 0,
    pub hot_tools: usize = 0,
    pub deferred_tools: usize = 0,
    pub expanded_tools: usize = 0,
    pub unexpanded_tools: usize = 0,
    pub full_eager_tokens: usize = 0,
    pub active_context_tokens: usize = 0,
    pub saved_tokens: usize = 0,
    pub savings_bps: u32 = 0,
}

pub struct CatalogListing {
    pub text: OwnedStr,
    pub form: CatalogListingForm = .None,
    pub estimated_tokens: usize = 0,
    pub tools_listed: usize = 0,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.text.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn asSlice(): []const u8 { return _.text.asSlice(); }
}

// ============================================================================
// 2. Internal Stored Entry & Candidate Scoring
// ============================================================================

struct StoredToolEntry {
    name: OwnedStr,
    description: OwnedStr,
    short_desc: OwnedStr,
    schema_json: OwnedStr,
    source_kind: ToolSourceKind,
    source_name: OwnedStr,
    search_hint: OwnedStr,
    tags: ManagedVec<OwnedStr>,
    field_weights: ManagedStringMap<u32>,
    tokens: ManagedVec<OwnedStr>,
    tier: ToolLoadTier,
    expanded: bool,
    schema_tokens: usize,
    stub_tokens: usize,
    expand_count: u32,
    active: bool = true,

    fn deinit(*_) {
        if (_.active) {
            _.field_weights.deinit();
            let i: usize = 0;
            while (i < _.tokens.items.len) : (i += 1) { _.tokens.items[i].deinit(); }
            _.tokens.deinit();
            let j: usize = 0;
            while (j < _.tags.items.len) : (j += 1) { _.tags.items[j].deinit(); }
            _.tags.deinit();
            _.name.deinit();
            _.description.deinit();
            _.short_desc.deinit();
            _.schema_json.deinit();
            _.source_name.deinit();
            _.search_hint.deinit();
            _.active = false;
        }
    }

    fn toView(): ToolCatalogEntryView {
        return ToolCatalogEntryView {
            name: _.name.asSlice(),
            description: _.description.asSlice(),
            schema_json: _.schema_json.asSlice(),
            source_kind: _.source_kind,
            source_name: _.source_name.asSlice(),
            search_hint: _.search_hint.asSlice(),
            tier: _.tier,
            expanded: _.expanded,
            schema_tokens: _.schema_tokens,
            stub_tokens: _.stub_tokens,
            expand_count: _.expand_count,
        };
    }

    fn hasActionGroup(group_id: u8): bool {
        if (group_id == 0) return false;
        let i: usize = 0;
        while (i < _.tokens.items.len) : (i += 1) {
            if (actionGroupId(_.tokens.items[i].asSlice()) == group_id) return true;
        }
        return false;
    }

    fn hasTagMatch(q_tok: []const u8): bool {
        let i: usize = 0;
        while (i < _.tags.items.len) : (i += 1) {
            const tag = _.tags.items[i].asSlice();
            if (eqlIgnoreCase(tag, q_tok)) return true;
            if (q_tok.len >= 3 && tag.len >= q_tok.len && eqlIgnoreCase(tag[0..q_tok.len], q_tok)) return true;
        }
        return false;
    }
}

struct RankedCandidate {
    entry_idx: usize,
    tier: SearchMatchTier,
    score_bps: u32,
    coverage_bps: u32,
    fuzzy_bonus_bps: u32,
}

// ============================================================================
// 3. Deferred Tool Schema Catalog (`ToolDeferralCatalog`)
// ============================================================================

pub struct ToolDeferralCatalog {
    alloc: std.mem.Allocator,
    entries: ManagedVec<StoredToolEntry>,
    name_index: ManagedStringMap<usize>,
    doc_freq: ManagedStringMap<u32>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ToolDeferralCatalog {
        return ToolDeferralCatalog {
            alloc: alloc,
            entries: ManagedVec<StoredToolEntry>.init(alloc),
            name_index: ManagedStringMap<usize>.init(alloc),
            doc_freq: ManagedStringMap<u32>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.doc_freq.deinit();
            _.name_index.deinit();
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                _.entries.items[i].deinit();
            }
            _.entries.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn len(): usize { return _.entries.items.len; }

    /// Registers a tool with explicit load tier (`.Hot`, `.Deferred`, or `.Bridge`).
    pub fn registerTool(*_, spec: ToolSchemaSpec): void! {
        if (spec.name.len == 0) return ToolDeferralError.EmptyToolName;
        if (_.name_index.contains(spec.name)) return ToolDeferralError.DuplicateTool;

        let name = dupStr(_.alloc, spec.name)?;
        errdefer name.deinit();
        let desc = dupStr(_.alloc, spec.description)?;
        errdefer desc.deinit();
        let short_desc = extractShortDesc(_.alloc, spec.description)?;
        errdefer short_desc.deinit();
        let schema_json = dupStr(_.alloc, spec.schema_json)?;
        errdefer schema_json.deinit();
        let source_name = dupStr(_.alloc, spec.source_name)?;
        errdefer source_name.deinit();
        let search_hint = dupStr(_.alloc, spec.search_hint)?;
        errdefer search_hint.deinit();

        let tags = ManagedVec<OwnedStr>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < tags.items.len) : (k += 1) { tags.items[k].deinit(); }
            tags.deinit();
        }

        let field_weights = ManagedStringMap<u32>.init(_.alloc);
        errdefer field_weights.deinit();
        let tokens = ManagedVec<OwnedStr>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < tokens.items.len) : (k += 1) { tokens.items[k].deinit(); }
            tokens.deinit();
        }

        tokenizeIntoMap(_.alloc, spec.description, WEIGHT_TEXT, &field_weights, &tokens)?;
        tokenizeIntoMap(_.alloc, spec.source_name, WEIGHT_TEXT, &field_weights, &tokens)?;
        tokenizeIntoMap(_.alloc, spec.search_hint, WEIGHT_HINT, &field_weights, &tokens)?;

        let p: usize = 0;
        while (p < spec.param_names.len) : (p += 1) {
            tokenizeIntoMap(_.alloc, spec.param_names[p], WEIGHT_PARAM, &field_weights, &tokens)?;
        }

        let t: usize = 0;
        while (t < spec.tags.len) : (t += 1) {
            let tag_copy = dupStr(_.alloc, spec.tags[t])?;
            errdefer tag_copy.deinit();
            tags.push(move tag_copy) catch return ToolDeferralError.OutOfMemory;
            tokenizeIntoMap(_.alloc, spec.tags[t], WEIGHT_TAG, &field_weights, &tokens)?;
        }

        tokenizeIntoMap(_.alloc, spec.name, WEIGHT_NAME, &field_weights, &tokens)?;
        tokenizeIntoMap(_.alloc, toolNameTail(spec.name), WEIGHT_NAME, &field_weights, &tokens)?;

        const schema_toks = estimateSchemaTokens(spec.schema_json);
        // Stub line: "- <name>: <short_desc>\n"
        const stub_chars = 4 + spec.name.len + short_desc.length();
        const stub_toks = (stub_chars + DEFERRAL_CHARS_PER_TOKEN - 1) / DEFERRAL_CHARS_PER_TOKEN;

        let entry = StoredToolEntry {
            name: move name,
            description: move desc,
            short_desc: move short_desc,
            schema_json: move schema_json,
            source_kind: spec.source_kind,
            source_name: move source_name,
            search_hint: move search_hint,
            tags: move tags,
            field_weights: move field_weights,
            tokens: move tokens,
            tier: spec.tier,
            expanded: false,
            schema_tokens: schema_toks,
            stub_tokens: stub_toks,
            expand_count: 0,
            active: true,
        };
        errdefer entry.deinit();

        // Update corpus document frequencies for IDF weighting.
        if (spec.tier == .Deferred) {
            let tk: usize = 0;
            while (tk < entry.tokens.items.len) : (tk += 1) {
                const key = entry.tokens.items[tk].asSlice();
                const cur = _.doc_freq.get(key) orelse 0;
                _.doc_freq.put(key, cur + 1) catch return ToolDeferralError.OutOfMemory;
            }
        }

        const idx = _.entries.items.len;
        _.entries.push(move entry) catch return ToolDeferralError.OutOfMemory;
        _.name_index.put(spec.name, idx) catch return ToolDeferralError.OutOfMemory;
    }

    /// Auto-classifies a tool: Core tools stay `.Hot` unless `force_defer` is true;
    /// MCP / Plugin / Connector tools default to `.Deferred`.
    pub fn classifyAndRegister(*_, spec: ToolSchemaSpec, force_defer: bool): void! {
        let adjusted = spec;
        if (spec.tier != .Bridge) {
            if (force_defer) {
                adjusted.tier = .Deferred;
            } else if (spec.source_kind == .Core) {
                adjusted.tier = .Hot;
            } else {
                adjusted.tier = .Deferred;
            }
        }
        _.registerTool(adjusted)?;
    }

    pub fn getEntry(name: []const u8): ToolCatalogEntryView? {
        const idx = _.name_index.get(name) orelse return null;
        return _.entries.items[idx].toView();
    }

    pub fn isHot(name: []const u8): bool {
        const idx = _.name_index.get(name) orelse return false;
        return _.entries.items[idx].tier == .Hot;
    }

    pub fn isDeferred(name: []const u8): bool {
        const idx = _.name_index.get(name) orelse return false;
        return _.entries.items[idx].tier == .Deferred;
    }

    pub fn isExpanded(name: []const u8): bool {
        const idx = _.name_index.get(name) orelse return false;
        return _.entries.items[idx].expanded;
    }

    /// Expands a deferred tool's full JSON schema on demand and tracks expansion state.
    pub fn expandSchema(*_, name: []const u8): ExpandedSchemaResult! {
        const idx = _.name_index.get(name) orelse return ToolDeferralError.ToolNotFound;
        let entry = &_.entries.items[idx];

        let newly_expanded = false;
        if (entry.tier == .Deferred && !entry.expanded) {
            entry.expanded = true;
            newly_expanded = true;
        }
        entry.expand_count += 1;

        let n_copy = dupStr(_.alloc, entry.name.asSlice())?;
        errdefer n_copy.deinit();
        let s_copy = dupStr(_.alloc, entry.schema_json.asSlice())?;
        errdefer s_copy.deinit();

        const stats = _.tokenStats();
        return ExpandedSchemaResult {
            name: move n_copy,
            schema_json: move s_copy,
            newly_expanded: newly_expanded,
            schema_tokens: entry.schema_tokens,
            total_expanded_tools: stats.expanded_tools,
            active: true,
        };
    }

    /// Collapses a previously expanded deferred tool back to stub-only state.
    pub fn collapseTool(*_, name: []const u8): bool {
        const idx = _.name_index.get(name) orelse return false;
        let entry = &_.entries.items[idx];
        if (entry.tier != .Deferred || !entry.expanded) return false;
        entry.expanded = false;
        return true;
    }

    /// Resets all deferred tool expansion states (e.g., on context compaction).
    pub fn resetExpansions(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].expanded = false;
        }
    }

    /// Computes live context token savings statistics across hot, deferred, and expanded tools.
    pub fn tokenStats(): DeferralTokenStats {
        let stats = DeferralTokenStats {};
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = &_.entries.items[i];
            stats.total_tools += 1;
            stats.full_eager_tokens += e.schema_tokens;
            switch (e.tier) {
                .Hot, .Bridge => {
                    stats.hot_tools += 1;
                    stats.active_context_tokens += e.schema_tokens;
                },
                .Deferred => {
                    stats.deferred_tools += 1;
                    if (e.expanded) {
                        stats.expanded_tools += 1;
                        stats.active_context_tokens += e.schema_tokens;
                    } else {
                        stats.unexpanded_tools += 1;
                        stats.active_context_tokens += e.stub_tokens;
                    }
                },
            }
        }
        if (stats.full_eager_tokens > stats.active_context_tokens) {
            stats.saved_tokens = stats.full_eager_tokens - stats.active_context_tokens;
            stats.savings_bps = ((stats.saved_tokens * 10000) / stats.full_eager_tokens) as u32;
        }
        return stats;
    }

    /// Searches deferred tools by keyword IDF coverage, tag matching, action synonyms,
    /// and fuzzy typo similarity. Also detects when the query targets an already-hot tool.
    pub fn search(*_, query: []const u8, limit_in: usize): ToolSearchResult! {
        if (limit_in == 0) return ToolDeferralError.InvalidLimit;
        const limit = if (limit_in > DEFERRAL_MAX_SEARCH_LIMIT) DEFERRAL_MAX_SEARCH_LIMIT else limit_in;

        let res = ToolSearchResult {
            outcome: .None,
            hits: ManagedVec<ToolSearchHit>.init(_.alloc),
            already_hot_names: ManagedVec<OwnedStr>.init(_.alloc),
            total_candidates: 0,
            active: true,
        };
        errdefer res.deinit();

        // 1. Tokenize query
        let q_weights = ManagedStringMap<u32>.init(_.alloc);
        defer q_weights.deinit();
        let q_tokens = ManagedVec<OwnedStr>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < q_tokens.items.len) : (k += 1) { q_tokens.items[k].deinit(); }
            q_tokens.deinit();
        }
        tokenizeIntoMap(_.alloc, query, 1, &q_weights, &q_tokens)?;

        let deferred_count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].tier == .Deferred) deferred_count += 1;
        }
        res.total_candidates = deferred_count;

        // 2. Check exact deferred match vs exact hot match first (matches Hermes resolve_search)
        let exact_deferred_idx: usize? = null;
        let exact_hot_idx: usize? = null;
        i = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = &_.entries.items[i];
            const is_exact = eqlIgnoreCase(e.name.asSlice(), query) ||
                eqlIgnoreCase(toolNameTail(e.name.asSlice()), query);
            if (!is_exact) continue;
            if (e.tier == .Deferred && exact_deferred_idx == null) {
                exact_deferred_idx = i;
            } else if (e.tier == .Hot && exact_hot_idx == null) {
                exact_hot_idx = i;
            }
        }
        if (exact_deferred_idx == null) {
            if (hot_i := exact_hot_idx) {
                let hot_name = dupStr(_.alloc, _.entries.items[hot_i].name.asSlice())?;
                errdefer hot_name.deinit();
                res.already_hot_names.push(move hot_name) catch return ToolDeferralError.OutOfMemory;
                res.outcome = .AlreadyHot;
                return res;
            }
        }

        // 3. Score all deferred tools
        let candidates = ManagedVec<RankedCandidate>.init(_.alloc);
        defer candidates.deinit();

        i = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = &_.entries.items[i];
            if (e.tier != .Deferred) continue;
            const is_exact = eqlIgnoreCase(e.name.asSlice(), query) ||
                eqlIgnoreCase(toolNameTail(e.name.asSlice()), query);

            if (is_exact) {
                candidates.push(RankedCandidate {
                    entry_idx: i,
                    tier: .Exact,
                    score_bps: 10000,
                    coverage_bps: 10000,
                    fuzzy_bonus_bps: 0,
                }) catch return ToolDeferralError.OutOfMemory;
                continue;
            }

            if (q_tokens.items.len == 0) continue;

            let total_q_weight: u32 = 0;
            let matched_q_weight: u32 = 0;
            let relevance_acc: u32 = 0;
            let fuzzy_acc: u32 = 0;
            let tag_hits: u32 = 0;

            let qt: usize = 0;
            while (qt < q_tokens.items.len) : (qt += 1) {
                const qtok = q_tokens.items[qt].asSlice();
                const df = _.doc_freq.get(qtok) orelse 0;
                // Integer IDF weight in range [25..100]: rarer terms score higher.
                const idf_w: u32 = if (deferred_count <= 1 || df == 0) 100 else (
                    if (df >= deferred_count) 25 else (25 + (((deferred_count - df) * 75) / deferred_count) as u32)
                );
                total_q_weight += idf_w;

                if (e.hasTagMatch(qtok)) {
                    tag_hits += 1;
                }

                if (fw := e.field_weights.get(qtok)) {
                    matched_q_weight += idf_w;
                    relevance_acc += idf_w * fw;
                } else {
                    const ag = actionGroupId(qtok);
                    if (ag != 0 && e.hasActionGroup(ag)) {
                        matched_q_weight += (idf_w * 85) / 100;
                        relevance_acc += (idf_w * 2 * 70) / 100;
                    } else {
                        // Fuzzy fallback against entry tokens
                        let best_sim: u32 = 0;
                        let et: usize = 0;
                        while (et < e.tokens.items.len) : (et += 1) {
                            const sim = fuzzyTokenSimilarityBps(qtok, e.tokens.items[et].asSlice());
                            if (sim > best_sim) best_sim = sim;
                        }
                        if (best_sim >= 6000) {
                            const contrib = (idf_w * best_sim) / 10000;
                            matched_q_weight += (contrib * 80) / 100;
                            fuzzy_acc += best_sim;
                            relevance_acc += contrib;
                        }
                    }
                }
            }

            if (matched_q_weight == 0 && tag_hits == 0) continue;

            const coverage_bps: u32 = if (total_q_weight > 0) ((matched_q_weight * 10000) / total_q_weight) else 0;
            const fuzzy_bonus_bps: u32 = if (q_tokens.items.len > 0) (fuzzy_acc / (q_tokens.items.len as u32)) else 0;
            const tag_bonus: u32 = tag_hits * 600;
            const rel_bonus: u32 = if (total_q_weight > 0) ((relevance_acc * 1000) / total_q_weight) else 0;
            const raw_score = coverage_bps + rel_bonus + tag_bonus;
            const score_bps = if (raw_score > 9999) 9999 else raw_score;

            let match_tier = SearchMatchTier.Fuzzy;
            if (coverage_bps >= DEFERRAL_STRONG_COVERAGE_BPS) {
                match_tier = .Strong;
            } else if (coverage_bps >= DEFERRAL_PARTIAL_COVERAGE_BPS || tag_hits > 0) {
                match_tier = .Partial;
            } else if (fuzzy_bonus_bps >= 6000) {
                match_tier = .Fuzzy;
            } else {
                continue;
            }

            candidates.push(RankedCandidate {
                entry_idx: i,
                tier: match_tier,
                score_bps: score_bps,
                coverage_bps: coverage_bps,
                fuzzy_bonus_bps: fuzzy_bonus_bps,
            }) catch return ToolDeferralError.OutOfMemory;
        }

        // 3. Deterministic insertion sort (tier asc, score desc, coverage desc, name len asc, name asc)
        let a: usize = 1;
        while (a < candidates.items.len) : (a += 1) {
            const key = candidates.items[a];
            let b = a;
            while (b > 0) {
                const prev = candidates.items[b - 1];
                const better = isCandidateBetter(key, prev, &_.entries);
                if (!better) break;
                candidates.items[b] = prev;
                b -= 1;
            }
            candidates.items[b] = key;
        }

        // 4. Populate result hits up to `limit`
        const take = if (candidates.items.len < limit) candidates.items.len else limit;
        let has_strong = false;
        let h: usize = 0;
        while (h < take) : (h += 1) {
            const c = candidates.items[h];
            const e = &_.entries.items[c.entry_idx];
            if (c.tier == .Exact || c.tier == .Strong) has_strong = true;

            let hn = dupStr(_.alloc, e.name.asSlice())?;
            errdefer hn.deinit();
            let hd = dupStr(_.alloc, e.short_desc.asSlice())?;
            errdefer hd.deinit();
            let hs = dupStr(_.alloc, e.source_name.asSlice())?;
            errdefer hs.deinit();

            let hit = ToolSearchHit {
                name: move hn,
                description: move hd,
                source_name: move hs,
                match_tier: c.tier,
                score_bps: c.score_bps,
                coverage_bps: c.coverage_bps,
                fuzzy_bonus_bps: c.fuzzy_bonus_bps,
                is_expanded: e.expanded,
                schema_tokens: e.schema_tokens,
                active: true,
            };
            errdefer hit.deinit();
            res.hits.push(move hit) catch return ToolDeferralError.OutOfMemory;
        }

        if (has_strong) {
            res.outcome = .Found;
        } else if (res.hits.items.len > 0) {
            res.outcome = .Partial;
        } else if (hot_i := exact_hot_idx) {
            let hot_name = dupStr(_.alloc, _.entries.items[hot_i].name.asSlice())?;
            errdefer hot_name.deinit();
            res.already_hot_names.push(move hot_name) catch return ToolDeferralError.OutOfMemory;
            res.outcome = .AlreadyHot;
        } else {
            res.outcome = .None;
        }

        return res;
    }

    /// Renders a deterministic, byte-stable catalog listing of unexpanded deferred tools
    /// within `max_tokens`, degrading gracefully: Full -> Names -> Summary -> None.
    pub fn renderCatalogListing(*_, max_tokens: usize): CatalogListing! {
        let indices = ManagedVec<usize>.init(_.alloc);
        defer indices.deinit();

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].tier == .Deferred) {
                indices.push(i) catch return ToolDeferralError.OutOfMemory;
            }
        }

        // Deterministic lexicographical sort by tool name for prompt-cache stability.
        let a: usize = 1;
        while (a < indices.items.len) : (a += 1) {
            const key_idx = indices.items[a];
            let b = a;
            while (b > 0) {
                const prev_name = _.entries.items[indices.items[b - 1]].name.asSlice();
                const key_name = _.entries.items[key_idx].name.asSlice();
                if (std.mem.order(u8, key_name, prev_name) != .lt) break;
                indices.items[b] = indices.items[b - 1];
                b -= 1;
            }
            indices.items[b] = key_idx;
        }

        if (indices.items.len == 0 || max_tokens == 0) {
            return CatalogListing {
                text: OwnedStr.init(_.alloc),
                form: .None,
                estimated_tokens: 0,
                tools_listed: 0,
                active: true,
            };
        }

        // Single reusable buffer with one final move: Full -> Names -> Summary -> None
        let buf = OwnedStr.init(_.alloc);
        errdefer buf.deinit();
        let chosen_form = CatalogListingForm.None;
        let chosen_toks: usize = 0;
        let chosen_count: usize = 0;

        // Try Full form: "- <name>: <short_desc>\n"
        i = 0;
        while (i < indices.items.len) : (i += 1) {
            const e = &_.entries.items[indices.items[i]];
            appendStr(&buf, "- ")?;
            appendStr(&buf, e.name.asSlice())?;
            if (e.short_desc.length() > 0) {
                appendStr(&buf, ": ")?;
                appendStr(&buf, e.short_desc.asSlice())?;
            }
            appendByte(&buf, '\n')?;
        }
        const full_toks = estimateSchemaTokens(buf.asSlice());
        if (full_toks <= max_tokens) {
            chosen_form = .Full;
            chosen_toks = full_toks;
            chosen_count = indices.items.len;
        } else {
            // Try Names-only form: "- <name>\n"
            buf.clearRetainingCapacity();
            i = 0;
            while (i < indices.items.len) : (i += 1) {
                const e = &_.entries.items[indices.items[i]];
                appendStr(&buf, "- ")?;
                appendStr(&buf, e.name.asSlice())?;
                appendByte(&buf, '\n')?;
            }
            const names_toks = estimateSchemaTokens(buf.asSlice());
            if (names_toks <= max_tokens) {
                chosen_form = .Names;
                chosen_toks = names_toks;
                chosen_count = indices.items.len;
            } else {
                // Try Summary form
                buf.clearRetainingCapacity();
                appendStr(&buf, "Deferred catalog (")?;
                appendUsizeDec(&buf, indices.items.len)?;
                appendStr(&buf, " tools — discover via `tool_search`)\n")?;
                const sum_toks = estimateSchemaTokens(buf.asSlice());
                if (sum_toks <= max_tokens) {
                    chosen_form = .Summary;
                    chosen_toks = sum_toks;
                    chosen_count = indices.items.len;
                } else {
                    buf.clearRetainingCapacity();
                }
            }
        }

        return CatalogListing {
            text: move buf,
            form: chosen_form,
            estimated_tokens: chosen_toks,
            tools_listed: chosen_count,
            active: true,
        };
    }
}

fn isCandidateBetter(a: RankedCandidate, b: RankedCandidate, entries: *const ManagedVec<StoredToolEntry>): bool {
    const ta = @intFromEnum(a.tier);
    const tb = @intFromEnum(b.tier);
    if (ta != tb) return ta < tb;
    if (a.score_bps != b.score_bps) return a.score_bps > b.score_bps;
    if (a.coverage_bps != b.coverage_bps) return a.coverage_bps > b.coverage_bps;
    const na = entries.items[a.entry_idx].name.asSlice();
    const nb = entries.items[b.entry_idx].name.asSlice();
    if (na.len != nb.len) return na.len < nb.len;
    return std.mem.order(u8, na, nb) == .lt;
}
