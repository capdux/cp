// Source: Absorbed from /data/dev/capcode/src/opencode/core/nativeFusionTools.cp | Synced: 2026-12-26
// @cap/patch — Aider-style SEARCH/REPLACE tolerant block patch engine.
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub err AiderPatchError {
    MalformedBlock,
    SearchBlockNotFound,
    OutOfMemory,
}

pub struct AiderSearchReplaceBlock {
    pub search: []const u8,
    pub replace: []const u8,
}

pub struct AiderApplyResult {
    pub content: OwnedBytes,
    pub blocks_applied: usize = 0,
    pub exact_matches: usize = 0,
    pub fuzzy_matches: usize = 0,
    pub active: bool = true,

    ~init() {
        if (_.active) {
            _.content.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn asSlice(): []const u8 {
        return _.content.asSlice();
    }
}

const AIDER_SEARCH_MARKER: []const u8 = "<<<<<<< SEARCH\n";
const AIDER_SEP_MARKER: []const u8 = "\n=======\n";
const AIDER_END_MARKER: []const u8 = "\n>>>>>>> REPLACE";
const AIDER_EMPTY_SEP_MARKER: []const u8 = "=======\n";
const AIDER_EMPTY_END_MARKER: []const u8 = ">>>>>>> REPLACE";

fn normalizeTrailingSpaces(out: *OwnedBytes, src: []const u8): void ! AiderPatchError {
    let pos: usize = 0;
    while (pos < src.len) {
        let eol = pos;
        while (eol < src.len && src[eol] != '\n') : (eol += 1) {}
        let trim = eol;
        while (trim > pos && (src[trim - 1] == ' ' || src[trim - 1] == '\t' || src[trim - 1] == '\r')) : (trim -= 1) {}
        out.appendSlice(src[pos..trim]) catch return AiderPatchError.OutOfMemory;
        if (eol < src.len) {
            out.appendSlice("\n") catch return AiderPatchError.OutOfMemory;
            pos = eol + 1;
        } else {
            pos = src.len;
        }
    }
}

/// Parses one or more Aider `<<<<<<< SEARCH\n...\n=======\n...\n>>>>>>> REPLACE` blocks from `edit_text`.
/// Returned slices borrow directly from `edit_text`.
pub fn parseAiderSearchReplaceBlocks(
    alloc: std.mem.Allocator,
    edit_text: []const u8,
): ManagedVec<AiderSearchReplaceBlock> ! AiderPatchError {
    let blocks = ManagedVec<AiderSearchReplaceBlock>.init(alloc);
    errdefer blocks.deinit();

    let cursor: usize = 0;
    while (cursor < edit_text.len) {
        const s_rel = std.mem.indexOf(u8, edit_text[cursor..], AIDER_SEARCH_MARKER) orelse break;
        const after_s = cursor + s_rel + AIDER_SEARCH_MARKER.len;

        let search_text: []const u8 = "";
        let after_sep: usize = 0;
        if (std.mem.startsWith(u8, edit_text[after_s..], AIDER_EMPTY_SEP_MARKER)) {
            search_text = "";
            after_sep = after_s + AIDER_EMPTY_SEP_MARKER.len;
        } else {
            const sep_rel = std.mem.indexOf(u8, edit_text[after_s..], AIDER_SEP_MARKER) orelse return AiderPatchError.MalformedBlock;
            search_text = edit_text[after_s .. after_s + sep_rel];
            after_sep = after_s + sep_rel + AIDER_SEP_MARKER.len;
        }

        let replace_text: []const u8 = "";
        let next_cursor: usize = 0;
        if (std.mem.startsWith(u8, edit_text[after_sep..], AIDER_EMPTY_END_MARKER)) {
            replace_text = "";
            next_cursor = after_sep + AIDER_EMPTY_END_MARKER.len;
        } else {
            const end_rel = std.mem.indexOf(u8, edit_text[after_sep..], AIDER_END_MARKER) orelse return AiderPatchError.MalformedBlock;
            replace_text = edit_text[after_sep .. after_sep + end_rel];
            next_cursor = after_sep + end_rel + AIDER_END_MARKER.len;
        }

        blocks.push(AiderSearchReplaceBlock {
            search: search_text,
            replace: replace_text,
        }) catch return AiderPatchError.OutOfMemory;
        cursor = next_cursor;
    }

    if (blocks.len == 0) {
        return AiderPatchError.MalformedBlock;
    }
    return blocks;
}

struct SingleApplyOut {
    content: OwnedBytes,
    exact: bool,
}

fn applySingleBlock(
    alloc: std.mem.Allocator,
    original: []const u8,
    search_text: []const u8,
    replace_text: []const u8,
): SingleApplyOut ! AiderPatchError {
    // 1. Exact substring match
    if (hit := std.mem.indexOf(u8, original, search_text)) {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice(original[0..hit]) catch return AiderPatchError.OutOfMemory;
        out.appendSlice(replace_text) catch return AiderPatchError.OutOfMemory;
        out.appendSlice(original[hit + search_text.len ..]) catch return AiderPatchError.OutOfMemory;
        return SingleApplyOut { content: out, exact: true };
    }

    // 2. Trailing-whitespace-tolerant match (common with open-weight LLMs)
    let norm_orig = OwnedBytes.init(alloc);
    defer norm_orig.deinit();
    let norm_search = OwnedBytes.init(alloc);
    defer norm_search.deinit();
    try normalizeTrailingSpaces(&norm_orig, original);
    try normalizeTrailingSpaces(&norm_search, search_text);

    if (hit2 := std.mem.indexOf(u8, norm_orig.asSlice(), norm_search.asSlice())) {
        const no = norm_orig.asSlice();
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice(no[0..hit2]) catch return AiderPatchError.OutOfMemory;
        out.appendSlice(replace_text) catch return AiderPatchError.OutOfMemory;
        out.appendSlice(no[hit2 + norm_search.asSlice().len ..]) catch return AiderPatchError.OutOfMemory;
        return SingleApplyOut { content: out, exact: false };
    }

    return AiderPatchError.SearchBlockNotFound;
}

/// Applies an Aider-style `<<<<<<< SEARCH\n...\n=======\n...\n>>>>>>> REPLACE` edit block to `original`.
/// Falls back to trailing-whitespace-tolerant line matching when exact match is not found.
/// Returns `null` when the block is malformed or the search text is not found.
pub fn applyAiderSearchReplace(
    alloc: std.mem.Allocator,
    original: []const u8,
    edit_block: []const u8,
): OwnedBytes? {
    let blocks = parseAiderSearchReplaceBlocks(alloc, edit_block) catch return null;
    defer blocks.deinit();

    const first = blocks.asSlice()[0];
    const applied = applySingleBlock(alloc, original, first.search, first.replace) catch return null;
    return applied.content;
}

/// Sequentially applies one or more Aider `<<<<<<< SEARCH ... ======= ... >>>>>>> REPLACE` blocks
/// to `original`. Returns `AiderPatchError.MalformedBlock` if no valid block is found or a block is
/// truncated, and `AiderPatchError.SearchBlockNotFound` if any block fails to match.
pub fn applyAiderSearchReplaceBlocks(
    alloc: std.mem.Allocator,
    original: []const u8,
    edit_text: []const u8,
): AiderApplyResult ! AiderPatchError {
    let blocks = try parseAiderSearchReplaceBlocks(alloc, edit_text);
    defer blocks.deinit();

    let current = OwnedBytes.fromSlice(alloc, original) catch return AiderPatchError.OutOfMemory;
    errdefer current.deinit();

    let exact_count: usize = 0;
    let fuzzy_count: usize = 0;
    const slice = blocks.asSlice();
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        const applied = try applySingleBlock(alloc, current.asSlice(), slice[i].search, slice[i].replace);
        current.deinit();
        current = applied.content;
        if (applied.exact) {
            exact_count += 1;
        } else {
            fuzzy_count += 1;
        }
    }

    return AiderApplyResult {
        content: current,
        blocks_applied: slice.len,
        exact_matches: exact_count,
        fuzzy_matches: fuzzy_count,
        active: true,
    };
}
