// @agent/harness/experienceLedger — Self-Evolving ExperienceLedger & DomainLibrary
// Inspired by Google Harness2 harnessing-level recursion (`library.py`).
// Enforces evidence-backed `(cue, lesson, evidence)` triplets, per-domain indexing,
// cue matching with hit-count reinforcement, superseding lineage, and domain compaction.
// 100% Pure-CP, Zero-FFI, Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const MAX_CONFIDENCE_BPS: u16 = 10000;

pub err ExperienceLedgerError {
    OutOfMemory,
    EmptyDomain,
    EmptyCue,
    EmptyLesson,
    EmptyEvidence,
    EntryNotFound,
    EntryAlreadySuperseded,
    InvalidConfidence,
}

// ============================================================================
// 1. Public Vocabulary & Views
// ============================================================================

pub enum ExperienceStatus: u8 {
    Active = 0,
    Superseded = 1,
    Archived = 2,

    pub static fn fromU8(v: u8): ExperienceStatus? {
        return switch (v) {
            0 => .Active,
            1 => .Superseded,
            2 => .Archived,
            else => null,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Active => "active",
            .Superseded => "superseded",
            .Archived => "archived",
        };
    }

    pub fn isActive(): bool { return _ == .Active; }
}

pub struct ExperienceEntry {
    pub id: []const u8 = "",
    pub domain: []const u8 = "",
    pub cue: []const u8 = "",
    pub lesson: []const u8 = "",
    pub evidence: []const u8 = "",
    pub confidence_bps: u16 = 0,
    pub hit_count: u32 = 0,
    pub status: ExperienceStatus = .Active,
    pub superseded_by: []const u8 = "",
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
}

pub struct ExperienceMatch {
    pub entry: ExperienceEntry,
    pub score: u64 = 0,
}

pub struct ExperienceList {
    pub items: ManagedVec<ExperienceEntry>,

    pub static fn init(alloc: std.mem.Allocator): ExperienceList {
        return ExperienceList { items: ManagedVec<ExperienceEntry>.init(alloc) };
    }

    pub fn count(): usize { return _.items.items.len; }

    pub fn at(idx: usize): ExperienceEntry? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    ~init() { _.items.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

pub struct ExperienceMatchList {
    pub items: ManagedVec<ExperienceMatch>,

    pub static fn init(alloc: std.mem.Allocator): ExperienceMatchList {
        return ExperienceMatchList { items: ManagedVec<ExperienceMatch>.init(alloc) };
    }

    pub fn count(): usize { return _.items.items.len; }

    pub fn at(idx: usize): ExperienceMatch? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    ~init() { _.items.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

pub struct CompactionReport {
    pub total_before: usize = 0,
    pub kept_active: usize = 0,
    pub archived_superseded: usize = 0,
    pub archived_low_confidence: usize = 0,
    pub archived_overflow: usize = 0,
    pub total_after_active: usize = 0,
}

pub struct DomainStats {
    pub active_count: usize = 0,
    pub superseded_count: usize = 0,
    pub archived_count: usize = 0,
    pub total_hits: u64 = 0,
    pub avg_confidence_bps: u16 = 0,
}

// ============================================================================
// 2. Internal Owned Storage
// ============================================================================

struct StoredExperienceEntry {
    id: OwnedStr,
    domain: OwnedStr,
    cue: OwnedStr,
    lesson: OwnedStr,
    evidence: OwnedStr,
    confidence_bps: u16,
    hit_count: u32,
    status: ExperienceStatus,
    superseded_by: OwnedStr,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_) {
        _.id.deinit();
        _.domain.deinit();
        _.cue.deinit();
        _.lesson.deinit();
        _.evidence.deinit();
        _.superseded_by.deinit();
    }

    fn toView(): ExperienceEntry {
        return ExperienceEntry {
            id: _.id.asSlice(),
            domain: _.domain.asSlice(),
            cue: _.cue.asSlice(),
            lesson: _.lesson.asSlice(),
            evidence: _.evidence.asSlice(),
            confidence_bps: _.confidence_bps,
            hit_count: _.hit_count,
            status: _.status,
            superseded_by: _.superseded_by.asSlice(),
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
        };
    }
}

struct DomainBucket {
    domain: OwnedStr,
    entry_indices: ManagedVec<usize>,

    fn deinit(*_) {
        _.domain.deinit();
        _.entry_indices.deinit();
    }
}

struct ScoredIndex {
    entry_idx: usize,
    score: u64,
    confidence_bps: u16,
    hit_count: u32,
    updated_at_ms: i64,
}

// ============================================================================
// 3. Internal Validation, Matching & Formatting Helpers
// ============================================================================

fn trimAscii(src: []const u8): []const u8 {
    return std.mem.trim(u8, src, " \t\r\n");
}

fn validateTriplet(
    domain: []const u8,
    cue: []const u8,
    lesson: []const u8,
    evidence: []const u8,
    confidence_bps: u16,
): void! {
    if (trimAscii(domain).len == 0) return ExperienceLedgerError.EmptyDomain;
    if (trimAscii(cue).len == 0) return ExperienceLedgerError.EmptyCue;
    if (trimAscii(lesson).len == 0) return ExperienceLedgerError.EmptyLesson;
    if (trimAscii(evidence).len == 0) return ExperienceLedgerError.EmptyEvidence;
    if (confidence_bps > MAX_CONFIDENCE_BPS) return ExperienceLedgerError.InvalidConfidence;
}

fn dupLedgerStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return ExperienceLedgerError.OutOfMemory;
}

fn replaceLedgerStr(dst: *OwnedStr, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return ExperienceLedgerError.OutOfMemory;
    }
}

fn appendBytes(dst: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        dst.appendSlice(src) catch return ExperienceLedgerError.OutOfMemory;
    }
}

fn appendU64(dst: *OwnedBytes, val: u64): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return ExperienceLedgerError.OutOfMemory;
    appendBytes(dst, text)?;
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isTokenSep(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
        c == ',' || c == '.' || c == ';' || c == ':' ||
        c == '/' || c == '\\' || c == '(' || c == ')' ||
        c == '[' || c == ']' || c == '{' || c == '}' ||
        c == '"' || c == '\'' || c == '|' || c == '?' || c == '!';
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return false;
    if (needle.len > haystack.len) return false;
    const max_start = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= max_start) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn computeMatchScore(cue: []const u8, lesson: []const u8, query_text: []const u8): u64 {
    const q = trimAscii(query_text);
    if (q.len == 0) return 1;

    let points: u64 = 0;
    if (containsIgnoreCase(cue, q) || containsIgnoreCase(q, cue)) {
        points += 4000;
    }
    if (containsIgnoreCase(lesson, q)) {
        points += 1500;
    }

    // Token-level keyword overlap
    let pos: usize = 0;
    while (pos < q.len) {
        while (pos < q.len && isTokenSep(q[pos])) : (pos += 1) {}
        const start = pos;
        while (pos < q.len && !isTokenSep(q[pos])) : (pos += 1) {}
        if (pos > start) {
            const tok = q[start..pos];
            if (tok.len >= 2) {
                if (containsIgnoreCase(cue, tok)) points += 1200;
                if (containsIgnoreCase(lesson, tok)) points += 400;
            }
        }
    }
    return points;
}

fn isBetterCandidate(a: ScoredIndex, b: ScoredIndex): bool {
    if (a.score != b.score) return a.score > b.score;
    if (a.confidence_bps != b.confidence_bps) return a.confidence_bps > b.confidence_bps;
    if (a.hit_count != b.hit_count) return a.hit_count > b.hit_count;
    return a.updated_at_ms > b.updated_at_ms;
}

fn sortScoredDesc(items: []ScoredIndex) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && isBetterCandidate(key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

// ============================================================================
// 4. ExperienceLedger & DomainLibrary
// ============================================================================

pub struct ExperienceLedger {
    alloc: std.mem.Allocator,
    entries: ManagedVec<StoredExperienceEntry>,
    id_index: ManagedStringMap<usize>,
    domains: ManagedVec<DomainBucket>,
    domain_index: ManagedStringMap<usize>,
    next_seq: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ExperienceLedger {
        return ExperienceLedger {
            alloc: alloc,
            entries: ManagedVec<StoredExperienceEntry>.init(alloc),
            id_index: ManagedStringMap<usize>.init(alloc),
            domains: ManagedVec<DomainBucket>.init(alloc),
            domain_index: ManagedStringMap<usize>.init(alloc),
            next_seq: 1,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.id_index.deinit();
            _.domain_index.deinit();
            let di: usize = 0;
            while (di < _.domains.items.len) : (di += 1) { _.domains.items[di].deinit(); }
            _.domains.deinit();
            let ei: usize = 0;
            while (ei < _.entries.items.len) : (ei += 1) { _.entries.items[ei].deinit(); }
            _.entries.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn entryCount(): usize { return _.entries.items.len; }
    pub fn domainCount(): usize { return _.domains.items.len; }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].status == .Active) cnt += 1;
        }
        return cnt;
    }

    fn ensureDomainBucket(*_, domain: []const u8): usize! {
        if (bidx := _.domain_index.get(domain)) {
            return bidx;
        }
        let owned_domain = dupLedgerStr(_.alloc, domain)?;
        errdefer owned_domain.deinit();
        let idx_vec = ManagedVec<usize>.init(_.alloc);
        errdefer idx_vec.deinit();

        const new_bidx = _.domains.items.len;
        _.domains.push(DomainBucket {
            domain: move owned_domain,
            entry_indices: move idx_vec,
        }) catch return ExperienceLedgerError.OutOfMemory;

        _.domain_index.put(domain, new_bidx) catch {
            _.domains.items[new_bidx].deinit();
            * = _.domains.pop();
            return ExperienceLedgerError.OutOfMemory;
        };
        return new_bidx;
    }

    fn makeEntryId(*_, alloc: std.mem.Allocator): OwnedStr! {
        let buf: [40]u8 = undefined;
        const id_text = std.fmt.bufPrint(&buf, "exp-{d}", .{_.next_seq}) catch return ExperienceLedgerError.OutOfMemory;
        return dupLedgerStr(alloc, id_text);
    }

    /// Records a new evidence-backed `(cue, lesson, evidence)` experience entry.
    /// Rejects empty `domain`, `cue`, `lesson`, or `evidence` with typed errors.
    pub fn recordExperience(
        *_,
        alloc: std.mem.Allocator,
        domain: []const u8,
        cue: []const u8,
        lesson: []const u8,
        evidence: []const u8,
        confidence_bps: u16,
        now_ms: i64,
    ): OwnedStr! {
        validateTriplet(domain, cue, lesson, evidence, confidence_bps)?;

        const dom_clean = trimAscii(domain);
        const cue_clean = trimAscii(cue);
        const lesson_clean = trimAscii(lesson);
        const ev_clean = trimAscii(evidence);

        let entry_id = _.makeEntryId(_.alloc)?;
        errdefer entry_id.deinit();
        let ret_id = dupLedgerStr(alloc, entry_id.asSlice())?;
        errdefer ret_id.deinit();

        let owned_domain = dupLedgerStr(_.alloc, dom_clean)?;
        errdefer owned_domain.deinit();
        let owned_cue = dupLedgerStr(_.alloc, cue_clean)?;
        errdefer owned_cue.deinit();
        let owned_lesson = dupLedgerStr(_.alloc, lesson_clean)?;
        errdefer owned_lesson.deinit();
        let owned_ev = dupLedgerStr(_.alloc, ev_clean)?;
        errdefer owned_ev.deinit();
        let owned_sup = OwnedStr.init(_.alloc);
        errdefer owned_sup.deinit();

        const bidx = _.ensureDomainBucket(dom_clean)?;
        const new_idx = _.entries.items.len;

        _.entries.push(StoredExperienceEntry {
            id: move entry_id,
            domain: move owned_domain,
            cue: move owned_cue,
            lesson: move owned_lesson,
            evidence: move owned_ev,
            confidence_bps: confidence_bps,
            hit_count: 0,
            status: .Active,
            superseded_by: move owned_sup,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
        }) catch return ExperienceLedgerError.OutOfMemory;

        _.id_index.put(_.entries.items[new_idx].id.asSlice(), new_idx) catch {
            _.entries.items[new_idx].deinit();
            * = _.entries.pop();
            return ExperienceLedgerError.OutOfMemory;
        };

        _.domains.items[bidx].entry_indices.push(new_idx) catch return ExperienceLedgerError.OutOfMemory;
        _.next_seq += 1;
        return move ret_id;
    }

    pub fn getEntry(entry_id: []const u8): ExperienceEntry? {
        const idx = _.id_index.get(entry_id) orelse return null;
        return _.entries.items[idx].toView();
    }

    /// Queries entries belonging to `domain` (or all domains when `domain` is empty).
    pub fn queryByDomain(
        alloc: std.mem.Allocator,
        domain: []const u8,
        include_inactive: bool,
    ): ExperienceList! {
        let out = ExperienceList.init(alloc);
        errdefer out.deinit();

        const dom_clean = trimAscii(domain);
        if (dom_clean.len == 0) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                if (!include_inactive && _.entries.items[i].status != .Active) continue;
                out.items.push(_.entries.items[i].toView()) catch return ExperienceLedgerError.OutOfMemory;
            }
        } else if (bidx := _.domain_index.get(dom_clean)) {
            const indices = _.domains.items[bidx].entry_indices.items;
            let i: usize = 0;
            while (i < indices.len) : (i += 1) {
                const eidx = indices[i];
                if (!include_inactive && _.entries.items[eidx].status != .Active) continue;
                out.items.push(_.entries.items[eidx].toView()) catch return ExperienceLedgerError.OutOfMemory;
            }
        }
        return move out;
    }

    /// Matches active entries against `query_text` (scoped to `domain`, or cross-domain if `domain` is empty),
    /// ranks by keyword/substring match + `confidence_bps` + `hit_count`, and increments `hit_count` on matches.
    pub fn matchCues(
        *_,
        alloc: std.mem.Allocator,
        domain: []const u8,
        query_text: []const u8,
        max_results: usize,
    ): ExperienceMatchList! {
        let out = ExperienceMatchList.init(alloc);
        errdefer out.deinit();

        let candidates = ManagedVec<ScoredIndex>.init(_.alloc);
        defer candidates.deinit();

        const dom_clean = trimAscii(domain);
        const q_clean = trimAscii(query_text);

        if (dom_clean.len == 0) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                const item = &_.entries.items[i];
                if (item.status != .Active) continue;
                const match_pts = computeMatchScore(item.cue.asSlice(), item.lesson.asSlice(), q_clean);
                if (q_clean.len > 0 && match_pts == 0) continue;
                const total_score = match_pts * 100000 + (item.confidence_bps as u64) * 10 + (item.hit_count as u64);
                candidates.push(ScoredIndex {
                    entry_idx: i,
                    score: total_score,
                    confidence_bps: item.confidence_bps,
                    hit_count: item.hit_count,
                    updated_at_ms: item.updated_at_ms,
                }) catch return ExperienceLedgerError.OutOfMemory;
            }
        } else if (bidx := _.domain_index.get(dom_clean)) {
            const indices = _.domains.items[bidx].entry_indices.items;
            let i: usize = 0;
            while (i < indices.len) : (i += 1) {
                const eidx = indices[i];
                const item = &_.entries.items[eidx];
                if (item.status != .Active) continue;
                const match_pts = computeMatchScore(item.cue.asSlice(), item.lesson.asSlice(), q_clean);
                if (q_clean.len > 0 && match_pts == 0) continue;
                const total_score = match_pts * 100000 + (item.confidence_bps as u64) * 10 + (item.hit_count as u64);
                candidates.push(ScoredIndex {
                    entry_idx: eidx,
                    score: total_score,
                    confidence_bps: item.confidence_bps,
                    hit_count: item.hit_count,
                    updated_at_ms: item.updated_at_ms,
                }) catch return ExperienceLedgerError.OutOfMemory;
            }
        }

        sortScoredDesc(candidates.items);

        const limit = if (max_results > 0 && max_results < candidates.items.len) max_results else candidates.items.len;
        let k: usize = 0;
        while (k < limit) : (k += 1) {
            const eidx = candidates.items[k].entry_idx;
            _.entries.items[eidx].hit_count += 1;
            out.items.push(ExperienceMatch {
                entry: _.entries.items[eidx].toView(),
                score: candidates.items[k].score,
            }) catch return ExperienceLedgerError.OutOfMemory;
        }
        return move out;
    }

    /// Supersedes an existing entry with an improved evidence-backed entry in the same domain,
    /// marking the old entry `Superseded` and linking `superseded_by` to the new entry's ID.
    pub fn supersedeEntry(
        *_,
        alloc: std.mem.Allocator,
        old_id: []const u8,
        new_cue: []const u8,
        new_lesson: []const u8,
        new_evidence: []const u8,
        confidence_bps: u16,
        now_ms: i64,
    ): OwnedStr! {
        const old_idx = _.id_index.get(old_id) orelse return ExperienceLedgerError.EntryNotFound;
        if (_.entries.items[old_idx].status == .Superseded) {
            return ExperienceLedgerError.EntryAlreadySuperseded;
        }

        let dom_copy = dupLedgerStr(_.alloc, _.entries.items[old_idx].domain.asSlice())?;
        defer dom_copy.deinit();

        let new_id = _.recordExperience(
            alloc,
            dom_copy.asSlice(),
            new_cue,
            new_lesson,
            new_evidence,
            confidence_bps,
            now_ms,
        )?;
        errdefer new_id.deinit();

        _.entries.items[old_idx].status = .Superseded;
        replaceLedgerStr(*_.entries.items[old_idx].superseded_by, new_id.asSlice())?;
        _.entries.items[old_idx].updated_at_ms = now_ms;
        return move new_id;
    }

    pub fn archiveEntry(*_, entry_id: []const u8, now_ms: i64): void! {
        const idx = _.id_index.get(entry_id) orelse return ExperienceLedgerError.EntryNotFound;
        _.entries.items[idx].status = .Archived;
        _.entries.items[idx].updated_at_ms = now_ms;
    }

    /// Compacts a domain by archiving `Superseded` entries, pruning low-confidence active entries
    /// below `min_confidence_bps`, and capping remaining active entries to `max_active` (if > 0).
    pub fn compactDomain(
        *_,
        domain: []const u8,
        min_confidence_bps: u16,
        max_active: usize,
        now_ms: i64,
    ): CompactionReport! {
        let report = CompactionReport {};
        const dom_clean = trimAscii(domain);
        if (dom_clean.len == 0) return ExperienceLedgerError.EmptyDomain;

        const bidx = _.domain_index.get(dom_clean) orelse return report;
        const indices = _.domains.items[bidx].entry_indices.items;
        report.total_before = indices.len;

        let active_candidates = ManagedVec<ScoredIndex>.init(_.alloc);
        defer active_candidates.deinit();

        let i: usize = 0;
        while (i < indices.len) : (i += 1) {
            const eidx = indices[i];
            const item = &_.entries.items[eidx];
            if (item.status == .Superseded) {
                _.entries.items[eidx].status = .Archived;
                _.entries.items[eidx].updated_at_ms = now_ms;
                report.archived_superseded += 1;
            } else if (item.status == .Active) {
                if (item.confidence_bps < min_confidence_bps) {
                    _.entries.items[eidx].status = .Archived;
                    _.entries.items[eidx].updated_at_ms = now_ms;
                    report.archived_low_confidence += 1;
                } else {
                    const rank_score = (item.confidence_bps as u64) * 1000 + (item.hit_count as u64);
                    active_candidates.push(ScoredIndex {
                        entry_idx: eidx,
                        score: rank_score,
                        confidence_bps: item.confidence_bps,
                        hit_count: item.hit_count,
                        updated_at_ms: item.updated_at_ms,
                    }) catch return ExperienceLedgerError.OutOfMemory;
                }
            }
        }

        sortScoredDesc(active_candidates.items);

        if (max_active > 0 && active_candidates.items.len > max_active) {
            let k: usize = max_active;
            while (k < active_candidates.items.len) : (k += 1) {
                const eidx = active_candidates.items[k].entry_idx;
                _.entries.items[eidx].status = .Archived;
                _.entries.items[eidx].updated_at_ms = now_ms;
                report.archived_overflow += 1;
            }
            report.kept_active = max_active;
            report.total_after_active = max_active;
        } else {
            report.kept_active = active_candidates.items.len;
            report.total_after_active = active_candidates.items.len;
        }
        return report;
    }

    pub fn domainStats(domain: []const u8): DomainStats {
        let stats = DomainStats {};
        const dom_clean = trimAscii(domain);
        const bidx = _.domain_index.get(dom_clean) orelse return stats;
        const indices = _.domains.items[bidx].entry_indices.items;

        let conf_sum: u64 = 0;
        let i: usize = 0;
        while (i < indices.len) : (i += 1) {
            const item = &_.entries.items[indices[i]];
            stats.total_hits += item.hit_count as u64;
            switch (item.status) {
                .Active => {
                    stats.active_count += 1;
                    conf_sum += item.confidence_bps as u64;
                },
                .Superseded => stats.superseded_count += 1,
                .Archived => stats.archived_count += 1,
            }
        }
        if (stats.active_count > 0) {
            stats.avg_confidence_bps = (conf_sum / (stats.active_count as u64)) as u16;
        }
        return stats;
    }

    /// Renders top active domain lessons as a compact Markdown digest ready to inject
    /// directly into `HarnessSpec.setComponent(.Memory, ...)`.
    pub fn renderDomainLessons(
        alloc: std.mem.Allocator,
        domain: []const u8,
        limit: usize,
    ): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        let ranked = ManagedVec<ScoredIndex>.init(alloc);
        defer ranked.deinit();

        const dom_clean = trimAscii(domain);
        if (dom_clean.len == 0) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                const item = &_.entries.items[i];
                if (item.status != .Active) continue;
                ranked.push(ScoredIndex {
                    entry_idx: i,
                    score: (item.confidence_bps as u64) * 1000 + (item.hit_count as u64),
                    confidence_bps: item.confidence_bps,
                    hit_count: item.hit_count,
                    updated_at_ms: item.updated_at_ms,
                }) catch return ExperienceLedgerError.OutOfMemory;
            }
        } else if (bidx := _.domain_index.get(dom_clean)) {
            const indices = _.domains.items[bidx].entry_indices.items;
            let i: usize = 0;
            while (i < indices.len) : (i += 1) {
                const eidx = indices[i];
                const item = &_.entries.items[eidx];
                if (item.status != .Active) continue;
                ranked.push(ScoredIndex {
                    entry_idx: eidx,
                    score: (item.confidence_bps as u64) * 1000 + (item.hit_count as u64),
                    confidence_bps: item.confidence_bps,
                    hit_count: item.hit_count,
                    updated_at_ms: item.updated_at_ms,
                }) catch return ExperienceLedgerError.OutOfMemory;
            }
        }

        sortScoredDesc(ranked.items);

        appendBytes(*out, "# Domain Lessons: ")?;
        appendBytes(*out, if (dom_clean.len > 0) dom_clean else "all")?;
        appendBytes(*out, "\n")?;

        if (ranked.items.len == 0) {
            appendBytes(*out, "(no active lessons)\n")?;
        } else {
            const take = if (limit > 0 && limit < ranked.items.len) limit else ranked.items.len;
            let k: usize = 0;
            while (k < take) : (k += 1) {
                const item = &_.entries.items[ranked.items[k].entry_idx];
                appendBytes(*out, "- [")?;
                appendBytes(*out, item.id.asSlice())?;
                appendBytes(*out, "] (conf_bps=")?;
                appendU64(*out, item.confidence_bps as u64)?;
                appendBytes(*out, ", hits=")?;
                appendU64(*out, item.hit_count as u64)?;
                appendBytes(*out, ")\n  - Cue: ")?;
                appendBytes(*out, item.cue.asSlice())?;
                appendBytes(*out, "\n  - Lesson: ")?;
                appendBytes(*out, item.lesson.asSlice())?;
                appendBytes(*out, "\n  - Evidence: ")?;
                appendBytes(*out, item.evidence.asSlice())?;
                appendBytes(*out, "\n")?;
            }
        }
        return move out;
    }
}

pub type DomainLibrary = ExperienceLedger;
