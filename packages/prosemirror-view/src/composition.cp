const std = @import("std");
import { DOM_NONE, DomTree } from "./dom";
import { VIEW_DESC_NONE, ViewTree } from "./viewdesc";
import { BrowserInfo } from "./browser";

pub const COMPOSITION_GRACE_MS: u64 = 500;
pub const ANDROID_COMPOSE_TIMEOUT_MS: u64 = 100;
pub const SAFARI_COMPOSE_TIMEOUT_MS: u64 = 50;

pub const CompositionPhase = enum(u8) {
    idle = 0,
    started = 1,
    updating = 2,
    ending = 3,
};

pub const ProtectedNode = struct {
    pub domId: u32,
    pub descId: u32,
    pub startPos: usize,
    pub endPos: usize,
};

/// Tracks IME / CJK / dead-key composition state and protects the active
/// DOM text node from premature ViewDesc destruction during composition.
pub const CompositionController = struct {
    pub alloc: std.mem.Allocator,
    pub phase: CompositionPhase,
    pub compositionId: u32,
    pub startedAtMs: u64,
    pub endedAtMs: u64,
    pub scheduledEndAtMs: u64?,
    pub anchorNodeId: u32,
    pub anchorDescId: u32,
    pub anchorStartPos: usize,
    pub anchorEndPos: usize,
    pub buffer: std.ArrayListUnmanaged(u8),
    pub protectedNodes: std.ArrayListUnmanaged(ProtectedNode),
    pub pendingDomChanges: usize,
    pub totalSessions: usize,
    pub canceledSessions: usize,

    pub static fn init(alloc: std.mem.Allocator): CompositionController {
        return CompositionController{
            alloc: alloc,
            phase: .idle,
            compositionId: 0,
            startedAtMs: 0,
            endedAtMs: 0,
            scheduledEndAtMs: null,
            anchorNodeId: DOM_NONE,
            anchorDescId: VIEW_DESC_NONE,
            anchorStartPos: 0,
            anchorEndPos: 0,
            buffer: std.ArrayListUnmanaged(u8).empty,
            protectedNodes: std.ArrayListUnmanaged(ProtectedNode).empty,
            pendingDomChanges: 0,
            totalSessions: 0,
            canceledSessions: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.alloc);
        _.protectedNodes.deinit(_.alloc);
    }

    pub fn isComposing(): bool {
        return _.phase == .started || _.phase == .updating;
    }

    pub fn isEnding(): bool {
        return _.phase == .ending;
    }

    pub fn currentText(): []const u8 {
        return _.buffer.items;
    }

    pub fn begin(*_, dom: *const DomTree, vt: *const ViewTree, nodeId: u32, docPos: usize, nowMs: u64): !void {
        _.phase = .started;
        _.compositionId += 1;
        _.totalSessions += 1;
        _.startedAtMs = nowMs;
        _.scheduledEndAtMs = null;
        _.anchorNodeId = nodeId;
        _.anchorDescId = vt.findDescByDom(dom, nodeId);
        _.anchorStartPos = docPos;
        _.anchorEndPos = docPos;
        _.pendingDomChanges = 0;
        _.buffer.clearRetainingCapacity();
        _.protectedNodes.clearRetainingCapacity();

        if (nodeId != DOM_NONE) {
            try _.protectLocalNode(nodeId, _.anchorDescId, docPos, docPos);
        }
    }

    pub fn update(*_, preeditText: []const u8): !void {
        if (!_.isComposing()) return;
        _.phase = .updating;
        _.buffer.clearRetainingCapacity();
        try _.buffer.appendSlice(_.alloc, preeditText);
        _.anchorEndPos = _.anchorStartPos + preeditText.len;
        _.pendingDomChanges += 1;
        if (_.protectedNodes.items.len > 0) {
            _.protectedNodes.items[0].endPos = _.anchorEndPos;
        }
    }

    pub fn protectLocalNode(*_, domId: u32, descId: u32, startPos: usize, endPos: usize): !void {
        for (*pn of _.protectedNodes.items) {
            if (pn.domId == domId) {
                pn.startPos = @min(pn.startPos, startPos);
                pn.endPos = @max(pn.endPos, endPos);
                return;
            }
        }
        try _.protectedNodes.append(_.alloc, ProtectedNode{
            domId: domId,
            descId: descId,
            startPos: startPos,
            endPos: endPos,
        });
    }

    pub fn isNodeProtected(domId: u32): bool {
        if (_.phase == .idle) return false;
        for (pn of _.protectedNodes.items) {
            if (pn.domId == domId) return true;
        }
        return false;
    }

    pub fn scheduleComposeEnd(*_, nowMs: u64, browser: BrowserInfo) {
        if (_.phase == .idle) return;
        _.phase = .ending;
        const delay: u64 = if (browser.android)
            ANDROID_COMPOSE_TIMEOUT_MS
        else if (browser.safari)
            SAFARI_COMPOSE_TIMEOUT_MS
        else
            20;
        _.scheduledEndAtMs = nowMs + delay;
    }

    pub fn shouldFlushScheduledEnd(nowMs: u64): bool {
        if (_.phase != .ending) return false;
        if (due := _.scheduledEndAtMs) {
            return nowMs >= due;
        }
        return false;
    }

    pub fn finish(*_, finalText: []const u8, nowMs: u64): ![]u8 {
        if (finalText.len > 0) {
            _.buffer.clearRetainingCapacity();
            try _.buffer.appendSlice(_.alloc, finalText);
        }
        const committed = try unsafe { _.alloc.dupe(u8, _.buffer.items) };
        _.phase = .idle;
        _.endedAtMs = nowMs;
        _.scheduledEndAtMs = null;
        _.anchorNodeId = DOM_NONE;
        _.anchorDescId = VIEW_DESC_NONE;
        _.pendingDomChanges = 0;
        _.protectedNodes.clearRetainingCapacity();
        _.buffer.clearRetainingCapacity();
        return committed;
    }

    pub fn cancel(*_, nowMs: u64) {
        if (_.phase == .idle) return;
        _.canceledSessions += 1;
        _.phase = .idle;
        _.endedAtMs = nowMs;
        _.scheduledEndAtMs = null;
        _.anchorNodeId = DOM_NONE;
        _.anchorDescId = VIEW_DESC_NONE;
        _.pendingDomChanges = 0;
        _.protectedNodes.clearRetainingCapacity();
        _.buffer.clearRetainingCapacity();
    }

    pub fn recentlyEnded(nowMs: u64): bool {
        if (_.endedAtMs == 0 || nowMs < _.endedAtMs) return false;
        return (nowMs - _.endedAtMs) <= COMPOSITION_GRACE_MS;
    }

    pub fn markProtectedRangeDirty(vt: *ViewTree) {
        for (pn of _.protectedNodes.items) {
            if (pn.descId != VIEW_DESC_NONE) {
                vt.markDirty(pn.descId, pn.startPos, pn.endPos);
            }
        }
    }

    pub fn protectedCount(): usize {
        return _.protectedNodes.items.len;
    }
};
