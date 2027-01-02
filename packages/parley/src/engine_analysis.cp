import { ManagedVec, ManagedAutoMap } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley_engine/src/{lru_cache,break_overrides,itemize,analyzer,analysis}.rs
// Copyright 2025-2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// 1:1 pure CP port of parley_engine/src/{lru_cache,break_overrides,itemize,analyzer,analysis}.rs.

//! Text analysis, LRU cache, line-break opportunity overrides, and itemization.
//!
//! Analysis is performed prior to shaping and is independent of fonts, turning UTF-8 text into
//! `EngineTextAnalysis`.

import {
    BaseDirection,
    WordBreak,
    OverflowWrap,
} from "./style.cp";

import {
    LineBreak,
} from "./resolve.cp";

import {
    decodeUtf8Next,
} from "./bidi.cp";

import {
    Uax14Class,
    classifyUax14,
} from "./line_break.cp";

import {
    EngineBidiLevel,
    EngineBidiClass,
    EngineBidiCharInput,
    EngineBidiResolver,
    engineBidiClassForCodepoint,
    engineBidiMirroringGlyph,
    engineBidiNeedsResolution,
    engineBidiIsResetAtLineEnd,
} from "./engine_bidi.cp";

// ============================================================================
// Compile-Time Feature Gates (mirroring parley_engine/src/analysis.rs)
// ============================================================================

/// Compile-time feature gate mirroring `parley_engine` Cargo feature `complex-scripts`.
///
/// When enabled, complex-script dictionary segmentation hooks are selected by default.
pub const FEATURE_COMPLEX_SCRIPTS: bool = true;

/// Returns `true` when complex-script dictionary segmentation is enabled at compile time.
@cfg(FEATURE_COMPLEX_SCRIPTS)
pub fn engineHasComplexScripts(): bool {
    return true;
}

/// Returns `false` when complex-script dictionary segmentation is disabled at compile time.
@cfg(not(FEATURE_COMPLEX_SCRIPTS))
pub fn engineHasComplexScripts(): bool {
    return false;
}

// ============================================================================
// Part 1: EngineLruCache (O(1) Hash + Doubly-Linked List Eviction Cache)
// ============================================================================

/// Sentinel index indicating an empty link in `EngineLruCache`.
pub const ENGINE_LRU_NONE: usize = 0xFFFFFFFFFFFFFFFF;

/// A single doubly-linked list node stored inside `EngineLruCache`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineLruNode {
    /// 64-bit cache key hash/identifier.
    key: u64 = 0;
    /// Cached payload handle/value (e.g. shaped run index or cached analysis handle).
    value: u64 = 0;
    /// Secondary payload tag or auxiliary metadata.
    aux: u64 = 0;
    /// Monotonic access epoch (matching upstream `LruStore::epoch` semantics).
    epoch: u64 = 0;
    /// Index of the more-recently-used neighbor (`ENGINE_LRU_NONE` if head).
    prev: usize = ENGINE_LRU_NONE;
    /// Index of the less-recently-used neighbor (`ENGINE_LRU_NONE` if tail).
    next: usize = ENGINE_LRU_NONE;
    /// Whether this slot is currently occupied.
    occupied: bool = false;
}

/// Result returned when probing or inserting into `EngineLruCache`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineLruLookup {
    /// Whether the key was already present in the cache.
    hit: bool = false;
    /// Slot index in the cache node pool.
    slot: usize = 0;
    /// Stored value at this slot.
    value: u64 = 0;
    /// Stored auxiliary metadata at this slot.
    aux: u64 = 0;
}

/// A least-recently-used cache backed by an O(1) hash index and an intrusive
/// doubly-linked list for capacity-bounded O(1) eviction.
///
/// Used to cache shaping and text analysis results without unbounded memory growth.
pub struct EngineLruCache {
    allocator: std.mem.Allocator;
    /// Node pool holding active and reusable LRU entries.
    nodes: ManagedVec<EngineLruNode> = ManagedVec<EngineLruNode>.init(std.heap.page_allocator);
    /// Hash map from `key: u64` to node index in `nodes`.
    index_map: ManagedAutoMap<u64, usize> = ManagedAutoMap<u64, usize>.init(std.heap.page_allocator);
    /// Most-recently-used node index (`ENGINE_LRU_NONE` when empty).
    head: usize = ENGINE_LRU_NONE;
    /// Least-recently-used node index (`ENGINE_LRU_NONE` when empty).
    tail: usize = ENGINE_LRU_NONE;
    /// Monotonic access counter.
    epoch: u64 = 0;
    /// Maximum number of entries retained before evicting the LRU tail.
    max_entries: usize = 64;
    /// Number of currently occupied entries.
    count: usize = 0;

    /// Creates a new `EngineLruCache` with the given `max_entries` capacity.
    pub static fn init(allocator: std.mem.Allocator, max_entries: usize): EngineLruCache {
        return EngineLruCache{
            allocator: allocator,
            nodes: ManagedVec<EngineLruNode>.init(allocator),
            index_map: ManagedAutoMap<u64, usize>.init(allocator),
            max_entries: if (max_entries == 0) 1 else max_entries,
        };
    }

    /// Releases all allocations owned by the cache.
    pub fn deinit(*_) {
        _.nodes.deinit();
        _.index_map.deinit();
    }

    /// Clears all entries while retaining backing capacity.
    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.index_map.clearRetainingCapacity();
        _.head = ENGINE_LRU_NONE;
        _.tail = ENGINE_LRU_NONE;
        _.epoch = 0;
        _.count = 0;
    }

    /// Returns the number of cached entries.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns the maximum capacity of the cache.
    pub fn capacity(): usize {
        return _.max_entries;
    }

    /// Returns `true` if `key` is currently cached (does not update recency).
    pub fn contains(key: u64): bool {
        return _.index_map.contains(key);
    }

    /// Unlinks node `idx` from the doubly-linked recency list.
    fn unlink(*_, idx: usize) {
        const prev_idx = _.nodes.items[idx].prev;
        const next_idx = _.nodes.items[idx].next;
        if (prev_idx != ENGINE_LRU_NONE) {
            _.nodes.items[prev_idx].next = next_idx;
        } else {
            _.head = next_idx;
        }
        if (next_idx != ENGINE_LRU_NONE) {
            _.nodes.items[next_idx].prev = prev_idx;
        } else {
            _.tail = prev_idx;
        }
        _.nodes.items[idx].prev = ENGINE_LRU_NONE;
        _.nodes.items[idx].next = ENGINE_LRU_NONE;
    }

    /// Inserts node `idx` at the head (most-recently-used position) of the list.
    fn pushFront(*_, idx: usize) {
        _.nodes.items[idx].prev = ENGINE_LRU_NONE;
        _.nodes.items[idx].next = _.head;
        if (_.head != ENGINE_LRU_NONE) {
            _.nodes.items[_.head].prev = idx;
        } else {
            _.tail = idx;
        }
        _.head = idx;
    }

    /// Promotes an existing node `idx` to the MRU head and updates its access epoch.
    fn touch(*_, idx: usize) {
        _.epoch += 1;
        _.nodes.items[idx].epoch = _.epoch;
        if (_.head == idx) {
            return;
        }
        _.unlink(idx);
        _.pushFront(idx);
    }

    /// Looks up `key` in O(1) time. On hit, promotes the entry to MRU and returns it.
    pub fn get(*_, key: u64): EngineLruLookup? {
        if (idx := _.index_map.get(key)) {
            _.touch(idx);
            const node = _.nodes.items[idx];
            return EngineLruLookup{
                hit: true,
                slot: idx,
                value: node.value,
                aux: node.aux,
            };
        }
        return null;
    }

    /// Inserts or updates `(key, value, aux)` in O(1) time, evicting the least-recently-used
    /// entry if the cache is at capacity.
    pub fn put(*_, key: u64, value: u64, aux: u64): EngineLruLookup! {
        if (existing := _.index_map.get(key)) {
            _.nodes.items[existing].value = value;
            _.nodes.items[existing].aux = aux;
            _.touch(existing);
            return EngineLruLookup{
                hit: true,
                slot: existing,
                value: value,
                aux: aux,
            };
        }

        _.epoch += 1;
        if (_.count < _.max_entries) {
            const slot = _.nodes.items.len;
            _.nodes.push(EngineLruNode{
                key: key,
                value: value,
                aux: aux,
                epoch: _.epoch,
                prev: ENGINE_LRU_NONE,
                next: ENGINE_LRU_NONE,
                occupied: true,
            })?;
            _.index_map.put(key, slot)?;
            _.pushFront(slot);
            _.count += 1;
            return EngineLruLookup{
                hit: false,
                slot: slot,
                value: value,
                aux: aux,
            };
        }

        // Evict the least-recently-used tail node and reuse its slot in O(1).
        const victim = _.tail;
        const old_key = _.nodes.items[victim].key;
        * = _.index_map.remove(old_key);
        _.unlink(victim);

        _.nodes.items[victim].key = key;
        _.nodes.items[victim].value = value;
        _.nodes.items[victim].aux = aux;
        _.nodes.items[victim].epoch = _.epoch;
        _.nodes.items[victim].occupied = true;

        _.index_map.put(key, victim)?;
        _.pushFront(victim);
        return EngineLruLookup{
            hit: false,
            slot: victim,
            value: value,
            aux: aux,
        };
    }

    /// Returns the cached entry for `key`, or inserts `(default_value, default_aux)` on a miss.
    pub fn getOrInsert(*_, key: u64, default_value: u64, default_aux: u64): EngineLruLookup! {
        if (found := _.get(key)) {
            return found;
        }
        return _.put(key, default_value, default_aux);
    }

    /// Removes `key` from the cache if present. Returns `true` if an entry was removed.
    pub fn remove(*_, key: u64): bool {
        if (idx := _.index_map.get(key)) {
            * = _.index_map.remove(key);
            _.unlink(idx);
            _.nodes.items[idx].occupied = false;
            if (_.count > 0) {
                _.count -= 1;
            }
            return true;
        }
        return false;
    }
}

// ============================================================================
// Part 2: BreakOverrideKind & BreakOverrides (UAX #14 / CSS / Chromium)
// ============================================================================

/// Line break opportunity override decision.
///
/// - `Default`: defers to the default UAX #14 / ICU behavior (`None`)
/// - `Allow`: forces a soft line break opportunity between the pair (`Some(true)`)
/// - `Forbid`: suppresses any soft line break opportunity (`Some(false)`)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BreakOverrideKind: u8 {
    Default = 0,
    Allow = 1,
    Forbid = 2,
}

/// Context for a potential line break opportunity between two adjacent code points.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineBreakContext {
    /// The code point before the `before` code point, if any.
    before_before: u32? = null;
    /// The code point before the potential break.
    before: u32 = 0;
    /// The code point after the potential break.
    after: u32 = 0;
}

/// A single deduplicated row of an `AsciiLineBreakTable`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsciiLineBreakRow {
    /// Bits set means the pair has an override.
    overridden: u128 = 0;
    /// Bits set means a break is allowed.
    allow: u128 = 0;
}

/// Maximum number of deduplicated rows supported by `AsciiLineBreakTable`.
pub const MAX_ASCII_LINE_BREAK_ROWS: usize = 16;

/// A line break override table for ASCII character pairs (`0..128 x 0..128`).
///
/// The table is row-deduplicated. Each `before` character maps to one of
/// `row_count` distinct rows, so tables can be kept tiny.
pub struct AsciiLineBreakTable {
    /// Maps each `before` character (`0..128`) to a row in `rows`.
    row_of: [128]u8 = undefined;
    /// The distinct deduplicated rows.
    rows: [MAX_ASCII_LINE_BREAK_ROWS]AsciiLineBreakRow = undefined;
    /// Number of valid distinct rows currently stored in `rows`.
    row_count: usize = 1;

    /// Creates an empty table that defers every ASCII pair to default UAX #14 behavior.
    pub static fn empty(): AsciiLineBreakTable {
        let tbl = AsciiLineBreakTable{ row_count: 1 };
        let i: usize = 0;
        while (i < 128) : (i += 1) {
            tbl.row_of[i] = 0;
        }
        let r: usize = 0;
        while (r < MAX_ASCII_LINE_BREAK_ROWS) : (r += 1) {
            tbl.rows[r] = AsciiLineBreakRow{ overridden: 0, allow: 0 };
        }
        return tbl;
    }

    /// Look up the break override for a `(before, after)` pair.
    pub fn lookup(before: u32, after: u32): BreakOverrideKind {
        if (before >= 128 || after >= 128) {
            return .Default;
        }
        const row = _.rows[_.row_of[before as usize] as usize];
        const bit: u128 = (@as(u128, 1)) << (after as u7);
        if ((row.overridden & bit) == 0) {
            return .Default;
        }
        return if ((row.allow & bit) != 0) .Allow else .Forbid;
    }
}

/// A builder for an `AsciiLineBreakTable`.
///
/// Builds a dense `128 x 128` grid of overrides, then compresses it into a
/// row-deduplicated `AsciiLineBreakTable` via `build()`.
pub struct AsciiLineBreakTableBuilder {
    /// Bit `after` set in row `before` means the pair has an explicit override.
    overridden: [128]u128 = undefined;
    /// Bit `after` set in row `before` means a break is allowed for that pair.
    allow: [128]u128 = undefined;

    /// A builder that defers every pair to the default ICU / UAX #14 behavior.
    pub static fn new(): AsciiLineBreakTableBuilder {
        let b = AsciiLineBreakTableBuilder{};
        let i: usize = 0;
        while (i < 128) : (i += 1) {
            b.overridden[i] = 0;
            b.allow[i] = 0;
        }
        return b;
    }

    /// Override every pair in the cartesian product of the two inclusive ASCII ranges.
    pub fn withPairs(
        *_,
        before_start: u32,
        before_end: u32,
        after_start: u32,
        after_end: u32,
        allow_break: bool,
    ) {
        const b_end = if (before_end <= 0x7F) before_end else 0x7F;
        const a_end = if (after_end <= 0x7F) after_end else 0x7F;
        let b = before_start;
        while (b <= b_end) : (b += 1) {
            let a = after_start;
            while (a <= a_end) : (a += 1) {
                const bit: u128 = (@as(u128, 1)) << (a as u7);
                _.overridden[b as usize] |= bit;
                if (allow_break) {
                    _.allow[b as usize] |= bit;
                } else {
                    _.allow[b as usize] &= ~bit;
                }
            }
        }
    }

    /// Builds a dense table mirroring Chromium's preferred line breaking behavior
    /// for printable ASCII code points (`0x21..=0x7F`).
    ///
    /// Mirrors `third_party/blink/renderer/platform/text/character_property_data_generator.cc`.
    pub static fn chromium(): AsciiLineBreakTableBuilder {
        let b = AsciiLineBreakTableBuilder.new();
        const ALL_START: u32 = '!';
        const ALL_END: u32 = 0x7F;

        b.withPairs(ALL_START, ALL_END, ALL_START, ALL_END, false);
        b.withPairs(ALL_START, ALL_END, '(', '(', true);
        b.withPairs(ALL_START, ALL_END, '<', '<', true);
        b.withPairs(ALL_START, ALL_END, '[', '[', true);
        b.withPairs(ALL_START, ALL_END, '{', '{', true);
        b.withPairs('-', '-', ALL_START, ALL_END, true);
        b.withPairs('?', '?', ALL_START, ALL_END, true);
        b.withPairs('-', '-', '$', '$', false);
        b.withPairs(ALL_START, ALL_END, '!', '!', false);
        b.withPairs('?', '?', '"', '"', false);
        b.withPairs('?', '?', '\'', '\'', false);
        b.withPairs(ALL_START, ALL_END, ')', ')', false);
        b.withPairs(ALL_START, ALL_END, ',', ',', false);
        b.withPairs(ALL_START, ALL_END, '.', '.', false);
        b.withPairs(ALL_START, ALL_END, '/', '/', false);
        b.withPairs('-', '-', '0', '9', false);
        b.withPairs(ALL_START, ALL_END, ':', ':', false);
        b.withPairs(ALL_START, ALL_END, ';', ';', false);
        b.withPairs(ALL_START, ALL_END, '?', '?', false);
        b.withPairs(ALL_START, ALL_END, ']', ']', false);
        b.withPairs(ALL_START, ALL_END, '}', '}', false);
        b.withPairs('$', '$', ALL_START, ALL_END, false);
        b.withPairs('\'', '\'', ALL_START, ALL_END, false);
        b.withPairs('(', '(', ALL_START, ALL_END, false);
        b.withPairs('/', '/', ALL_START, ALL_END, false);
        b.withPairs('0', '9', ALL_START, ALL_END, false);
        b.withPairs('<', '<', ALL_START, ALL_END, false);
        b.withPairs('@', '@', ALL_START, ALL_END, false);
        b.withPairs('A', 'Z', ALL_START, ALL_END, false);
        b.withPairs('[', '[', ALL_START, ALL_END, false);
        b.withPairs('^', '`', ALL_START, ALL_END, false);
        b.withPairs('a', 'z', ALL_START, ALL_END, false);
        b.withPairs('{', '{', ALL_START, ALL_END, false);
        b.withPairs(0x7F, 0x7F, ALL_START, ALL_END, false);
        return b;
    }

    /// Compress the dense grid into a row-deduplicated `AsciiLineBreakTable`.
    pub fn build(): AsciiLineBreakTable {
        let tbl = AsciiLineBreakTable.empty();
        let len: usize = 1; // Row 0 is reserved as the "defer everything" row.

        let b: usize = 0;
        while (b < 128) : (b += 1) {
            const ov = _.overridden[b];
            const al = _.allow[b];
            let found: usize = MAX_ASCII_LINE_BREAK_ROWS;
            let idx: usize = 0;
            while (idx < len) : (idx += 1) {
                if (tbl.rows[idx].overridden == ov && tbl.rows[idx].allow == al) {
                    found = idx;
                    break;
                }
            }
            let r: usize = 0;
            if (found < MAX_ASCII_LINE_BREAK_ROWS) {
                r = found;
            } else if (len < MAX_ASCII_LINE_BREAK_ROWS) {
                tbl.rows[len] = AsciiLineBreakRow{ overridden: ov, allow: al };
                r = len;
                len += 1;
            }
            tbl.row_of[b] = r as u8;
        }
        tbl.row_count = len;
        return tbl;
    }
}

fn isAsciiDigit(cp: u32): bool {
    return cp >= '0' && cp <= '9';
}

fn isAsciiAlphanumeric(cp: u32): bool {
    return (cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
}

/// Complete UAX #14 + CSS `word-break` / `overflow-wrap` / `line-break` break opportunity
/// override evaluator, including Chromium's Blink-compatible ASCII pair table and context rules.
pub struct BreakOverrides {
    /// Whether Chromium's special context rules (space-run break and `-` before digit) are enabled.
    enable_chromium_rules: bool = false;
    /// Row-deduplicated ASCII pair override table.
    ascii_table: AsciiLineBreakTable = AsciiLineBreakTable.empty();

    /// Creates a default `BreakOverrides` that defers all pairs to UAX #14.
    pub static fn default(): BreakOverrides {
        return BreakOverrides{
            enable_chromium_rules: false,
            ascii_table: AsciiLineBreakTable.empty(),
        };
    }

    /// Creates a `BreakOverrides` mirroring Chromium's preferred line breaking behavior.
    ///
    /// Differences from other browsers:
    /// - Compared to Safari: a `-` followed by one of `!|$|)|/|:|;|?|]|}` is suppressed in
    ///   Chromium, but broken in Safari.
    /// - Compared to Firefox: Firefox always defers to the default ICU / UAX #14 behavior.
    pub static fn chromium(): BreakOverrides {
        const builder = AsciiLineBreakTableBuilder.chromium();
        return BreakOverrides{
            enable_chromium_rules: true,
            ascii_table: builder.build(),
        };
    }

    /// Creates a custom `BreakOverrides` from a prebuilt `AsciiLineBreakTable`.
    pub static fn fromTable(table: AsciiLineBreakTable, enable_chromium_rules: bool): BreakOverrides {
        return BreakOverrides{
            enable_chromium_rules: enable_chromium_rules,
            ascii_table: table,
        };
    }

    /// Evaluates the override rule for a potential break described by `cx`.
    ///
    /// - `BreakOverrideKind.Allow`: forces a line break opportunity between the pair
    /// - `BreakOverrideKind.Forbid`: suppresses any opportunity
    /// - `BreakOverrideKind.Default`: defers to default UAX #14 / CSS rules
    pub fn evaluate(cx: LineBreakContext): BreakOverrideKind {
        if (_.enable_chromium_rules) {
            // Chrome always treats the position after a space sequence as a line break
            // opportunity, overriding UAX #14 LB13.
            if (cx.before == ' ' && cx.after != ' ') {
                return .Allow;
            }
            // Chromium suppresses breaks between '-' and a digit when it looks like a negative
            // number ("Subtract -5"), but allows breaking after '-' in tokens like "AAAA-2222".
            if (cx.before == '-' && isAsciiDigit(cx.after)) {
                if (bb := cx.before_before) {
                    return if (isAsciiAlphanumeric(bb)) .Allow else .Forbid;
                }
                return .Forbid;
            }
        }
        return _.ascii_table.lookup(cx.before, cx.after);
    }

    /// Evaluates CSS `word-break`, `line-break`, and `overflow-wrap` tailoring on top of a
    /// base UAX #14 soft-wrap decision.
    pub fn resolveWithCss(
        cx: LineBreakContext,
        base_uax14: bool,
        word_break: WordBreak,
        line_break: LineBreak,
        overflow_wrap: OverflowWrap,
        is_ja_zh: bool,
        is_grapheme_start: bool,
    ): bool {
        let opportunity = base_uax14;

        // CSS `line-break: anywhere` allows a break around every grapheme cluster.
        if (line_break == .Anywhere) {
            opportunity = is_grapheme_start;
        } else {
            // CSS `word-break` tailoring
            switch (word_break) {
                .BreakAll => {
                    if (is_grapheme_start && !isWhitespaceForBreak(cx.before) && !isWhitespaceForBreak(cx.after)) {
                        const ca = classifyUax14(cx.after);
                        if (ca != .CL && ca != .CP && ca != .EX && ca != .NS && ca != .IS) {
                            opportunity = true;
                        }
                    }
                },
                .KeepAll => {
                    // Suppresses soft breaks between CJK/Hangul ideographic characters.
                    if (isCjkIdeographOrKana(cx.before) && isCjkIdeographOrKana(cx.after)) {
                        opportunity = false;
                    }
                },
                .Normal => {},
            }

            // CSS `line-break` strictness tailoring (especially for ja/zh small kana & punctuation)
            if (line_break == .Loose) {
                if (isSmallKanaOrIteration(cx.after) || cx.after == 0x2010 || cx.after == 0x2013) {
                    opportunity = true;
                }
            } else if (line_break == .Strict) {
                if (isSmallKanaOrIteration(cx.after)) {
                    opportunity = false;
                }
            } else if (line_break == .Normal && is_ja_zh) {
                if (isSmallKanaOrIteration(cx.after)) {
                    opportunity = true;
                }
            }
        }

        // `overflow-wrap: anywhere` / `break-word` does not change normal wrap opportunities
        // except when forced by overflow, but we keep the parameter explicit for callers.
        * = overflow_wrap;

        // Explicit table / Chromium override takes precedence over base & CSS rules.
        const ov = _.evaluate(cx);
        return switch (ov) {
            .Allow => true,
            .Forbid => false,
            .Default => opportunity,
        };
    }
}

fn isWhitespaceForBreak(cp: u32): bool {
    return cp == ' ' || cp == '\t' || cp == 0x3000 || cp == '\n' || cp == '\r';
}

fn isCjkIdeographOrKana(cp: u32): bool {
    return (cp >= 0x4E00 && cp <= 0x9FFF)
        || (cp >= 0x3400 && cp <= 0x4DBF)
        || (cp >= 0x3040 && cp <= 0x30FF)
        || (cp >= 0xAC00 && cp <= 0xD7AF)
        || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0x20000 && cp <= 0x2A6DF);
}

fn isSmallKanaOrIteration(cp: u32): bool {
    return cp == 0x3041 || cp == 0x3043 || cp == 0x3045 || cp == 0x3047 || cp == 0x3049
        || cp == 0x3063 || cp == 0x3083 || cp == 0x3085 || cp == 0x3087 || cp == 0x308E
        || cp == 0x3095 || cp == 0x3096
        || cp == 0x30A1 || cp == 0x30A3 || cp == 0x30A5 || cp == 0x30A7 || cp == 0x30A9
        || cp == 0x30C3 || cp == 0x30E3 || cp == 0x30E5 || cp == 0x30E7 || cp == 0x30EE
        || cp == 0x30F5 || cp == 0x30F6
        || cp == 0x3005 || cp == 0x303B || cp == 0x309D || cp == 0x309E
        || cp == 0x30FD || cp == 0x30FE || cp == 0x30FC;
}

// ============================================================================
// Part 3: Unicode Script, General Category, Grapheme Break, & CharProperties
// ============================================================================

/// Unicode Script property values used by `EngineTextAnalysis` and `EngineItemizer`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineScript: u8 {
    Common = 0,
    Inherited = 1,
    Unknown = 2,
    Latin = 3,
    Greek = 4,
    Cyrillic = 5,
    Arabic = 6,
    Hebrew = 7,
    Devanagari = 8,
    Bengali = 9,
    Tamil = 10,
    Thai = 11,
    Lao = 12,
    Khmer = 13,
    Myanmar = 14,
    Han = 15,
    Hiragana = 16,
    Katakana = 17,
    Hangul = 18,
    Armenian = 19,
    Georgian = 20,
    Ethiopic = 21,
    Syriac = 22,
    Tibetan = 23,

    /// Returns `true` if this script is a concrete script (not Common, Unknown, or Inherited).
    pub fn isReal(): bool {
        return _ != .Common && _ != .Unknown && _ != .Inherited;
    }

    /// Returns the 4-byte ISO 15924 OpenType script tag (packed big-endian `u32`).
    pub fn tag(): u32 {
        return switch (_) {
            .Common => 0x5A797979,    // "Zyyy"
            .Inherited => 0x5A696E68, // "Zinh"
            .Unknown => 0x5A7A7A7A,   // "Zzzz"
            .Latin => 0x4C61746E,     // "Latn"
            .Greek => 0x4772656B,     // "Grek"
            .Cyrillic => 0x4379726C,  // "Cyrl"
            .Arabic => 0x41726162,    // "Arab"
            .Hebrew => 0x48656272,    // "Hebr"
            .Devanagari => 0x44657661,// "Deva"
            .Bengali => 0x42656E67,   // "Beng"
            .Tamil => 0x54616D6C,     // "Taml"
            .Thai => 0x54686169,      // "Thai"
            .Lao => 0x4C616F6F,       // "Laoo"
            .Khmer => 0x4B686D72,     // "Khmr"
            .Myanmar => 0x4D796D72,   // "Mymr"
            .Han => 0x48616E69,       // "Hani"
            .Hiragana => 0x48697261,  // "Hira"
            .Katakana => 0x4B617461,  // "Kana"
            .Hangul => 0x48616E67,    // "Hang"
            .Armenian => 0x41726D6E,  // "Armn"
            .Georgian => 0x47656F72,  // "Geor"
            .Ethiopic => 0x45746869,  // "Ethi"
            .Syriac => 0x53797263,    // "Syrc"
            .Tibetan => 0x54696274,   // "Tibt"
        };
    }
}

/// Coarse Unicode General Category needed for shaping and control classification.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineGeneralCategory: u8 {
    Letter = 0,
    Mark = 1,
    Number = 2,
    Punctuation = 3,
    Symbol = 4,
    Separator = 5,
    Control = 6,
    Format = 7,
    LineSeparator = 8,
    ParagraphSeparator = 9,
    Other = 10,
}

/// UAX #29 `Grapheme_Cluster_Break` property subset for grapheme segmentation and normalization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineGraphemeClusterBreak: u8 {
    Other = 0,
    CR = 1,
    LF = 2,
    Control = 3,
    Extend = 4,
    ZWJ = 5,
    RegionalIndicator = 6,
    Prepend = 7,
    SpacingMark = 8,
    ExtendedPictographic = 9,
}

/// All Unicode character properties computed for a single scalar value in one pass.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineCharProperties {
    script: EngineScript = .Common;
    general_category: EngineGeneralCategory = .Other;
    grapheme_cluster_break: EngineGraphemeClusterBreak = .Other;
    bidi_class: EngineBidiClass = .OtherNeutral;
    uax14_class: Uax14Class = .XX;
    is_variation_selector: bool = false;
    is_regional_indicator: bool = false;
    is_emoji: bool = false;
    is_emoji_presentation: bool = false;
    is_emoji_modifier: bool = false;
    is_emoji_modifier_base: bool = false;
    is_emoji_or_pictograph: bool = false;
    is_default_ignorable: bool = false;
    is_mandatory_linebreak: bool = false;
    needs_dictionary_word_break: bool = false;
}

/// Classifies a Unicode scalar value into its `EngineScript`.
pub fn classifyEngineScript(cp: u32): EngineScript {
    // Inherited combining marks & variation selectors
    if ((cp >= 0x0300 && cp <= 0x036F)
        || (cp >= 0x1AB0 && cp <= 0x1AFF)
        || (cp >= 0x1DC0 && cp <= 0x1DFF)
        || (cp >= 0x20D0 && cp <= 0x20FF)
        || (cp >= 0xFE00 && cp <= 0xFE0F)
        || (cp >= 0xFE20 && cp <= 0xFE2F)
        || (cp >= 0xE0100 && cp <= 0xE01EF)
        || cp == 0x200C || cp == 0x200D) {
        return .Inherited;
    }
    // Latin
    if ((cp >= 'A' && cp <= 'Z')
        || (cp >= 'a' && cp <= 'z')
        || (cp >= 0x00C0 && cp <= 0x024F)
        || (cp >= 0x1E00 && cp <= 0x1EFF)
        || (cp >= 0x2C60 && cp <= 0x2C7F)
        || (cp >= 0xA720 && cp <= 0xA7FF)) {
        return .Latin;
    }
    // Greek
    if ((cp >= 0x0370 && cp <= 0x03FF) || (cp >= 0x1F00 && cp <= 0x1FFF)) {
        return .Greek;
    }
    // Cyrillic
    if ((cp >= 0x0400 && cp <= 0x052F) || (cp >= 0x2DE0 && cp <= 0x2DFF) || (cp >= 0xA640 && cp <= 0xA69F)) {
        return .Cyrillic;
    }
    // Armenian
    if (cp >= 0x0530 && cp <= 0x058F) return .Armenian;
    // Hebrew
    if ((cp >= 0x0590 && cp <= 0x05FF) || (cp >= 0xFB1D && cp <= 0xFB4F)) return .Hebrew;
    // Arabic
    if ((cp >= 0x0600 && cp <= 0x06FF)
        || (cp >= 0x0750 && cp <= 0x077F)
        || (cp >= 0x08A0 && cp <= 0x08FF)
        || (cp >= 0xFB50 && cp <= 0xFDFF)
        || (cp >= 0xFE70 && cp <= 0xFEFF)) {
        return .Arabic;
    }
    // Syriac
    if (cp >= 0x0700 && cp <= 0x074F) return .Syriac;
    // Devanagari, Bengali, Tamil
    if (cp >= 0x0900 && cp <= 0x097F) return .Devanagari;
    if (cp >= 0x0980 && cp <= 0x09FF) return .Bengali;
    if (cp >= 0x0B80 && cp <= 0x0BFF) return .Tamil;
    // Thai, Lao, Tibetan, Myanmar, Georgian, Ethiopic, Khmer
    if (cp >= 0x0E00 && cp <= 0x0E7F) return .Thai;
    if (cp >= 0x0E80 && cp <= 0x0EFF) return .Lao;
    if (cp >= 0x0F00 && cp <= 0x0FFF) return .Tibetan;
    if (cp >= 0x1000 && cp <= 0x109F) return .Myanmar;
    if (cp >= 0x10A0 && cp <= 0x10FF) return .Georgian;
    if (cp >= 0x1200 && cp <= 0x137F) return .Ethiopic;
    if (cp >= 0x1780 && cp <= 0x17FF) return .Khmer;
    // Hiragana, Katakana, Hangul, Han
    if (cp >= 0x3040 && cp <= 0x309F) return .Hiragana;
    if ((cp >= 0x30A0 && cp <= 0x30FF) || (cp >= 0x31F0 && cp <= 0x31FF)) return .Katakana;
    if ((cp >= 0x1100 && cp <= 0x11FF)
        || (cp >= 0x3130 && cp <= 0x318F)
        || (cp >= 0xAC00 && cp <= 0xD7AF)) {
        return .Hangul;
    }
    if ((cp >= 0x4E00 && cp <= 0x9FFF)
        || (cp >= 0x3400 && cp <= 0x4DBF)
        || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0x20000 && cp <= 0x2CEAF)) {
        return .Han;
    }
    if (cp > 0x10FFFF) return .Unknown;
    return .Common;
}

/// Computes `EngineCharProperties` for a single Unicode code point.
pub fn computeEngineCharProperties(cp: u32): EngineCharProperties {
    let props = EngineCharProperties{};
    props.script = classifyEngineScript(cp);
    props.bidi_class = engineBidiClassForCodepoint(cp);
    props.uax14_class = classifyUax14(cp);

    props.is_variation_selector =
        (cp >= 0xFE00 && cp <= 0xFE0F)
        || (cp >= 0x180B && cp <= 0x180D)
        || (cp >= 0xE0100 && cp <= 0xE01EF);
    props.is_regional_indicator = cp >= 0x1F1E6 && cp <= 0x1F1FF;
    props.is_emoji_modifier = cp >= 0x1F3FB && cp <= 0x1F3FF;
    props.is_emoji_modifier_base =
        (cp >= 0x1F466 && cp <= 0x1F487)
        || (cp >= 0x1F574 && cp <= 0x1F575)
        || (cp >= 0x1F590 && cp <= 0x1F596)
        || (cp >= 0x1F645 && cp <= 0x1F64F)
        || (cp >= 0x1F90C && cp <= 0x1F93F)
        || (cp >= 0x261D && cp <= 0x261D)
        || (cp >= 0x270A && cp <= 0x270D);
    props.is_emoji_presentation =
        (cp >= 0x1F300 && cp <= 0x1FAFF)
        || (cp >= 0x231A && cp <= 0x231B)
        || (cp >= 0x23E9 && cp <= 0x23EC)
        || cp == 0x23F0 || cp == 0x23F3
        || (cp >= 0x25FD && cp <= 0x25FE)
        || cp == 0x2614 || cp == 0x2615
        || (cp >= 0x2648 && cp <= 0x2653)
        || cp == 0x267F || cp == 0x2693 || cp == 0x26A1
        || (cp >= 0x26AA && cp <= 0x26AB)
        || (cp >= 0x26BD && cp <= 0x26BE)
        || (cp >= 0x26C4 && cp <= 0x26C5)
        || cp == 0x26CE || cp == 0x26D4 || cp == 0x26EA
        || (cp >= 0x26F2 && cp <= 0x26F3)
        || cp == 0x26F5 || cp == 0x26FA || cp == 0x26FD
        || cp == 0x2705 || (cp >= 0x270A && cp <= 0x270B)
        || cp == 0x2728 || cp == 0x274C || cp == 0x274E
        || (cp >= 0x2753 && cp <= 0x2755) || cp == 0x2757
        || (cp >= 0x2795 && cp <= 0x2797) || cp == 0x27B0 || cp == 0x27BF;
    props.is_emoji =
        props.is_emoji_presentation
        || props.is_regional_indicator
        || props.is_emoji_modifier
        || (cp >= 0x2600 && cp <= 0x27BF)
        || (cp >= 0x2300 && cp <= 0x23FF)
        || cp == 0x00A9 || cp == 0x00AE || cp == 0x203C || cp == 0x2049
        || cp == 0x2122 || cp == 0x2139 || (cp >= 0x2194 && cp <= 0x2199)
        || (cp >= 0x21A9 && cp <= 0x21AA);
    props.is_emoji_or_pictograph =
        props.is_emoji
        || (cp >= 0x1F000 && cp <= 0x1FAFF)
        || (cp >= 0x2600 && cp <= 0x27BF);

    props.is_mandatory_linebreak =
        cp == '\n' || cp == '\r' || cp == 0x000B || cp == 0x000C
        || cp == 0x0085 || cp == 0x2028 || cp == 0x2029;

    props.is_default_ignorable =
        cp == 0x00AD || cp == 0x034F || cp == 0x061C
        || (cp >= 0x115F && cp <= 0x1160)
        || (cp >= 0x17B4 && cp <= 0x17B5)
        || (cp >= 0x180B && cp <= 0x180F)
        || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x202A && cp <= 0x202E)
        || (cp >= 0x2060 && cp <= 0x206F)
        || cp == 0x3164
        || (cp >= 0xFE00 && cp <= 0xFE0F)
        || cp == 0xFEFF
        || cp == 0xFFA0
        || (cp >= 0xE0000 && cp <= 0xE0FFF);

    // General Category
    if (cp <= 0x001F || (cp >= 0x007F && cp <= 0x009F)) {
        props.general_category = .Control;
    } else if (cp == 0x2028) {
        props.general_category = .LineSeparator;
    } else if (cp == 0x2029) {
        props.general_category = .ParagraphSeparator;
    } else if (cp == 0x00AD || cp == 0x061C || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x202A && cp <= 0x202E)
        || (cp >= 0x2060 && cp <= 0x206F)
        || cp == 0xFEFF) {
        props.general_category = .Format;
    } else if (cp == ' ' || cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A)
        || cp == 0x202F || cp == 0x205F || cp == 0x3000) {
        props.general_category = .Separator;
    } else if (props.bidi_class == .NonspacingMark || props.is_variation_selector) {
        props.general_category = .Mark;
    } else if ((cp >= '0' && cp <= '9') || (cp >= 0x0660 && cp <= 0x0669) || (cp >= 0x06F0 && cp <= 0x06F9)) {
        props.general_category = .Number;
    } else if (props.script.isReal()) {
        props.general_category = .Letter;
    } else if (props.is_emoji_or_pictograph) {
        props.general_category = .Symbol;
    } else {
        props.general_category = .Punctuation;
    }

    // Grapheme Cluster Break
    if (cp == '\r') {
        props.grapheme_cluster_break = .CR;
    } else if (cp == '\n') {
        props.grapheme_cluster_break = .LF;
    } else if (cp == 0x200D) {
        props.grapheme_cluster_break = .ZWJ;
    } else if (props.is_regional_indicator) {
        props.grapheme_cluster_break = .RegionalIndicator;
    } else if (props.general_category == .Control || props.general_category == .LineSeparator || props.general_category == .ParagraphSeparator) {
        props.grapheme_cluster_break = .Control;
    } else if (props.general_category == .Mark || cp == 0x200C || props.is_emoji_modifier) {
        props.grapheme_cluster_break = .Extend;
    } else if ((cp >= 0x0903 && cp <= 0x0903) || (cp >= 0x093E && cp <= 0x0940) || (cp >= 0x0949 && cp <= 0x094C)) {
        props.grapheme_cluster_break = .SpacingMark;
    } else if (props.is_emoji_or_pictograph) {
        props.grapheme_cluster_break = .ExtendedPictographic;
    } else {
        props.grapheme_cluster_break = .Other;
    }

    // Complex scripts needing dictionary word break (UAX #29 WB999 fallback)
    props.needs_dictionary_word_break = switch (props.script) {
        .Han, .Hiragana, .Thai, .Lao, .Khmer, .Myanmar => true,
        else => false,
    };

    return props;
}

/// All characters contribute to shaping except:
/// - Control characters
/// - Line/Paragraph separators
/// - Format characters, unless they use the "Inherited" script
pub fn engineContributesToShaping(general_category: EngineGeneralCategory, script: EngineScript): bool {
    if (general_category == .Control
        || general_category == .LineSeparator
        || general_category == .ParagraphSeparator) {
        return false;
    }
    return !(general_category == .Format && script != .Inherited);
}

// ============================================================================
// Part 4: EngineCharInfo (16-bit packed per-character analysis flags)
// ============================================================================

/// Per-character analysis info.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineCharInfo {
    /// The Unicode script this character belongs to.
    script: EngineScript = .Common;
    /// Packed 16-bit analysis flags.
    flags: u16 = 0;

    pub const VARIATION_SELECTOR_SHIFT: u4 = 0;
    pub const REGION_INDICATOR_SHIFT: u4 = 1;
    pub const CONTROL_SHIFT: u4 = 2;
    pub const EMOJI_OR_PICTOGRAPH_SHIFT: u4 = 3;
    pub const CONTRIBUTES_TO_SHAPING_SHIFT: u4 = 4;
    pub const FORCE_NORMALIZE_SHIFT: u4 = 5;
    pub const GRAPHEME_START_SHIFT: u4 = 6;
    pub const WORD_BOUNDARY_SHIFT: u4 = 7;
    pub const SOFT_WRAP_OPPORTUNITY_SHIFT: u4 = 8;
    pub const EMOJI_SHIFT: u4 = 9;
    pub const EMOJI_PRESENTATION_SHIFT: u4 = 10;
    pub const EMOJI_MODIFIER_SHIFT: u4 = 11;
    pub const EMOJI_MODIFIER_BASE_SHIFT: u4 = 12;
    pub const INLINE_OBJECT_SHIFT: u4 = 13;
    pub const DEFAULT_IGNORABLE_SHIFT: u4 = 14;
    pub const BIDI_RESET_AT_LINE_END_SHIFT: u4 = 15;

    pub const VARIATION_SELECTOR_MASK: u16 = 0x0001;
    pub const REGION_INDICATOR_MASK: u16 = 0x0002;
    pub const CONTROL_MASK: u16 = 0x0004;
    pub const EMOJI_OR_PICTOGRAPH_MASK: u16 = 0x0008;
    pub const CONTRIBUTES_TO_SHAPING_MASK: u16 = 0x0010;
    pub const FORCE_NORMALIZE_MASK: u16 = 0x0020;
    pub const GRAPHEME_START_MASK: u16 = 0x0040;
    pub const WORD_BOUNDARY_MASK: u16 = 0x0080;
    pub const SOFT_WRAP_OPPORTUNITY_MASK: u16 = 0x0100;
    pub const EMOJI_MASK: u16 = 0x0200;
    pub const EMOJI_PRESENTATION_MASK: u16 = 0x0400;
    pub const EMOJI_MODIFIER_MASK: u16 = 0x0800;
    pub const EMOJI_MODIFIER_BASE_MASK: u16 = 0x1000;
    pub const INLINE_OBJECT_MASK: u16 = 0x2000;
    pub const DEFAULT_IGNORABLE_MASK: u16 = 0x4000;
    pub const BIDI_RESET_AT_LINE_END_MASK: u16 = 0x8000;

    /// Constructs an `EngineCharInfo` from individual boolean properties.
    pub static fn new(
        script: EngineScript,
        is_variation_selector: bool,
        is_region_indicator: bool,
        is_control: bool,
        is_emoji_or_pictograph: bool,
        contributes_to_shaping: bool,
        force_normalize: bool,
        is_grapheme_start: bool,
        is_word_boundary: bool,
        is_soft_wrap_opportunity: bool,
        is_emoji: bool,
        is_emoji_presentation: bool,
        is_emoji_modifier: bool,
        is_emoji_modifier_base: bool,
        is_default_ignorable: bool,
        is_bidi_reset_at_line_end: bool,
    ): EngineCharInfo {
        let f: u16 = 0;
        if (is_variation_selector) f |= EngineCharInfo.VARIATION_SELECTOR_MASK;
        if (is_region_indicator) f |= EngineCharInfo.REGION_INDICATOR_MASK;
        if (is_control) f |= EngineCharInfo.CONTROL_MASK;
        if (is_emoji_or_pictograph) f |= EngineCharInfo.EMOJI_OR_PICTOGRAPH_MASK;
        if (contributes_to_shaping) f |= EngineCharInfo.CONTRIBUTES_TO_SHAPING_MASK;
        if (force_normalize) f |= EngineCharInfo.FORCE_NORMALIZE_MASK;
        if (is_grapheme_start) f |= EngineCharInfo.GRAPHEME_START_MASK;
        if (is_word_boundary) f |= EngineCharInfo.WORD_BOUNDARY_MASK;
        if (is_soft_wrap_opportunity) f |= EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK;
        if (is_emoji) f |= EngineCharInfo.EMOJI_MASK;
        if (is_emoji_presentation) f |= EngineCharInfo.EMOJI_PRESENTATION_MASK;
        if (is_emoji_modifier) f |= EngineCharInfo.EMOJI_MODIFIER_MASK;
        if (is_emoji_modifier_base) f |= EngineCharInfo.EMOJI_MODIFIER_BASE_MASK;
        if (is_default_ignorable) f |= EngineCharInfo.DEFAULT_IGNORABLE_MASK;
        if (is_bidi_reset_at_line_end) f |= EngineCharInfo.BIDI_RESET_AT_LINE_END_MASK;
        return EngineCharInfo{ script: script, flags: f };
    }

    /// Whether this character is a variation selector.
    pub fn isVariationSelector(): bool {
        return (_.flags & EngineCharInfo.VARIATION_SELECTOR_MASK) != 0;
    }

    /// Whether this character is a regional indicator symbol.
    pub fn isRegionIndicator(): bool {
        return (_.flags & EngineCharInfo.REGION_INDICATOR_MASK) != 0;
    }

    /// Whether this character is a control character.
    pub fn isControl(): bool {
        return (_.flags & EngineCharInfo.CONTROL_MASK) != 0;
    }

    /// Returns whether the character has either of the `Emoji` or `Extended_Pictographic` properties.
    pub fn isEmojiOrPictograph(): bool {
        return (_.flags & EngineCharInfo.EMOJI_OR_PICTOGRAPH_MASK) != 0;
    }

    /// Whether this character has the `Emoji` property (UTS #51).
    pub fn isEmoji(): bool {
        return (_.flags & EngineCharInfo.EMOJI_MASK) != 0;
    }

    /// Whether this character has the `Emoji_Presentation` property (UTS #51), i.e. it is
    /// displayed as an emoji by default.
    pub fn isEmojiPresentation(): bool {
        return (_.flags & EngineCharInfo.EMOJI_PRESENTATION_MASK) != 0;
    }

    /// Whether this character has the `Emoji_Modifier` property (UTS #51), i.e. it is a
    /// skin tone modifier.
    pub fn isEmojiModifier(): bool {
        return (_.flags & EngineCharInfo.EMOJI_MODIFIER_MASK) != 0;
    }

    /// Whether this character has the `Emoji_Modifier_Base` property (UTS #51), i.e. it can
    /// be followed by a skin tone modifier.
    pub fn isEmojiModifierBase(): bool {
        return (_.flags & EngineCharInfo.EMOJI_MODIFIER_BASE_MASK) != 0;
    }

    /// Whether this character has the `Default_Ignorable_Code_Point` property.
    ///
    /// This property is used in Parley to disable letter-spacing for some atoms, matching Blink.
    pub fn isDefaultIgnorable(): bool {
        return (_.flags & EngineCharInfo.DEFAULT_IGNORABLE_MASK) != 0;
    }

    /// Whether according to UAX #9 rule L1, this character's bidi level should be reset to
    /// the paragraph's bidi level when it's part of whitespace that ends the line.
    pub fn isBidiResetAtLineEnd(): bool {
        return (_.flags & EngineCharInfo.BIDI_RESET_AT_LINE_END_MASK) != 0;
    }

    /// Whether this character contributes glyphs to shaping (`false` for control characters and
    /// most format characters).
    pub fn contributesToShaping(): bool {
        return (_.flags & EngineCharInfo.CONTRIBUTES_TO_SHAPING_MASK) != 0;
    }

    /// Whether this character should be normalized before glyph mapping during shaping.
    pub fn forceNormalize(): bool {
        return (_.flags & EngineCharInfo.FORCE_NORMALIZE_MASK) != 0;
    }

    /// Whether this character begins a grapheme cluster (UAX #29 § 3).
    pub fn isGraphemeStart(): bool {
        return (_.flags & EngineCharInfo.GRAPHEME_START_MASK) != 0;
    }

    /// Whether there is a word boundary before this character (UAX #29 § 4).
    pub fn isWordBoundary(): bool {
        return (_.flags & EngineCharInfo.WORD_BOUNDARY_MASK) != 0;
    }

    /// Whether there is a soft wrap opportunity before this character (UAX #14).
    pub fn isSoftWrapOpportunity(): bool {
        return (_.flags & EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK) != 0;
    }

    /// Whether this character stands in for an inline object.
    pub fn isInlineObject(): bool {
        return (_.flags & EngineCharInfo.INLINE_OBJECT_MASK) != 0;
    }
}

// ============================================================================
// Part 5: ScriptRun, ItemizedRun, & EngineItemizer (UAX #24 + Paired Brackets)
// ============================================================================

/// A byte range `[start, end)` in UTF-8 source text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineByteRange {
    start: usize = 0;
    end: usize = 0;
}

/// A range of text with both byte offsets and character indices.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineTextRange {
    /// The start byte offset (inclusive).
    byte_start: usize = 0;
    /// The end byte offset (exclusive).
    byte_end: usize = 0;
    /// The start character index (inclusive).
    char_start: usize = 0;
    /// The end character index (exclusive).
    char_end: usize = 0;
}

/// A contiguous run of characters sharing a resolved concrete Unicode script
/// (after Common/Inherited disambiguation and paired-bracket script inheritance).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ScriptRun {
    /// Text range covered by this script run.
    range: EngineTextRange = EngineTextRange{};
    /// Resolved Unicode script for this run.
    script: EngineScript = .Latin;
}

/// A span of text with constant script, bidirectional embedding level, emoji flag,
/// inline-object flag, and style boundary.
///
/// Corresponds to `parley_engine::itemize::Segment`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ItemizedRun {
    /// The text range of this segment.
    range: EngineTextRange = EngineTextRange{};
    /// The bidi level of characters in this segment.
    bidi_level: EngineBidiLevel = EngineBidiLevel{};
    /// The resolved script of characters in this segment.
    ///
    /// Characters in the source text that do not have a particular script (`Common`, `Unknown`,
    /// or `Inherited`) inherit their script from surrounding context and matched paired brackets
    /// per UAX #24 Section 5.
    script: EngineScript = .Latin;
    /// Whether this run consists of emoji / extended pictographic characters.
    is_emoji: bool = false;
    /// Style run identifier active on this segment (0 when unstyled).
    style_id: u32 = 0;
    /// Whether this run represents a standalone inline object (`U+FFFC`).
    is_inline_object: bool = false;
}

/// Optional style boundary descriptor passed to `EngineItemizer`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineStyleBoundary {
    /// Byte offset where `style_id` starts (inclusive).
    byte_start: usize = 0;
    /// Byte offset where `style_id` ends (exclusive).
    byte_end: usize = 0;
    /// Style identifier for this span.
    style_id: u32 = 0;
}

/// Paired bracket stack entry used by UAX #24 §5.1 script disambiguation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ScriptBracketEntry {
    char_index: usize = 0;
    closer_cp: u32 = 0;
    script: EngineScript = .Latin;
}

/// Maximum paired bracket nesting depth for script disambiguation.
pub const MAX_SCRIPT_BRACKET_STACK: usize = 64;

/// Produces individually-shapeable `ItemizedRun`s from an `EngineTextAnalysis`.
///
/// Splits text on script changes, BiDi embedding level changes, emoji presentation boundaries,
/// inline object boundaries, and optional style range boundaries, while resolving `Common` /
/// `Inherited` / `Unknown` scripts and matching paired brackets per UAX #24 §5.1.
pub struct EngineItemizer {
    text: []const u8;
    char_info: []const EngineCharInfo;
    bidi_levels: []const EngineBidiLevel;
    char_byte_offsets: []const usize;
    char_codepoints: []const u32;
    style_boundaries: []const EngineStyleBoundary;
    paragraph_bidi_level: EngineBidiLevel = EngineBidiLevel{};
    current_char_offset: usize = 0;
    current_script: EngineScript = .Latin;
    style_cursor: usize = 0;

    /// Initializes an `EngineItemizer` over `analysis` and `text`.
    pub static fn init(
        text: []const u8,
        analysis: *const EngineTextAnalysis,
        style_boundaries: []const EngineStyleBoundary,
    ): EngineItemizer {
        let first_real: EngineScript = .Latin;
        let i: usize = 0;
        while (i < analysis.info.items.len) : (i += 1) {
            const sc = analysis.info.items[i].script;
            if (sc.isReal()) {
                first_real = sc;
                break;
            }
        }
        return EngineItemizer{
            text: text,
            char_info: analysis.info.items,
            bidi_levels: analysis.levels.items,
            char_byte_offsets: analysis.char_byte_offsets.items,
            char_codepoints: analysis.char_codepoints.items,
            style_boundaries: style_boundaries,
            paragraph_bidi_level: analysis.paragraph_level,
            current_char_offset: 0,
            current_script: first_real,
            style_cursor: 0,
        };
    }

    /// Resolves per-character concrete scripts with UAX #24 §5.1 paired-bracket inheritance:
    /// an opening bracket records the active script and its matching closing bracket inherits
    /// the same script (e.g. `hello (αβγ)` assigns `Latin` to both `(` and `)`).
    pub static fn resolveScripts(
        allocator: std.mem.Allocator,
        char_info: []const EngineCharInfo,
        char_codepoints: []const u32,
        out_scripts: *ManagedVec<EngineScript>,
    ): void! {
        if (out_scripts.buf.len == 0) out_scripts.alloc = allocator;
        out_scripts.clearRetainingCapacity();
        const n = char_info.len;
        if (n == 0) {
            return;
        }
        let first_real: EngineScript = .Latin;
        let f: usize = 0;
        while (f < n) : (f += 1) {
            if (char_info[f].script.isReal()) {
                first_real = char_info[f].script;
                break;
            }
        }

        let stack: [MAX_SCRIPT_BRACKET_STACK]ScriptBracketEntry = undefined;
        let stack_len: usize = 0;
        let active_script = first_real;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            let sc = char_info[i].script;
            const cp = if (i < char_codepoints.len) char_codepoints[i] else 0;
            const br = engineBidiMirroringGlyph(cp);

            if (br.paired_bracket_type == .Open) {
                sc = active_script;
                if (stack_len < MAX_SCRIPT_BRACKET_STACK) {
                    if (closer := br.mirroring_glyph) {
                        stack[stack_len] = ScriptBracketEntry{
                            char_index: i,
                            closer_cp: closer,
                            script: active_script,
                        };
                        stack_len += 1;
                    }
                }
            } else if (br.paired_bracket_type == .Close) {
                let matched = false;
                let k = stack_len;
                while (k > 0) {
                    k -= 1;
                    if (stack[k].closer_cp == cp) {
                        sc = stack[k].script;
                        stack_len = k;
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    sc = active_script;
                }
            } else if (!sc.isReal()) {
                sc = active_script;
            } else {
                active_script = sc;
                // Update any unresolved leading bracket entries that had not yet seen a real script.
                let b: usize = 0;
                while (b < stack_len) : (b += 1) {
                    if (!stack[b].script.isReal()) {
                        stack[b].script = sc;
                    }
                }
            }

            out_scripts.push(sc)?;
        }
    }

    /// Groups resolved per-character scripts into contiguous `ScriptRun`s.
    pub static fn collectScriptRuns(
        allocator: std.mem.Allocator,
        text: []const u8,
        analysis: *const EngineTextAnalysis,
        out_runs: *ManagedVec<ScriptRun>,
    ): void! {
        if (out_runs.buf.len == 0) out_runs.alloc = allocator;
        out_runs.clearRetainingCapacity();
        const n = analysis.info.items.len;
        if (n == 0) {
            return;
        }
        let scripts = ManagedVec<EngineScript>.init(allocator);
        defer scripts.deinit();
        EngineItemizer.resolveScripts(allocator, analysis.info.items, analysis.char_codepoints.items, &scripts)?;

        let run_start: usize = 0;
        let run_script = scripts.items[0];
        let i: usize = 1;
        while (i < n) : (i += 1) {
            if (scripts.items[i] != run_script) {
                const b_start = analysis.char_byte_offsets.items[run_start];
                const b_end = analysis.char_byte_offsets.items[i];
                out_runs.push(ScriptRun{
                    range: EngineTextRange{
                        byte_start: b_start,
                        byte_end: b_end,
                        char_start: run_start,
                        char_end: i,
                    },
                    script: run_script,
                })?;
                run_start = i;
                run_script = scripts.items[i];
            }
        }
        out_runs.push(ScriptRun{
            range: EngineTextRange{
                byte_start: analysis.char_byte_offsets.items[run_start],
                byte_end: text.len,
                char_start: run_start,
                char_end: n,
            },
            script: run_script,
        })?;
    }

    /// Looks up the active `style_id` for `byte_offset`.
    fn styleIdAt(*_, byte_offset: usize): u32 {
        while (_.style_cursor < _.style_boundaries.len
            && _.style_boundaries[_.style_cursor].byte_end <= byte_offset) {
            _.style_cursor += 1;
        }
        if (_.style_cursor < _.style_boundaries.len) {
            const sb = _.style_boundaries[_.style_cursor];
            if (byte_offset >= sb.byte_start && byte_offset < sb.byte_end) {
                return sb.style_id;
            }
        }
        return 0;
    }

    /// Produces the next `ItemizedRun`, or `null` when all characters have been consumed.
    pub fn next(*_): ItemizedRun? {
        const n = _.char_info.len;
        if (_.current_char_offset >= n) {
            return null;
        }

        const start_char = _.current_char_offset;
        const start_byte = _.char_byte_offsets[start_char];
        const item_bidi = if (_.bidi_levels.len == 0) _.paragraph_bidi_level else _.bidi_levels[start_char];
        const first_info = _.char_info[start_char];
        const item_inline = first_info.isInlineObject();
        const item_emoji = first_info.isEmojiPresentation();
        const item_style = _.styleIdAt(start_byte);

        let item_script = first_info.script;
        if (!item_script.isReal()) {
            item_script = _.current_script;
        } else {
            _.current_script = item_script;
        }

        let pos = start_char + 1;
        // Each inline object is its own standalone shaping item.
        if (!item_inline) {
            while (pos < n) : (pos += 1) {
                const info = _.char_info[pos];
                if (info.isInlineObject()) {
                    break;
                }
                const bidi_level = if (_.bidi_levels.len == 0) _.paragraph_bidi_level else _.bidi_levels[pos];
                if (bidi_level.value != item_bidi.value) {
                    break;
                }
                const is_em = info.isEmojiPresentation();
                if (is_em != item_emoji && !info.isVariationSelector() && !info.isEmojiModifier()) {
                    break;
                }
                const b_off = _.char_byte_offsets[pos];
                if (_.styleIdAt(b_off) != item_style) {
                    break;
                }
                let sc = info.script;
                if (!sc.isReal()) {
                    sc = item_script;
                }
                if (sc != item_script) {
                    break;
                }
            }
        }

        _.current_char_offset = pos;
        const end_byte = if (pos < n) _.char_byte_offsets[pos] else _.text.len;
        return ItemizedRun{
            range: EngineTextRange{
                byte_start: start_byte,
                byte_end: end_byte,
                char_start: start_char,
                char_end: pos,
            },
            bidi_level: item_bidi,
            script: item_script,
            is_emoji: item_emoji,
            style_id: item_style,
            is_inline_object: item_inline,
        };
    }

    /// Collects all itemized runs with full paired-bracket script resolution into `out_runs`.
    pub fn itemizeAll(*_, allocator: std.mem.Allocator, out_runs: *ManagedVec<ItemizedRun>): void! {
        if (out_runs.buf.len == 0) out_runs.alloc = allocator;
        out_runs.clearRetainingCapacity();
        const n = _.char_info.len;
        if (n == 0) {
            return;
        }
        let resolved_scripts = ManagedVec<EngineScript>.init(allocator);
        defer resolved_scripts.deinit();
        EngineItemizer.resolveScripts(allocator, _.char_info, _.char_codepoints, &resolved_scripts)?;

        _.style_cursor = 0;
        let start_char: usize = 0;
        while (start_char < n) {
            const start_byte = _.char_byte_offsets[start_char];
            const item_bidi = if (_.bidi_levels.len == 0) _.paragraph_bidi_level else _.bidi_levels[start_char];
            const item_script = resolved_scripts.items[start_char];
            const item_inline = _.char_info[start_char].isInlineObject();
            const item_emoji = _.char_info[start_char].isEmojiPresentation();
            const item_style = _.styleIdAt(start_byte);

            let pos = start_char + 1;
            if (!item_inline) {
                while (pos < n) : (pos += 1) {
                    const info = _.char_info[pos];
                    if (info.isInlineObject()) {
                        break;
                    }
                    const bidi_level = if (_.bidi_levels.len == 0) _.paragraph_bidi_level else _.bidi_levels[pos];
                    if (bidi_level.value != item_bidi.value) {
                        break;
                    }
                    if (resolved_scripts.items[pos] != item_script) {
                        break;
                    }
                    const is_em = info.isEmojiPresentation();
                    if (is_em != item_emoji && !info.isVariationSelector() && !info.isEmojiModifier()) {
                        break;
                    }
                    const b_off = _.char_byte_offsets[pos];
                    if (_.styleIdAt(b_off) != item_style) {
                        break;
                    }
                }
            }

            const end_byte = if (pos < n) _.char_byte_offsets[pos] else _.text.len;
            out_runs.push(ItemizedRun{
                range: EngineTextRange{
                    byte_start: start_byte,
                    byte_end: end_byte,
                    char_start: start_char,
                    char_end: pos,
                },
                bidi_level: item_bidi,
                script: item_script,
                is_emoji: item_emoji,
                style_id: item_style,
                is_inline_object: item_inline,
            })?;
            start_char = pos;
        }
        _.current_char_offset = n;
    }
}

// ============================================================================
// Part 6: EngineLineBreakConfig, EngineAnalysisOptions, EngineTextAnalysis, EngineAnalyzer
// ============================================================================

/// Configuration of line break opportunities for a range of text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineLineBreakConfig {
    /// CSS `word-break`.
    word_break: WordBreak = .Normal;
    /// CSS `line-break`.
    line_break: LineBreak = .Strict;
    /// CSS `overflow-wrap`.
    overflow_wrap: OverflowWrap = .Normal;
    /// Whether the content language is Chinese (`zh`) or Japanese (`ja`).
    ///
    /// Chinese and Japanese content uses tailored line breaking rules, which for example allow
    /// breaks before small kana and some punctuation under `LineBreak.Normal` and `LineBreak.Loose`.
    is_ja_zh: bool = false;
}

/// Associates a UTF-8 byte range `[start, end)` with an `EngineLineBreakConfig`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineLineBreakRange {
    start: usize = 0;
    end: usize = 0;
    config: EngineLineBreakConfig = EngineLineBreakConfig{};
}

/// An inline object in the source text, corresponding to a `U+FFFC` OBJECT REPLACEMENT CHARACTER.
///
/// Such an inline object is part of the paragraph, but is not part of the paragraph's text
/// (e.g. an embedded image / atomic inline).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineInlineObject {
    /// The byte index of the inline object's `U+FFFC` in the source text.
    text_byte_start: usize = 0;
    /// Whether there is a soft wrap opportunity before the inline object.
    break_before: BreakOverrideKind = .Default;
    /// Whether there is a soft wrap opportunity after the inline object.
    break_after: BreakOverrideKind = .Default;

    /// An inline object at byte `text_byte_start` with default UAX #14 LB20 break behavior.
    pub static fn new(text_byte_start: usize): EngineInlineObject {
        return EngineInlineObject{
            text_byte_start: text_byte_start,
            break_before: .Default,
            break_after: .Default,
        };
    }
}

/// Options controlling `EngineAnalyzer.analyze`.
pub struct EngineAnalysisOptions {
    /// The paragraph's base direction. Defaults to `BaseDirection.Auto`.
    base_direction: BaseDirection = .Auto;
    /// Line breaking configuration for sorted, non-overlapping ranges of the source text.
    line_break: []const EngineLineBreakRange = &.{};
    /// Ranges of the source text implementing CSS `white-space-collapse: break-spaces`.
    ///
    /// Adds a soft wrap opportunity after every space, tab, and ideographic space except
    /// directly before a mandatory break.
    break_spaces: []const EngineByteRange = &.{};
    /// Optional line-break opportunity override table/rules (e.g. `BreakOverrides.chromium()`).
    overrides: BreakOverrides = BreakOverrides.default();
    /// Sorted inline objects in the source text (each pointing at a `U+FFFC`).
    inline_objects: []const EngineInlineObject = &.{};
    /// Whether a dictionary-based word segmenter is available for CJK/Thai/Lao/Khmer/Myanmar.
    ///
    /// When `false`, UAX #29 Rule WB999 fallback is applied manually.
    has_word_dictionary: bool = false;
}

/// The line segmenter configuration key for an `EngineLineBreakConfig`.
///
/// Configurations which result in the same segmentation map to the same key.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineSegmenterKey {
    word_break: WordBreak = .Normal;
    line_break: LineBreak = .Strict;
    ja_zh: bool = false;

    /// Default segmenter key (`Normal`, `Strict`, non-CJK).
    pub const DEFAULT: EngineSegmenterKey = EngineSegmenterKey{
        word_break: .Normal,
        line_break: .Strict,
        ja_zh: false,
    };

    /// Creates an `EngineSegmenterKey` from `config`.
    pub static fn fromConfig(config: EngineLineBreakConfig): EngineSegmenterKey {
        if (config.line_break == .Anywhere) {
            return EngineSegmenterKey.DEFAULT;
        }
        const use_ja_zh = (config.line_break == .Normal || config.line_break == .Loose) && config.is_ja_zh;
        return EngineSegmenterKey{
            word_break: config.word_break,
            line_break: config.line_break,
            ja_zh: use_ja_zh,
        };
    }

    /// Returns `true` if two segmenter keys produce identical segmentation.
    pub fn eql(other: EngineSegmenterKey): bool {
        return _.word_break == other.word_break
            && _.line_break == other.line_break
            && _.ja_zh == other.ja_zh;
    }
}

/// The result of `EngineAnalyzer.analyze`.
pub struct EngineTextAnalysis {
    allocator: std.mem.Allocator;
    /// Info for each character in source order.
    info: ManagedVec<EngineCharInfo> = ManagedVec<EngineCharInfo>.init(std.heap.page_allocator);
    /// Bidi level for each character, parallel to `info`. Empty if the text is all LTR.
    levels: ManagedVec<EngineBidiLevel> = ManagedVec<EngineBidiLevel>.init(std.heap.page_allocator);
    /// Starting UTF-8 byte offset of each character, parallel to `info`.
    char_byte_offsets: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);
    /// Decoded Unicode scalar value of each character, parallel to `info`.
    char_codepoints: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator);
    /// The base bidi level of the paragraph of text.
    paragraph_level: EngineBidiLevel = EngineBidiLevel{};

    /// Create a reusable `EngineTextAnalysis`.
    pub static fn init(allocator: std.mem.Allocator): EngineTextAnalysis {
        return EngineTextAnalysis{
            allocator: allocator,
            info: ManagedVec<EngineCharInfo>.init(allocator),
            levels: ManagedVec<EngineBidiLevel>.init(allocator),
            char_byte_offsets: ManagedVec<usize>.init(allocator),
            char_codepoints: ManagedVec<u32>.init(allocator),
        };
    }

    /// Releases all allocations owned by this analysis.
    pub fn deinit(*_) {
        _.info.deinit();
        _.levels.deinit();
        _.char_byte_offsets.deinit();
        _.char_codepoints.deinit();
    }

    /// Clear the result while retaining capacity.
    pub fn clear(*_) {
        _.info.clearRetainingCapacity();
        _.levels.clearRetainingCapacity();
        _.char_byte_offsets.clearRetainingCapacity();
        _.char_codepoints.clearRetainingCapacity();
        _.paragraph_level = EngineBidiLevel.new(0);
    }

    /// The per-character info in source order.
    pub fn charInfo(): []const EngineCharInfo {
        return _.info.items;
    }

    /// The bidi level for each character, parallel to `charInfo()`.
    ///
    /// Empty when the whole paragraph is left-to-right.
    pub fn bidiLevels(): []const EngineBidiLevel {
        return _.levels.items;
    }

    /// The base bidi level of the paragraph of text.
    pub fn paragraphLevel(): EngineBidiLevel {
        return _.paragraph_level;
    }

    /// Divide `text` into individually-shapeable segments.
    ///
    /// The `text` passed in must be the same as used for producing this analysis.
    pub fn itemize(text: []const u8, style_boundaries: []const EngineStyleBoundary): EngineItemizer {
        return EngineItemizer.init(text, _, style_boundaries);
    }
}

/// Evaluates whether there is a UAX #29 grapheme cluster boundary between `prev` and `cur`.
fn isGraphemeBoundary(
    prev_props: EngineCharProperties,
    cur_props: EngineCharProperties,
    prev_cp: u32,
    cur_cp: u32,
    ri_odd: bool,
): bool {
    const a = prev_props.grapheme_cluster_break;
    const b = cur_props.grapheme_cluster_break;
    // GB3: CR x LF
    if (a == .CR && b == .LF) return false;
    // GB4 / GB5: (Control | CR | LF) ÷  and  ÷ (Control | CR | LF)
    if (a == .Control || a == .CR || a == .LF) return true;
    if (b == .Control || b == .CR || b == .LF) return true;
    // GB9: x (Extend | ZWJ)
    if (b == .Extend || b == .ZWJ) return false;
    // GB9a: x SpacingMark
    if (b == .SpacingMark) return false;
    // GB9b: Prepend x
    if (a == .Prepend) return false;
    // GB11: ZWJ x Extended_Pictographic
    if (a == .ZWJ && b == .ExtendedPictographic) return false;
    // GB12/GB13: Regional_Indicator pairs
    if (a == .RegionalIndicator && b == .RegionalIndicator && ri_odd) return false;
    * = prev_cp;
    * = cur_cp;
    return true;
}

/// Evaluates whether there is a UAX #29 word boundary between `prev` and `cur`.
fn isWordBoundary(prev_props: EngineCharProperties, cur_props: EngineCharProperties, is_grapheme_start: bool): bool {
    if (!is_grapheme_start) return false;
    if (prev_props.is_mandatory_linebreak || cur_props.is_mandatory_linebreak) return true;
    const prev_alnum = prev_props.general_category == .Letter || prev_props.general_category == .Number;
    const cur_alnum = cur_props.general_category == .Letter || cur_props.general_category == .Number;
    if (prev_alnum && cur_alnum) {
        return false;
    }
    if (prev_props.general_category == .Separator && cur_props.general_category == .Separator) {
        return false;
    }
    return true;
}

/// Evaluates whether there is a default UAX #14 soft line break opportunity between `prev` and `cur`.
fn isUax14SoftOpportunity(prev_cls: Uax14Class, cur_cls: Uax14Class): bool {
    // LB6/LB7/LB11/LB12: Never break before/after WJ, GL, or before SP/CL/CP/EX/IS/NS
    if (cur_cls == .SP || cur_cls == .WJ || cur_cls == .CL || cur_cls == .CP
        || cur_cls == .EX || cur_cls == .IS || cur_cls == .NS || cur_cls == .CM || cur_cls == .ZWJ) {
        return false;
    }
    if (prev_cls == .WJ || prev_cls == .GL || prev_cls == .OP || prev_cls == .ZWJ) {
        return false;
    }
    if (cur_cls == .GL && prev_cls != .SP && prev_cls != .BA && prev_cls != .HY) {
        return false;
    }
    // LB8: Break after ZW
    if (prev_cls == .ZW) return true;
    // LB18: Break after spaces
    if (prev_cls == .SP) return true;
    // LB20: Break before and after CB (inline object)
    if (prev_cls == .CB || cur_cls == .CB) return true;
    // LB21: Break after BA, HY, SY; break before BB
    if (prev_cls == .BA || prev_cls == .HY || prev_cls == .SY) return true;
    if (cur_cls == .BB) return true;
    // LB28/LB30b: Ideographic / Emoji characters allow breaks around them
    if (prev_cls == .ID || cur_cls == .ID) return true;
    return false;
}

/// Reusable scratch and pipeline runner for `EngineAnalyzer.analyze`.
pub struct EngineAnalyzer {
    allocator: std.mem.Allocator;
    /// Reusable UAX #9 bidirectional resolver.
    bidi: EngineBidiResolver;
    /// Reusable buffer of byte offsets of line break boundaries.
    line_boundary_positions: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);
    /// Reusable buffer of per-character BiDi inputs.
    bidi_inputs: ManagedVec<EngineBidiCharInput> = ManagedVec<EngineBidiCharInput>.init(std.heap.page_allocator);

    /// Creates a new `EngineAnalyzer`.
    pub static fn init(allocator: std.mem.Allocator): EngineAnalyzer {
        return EngineAnalyzer{
            allocator: allocator,
            bidi: EngineBidiResolver.init(allocator),
            line_boundary_positions: ManagedVec<usize>.init(allocator),
            bidi_inputs: ManagedVec<EngineBidiCharInput>.init(allocator),
        };
    }

    /// Releases all scratch allocations owned by the analyzer.
    pub fn deinit(*_) {
        _.bidi.deinit();
        _.line_boundary_positions.deinit();
        _.bidi_inputs.deinit();
    }

    /// Looks up the active `EngineLineBreakConfig` at `byte_pos`.
    static fn lineBreakConfigAt(ranges: []const EngineLineBreakRange, byte_pos: usize): EngineLineBreakConfig {
        let i: usize = 0;
        while (i < ranges.len) : (i += 1) {
            const r = ranges[i];
            if (r.start < r.end && byte_pos >= r.start && byte_pos < r.end) {
                return r.config;
            }
        }
        return EngineLineBreakConfig{};
    }

    /// Returns `true` if `byte_pos` falls within any `break_spaces` range.
    static fn inBreakSpaces(ranges: []const EngineByteRange, byte_pos: usize): bool {
        let i: usize = 0;
        while (i < ranges.len) : (i += 1) {
            const r = ranges[i];
            if (r.start < r.end && byte_pos >= r.start && byte_pos < r.end) {
                return true;
            }
        }
        return false;
    }

    /// Analyze `text`, overwriting `analysis`.
    ///
    /// Performs a single-pass pipeline over UTF-8 code points to compute character properties,
    /// grapheme/word/line-break opportunities, whitespace/hyphen/connector flags, inline objects,
    /// emoji flags, script tags, and UAX #9 BiDi embedding levels.
    pub fn analyze(
        *_,
        text: []const u8,
        options: EngineAnalysisOptions,
        analysis: *EngineTextAnalysis,
    ): void! {
        analysis.clear();
        _.line_boundary_positions.clearRetainingCapacity();
        _.bidi_inputs.clearRetainingCapacity();

        if (text.len == 0) {
            _.bidi.resolve(&.{}, options.base_direction)?;
            analysis.paragraph_level = _.bidi.baseLevel();
            return;
        }

        let prev_cp: u32? = null;
        let prev_prev_cp: u32? = null;
        let prev_props = EngineCharProperties{};
        let has_prev = false;
        let prev_is_mandatory_linebreak = false;
        let prev_is_break_space = false;
        let ri_odd = false;
        let needs_bidi_resolution = false;

        let offset: usize = 0;
        while (offset < text.len) {
            const decoded = decodeUtf8Next(text, offset);
            const byte_pos = decoded.byte_start;
            const ch = decoded.cp;
            const props = computeEngineCharProperties(ch);

            const is_grapheme_start = if (!has_prev)
                true
            else
                isGraphemeBoundary(prev_props, props, prev_cp orelse 0, ch, ri_odd);

            if (props.is_regional_indicator) {
                ri_odd = if (has_prev && prev_props.is_regional_indicator) !ri_odd else true;
            } else {
                ri_odd = false;
            }

            let is_word = if (!has_prev)
                true
            else
                isWordBoundary(prev_props, props, is_grapheme_start);

            // UAX #29 Rule WB999 fallback when no dictionary is provided for complex scripts.
            if (!is_word
                && is_grapheme_start
                && props.needs_dictionary_word_break
                && !options.has_word_dictionary) {
                is_word = true;
            }

            // CSS Text 4 § 4.3.1 `break-spaces`: soft wrap opportunity after preserved spaces.
            const after_break_space = prev_is_break_space;
            prev_is_break_space = EngineAnalyzer.inBreakSpaces(options.break_spaces, byte_pos)
                && (ch == ' ' || ch == '\t' || ch == 0x3000);

            const lb_cfg = EngineAnalyzer.lineBreakConfigAt(options.line_break, byte_pos);
            const is_mandatory = props.is_mandatory_linebreak;

            // Never have a soft wrap opportunity directly before or after a mandatory break.
            let is_soft_wrap = false;
            if (!is_mandatory && !prev_is_mandatory_linebreak && has_prev) {
                const base_uax14 = isUax14SoftOpportunity(prev_props.uax14_class, props.uax14_class)
                    || after_break_space;
                const cx = LineBreakContext{
                    before_before: prev_prev_cp,
                    before: prev_cp orelse 0,
                    after: ch,
                };
                is_soft_wrap = options.overrides.resolveWithCss(
                    cx,
                    base_uax14,
                    lb_cfg.word_break,
                    lb_cfg.line_break,
                    lb_cfg.overflow_wrap,
                    lb_cfg.is_ja_zh,
                    is_grapheme_start,
                );
                if (is_soft_wrap) {
                    _.line_boundary_positions.push(byte_pos)?;
                }
            }

            // "Extend" break chars (except ZWNJ and variation selectors) and SpacingMark
            // should be normalized first before glyph mapping.
            const force_normalize =
                (props.grapheme_cluster_break == .Extend && ch != 0x200C && !props.is_variation_selector)
                || props.grapheme_cluster_break == .SpacingMark;

            if (engineBidiNeedsResolution(props.bidi_class)) {
                needs_bidi_resolution = true;
            }

            analysis.char_byte_offsets.push(byte_pos)?;
            analysis.char_codepoints.push(ch)?;
            analysis.info.push(EngineCharInfo.new(
                props.script,
                props.is_variation_selector,
                props.is_regional_indicator,
                props.general_category == .Control,
                props.is_emoji_or_pictograph,
                engineContributesToShaping(props.general_category, props.script),
                force_normalize,
                is_grapheme_start,
                is_word,
                is_soft_wrap,
                props.is_emoji,
                props.is_emoji_presentation,
                props.is_emoji_modifier,
                props.is_emoji_modifier_base,
                props.is_default_ignorable,
                engineBidiIsResetAtLineEnd(props.bidi_class),
            ))?;

            _.bidi_inputs.push(EngineBidiCharInput{
                cp: ch,
                bidi_class: props.bidi_class,
                bracket: engineBidiMirroringGlyph(ch),
            })?;

            prev_prev_cp = prev_cp;
            prev_cp = ch;
            prev_props = props;
            has_prev = true;
            prev_is_mandatory_linebreak = is_mandatory;

            offset = if (decoded.byte_end > offset) decoded.byte_end else offset + 1;
        }

        if (options.inline_objects.len > 0) {
            EngineAnalyzer.markInlineObjects(options, analysis);
        }

        if (needs_bidi_resolution || options.base_direction == .Rtl) {
            _.bidi.resolve(_.bidi_inputs.items, options.base_direction)?;
            analysis.levels.appendSlice(_.bidi.levelsSlice())?;
            analysis.paragraph_level = _.bidi.baseLevel();
        } else {
            analysis.paragraph_level = EngineBidiLevel.new(0);
        }
    }

    /// Combines break overrides between two adjacent inline objects; `Forbid` wins over `Allow`.
    static fn combineInlineBreak(a: BreakOverrideKind, b: BreakOverrideKind): BreakOverrideKind {
        if (a == .Forbid || b == .Forbid) return .Forbid;
        if (a != .Default) return a;
        return b;
    }

    /// Mark the inline objects of `text` in `analysis.info` (see `EngineAnalysisOptions.inline_objects`).
    static fn markInlineObjects(options: EngineAnalysisOptions, analysis: *EngineTextAnalysis) {
        const FFFC_LEN: usize = 3;
        const n = analysis.info.items.len;
        let obj_idx: usize = 0;
        let char_cursor: usize = 0;

        while (obj_idx < options.inline_objects.len) : (obj_idx += 1) {
            const obj = options.inline_objects[obj_idx];
            const byte = obj.text_byte_start;

            // Advance char_cursor to the character at `byte`.
            while (char_cursor < n && analysis.char_byte_offsets.items[char_cursor] < byte) {
                char_cursor += 1;
            }
            if (char_cursor >= n || analysis.char_byte_offsets.items[char_cursor] != byte) {
                continue;
            }

            analysis.info.items[char_cursor].flags =
                (analysis.info.items[char_cursor].flags & ~EngineCharInfo.CONTRIBUTES_TO_SHAPING_MASK)
                | EngineCharInfo.INLINE_OBJECT_MASK;

            let break_before = obj.break_before;
            if (obj_idx > 0 && options.inline_objects[obj_idx - 1].text_byte_start + FFFC_LEN == byte) {
                break_before = EngineAnalyzer.combineInlineBreak(
                    options.inline_objects[obj_idx - 1].break_after,
                    obj.break_before,
                );
            }
            let break_after = obj.break_after;
            if (obj_idx + 1 < options.inline_objects.len
                && byte + FFFC_LEN == options.inline_objects[obj_idx + 1].text_byte_start) {
                break_after = EngineAnalyzer.combineInlineBreak(
                    obj.break_after,
                    options.inline_objects[obj_idx + 1].break_before,
                );
            }

            // Patch grapheme start & soft wrap opportunity at `char_cursor` (before object)
            // and `char_cursor + 1` (after object).
            const before_cp: u32? = if (char_cursor > 0) analysis.char_codepoints.items[char_cursor - 1] else null;
            const before_before_cp: u32? = if (char_cursor > 1) analysis.char_codepoints.items[char_cursor - 2] else null;
            const after_cp: u32? = if (char_cursor + 1 < n) analysis.char_codepoints.items[char_cursor + 1] else null;

            // Side 0: before the inline object
            analysis.info.items[char_cursor].flags |= EngineCharInfo.GRAPHEME_START_MASK;
            if (b_cp := before_cp) {
                const bp = computeEngineCharProperties(b_cp);
                if (!bp.is_mandatory_linebreak) {
                    const forced = options.overrides.evaluate(LineBreakContext{
                        before_before: before_before_cp,
                        before: b_cp,
                        after: 0xFFFC,
                    });
                    const lb_cfg = EngineAnalyzer.lineBreakConfigAt(options.line_break, byte);
                    const opp = switch (forced) {
                        .Allow => true,
                        .Forbid => false,
                        .Default => switch (break_before) {
                            .Allow => true,
                            .Forbid => false,
                            .Default => analysis.info.items[char_cursor].isSoftWrapOpportunity()
                                || lb_cfg.line_break == .Anywhere,
                        },
                    };
                    if (opp) {
                        analysis.info.items[char_cursor].flags |= EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK;
                    } else {
                        analysis.info.items[char_cursor].flags &= ~EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK;
                    }
                }
            }

            // Side 1: after the inline object
            if (char_cursor + 1 < n) {
                const next_idx = char_cursor + 1;
                analysis.info.items[next_idx].flags |= EngineCharInfo.GRAPHEME_START_MASK;
                if (a_cp := after_cp) {
                    const ap = computeEngineCharProperties(a_cp);
                    if (!ap.is_mandatory_linebreak) {
                        const forced = options.overrides.evaluate(LineBreakContext{
                            before_before: before_cp,
                            before: 0xFFFC,
                            after: a_cp,
                        });
                        const lb_cfg = EngineAnalyzer.lineBreakConfigAt(options.line_break, byte + FFFC_LEN);
                        const opp = switch (forced) {
                            .Allow => true,
                            .Forbid => false,
                            .Default => switch (break_after) {
                                .Allow => true,
                                .Forbid => false,
                                .Default => analysis.info.items[next_idx].isSoftWrapOpportunity()
                                    || lb_cfg.line_break == .Anywhere,
                            },
                        };
                        if (opp) {
                            analysis.info.items[next_idx].flags |= EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK;
                        } else {
                            analysis.info.items[next_idx].flags &= ~EngineCharInfo.SOFT_WRAP_OPPORTUNITY_MASK;
                        }
                    }
                }
            }
        }
    }
}
