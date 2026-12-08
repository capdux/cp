const std = @import("std");
import { EditorState } from "prosemirror-state";
import { DecorationSet } from "./decoration";
import { DOMEvent } from "./input";
import { EditorView } from "./editor_view";

pub const MAX_PLUGIN_VIEWS: usize = 32;

pub const PluginKeyDownFn = *const fn (*EditorView, *DOMEvent) bool;
pub const PluginTextInputFn = *const fn (*EditorView, usize, usize, []const u8) bool;
pub const PluginClickFn = *const fn (*EditorView, usize, *DOMEvent) bool;
pub const PluginPasteFn = *const fn (*EditorView, *DOMEvent, []const u8) bool;
pub const PluginDropFn = *const fn (*EditorView, *DOMEvent, []const u8, bool) bool;
pub const PluginScrollFn = *const fn (*EditorView) bool;
pub const PluginEditableFn = *const fn (*const EditorState) bool;
pub const PluginViewUpdateFn = *const fn (*EditorView, *const EditorState) void;
pub const PluginViewDestroyFn = *const fn () void;
pub const TransformTextFn = *const fn (std.mem.Allocator, []const u8) []u8;

pub const AttrPair = struct {
    pub name: []const u8,
    pub value: []const u8,
};

pub const PluginViewProps = struct {
    pub id: []const u8,
    pub priority: i32 = 0,
    pub classAttr: []const u8 = "",
    pub styleAttr: []const u8 = "",
    pub extraAttrName: []const u8 = "",
    pub extraAttrValue: []const u8 = "",
    pub editable: PluginEditableFn? = null,
    pub handleKeyDown: PluginKeyDownFn? = null,
    pub handleTextInput: PluginTextInputFn? = null,
    pub handleClick: PluginClickFn? = null,
    pub handleDoubleClick: PluginClickFn? = null,
    pub handleTripleClick: PluginClickFn? = null,
    pub handlePaste: PluginPasteFn? = null,
    pub handleDrop: PluginDropFn? = null,
    pub handleScrollToSelection: PluginScrollFn? = null,
    pub transformPastedText: TransformTextFn? = null,
    pub transformPastedHTML: TransformTextFn? = null,
    pub decorations: (*const DecorationSet)? = null,
};

pub const PluginViewLifecycle = struct {
    pub id: []const u8,
    pub update: PluginViewUpdateFn? = null,
    pub destroy: PluginViewDestroyFn? = null,
    pub updateCount: usize = 0,
    pub destroyed: bool = false,
};

pub const MergedDomAttributes = struct {
    pub classValue: []u8,
    pub styleValue: []u8,
    pub extraCount: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.classValue);
        alloc.free(_.styleValue);
    }
};

/// Manages ordered plugin view props & plugin view lifecycles, implementing
/// ProseMirror's `someProp` precedence chain (direct props first, then plugins).
pub const PluginViewManager = struct {
    pub alloc: std.mem.Allocator,
    pub propEntries: std.ArrayListUnmanaged(PluginViewProps),
    pub lifecycles: std.ArrayListUnmanaged(PluginViewLifecycle),
    pub dispatchHits: usize,

    pub static fn init(alloc: std.mem.Allocator): PluginViewManager {
        return PluginViewManager{
            alloc: alloc,
            propEntries: std.ArrayListUnmanaged(PluginViewProps).empty,
            lifecycles: std.ArrayListUnmanaged(PluginViewLifecycle).empty,
            dispatchHits: 0,
        };
    }

    pub fn deinit(*_) {
        _.destroyAllViews();
        _.propEntries.deinit(_.alloc);
        _.lifecycles.deinit(_.alloc);
    }

    pub fn addProps(*_, props: PluginViewProps): !void {
        try _.propEntries.append(_.alloc, props);
        // Keep sorted by descending priority
        let i = _.propEntries.items.len - 1;
        while (i > 0 && _.propEntries.items[i - 1].priority < _.propEntries.items[i].priority) : (i -= 1) {
            const tmp = _.propEntries.items[i - 1];
            _.propEntries.items[i - 1] = _.propEntries.items[i];
            _.propEntries.items[i] = tmp;
        }
    }

    pub fn removeProps(*_, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.propEntries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.propEntries.items[i].id, id)) {
                * = _.propEntries.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn addLifecycle(*_, lc: PluginViewLifecycle): !void {
        try _.lifecycles.append(_.alloc, lc);
    }

    pub fn updateAllViews(*_, view: *EditorView, prevState: *const EditorState) {
        for (*lc of _.lifecycles.items) {
            if (lc.destroyed) continue;
            lc.updateCount += 1;
            if (fnUp := lc.update) {
                fnUp(view, prevState);
            }
        }
    }

    pub fn destroyAllViews(*_) {
        for (*lc of _.lifecycles.items) {
            if (lc.destroyed) continue;
            lc.destroyed = true;
            if (fnDest := lc.destroy) {
                fnDest();
            }
        }
    }

    pub fn someEditable(state: *const EditorState, fallback: bool): bool {
        for (p of _.propEntries.items) {
            if (fnEd := p.editable) {
                return fnEd(state);
            }
        }
        return fallback;
    }

    pub fn someKeyDown(*_, view: *EditorView, ev: *DOMEvent): bool {
        for (p of _.propEntries.items) {
            if (fnKd := p.handleKeyDown) {
                if (fnKd(view, ev)) {
                    _.dispatchHits += 1;
                    return true;
                }
            }
        }
        return false;
    }

    pub fn someTextInput(*_, view: *EditorView, startPos: usize, to: usize, text: []const u8): bool {
        for (p of _.propEntries.items) {
            if (fnTi := p.handleTextInput) {
                if (fnTi(view, startPos, to, text)) {
                    _.dispatchHits += 1;
                    return true;
                }
            }
        }
        return false;
    }

    pub fn someClick(*_, view: *EditorView, pos: usize, ev: *DOMEvent, clickType: u8): bool {
        for (p of _.propEntries.items) {
            if (clickType == 3) {
                if (fnTc := p.handleTripleClick) {
                    if (fnTc(view, pos, ev)) {
                        _.dispatchHits += 1;
                        return true;
                    }
                }
            } else if (clickType == 2) {
                if (fnDc := p.handleDoubleClick) {
                    if (fnDc(view, pos, ev)) {
                        _.dispatchHits += 1;
                        return true;
                    }
                }
            } else {
                if (fnC := p.handleClick) {
                    if (fnC(view, pos, ev)) {
                        _.dispatchHits += 1;
                        return true;
                    }
                }
            }
        }
        return false;
    }

    pub fn somePaste(*_, view: *EditorView, ev: *DOMEvent, text: []const u8): bool {
        for (p of _.propEntries.items) {
            if (fnP := p.handlePaste) {
                if (fnP(view, ev, text)) {
                    _.dispatchHits += 1;
                    return true;
                }
            }
        }
        return false;
    }

    pub fn someDrop(*_, view: *EditorView, ev: *DOMEvent, text: []const u8, moved: bool): bool {
        for (p of _.propEntries.items) {
            if (fnD := p.handleDrop) {
                if (fnD(view, ev, text, moved)) {
                    _.dispatchHits += 1;
                    return true;
                }
            }
        }
        return false;
    }

    pub fn someScrollToSelection(*_, view: *EditorView): bool {
        for (p of _.propEntries.items) {
            if (fnS := p.handleScrollToSelection) {
                if (fnS(view)) {
                    _.dispatchHits += 1;
                    return true;
                }
            }
        }
        return false;
    }

    pub fn transformPastedText(alloc: std.mem.Allocator, initial: []const u8): ![]u8 {
        let cur = try alloc.dupe(u8, initial);
        for (p of _.propEntries.items) {
            if (tf := p.transformPastedText) {
                const next = tf(alloc, cur);
                alloc.free(cur);
                cur = next;
            }
        }
        return cur;
    }

    pub fn transformPastedHTML(alloc: std.mem.Allocator, initial: []const u8): ![]u8 {
        let cur = try alloc.dupe(u8, initial);
        for (p of _.propEntries.items) {
            if (tf := p.transformPastedHTML) {
                const next = tf(alloc, cur);
                alloc.free(cur);
                cur = next;
            }
        }
        return cur;
    }

    pub fn mergeAttributes(alloc: std.mem.Allocator, baseClass: []const u8): !MergedDomAttributes {
        let cls = std.ArrayListUnmanaged(u8).empty;
        errdefer cls.deinit(alloc);
        let style = std.ArrayListUnmanaged(u8).empty;
        errdefer style.deinit(alloc);
        let extras: usize = 0;

        if (baseClass.len > 0) {
            try cls.appendSlice(alloc, baseClass);
        }

        for (p of _.propEntries.items) {
            if (p.classAttr.len > 0) {
                if (cls.items.len > 0) try cls.append(alloc, ' ');
                try cls.appendSlice(alloc, p.classAttr);
            }
            if (p.styleAttr.len > 0) {
                if (style.items.len > 0) try style.appendSlice(alloc, "; ");
                try style.appendSlice(alloc, p.styleAttr);
            }
            if (p.extraAttrName.len > 0) {
                extras += 1;
            }
        }

        return MergedDomAttributes{
            classValue: try cls.toOwnedSlice(alloc),
            styleValue: try style.toOwnedSlice(alloc),
            extraCount: extras,
        };
    }

    pub fn combineDecorations(alloc: std.mem.Allocator, base: *const DecorationSet): !DecorationSet {
        let merged = try base.clone(alloc);
        errdefer merged.deinit();
        for (p of _.propEntries.items) {
            if (ds := p.decorations) {
                for (d of ds.local.items) {
                    try merged.local.append(alloc, d);
                }
            }
        }
        merged.sortLocal();
        return merged;
    }
};
