// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/parley/src/editing/editor.rs
//
// Pure CP 1:1 port of parley::editing::editor.rs (PlainEditor + PlainEditorDriver).
// Symbols are prefixed with `Parley*` / `PlainEditor*` to avoid collisions with editing.cp.

import { ManagedVec } from "cap:col";
import {
    Alignment,
    AlignmentOptions,
    BaseDirection,
} from "./style.cp";

import {
    StyleRange,
    StyleSet,
} from "./resolve.cp";

import {
    Affinity,
    ClusterLayout,
    SpacingResolver,
} from "./cluster.cp";

import {
    BoundingBox,
    Cursor,
    Selection,
    SelectionRect,
} from "./editing.cp";

/// Compile-time feature flag matching Parley's `std` crate feature.
const FEATURE_STD: bool = true;

// ============================================================================
// Internal UTF-8 & Geometry Helpers
// ============================================================================

/// Returns `true` if `index` is a valid UTF-8 character boundary within `bytes`.
fn isCharBoundary(bytes: []const u8, index: usize): bool {
    if (index == 0 || index == bytes.len) return true;
    if (index > bytes.len) return false;
    return (bytes[index] & 0xC0) != 0x80;
}

/// Find the byte index of the previous UTF-8 codepoint start strictly before `end`.
/// Returns `null` if `end == 0` or `end > bytes.len`.
fn prevCharBoundary(bytes: []const u8, end: usize): usize? {
    if (end == 0 || end > bytes.len) return null;
    let i = end - 1;
    while (i > 0 && (bytes[i] & 0xC0) == 0x80) {
        i -= 1;
    }
    return i;
}

/// Clamp `index` to `bytes.len` and walk backwards to the nearest UTF-8 char boundary.
fn clampFloorCharBoundary(bytes: []const u8, index: usize): usize {
    let i = if (index > bytes.len) bytes.len else index;
    while (i > 0 && !isCharBoundary(bytes, i)) {
        i -= 1;
    }
    return i;
}

/// Returns `true` if `s` ends with a line break character (`\n`, `\r`, U+2028, or U+2029).
fn endsWithLineBreak(s: string): bool {
    if (s.len == 0) return false;
    const last = s[s.len - 1];
    if (last == 0x0A || last == 0x0D) return true;
    // U+2028 LINE SEPARATOR (E2 80 A8) / U+2029 PARAGRAPH SEPARATOR (E2 80 A9)
    if (s.len >= 3) {
        const b0 = s[s.len - 3];
        const b1 = s[s.len - 2];
        const b2 = s[s.len - 1];
        if (b0 == 0xE2 && b1 == 0x80 && (b2 == 0xA8 || b2 == 0xA9)) {
            return true;
        }
    }
    return false;
}

/// Compute the bounding-box union of two [`BoundingBox`] rectangles.
fn unionBoundingBox(a: BoundingBox, b: BoundingBox): BoundingBox {
    return BoundingBox{
        x0: if (a.x0 < b.x0) a.x0 else b.x0,
        y0: if (a.y0 < b.y0) a.y0 else b.y0,
        x1: if (a.x1 > b.x1) a.x1 else b.x1,
        y1: if (a.y1 > b.y1) a.y1 else b.y1,
    };
}

// ============================================================================
// ParleyGeneration & ParleySplitString
// ============================================================================

/// Opaque representation of a generation.
///
/// Obtained from [`ParleyPlainEditor.generation`].
///
/// Overflow handling: the generations are only compared, so wrapping is fine.
/// This could only fail if exactly `u32::MAX` generations happen between drawing
/// operations. This is implausible and so can be ignored.
@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default]
pub struct ParleyGeneration {
    /// Wrapping generation counter.
    pub value: u32 = 0;

    /// Make it not what it currently is.
    pub fn nudge(*_) {
        _.value +%= 1;
    }

    /// Compare two generations for equality.
    pub fn eql(other: ParleyGeneration): bool {
        return _.value == other.value;
    }
}

/// A string which is potentially discontiguous in memory.
///
/// This is returned by [`ParleyPlainEditor.text`], as the IME preedit
/// area needs to be efficiently excluded from its return value.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct ParleySplitString {
    /// First contiguous slice (before the IME preedit range, or the entire buffer).
    pub first: string = "";
    /// Second contiguous slice (after the IME preedit range, or empty).
    pub second: string = "";

    /// Construct a [`ParleySplitString`] from two slices.
    pub static fn new(first: string, second: string): ParleySplitString {
        return ParleySplitString{
            first: first,
            second: second,
        };
    }

    /// Return both underlying slices as a 2-element array `[first, second]`.
    pub fn slices(): [2]string {
        return .{ _.first, _.second };
    }

    /// Combined byte length of both slices.
    pub fn len(): usize {
        return _.first.len + _.second.len;
    }

    /// Returns `true` if both slices are empty.
    pub fn isEmpty(): bool {
        return _.first.len == 0 && _.second.len == 0;
    }

    /// Return the byte at logical offset `index` across both slices, or `null` if out of bounds.
    pub fn byteAt(index: usize): u8? {
        if (index < _.first.len) {
            return _.first[index];
        }
        const second_idx = index - _.first.len;
        if (second_idx < _.second.len) {
            return _.second[second_idx];
        }
        return null;
    }

    /// Count the number of Unicode scalar values (UTF-8 codepoints) across both slices.
    pub fn charCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.first.len) : (i += 1) {
            if ((_.first[i] & 0xC0) != 0x80) count += 1;
        }
        i = 0;
        while (i < _.second.len) : (i += 1) {
            if ((_.second[i] & 0xC0) != 0x80) count += 1;
        }
        return count;
    }

    /// Compare this potentially discontiguous string against a contiguous `other` string.
    pub fn eqlStr(other: string): bool {
        if (other.len != _.first.len + _.second.len) return false;
        const mid = _.first.len;
        return std.mem.eql(u8, other[0..mid], _.first) &&
            std.mem.eql(u8, other[mid..], _.second);
    }

    /// Concatenate both slices into `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *ManagedVec<u8>)! {
        if (out.buf.len == 0) out.alloc = allocator;
        out.clearRetainingCapacity();
        out.reserve(_.first.len + _.second.len)?;
        out.appendSlice(_.first)?;
        out.appendSlice(_.second)?;
    }
}

/// Relative byte cursor selection within an IME preedit string passed to
/// [`PlainEditorDriver.setCompose`].
@[Copy, Clone, PartialEq, Eq, Comparable, Hash, Debug, Default]
pub struct ParleyComposeCursor {
    /// Anchor byte offset relative to the start of the preedit text.
    pub start: usize = 0;
    /// Focus byte offset relative to the start of the preedit text.
    pub end: usize = 0;

    /// Construct a collapsed or ranged IME compose cursor.
    pub static fn new(start: usize, end: usize): ParleyComposeCursor {
        return ParleyComposeCursor{
            start: start,
            end: end,
        };
    }
}

// ============================================================================
// Driver Contexts
// ============================================================================

/// Lightweight font context passed into [`PlainEditorDriver`] for layout updates.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct ParleyEditorFontContext {
    /// Default fallback font scale multiplier (normally `1.0`).
    pub dpi_scale: f32 = 1.0;
    /// Default tab stop size in space widths.
    pub tab_size: f32 = 8.0;
}

/// Lightweight layout context passed into [`PlainEditorDriver`] for layout updates.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub struct ParleyEditorLayoutContext {
    /// Number of layout rebuilds performed through this context (useful for diagnostics).
    pub rebuild_count: u64 = 0;
}

// ============================================================================
// ParleyPlainEditor (1:1 port of PlainEditor<T>)
// ============================================================================

/// Basic plain text editor with a single style applied to the entire text.
///
/// Internally, this is a wrapper around a string buffer and its corresponding [`ClusterLayout`],
/// which is kept up-to-date as needed.
/// This layout is invalidated by a generation counter ([`ParleyGeneration`]).
fn replaceByteRange(buf: *ManagedVec<u8>, alloc: std.mem.Allocator, start: usize, del_len: usize, replacement: []const u8): void! {
    if (buf.buf.len == 0) buf.alloc = alloc;
    const old_len = buf.items.len;
    const end = start + del_len;
    const tail_len = old_len - end;
    if (replacement.len > del_len) {
        const grow = replacement.len - del_len;
        buf.reserve(grow)?;
        const new_len = old_len + grow;
        let i = tail_len;
        while (i > 0) {
            i -= 1;
            buf.buf[start + replacement.len + i] = buf.buf[end + i];
        }
        @memcpy(buf.buf[start .. start + replacement.len], replacement);
        buf.len = new_len;
        buf.items = buf.buf[0..new_len];
    } else {
        if (replacement.len > 0) {
            @memcpy(buf.buf[start .. start + replacement.len], replacement);
        }
        if (replacement.len < del_len) {
            let i: usize = 0;
            while (i < tail_len) : (i += 1) {
                buf.buf[start + replacement.len + i] = buf.buf[end + i];
            }
            const new_len = old_len - (del_len - replacement.len);
            buf.len = new_len;
            buf.items = buf.buf[0..new_len];
        }
    }
}

pub struct ParleyPlainEditor {
    /// Laid-out clusters, runs, and lines for the current buffer.
    pub layout_data: ClusterLayout = ClusterLayout.init();
    /// Raw UTF-8 text buffer (including any active IME preedit text).
    pub buffer: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);
    /// Default style set applied to the entire editor text.
    pub default_style: StyleSet = StyleSet.empty();
    /// Current selection (anchor + focus cursors).
    pub selection: Selection = Selection.new(Cursor.default(), Cursor.default());
    /// Byte offsets of IME composing preedit text in the text buffer.
    /// `null` if the IME is not currently composing.
    pub compose: StyleRange? = null;
    /// Whether the cursor should be shown. The IME can request to hide the cursor.
    pub show_cursor: bool = true;
    /// Optional wrapping width constraint in layout units.
    pub width: f32? = null;
    /// Base font size in layout units.
    pub font_size: f32 = 16.0;
    /// Layout scale factor (e.g. display scale).
    pub scale: f32 = 1.0;
    /// Whether layout coordinates are quantized to pixel boundaries.
    pub quantize: bool = true;
    /// Simple tracking of when the layout needs to be updated before it can be used for
    /// `Selection` calculations or for drawing.
    pub layout_dirty: bool = true;
    /// Paragraph alignment mode.
    pub alignment: Alignment = .Start;
    /// Fine-grained alignment options.
    pub alignment_options: AlignmentOptions = AlignmentOptions.default();
    /// Base paragraph direction (`Auto` infers direction from text).
    pub base_direction: BaseDirection = .Auto;
    /// Active letter/word/tab spacing configuration.
    pub spacing: SpacingResolver = SpacingResolver.new(0.0, 0.0, 8.0, false);
    /// Layout/selection generation counter for dirty-checking redraws.
    pub generation_counter: ParleyGeneration = ParleyGeneration{ value: 1 };

    /// Create a new editor, with default font size `font_size`.
    pub static fn new(font_size: f32): ParleyPlainEditor {
        return ParleyPlainEditor{
            default_style: StyleSet.new(font_size),
            buffer: ManagedVec<u8>.init(std.heap.page_allocator),
            layout_data: ClusterLayout.init(),
            selection: Selection.new(Cursor.default(), Cursor.default()),
            compose: null,
            show_cursor: true,
            width: null,
            font_size: font_size,
            scale: 1.0,
            quantize: true,
            layout_dirty: true,
            alignment: .Start,
            alignment_options: AlignmentOptions.default(),
            base_direction: .Auto,
            spacing: SpacingResolver.new(0.0, 0.0, 8.0, false),
            // We don't use the `default` value to start with, as our consumers
            // will choose to use that as their initial value, but will probably need
            // to redraw if they haven't already.
            generation_counter: ParleyGeneration{ value: 1 },
        };
    }

    /// Release all heap memory owned by this editor.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.layout_data.deinit(allocator);
        _.buffer.deinit();
    }

    /// Run a series of [`PlainEditorDriver`] methods.
    ///
    /// This type is only used to simplify methods which require both
    /// the editor and the provided contexts.
    pub fn driver(
        *_,
        font_cx: *ParleyEditorFontContext,
        layout_cx: *ParleyEditorLayoutContext,
    ): PlainEditorDriver {
        return PlainEditorDriver{
            editor: _,
            font_cx: font_cx,
            layout_cx: layout_cx,
        };
    }

    /// Borrow the current selection. The indices returned by functions
    /// such as [`Selection.textRange`] refer to the raw text buffer,
    /// including the IME preedit region, which can be accessed via
    /// [`ParleyPlainEditor.rawText`].
    pub fn rawSelection(): Selection {
        return _.selection;
    }

    /// Borrow the current IME preedit range, if any. These indices refer
    /// to the raw text buffer, which can be accessed via [`ParleyPlainEditor.rawText`].
    pub fn rawCompose(): StyleRange? {
        return _.compose;
    }

    /// If the current selection is not collapsed, returns the text content of
    /// that selection. Returns `null` while IME composing is active.
    pub fn selectedText(): string? {
        if (_.isComposing()) {
            return null;
        }
        if (!_.selection.isCollapsed()) {
            const range = _.selection.textRange();
            if (range.start <= range.end && range.end <= _.buffer.items.len) {
                return _.buffer.items[range.start..range.end];
            }
        }
        return null;
    }

    /// Get rectangles, and their corresponding line indices, representing the selected portions of
    /// text.
    pub fn selectionGeometry(
        allocator: std.mem.Allocator,
        out: *ManagedVec<SelectionRect>,
    )! {
        // We do not check `_.show_cursor` here, as the IME handling code collapses the
        // selection to a caret in that case.
        _.selection.geometry(allocator, &_.layout_data, out)?;
    }

    /// Returns `true` if the caret should be shown.
    ///
    /// There is not always a caret. For example, the IME may have indicated the caret should be
    /// hidden. Consumers exposing the editor to assistive technologies should hide the text
    /// selection when this returns `false`.
    pub fn isCursorVisible(): bool {
        return _.show_cursor;
    }

    /// Get a rectangle representing the current caret cursor position.
    ///
    /// There is not always a caret. For example, the IME may have indicated the caret should be
    /// hidden.
    pub fn cursorGeometry(*_, size: f32): BoundingBox? {
        if (!_.show_cursor) return null;
        return _.selection.focus.geometry(&_.layout_data, size);
    }

    /// Get a rectangle bounding the text the user is currently editing.
    ///
    /// This is useful for suggesting an exclusion area to the platform for, e.g., IME candidate
    /// box placement. This bounds the area of the preedit text if present, otherwise it bounds the
    /// selection on the focused line.
    pub fn imeCursorArea(*_, allocator: std.mem.Allocator): !BoundingBox {
        let rects = ManagedVec<SelectionRect>.init(allocator);
        defer rects.deinit();

        let area = BoundingBox.default();
        let focus = _.selection.focus;

        if (preedit_range := _.compose) {
            const preedit_sel = Selection.new(
                _.cursorAt(preedit_range.start),
                _.cursorAt(preedit_range.end),
            );
            preedit_sel.geometry(allocator, &_.layout_data, &rects)?;
            if (rects.items.len > 0) {
                area = rects.items[0].rect;
                let i: usize = 1;
                while (i < rects.items.len) : (i += 1) {
                    area = unionBoundingBox(area, rects.items[i].rect);
                }
            } else {
                area = preedit_sel.focus.geometry(&_.layout_data, 0.0);
            }
            focus = preedit_sel.focus;
        } else {
            // Bound the selected parts of the focused line only.
            const focus_rect = _.selection.focus.geometry(&_.layout_data, 0.0);
            area = focus_rect;
            _.selection.geometry(allocator, &_.layout_data, &rects)?;
            let i: usize = 0;
            while (i < rects.items.len) : (i += 1) {
                const r = rects.items[i].rect;
                if (r.y0 == focus_rect.y0) {
                    area = unionBoundingBox(area, r);
                }
            }
            focus = _.selection.focus;
        }

        // Ensure some context is captured even for tiny or collapsed selections by including a
        // region surrounding the selection. Doing this unconditionally, the IME candidate box
        // usually does not need to jump around when composing starts or the preedit is added to.
        const pair = focus.logicalClusters(&_.layout_data);
        let eff_font_size: f32 = _.font_size * _.scale;
        if (downstream := pair.second) {
            eff_font_size = downstream.runData().font_size;
        } else if (upstream := pair.first) {
            eff_font_size = upstream.runData().font_size;
        }
        // Using 0.6 as an estimate of the average advance
        const inflate: f64 = 3.0 * 0.6 * (eff_font_size as f64);
        let x0 = area.x0 - inflate;
        if (x0 < 0.0) x0 = 0.0;
        let x1 = area.x1 + inflate;
        if (w := _.width) {
            const editor_w = w as f64;
            if (x1 > editor_w) x1 = editor_w;
        }
        return BoundingBox{
            x0: x0,
            y0: area.y0,
            x1: x1,
            y1: area.y1,
        };
    }

    /// Borrow the text content of the buffer.
    ///
    /// The return value is a [`ParleySplitString`] because it
    /// excludes the IME preedit region.
    pub fn text(): ParleySplitString {
        if (preedit_range := _.compose) {
            const start = if (preedit_range.start <= _.buffer.items.len) preedit_range.start else _.buffer.items.len;
            const end = if (preedit_range.end <= _.buffer.items.len) preedit_range.end else _.buffer.items.len;
            const clamped_end = if (end < start) start else end;
            return ParleySplitString.new(
                _.buffer.items[0..start],
                _.buffer.items[clamped_end..],
            );
        }
        return ParleySplitString.new(_.buffer.items, "");
    }

    /// Borrow the text content of the buffer, including the IME preedit
    /// region if any.
    ///
    /// Application authors should generally prefer [`text`](Self.text). That method excludes the
    /// IME preedit contents, which are not meaningful for applications to access; the
    /// in-progress IME content is not itself what the user intends to write.
    pub fn rawText(): string {
        return _.buffer.items;
    }

    /// Get the current [`ParleyGeneration`] of the layout, to decide whether to draw.
    ///
    /// You should store the generation the editor was at when you last drew it, and then redraw
    /// when the generation is different.
    pub fn generation(): ParleyGeneration {
        return _.generation_counter;
    }

    /// Replace the whole text buffer.
    ///
    /// The selection keeps its byte offsets, clamped to the new text.
    pub fn setText(*_, allocator: std.mem.Allocator, is: string)! {
        if (_.buffer.buf.len == 0) _.buffer.alloc = allocator;
        _.buffer.clearRetainingCapacity();
        _.buffer.appendSlice(is)?;
        let anchor = _.selection.anchor;
        anchor.index = clampFloorCharBoundary(is, anchor.index);
        let focus = _.selection.focus;
        focus.index = clampFloorCharBoundary(is, focus.index);
        _.selection = Selection.new(anchor, focus);
        _.layout_dirty = true;
        _.compose = null;
    }

    /// Set the width of the layout.
    pub fn setWidth(*_, width: f32?) {
        _.width = width;
        _.layout_dirty = true;
    }

    /// Set the alignment of the layout.
    pub fn setAlignment(*_, alignment: Alignment) {
        _.alignment = alignment;
        _.layout_dirty = true;
    }

    /// Set fine-grained alignment options for the layout.
    pub fn setAlignmentOptions(*_, options: AlignmentOptions) {
        _.alignment_options = options;
        _.layout_dirty = true;
    }

    /// Set the base direction of the layout.
    ///
    /// The default is [`BaseDirection.Auto`], which infers the direction from the text.
    pub fn setBaseDirection(*_, base_direction: BaseDirection) {
        _.base_direction = base_direction;
        _.layout_dirty = true;
    }

    /// Get the base direction of the layout.
    pub fn baseDirection(): BaseDirection {
        return _.base_direction;
    }

    /// Set the scale for the layout.
    pub fn setScale(*_, scale: f32) {
        _.scale = scale;
        _.layout_dirty = true;
    }

    /// Get the current scale for the layout.
    pub fn getScale(): f32 {
        return _.scale;
    }

    /// Get the current default font size.
    pub fn getFontSize(): f32 {
        return _.font_size;
    }

    /// Set the default font size and mark layout dirty.
    pub fn setFontSize(*_, font_size: f32) {
        _.font_size = font_size;
        _.layout_dirty = true;
    }

    /// Set whether to quantize the layout coordinates.
    ///
    /// Set `quantize` as `true` to have the layout coordinates aligned to pixel boundaries.
    /// That is the easiest way to avoid blurry text and to receive ready-to-paint layout metrics.
    ///
    /// For advanced rendering use cases you can set `quantize` as `false` and receive
    /// fractional coordinates. This ensures the most accurate results if you want to perform
    /// some post-processing on the coordinates before painting. To avoid blurry text you will
    /// still need to quantize the coordinates just before painting:
    /// - Glyph run baseline
    /// - Inline box baseline (`box.y = (box.y + box.height).round() - box.height`)
    /// - Selection geometry's `y0` & `y1`
    /// - Cursor geometry's `y0` & `y1`
    pub fn setQuantize(*_, quantize: bool) {
        _.quantize = quantize;
        _.layout_dirty = true;
    }

    /// Get whether layout coordinates are quantized to pixel boundaries.
    pub fn getQuantize(): bool {
        return _.quantize;
    }

    /// Get the optional wrapping width constraint of the layout.
    pub fn getWidth(): f32? {
        return _.width;
    }

    /// Get the current paragraph alignment of the layout.
    pub fn getAlignment(): Alignment {
        return _.alignment;
    }

    /// Get the current alignment options of the layout.
    pub fn getAlignmentOptions(): AlignmentOptions {
        return _.alignment_options;
    }

    /// Returns `true` if the cached layout is currently dirty and requires a refresh.
    pub fn isLayoutDirty(): bool {
        return _.layout_dirty;
    }

    /// Set letter/word/tab spacing configuration.
    pub fn setSpacing(*_, spacing: SpacingResolver) {
        _.spacing = spacing;
        _.layout_dirty = true;
    }

    /// Modify the styles provided for this editor.
    pub fn editStyles(*_): *StyleSet {
        _.layout_dirty = true;
        return &_.default_style;
    }

    /// Get the current default styles for this editor.
    pub fn getStyles(): StyleSet {
        return _.default_style;
    }

    /// Whether the editor is currently in IME composing mode.
    pub fn isComposing(): bool {
        return _.compose != null;
    }

    /// Get the full read-only details from the layout, which will be updated if necessary.
    ///
    /// If the required contexts are not available, then [`refreshLayout`](Self.refreshLayout) can
    /// be called in a scope when they are available, and [`tryLayout`](Self.tryLayout) can
    /// be used instead.
    pub fn layout(
        *_,
        allocator: std.mem.Allocator,
        font_cx: *ParleyEditorFontContext,
        layout_cx: *ParleyEditorLayoutContext,
    ): !*const ClusterLayout {
        _.refreshLayout(allocator, font_cx, layout_cx)?;
        return &_.layout_data;
    }

    // --- MARK: Raw APIs ---

    /// Get the full read-only details from the layout, if valid.
    ///
    /// Returns `null` if the layout is not up-to-date.
    /// You can call [`refreshLayout`](Self.refreshLayout) before using this method,
    /// to ensure that the layout is up-to-date.
    pub fn tryLayout(*_): *const ClusterLayout? {
        if (_.layout_dirty) {
            return null;
        }
        return &_.layout_data;
    }

    /// Update the layout if it is dirty.
    ///
    /// This should only be used alongside [`tryLayout`](Self.tryLayout), if that will be
    /// called in a scope where the contexts are not available.
    pub fn refreshLayout(
        *_,
        allocator: std.mem.Allocator,
        font_cx: *ParleyEditorFontContext,
        layout_cx: *ParleyEditorLayoutContext,
    )! {
        if (_.layout_dirty) {
            _.updateLayout(allocator, font_cx, layout_cx)?;
        }
    }

    // --- MARK: Internal Helpers ---

    /// Make a cursor at a given byte index.
    pub fn cursorAt(*_, index: usize): Cursor {
        if (index >= _.buffer.items.len) {
            return Cursor.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream);
        }
        return Cursor.fromByteIndex(&_.layout_data, index, .Downstream);
    }

    /// Adjust the active IME preedit range when `[old_start, old_end)` is replaced with `new_len` bytes.
    pub fn updateComposeForReplacedRange(*_, old_start: usize, old_end: usize, new_len: usize) {
        const old_len = if (old_end > old_start) old_end - old_start else 0;
        if (new_len == old_len) {
            return;
        }
        if (compose_val := _.compose) {
            let compose = compose_val;
            if (compose.end <= old_start) {
                return;
            }
            if (compose.start >= old_end) {
                if (new_len > old_len) {
                    const diff = new_len - old_len;
                    compose.start += diff;
                    compose.end += diff;
                } else {
                    const diff = old_len - new_len;
                    compose.start = if (compose.start > diff) compose.start - diff else 0;
                    compose.end = if (compose.end > diff) compose.end - diff else 0;
                }
                _.compose = compose;
                return;
            }
            if (new_len < old_len) {
                if (compose.start >= old_start + new_len) {
                    _.compose = null;
                    return;
                }
                if (compose.end > old_start + new_len) {
                    compose.end = old_start + new_len;
                }
                _.compose = compose;
            }
        }
    }

    /// Replace the current selection range with `s`, updating compose range, layout, and caret affinity.
    pub fn replaceSelection(
        *_,
        allocator: std.mem.Allocator,
        font_cx: *ParleyEditorFontContext,
        layout_cx: *ParleyEditorLayoutContext,
        s: string,
    )! {
        const range = _.selection.textRange();
        const start = if (range.start <= _.buffer.items.len) range.start else _.buffer.items.len;
        const end = if (range.end <= _.buffer.items.len) range.end else _.buffer.items.len;
        const clamped_end = if (end < start) start else end;
        replaceByteRange(&_.buffer, allocator, start, clamped_end - start, s)?;
        _.updateComposeForReplacedRange(start, clamped_end, s.len);

        _.updateLayout(allocator, font_cx, layout_cx)?;
        const new_index = start + s.len;
        const affinity: Affinity = if (endsWithLineBreak(s)) .Downstream else .Upstream;
        _.setSelection(Selection.fromCursor(Cursor.fromByteIndex(&_.layout_data, new_index, affinity)));
    }

    /// Update the selection, and nudge the [`ParleyGeneration`] if something other than `h_pos` changed.
    pub fn setSelection(*_, new_sel: Selection) {
        if (!new_sel.focus.eql(_.selection.focus) || !new_sel.anchor.eql(_.selection.anchor)) {
            _.generation_counter.nudge();
        }
        _.selection = new_sel;
    }

    /// Print selection focus and surrounding logical/visual cluster diagnostics to stderr.
    ///
    /// Mirrors upstream `#[cfg(feature = "std")]` debug diagnostics in `PlainEditor::set_selection`.
    @cfg(FEATURE_STD)
    pub fn debugLogSelection(*_) {
        const focus = _.selection.focus;
        const logical = focus.logicalClusters(&_.layout_data);
        const visual = focus.visualClusters(&_.layout_data);
        const l0_len: usize = if (c := logical.first) c.textRange().end - c.textRange().start else 0;
        const l1_len: usize = if (c := logical.second) c.textRange().end - c.textRange().start else 0;
        const v0_len: usize = if (c := visual.first) c.textRange().end - c.textRange().start else 0;
        const v1_len: usize = if (c := visual.second) c.textRange().end - c.textRange().start else 0;
        std.debug.print(
            "selection focus={d} logical=({d},{d}) visual=({d},{d})\n",
            .{ focus.index, l0_len, l1_len, v0_len, v1_len },
        );
    }

    /// Update the layout unconditionally.
    pub fn updateLayout(
        *_,
        allocator: std.mem.Allocator,
        font_cx: *ParleyEditorFontContext,
        layout_cx: *ParleyEditorLayoutContext,
    )! {
        const effective_scale = _.scale * font_cx.dpi_scale;
        const scaled_font_size = _.font_size * effective_scale;
        let active_spacing = _.spacing;
        if (active_spacing.tab_size <= 0.0) {
            active_spacing.tab_size = font_cx.tab_size;
        }
        _.layout_data.buildFromPlainText(
            allocator,
            _.buffer.items,
            scaled_font_size,
            _.width,
            active_spacing,
        )?;
        _.selection = _.selection.refresh(&_.layout_data);
        _.layout_dirty = false;
        layout_cx.rebuild_count += 1;
        _.generation_counter.nudge();
    }
}

// ============================================================================
// PlainEditorDriver (1:1 port of PlainEditorDriver<'a, T>)
// ============================================================================

/// A short-lived wrapper around [`ParleyPlainEditor`].
///
/// This can perform operations which require the editor's layout to
/// be up-to-date by refreshing it as necessary.
pub struct PlainEditorDriver {
    /// Mutable pointer to the underlying plain text editor.
    pub editor: *ParleyPlainEditor;
    /// Mutable pointer to the font context.
    pub font_cx: *ParleyEditorFontContext;
    /// Mutable pointer to the layout context.
    pub layout_cx: *ParleyEditorLayoutContext;

    // --- MARK: Forced relayout / Editing ---

    /// Insert at cursor, or replace selection.
    pub fn insertOrReplaceSelection(allocator: std.mem.Allocator, s: string)! {
        _.editor.replaceSelection(allocator, _.font_cx, _.layout_cx, s)?;
    }

    /// Delete the selection.
    pub fn deleteSelection(allocator: std.mem.Allocator)! {
        _.insertOrReplaceSelection(allocator, "")?;
    }

    /// Copy the currently selected text into `out` and delete the selection.
    /// Returns `true` if a non-empty selection was cut.
    pub fn cutSelection(allocator: std.mem.Allocator, out: *ManagedVec<u8>): !bool {
        if (out.buf.len == 0) out.alloc = allocator;
        out.clearRetainingCapacity();
        if (sel := _.editor.selectedText()) {
            out.appendSlice(sel)?;
            _.deleteSelection(allocator)?;
            return true;
        }
        return false;
    }

    /// Delete the specified number of bytes before the selection.
    /// The selection is moved to the left by that number of bytes
    /// but otherwise unchanged.
    ///
    /// The deleted range is clamped to the start of the buffer.
    /// No-op if `len == 0` or the start of the range is not a char boundary.
    pub fn deleteBytesBeforeSelection(allocator: std.mem.Allocator, len: usize)! {
        if (len == 0) return;
        const old_selection = _.editor.selection;
        const selection_range = old_selection.textRange();
        const range_start = if (selection_range.start > len) selection_range.start - len else 0;
        const range_end = selection_range.start;
        if (range_end <= range_start || !isCharBoundary(_.editor.buffer.items, range_start)) {
            return;
        }
        const removed = range_end - range_start;
        replaceByteRange(&_.editor.buffer, allocator, range_start, removed, "")?;
        _.editor.updateComposeForReplacedRange(range_start, range_end, 0);
        _.updateLayout(allocator)?;
        const old_anchor = old_selection.anchor;
        const old_focus = old_selection.focus;
        // When doing the equivalent of a backspace on a collapsed selection,
        // always use downstream affinity, as `backdelete` does.
        const anchor_affinity: Affinity = if (old_selection.isCollapsed()) .Downstream else old_anchor.affinity;
        const focus_affinity: Affinity = if (old_selection.isCollapsed()) .Downstream else old_focus.affinity;
        _.editor.setSelection(Selection.new(
            Cursor.fromByteIndex(
                &_.editor.layout_data,
                old_anchor.index - removed,
                anchor_affinity,
            ),
            Cursor.fromByteIndex(
                &_.editor.layout_data,
                old_focus.index - removed,
                focus_affinity,
            ),
        ));
    }

    /// Delete the specified number of bytes after the selection.
    /// The selection is unchanged.
    ///
    /// The deleted range is clamped to the end of the buffer.
    /// No-op if `len == 0` or the end of the range is not a char boundary.
    pub fn deleteBytesAfterSelection(allocator: std.mem.Allocator, len: usize)! {
        if (len == 0) return;
        const selection_range = _.editor.selection.textRange();
        const buf_len = _.editor.buffer.items.len;
        const range_start = if (selection_range.end <= buf_len) selection_range.end else buf_len;
        const max_end = if (buf_len - range_start < len) buf_len else range_start + len;
        if (max_end <= range_start || !isCharBoundary(_.editor.buffer.items, max_end)) {
            return;
        }
        replaceByteRange(&_.editor.buffer, allocator, range_start, max_end - range_start, "")?;
        _.editor.updateComposeForReplacedRange(range_start, max_end, 0);
        _.updateLayout(allocator)?;
    }

    /// Delete the selection or the next cluster (typical 'delete' behavior).
    pub fn delete(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (_.editor.selection.isCollapsed()) {
            const pair = _.editor.selection.focus.logicalClusters(&_.editor.layout_data);
            if (cluster := pair.second) {
                const range = cluster.textRange();
                if (range.end > range.start && range.end <= _.editor.buffer.items.len) {
                    replaceByteRange(&_.editor.buffer, allocator, range.start, range.end - range.start, "")?;
                    _.editor.updateComposeForReplacedRange(range.start, range.end, 0);
                    _.updateLayout(allocator)?;
                }
            }
        } else {
            _.deleteSelection(allocator)?;
        }
    }

    /// Delete the selection or up to the next word boundary (typical 'ctrl + delete' behavior).
    pub fn deleteWord(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (_.editor.selection.isCollapsed()) {
            const focus = _.editor.selection.focus;
            const start = focus.index;
            const end = focus.nextLogicalWord(&_.editor.layout_data).index;
            if (end > start && end <= _.editor.buffer.items.len) {
                replaceByteRange(&_.editor.buffer, allocator, start, end - start, "")?;
                _.editor.updateComposeForReplacedRange(start, end, 0);
                _.updateLayout(allocator)?;
                _.editor.setSelection(Selection.fromCursor(
                    Cursor.fromByteIndex(&_.editor.layout_data, start, .Downstream),
                ));
            }
        } else {
            _.deleteSelection(allocator)?;
        }
    }

    /// Delete the selection or the previous cluster (typical 'backspace' behavior).
    pub fn backdelete(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (_.editor.selection.isCollapsed()) {
            const pair = _.editor.selection.focus.logicalClusters(&_.editor.layout_data);
            if (cluster := pair.first) {
                const range = cluster.textRange();
                const end = range.end;
                let start: usize = range.start;
                if (cluster.isHardLineBreak() || cluster.isEmoji()) {
                    // For newline sequences and emoji, delete the previous cluster
                    start = range.start;
                } else {
                    // Otherwise, delete the previous character
                    if (prev := prevCharBoundary(_.editor.buffer.items, end)) {
                        start = prev;
                    } else {
                        return;
                    }
                }
                if (end > start && end <= _.editor.buffer.items.len) {
                    replaceByteRange(&_.editor.buffer, allocator, start, end - start, "")?;
                    _.editor.updateComposeForReplacedRange(start, end, 0);
                    _.updateLayout(allocator)?;
                    _.editor.setSelection(Selection.fromCursor(
                        Cursor.fromByteIndex(&_.editor.layout_data, start, .Downstream),
                    ));
                }
            }
        } else {
            _.deleteSelection(allocator)?;
        }
    }

    /// Delete the selection or back to the previous word boundary (typical 'ctrl + backspace' behavior).
    pub fn backdeleteWord(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (_.editor.selection.isCollapsed()) {
            const focus = _.editor.selection.focus;
            const end = focus.index;
            const start = focus.previousLogicalWord(&_.editor.layout_data).index;
            if (end > start && end <= _.editor.buffer.items.len) {
                replaceByteRange(&_.editor.buffer, allocator, start, end - start, "")?;
                _.editor.updateComposeForReplacedRange(start, end, 0);
                _.updateLayout(allocator)?;
                _.editor.setSelection(Selection.fromCursor(
                    Cursor.fromByteIndex(&_.editor.layout_data, start, .Downstream),
                ));
            }
        } else {
            _.deleteSelection(allocator)?;
        }
    }

    // --- MARK: IME ---

    /// Set the IME preedit composing text.
    ///
    /// This starts composing. Composing is reset by calling [`clearCompose`](Self.clearCompose).
    /// Alternatively, the preedit text can be committed by calling [`finishCompose`](Self.finishCompose).
    ///
    /// The selection and preedit region can be manipulated independently while composing
    /// is active.
    ///
    /// The preedit text replaces the current selection if this call starts composing.
    ///
    /// The selection is updated based on `cursor`, which contains the byte offsets relative to the
    /// start of the preedit text. If `cursor` is `null`, the selection and caret are hidden.
    pub fn setCompose(
        allocator: std.mem.Allocator,
        text: string,
        cursor: ParleyComposeCursor?,
    )! {
        if (text.len == 0) {
            _.clearCompose(allocator)?;
            return;
        }
        let start: usize = 0;
        if (preedit_range := _.editor.compose) {
            start = if (preedit_range.start <= _.editor.buffer.items.len) preedit_range.start else _.editor.buffer.items.len;
            const end = if (preedit_range.end <= _.editor.buffer.items.len) preedit_range.end else _.editor.buffer.items.len;
            const clamped_end = if (end < start) start else end;
            replaceByteRange(&_.editor.buffer, allocator, start, clamped_end - start, text)?;
        } else {
            const sel_range = _.editor.selection.textRange();
            start = if (sel_range.start <= _.editor.buffer.items.len) sel_range.start else _.editor.buffer.items.len;
            if (_.editor.selection.isCollapsed()) {
                replaceByteRange(&_.editor.buffer, allocator, start, 0, text)?;
            } else {
                const end = if (sel_range.end <= _.editor.buffer.items.len) sel_range.end else _.editor.buffer.items.len;
                const clamped_end = if (end < start) start else end;
                replaceByteRange(&_.editor.buffer, allocator, start, clamped_end - start, text)?;
            }
        }
        _.editor.compose = StyleRange{ start: start, end: start + text.len };
        _.editor.show_cursor = (cursor != null);
        _.updateLayout(allocator)?;

        // Select the location indicated by the IME. If `cursor` is null, collapse the selection to
        // a caret at the start of the preedit text. As `_.editor.show_cursor` is `false`, it
        // won't show up.
        const c = cursor ?? ParleyComposeCursor{ start: 0, end: 0 };
        const c0 = if (c.start <= text.len) c.start else text.len;
        const c1 = if (c.end <= text.len) c.end else text.len;
        _.editor.setSelection(Selection.new(
            _.editor.cursorAt(start + c0),
            _.editor.cursorAt(start + c1),
        ));
    }

    /// Set the preedit range to a range of byte indices.
    /// This leaves the selection and cursor unchanged.
    ///
    /// No-op if either index is not a char boundary.
    pub fn setComposeByteRange(allocator: std.mem.Allocator, start: usize, end: usize)! {
        if (start <= end && isCharBoundary(_.editor.buffer.items, start) && isCharBoundary(_.editor.buffer.items, end)) {
            _.editor.compose = StyleRange{ start: start, end: end };
            _.updateLayout(allocator)?;
        }
    }

    /// Stop IME composing.
    ///
    /// This removes the IME preedit text, shows the cursor if it was hidden,
    /// and moves the cursor to the start of the former preedit region.
    pub fn clearCompose(allocator: std.mem.Allocator)! {
        if (preedit_range := _.editor.compose) {
            _.editor.compose = null;
            const start = if (preedit_range.start <= _.editor.buffer.items.len) preedit_range.start else _.editor.buffer.items.len;
            const end = if (preedit_range.end <= _.editor.buffer.items.len) preedit_range.end else _.editor.buffer.items.len;
            const clamped_end = if (end < start) start else end;
            replaceByteRange(&_.editor.buffer, allocator, start, clamped_end - start, "")?;
            _.editor.show_cursor = true;
            _.updateLayout(allocator)?;
            _.editor.setSelection(Selection.fromCursor(_.editor.cursorAt(start)));
        }
    }

    /// Commit the IME preedit text, if any.
    ///
    /// This doesn't change the selection, but shows the cursor if
    /// it was hidden.
    pub fn finishCompose(allocator: std.mem.Allocator)! {
        if (_.editor.compose != null) {
            _.editor.compose = null;
            _.editor.show_cursor = true;
            _.updateLayout(allocator)?;
        }
    }

    // --- MARK: Cursor Movement ---

    /// Move the cursor to the cluster boundary nearest this point in the layout.
    pub fn moveToPoint(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(Selection.fromPoint(&_.editor.layout_data, x, y));
    }

    /// Move the cursor to a byte index.
    ///
    /// No-op if index is not a char boundary.
    pub fn moveToByte(allocator: std.mem.Allocator, index: usize)! {
        if (isCharBoundary(_.editor.buffer.items, index)) {
            _.refreshLayout(allocator)?;
            _.editor.setSelection(Selection.fromCursor(_.editor.cursorAt(index)));
        }
    }

    /// Move the cursor to the start of the buffer.
    pub fn moveToTextStart(allocator: std.mem.Allocator)! {
        _.moveToByte(allocator, 0)?;
    }

    /// Move the cursor to just after the previous hard line break (such as `\n`).
    pub fn moveToHardLineStart(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.hardLineStart(&_.editor.layout_data, false));
    }

    /// Move the cursor to the start of the physical line.
    pub fn moveToLineStart(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.lineStart(&_.editor.layout_data, false));
    }

    /// Move the cursor to the end of the buffer.
    pub fn moveToTextEnd(allocator: std.mem.Allocator)! {
        _.moveToByte(allocator, _.editor.buffer.items.len)?;
    }

    /// Move the cursor to just before the next hard line break (such as `\n`).
    pub fn moveToHardLineEnd(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.hardLineEnd(&_.editor.layout_data, false));
    }

    /// Move the cursor to the end of the physical line.
    pub fn moveToLineEnd(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.lineEnd(&_.editor.layout_data, false));
    }

    /// Move up to the closest physical cluster boundary on the previous line, preserving the
    /// horizontal position for repeated movements.
    pub fn moveUp(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousLine(&_.editor.layout_data, false));
    }

    /// Move down to the closest physical cluster boundary on the next line, preserving the
    /// horizontal position for repeated movements.
    pub fn moveDown(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextLine(&_.editor.layout_data, false));
    }

    /// Move to the next cluster left in visual order.
    pub fn moveLeft(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousVisual(&_.editor.layout_data, false));
    }

    /// Move to the next cluster right in visual order.
    pub fn moveRight(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextVisual(&_.editor.layout_data, false));
    }

    /// Move to the next word boundary left.
    pub fn moveWordLeft(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousVisualWord(&_.editor.layout_data, false));
    }

    /// Move to the next word boundary right.
    pub fn moveWordRight(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextVisualWord(&_.editor.layout_data, false));
    }

    // --- MARK: Selection Movement & Pointer Interaction ---

    /// Select the whole buffer.
    pub fn selectAll(allocator: std.mem.Allocator)! {
        _.selectByteRange(allocator, 0, _.editor.buffer.items.len)?;
    }

    /// Collapse selection into caret.
    pub fn collapseSelection() {
        _.editor.setSelection(_.editor.selection.collapse());
    }

    /// Move the selection focus point to the start of the buffer.
    pub fn selectToTextStart(allocator: std.mem.Allocator)! {
        _.extendSelectionToByte(allocator, 0)?;
    }

    /// Move the selection focus point to just after the previous hard line break (such as `\n`).
    pub fn selectToHardLineStart(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.hardLineStart(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the start of the physical line.
    pub fn selectToLineStart(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.lineStart(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the end of the buffer.
    pub fn selectToTextEnd(allocator: std.mem.Allocator)! {
        _.extendSelectionToByte(allocator, _.editor.buffer.items.len)?;
    }

    /// Move the selection focus point to just before the next hard line break (such as `\n`).
    pub fn selectToHardLineEnd(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.hardLineEnd(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the end of the physical line.
    pub fn selectToLineEnd(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.lineEnd(&_.editor.layout_data, true));
    }

    /// Move the selection focus point up to the nearest cluster boundary on the previous line,
    /// preserving the horizontal position for repeated movements.
    pub fn selectUp(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousLine(&_.editor.layout_data, true));
    }

    /// Move the selection focus point down to the nearest cluster boundary on the next line,
    /// preserving the horizontal position for repeated movements.
    pub fn selectDown(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextLine(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the next cluster left in visual order.
    pub fn selectLeft(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousVisual(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the next cluster right in visual order.
    pub fn selectRight(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextVisual(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the next word boundary left.
    pub fn selectWordLeft(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.previousVisualWord(&_.editor.layout_data, true));
    }

    /// Move the selection focus point to the next word boundary right.
    pub fn selectWordRight(allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.nextVisualWord(&_.editor.layout_data, true));
    }

    /// Select the word at the point (double-click behavior).
    pub fn selectWordAtPoint(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(Selection.wordFromPoint(&_.editor.layout_data, x, y));
    }

    /// Select the physical line at the point (triple-click behavior).
    ///
    /// Note that this method determines line breaks for any reason, including due to word wrapping.
    /// To select the text between explicit newlines, use [`selectHardLineAtPoint`](Self.selectHardLineAtPoint).
    /// In most text editing cases, this is the preferred behaviour.
    pub fn selectLineAtPoint(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        const line = Selection.lineFromPoint(&_.editor.layout_data, x, y);
        _.editor.setSelection(line);
    }

    /// Select the "logical" line at the point.
    ///
    /// The logical line is defined by line break characters, such as `\n`, rather than due to soft-wrapping.
    pub fn selectHardLineAtPoint(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        const hard_line = Selection.hardLineFromPoint(&_.editor.layout_data, x, y);
        _.editor.setSelection(hard_line);
    }

    /// Move the selection focus point to the cluster boundary closest to point (drag-to-select).
    ///
    /// If the initial selection was created from a word or line, then the new
    /// selection will be extended at the same granularity.
    pub fn extendSelectionToPoint(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.extendToPoint(&_.editor.layout_data, x, y));
    }

    /// Move the selection focus point to the cluster boundary closest to point (shift-click).
    pub fn shiftClickExtension(allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(_.editor.selection.shiftClickExtension(&_.editor.layout_data, x, y));
    }

    /// Dispatch a pointer click event at `(x, y)` based on `click_count` and `shift_held`:
    /// - `click_count == 1` with `shift_held`: shift-click extension
    /// - `click_count == 1`: move caret to point
    /// - `click_count == 2`: select word at point
    /// - `click_count >= 3`: select physical line at point
    pub fn handlePointerClick(
        allocator: std.mem.Allocator,
        x: f32,
        y: f32,
        click_count: u8,
        shift_held: bool,
    )! {
        if (click_count <= 1) {
            if (shift_held) {
                _.shiftClickExtension(allocator, x, y)?;
            } else {
                _.moveToPoint(allocator, x, y)?;
            }
        } else if (click_count == 2) {
            _.selectWordAtPoint(allocator, x, y)?;
        } else {
            _.selectLineAtPoint(allocator, x, y)?;
        }
    }

    /// Move the selection focus point to a byte index.
    ///
    /// No-op if index is not a char boundary.
    pub fn extendSelectionToByte(allocator: std.mem.Allocator, index: usize)! {
        if (isCharBoundary(_.editor.buffer.items, index)) {
            _.refreshLayout(allocator)?;
            _.editor.setSelection(_.editor.selection.extend(_.editor.cursorAt(index)));
        }
    }

    /// Select a range of byte indices.
    ///
    /// No-op if either index is not a char boundary.
    pub fn selectByteRange(allocator: std.mem.Allocator, start: usize, end: usize)! {
        if (isCharBoundary(_.editor.buffer.items, start) && isCharBoundary(_.editor.buffer.items, end)) {
            _.refreshLayout(allocator)?;
            _.editor.setSelection(Selection.new(
                _.editor.cursorAt(start),
                _.editor.cursorAt(end),
            ));
        }
    }

    /// Replace the selection wholesale.
    ///
    /// This is a low-level escape hatch for selections computed externally, for example
    /// from a platform accessibility API. The selection is refreshed against the
    /// up-to-date layout, so it is safe to pass a selection that was computed against
    /// a stale layout.
    pub fn setSelection(allocator: std.mem.Allocator, selection: Selection)! {
        _.refreshLayout(allocator)?;
        _.editor.setSelection(selection.refresh(&_.editor.layout_data));
    }

    // --- MARK: Rendering & Internal Helpers ---

    /// Get the up-to-date layout for this driver.
    pub fn layout(allocator: std.mem.Allocator): !*const ClusterLayout {
        return _.editor.layout(allocator, _.font_cx, _.layout_cx);
    }

    /// Update the layout if needed.
    pub fn refreshLayout(allocator: std.mem.Allocator)! {
        _.editor.refreshLayout(allocator, _.font_cx, _.layout_cx)?;
    }

    /// Update the layout unconditionally.
    pub fn updateLayout(allocator: std.mem.Allocator)! {
        _.editor.updateLayout(allocator, _.font_cx, _.layout_cx)?;
    }
}
