const std = @import("std");
import { ManagedVec } from "cap:col";

import { defaultFilter } from "./command_score";
import {
    CommandFilterFn,
    OnValueChangeFn,
    OnSelectFn,
    KeyEvent,
    CommandOptions,
    ItemOptions,
    GroupOptions,
    LoadingProps,
    InputSnapshot,
    ListSnapshot,
    DialogState,
    normalizeValueAlloc,
} from "./types";
import { CommandStore } from "./store";

pub const RegisteredItem = struct {
    pub id: []u8,
    pub value: []u8,
    pub groupId: ([]u8)?,
    pub keywords: std.ArrayListUnmanaged([]u8),
    pub disabled: bool,
    pub forceMount: bool,
    pub onSelect: OnSelectFn?,
    pub mountOrder: usize,
    pub selectCount: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.id); }
        unsafe { alloc.free(_.value); }
        if (gid := _.groupId) unsafe { alloc.free(gid); }
        for (kw of _.keywords.items) {
            unsafe { alloc.free(kw); }
        }
        _.keywords.deinit(alloc);
    }
};

pub const RegisteredGroup = struct {
    pub id: []u8,
    pub heading: []u8,
    pub value: []u8,
    pub forceMount: bool,
    pub mountOrder: usize,
    pub maxScore: f64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.id); }
        unsafe { alloc.free(_.heading); }
        unsafe { alloc.free(_.value); }
    }
};

pub const Command = struct {
    pub alloc: std.mem.Allocator,
    pub label: []const u8,
    pub shouldFilter: bool,
    pub filterFn: CommandFilterFn?,
    pub controlledValue: ([]u8)?,
    pub onValueChange: OnValueChangeFn?,
    pub loop: bool,
    pub disablePointerSelection: bool,
    pub vimBindings: bool,

    pub listId: []const u8,
    pub labelId: []const u8,
    pub inputId: []const u8,

    pub store: CommandStore,
    pub items: std.ArrayListUnmanaged(RegisteredItem),
    pub groups: std.ArrayListUnmanaged(RegisteredGroup),
    pub nextMountOrder: usize,
    pub lastSelectedEventValue: ([]u8)?,
    pub selectEventCount: usize,
    pub dialog: DialogState,

    pub static fn init(alloc: std.mem.Allocator, opts: CommandOptions): !Command {
        const initRaw = opts.controlledValue ?? opts.defaultValue;
        const initNorm = try normalizeValueAlloc(alloc, initRaw);
        defer { unsafe { alloc.free(initNorm); } }

        let controlledDup: ([]u8)? = null;
        if (cv := opts.controlledValue) {
            controlledDup = try unsafe { alloc.dupe(u8, std.mem.trim(u8, cv, " \t\n\r")) };
        }

        const store = try CommandStore.init(alloc, initNorm);
        return Command{
            alloc: alloc,
            label: opts.label,
            shouldFilter: opts.shouldFilter,
            filterFn: opts.filter,
            controlledValue: controlledDup,
            onValueChange: opts.onValueChange,
            loop: opts.loop,
            disablePointerSelection: opts.disablePointerSelection,
            vimBindings: opts.vimBindings,
            listId: "cmdk-list",
            labelId: "cmdk-label",
            inputId: "cmdk-input",
            store: store,
            items: std.ArrayListUnmanaged(RegisteredItem).empty,
            groups: std.ArrayListUnmanaged(RegisteredGroup).empty,
            nextMountOrder: 0,
            lastSelectedEventValue: null,
            selectEventCount: 0,
            dialog: DialogState{ label: opts.label },
        };
    }

    pub fn deinit(*_) {
        if (cv := _.controlledValue) unsafe { _.alloc.free(cv); }
        if (lv := _.lastSelectedEventValue) unsafe { _.alloc.free(lv); }
        for (*item of _.items.items) {
            item.deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
        for (*grp of _.groups.items) {
            grp.deinit(_.alloc);
        }
        _.groups.deinit(_.alloc);
        _.store.deinit();
    }

    pub fn registerGroup(*_, opts: GroupOptions): !void {
        for (g of _.groups.items) {
            if (std.mem.eql(u8, g.id, opts.id)) return;
        }
        const rawVal = if (opts.value.len > 0) opts.value else opts.heading;
        const idDup = try unsafe { _.alloc.dupe(u8, opts.id) };
        const headingDup = try unsafe { _.alloc.dupe(u8, opts.heading) };
        const valDup = try normalizeValueAlloc(_.alloc, rawVal);
        const order = _.nextMountOrder;
        _.nextMountOrder += 1;
        try _.groups.append(_.alloc, RegisteredGroup{
            id: idDup,
            heading: headingDup,
            value: valDup,
            forceMount: opts.forceMount,
            mountOrder: order,
            maxScore: 0.0,
        });
    }

    pub fn unregisterGroup(*_, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.groups.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.groups.items[i].id, id)) {
                _.groups.items[i].deinit(_.alloc);
                * = _.groups.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn registerItem(*_, opts: ItemOptions): !void {
        const idDup = try unsafe { _.alloc.dupe(u8, opts.id) };
        const valDup = try normalizeValueAlloc(_.alloc, opts.value);
        let groupDup: ([]u8)? = null;
        if (gid := opts.groupId) {
            groupDup = try unsafe { _.alloc.dupe(u8, gid) };
        }
        let kws = ManagedVec<[]u8>.init(_.alloc);
        for (kw of opts.keywords) {
            try kws.push(try unsafe { _.alloc.dupe(u8, kw) });
        }

        let effectiveForceMount = opts.forceMount;
        if (!effectiveForceMount) {
            if (gid := opts.groupId) {
                for (g of _.groups.items) {
                    if (std.mem.eql(u8, g.id, gid) && g.forceMount) {
                        effectiveForceMount = true;
                        break;
                    }
                }
            }
        }

        const order = _.nextMountOrder;
        _.nextMountOrder += 1;
        try _.items.append(_.alloc, RegisteredItem{
            id: idDup,
            value: valDup,
            groupId: groupDup,
            keywords: kws,
            disabled: opts.disabled,
            forceMount: effectiveForceMount,
            onSelect: opts.onSelect,
            mountOrder: order,
            selectCount: 0,
        });

        try _.filterItems();
        _.sort();
        if (_.store.value.len == 0) {
            try _.selectFirstItem();
        } else {
            try _.syncSelectedItemId();
        }
        _.store.emit();
    }

    pub fn unregisterItem(*_, id: []const u8): !bool {
        let idxOpt: usize? = null;
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].id, id)) {
                idxOpt = i;
                break;
            }
        }
        if (idxOpt == null) return false;
        const idx = idxOpt.?;
        const wasSelected = if (sid := _.store.selectedItemId) std.mem.eql(u8, sid, id) else false;

        _.items.items[idx].deinit(_.alloc);
        * = _.items.orderedRemove(idx);
        _.store.filtered.removeItemScore(_.alloc, id);

        try _.filterItems();
        if (wasSelected) {
            try _.selectFirstItem();
        }
        _.store.emit();
        return true;
    }

    pub fn updateItemValue(*_, id: []const u8, newValue: []const u8, keywords: []const []const u8): !bool {
        for (*item of _.items.items) {
            if (std.mem.eql(u8, item.id, id)) {
                const norm = try normalizeValueAlloc(_.alloc, newValue);
                if (std.mem.eql(u8, item.value, norm)) {
                    unsafe { _.alloc.free(norm); }
                    return false;
                }
                unsafe { _.alloc.free(item.value); }
                item.value = norm;
                for (kw of item.keywords.items) unsafe { _.alloc.free(kw); }
                item.keywords.clearRetainingCapacity();
                for (kw of keywords) {
                    try item.keywords.append(_.alloc, try unsafe { _.alloc.dupe(u8, kw) });
                }
                const s = _.scoreItem(item.value, item.keywords.items);
                try _.store.filtered.setItemScore(_.alloc, item.id, s);
                _.sort();
                _.store.emit();
                return true;
            }
        }
        return false;
    }

    pub fn scoreItem(value: []const u8, keywords: []const []u8): f64 {
        if (value.len == 0) return 0.0;
        let kwSlices: [32][]const u8 = undefined;
        const n = @min(keywords.len, 32);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            kwSlices[i] = keywords[i];
        }
        const f = _.filterFn ?? defaultFilter;
        return f(_.alloc, value, _.store.search, kwSlices[0..n]);
    }

    pub fn filterItems(*_): !void {
        if (_.store.search.len == 0 || !_.shouldFilter) {
            _.store.filtered.count = _.items.items.len;
            _.store.filtered.clearGroups(_.alloc);
            for (g of _.groups.items) {
                try _.store.filtered.addGroup(_.alloc, g.id);
            }
            return;
        }

        _.store.filtered.clearGroups(_.alloc);
        let itemCount: usize = 0;

        for (item of _.items.items) {
            const rank = _.scoreItem(item.value, item.keywords.items);
            try _.store.filtered.setItemScore(_.alloc, item.id, rank);
            if (rank > 0.0) {
                itemCount += 1;
            }
        }

        for (*grp of _.groups.items) {
            let maxS: f64 = 0.0;
            let hasVisible = false;
            for (item of _.items.items) {
                if (gid := item.groupId) {
                    if (std.mem.eql(u8, gid, grp.id)) {
                        const sc = _.store.filtered.getItemScore(item.id);
                        if (sc > 0.0) {
                            hasVisible = true;
                            if (sc > maxS) maxS = sc;
                        }
                    }
                }
            }
            grp.maxScore = maxS;
            if (hasVisible) {
                try _.store.filtered.addGroup(_.alloc, grp.id);
            }
        }

        _.store.filtered.count = itemCount;
    }

    pub fn sort(*_) {
        if (_.store.search.len == 0 || !_.shouldFilter) {
            // Restore mount order when search is cleared
            let i: usize = 1;
            while (i < _.items.items.len) : (i += 1) {
                const key = _.items.items[i];
                let j = i;
                while (j > 0 && _.items.items[j - 1].mountOrder > key.mountOrder) : (j -= 1) {
                    _.items.items[j] = _.items.items[j - 1];
                }
                _.items.items[j] = key;
            }
            let gi: usize = 1;
            while (gi < _.groups.items.len) : (gi += 1) {
                const gkey = _.groups.items[gi];
                let gj = gi;
                while (gj > 0 && _.groups.items[gj - 1].mountOrder > gkey.mountOrder) : (gj -= 1) {
                    _.groups.items[gj] = _.groups.items[gj - 1];
                }
                _.groups.items[gj] = gkey;
            }
            return;
        }

        // Sort groups by highest item score descending
        let gi: usize = 1;
        while (gi < _.groups.items.len) : (gi += 1) {
            const gkey = _.groups.items[gi];
            let gj = gi;
            while (gj > 0 && _.groups.items[gj - 1].maxScore < gkey.maxScore) : (gj -= 1) {
                _.groups.items[gj] = _.groups.items[gj - 1];
            }
            _.groups.items[gj] = gkey;
        }

        // Sort items: non-grouped items first by score desc, then grouped items ordered by group rank & score desc
        let i: usize = 1;
        while (i < _.items.items.len) : (i += 1) {
            const key = _.items.items[i];
            const keyScore = _.store.filtered.getItemScore(key.id);
            const keyGroupRank = _.groupRankOf(key.groupId);
            let j = i;
            while (j > 0) : (j -= 1) {
                const prev = _.items.items[j - 1];
                const prevScore = _.store.filtered.getItemScore(prev.id);
                const prevGroupRank = _.groupRankOf(prev.groupId);
                const shouldSwap = if (prevGroupRank != keyGroupRank) (prevGroupRank > keyGroupRank) else (prevScore < keyScore);
                if (!shouldSwap) break;
                _.items.items[j] = prev;
            }
            _.items.items[j] = key;
        }
    }

    fn groupRankOf(groupId: ([]u8)?): usize {
        if (gid := groupId) {
            let idx: usize = 0;
            while (idx < _.groups.items.len) : (idx += 1) {
                if (std.mem.eql(u8, _.groups.items[idx].id, gid)) return idx + 1;
            }
            return _.groups.items.len + 1;
        }
        return 0;
    }

    pub fn isItemRendered(id: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.id, id)) {
                if (item.forceMount || !_.shouldFilter || _.store.search.len == 0) return true;
                return _.store.filtered.getItemScore(id) > 0.0;
            }
        }
        return false;
    }

    pub fn isItemSelected(id: []const u8): bool {
        if (_.store.value.len == 0) return false;
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.id, id)) {
                return std.mem.eql(u8, _.store.value, item.value);
            }
        }
        return false;
    }

    pub fn isGroupRendered(groupId: []const u8): bool {
        for (grp of _.groups.items) {
            if (std.mem.eql(u8, grp.id, groupId)) {
                if (grp.forceMount || !_.shouldFilter || _.store.search.len == 0) return true;
                return _.store.filtered.hasGroup(groupId);
            }
        }
        return false;
    }

    pub fn isEmptyRendered(): bool {
        return _.store.filtered.count == 0;
    }

    pub fn isSeparatorRendered(alwaysRender: bool): bool {
        if (alwaysRender) return true;
        return _.store.search.len == 0;
    }

    pub fn setSearch(*_, query: []const u8): !void {
        const changed = try _.store.setSearchRaw(query);
        if (!changed) return;
        try _.filterItems();
        _.sort();
        try _.selectFirstItem();
        _.store.emit();
    }

    pub fn setValue(*_, nextValue: []const u8, skipScroll: bool): !void {
        const norm = try normalizeValueAlloc(_.alloc, nextValue);
        defer { unsafe { _.alloc.free(norm); } }

        if (!skipScroll) {
            _.store.scrollCount += 1;
        }

        if (_.controlledValue != null) {
            if (cb := _.onValueChange) {
                cb(norm);
            }
            return;
        }

        const changed = try _.store.setValueRaw(norm);
        if (!changed) return;
        try _.syncSelectedItemId();
        if (cb := _.onValueChange) {
            cb(_.store.value);
        }
        _.store.emit();
    }

    pub fn setControlledValue(*_, nextValue: []const u8): !void {
        const trimmed = std.mem.trim(u8, nextValue, " \t\n\r");
        if (old := _.controlledValue) unsafe { _.alloc.free(old); }
        _.controlledValue = try unsafe { _.alloc.dupe(u8, trimmed) };
        * = try _.store.setValueRaw(trimmed);
        try _.syncSelectedItemId();
        _.store.emit();
    }

    fn syncSelectedItemId(*_): !void {
        for (item of _.items.items) {
            if (_.isItemRendered(item.id) && std.mem.eql(u8, item.value, _.store.value)) {
                try _.store.setSelectedItemId(item.id);
                return;
            }
        }
        try _.store.setSelectedItemId(null);
    }

    pub fn validItemIndices(outBuf: []usize): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            const item = _.items.items[i];
            if (!item.disabled && _.isItemRendered(item.id)) {
                if (count < outBuf.len) {
                    outBuf[count] = i;
                    count += 1;
                }
            }
        }
        return count;
    }

    pub fn selectFirstItem(*_): !void {
        let buf: [256]usize = undefined;
        const n = _.validItemIndices(&buf);
        if (n > 0) {
            const firstVal = try unsafe { _.alloc.dupe(u8, _.items.items[buf[0]].value) };
            defer { unsafe { _.alloc.free(firstVal); } }
            try _.setValue(firstVal, false);
        } else {
            try _.setValue("", false);
        }
    }

    pub fn updateSelectedToIndex(*_, idx: usize): !void {
        let buf: [256]usize = undefined;
        const n = _.validItemIndices(&buf);
        if (idx < n) {
            const val = try unsafe { _.alloc.dupe(u8, _.items.items[buf[idx]].value) };
            defer { unsafe { _.alloc.free(val); } }
            try _.setValue(val, false);
        }
    }

    pub fn updateSelectedByItem(*_, change: i32): !void {
        let buf: [256]usize = undefined;
        const n = _.validItemIndices(&buf);
        if (n == 0) return;

        let curPos: isize = -1;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[buf[i]].value, _.store.value)) {
                curPos = @as(isize, @intCast(i));
                break;
            }
        }

        let target = curPos + @as(isize, change);
        if (_.loop) {
            if (target < 0) {
                target = @as(isize, @intCast(n - 1));
            } else if (target >= @as(isize, @intCast(n))) {
                target = 0;
            }
        }
        if (target >= 0 && target < @as(isize, @intCast(n))) {
            const val = try unsafe { _.alloc.dupe(u8, _.items.items[buf[@as(usize, @intCast(target))]].value) };
            defer { unsafe { _.alloc.free(val); } }
            try _.setValue(val, false);
        }
    }

    pub fn updateSelectedByGroup(*_, change: i32): !void {
        let currentGroupIdx: isize = -1;
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.value, _.store.value)) {
                if (gid := item.groupId) {
                    let gi: usize = 0;
                    while (gi < _.groups.items.len) : (gi += 1) {
                        if (std.mem.eql(u8, _.groups.items[gi].id, gid)) {
                            currentGroupIdx = @as(isize, @intCast(gi));
                            break;
                        }
                    }
                }
                break;
            }
        }

        if (currentGroupIdx >= 0) {
            let nextGroupIdx = currentGroupIdx + @as(isize, change);
            while (nextGroupIdx >= 0 && nextGroupIdx < @as(isize, @intCast(_.groups.items.len))) : (nextGroupIdx += @as(isize, change)) {
                const targetGroupId = _.groups.items[@as(usize, @intCast(nextGroupIdx))].id;
                for (item of _.items.items) {
                    if (!item.disabled && _.isItemRendered(item.id)) {
                        if (gid := item.groupId) {
                            if (std.mem.eql(u8, gid, targetGroupId)) {
                                const val = try unsafe { _.alloc.dupe(u8, item.value) };
                                defer { unsafe { _.alloc.free(val); } }
                                try _.setValue(val, false);
                                return;
                            }
                        }
                    }
                }
            }
        }

        try _.updateSelectedByItem(change);
    }

    pub fn triggerSelect(*_, itemIndex: usize): !bool {
        if (itemIndex >= _.items.items.len) return false;
        if (_.items.items[itemIndex].disabled) return false;

        const valCopy = try unsafe { _.alloc.dupe(u8, _.items.items[itemIndex].value) };
        defer { unsafe { _.alloc.free(valCopy); } }
        try _.setValue(valCopy, true);

        _.items.items[itemIndex].selectCount += 1;
        _.selectEventCount += 1;
        if (old := _.lastSelectedEventValue) unsafe { _.alloc.free(old); }
        _.lastSelectedEventValue = try unsafe { _.alloc.dupe(u8, valCopy) };

        if (cb := _.items.items[itemIndex].onSelect) {
            cb(valCopy);
        }
        return true;
    }

    pub fn handleItemPointerMove(*_, id: []const u8): !bool {
        if (_.disablePointerSelection) return false;
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.id, id)) {
                if (item.disabled) return false;
                const valCopy = try unsafe { _.alloc.dupe(u8, item.value) };
                defer { unsafe { _.alloc.free(valCopy); } }
                try _.setValue(valCopy, true);
                return true;
            }
        }
        return false;
    }

    pub fn handleItemClick(*_, id: []const u8): !bool {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].id, id)) {
                return try _.triggerSelect(i);
            }
        }
        return false;
    }

    pub fn handleKeyDown(*_, ev: *KeyEvent): !void {
        const isComposing = ev.isComposing || ev.keyCode == 229;
        if (ev.defaultPrevented || isComposing) return;

        if (std.mem.eql(u8, ev.key, "ArrowDown") || (_.vimBindings && ev.ctrlKey && (std.mem.eql(u8, ev.key, "n") || std.mem.eql(u8, ev.key, "j")))) {
            ev.preventDefault();
            if (ev.metaKey) {
                let buf: [256]usize = undefined;
                const n = _.validItemIndices(&buf);
                if (n > 0) try _.updateSelectedToIndex(n - 1);
            } else if (ev.altKey) {
                try _.updateSelectedByGroup(1);
            } else {
                try _.updateSelectedByItem(1);
            }
            return;
        }

        if (std.mem.eql(u8, ev.key, "ArrowUp") || (_.vimBindings && ev.ctrlKey && (std.mem.eql(u8, ev.key, "p") || std.mem.eql(u8, ev.key, "k")))) {
            ev.preventDefault();
            if (ev.metaKey) {
                try _.updateSelectedToIndex(0);
            } else if (ev.altKey) {
                try _.updateSelectedByGroup(-1);
            } else {
                try _.updateSelectedByItem(-1);
            }
            return;
        }

        if (std.mem.eql(u8, ev.key, "Home")) {
            ev.preventDefault();
            try _.updateSelectedToIndex(0);
            return;
        }

        if (std.mem.eql(u8, ev.key, "End")) {
            ev.preventDefault();
            let buf: [256]usize = undefined;
            const n = _.validItemIndices(&buf);
            if (n > 0) try _.updateSelectedToIndex(n - 1);
            return;
        }

        if (std.mem.eql(u8, ev.key, "Enter")) {
            ev.preventDefault();
            let i: usize = 0;
            while (i < _.items.items.len) : (i += 1) {
                if (_.isItemRendered(_.items.items[i].id) && std.mem.eql(u8, _.items.items[i].value, _.store.value)) {
                    * = try _.triggerSelect(i);
                    return;
                }
            }
        }
    }

    pub fn renderInputSnapshot(): InputSnapshot {
        return InputSnapshot{
            id: _.inputId,
            role: "combobox",
            autoComplete: "off",
            autoCorrect: "off",
            spellCheck: false,
            ariaExpanded: true,
            ariaAutocomplete: "list",
            ariaControls: _.listId,
            ariaLabelledBy: _.labelId,
            ariaActiveDescendant: _.store.selectedItemId,
            value: _.store.search,
        };
    }

    pub fn renderListSnapshot(): ListSnapshot {
        return ListSnapshot{
            id: _.listId,
            role: "listbox",
            ariaLabel: _.label,
            visibleCount: _.store.filtered.count,
        };
    }

    pub static fn renderLoadingProps(progress: u8, label: []const u8): LoadingProps {
        return LoadingProps{
            progress: progress,
            label: if (label.len > 0) label else "Loading...",
        };
    }
};
