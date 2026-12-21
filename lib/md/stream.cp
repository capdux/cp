// Source: crates.io/pulldown-cmark (https://github.com/pulldown-cmark/pulldown-cmark)
// lib/md/stream.cp — ParserCallbacks, BrokenLinkCallback, OffsetIter, TextMergeStream,
//                    TextMergeWithOffset, EventTree, SmartPunctuation, and CJK helpers

import * as std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import { CowStr } from "./strings.cp";
import * as md_events from "./events.cp";
const Event = md_events.Event;
const LinkType = md_events.LinkType;

/// Feature flag enabling `TextMergeStream` and `TextMergeWithOffset` adapters.
const FEATURE_TEXT_MERGE: bool = true;

/// Feature flag enabling CommonMark CJK-friendly emphasis character classification (`cjk.rs`).
const FEATURE_CJK_CLASSIFY: bool = true;

/// Feature flag enabling smart punctuation scanning (`--`, `---`, `...`, smart quotes).
const FEATURE_SMART_PUNCT: bool = true;

/// Byte offset range `[start, end)` within the Markdown source input.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct TextRange {
    /// Inclusive start byte offset.
    pub start: usize = 0,
    /// Exclusive end byte offset.
    pub end: usize = 0,

    /// Creates a `TextRange` for `[start, end)`.
    pub static fn init(start: usize, end: usize): TextRange {
        return TextRange{ start: start, end: end };
    }

    /// Returns the length of the range in bytes.
    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    /// Returns `true` if `start >= end`.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }
}

/// Pair of a pull-parser `Event` and its byte `TextRange` in the source document.
@[derive(Clone, Copy, Debug)]
pub struct OffsetEvent {
    /// Emitted Markdown event.
    pub event: Event,
    /// Source byte span `[start, end)`.
    pub range: TextRange,
}

/// Information passed to `ParserCallbacks.handleBrokenLink` when a reference link
/// has no matching link reference definition in the document.
///
/// Mirrors `pulldown_cmark::BrokenLink<'a>`.
@[derive(Clone, Copy, Debug)]
pub struct BrokenLink {
    /// Source byte range of the broken link.
    pub span: TextRange,
    /// Reference syntax kind (`Reference`, `Collapsed`, or `Shortcut`).
    pub link_type: LinkType,
    /// Reference label text that failed to resolve.
    pub reference: CowStr,
}

/// Resolved destination URL and optional title returned by `ParserCallbacks.handleBrokenLink`.
@[derive(Clone, Copy, Debug)]
pub struct BrokenLinkResolution {
    /// Resolved link destination URL.
    pub dest_url: CowStr,
    /// Resolved link title (may be empty).
    pub title: CowStr = CowStr.empty(),
}

/// Trait to customize Markdown parser behavior with callbacks.
///
/// Mirrors `pulldown_cmark::ParserCallbacks<'input>`.
pub trait ParserCallbacks {
    /// Potentially resolves a broken reference link into a `(dest_url, title)` pair.
    ///
    /// Returning `null` leaves the link unresolved (rendered as literal text).
    fn handleBrokenLink(*_, link: BrokenLink): BrokenLinkResolution?;
}

/// Default no-op parser callbacks that leave all broken links unresolved.
///
/// Mirrors `pulldown_cmark::DefaultParserCallbacks`.
@[derive(Clone, Copy, Debug)]
pub struct DefaultParserCallbacks {
    /// Placeholder field for zero-size struct compatibility.
    pub reserved: u8 = 0,

    /// Creates a `DefaultParserCallbacks` instance.
    pub static fn init(): DefaultParserCallbacks {
        return DefaultParserCallbacks{ reserved: 0 };
    }
}

impl ParserCallbacks for DefaultParserCallbacks {
    pub fn handleBrokenLink(*_, link: BrokenLink): BrokenLinkResolution? {
        * = link;
        return null;
    }
}

/// Function pointer type for custom broken-link resolution callbacks.
pub type BrokenLinkFn = *const fn (BrokenLink) BrokenLinkResolution?;

/// Wrapper implementing `ParserCallbacks` via an optional function pointer.
///
/// Mirrors `pulldown_cmark::BrokenLinkCallback<F>`.
@[derive(Clone, Copy, Debug)]
pub struct BrokenLinkCallback {
    /// Optional callback invoked on broken reference links.
    pub callback: BrokenLinkFn? = null,

    /// Creates a `BrokenLinkCallback` with a handler function.
    pub static fn init(cb: BrokenLinkFn): BrokenLinkCallback {
        return BrokenLinkCallback{ callback: cb };
    }

    /// Creates an empty `BrokenLinkCallback` that never resolves links.
    pub static fn none(): BrokenLinkCallback {
        return BrokenLinkCallback{ callback: null };
    }
}

impl ParserCallbacks for BrokenLinkCallback {
    pub fn handleBrokenLink(*_, link: BrokenLink): BrokenLinkResolution? {
        if (cb := _.callback) {
            return cb(link);
        }
        return null;
    }
}

/// A parsed link reference definition (`[label]: dest "title"`).
///
/// Mirrors `pulldown_cmark::LinkDef<'a>`.
@[derive(Clone, Copy, Debug)]
pub struct LinkDef {
    /// Link destination URL.
    pub dest: CowStr,
    /// Link title (empty if omitted).
    pub title: CowStr = CowStr.empty(),
    /// Source byte range of the definition.
    pub span: TextRange = TextRange.init(0, 0),
}

/// Internal key/value entry stored in `RefDefs`.
@[derive(Clone, Copy, Debug)]
pub struct RefDefEntry {
    /// Normalized reference label key.
    pub label: CowStr,
    /// Link definition value.
    pub def: LinkDef,
}

/// Collection of document link reference definitions (`pulldown_cmark::RefDefs`).
pub struct RefDefs {
    /// Stored reference definition entries.
    pub entries: ManagedVec<RefDefEntry>,
    /// Allocator used for entry storage.
    pub allocator: std.mem.Allocator,

    /// Creates an empty `RefDefs` table.
    pub static fn init(allocator: std.mem.Allocator): RefDefs {
        return RefDefs{
            entries: ManagedVec<RefDefEntry>.init(allocator),
            allocator: allocator,
        };
    }

    /// Releases memory owned by the table.
    pub fn deinit(*_) {
        _.entries.deinit();
    }

    /// Returns the number of stored link reference definitions.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if no definitions are stored.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Looks up a definition by normalized label.
    pub fn get(label: []const u8): LinkDef? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].label.eqlStr(label)) {
                return _.entries.items[i].def;
            }
            i += 1;
        }
        return null;
    }

    /// Inserts a definition if `label` is not already present (CommonMark first-wins rule).
    pub fn insertIfAbsent(*_, label: CowStr, def: LinkDef): bool! {
        if (_.get(label.asStr()) != null) {
            return false;
        }
        _.entries.push(RefDefEntry{
            label: label,
            def: def,
        }) catch return error.OutOfMemory;
        return true;
    }
}

/// Footnote definition tracking metadata (`pulldown_cmark::FootnoteDef`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FootnoteDef {
    /// Number of times this footnote was referenced.
    pub use_count: usize = 0,
}

/// Internal entry stored in `FootnoteDefs`.
@[derive(Clone, Copy, Debug)]
pub struct FootnoteDefEntry {
    /// Footnote label identifier.
    pub label: CowStr,
    /// Footnote usage metadata.
    pub def: FootnoteDef,
}

/// Collection of document footnote definitions (`pulldown_cmark::FootnoteDefs`).
pub struct FootnoteDefs {
    /// Stored footnote definition entries.
    pub entries: ManagedVec<FootnoteDefEntry>,
    /// Allocator used for entry storage.
    pub allocator: std.mem.Allocator,

    /// Creates an empty `FootnoteDefs` table.
    pub static fn init(allocator: std.mem.Allocator): FootnoteDefs {
        return FootnoteDefs{
            entries: ManagedVec<FootnoteDefEntry>.init(allocator),
            allocator: allocator,
        };
    }

    /// Releases memory owned by the table.
    pub fn deinit(*_) {
        _.entries.deinit();
    }

    /// Returns the number of footnote definitions.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Looks up a footnote definition by label.
    pub fn get(label: []const u8): FootnoteDef? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].label.eqlStr(label)) {
                return _.entries.items[i].def;
            }
            i += 1;
        }
        return null;
    }

    /// Registers a footnote label and increments its use count if already present.
    pub fn recordUse(*_, label: CowStr): usize! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].label.eqlStr(label.asStr())) {
                _.entries.items[i].def.use_count += 1;
                return i + 1;
            }
            i += 1;
        }
        _.entries.push(FootnoteDefEntry{
            label: label,
            def: FootnoteDef{ use_count: 1 },
        }) catch return error.OutOfMemory;
        return _.entries.items.len;
    }
}

/// Trait representing a pull-based stream of Markdown `Event`s with optional byte offsets.
///
/// Mirrors Rust's `Iterator<Item = Event>` / `OffsetIter` abstraction for CP consumers.
pub trait EventSource {
    /// Advances the stream and returns the next `Event`, or `null` at EOF.
    fn nextEvent(*_): Event?;

    /// Advances the stream and returns the next `OffsetEvent`, or `null` at EOF.
    fn nextOffsetEvent(*_): OffsetEvent?;
}

/// Slice-backed `EventSource` over a pre-collected array of `OffsetEvent`s.
@[derive(Clone, Copy, Debug)]
pub struct SliceEventSource {
    /// Underlying offset-event slice.
    pub events: []const OffsetEvent,
    /// Current read cursor.
    pub index: usize = 0,

    /// Creates a `SliceEventSource` starting at index 0.
    pub static fn init(events: []const OffsetEvent): SliceEventSource {
        return SliceEventSource{
            events: events,
            index: 0,
        };
    }

    /// Returns the number of remaining unread events.
    pub fn remaining(): usize {
        if (_.index >= _.events.len) return 0;
        return _.events.len - _.index;
    }

    /// Resets the cursor back to the beginning of the stream.
    pub fn reset(*_) {
        _.index = 0;
    }
}

impl EventSource for SliceEventSource {
    pub fn nextEvent(*_): Event? {
        if (_.index >= _.events.len) return null;
        const ev = _.events[_.index].event;
        _.index += 1;
        return ev;
    }

    pub fn nextOffsetEvent(*_): OffsetEvent? {
        if (_.index >= _.events.len) return null;
        const oe = _.events[_.index];
        _.index += 1;
        return oe;
    }
}

/// Markdown event and source-range iterator (`pulldown_cmark::OffsetIter`).
pub struct OffsetIter {
    /// Underlying event stream.
    pub source: SliceEventSource,
    /// Optional pointer to the document's reference definitions.
    pub ref_defs: (*const RefDefs)? = null,

    /// Creates an `OffsetIter` from an event slice and optional `RefDefs`.
    pub static fn init(events: []const OffsetEvent, ref_defs: (*const RefDefs)?): OffsetIter {
        return OffsetIter{
            source: SliceEventSource.init(events),
            ref_defs: ref_defs,
        };
    }

    /// Advances the iterator and returns the next `(Event, TextRange)` pair.
    pub fn next(*_): OffsetEvent? {
        return _.source.nextOffsetEvent();
    }

    /// Returns the attached `RefDefs` table, if any.
    pub fn referenceDefinitions(): (*const RefDefs)? {
        return _.ref_defs;
    }
}

/// Merges consecutive `Event.Text` events into a single `Event.Text` while merging
/// their source byte `TextRange`s.
///
/// Mirrors `pulldown_cmark::TextMergeWithOffset` 1:1.
@cfg(FEATURE_TEXT_MERGE)
pub struct TextMergeWithOffset {
    /// Underlying offset-event stream.
    pub iter: SliceEventSource,
    /// One-element lookahead buffer.
    pub last_event: OffsetEvent? = null,
    /// Allocator used to concatenate merged text slices.
    pub allocator: std.mem.Allocator,

    /// Creates a new `TextMergeWithOffset` wrapping `events`.
    pub static fn init(allocator: std.mem.Allocator, events: []const OffsetEvent): TextMergeWithOffset {
        return TextMergeWithOffset{
            iter: SliceEventSource.init(events),
            last_event: null,
            allocator: allocator,
        };
    }

    /// Yields the next merged `OffsetEvent`, or `null` when exhausted.
    pub fn next(*_): OffsetEvent? {
        while (true) {
            const prev = _.last_event;
            _.last_event = null;
            const nxt = _.iter.nextOffsetEvent();

            if (prev == null) {
                if (n := nxt) {
                    _.last_event = n;
                    continue;
                }
                return null;
            }

            if (p := prev) {
                if (n := nxt) {
                    if (p.event.isText() && n.event.isText()) {
                        let buf = OwnedBytes.init(_.allocator);
                        switch (p.event) {
                            .Text => |t| {
                                buf.appendSlice(t.asStr()) catch {};
                            },
                            else => {},
                        }
                        switch (n.event) {
                            .Text => |t| {
                                buf.appendSlice(t.asStr()) catch {};
                            },
                            else => {},
                        }
                        let merged_range = TextRange.init(p.range.start, n.range.end);

                        while (true) {
                            const more = _.iter.nextOffsetEvent();
                            if (m := more) {
                                if (m.event.isText()) {
                                    switch (m.event) {
                                        .Text => |t| {
                                            buf.appendSlice(t.asStr()) catch {};
                                        },
                                        else => {},
                                    }
                                    merged_range.end = m.range.end;
                                    continue;
                                }
                                _.last_event = m;
                            } else {
                                _.last_event = null;
                            }
                            break;
                        }

                        if (buf.length() == 0) {
                            buf.deinit();
                            continue;
                        }
                        const owned = buf.toOwnedSlice() catch {
                            buf.deinit();
                            return null;
                        };
                        return OffsetEvent{
                            event: Event{ .Text = CowStr.fromBoxed(owned) },
                            range: merged_range,
                        };
                    }
                    _.last_event = n;
                    return p;
                }
                return p;
            }
        }
    }
}

/// Merges consecutive `Event.Text` events into a single `Event.Text`.
///
/// Mirrors `pulldown_cmark::TextMergeStream` 1:1.
@cfg(FEATURE_TEXT_MERGE)
pub struct TextMergeStream {
    /// Inner offset-preserving text merger.
    pub inner: TextMergeWithOffset,

    /// Creates a new `TextMergeStream` wrapping `events`.
    pub static fn init(allocator: std.mem.Allocator, events: []const OffsetEvent): TextMergeStream {
        return TextMergeStream{
            inner: TextMergeWithOffset.init(allocator, events),
        };
    }

    /// Yields the next merged `Event`, or `null` when exhausted.
    pub fn next(*_): Event? {
        if (oe := _.inner.next()) {
            return oe.event;
        }
        return null;
    }
}

/// 1-based non-zero index into an `EventTree` arena (`pulldown_cmark::tree::TreeIndex`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct TreeIndex {
    /// Raw 1-based node index (`0` is reserved for the dummy root slot).
    pub raw: usize,

    /// Creates a `TreeIndex` from a 1-based index.
    pub static fn init(raw: usize): TreeIndex {
        return TreeIndex{ raw: raw };
    }

    /// Returns the underlying index value.
    pub fn get(): usize {
        return _.raw;
    }

    /// Returns a new `TreeIndex` offset forward by `delta`.
    pub fn add(delta: usize): TreeIndex {
        return TreeIndex{ raw: _.raw + delta };
    }

    /// Returns a new `TreeIndex` offset backward by `delta`.
    pub fn sub(delta: usize): TreeIndex {
        return TreeIndex{ raw: _.raw - delta };
    }
}

/// Node stored inside `EventTree` (`pulldown_cmark::tree::Node`).
@[derive(Clone, Copy, Debug)]
pub struct TreeNode {
    /// Optional index of the first child node.
    pub child: TreeIndex? = null,
    /// Optional index of the next sibling node.
    pub next: TreeIndex? = null,
    /// Source byte start offset.
    pub start: usize = 0,
    /// Source byte end offset.
    pub end: usize = 0,
    /// Application-defined item tag/kind.
    pub kind: u16 = 0,
}

/// Arena-based preorder tree builder mirroring `pulldown_cmark::tree::Tree`.
pub struct EventTree {
    /// Flat node arena (index 0 is a dummy sentinel).
    pub nodes: ManagedVec<TreeNode>,
    /// Stack of ancestor indices along the path to `cur`.
    pub spine: ManagedVec<TreeIndex>,
    /// Currently focused node index.
    pub cur: TreeIndex? = null,
    /// Allocator used for node and spine storage.
    pub allocator: std.mem.Allocator,

    /// Creates an empty `EventTree` with initial node capacity `cap`.
    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): EventTree! {
        let tree = EventTree{
            nodes: ManagedVec<TreeNode>.init(allocator),
            spine: ManagedVec<TreeIndex>.init(allocator),
            cur: null,
            allocator: allocator,
        };
        tree.nodes.reserve(cap + 1) catch return error.OutOfMemory;
        tree.nodes.push(TreeNode{}) catch return error.OutOfMemory;
        return tree;
    }

    /// Releases all arena and spine memory.
    pub fn deinit(*_) {
        _.nodes.deinit();
        _.spine.deinit();
    }

    /// Returns `true` when no nodes other than the dummy sentinel exist.
    pub fn isEmpty(): bool {
        return _.nodes.items.len <= 1;
    }

    /// Returns the depth of the current ancestor spine.
    pub fn spineLen(): usize {
        return _.spine.items.len;
    }

    /// Allocates an isolated node and returns its `TreeIndex`.
    pub fn createNode(*_, start: usize, end: usize, kind: u16): TreeIndex! {
        const idx = _.nodes.items.len;
        _.nodes.push(TreeNode{
            child: null,
            next: null,
            start: start,
            end: end,
            kind: kind,
        }) catch return error.OutOfMemory;
        return TreeIndex.init(idx);
    }

    /// Appends a new node at the current focus position and focuses it.
    pub fn append(*_, start: usize, end: usize, kind: u16): TreeIndex! {
        const ix = try _.createNode(start, end, kind);
        if (c := _.cur) {
            _.nodes.items[c.raw].next = ix;
        } else if (_.spine.items.len > 0) {
            const parent = _.spine.items[_.spine.items.len - 1];
            _.nodes.items[parent.raw].child = ix;
        }
        _.cur = ix;
        return ix;
    }

    /// Pushes down one tree level so subsequent appends become children of `cur`.
    pub fn push(*_): TreeIndex?! {
        if (c := _.cur) {
            _.spine.push(c) catch return error.OutOfMemory;
            _.cur = _.nodes.items[c.raw].child;
            return c;
        }
        return null;
    }

    /// Pops back up one level to the parent node.
    pub fn pop(*_): TreeIndex? {
        if (ix := _.spine.pop()) {
            _.cur = ix;
            return ix;
        }
        return null;
    }

    /// Returns the current parent index without popping.
    pub fn peekUp(): TreeIndex? {
        if (_.spine.items.len == 0) return null;
        return _.spine.items[_.spine.items.len - 1];
    }

    /// Returns the grandparent index without popping.
    pub fn peekGrandparent(): TreeIndex? {
        if (_.spine.items.len < 2) return null;
        return _.spine.items[_.spine.items.len - 2];
    }

    /// Resets focus to the first node in the tree (if non-empty) and clears the spine.
    pub fn reset(*_) {
        if (_.isEmpty()) {
            _.cur = null;
        } else {
            _.cur = TreeIndex.init(1);
        }
        _.spine.clearRetainingCapacity();
    }

    /// Advances focus to the next sibling of `cur_ix`.
    pub fn nextSibling(*_, cur_ix: TreeIndex): TreeIndex? {
        _.cur = _.nodes.items[cur_ix.raw].next;
        return _.cur;
    }
}

/// Returns `true` when `cp` is considered a CJK character by the CommonMark
/// CJK-friendly emphasis specification (Unicode 17 ranges, `pulldown-cmark/src/cjk.rs`).
@cfg(FEATURE_CJK_CLASSIFY)
pub fn isCjkCharacter(cp: u32): bool {
    if (cp < 0x1100) return false;
    if (cp >= 0x1100 && cp <= 0x11FF) return true;
    if (cp == 0x20A9) return true;
    if (cp >= 0x2329 && cp <= 0x232A) return true;
    if (cp >= 0x2630 && cp <= 0x2637) return true;
    if (cp >= 0x268A && cp <= 0x268F) return true;
    if (cp >= 0x2E80 && cp <= 0x2E99) return true;
    if (cp >= 0x2E9B && cp <= 0x2EF3) return true;
    if (cp >= 0x2F00 && cp <= 0x2FD5) return true;
    if (cp >= 0x2FF0 && cp <= 0x303E) return true;
    if (cp >= 0x3041 && cp <= 0x3096) return true;
    if (cp >= 0x3099 && cp <= 0x30FF) return true;
    if (cp >= 0x3105 && cp <= 0x312F) return true;
    if (cp >= 0x3131 && cp <= 0x318E) return true;
    if (cp >= 0x3190 && cp <= 0x31E5) return true;
    if (cp >= 0x31EF && cp <= 0x321E) return true;
    if (cp >= 0x3220 && cp <= 0x3247) return true;
    if (cp >= 0x3250 && cp <= 0xA48C) return true;
    if (cp >= 0xA490 && cp <= 0xA4C6) return true;
    if (cp >= 0xA960 && cp <= 0xA97C) return true;
    if (cp >= 0xAC00 && cp <= 0xD7A3) return true;
    if (cp >= 0xD7B0 && cp <= 0xD7C6) return true;
    if (cp >= 0xD7CB && cp <= 0xD7FB) return true;
    if (cp >= 0xF900 && cp <= 0xFAFF) return true;
    if (cp >= 0xFE10 && cp <= 0xFE19) return true;
    if (cp >= 0xFE30 && cp <= 0xFE52) return true;
    if (cp >= 0xFE54 && cp <= 0xFE66) return true;
    if (cp >= 0xFE68 && cp <= 0xFE6B) return true;
    if (cp >= 0xFF01 && cp <= 0xFFBE) return true;
    if (cp >= 0xFFC2 && cp <= 0xFFC7) return true;
    if (cp >= 0xFFCA && cp <= 0xFFCF) return true;
    if (cp >= 0xFFD2 && cp <= 0xFFD7) return true;
    if (cp >= 0xFFDA && cp <= 0xFFDC) return true;
    if (cp >= 0xFFE0 && cp <= 0xFFE6) return true;
    if (cp >= 0xFFE8 && cp <= 0xFFEE) return true;
    if (cp >= 0x16FE0 && cp <= 0x16FE4) return true;
    if (cp >= 0x16FF0 && cp <= 0x16FF6) return true;
    if (cp >= 0x17000 && cp <= 0x18CD5) return true;
    if (cp >= 0x18CFF && cp <= 0x18D1E) return true;
    if (cp >= 0x18D80 && cp <= 0x18DF2) return true;
    if (cp >= 0x1AFF0 && cp <= 0x1AFF3) return true;
    if (cp >= 0x1AFF5 && cp <= 0x1AFFB) return true;
    if (cp >= 0x1AFFD && cp <= 0x1AFFE) return true;
    if (cp >= 0x1B000 && cp <= 0x1B122) return true;
    if (cp == 0x1B132) return true;
    if (cp >= 0x1B150 && cp <= 0x1B152) return true;
    if (cp == 0x1B155) return true;
    if (cp >= 0x1B164 && cp <= 0x1B167) return true;
    if (cp >= 0x1B170 && cp <= 0x1B2FB) return true;
    if (cp >= 0x1D300 && cp <= 0x1D356) return true;
    if (cp >= 0x1D360 && cp <= 0x1D376) return true;
    if (cp == 0x1F200 || cp == 0x1F202) return true;
    if (cp >= 0x1F210 && cp <= 0x1F219) return true;
    if (cp >= 0x1F21B && cp <= 0x1F22E) return true;
    if (cp >= 0x1F230 && cp <= 0x1F231) return true;
    if (cp == 0x1F237 || cp == 0x1F23B) return true;
    if (cp >= 0x1F240 && cp <= 0x1F248) return true;
    if (cp >= 0x1F260 && cp <= 0x1F265) return true;
    if (cp >= 0x20000 && cp <= 0x3FFFD) return true;
    return false;
}

/// Returns `true` if `cp` is a non-emoji general variation selector (`U+FE00..=U+FE0E`).
@cfg(FEATURE_CJK_CLASSIFY)
pub fn isNonEmojiGeneralVariationSelector(cp: u32): bool {
    return cp >= 0xFE00 && cp <= 0xFE0E;
}

/// Returns `true` if `cp` is an ideographic variation selector (`U+E0100..=U+E01EF`).
@cfg(FEATURE_CJK_CLASSIFY)
pub fn isIdeographicVariationSelector(cp: u32): bool {
    return cp >= 0xE0100 && cp <= 0xE01EF;
}

/// Returns `true` for ambiguous CJK quotation marks followed by VS2 (`U+FE01`).
@cfg(FEATURE_CJK_CLASSIFY)
pub fn isCjkAmbiguousPunctuationSequence(cp: u32, vs: u32): bool {
    return vs == 0xFE01 && (cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D);
}

/// Result of scanning a smart punctuation sequence (`--`, `---`, `...`, smart quotes).
@cfg(FEATURE_SMART_PUNCT)
@[derive(Clone, Copy, Debug)]
pub struct SmartPunctMatch {
    /// Number of ASCII input bytes consumed.
    pub bytes_consumed: usize,
    /// Replacement UTF-8 typographic glyph string.
    pub replacement: []const u8,
}

/// Scans an ASCII dash run at `data[pos..]` for en-dash (`–`) or em-dash (`—`) replacement.
@cfg(FEATURE_SMART_PUNCT)
pub fn scanSmartDash(data: []const u8, pos: usize): SmartPunctMatch? {
    if (pos >= data.len || data[pos] != '-') return null;
    let count: usize = 0;
    while (pos + count < data.len && data[pos + count] == '-') {
        count += 1;
    }
    if (count < 2) return null;
    if (count == 2) {
        return SmartPunctMatch{ bytes_consumed: 2, replacement: "\xE2\x80\x93" };
    }
    if (count == 3) {
        return SmartPunctMatch{ bytes_consumed: 3, replacement: "\xE2\x80\x94" };
    }
    if (count % 3 == 0) {
        return SmartPunctMatch{ bytes_consumed: 3, replacement: "\xE2\x80\x94" };
    }
    if (count % 2 == 0) {
        return SmartPunctMatch{ bytes_consumed: 2, replacement: "\xE2\x80\x93" };
    }
    return SmartPunctMatch{ bytes_consumed: 3, replacement: "\xE2\x80\x94" };
}

/// Scans `...` at `data[pos..]` for typographic horizontal ellipsis (`…`).
@cfg(FEATURE_SMART_PUNCT)
pub fn scanSmartEllipsis(data: []const u8, pos: usize): SmartPunctMatch? {
    if (pos + 2 >= data.len) return null;
    if (data[pos] == '.' && data[pos + 1] == '.' && data[pos + 2] == '.') {
        return SmartPunctMatch{ bytes_consumed: 3, replacement: "\xE2\x80\xA6" };
    }
    return null;
}

/// Converts an ASCII straight quote (`"` or `'`) to a curly typographic quote
/// based on whether it is opening (`left`) or closing (`right`).
@cfg(FEATURE_SMART_PUNCT)
pub fn smartQuoteReplacement(quote: u8, is_opening: bool): []const u8 {
    if (quote == '"') {
        if (is_opening) return "\xE2\x80\x9C";
        return "\xE2\x80\x9D";
    }
    if (is_opening) return "\xE2\x80\x98";
    return "\xE2\x80\x99";
}
