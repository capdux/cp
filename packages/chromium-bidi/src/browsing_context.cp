// packages/chromium-bidi/src/browsing_context.cp
// Pure-CP port of `src/bidiMapper/modules/context/`:
// BrowsingContextImpl, BrowsingContextStorage, BrowsingContextProcessor, Viewport, Print, Screenshot, Prompts.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { cmToInches } from "./utils_core.cp";

/// `browsingContext.ReadinessState` for `navigate` / `reload`.
pub enum ReadinessState {
    None = 0,
    Interactive = 1,
    Complete = 2,
}

pub fn parseReadinessState(raw: string): ReadinessState {
    if (eqIgnoreCase(raw, "none")) return ReadinessState.None;
    if (eqIgnoreCase(raw, "interactive")) return ReadinessState.Interactive;
    return ReadinessState.Complete;
}

/// `browsingContext.CreateType` (`tab` | `window`).
pub enum CreateContextType {
    Tab = 0,
    Window = 1,
}

/// `browsingContext.UserPromptType` (`alert` | `beforeunload` | `confirm` | `prompt`).
pub enum UserPromptType {
    Alert = 0,
    BeforeUnload = 1,
    Confirm = 2,
    Prompt = 3,
}

/// Viewport dimensions & DPR (`browsingContext.setViewport`).
pub struct BidiViewport {
    pub width: u32 = 800;
    pub height: u32 = 600;
    pub devicePixelRatio: f64 = 1.0;
}

/// Print PDF options (`browsingContext.print`), dimensions in centimeters per W3C BiDi spec.
pub struct PrintOptions {
    pub background: bool = false;
    pub marginTopCm: f64 = 1.0;
    pub marginBottomCm: f64 = 1.0;
    pub marginLeftCm: f64 = 1.0;
    pub marginRightCm: f64 = 1.0;
    pub landscape: bool = false;
    pub pageWidthCm: f64 = 21.59;
    pub pageHeightCm: f64 = 27.94;
    pub scale: f64 = 1.0;
    pub shrinkToFit: bool = true;
    pub pageRanges: string = "";

    pub fn validate(): BidiException? {
        if (_.scale < 0.1 || _.scale > 2.0) {
            return BidiException.invalidArgument("print scale must be between 0.1 and 2.0");
        }
        if (_.marginTopCm < 0.0 || _.marginBottomCm < 0.0 || _.marginLeftCm < 0.0 || _.marginRightCm < 0.0) {
            return BidiException.invalidArgument("print margins must be non-negative");
        }
        if (_.pageWidthCm <= 0.0 || _.pageHeightCm <= 0.0) {
            return BidiException.invalidArgument("print page dimensions must be positive");
        }
        return null;
    }

    pub fn paperWidthInches(): f64 {
        return cmToInches(_.pageWidthCm);
    }

    pub fn paperHeightInches(): f64 {
        return cmToInches(_.pageHeightCm);
    }
}

/// Screenshot capture clip rectangle (`browsingContext.captureScreenshot`).
pub struct ScreenshotClip {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub width: f64 = 0.0;
    pub height: f64 = 0.0;
    pub scale: f64 = 1.0;
}

/// Active JavaScript dialog / user prompt state.
pub struct ActiveUserPrompt {
    pub open: bool = false;
    pub promptType: UserPromptType = UserPromptType.Alert;
    pub message: string = "";
    pub defaultValue: string = "";
    pub accepted: bool = false;
    pub userText: string = "";
}

/// Single browsing context (top-level tab/window or child iframe) (`BrowsingContextImpl.js`).
pub struct BrowsingContextNode {
    pub id: string = "";
    pub parentId: string = ""; // "" if top-level
    pub userContextId: string = "default";
    pub clientWindowId: string = "window-1";
    pub originalOpener: string = "";
    pub url: string = "about:blank";
    pub targetId: string = "";
    pub sessionId: string = "";
    pub viewport: BidiViewport = BidiViewport{},
    pub prompt: ActiveUserPrompt = ActiveUserPrompt{},
    pub historyIndex: i32 = 0;
    pub historyLength: i32 = 1;
    pub closed: bool = false;

    pub fn isTopLevel(): bool {
        return _.parentId.len == 0;
    }
}

/// Tree storage & lookup for all active BrowsingContexts (`BrowsingContextStorage.js`).
pub struct BrowsingContextStorage {
    pub contexts: ManagedVec<BrowsingContextNode>;

    pub static fn init(): BrowsingContextStorage {
        return BrowsingContextStorage{ contexts: ManagedVec<BrowsingContextNode>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
    }

    pub fn addContext(*_, alloc: std.mem.Allocator, ctx: BrowsingContextNode): void! {
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (std.mem.eql(u8, _.contexts.items[i].id, ctx.id)) {
                _.contexts.items[i] = ctx;
                return;
            }
            i += 1;
        }
        if (_.contexts.capacity() == 0) _.contexts.alloc = alloc;
        try _.contexts.push(ctx);
    }

    pub fn findIndex(id: string): usize? {
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].closed && std.mem.eql(u8, _.contexts.items[i].id, id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn getContext(id: string): BrowsingContextNode? {
        if (idx := _.findIndex(id)) return _.contexts.items[idx];
        return null;
    }

    /// Walk up `parentId` links to find the top-level browsing context ID.
    pub fn getTopLevelId(id: string): string {
        let cur = id;
        let depth: usize = 0;
        while (depth < 64) {
            const node = _.getContext(cur) orelse return cur;
            if (node.parentId.len == 0) return node.id;
            cur = node.parentId;
            depth += 1;
        }
        return cur;
    }

    /// Collect direct children of `parentId` (or all top-level contexts if `parentId` is `""`).
    pub fn getChildren(alloc: std.mem.Allocator, parentId: string): ManagedVec<BrowsingContextNode>! {
        let out = ManagedVec<BrowsingContextNode>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            const c = _.contexts.items[i];
            if (!c.closed && std.mem.eql(u8, c.parentId, parentId)) {
                try out.push(c);
            }
            i += 1;
        }
        return out;
    }

    /// Close a browsing context and recursively close all of its descendant iframes.
    pub fn closeContext(*_, id: string): BidiException? {
        const idx = _.findIndex(id) orelse return BidiException.noSuchFrame("Browsing context not found");
        _.contexts.items[idx].closed = true;
        // Close any child contexts referencing this parent
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].closed && std.mem.eql(u8, _.contexts.items[i].parentId, id)) {
                * = _.closeContext(_.contexts.items[i].id);
            }
            i += 1;
        }
        return null;
    }

    /// Update viewport for a top-level context (`browsingContext.setViewport`).
    pub fn setViewport(*_, id: string, vp: BidiViewport): BidiException? {
        const idx = _.findIndex(id) orelse return BidiException.noSuchFrame("Browsing context not found");
        if (!_.contexts.items[idx].isTopLevel()) {
            return BidiException.invalidArgument("setViewport is only valid on top-level browsing contexts");
        }
        _.contexts.items[idx].viewport = vp;
        return null;
    }

    /// Traverse session history by `delta` (`browsingContext.traverseHistory`).
    pub fn traverseHistory(*_, id: string, delta: i32): BidiException? {
        const idx = _.findIndex(id) orelse return BidiException.noSuchFrame("Browsing context not found");
        const nextIdx = _.contexts.items[idx].historyIndex + delta;
        if (nextIdx < 0 || nextIdx >= _.contexts.items[idx].historyLength) {
            return BidiException{ errorCode: .NoSuchHistoryEntry, message: "History delta out of bounds" };
        }
        _.contexts.items[idx].historyIndex = nextIdx;
        return null;
    }

    /// Open a JS user prompt on a context.
    pub fn openUserPrompt(*_, id: string, pType: UserPromptType, message: string, defaultVal: string): bool {
        const idx = _.findIndex(id) orelse return false;
        _.contexts.items[idx].prompt = ActiveUserPrompt{
            open: true,
            promptType: pType,
            message: message,
            defaultValue: defaultVal,
        };
        return true;
    }

    /// Handle an open JS user prompt (`browsingContext.handleUserPrompt`).
    pub fn handleUserPrompt(*_, id: string, accept: bool, userText: string): BidiException? {
        const idx = _.findIndex(id) orelse return BidiException.noSuchFrame("Browsing context not found");
        if (!_.contexts.items[idx].prompt.open) {
            return BidiException{ errorCode: .NoSuchAlert, message: "No open user prompt" };
        }
        _.contexts.items[idx].prompt.open = false;
        _.contexts.items[idx].prompt.accepted = accept;
        _.contexts.items[idx].prompt.userText = userText;
        return null;
    }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].closed) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}
