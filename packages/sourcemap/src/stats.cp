// RAM bundle symbolication via SourceMapIndex.x_facebook_offsets, SourceMapStats, and SourceMapDiff.
const std = @import("std");
import { NO_ID, SourceMapError } from "./errors.cp";
import { RawToken, SourceMap, SourceMapIndex, Token } from "./types.cp";
import { RamBundle } from "./ram_bundle.cp";

/// Quantitative quality & coverage metrics for a `SourceMap`.
pub struct SourceMapStats {
    pub token_count: usize,
    pub mapped_token_count: usize,
    pub named_token_count: usize,
    pub range_token_count: usize,
    pub source_count: usize,
    pub sources_with_content: usize,
    pub ignored_source_count: usize,
    pub name_count: usize,
    pub max_dst_line: u32,
    pub max_src_line: u32,

    /// Computes metrics across all tokens, sources, and names of `sm`.
    pub static fn compute(sm: *const SourceMap): SourceMapStats {
        let stats = SourceMapStats {
            .token_count = sm.tokens.items.len,
            .mapped_token_count = 0,
            .named_token_count = 0,
            .range_token_count = 0,
            .source_count = sm.sources.items.len,
            .sources_with_content = 0,
            .ignored_source_count = sm.ignore_list.items.len,
            .name_count = sm.names.items.len,
            .max_dst_line = 0,
            .max_src_line = 0,
        };

        for (i of 0..sm.tokens.items.len) {
            const tok = sm.tokens.items[i];
            if (tok.dst_line > stats.max_dst_line) stats.max_dst_line = tok.dst_line;
            if (tok.src_id != NO_ID) {
                stats.mapped_token_count += 1;
                if (tok.src_line > stats.max_src_line) stats.max_src_line = tok.src_line;
            }
            if (tok.name_id != NO_ID) stats.named_token_count += 1;
            if (tok.is_range) stats.range_token_count += 1;
        }

        for (i of 0..sm.source_contents.items.len) {
            if (sm.source_contents.items[i] != null) {
                stats.sources_with_content += 1;
            }
        }
        return stats;
    }

    pub fn mappedRatio(): f64 {
        if (_.token_count == 0) return 0.0;
        return @as(f64, @floatFromInt(_.mapped_token_count)) / @as(f64, @floatFromInt(_.token_count));
    }

    pub fn contentCoverageRatio(): f64 {
        if (_.source_count == 0) return 0.0;
        return @as(f64, @floatFromInt(_.sources_with_content)) / @as(f64, @floatFromInt(_.source_count));
    }

    pub fn isCompleteSourcesContent(): bool {
        return _.source_count > 0 and _.sources_with_content == _.source_count;
    }
}

/// Structural diff summary comparing two `SourceMap` instances.
pub struct SourceMapDiff {
    pub sources_added: usize,
    pub sources_removed: usize,
    pub names_added: usize,
    pub names_removed: usize,
    pub token_count_delta: isize,
    pub identical_tokens: bool,

    pub static fn compare(allocator: std.mem.Allocator, before: *const SourceMap, after: *const SourceMap): SourceMapDiff! {
        let before_srcs = std.StringHashMap(void).init(allocator);
        defer before_srcs.deinit();
        for (i of 0..before.sources.items.len) {
            try before_srcs.put(before.sources.items[i], {});
        }
        let after_srcs = std.StringHashMap(void).init(allocator);
        defer after_srcs.deinit();
        for (i of 0..after.sources.items.len) {
            try after_srcs.put(after.sources.items[i], {});
        }

        let s_added: usize = 0;
        for (i of 0..after.sources.items.len) {
            if (!before_srcs.contains(after.sources.items[i])) s_added += 1;
        }
        let s_removed: usize = 0;
        for (i of 0..before.sources.items.len) {
            if (!after_srcs.contains(before.sources.items[i])) s_removed += 1;
        }

        let before_names = std.StringHashMap(void).init(allocator);
        defer before_names.deinit();
        for (i of 0..before.names.items.len) {
            try before_names.put(before.names.items[i], {});
        }
        let after_names = std.StringHashMap(void).init(allocator);
        defer after_names.deinit();
        for (i of 0..after.names.items.len) {
            try after_names.put(after.names.items[i], {});
        }

        let n_added: usize = 0;
        for (i of 0..after.names.items.len) {
            if (!before_names.contains(after.names.items[i])) n_added += 1;
        }
        let n_removed: usize = 0;
        for (i of 0..before.names.items.len) {
            if (!after_names.contains(before.names.items[i])) n_removed += 1;
        }

        let same_tokens = before.tokens.items.len == after.tokens.items.len;
        if (same_tokens) {
            for (i of 0..before.tokens.items.len) {
                if (!before.tokens.items[i].eql(after.tokens.items[i])) {
                    same_tokens = false;
                    break;
                }
            }
        }

        const delta: isize = @as(isize, @intCast(after.tokens.items.len)) - @as(isize, @intCast(before.tokens.items.len));
        return SourceMapDiff {
            .sources_added = s_added,
            .sources_removed = s_removed,
            .names_added = n_added,
            .names_removed = n_removed,
            .token_count_delta = delta,
            .identical_tokens = same_tokens,
        };
    }

    pub fn isIdentical(): bool {
        return _.sources_added == 0 and _.sources_removed == 0 and
            _.names_added == 0 and _.names_removed == 0 and
            _.token_count_delta == 0 and _.identical_tokens;
    }
}

/// Resolves React Native RAM bundle `(module_id, line, col)` coordinates using an indexed
/// `SourceMapIndex` carrying `x_facebook_offsets` (mirrors `sourcemap::ram_bundle` resolution).
pub struct RamBundleResolver {
    pub index_map: *const SourceMapIndex,
    pub bundle: (*const RamBundle)?,

    pub static fn init(index_map: *const SourceMapIndex, bundle: (*const RamBundle)?): RamBundleResolver {
        return RamBundleResolver {
            .index_map = index_map,
            .bundle = bundle,
        };
    }

    /// Resolves the line offset in the indexed sourcemap for RAM bundle module `module_id`.
    pub fn moduleLineOffset(module_id: usize): u32? {
        if (module_id >= _.index_map.x_facebook_offsets.items.len) return null;
        return _.index_map.x_facebook_offsets.items[module_id];
    }

    /// Looks up the original `Token` for a stack frame inside RAM bundle module `module_id` at `(line, col)`.
    pub fn lookupModuleToken(module_id: usize, line: u32, col: u32): Token? {
        const base_line = _.moduleLineOffset(module_id) orelse return null;
        return _.index_map.lookupToken(base_line + line, col);
    }

    /// Looks up the generated JS line inside the RAM bundle for `(module_id, line)`, if a bundle is attached.
    pub fn getBundleLine(module_id: usize, line: u32): (([]const u8)?)! {
        const b = _.bundle orelse return null;
        return b.getModuleLine(module_id, line);
    }

    /// Counts how many modules in `x_facebook_offsets` have a non-null line offset mapping.
    pub fn mappedModuleCount(): usize {
        let count: usize = 0;
        for (i of 0.._.index_map.x_facebook_offsets.items.len) {
            if (_.index_map.x_facebook_offsets.items[i] != null) count += 1;
        }
        return count;
    }
}

/// Filters a `SourceMap` to retain only tokens whose source is NOT in `ignoreList`.
pub fn filterIgnoredTokens(allocator: std.mem.Allocator, sm: *const SourceMap): ([]RawToken)! {
    let out = std.ArrayList(RawToken).empty;
    errdefer out.deinit(allocator);
    for (i of 0..sm.tokens.items.len) {
        const tok = sm.tokens.items[i];
        if (tok.src_id == NO_ID or !sm.isIgnoredSource(tok.src_id)) {
            try out.append(allocator, tok);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Computes the exact generated-line span `[min_line, max_line]` covered by a given `src_id`.
pub struct LineSpan {
    pub min_line: u32,
    pub max_line: u32,
    pub token_count: usize,
}

pub fn generatedSpanForSource(sm: *const SourceMap, src_id: u32): LineSpan? {
    let found = false;
    let min_l: u32 = std.math.maxInt(u32);
    let max_l: u32 = 0;
    let count: usize = 0;
    for (i of 0..sm.tokens.items.len) {
        const tok = sm.tokens.items[i];
        if (tok.src_id == src_id) {
            found = true;
            if (tok.dst_line < min_l) min_l = tok.dst_line;
            if (tok.dst_line > max_l) max_l = tok.dst_line;
            count += 1;
        }
    }
    if (!found) return null;
    return LineSpan {
        .min_line = min_l,
        .max_line = max_l,
        .token_count = count,
    };
}
