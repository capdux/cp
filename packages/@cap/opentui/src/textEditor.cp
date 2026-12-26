// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT)
// @cap/opentui — Safe Strict-RAII SyntaxStyle, TextBuffer, TextView, EditBuffer & EditorView
// Pure Safe Strict-RAII wrapper module.

import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { OtError, OtHandle, OtContext, OtBytes, checkStatus } from "./context.cp";
import { OwnedBytes } from "cap:col";

pub const EDIT_DELETE_FORWARD: u32 = sys.OT_EDIT_DELETE_FORWARD;
pub const EDIT_BACKSPACE: u32 = sys.OT_EDIT_BACKSPACE;
pub const EDIT_NEW_LINE: u32 = sys.OT_EDIT_NEW_LINE;
pub const EDIT_DELETE_LINE: u32 = sys.OT_EDIT_DELETE_LINE;
pub const EDIT_MOVE_LEFT: u32 = sys.OT_EDIT_MOVE_LEFT;
pub const EDIT_MOVE_RIGHT: u32 = sys.OT_EDIT_MOVE_RIGHT;
pub const EDIT_MOVE_UP: u32 = sys.OT_EDIT_MOVE_UP;
pub const EDIT_MOVE_DOWN: u32 = sys.OT_EDIT_MOVE_DOWN;
pub const EDIT_GOTO_LINE: u32 = sys.OT_EDIT_GOTO_LINE;
pub const EDIT_CLEAR: u32 = sys.OT_EDIT_CLEAR;
pub const EDIT_CLEAR_HISTORY: u32 = sys.OT_EDIT_CLEAR_HISTORY;

pub const EDIT_POSITION_CURSOR: u32 = sys.OT_EDIT_POSITION_CURSOR;
pub const EDIT_POSITION_END: u32 = sys.OT_EDIT_POSITION_END;
pub const EDITOR_POSITION_CURSOR: u32 = sys.OT_EDITOR_POSITION_CURSOR;

pub const TEXT_VIEW_WRAP_WIDTH: u32 = sys.OT_TEXT_VIEW_WRAP_WIDTH;
pub const TEXT_VIEW_WRAP_MODE: u32 = sys.OT_TEXT_VIEW_WRAP_MODE;
pub const TEXT_VIEW_TRUNCATE: u32 = sys.OT_TEXT_VIEW_TRUNCATE;

pub type OtTextBufferInfo = sys.ot_text_buffer_info;
pub type OtEditBufferInfo = sys.ot_edit_buffer_info;
pub type OtEditPosition = sys.ot_edit_position;
pub type OtEditorViewport = sys.ot_editor_viewport;
pub type OtEditorViewInfo = sys.ot_editor_view_info;
pub type OtEditorPosition = sys.ot_editor_position;
pub type OtEditorMeasure = sys.ot_editor_measure;

/// Safe RAII wrapper over a Context-owned syntax highlight style table (`ot_syntax_style_*`).
pub struct OtSyntaxStyle {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext): OtSyntaxStyle ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let h: OtHandle = .{};
        checkStatus(bridge.syntaxStyleCreate(context.raw, &h))?;
        return OtSyntaxStyle{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn register(
        *_,
        name: []const u8,
        fg: ([4]u16)?,
        bg: ([4]u16)?,
        attributes: u32?
    ): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let flags: u32 = 0;
        let fg_words: [4]u16 = [0; 4];
        let bg_words: [4]u16 = [0; 4];
        let attrs: u32 = 0;
        if (f := fg) {
            flags |= sys.OT_EDITOR_STYLE_FOREGROUND;
            fg_words = f;
        }
        if (b := bg) {
            flags |= sys.OT_EDITOR_STYLE_BACKGROUND;
            bg_words = b;
        }
        if (a := attributes) {
            flags |= sys.OT_EDITOR_STYLE_ATTRIBUTES;
            attrs = a;
        }
        let ed_style: sys.ot_editor_style = .{
            struct_size: @sizeOf(sys.ot_editor_style) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            flags: flags,
            attributes: attrs,
            foreground: fg_words,
            background: bg_words,
        };
        let out_id: u32 = 0;
        checkStatus(bridge.syntaxStyleRegister(_.context_raw, _.handle, name, ed_style, &out_id))?;
        return out_id;
    }

    pub fn resolve(name: []const u8): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out_id: u32 = 0;
        checkStatus(bridge.syntaxStyleResolve(_.context_raw, _.handle, name, &out_id))?;
        return out_id;
    }

    pub fn count(): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let n: u32 = 0;
        checkStatus(bridge.syntaxStyleGetCount(_.context_raw, _.handle, &n))?;
        return n;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.syntaxStyleDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over a Context-owned shared text buffer (`ot_text_buffer_*`).
pub struct OtTextBuffer {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, width_method: u32, flags: u32): OtTextBuffer ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let opts: sys.ot_edit_buffer_options = .{
            struct_size: @sizeOf(sys.ot_edit_buffer_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            width_method: width_method,
            flags: flags,
        };
        let h: OtHandle = .{};
        checkStatus(bridge.textBufferCreate(context.raw, opts, &h))?;
        return OtTextBuffer{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn setText(*_, text: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferSetText(_.context_raw, _.handle, text))?;
    }

    pub fn append(*_, text: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferAppend(_.context_raw, _.handle, text))?;
    }

    pub fn clear(*_, reset: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferClear(_.context_raw, _.handle, if (reset) 1 else 0))?;
    }

    pub fn setSyntaxStyle(*_, style_handle: OtHandle?): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferSetSyntaxStyle(_.context_raw, _.handle, style_handle))?;
    }

    pub fn info(): OtTextBufferInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtTextBufferInfo = .{
            struct_size: @sizeOf(OtTextBufferInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.textBufferGetInfo(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn getText(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.textBufferGetText(_.context_raw, _.handle, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.textBufferGetText(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn getRange(alloc: std.mem.Allocator, start: u32, end: u32): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.textBufferGetRange(_.context_raw, _.handle, start, end, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.textBufferGetRange(_.context_raw, _.handle, start, end, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn setTabWidth(*_, width: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferSetTabWidth(_.context_raw, _.handle, width))?;
    }

    pub fn addLineHighlight(*_, line: u32, start: u32, end: u32, style_id: u32, priority: u32, hl_ref: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let hl: sys.ot_edit_highlight = .{
            start: start,
            end: end,
            style_id: style_id,
            priority: priority,
            hl_ref: hl_ref,
        };
        checkStatus(bridge.textBufferHighlight(_.context_raw, _.handle, sys.OT_EDIT_HIGHLIGHT_ADD_LINE, line, hl))?;
    }

    pub fn clearHighlights(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textBufferHighlight(_.context_raw, _.handle, sys.OT_EDIT_HIGHLIGHT_CLEAR_ALL, 0, null))?;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.textBufferDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over a TextBuffer viewport (`ot_text_buffer_view_*`).
pub struct OtTextView {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, buffer: OtTextBuffer): OtTextView ! OtError {
        if (!context.isAlive() || !buffer.alive) return OtError.NotAlive;
        let h: OtHandle = .{};
        checkStatus(bridge.textViewCreate(context.raw, buffer.handle, &h))?;
        return OtTextView{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn setViewport(*_, x: u32, y: u32, width: u32, height: u32, size_only: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let vp: OtEditorViewport = .{
            struct_size: @sizeOf(OtEditorViewport) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            x: x,
            y: y,
            width: width,
            height: height,
        };
        checkStatus(bridge.textViewSetViewport(_.context_raw, _.handle, vp, if (size_only) 1 else 0))?;
    }

    pub fn command(*_, cmd: u32, argument: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.textViewCommand(_.context_raw, _.handle, cmd, argument))?;
    }

    pub fn info(): OtEditorViewInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditorViewInfo = .{
            struct_size: @sizeOf(OtEditorViewInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.textViewGetInfo(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn measure(width: u32, height: u32): OtEditorMeasure ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditorMeasure = .{
            struct_size: @sizeOf(OtEditorMeasure) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.textViewMeasure(_.context_raw, _.handle, width, height, &out))?;
        return out;
    }

    pub fn getSelectedText(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.textViewGetSelectedText(_.context_raw, _.handle, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.textViewGetSelectedText(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.textViewDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over a Context-owned editable rope text buffer (`ot_edit_buffer_*`).
pub struct OtEditBuffer {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, width_method: u32, flags: u32): OtEditBuffer ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let opts: sys.ot_edit_buffer_options = .{
            struct_size: @sizeOf(sys.ot_edit_buffer_options) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            width_method: width_method,
            flags: flags,
        };
        let h: OtHandle = .{};
        checkStatus(bridge.editBufferCreate(context.raw, opts, &h))?;
        return OtEditBuffer{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn setSyntaxStyle(*_, style_handle: OtHandle?): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferSetSyntaxStyle(_.context_raw, _.handle, style_handle))?;
    }

    pub fn setText(*_, text: []const u8, preserve_history: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferSetText(_.context_raw, _.handle, text, if (preserve_history) 1 else 0))?;
    }

    pub fn insertText(*_, text: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferInsertText(_.context_raw, _.handle, text))?;
    }

    pub fn deleteRange(*_, start_row: u32, start_col: u32, end_row: u32, end_col: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferDeleteRange(_.context_raw, _.handle, start_row, start_col, end_row, end_col))?;
    }

    pub fn setCursor(*_, row: u32, col: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferSetCursor(_.context_raw, _.handle, row, col))?;
    }

    pub fn getText(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.editBufferGetText(_.context_raw, _.handle, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.editBufferGetText(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn getRange(
        alloc: std.mem.Allocator,
        by_coords: bool,
        start_row: u32,
        start_col: u32,
        end_row: u32,
        end_col: u32
    ): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        const bc: u32 = if (by_coords) 1 else 0;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.editBufferGetRange(_.context_raw, _.handle, bc, start_row, start_col, end_row, end_col, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.editBufferGetRange(_.context_raw, _.handle, bc, start_row, start_col, end_row, end_col, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn info(): OtEditBufferInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditBufferInfo = .{
            struct_size: @sizeOf(OtEditBufferInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editBufferGetInfo(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn setTabWidth(*_, width: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferSetTabWidth(_.context_raw, _.handle, width))?;
    }

    pub fn command(*_, cmd: u32, argument: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editBufferCommand(_.context_raw, _.handle, cmd, argument))?;
    }

    pub fn undo(*_, alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out = OwnedBytes.init(alloc);
        out.reserve(64) catch return OtError.OutOfMemory;
        let count: u32 = 0;
        checkStatus(bridge.editBufferHistory(_.context_raw, _.handle, 0, out.buf[0..64], &count))?;
        out.len = count as usize;
        out.items = out.buf[0..out.len];
        return OtBytes{ inner: move out };
    }

    pub fn redo(*_, alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out = OwnedBytes.init(alloc);
        out.reserve(64) catch return OtError.OutOfMemory;
        let count: u32 = 0;
        checkStatus(bridge.editBufferHistory(_.context_raw, _.handle, 1, out.buf[0..64], &count))?;
        out.len = count as usize;
        out.items = out.buf[0..out.len];
        return OtBytes{ inner: move out };
    }

    pub fn getPosition(query: u32, a: u32, b: u32): OtEditPosition ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let pos: OtEditPosition = .{
            struct_size: @sizeOf(OtEditPosition) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editBufferGetPosition(_.context_raw, _.handle, query, a, b, &pos))?;
        return pos;
    }

    pub fn measureText(text: []const u8): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let width: u32 = 0;
        checkStatus(bridge.editBufferMeasureText(_.context_raw, _.handle, text, &width))?;
        return width;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.editBufferDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Safe RAII wrapper over an EditBuffer viewport (`ot_editor_view_*`).
pub struct OtEditorView {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub alive: bool = false;

    pub static fn create(context: OtContext, edit_buffer: OtEditBuffer, width: u32, height: u32): OtEditorView ! OtError {
        if (!context.isAlive() || !edit_buffer.alive) return OtError.NotAlive;
        let h: OtHandle = .{};
        checkStatus(bridge.editorViewCreate(context.raw, edit_buffer.handle, width, height, &h))?;
        return OtEditorView{ context_raw: context.raw, handle: h, alive: true };
    }

    pub fn setViewport(*_, x: u32, y: u32, width: u32, height: u32, size_only: bool, move_cursor: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let vp: OtEditorViewport = .{
            struct_size: @sizeOf(OtEditorViewport) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            x: x,
            y: y,
            width: width,
            height: height,
        };
        checkStatus(bridge.editorViewSetViewport(_.context_raw, _.handle, vp, if (size_only) 1 else 0, if (move_cursor) 1 else 0))?;
    }

    pub fn getViewport(): OtEditorViewport ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let vp: OtEditorViewport = .{
            struct_size: @sizeOf(OtEditorViewport) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editorViewGetViewport(_.context_raw, _.handle, &vp))?;
        return vp;
    }

    pub fn setScrollMargin(*_, margin: f32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editorViewSetScrollMargin(_.context_raw, _.handle, margin))?;
    }

    pub fn command(*_, cmd: u32, argument: u32): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.editorViewCommand(_.context_raw, _.handle, cmd, argument))?;
    }

    pub fn replaceSelection(*_, text: []const u8): u32 ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let steps: u32 = 0;
        checkStatus(bridge.editorViewReplaceSelection(_.context_raw, _.handle, text, &steps))?;
        return steps;
    }

    pub fn info(follow_cursor: bool): OtEditorViewInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditorViewInfo = .{
            struct_size: @sizeOf(OtEditorViewInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editorViewGetInfo(_.context_raw, _.handle, if (follow_cursor) 1 else 0, &out))?;
        return out;
    }

    pub fn getSelection(): OtEditorViewInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditorViewInfo = .{
            struct_size: @sizeOf(OtEditorViewInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editorViewGetSelection(_.context_raw, _.handle, &out))?;
        return out;
    }

    pub fn getSelectedText(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.editorViewGetSelectedText(_.context_raw, _.handle, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.editorViewGetSelectedText(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn getPosition(query: u32): OtEditorPosition ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let pos: OtEditorPosition = .{
            struct_size: @sizeOf(OtEditorPosition) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editorViewGetPosition(_.context_raw, _.handle, query, &pos))?;
        return pos;
    }

    pub fn measure(width: u32, height: u32): OtEditorMeasure ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtEditorMeasure = .{
            struct_size: @sizeOf(OtEditorMeasure) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.editorViewMeasure(_.context_raw, _.handle, width, height, &out))?;
        return out;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.editorViewDestroy(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}
