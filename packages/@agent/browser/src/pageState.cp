// @agent/browser/pageState — Viewport Scroll Summary, Page State Snapshot/Diff,
// Screenshot Frame Deduplicator & Compliance-First Browser Agent System Prompt.
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub const MAX_TRACKED_FRAMES: usize = 16;

pub err PageStateError {
    OutOfMemory,
}

/// Compact viewport & scroll geometry passed alongside the pruned A11y tree.
pub struct ViewportSummary {
    pub url: []const u8 = "",
    pub title: []const u8 = "",
    pub scroll_y: u32 = 0,
    pub viewport_height: u32 = 720,
    pub document_height: u32 = 720,

    /// Percentage of scrollable document height traversed (0..100).
    pub fn scrollPercent(): u32 {
        if (_.document_height <= _.viewport_height) return 100;
        const max_scroll = _.document_height - _.viewport_height;
        const clamped = if (_.scroll_y > max_scroll) max_scroll else _.scroll_y;
        return @intCast((@as(u64, clamped) * 100) / @as(u64, max_scroll));
    }

    /// Number of remaining full viewport screens below the current fold (rounded up).
    pub fn viewportsBelow(): u32 {
        if (_.viewport_height == 0) return 0;
        const bottom = @as(u64, _.scroll_y) + @as(u64, _.viewport_height);
        const doc_h = @as(u64, _.document_height);
        if (bottom >= doc_h) return 0;
        const rem = doc_h - bottom;
        const vp_h = @as(u64, _.viewport_height);
        return @intCast((rem + vp_h - 1) / vp_h);
    }

    /// Formats a token-efficient 1-line page header for LLM context injection.
    pub fn formatPageHeader(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice("[PAGE] title=\"") catch return PageStateError.OutOfMemory;
        out.appendSlice(_.title) catch return PageStateError.OutOfMemory;
        out.appendSlice("\" url=\"") catch return PageStateError.OutOfMemory;
        out.appendSlice(_.url) catch return PageStateError.OutOfMemory;
        out.appendFmt(
            "\" scroll={d}% below={d}vp",
            .{ _.scrollPercent(), _.viewportsBelow() },
        ) catch return PageStateError.OutOfMemory;
        return out;
    }
}

/// Classification of the observed transition between two page state snapshots.
pub enum PageChangeKind: u8 {
    Unchanged = 0,
    Scrolled = 1,
    DomMutated = 2,
    Navigated = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Unchanged => "no_change",
            .Scrolled => "scrolled",
            .DomMutated => "page_changed",
            .Navigated => "navigated",
        };
    }
}

/// Lightweight snapshot of page state captured before/after a browser action
/// for deterministic transition detection without full DOM serialization.
pub struct PageStateSnapshot {
    pub url: []const u8 = "",
    pub title: []const u8 = "",
    pub doc_token: u64 = 0,
    pub mutation_seq: u64 = 0,
    pub content_hash: u64 = 0,
    pub scroll_y: u32 = 0,
    pub viewport_height: u32 = 720,
    pub document_height: u32 = 720,
    pub interactive_count: u32 = 0,
    pub has_file_input: bool = false,
    pub ready_complete: bool = true,

    pub fn toViewportSummary(): ViewportSummary {
        return ViewportSummary {
            url: _.url,
            title: _.title,
            scroll_y: _.scroll_y,
            viewport_height: _.viewport_height,
            document_height: _.document_height,
        };
    }
}

/// Structured diff between two consecutive `PageStateSnapshot` observations.
pub struct PageStateDiff {
    pub kind: PageChangeKind = .Unchanged,
    pub url_changed: bool = false,
    pub title_changed: bool = false,
    pub doc_changed: bool = false,
    pub dom_mutated: bool = false,
    pub content_changed: bool = false,
    pub scroll_delta: i64 = 0,
    pub interactive_delta: i64 = 0,

    pub fn hasChanged(): bool {
        return _.kind != PageChangeKind.Unchanged;
    }

    pub fn formatSummary(alloc: std.mem.Allocator, after_url: []const u8): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        switch (_.kind) {
            .Navigated => {
                out.appendSlice("navigated to ") catch return PageStateError.OutOfMemory;
                out.appendSlice(after_url) catch return PageStateError.OutOfMemory;
            },
            .DomMutated => {
                out.appendFmt(
                    "page changed (elements {d})",
                    .{_.interactive_delta},
                ) catch return PageStateError.OutOfMemory;
            },
            .Scrolled => {
                out.appendFmt(
                    "scrolled ({d}px)",
                    .{_.scroll_delta},
                ) catch return PageStateError.OutOfMemory;
            },
            .Unchanged => {
                out.appendSlice("no change") catch return PageStateError.OutOfMemory;
            },
        }
        return out;
    }
}

/// Computes the deterministic state diff between `before` and `after` page snapshots.
pub fn diffPageState(before: PageStateSnapshot, after: PageStateSnapshot): PageStateDiff {
    const url_changed = !std.mem.eql(u8, before.url, after.url);
    const title_changed = !std.mem.eql(u8, before.title, after.title);
    const doc_changed = (before.doc_token != 0 && after.doc_token != 0 && before.doc_token != after.doc_token);
    const dom_mutated = (before.mutation_seq != after.mutation_seq) || (before.interactive_count != after.interactive_count);
    const content_changed = (before.content_hash != after.content_hash);
    const scroll_delta: i64 = @as(i64, after.scroll_y) - @as(i64, before.scroll_y);
    const interactive_delta: i64 = @as(i64, after.interactive_count) - @as(i64, before.interactive_count);

    let kind = PageChangeKind.Unchanged;
    if (url_changed || doc_changed) {
        kind = PageChangeKind.Navigated;
    } else if (dom_mutated || content_changed || title_changed) {
        kind = PageChangeKind.DomMutated;
    } else if (scroll_delta != 0) {
        kind = PageChangeKind.Scrolled;
    }

    return PageStateDiff {
        kind: kind,
        url_changed: url_changed,
        title_changed: title_changed,
        doc_changed: doc_changed,
        dom_mutated: dom_mutated,
        content_changed: content_changed,
        scroll_delta: scroll_delta,
        interactive_delta: interactive_delta,
    };
}

/// FNV-1a 64-bit hash used for deterministic zero-heap screenshot frame deduplication.
pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= @as(u64, data[i]);
        h = h *% 1099511628211;
    }
    return h;
}

/// Fixed-capacity ring deduplicator preventing redundant PNG screenshots from flooding
/// VLM token budgets or frame event streams.
pub struct ScreenshotDeduplicator {
    hashes: [MAX_TRACKED_FRAMES]u64 = [0; MAX_TRACKED_FRAMES],
    count: usize = 0,
    cursor: usize = 0,
    pub total_seen: u64 = 0,
    pub total_suppressed: u64 = 0,

    pub static fn init(): ScreenshotDeduplicator {
        return ScreenshotDeduplicator {};
    }

    pub fn reset(*_) {
        _.count = 0;
        _.cursor = 0;
        _.total_seen = 0;
        _.total_suppressed = 0;
    }

    /// Returns true if `png_bytes` is distinct from the last `MAX_TRACKED_FRAMES` emitted frames
    /// and records its hash; returns false if it is a duplicate (incrementing `total_suppressed`).
    pub fn shouldEmitFrame(*_, png_bytes: []const u8): bool {
        _.total_seen += 1;
        if (png_bytes.len == 0) {
            _.total_suppressed += 1;
            return false;
        }
        const digest = fnv1a64(png_bytes);
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (_.hashes[i] == digest) {
                _.total_suppressed += 1;
                return false;
            }
        }
        _.hashes[_.cursor] = digest;
        _.cursor = (_.cursor + 1) % MAX_TRACKED_FRAMES;
        if (_.count < MAX_TRACKED_FRAMES) {
            _.count += 1;
        }
        return true;
    }
}

/// Builds a concise, compliance-first system prompt for browser-use agents.
pub fn formatBrowserAgentSystemPrompt(
    alloc: std.mem.Allocator,
    max_steps: u32,
    allowed_domain: []const u8,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendFmt(
        "You are a CapSurf browser agent (budget: {d} steps). " ++
        "Always inspect the compact [1..N] Accessibility Tree before acting, and re-index after any navigation. " ++
        "Never guess blind coordinates when an element ref exists. " ++
        "If you encounter a login wall, 2FA prompt, payment confirmation, or human verification gate, " ++
        "IMMEDIATELY pause with AwaitHuman handoff — never attempt to bypass access controls. " ++
        "Cite only real URLs archived in the evidence ledger.",
        .{max_steps},
    ) catch return PageStateError.OutOfMemory;
    if (allowed_domain.len > 0) {
        out.appendSlice(" Restrict navigation to domain: ") catch return PageStateError.OutOfMemory;
        out.appendSlice(allowed_domain) catch return PageStateError.OutOfMemory;
        out.appendByte('.') catch return PageStateError.OutOfMemory;
    }
    return out;
}
