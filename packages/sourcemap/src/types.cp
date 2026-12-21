// Core SourceMap v3 types: RawToken, Token, SourceMap, SourceMapIndex, SourceMapHermes, DecodedMap.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { DebugId, NO_ID, SourceMapError } from "./errors.cp";
import { SourceView } from "./sourceview.cp";
import { compareLineCol, findCommonPrefix, joinSourceRoot, stripMatchingPrefix } from "./utils.cp";

/// A single decoded mapping token in compact raw form (mirrors `sourcemap::RawToken`).
pub struct RawToken {
    pub dst_line: u32,
    pub dst_col: u32,
    pub src_line: u32,
    pub src_col: u32,
    pub src_id: u32,
    pub name_id: u32,
    pub is_range: bool,

    pub static fn new(
        dst_line: u32,
        dst_col: u32,
        src_line: u32,
        src_col: u32,
        src_id: u32,
        name_id: u32,
        is_range: bool,
    ): RawToken {
        return RawToken {
            .dst_line = dst_line,
            .dst_col = dst_col,
            .src_line = src_line,
            .src_col = src_col,
            .src_id = src_id,
            .name_id = name_id,
            .is_range = is_range,
        };
    }

    pub fn hasSource(): bool {
        return _.src_id != NO_ID;
    }

    pub fn hasName(): bool {
        return _.name_id != NO_ID;
    }

    pub fn eql(other: RawToken): bool {
        return _.dst_line == other.dst_line and
            _.dst_col == other.dst_col and
            _.src_line == other.src_line and
            _.src_col == other.src_col and
            _.src_id == other.src_id and
            _.name_id == other.name_id and
            _.is_range == other.is_range;
    }
}

/// A high-level resolved token bound to its owning `SourceMap` (mirrors `sourcemap::Token`).
pub struct Token {
    pub raw: RawToken,
    pub sm: *const SourceMap,
    pub idx: usize,

    pub fn getDstLine(): u32 {
        return _.raw.dst_line;
    }

    pub fn getDstCol(): u32 {
        return _.raw.dst_col;
    }

    pub fn getSrcLine(): u32 {
        return _.raw.src_line;
    }

    pub fn getSrcCol(): u32 {
        return _.raw.src_col;
    }

    pub fn getSrcId(): u32 {
        return _.raw.src_id;
    }

    pub fn getNameId(): u32 {
        return _.raw.name_id;
    }

    pub fn isRange(): bool {
        return _.raw.is_range;
    }

    pub fn hasName(): bool {
        return _.raw.name_id != NO_ID;
    }

    pub fn getSource(): ([]const u8)? {
        if (_.raw.src_id == NO_ID) return null;
        return _.sm.getSource(_.raw.src_id);
    }

    pub fn getName(): ([]const u8)? {
        if (_.raw.name_id == NO_ID) return null;
        return _.sm.getName(_.raw.name_id);
    }

    pub fn getSourceView(): (*const SourceView)? {
        if (_.raw.src_id == NO_ID) return null;
        return _.sm.getSourceView(_.raw.src_id);
    }

    pub fn getOriginalFunctionName(): ([]const u8)? {
        if (name := _.getName()) return name;
        if (sv := _.getSourceView()) {
            return sv.getOriginalFunctionName(_.raw.src_line, _.raw.src_col);
        }
        return null;
    }
}

/// Options for rewriting / normalizing a `SourceMap` (mirrors `sourcemap::RewriteOptions`).
pub struct RewriteOptions {
    pub with_names: bool,
    pub with_source_contents: bool,
    pub strip_prefixes: []const []const u8,
    pub strip_common_prefix: bool,

    pub static fn default(): RewriteOptions {
        return RewriteOptions {
            .with_names = true,
            .with_source_contents = true,
            .strip_prefixes = &.{},
            .strip_common_prefix = false,
        };
    }
}

/// Represents a standard SourceMap v3 document.
pub struct SourceMap {
    pub file: ([]u8)?,
    pub source_root: ([]u8)?,
    pub debug_id: DebugId?,
    pub tokens: std.ArrayList(RawToken),
    pub index: std.ArrayList(usize),
    pub names: std.ArrayList([]u8),
    pub sources: std.ArrayList([]u8),
    pub source_contents: std.ArrayList(([]u8)?),
    pub source_views: std.ArrayList(SourceView?),
    pub ignore_list: std.ArrayList(u32),

    pub static fn init(): SourceMap {
        return SourceMap {
            .file = null,
            .source_root = null,
            .debug_id = null,
            .tokens = std.ArrayList(RawToken).empty,
            .index = std.ArrayList(usize).empty,
            .names = std.ArrayList([]u8).empty,
            .sources = std.ArrayList([]u8).empty,
            .source_contents = std.ArrayList(([]u8)?).empty,
            .source_views = std.ArrayList(SourceView?).empty,
            .ignore_list = std.ArrayList(u32).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (f := _.file) unsafe { allocator.free(f); }
        if (sr := _.source_root) unsafe { allocator.free(sr); }
        _.tokens.deinit(allocator);
        _.index.deinit(allocator);
        for (i of 0.._.names.items.len) {
            unsafe { allocator.free(_.names.items[i]); }
        }
        _.names.deinit(allocator);
        for (i of 0.._.sources.items.len) {
            unsafe { allocator.free(_.sources.items[i]); }
        }
        _.sources.deinit(allocator);
        for (i of 0.._.source_contents.items.len) {
            if (sc := _.source_contents.items[i]) unsafe { allocator.free(sc); }
        }
        _.source_contents.deinit(allocator);
        for (i of 0.._.source_views.items.len) {
            if (_.source_views.items[i] != null) {
                _.source_views.items[i].?.deinit(allocator);
            }
        }
        _.source_views.deinit(allocator);
        _.ignore_list.deinit(allocator);
    }

    pub fn getFile(): ([]const u8)? {
        return _.file;
    }

    pub fn setFile(*_, allocator: std.mem.Allocator, value: ([]const u8)?)! {
        if (old := _.file) {
            unsafe { allocator.free(old); }
            _.file = null;
        }
        if (v := value) {
            _.file = try unsafe { allocator.dupe(u8, v) };
        }
    }

    pub fn getSourceRoot(): ([]const u8)? {
        return _.source_root;
    }

    pub fn setSourceRoot(*_, allocator: std.mem.Allocator, value: ([]const u8)?)! {
        if (old := _.source_root) {
            unsafe { allocator.free(old); }
            _.source_root = null;
        }
        if (v := value) {
            _.source_root = try unsafe { allocator.dupe(u8, v) };
        }
    }

    pub fn getDebugId(): DebugId? {
        return _.debug_id;
    }

    pub fn setDebugId(*_, id: DebugId?) {
        _.debug_id = id;
    }

    pub fn getTokenCount(): usize {
        return _.tokens.items.len;
    }

    pub fn getSourceCount(): usize {
        return _.sources.items.len;
    }

    pub fn getNameCount(): usize {
        return _.names.items.len;
    }

    pub fn getSource(idx: u32): ([]const u8)? {
        const i: usize = @intCast(idx);
        if (i >= _.sources.items.len) return null;
        return _.sources.items[i];
    }

    pub fn getName(idx: u32): ([]const u8)? {
        const i: usize = @intCast(idx);
        if (i >= _.names.items.len) return null;
        return _.names.items[i];
    }

    pub fn getSourceContents(idx: u32): ([]const u8)? {
        const i: usize = @intCast(idx);
        if (i >= _.source_contents.items.len) return null;
        return _.source_contents.items[i];
    }

    pub fn getSourceView(idx: u32): (*const SourceView)? {
        const i: usize = @intCast(idx);
        if (i >= _.source_views.items.len) return null;
        if (_.source_views.items[i] == null) return null;
        return &_.source_views.items[i].?;
    }

    pub fn setSourceContents(*_, allocator: std.mem.Allocator, idx: u32, content: ([]const u8)?)! {
        const i: usize = @intCast(idx);
        while (_.source_contents.items.len <= i) {
            try _.source_contents.append(allocator, null);
        }
        while (_.source_views.items.len <= i) {
            try _.source_views.append(allocator, null);
        }
        if (old := _.source_contents.items[i]) {
            unsafe { allocator.free(old); }
            _.source_contents.items[i] = null;
        }
        if (_.source_views.items[i] != null) {
            _.source_views.items[i].?.deinit(allocator);
            _.source_views.items[i] = null;
        }
        if (c := content) {
            _.source_contents.items[i] = try unsafe { allocator.dupe(u8, c) };
            _.source_views.items[i] = try SourceView.init(allocator, c);
        }
    }

    pub fn isIgnoredSource(src_id: u32): bool {
        for (i of 0.._.ignore_list.items.len) {
            if (_.ignore_list.items[i] == src_id) return true;
        }
        return false;
    }

    pub fn addToIgnoreList(*_, allocator: std.mem.Allocator, src_id: u32)! {
        if (!_.isIgnoredSource(src_id)) {
            try _.ignore_list.append(allocator, src_id);
        }
    }

    /// Rebuilds the sorted `(dst_line, dst_col)` lookup index over `_.tokens`.
    pub fn rebuildIndex(*_, allocator: std.mem.Allocator)! {
        _.index.clearRetainingCapacity();
        try _.index.ensureTotalCapacity(allocator, _.tokens.items.len);
        for (i of 0.._.tokens.items.len) {
            try _.index.append(allocator, i);
        }
        const ctx = TokenIndexSortCtx { .tokens = _.tokens.items };
        std.mem.sort(usize, _.index.items, ctx, TokenIndexSortCtx.lessThan);
    }

    /// Returns the `Token` at index `i`, if in bounds.
    pub fn getToken(i: usize): Token? {
        if (i >= _.tokens.items.len) return null;
        return Token {
            .raw = _.tokens.items[i],
            .sm = _,
            .idx = i,
        };
    }

    /// Looks up the closest token at or before generated `(line, col)` using binary search (GLB).
    /// Handles range-mapped tokens by interpolating `src_col` when `raw.is_range` is true.
    pub fn lookupToken(line: u32, col: u32): Token? {
        const n = _.index.items.len;
        if (n == 0) return null;

        let lo: usize = 0;
        let hi: usize = n;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tok = _.tokens.items[_.index.items[mid]];
            const ord = compareLineCol(tok.dst_line, tok.dst_col, line, col);
            if (ord == .gt) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        if (lo == 0) return null;
        const best_idx = _.index.items[lo - 1];
        let raw = _.tokens.items[best_idx];

        // Range mapping interpolation on the same generated line
        if (raw.is_range and raw.dst_line == line and col > raw.dst_col) {
            const delta = col - raw.dst_col;
            raw.dst_col = col;
            raw.src_col += delta;
        }

        return Token {
            .raw = raw,
            .sm = _,
            .idx = best_idx,
        };
    }

    /// Composes two sourcemaps: adjusts this sourcemap's mappings through a downstream `adjustment` map
    /// (e.g. TypeScript -> JS -> minified JS). Returns true if any mapping was updated.
    pub fn adjustMappings(*_, allocator: std.mem.Allocator, adjustment: *const SourceMap): bool! {
        let changed = false;
        let new_tokens = ManagedVec<RawToken>.init(allocator);

        for (i of 0..adjustment.tokens.items.len) {
            const adj = adjustment.tokens.items[i];
            if (orig := _.lookupToken(adj.src_line, adj.src_col)) {
                try new_tokens.push(RawToken {
                    .dst_line = adj.dst_line,
                    .dst_col = adj.dst_col,
                    .src_line = orig.raw.src_line,
                    .src_col = orig.raw.src_col,
                    .src_id = orig.raw.src_id,
                    .name_id = if (orig.raw.name_id != NO_ID) orig.raw.name_id else adj.name_id,
                    .is_range = orig.raw.is_range or adj.is_range,
                });
                changed = true;
            }
        }

        _.tokens.deinit(allocator);
        _.tokens = new_tokens;
        try _.rebuildIndex(allocator);
        return changed;
    }

    /// Rewrites this `SourceMap` into a normalized new `SourceMap` according to `options`.
    pub fn rewrite(allocator: std.mem.Allocator, options: RewriteOptions): SourceMap! {
        let out = SourceMap.init();
        errdefer out.deinit(allocator);

        try out.setFile(allocator, _.file);
        out.setDebugId(_.debug_id);

        // Compute normalized source paths (applying sourceRoot + prefix stripping)
        let resolved_sources = ManagedVec<[]u8>.init(allocator);
        defer {
            for (i of 0..resolved_sources.items.len) unsafe { allocator.free(resolved_sources.items[i]); }
            resolved_sources.deinit();
        }

        const root = _.source_root orelse "";
        for (i of 0.._.sources.items.len) {
            const joined = try joinSourceRoot(allocator, root, _.sources.items[i]);
            try resolved_sources.push(joined);
        }

        let common_prefix_len: usize = 0;
        if (options.strip_common_prefix and resolved_sources.items.len > 0) {
            let tmp_slices = try unsafe { allocator.alloc([]const u8, resolved_sources.items.len) };
            defer { unsafe { allocator.free(tmp_slices); } }
            for (i of 0..resolved_sources.items.len) {
                tmp_slices[i] = resolved_sources.items[i];
            }
            common_prefix_len = findCommonPrefix(tmp_slices).len;
        }
        const common_prefix: []const u8 = if (common_prefix_len > 0) resolved_sources.items[0][0..common_prefix_len] else "";

        for (i of 0..resolved_sources.items.len) {
            let s: []const u8 = resolved_sources.items[i];
            if (common_prefix.len > 0 and std.mem.startsWith(u8, s, common_prefix)) {
                s = s[common_prefix.len..];
            }
            s = stripMatchingPrefix(s, options.strip_prefixes);
            try out.sources.append(allocator, try unsafe { allocator.dupe(u8, s) });

            if (options.with_source_contents and i < _.source_contents.items.len) {
                try out.setSourceContents(allocator, @intCast(i), _.source_contents.items[i]);
            } else {
                try out.source_contents.append(allocator, null);
                try out.source_views.append(allocator, null);
            }
        }

        if (options.with_names) {
            for (i of 0.._.names.items.len) {
                try out.names.append(allocator, try unsafe { allocator.dupe(u8, _.names.items[i]) });
            }
        }

        for (i of 0.._.ignore_list.items.len) {
            try out.ignore_list.append(allocator, _.ignore_list.items[i]);
        }

        for (i of 0.._.tokens.items.len) {
            let tok = _.tokens.items[i];
            if (!options.with_names) {
                tok.name_id = NO_ID;
            }
            try out.tokens.append(allocator, tok);
        }
        try out.rebuildIndex(allocator);
        return out;
    }
}

const TokenIndexSortCtx = struct {
    tokens: []const RawToken,

    pub static fn lessThan(ctx: TokenIndexSortCtx, a_idx: usize, b_idx: usize): bool {
        const a = ctx.tokens[a_idx];
        const b = ctx.tokens[b_idx];
        const ord = compareLineCol(a.dst_line, a.dst_col, b.dst_line, b.dst_col);
        if (ord != .eq) return ord == .lt;
        return a_idx < b_idx;
    }
};

/// A single section inside an indexed SourceMap (`SourceMapIndex`).
pub struct SourceMapSection {
    pub offset_line: u32,
    pub offset_col: u32,
    pub url: ([]u8)?,
    pub map: SourceMap?,

    pub static fn new(offset_line: u32, offset_col: u32, url: ([]u8)?, map: SourceMap?): SourceMapSection {
        return SourceMapSection {
            .offset_line = offset_line,
            .offset_col = offset_col,
            .url = url,
            .map = map,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (u := _.url) unsafe { allocator.free(u); }
        if (_.map != null) _.map.?.deinit(allocator);
    }

    pub fn getOffsetLine(): u32 {
        return _.offset_line;
    }

    pub fn getOffsetCol(): u32 {
        return _.offset_col;
    }

    pub fn getUrl(): ([]const u8)? {
        return _.url;
    }

    pub fn getSourceMap(): (*const SourceMap)? {
        if (_.map == null) return null;
        return &_.map.?;
    }
}

/// Represents an indexed (sectioned) SourceMap v3 (`sections: [...]`).
pub struct SourceMapIndex {
    pub file: ([]u8)?,
    pub debug_id: DebugId?,
    pub sections: std.ArrayList(SourceMapSection),
    pub x_facebook_offsets: std.ArrayList(u32?),

    pub static fn init(): SourceMapIndex {
        return SourceMapIndex {
            .file = null,
            .debug_id = null,
            .sections = std.ArrayList(SourceMapSection).empty,
            .x_facebook_offsets = std.ArrayList(u32?).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (f := _.file) unsafe { allocator.free(f); }
        for (i of 0.._.sections.items.len) {
            _.sections.items[i].deinit(allocator);
        }
        _.sections.deinit(allocator);
        _.x_facebook_offsets.deinit(allocator);
    }

    pub fn getFile(): ([]const u8)? {
        return _.file;
    }

    pub fn getSectionCount(): usize {
        return _.sections.items.len;
    }

    pub fn getSection(*_, idx: usize): (*const SourceMapSection)? {
        if (idx >= _.sections.items.len) return null;
        return &_.sections.items[idx];
    }

    pub fn isForRamBundle(): bool {
        return _.x_facebook_offsets.items.len > 0;
    }

    /// Looks up a token across sections by finding the section with greatest offset <= `(line, col)`.
    pub fn lookupToken(line: u32, col: u32): Token? {
        if (_.sections.items.len == 0) return null;
        let best_sec: usize? = null;
        for (i of 0.._.sections.items.len) {
            const sec = _.sections.items[i];
            if (compareLineCol(sec.offset_line, sec.offset_col, line, col) != .gt) {
                best_sec = i;
            } else {
                break;
            }
        }
        const sec_idx = best_sec orelse return null;
        const sec = &_.sections.items[sec_idx];
        const sm = sec.getSourceMap() orelse return null;
        const rel_line = line - sec.offset_line;
        const rel_col = if (rel_line == 0) col - sec.offset_col else col;
        return sm.lookupToken(rel_line, rel_col);
    }

    /// Flattens all embedded sections into a single unified `SourceMap`.
    pub fn flatten(allocator: std.mem.Allocator): SourceMap! {
        let out = SourceMap.init();
        errdefer out.deinit(allocator);
        try out.setFile(allocator, _.file);
        out.setDebugId(_.debug_id);

        let src_map = std.StringHashMap(u32).init(allocator);
        defer src_map.deinit();
        let name_map = std.StringHashMap(u32).init(allocator);
        defer name_map.deinit();

        for (si of 0.._.sections.items.len) {
            const sec = &_.sections.items[si];
            const sm = sec.getSourceMap() orelse return error.CannotFlatten;

            let src_remap = try unsafe { allocator.alloc(u32, sm.sources.items.len) };
            defer { unsafe { allocator.free(src_remap); } }
            const root = sm.source_root orelse "";

            for (i of 0..sm.sources.items.len) {
                const resolved = try joinSourceRoot(allocator, root, sm.sources.items[i]);
                defer { unsafe { allocator.free(resolved); } }
                if (existing := src_map.get(resolved)) {
                    src_remap[i] = existing;
                } else {
                    const new_id: u32 = @intCast(out.sources.items.len);
                    const owned = try unsafe { allocator.dupe(u8, resolved) };
                    try out.sources.append(allocator, owned);
                    try src_map.put(owned, new_id);
                    if (i < sm.source_contents.items.len) {
                        try out.setSourceContents(allocator, new_id, sm.source_contents.items[i]);
                    } else {
                        try out.source_contents.append(allocator, null);
                        try out.source_views.append(allocator, null);
                    }
                    if (sm.isIgnoredSource(@intCast(i))) {
                        try out.addToIgnoreList(allocator, new_id);
                    }
                    src_remap[i] = new_id;
                }
            }

            let name_remap = try unsafe { allocator.alloc(u32, sm.names.items.len) };
            defer { unsafe { allocator.free(name_remap); } }
            for (i of 0..sm.names.items.len) {
                const nm = sm.names.items[i];
                if (existing := name_map.get(nm)) {
                    name_remap[i] = existing;
                } else {
                    const new_id: u32 = @intCast(out.names.items.len);
                    const owned = try unsafe { allocator.dupe(u8, nm) };
                    try out.names.append(allocator, owned);
                    try name_map.put(owned, new_id);
                    name_remap[i] = new_id;
                }
            }

            for (ti of 0..sm.tokens.items.len) {
                const tok = sm.tokens.items[ti];
                const new_dst_line = tok.dst_line + sec.offset_line;
                const new_dst_col = if (tok.dst_line == 0) tok.dst_col + sec.offset_col else tok.dst_col;
                const new_src_id = if (tok.src_id != NO_ID and tok.src_id < src_remap.len)
                    src_remap[@as(usize, tok.src_id)]
                else
                    NO_ID;
                const new_name_id = if (tok.name_id != NO_ID and tok.name_id < name_remap.len)
                    name_remap[@as(usize, tok.name_id)]
                else
                    NO_ID;
                try out.tokens.append(allocator, RawToken {
                    .dst_line = new_dst_line,
                    .dst_col = new_dst_col,
                    .src_line = tok.src_line,
                    .src_col = tok.src_col,
                    .src_id = new_src_id,
                    .name_id = new_name_id,
                    .is_range = tok.is_range,
                });
            }
        }

        try out.rebuildIndex(allocator);
        return out;
    }
}

/// Starting location of a Hermes function scope (1-based line, 0-based column).
pub struct HermesScopeOffset {
    pub line: u32,
    pub column: u32,
    pub name_index: u32,
}

/// Decoded `x_facebook_sources` function scope map for a single source file.
pub struct HermesFunctionMap {
    pub names: std.ArrayList([]u8),
    pub mappings: std.ArrayList(HermesScopeOffset),

    pub static fn init(): HermesFunctionMap {
        return HermesFunctionMap {
            .names = std.ArrayList([]u8).empty,
            .mappings = std.ArrayList(HermesScopeOffset).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.names.items.len) unsafe { allocator.free(_.names.items[i]); }
        _.names.deinit(allocator);
        _.mappings.deinit(allocator);
    }

    /// Resolves the enclosing function scope name for 0-based `(src_line, src_col)`.
    pub fn lookupScope(src_line_zero_based: u32, src_col: u32): ([]const u8)? {
        const target_line = src_line_zero_based + 1; // Hermes mappings use 1-based lines
        let lo: usize = 0;
        let hi: usize = _.mappings.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const m = _.mappings.items[mid];
            if (compareLineCol(m.line, m.column, target_line, src_col) == .gt) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        if (lo == 0) return null;
        const best = _.mappings.items[lo - 1];
        const ni: usize = @intCast(best.name_index);
        if (ni >= _.names.items.len) return null;
        return _.names.items[ni];
    }
}

/// React Native / Hermes SourceMap carrying per-source `x_facebook_sources` scope tables.
pub struct SourceMapHermes {
    pub sm: SourceMap,
    pub function_maps: std.ArrayList(HermesFunctionMap?),

    pub static fn init(sm: SourceMap): SourceMapHermes {
        return SourceMapHermes {
            .sm = sm,
            .function_maps = std.ArrayList(HermesFunctionMap?).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.sm.deinit(allocator);
        for (i of 0.._.function_maps.items.len) {
            if (_.function_maps.items[i] != null) {
                _.function_maps.items[i].?.deinit(allocator);
            }
        }
        _.function_maps.deinit(allocator);
    }

    pub fn lookupToken(line: u32, col: u32): Token? {
        return _.sm.lookupToken(line, col);
    }

    /// Resolves the enclosing Hermes scope name for a given `Token`.
    pub fn getScopeForToken(tok: Token): ([]const u8)? {
        if (tok.raw.src_id == NO_ID) return null;
        const sid: usize = @intCast(tok.raw.src_id);
        if (sid >= _.function_maps.items.len) return null;
        if (_.function_maps.items[sid] == null) return null;
        return _.function_maps.items[sid].?.lookupScope(tok.raw.src_line, tok.raw.src_col);
    }

    /// Given a Hermes bytecode offset (line 0, col = bytecode_offset), returns the enclosing function name.
    pub fn getOriginalFunctionName(bytecode_offset: u32): ([]const u8)? {
        const tok = _.sm.lookupToken(0, bytecode_offset) orelse return null;
        return _.getScopeForToken(tok);
    }
}

/// Unified decoded SourceMap result (regular v3, indexed sections, or Hermes with scopes).
pub const DecodedMap = union(enum) {
    regular: SourceMap,
    index: SourceMapIndex,
    hermes: SourceMapHermes,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .regular => |*sm| sm.deinit(allocator),
            .index => |*idx| idx.deinit(allocator),
            .hermes => |*h| h.deinit(allocator),
        }
    }

    pub fn lookupToken(line: u32, col: u32): Token? {
        return switch (_.*) {
            .regular => |*sm| sm.lookupToken(line, col),
            .index => |*idx| idx.lookupToken(line, col),
            .hermes => |*h| h.lookupToken(line, col),
        };
    }

    pub fn getDebugId(): DebugId? {
        return switch (_) {
            .regular => |sm| sm.debug_id,
            .index => |idx| idx.debug_id,
            .hermes => |h| h.sm.debug_id,
        };
    }
}
