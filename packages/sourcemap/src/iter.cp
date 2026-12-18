// Iterators over SourceMap tokens/sources/names/sections and reverse source->generated lookup index.
const std = @import("std");
import { NO_ID } from "./errors.cp";
import { RawToken, SourceMap, SourceMapIndex, SourceMapSection, Token } from "./types.cp";
import { compareLineCol } from "./utils.cp";

/// Iterator over all `Token`s in a `SourceMap`.
pub struct TokenIter {
    pub sm: *const SourceMap,
    pub pos: usize,

    pub static fn init(sm: *const SourceMap): TokenIter {
        return TokenIter { .sm = sm, .pos = 0 };
    }

    pub fn next(*_): Token? {
        if (_.pos >= _.sm.tokens.items.len) return null;
        const idx = _.pos;
        _.pos += 1;
        return Token {
            .raw = _.sm.tokens.items[idx],
            .sm = _.sm,
            .idx = idx,
        };
    }

    pub fn remaining(): usize {
        return if (_.pos < _.sm.tokens.items.len) _.sm.tokens.items.len - _.pos else 0;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Iterator over all tokens belonging to a specific generated line `target_line`.
pub struct LineTokenIter {
    pub sm: *const SourceMap,
    pub target_line: u32,
    pub pos: usize,

    pub static fn init(sm: *const SourceMap, target_line: u32): LineTokenIter {
        // Binary search in sorted index for first token on target_line
        let lo: usize = 0;
        let hi: usize = sm.index.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tok = sm.tokens.items[sm.index.items[mid]];
            if (tok.dst_line < target_line) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return LineTokenIter {
            .sm = sm,
            .target_line = target_line,
            .pos = lo,
        };
    }

    pub fn next(*_): Token? {
        if (_.pos >= _.sm.index.items.len) return null;
        const tok_idx = _.sm.index.items[_.pos];
        const raw = _.sm.tokens.items[tok_idx];
        if (raw.dst_line != _.target_line) return null;
        _.pos += 1;
        return Token {
            .raw = raw,
            .sm = _.sm,
            .idx = tok_idx,
        };
    }
}

/// Iterator over all source file names in a `SourceMap`.
pub struct SourceIter {
    pub sm: *const SourceMap,
    pub pos: usize,

    pub static fn init(sm: *const SourceMap): SourceIter {
        return SourceIter { .sm = sm, .pos = 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.sm.sources.items.len) return null;
        const s = _.sm.sources.items[_.pos];
        _.pos += 1;
        return s;
    }

    pub fn len(): usize {
        return _.sm.sources.items.len;
    }
}

/// Iterator over all symbol names in a `SourceMap`.
pub struct NameIter {
    pub sm: *const SourceMap,
    pub pos: usize,

    pub static fn init(sm: *const SourceMap): NameIter {
        return NameIter { .sm = sm, .pos = 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.sm.names.items.len) return null;
        const s = _.sm.names.items[_.pos];
        _.pos += 1;
        return s;
    }

    pub fn len(): usize {
        return _.sm.names.items.len;
    }
}

/// Iterator over embedded `sourcesContent` entries (yielding `null` for omitted slots).
pub struct SourceContentsIter {
    pub sm: *const SourceMap,
    pub pos: usize,

    pub static fn init(sm: *const SourceMap): SourceContentsIter {
        return SourceContentsIter { .sm = sm, .pos = 0 };
    }

    pub fn next(*_): (([]const u8)?)? {
        if (_.pos >= _.sm.sources.items.len) return null;
        const idx = _.pos;
        _.pos += 1;
        if (idx < _.sm.source_contents.items.len) {
            return _.sm.source_contents.items[idx];
        }
        return null;
    }
}

/// Iterator over sections of a `SourceMapIndex`.
pub struct SectionIter {
    pub index_map: *const SourceMapIndex,
    pub pos: usize,

    pub static fn init(index_map: *const SourceMapIndex): SectionIter {
        return SectionIter { .index_map = index_map, .pos = 0 };
    }

    pub fn next(*_): (*const SourceMapSection)? {
        if (_.pos >= _.index_map.sections.items.len) return null;
        const sec = &_.index_map.sections.items[_.pos];
        _.pos += 1;
        return sec;
    }
}

/// Reverse lookup index mapping original `(src_id, src_line, src_col)` to generated `(dst_line, dst_col)`.
pub struct ReverseLookupIndex {
    pub sm: *const SourceMap,
    pub sorted_indices: std.ArrayList(usize),

    pub static fn build(allocator: std.mem.Allocator, sm: *const SourceMap): ReverseLookupIndex! {
        let indices = std.ArrayList(usize).empty;
        errdefer indices.deinit(allocator);
        try indices.ensureTotalCapacity(allocator, sm.tokens.items.len);
        for (i of 0..sm.tokens.items.len) {
            if (sm.tokens.items[i].src_id != NO_ID) {
                try indices.append(allocator, i);
            }
        }
        const ctx = ReverseSortCtx { .tokens = sm.tokens.items };
        std.mem.sort(usize, indices.items, ctx, ReverseSortCtx.lessThan);
        return ReverseLookupIndex {
            .sm = sm,
            .sorted_indices = indices,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.sorted_indices.deinit(allocator);
    }

    /// Finds the closest generated `Token` for original `(src_id, src_line, src_col)`.
    pub fn lookupOriginal(src_id: u32, src_line: u32, src_col: u32): Token? {
        const n = _.sorted_indices.items.len;
        if (n == 0) return null;

        let lo: usize = 0;
        let hi: usize = n;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tok = _.sm.tokens.items[_.sorted_indices.items[mid]];
            const ord = compareSrcCoord(tok, src_id, src_line, src_col);
            if (ord == .lt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < n) {
            const idx = _.sorted_indices.items[lo];
            const tok = _.sm.tokens.items[idx];
            if (tok.src_id == src_id and tok.src_line == src_line) {
                return Token { .raw = tok, .sm = _.sm, .idx = idx };
            }
        }
        if (lo > 0) {
            const prev_idx = _.sorted_indices.items[lo - 1];
            const prev = _.sm.tokens.items[prev_idx];
            if (prev.src_id == src_id) {
                return Token { .raw = prev, .sm = _.sm, .idx = prev_idx };
            }
        }
        return null;
    }

    /// Finds the first generated `Token` matching an original source filename and `(src_line, src_col)`.
    pub fn lookupBySourceName(source_name: []const u8, src_line: u32, src_col: u32): Token? {
        for (i of 0.._.sm.sources.items.len) {
            if (std.mem.eql(u8, _.sm.sources.items[i], source_name)) {
                return _.lookupOriginal(@intCast(i), src_line, src_col);
            }
        }
        return null;
    }

    /// Collects all generated `Token`s that map from the given original `(src_id, src_line)`.
    pub fn allGeneratedForLine(
        allocator: std.mem.Allocator,
        src_id: u32,
        src_line: u32,
    ): ([]Token)! {
        let out = std.ArrayList(Token).empty;
        errdefer out.deinit(allocator);
        let lo: usize = 0;
        let hi: usize = _.sorted_indices.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const tok = _.sm.tokens.items[_.sorted_indices.items[mid]];
            const ord = compareSrcCoord(tok, src_id, src_line, 0);
            if (ord == .lt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let pos = lo;
        while (pos < _.sorted_indices.items.len) {
            const idx = _.sorted_indices.items[pos];
            const tok = _.sm.tokens.items[idx];
            if (tok.src_id != src_id or tok.src_line != src_line) break;
            try out.append(allocator, Token { .raw = tok, .sm = _.sm, .idx = idx });
            pos += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

fn compareSrcCoord(tok: RawToken, src_id: u32, src_line: u32, src_col: u32): std.math.Order {
    if (tok.src_id < src_id) return .lt;
    if (tok.src_id > src_id) return .gt;
    return compareLineCol(tok.src_line, tok.src_col, src_line, src_col);
}

const ReverseSortCtx = struct {
    tokens: []const RawToken,

    pub static fn lessThan(ctx: ReverseSortCtx, a_idx: usize, b_idx: usize): bool {
        const a = ctx.tokens[a_idx];
        const b = ctx.tokens[b_idx];
        const ord = compareSrcCoord(a, b.src_id, b.src_line, b.src_col);
        if (ord != .eq) return ord == .lt;
        return compareLineCol(a.dst_line, a.dst_col, b.dst_line, b.dst_col) == .lt;
    }
};
