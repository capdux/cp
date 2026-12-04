// Source: crates.io/unicode-segmentation (https://github.com/unicode-rs/unicode-segmentation)
// UAX #29 Grapheme Cluster Boundary Segmentation (GraphemeCursor, Graphemes, GraphemeIndices).
// 1:1 port of Rust `unicode-segmentation/src/grapheme.rs` (Unicode 18.0.0, incl. GB9c InCB).

import {
    GraphemeCat,
    GraphemeCatRange,
    grapheme_category,
    is_incb_linker,
    is_char_boundary,
    decode_utf8_at,
    decode_utf8_rev_at,
} from "./tables_grapheme.cp";

/// Iterator size hint bounds `(lower, upper)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    /// Minimum number of remaining elements.
    pub lower: usize,
    /// Optional maximum number of remaining elements.
    pub upper: usize?,
}

/// Byte-indexed string slice yielded by `GraphemeIndices`, `UWordBoundIndices`,
/// `UnicodeWordIndices`, `USentenceBoundIndices`, and `UnicodeSentenceIndices`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IndexedStr {
    /// Byte offset of `slice` within the original source string.
    pub offset: usize,
    /// Substring slice at `offset`.
    pub slice: string,
}

/// Discriminant for [`GraphemeIncomplete`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GraphemeIncompleteKind: u8 {
    /// More pre-context is needed before `pre_context_offset`.
    PreContext = 0,
    /// The chunk immediately preceding the current chunk is needed.
    PrevChunk = 1,
    /// The chunk immediately following the current chunk is needed.
    NextChunk = 2,
    /// The chunk given does not contain the cursor position or offset is not a char boundary.
    InvalidOffset = 3,
}

/// An error return indicating that not enough content was available in the
/// provided chunk to satisfy the query, and that more content must be provided.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GraphemeIncomplete {
    /// Which kind of incomplete input condition occurred.
    pub kind: GraphemeIncompleteKind,
    /// For `PreContext`, the byte offset at which the requested pre-context chunk must end.
    pub pre_context_offset: usize,

    /// Construct a `GraphemeIncomplete::PreContext(offset)` error.
    pub static fn preContext(offset: usize): GraphemeIncomplete {
        return GraphemeIncomplete{ kind: .PreContext, pre_context_offset: offset };
    }

    /// Construct a `GraphemeIncomplete::PrevChunk` error.
    pub static fn prevChunk(): GraphemeIncomplete {
        return GraphemeIncomplete{ kind: .PrevChunk, pre_context_offset: 0 };
    }

    /// Construct a `GraphemeIncomplete::NextChunk` error.
    pub static fn nextChunk(): GraphemeIncomplete {
        return GraphemeIncomplete{ kind: .NextChunk, pre_context_offset: 0 };
    }

    /// Construct a `GraphemeIncomplete::InvalidOffset` error.
    pub static fn invalidOffset(): GraphemeIncomplete {
        return GraphemeIncomplete{ kind: .InvalidOffset, pre_context_offset: 0 };
    }
}

/// Result of [`GraphemeCursor::is_boundary`], mirroring Rust `Result<bool, GraphemeIncomplete>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundaryBoolResult {
    /// `true` when the query succeeded; `false` when `err` is populated.
    pub ok: bool,
    /// Whether the current cursor offset is a grapheme cluster boundary (valid when `ok == true`).
    pub is_boundary: bool,
    /// Incomplete-input reason when `ok == false`.
    pub err: GraphemeIncomplete?,

    /// Construct an `Ok(value)` result.
    pub static fn okVal(value: bool): BoundaryBoolResult {
        return BoundaryBoolResult{ ok: true, is_boundary: value, err: null };
    }

    /// Construct an `Err(e)` result.
    pub static fn errVal(e: GraphemeIncomplete): BoundaryBoolResult {
        return BoundaryBoolResult{ ok: false, is_boundary: false, err: e };
    }
}

/// Result of [`GraphemeCursor::next_boundary`] / [`GraphemeCursor::prev_boundary`],
/// mirroring Rust `Result<Option<usize>, GraphemeIncomplete>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundaryOffsetResult {
    /// `true` when the query succeeded; `false` when `err` is populated.
    pub ok: bool,
    /// Next/previous boundary byte offset, or `null` when at the end/start of string.
    pub offset: usize?,
    /// Incomplete-input reason when `ok == false`.
    pub err: GraphemeIncomplete?,

    /// Construct an `Ok(Some(pos))` result.
    pub static fn okSome(pos: usize): BoundaryOffsetResult {
        return BoundaryOffsetResult{ ok: true, offset: pos, err: null };
    }

    /// Construct an `Ok(None)` result.
    pub static fn okNone(): BoundaryOffsetResult {
        return BoundaryOffsetResult{ ok: true, offset: null, err: null };
    }

    /// Construct an `Err(e)` result.
    pub static fn errVal(e: GraphemeIncomplete): BoundaryOffsetResult {
        return BoundaryOffsetResult{ ok: false, offset: null, err: e };
    }
}

// ---------------------------------------------------------------------------
// Internal State Machine Types & UAX #29 Rules
// ---------------------------------------------------------------------------

/// Discriminant for [`GraphemeState`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum GraphemeStateKind: u8 {
    /// No information is known.
    Unknown = 0,
    /// It is known to not be a boundary.
    NotBreak = 1,
    /// It is known to be a boundary.
    Break = 2,
    /// The codepoint after it has Indic_Conjunct_Break=Consonant,
    /// so there is a break before it unless preceded (after skipping
    /// zero or more InCB=Extend) by an InCB=Linker. (GB9c, Unicode 18)
    InCbConsonant = 3,
    /// The codepoint after is a Regional Indicator Symbol, so a boundary iff
    /// it is preceded by an even number of RIS codepoints. (GB12, GB13)
    Regional = 4,
    /// The codepoint after is Extended_Pictographic,
    /// so whether it's a boundary depends on pre-context according to GB11.
    Emoji = 5,
}

/// Information about a potential grapheme cluster boundary at the current cursor offset.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct GraphemeState {
    kind: GraphemeStateKind,
    /// For `Emoji`: whether the ZWJ char has been seen already and only
    /// `\p{Extended_Pictographic} Extend*` part of GB11 has to be checked.
    seen_zwj: bool,

    static fn unknown(): GraphemeState {
        return GraphemeState{ kind: .Unknown, seen_zwj: false };
    }

    static fn notBreak(): GraphemeState {
        return GraphemeState{ kind: .NotBreak, seen_zwj: false };
    }

    static fn isBreak(): GraphemeState {
        return GraphemeState{ kind: .Break, seen_zwj: false };
    }

    static fn inCbConsonant(): GraphemeState {
        return GraphemeState{ kind: .InCbConsonant, seen_zwj: false };
    }

    static fn regional(): GraphemeState {
        return GraphemeState{ kind: .Regional, seen_zwj: false };
    }

    static fn emoji(seen_zwj: bool): GraphemeState {
        return GraphemeState{ kind: .Emoji, seen_zwj: seen_zwj };
    }
}

/// Result from lookup of a pair of adjacent `GraphemeCat` categories.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum PairResult: u8 {
    /// Definitely not a break.
    NotBreak = 0,
    /// Definitely a break.
    Break = 1,
    /// A break iff not in extended mode (GB9a, GB9b).
    Extended = 2,
    /// A break unless in extended mode and preceded by an InCB=Linker
    /// (possibly followed by InCB=Extend characters). (GB9c, Unicode 18)
    InCbConsonant = 3,
    /// A break if preceded by an even number of RIS (GB12, GB13).
    Regional = 4,
    /// A break if preceded by emoji base and `Extend*` (GB11).
    Emoji = 5,
}

fn check_pair(before: GraphemeCat, after: GraphemeCat): PairResult {
    // GB3: CR × LF
    if (before == .GC_CR && after == .GC_LF) {
        return .NotBreak;
    }
    // GB4: (Control | CR | LF) ÷
    if (before == .GC_Control || before == .GC_CR || before == .GC_LF) {
        return .Break;
    }
    // GB5: ÷ (Control | CR | LF)
    if (after == .GC_Control || after == .GC_CR || after == .GC_LF) {
        return .Break;
    }
    // GB6: L × (L | V | LV | LVT)
    if (before == .GC_L && (after == .GC_L || after == .GC_V || after == .GC_LV || after == .GC_LVT)) {
        return .NotBreak;
    }
    // GB7: (LV | V) × (V | T)
    if ((before == .GC_LV || before == .GC_V) && (after == .GC_V || after == .GC_T)) {
        return .NotBreak;
    }
    // GB8: (LVT | T) × T
    if ((before == .GC_LVT || before == .GC_T) && after == .GC_T) {
        return .NotBreak;
    }
    // GB9: × (Extend | ZWJ)
    if (after == .GC_Extend || after == .GC_ZWJ) {
        return .NotBreak;
    }
    // GB9a: × SpacingMark
    if (after == .GC_SpacingMark) {
        return .Extended;
    }
    // GB9b: Prepend ×
    if (before == .GC_Prepend) {
        return .Extended;
    }
    // GB9c: InCB=Linker InCB=Extend* × InCB=Consonant
    if (after == .GC_InCB_Consonant) {
        return .InCbConsonant;
    }
    // GB11: Extended_Pictographic Extend* ZWJ × Extended_Pictographic
    if (before == .GC_ZWJ && after == .GC_Extended_Pictographic) {
        return .Emoji;
    }
    // GB12, GB13: Regional_Indicator × Regional_Indicator
    if (before == .GC_Regional_Indicator && after == .GC_Regional_Indicator) {
        return .Regional;
    }
    // GB999: Any ÷ Any
    return .Break;
}

/// `InCB=Extend` is a subset of `gcb=Extend` and `gcb=ZWJ`, so any category
/// other than those rules out the `InCB=Extend` role without inspecting the codepoint.
/// However, `InCB=Linker` is *not* necessarily a subset of those categories (since
/// Unicode 18), so callers that handle Indic conjunct break must check
/// `is_incb_linker` independently of this function.
fn may_be_incb(cat: GraphemeCat): bool {
    return cat == .GC_Extend || cat == .GC_ZWJ;
}

/// Whether `ch`, whose grapheme category is `cat`, has `Indic_Conjunct_Break=Extend`.
///
/// `InCB=Extend` is defined as
/// `[\p{gcb=Extend} \p{gcb=ZWJ}] - \p{InCB=Linker} - \p{InCB=Consonant} - U+200C`.
fn is_incb_extend(cat: GraphemeCat, ch: u32): bool {
    // ZWNJ (U+200C) is `gcb=Extend` but `InCB=None`.
    return may_be_incb(cat) && ch != 0x200C && !is_incb_linker(ch);
}

fn saturating_add_usize(a: usize, b: usize): usize {
    const max_val: usize = 0xFFFFFFFFFFFFFFFF as usize;
    if (a > max_val - b) {
        return max_val;
    }
    return a + b;
}

fn saturating_sub_usize(a: usize, b: usize): usize {
    if (a < b) {
        return 0;
    }
    return a - b;
}

fn min_usize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

// ---------------------------------------------------------------------------
// GraphemeCursor
// ---------------------------------------------------------------------------

/// Cursor-based segmenter for grapheme clusters.
///
/// This allows working with ropes and other datastructures where the string is not contiguous or
/// fully known at initialization time.
@[Copy, Clone, Debug]
pub struct GraphemeCursor {
    /// Current cursor position.
    offset: usize,
    /// Total length of the string.
    len: usize,
    /// A config flag indicating whether this cursor computes legacy or extended
    /// grapheme cluster boundaries (enables GB9a, GB9b, and GB9c if set).
    is_extended: bool,
    /// Information about the potential boundary at `offset`.
    state: GraphemeState,
    /// Category of codepoint immediately preceding cursor, if known.
    cat_before: GraphemeCat?,
    /// Category of codepoint immediately after cursor, if known.
    cat_after: GraphemeCat?,
    /// If set, at least one more codepoint immediately preceding this offset
    /// is needed to resolve whether there's a boundary at `offset`.
    pre_context_offset: usize?,
    /// The number of `InCB=Linker` codepoints preceding `offset`
    /// (potentially intermingled with `InCB=Extend`).
    incb_linker_count: usize?,
    /// The number of RIS codepoints preceding `offset`. If `pre_context_offset`
    /// is set, then counts the number of RIS between that and `offset`, otherwise
    /// is an accurate count relative to the string.
    ris_count: usize?,
    /// Set if a call to `prev_boundary` or `next_boundary` was suspended due
    /// to needing more input.
    resuming: bool,
    /// Cached grapheme category and associated scalar value range.
    grapheme_cat_cache: GraphemeCatRange,

    /// Create a new cursor. The string length and initial offset are given at creation
    /// time, but the contents of the string are not. The `is_extended` parameter
    /// controls whether extended grapheme clusters are selected.
    ///
    /// The `offset` parameter must be on a codepoint boundary.
    pub static fn new(offset: usize, len: usize, is_extended: bool): GraphemeCursor {
        const init_state = if (offset == 0 || offset == len)
            GraphemeState.isBreak()
        else
            GraphemeState.unknown();
        return GraphemeCursor{
            offset: offset,
            len: len,
            is_extended: is_extended,
            state: init_state,
            cat_before: null,
            cat_after: null,
            pre_context_offset: null,
            incb_linker_count: null,
            ris_count: null,
            resuming: false,
            grapheme_cat_cache: GraphemeCatRange{ lo: 0, hi: 0, cat: .GC_Control },
        };
    }

    /// Step forward over one ASCII byte whose following byte is also ASCII
    /// (and not CR LF), leaving the same state `next_boundary` would.
    /// Only valid when the whole text is passed as a single chunk.
    pub fn skip_ascii_char(*_) {
        _.offset += 1;
        _.state = GraphemeState.isBreak();
        // Recomputed lazily; ASCII categories need no table lookup.
        _.cat_before = null;
        _.cat_after = null;
        _.incb_linker_count = 0;
        _.ris_count = 0;
    }

    /// Look up the grapheme category of `ch` using the ASCII fast path and range cache.
    fn grapheme_category_cached(*_, ch: u32): GraphemeCat {
        if (ch <= 0x7E) {
            // Special-case optimization for ASCII, except U+007F.
            if (ch >= 0x20) {
                return .GC_Any;
            } else if (ch == 0x0A) {
                return .GC_LF;
            } else if (ch == 0x0D) {
                return .GC_CR;
            } else {
                return .GC_Control;
            }
        } else {
            if (ch < _.grapheme_cat_cache.lo || ch > _.grapheme_cat_cache.hi) {
                _.grapheme_cat_cache = grapheme_category(ch);
            }
            return _.grapheme_cat_cache.cat;
        }
    }

    /// Set the cursor to a new location in the same string.
    ///
    /// Moving the cursor cancels any pending request for more input.
    pub fn set_cursor(*_, offset: usize) {
        if (offset != _.offset) {
            _.offset = offset;
            _.state = if (offset == 0 || offset == _.len)
                GraphemeState.isBreak()
            else
                GraphemeState.unknown();
            // Reset state derived from text around cursor.
            _.cat_before = null;
            _.cat_after = null;
            _.pre_context_offset = null;
            _.incb_linker_count = null;
            _.ris_count = null;
            _.resuming = false;
        }
    }

    /// The current offset of the cursor. Equal to the last value provided to
    /// `new()` or `set_cursor()`, or returned from `next_boundary()` or
    /// `prev_boundary()`.
    pub fn cur_cursor(): usize {
        return _.offset;
    }

    /// Provide additional pre-context when it is needed to decide a boundary.
    /// The end of the chunk must coincide with the value given in the
    /// `GraphemeIncomplete::PreContext` request.
    pub fn provide_context(*_, chunk: string, chunk_start: usize) {
        const expected_end = saturating_add_usize(chunk_start, chunk.len);
        if (pre := _.pre_context_offset) {
            if (pre != expected_end) {
                return;
            }
        } else {
            return;
        }
        _.pre_context_offset = null;

        // GB4 and GB5 come before GB9b, so a Control, CR or LF after the
        // Prepend still breaks; only apply the GB9b shortcut when the
        // following category cannot be decided by an earlier rule.
        let after_breaks_first = false;
        if (ca := _.cat_after) {
            if (ca == .GC_Control || ca == .GC_CR || ca == .GC_LF) {
                after_breaks_first = true;
            }
        }
        if (_.is_extended && !after_breaks_first && expected_end == _.offset && chunk.len > 0) {
            const last = decode_utf8_rev_at(chunk, chunk.len);
            if (last.len > 0 && _.grapheme_category_cached(last.cp) == .GC_Prepend) {
                _.decide(false); // GB9b
                return;
            }
        }

        if (_.state.kind == .InCbConsonant) {
            _.handle_incb_consonant(chunk, chunk_start);
        } else if (_.state.kind == .Regional) {
            _.handle_regional(chunk, chunk_start);
        } else if (_.state.kind == .Emoji) {
            _.handle_emoji(chunk, chunk_start, _.state.seen_zwj);
        } else {
            if (_.cat_before == null && _.offset == chunk.len + chunk_start && chunk.len > 0) {
                const last = decode_utf8_rev_at(chunk, chunk.len);
                if (last.len > 0) {
                    _.cat_before = _.grapheme_category_cached(last.cp);
                }
            }
        }
    }

    fn decide(*_, is_break: bool) {
        _.state = if (is_break) GraphemeState.isBreak() else GraphemeState.notBreak();
    }

    fn decision(*_, is_break: bool): BoundaryBoolResult {
        _.decide(is_break);
        return BoundaryBoolResult.okVal(is_break);
    }

    fn is_boundary_result(): BoundaryBoolResult {
        if (_.state.kind == .Break) {
            return BoundaryBoolResult.okVal(true);
        } else if (_.state.kind == .NotBreak) {
            return BoundaryBoolResult.okVal(false);
        } else if (pre := _.pre_context_offset) {
            return BoundaryBoolResult.errVal(GraphemeIncomplete.preContext(pre));
        } else {
            return BoundaryBoolResult.errVal(GraphemeIncomplete.invalidOffset());
        }
    }

    /// For handling rule GB9c (Unicode 18):
    ///
    /// GB9c: `\p{InCB=Linker} \p{InCB=Extend}* × \p{InCB=Consonant}`
    ///
    /// Seek backward to find an `InCB=Linker` (potentially preceded by some
    /// number of `InCB=Extend`). If we find a linker, then there's no break;
    /// if we find a non-linker non-extend, or the start of text, there's a break;
    /// otherwise we need more context.
    fn handle_incb_consonant(*_, chunk: string, chunk_start: usize) {
        // GB9c only applies to extended grapheme clusters.
        if (!_.is_extended) {
            _.decide(true);
            return;
        }

        let pos: usize = chunk.len;
        while (pos > 0) {
            const r = decode_utf8_rev_at(chunk, pos);
            if (r.len == 0) { break; }
            pos -= r.len;
            const cat = _.grapheme_category_cached(r.cp);
            if (is_incb_extend(cat, r.cp)) {
                // Skip InCB extends.
                continue;
            } else if (is_incb_linker(r.cp)) {
                // Found a linker, suppress break.
                _.decide(false);
                return;
            } else {
                // Not extend, not linker — break.
                _.decide(true);
                return;
            }
        }

        if (chunk_start == 0) {
            // Start of text and we still haven't found a linker, so break.
            _.decide(true);
        } else {
            // We need more context.
            _.pre_context_offset = chunk_start;
            _.state = GraphemeState.inCbConsonant();
        }
    }

    /// Handle GB12 / GB13 Regional Indicator lookback.
    fn handle_regional(*_, chunk: string, chunk_start: usize) {
        let ris_count: usize = _.ris_count ?? 0;
        let pos: usize = chunk.len;
        while (pos > 0) {
            const r = decode_utf8_rev_at(chunk, pos);
            if (r.len == 0) { break; }
            pos -= r.len;
            if (_.grapheme_category_cached(r.cp) != .GC_Regional_Indicator) {
                _.ris_count = ris_count;
                _.decide((ris_count % 2) == 0);
                return;
            }
            ris_count += 1;
        }
        _.ris_count = ris_count;
        if (chunk_start == 0) {
            _.decide((ris_count % 2) == 0);
        } else {
            _.pre_context_offset = chunk_start;
            _.state = GraphemeState.regional();
        }
    }

    /// Handle GB11 Emoji ZWJ lookback:
    /// `\p{Extended_Pictographic} Extend* ZWJ × \p{Extended_Pictographic}`
    fn handle_emoji(*_, chunk: string, chunk_start: usize, seen_zwj_in: bool) {
        let seen_zwj = seen_zwj_in;
        let pos: usize = chunk.len;
        if (!seen_zwj && pos > 0) {
            const r = decode_utf8_rev_at(chunk, pos);
            if (r.len > 0) {
                pos -= r.len;
                if (_.grapheme_category_cached(r.cp) != .GC_ZWJ) {
                    _.decide(true);
                    return;
                } else {
                    seen_zwj = true;
                }
            }
        }
        while (pos > 0) {
            const r = decode_utf8_rev_at(chunk, pos);
            if (r.len == 0) { break; }
            pos -= r.len;
            const cat = _.grapheme_category_cached(r.cp);
            if (cat == .GC_Extend) {
                continue;
            } else if (cat == .GC_Extended_Pictographic) {
                _.decide(false);
                return;
            } else {
                _.decide(true);
                return;
            }
        }
        if (chunk_start == 0) {
            _.decide(true);
        } else {
            _.pre_context_offset = chunk_start;
            _.state = GraphemeState.emoji(seen_zwj);
        }
    }

    /// Determine whether the current cursor location is a grapheme cluster boundary.
    /// Only a part of the string need be supplied. If `chunk_start` is nonzero or
    /// the length of `chunk` is not equal to `len` on creation, then this method
    /// may return `GraphemeIncomplete::PreContext`. The caller should then
    /// call `provide_context` with the requested chunk, then retry calling this
    /// method.
    pub fn is_boundary(*_, chunk: string, chunk_start: usize): BoundaryBoolResult {
        if (_.state.kind == .Break) {
            return BoundaryBoolResult.okVal(true);
        }
        if (_.state.kind == .NotBreak) {
            return BoundaryBoolResult.okVal(false);
        }
        const chunk_end = saturating_add_usize(chunk_start, chunk.len);
        if ((_.offset < chunk_start || _.offset >= chunk_end)
            && (_.offset > chunk_end || _.cat_after == null))
        {
            return BoundaryBoolResult.errVal(GraphemeIncomplete.invalidOffset());
        }
        if (pre := _.pre_context_offset) {
            return BoundaryBoolResult.errVal(GraphemeIncomplete.preContext(pre));
        }
        const offset_in_chunk = saturating_sub_usize(_.offset, chunk_start);
        // The cursor offset is required to be a codepoint boundary.
        if (!is_char_boundary(chunk, offset_in_chunk)) {
            return BoundaryBoolResult.errVal(GraphemeIncomplete.invalidOffset());
        }
        if (_.cat_after == null) {
            const next_r = decode_utf8_at(chunk, offset_in_chunk);
            if (next_r.len == 0) {
                return BoundaryBoolResult.errVal(GraphemeIncomplete.invalidOffset());
            }
            _.cat_after = _.grapheme_category_cached(next_r.cp);
        }
        const cat_after = _.cat_after ?? .GC_Any;
        if (_.offset == chunk_start) {
            let need_pre_context = true;
            if (cat_after == .GC_InCB_Consonant) {
                _.state = GraphemeState.inCbConsonant();
            } else if (cat_after == .GC_Regional_Indicator && _.ris_count == null) {
                _.state = GraphemeState.regional();
            } else if (cat_after == .GC_Extended_Pictographic) {
                _.state = GraphemeState.emoji(false);
            } else {
                need_pre_context = _.cat_before == null;
            }
            if (need_pre_context) {
                _.pre_context_offset = chunk_start;
                return BoundaryBoolResult.errVal(GraphemeIncomplete.preContext(chunk_start));
            }
        }
        if (_.cat_before == null) {
            const prev_r = decode_utf8_rev_at(chunk, offset_in_chunk);
            if (prev_r.len == 0) {
                return BoundaryBoolResult.errVal(GraphemeIncomplete.invalidOffset());
            }
            _.cat_before = _.grapheme_category_cached(prev_r.cp);
        }
        const cat_before = _.cat_before ?? .GC_Any;
        const pair = check_pair(cat_before, cat_after);
        if (pair == .NotBreak) {
            return _.decision(false);
        } else if (pair == .Break) {
            return _.decision(true);
        } else if (pair == .Extended) {
            const ext = _.is_extended;
            return _.decision(!ext);
        } else if (pair == .InCbConsonant) {
            _.handle_incb_consonant(chunk[0..offset_in_chunk], chunk_start);
            return _.is_boundary_result();
        } else if (pair == .Regional) {
            if (rc := _.ris_count) {
                return _.decision((rc % 2) == 0);
            }
            _.handle_regional(chunk[0..offset_in_chunk], chunk_start);
            return _.is_boundary_result();
        } else {
            // PairResult::Emoji
            _.handle_emoji(chunk[0..offset_in_chunk], chunk_start, false);
            return _.is_boundary_result();
        }
    }

    /// Find the next boundary after the current cursor position. Only a part of
    /// the string need be supplied. If the chunk is incomplete, then this
    /// method might return `GraphemeIncomplete::PreContext` or
    /// `GraphemeIncomplete::NextChunk`.
    pub fn next_boundary(*_, chunk: string, chunk_start: usize): BoundaryOffsetResult {
        if (_.offset == _.len) {
            return BoundaryOffsetResult.okNone();
        }
        if (_.offset > _.len || chunk_start > _.offset) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.invalidOffset());
        }
        let chunk_pos: usize = saturating_sub_usize(_.offset, chunk_start);
        if (chunk_pos >= chunk.len) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.nextChunk());
        }
        let cur_r = decode_utf8_at(chunk, chunk_pos);
        if (cur_r.len == 0) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.nextChunk());
        }
        chunk_pos += cur_r.len;

        while (true) {
            if (_.resuming) {
                if (_.cat_after == null) {
                    _.cat_after = _.grapheme_category_cached(cur_r.cp);
                }
            } else {
                _.offset = saturating_add_usize(_.offset, cur_r.len);
                _.state = GraphemeState.unknown();
                _.cat_before = _.cat_after;
                _.cat_after = null;
                if (_.cat_before == null) {
                    _.cat_before = _.grapheme_category_cached(cur_r.cp);
                }
                const cb = _.cat_before ?? .GC_Any;
                // ZWNJ is the one `gcb=Extend` that is `InCB=None`.
                // Since Unicode 18, some InCB=Linker characters have gcb categories
                // other than Extend or ZWJ, so check is_incb_linker first.
                if (cur_r.cp == 0x200C) {
                    _.incb_linker_count = 0;
                } else if (is_incb_linker(cur_r.cp)) {
                    if (c := _.incb_linker_count) {
                        _.incb_linker_count = c + 1;
                    } else {
                        _.incb_linker_count = 1;
                    }
                } else if (!may_be_incb(cb)) {
                    _.incb_linker_count = 0;
                }
                if (cb == .GC_Regional_Indicator) {
                    if (rc := _.ris_count) {
                        _.ris_count = rc + 1;
                    }
                } else {
                    _.ris_count = 0;
                }
                if (chunk_pos < chunk.len) {
                    cur_r = decode_utf8_at(chunk, chunk_pos);
                    chunk_pos += cur_r.len;
                    _.cat_after = _.grapheme_category_cached(cur_r.cp);
                } else if (_.offset == _.len) {
                    _.decide(true);
                } else {
                    _.resuming = true;
                    return BoundaryOffsetResult.errVal(GraphemeIncomplete.nextChunk());
                }
            }
            _.resuming = true;
            const bres = _.is_boundary(chunk, chunk_start);
            if (!bres.ok) {
                return BoundaryOffsetResult.errVal(bres.err ?? GraphemeIncomplete.invalidOffset());
            }
            if (bres.is_boundary) {
                _.resuming = false;
                return BoundaryOffsetResult.okSome(_.offset);
            }
            _.resuming = false;
        }
        return BoundaryOffsetResult.okNone();
    }

    /// Find the previous boundary before the current cursor position. Only a part
    /// of the string need be supplied. If the chunk is incomplete, then this
    /// method might return `GraphemeIncomplete::PreContext` or
    /// `GraphemeIncomplete::PrevChunk`.
    pub fn prev_boundary(*_, chunk: string, chunk_start: usize): BoundaryOffsetResult {
        if (_.offset == 0) {
            return BoundaryOffsetResult.okNone();
        }
        if (_.offset > _.len || chunk_start > _.offset) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.invalidOffset());
        }
        if (_.offset == chunk_start) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.prevChunk());
        }
        let end: usize = min_usize(saturating_sub_usize(_.offset, chunk_start), chunk.len);
        if (end == 0) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.prevChunk());
        }
        let cur_r = decode_utf8_rev_at(chunk, end);
        if (cur_r.len == 0) {
            return BoundaryOffsetResult.errVal(GraphemeIncomplete.prevChunk());
        }
        end -= cur_r.len;

        while (true) {
            if (_.offset == chunk_start) {
                _.resuming = true;
                return BoundaryOffsetResult.errVal(GraphemeIncomplete.prevChunk());
            }
            if (_.resuming) {
                _.cat_before = _.grapheme_category_cached(cur_r.cp);
            } else {
                _.offset -= cur_r.len;
                _.cat_after = _.cat_before;
                _.cat_before = null;
                _.state = GraphemeState.unknown();
                if (ilc := _.incb_linker_count) {
                    if (is_incb_linker(cur_r.cp)) {
                        _.incb_linker_count = if (ilc > 0) ilc - 1 else 0;
                    } else if (is_incb_extend(_.grapheme_category_cached(cur_r.cp), cur_r.cp)) {
                        _.incb_linker_count = ilc;
                    } else {
                        _.incb_linker_count = null;
                    }
                }
                if (rc := _.ris_count) {
                    _.ris_count = if (rc > 0) rc - 1 else null;
                }
                if (end > 0) {
                    cur_r = decode_utf8_rev_at(chunk, end);
                    end -= cur_r.len;
                    _.cat_before = _.grapheme_category_cached(cur_r.cp);
                } else if (_.offset == 0) {
                    _.decide(true);
                } else {
                    _.resuming = true;
                    _.cat_after = _.grapheme_category_cached(cur_r.cp);
                    return BoundaryOffsetResult.errVal(GraphemeIncomplete.prevChunk());
                }
            }
            _.resuming = true;
            const bres = _.is_boundary(chunk, chunk_start);
            if (!bres.ok) {
                return BoundaryOffsetResult.errVal(bres.err ?? GraphemeIncomplete.invalidOffset());
            }
            if (bres.is_boundary) {
                _.resuming = false;
                return BoundaryOffsetResult.okSome(_.offset);
            }
            _.resuming = false;
        }
        return BoundaryOffsetResult.okNone();
    }
}

// ---------------------------------------------------------------------------
// Graphemes & GraphemeIndices Iterators
// ---------------------------------------------------------------------------

/// External iterator for a string's
/// [grapheme clusters](http://www.unicode.org/reports/tr29/#Grapheme_Cluster_Boundaries).
///
/// This struct is created by the `graphemes` method on the [`UnicodeSegmentation`] trait.
@[Copy, Clone, Debug]
pub struct Graphemes {
    string: string,
    cursor: GraphemeCursor,
    cursor_back: GraphemeCursor,

    /// View the underlying data (the part yet to be iterated) as a slice of the original string.
    pub fn as_str(): string {
        return _.string[_.cursor.cur_cursor().._.cursor_back.cur_cursor()];
    }

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        const slen = _.cursor_back.cur_cursor() - _.cursor.cur_cursor();
        return SizeHint{ lower: min_usize(slen, 1), upper: slen };
    }

    /// Advance the iterator and return the next grapheme cluster slice, or `null`.
    pub fn next(*_): string? {
        const start = _.cursor.cur_cursor();
        if (start == _.cursor_back.cur_cursor()) {
            return null;
        }
        // Fast path: two ASCII bytes other than CR LF always have a boundary
        // between them (GB3 is the only rule joining ASCII pairs).
        if (_.string[start] < (0x80 as u8)) {
            if (start + 1 < _.string.len) {
                const b = _.string[start + 1];
                if (b < (0x80 as u8) && !(_.string[start] == (0x0D as u8) && b == (0x0A as u8))) {
                    _.cursor.skip_ascii_char();
                    return _.string[start..start + 1];
                }
            }
        }
        const res = _.cursor.next_boundary(_.string, 0);
        if (next_pos := res.offset) {
            return _.string[start..next_pos];
        }
        return null;
    }

    /// Advance the iterator from the back and return the previous grapheme cluster slice, or `null`.
    pub fn next_back(*_): string? {
        const end = _.cursor_back.cur_cursor();
        if (end == _.cursor.cur_cursor()) {
            return null;
        }
        const res = _.cursor_back.prev_boundary(_.string, 0);
        if (prev_pos := res.offset) {
            return _.string[prev_pos..end];
        }
        return null;
    }
}

/// External iterator for grapheme clusters and byte offsets.
///
/// This struct is created by the `grapheme_indices` method on the [`UnicodeSegmentation`] trait.
@[Copy, Clone, Debug]
pub struct GraphemeIndices {
    iter: Graphemes,

    /// View the underlying data (the part yet to be iterated) as a slice of the original string.
    pub fn as_str(): string {
        return _.iter.as_str();
    }

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }

    /// Advance the iterator and return the next `(byte_offset, grapheme_slice)`, or `null`.
    pub fn next(*_): IndexedStr? {
        const start = _.iter.cursor.cur_cursor();
        if (s := _.iter.next()) {
            return IndexedStr{ offset: start, slice: s };
        }
        return null;
    }

    /// Advance the iterator from the back and return the previous `(byte_offset, grapheme_slice)`, or `null`.
    pub fn next_back(*_): IndexedStr? {
        if (s := _.iter.next_back()) {
            return IndexedStr{ offset: _.iter.cursor_back.cur_cursor(), slice: s };
        }
        return null;
    }
}

/// Create a new [`Graphemes`] iterator over `s`.
pub fn new_graphemes(s: string, is_extended: bool): Graphemes {
    const len = s.len;
    return Graphemes{
        string: s,
        cursor: GraphemeCursor.new(0, len, is_extended),
        cursor_back: GraphemeCursor.new(len, len, is_extended),
    };
}

/// Create a new [`GraphemeIndices`] iterator over `s`.
pub fn new_grapheme_indices(s: string, is_extended: bool): GraphemeIndices {
    return GraphemeIndices{
        iter: new_graphemes(s, is_extended),
    };
}
