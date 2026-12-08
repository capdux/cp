const std = @import("std");
import { DOM_NONE } from "./dom";
import { DOMSelectionRange } from "./selection";

pub const MutationKind = enum(u8) {
    childList = 0,
    characterData = 1,
    attributes = 2,
    selection = 3,
};

pub const MutationRecord = struct {
    pub kind: MutationKind,
    pub targetId: u32,
    pub addedCount: usize = 0,
    pub removedCount: usize = 0,
    pub attrName: []const u8 = "",
    pub oldValue: []const u8 = "",
};

pub const FlushSummary = struct {
    pub hadMutations: bool = false,
    pub hadSelectionChange: bool = false,
    pub addedNodes: bool = false,
    pub mutationCount: usize = 0,
    pub minTargetId: u32 = DOM_NONE,
    pub maxTargetId: u32 = 0,
};

pub const DOMObserver = struct {
    pub alloc: std.mem.Allocator,
    pub active: bool,
    pub observingSelection: bool,
    pub suppressingSelectionUpdates: bool,
    pub queue: std.ArrayListUnmanaged(MutationRecord),
    pub currentSelection: DOMSelectionRange?,
    pub flushCount: usize,
    pub flushSoonScheduled: bool,

    pub static fn init(alloc: std.mem.Allocator): DOMObserver {
        return DOMObserver{
            alloc: alloc,
            active: false,
            observingSelection: false,
            suppressingSelectionUpdates: false,
            queue: std.ArrayListUnmanaged(MutationRecord).empty,
            currentSelection: null,
            flushCount: 0,
            flushSoonScheduled: false,
        };
    }

    pub fn deinit(*_) {
        _.queue.deinit(_.alloc);
    }

    pub fn start(*_) {
        _.active = true;
        _.observingSelection = true;
    }

    pub fn stop(*_) {
        _.active = false;
        _.observingSelection = false;
    }

    pub fn connectSelection(*_) {
        _.observingSelection = true;
    }

    pub fn disconnectSelection(*_) {
        _.observingSelection = false;
    }

    pub fn suppressSelectionUpdates(*_, suppress: bool) {
        _.suppressingSelectionUpdates = suppress;
    }

    pub fn setCurSelection(*_, sel: DOMSelectionRange?) {
        _.currentSelection = sel;
    }

    pub fn registerMutation(*_, rec: MutationRecord): !void {
        if (!_.active) return;
        if (rec.kind == .selection && (!_.observingSelection || _.suppressingSelectionUpdates)) {
            return;
        }
        try _.queue.append(_.alloc, rec);
    }

    pub fn registerSelectionChange(*_, nextSel: DOMSelectionRange): !bool {
        if (!_.active || !_.observingSelection || _.suppressingSelectionUpdates) return false;
        if (cur := _.currentSelection) {
            if (cur.eq(nextSel)) return false;
        }
        _.currentSelection = nextSel;
        try _.queue.append(_.alloc, MutationRecord{
            kind: .selection,
            targetId: nextSel.focusNode,
        });
        return true;
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }

    pub fn flushSoon(*_) {
        _.flushSoonScheduled = true;
    }

    pub fn flush(*_): FlushSummary {
        _.flushSoonScheduled = false;
        let summary = FlushSummary{};
        if (_.queue.items.len == 0) return summary;

        _.flushCount += 1;
        for (rec of _.queue.items) {
            if (rec.kind == .selection) {
                summary.hadSelectionChange = true;
            } else {
                summary.hadMutations = true;
                summary.mutationCount += 1;
                if (rec.addedCount > 0) summary.addedNodes = true;
                if (rec.targetId != DOM_NONE) {
                    if (summary.minTargetId == DOM_NONE || rec.targetId < summary.minTargetId) {
                        summary.minTargetId = rec.targetId;
                    }
                    if (rec.targetId > summary.maxTargetId) {
                        summary.maxTargetId = rec.targetId;
                    }
                }
            }
        }
        _.queue.clearRetainingCapacity();
        return summary;
    }
};
