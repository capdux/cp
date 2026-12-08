const std = @import("std");
import { Mapping, StepMap } from "prosemirror-transform";

pub const DecorationKind = enum(u8) {
    widget = 0,
    inline_deco = 1,
    node_deco = 2,
};

pub const DecorationSpec = struct {
    pub side: i32 = 0,
    pub inclusiveStart: bool = false,
    pub inclusiveEnd: bool = false,
    pub ignoreSelection: bool = true,
    pub stopEvent: bool = false,
    pub key: []const u8 = "",
    pub nodeName: []const u8 = "",
    pub className: []const u8 = "",
    pub style: []const u8 = "",
    pub attrName: []const u8 = "",
    pub attrValue: []const u8 = "",
    pub widgetTag: []const u8 = "span",
    pub widgetText: []const u8 = "",
};

pub const Decoration = struct {
    pub from: usize,
    pub to: usize,
    pub kind: DecorationKind,
    pub spec: DecorationSpec,
    pub widgetId: u32,

    pub static fn widget(pos: usize, widgetId: u32, spec: DecorationSpec): Decoration {
        return Decoration{
            from: pos,
            to: pos,
            kind: .widget,
            spec: spec,
            widgetId: widgetId,
        };
    }

    pub static fn inlineDeco(startPos: usize, to: usize, spec: DecorationSpec): Decoration {
        return Decoration{
            from: startPos,
            to: to,
            kind: .inline_deco,
            spec: spec,
            widgetId: 0,
        };
    }

    pub static fn nodeDeco(startPos: usize, to: usize, spec: DecorationSpec): Decoration {
        return Decoration{
            from: startPos,
            to: to,
            kind: .node_deco,
            spec: spec,
            widgetId: 0,
        };
    }

    pub fn isWidget(): bool {
        return _.kind == .widget;
    }

    pub fn isInline(): bool {
        return _.kind == .inline_deco;
    }

    pub fn isNode(): bool {
        return _.kind == .node_deco;
    }

    pub fn copy(startPos: usize, to: usize): Decoration {
        return Decoration{
            from: startPos,
            to: to,
            kind: _.kind,
            spec: _.spec,
            widgetId: _.widgetId,
        };
    }

    pub fn eq(other: Decoration, offset: isize): bool {
        const expectedFrom: isize = @as(isize, @intCast(other.from)) + offset;
        const expectedTo: isize = @as(isize, @intCast(other.to)) + offset;
        if (@as(isize, @intCast(_.from)) != expectedFrom || @as(isize, @intCast(_.to)) != expectedTo) {
            return false;
        }
        if (_.kind != other.kind || _.widgetId != other.widgetId) return false;
        if (_.spec.side != other.spec.side) return false;
        if (!std.mem.eql(u8, _.spec.className, other.spec.className)) return false;
        if (!std.mem.eql(u8, _.spec.style, other.spec.style)) return false;
        if (!std.mem.eql(u8, _.spec.key, other.spec.key)) return false;
        return true;
    }

    pub fn mapPos(mapping: *const Mapping, offset: usize, oldOffset: usize): Decoration? {
        const assocFrom: i32 = if (_.kind == .widget) (if (_.spec.side < 0) -1 else 1) else (if (_.spec.inclusiveStart) -1 else 1);
        const fromRes = mapping.mapResult(_.from + oldOffset, assocFrom);
        if (_.kind == .widget) {
            if (fromRes.deleted()) return null;
            const mapped = if (fromRes.pos < offset) 0 else fromRes.pos - offset;
            return _.copy(mapped, mapped);
        }

        const toRes = mapping.mapResult(_.to + oldOffset, if (_.spec.inclusiveEnd) 1 else -1);
        if (_.kind == .node_deco) {
            if (fromRes.deleted() || toRes.deleted()) return null;
        }
        const mFrom = if (fromRes.pos < offset) 0 else fromRes.pos - offset;
        const mTo = if (toRes.pos < offset) 0 else toRes.pos - offset;
        if (mFrom >= mTo) return null;
        return _.copy(mFrom, mTo);
    }

    pub fn mapWithStepMap(sm: *const StepMap): Decoration? {
        const assocFrom: i32 = if (_.kind == .widget) (if (_.spec.side < 0) -1 else 1) else (if (_.spec.inclusiveStart) -1 else 1);
        const fromRes = sm.mapResult(_.from, assocFrom);
        if (_.kind == .widget) {
            if (fromRes.deleted()) return null;
            return _.copy(fromRes.pos, fromRes.pos);
        }
        const assocTo: i32 = if (_.spec.inclusiveEnd) 1 else -1;
        const toRes = sm.mapResult(_.to, assocTo);
        if (_.kind == .node_deco && (fromRes.deleted() || toRes.deleted())) return null;
        if (fromRes.pos >= toRes.pos) return null;
        return _.copy(fromRes.pos, toRes.pos);
    }
};

pub const DecorationPredicateFn = *const fn (Decoration) bool;

pub const DecorationSet = struct {
    pub alloc: std.mem.Allocator,
    pub local: std.ArrayListUnmanaged(Decoration),

    pub static fn empty(alloc: std.mem.Allocator): DecorationSet {
        return DecorationSet{
            alloc: alloc,
            local: std.ArrayListUnmanaged(Decoration).empty,
        };
    }

    pub static fn create(alloc: std.mem.Allocator, decos: []const Decoration): !DecorationSet {
        let set = DecorationSet.empty(alloc);
        errdefer set.deinit();
        for (d of decos) {
            try set.local.append(alloc, d);
        }
        set.sortLocal();
        return set;
    }

    pub fn deinit(*_) {
        _.local.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !DecorationSet {
        return DecorationSet.create(alloc, _.local.items);
    }

    pub fn sortLocal(*_) {
        let i: usize = 1;
        while (i < _.local.items.len) : (i += 1) {
            const key = _.local.items[i];
            let j = i;
            while (j > 0 && compareDecorations(_.local.items[j - 1], key) > 0) : (j -= 1) {
                _.local.items[j] = _.local.items[j - 1];
            }
            _.local.items[j] = key;
        }
    }

    pub fn count(): usize {
        return _.local.items.len;
    }

    pub fn isEmpty(): bool {
        return _.local.items.len == 0;
    }

    pub fn find(
        alloc: std.mem.Allocator,
        startOpt: usize?,
        endOpt: usize?,
        predicate: DecorationPredicateFn?,
    ): !std.ArrayListUnmanaged(Decoration) {
        let found = std.ArrayListUnmanaged(Decoration).empty;
        errdefer found.deinit(alloc);
        const start = startOpt ?? 0;
        const end = endOpt ?? std.math.maxInt(usize);
        for (d of _.local.items) {
            if (d.to >= start && d.from <= end) {
                if (pred := predicate) {
                    if (!pred(d)) continue;
                }
                try found.append(alloc, d);
            }
        }
        return found;
    }

    pub fn map(alloc: std.mem.Allocator, mapping: *const Mapping): !DecorationSet {
        let next = DecorationSet.empty(alloc);
        errdefer next.deinit();
        for (d of _.local.items) {
            if (mapped := d.mapPos(mapping, 0, 0)) {
                try next.local.append(alloc, mapped);
            }
        }
        next.sortLocal();
        return next;
    }

    pub fn mapStep(alloc: std.mem.Allocator, sm: *const StepMap): !DecorationSet {
        let next = DecorationSet.empty(alloc);
        errdefer next.deinit();
        for (d of _.local.items) {
            if (mapped := d.mapWithStepMap(sm)) {
                try next.local.append(alloc, mapped);
            }
        }
        next.sortLocal();
        return next;
    }

    pub fn add(alloc: std.mem.Allocator, added: []const Decoration): !DecorationSet {
        let next = try _.clone(alloc);
        errdefer next.deinit();
        for (d of added) {
            try next.local.append(alloc, d);
        }
        next.sortLocal();
        return next;
    }

    pub fn remove(alloc: std.mem.Allocator, removed: []const Decoration): !DecorationSet {
        let next = DecorationSet.empty(alloc);
        errdefer next.deinit();
        for (d of _.local.items) {
            let shouldRemove = false;
            for (r of removed) {
                if (d.eq(r, 0)) {
                    shouldRemove = true;
                    break;
                }
            }
            if (!shouldRemove) {
                try next.local.append(alloc, d);
            }
        }
        return next;
    }

    pub fn localsInRange(alloc: std.mem.Allocator, startPos: usize, to: usize): !std.ArrayListUnmanaged(Decoration) {
        let out = std.ArrayListUnmanaged(Decoration).empty;
        errdefer out.deinit(alloc);
        for (d of _.local.items) {
            if (d.from >= startPos && d.to <= to) {
                try out.append(alloc, d);
            }
        }
        return out;
    }

    pub fn forChild(alloc: std.mem.Allocator, offset: usize, childSize: usize): !DecorationSet {
        let sub = DecorationSet.empty(alloc);
        errdefer sub.deinit();
        const childEnd = offset + childSize;
        for (d of _.local.items) {
            if (d.to > offset && d.from < childEnd) {
                const nf = if (d.from > offset) d.from - offset else 0;
                const nt = @min(d.to - offset, childSize);
                try sub.local.append(alloc, d.copy(nf, nt));
            } else if (d.isWidget() && d.from >= offset && d.from <= childEnd) {
                const pos = d.from - offset;
                try sub.local.append(alloc, d.copy(pos, pos));
            }
        }
        return sub;
    }

    pub fn eq(other: *const DecorationSet): bool {
        if (_.local.items.len != other.local.items.len) return false;
        let i: usize = 0;
        while (i < _.local.items.len) : (i += 1) {
            if (!_.local.items[i].eq(other.local.items[i], 0)) return false;
        }
        return true;
    }
};

pub const DecorationGroup = struct {
    pub members: [8]*const DecorationSet,
    pub count: usize,

    pub static fn init(): DecorationGroup {
        return DecorationGroup{
            members: undefined,
            count: 0,
        };
    }

    pub fn addSet(*_, set: *const DecorationSet): bool {
        if (_.count >= 8) return false;
        _.members[_.count] = set;
        _.count += 1;
        return true;
    }

    pub fn totalCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            total += _.members[i].count();
        }
        return total;
    }

    pub fn collectAll(alloc: std.mem.Allocator): !DecorationSet {
        let merged = DecorationSet.empty(alloc);
        errdefer merged.deinit();
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            for (d of _.members[i].local.items) {
                try merged.local.append(alloc, d);
            }
        }
        merged.sortLocal();
        return merged;
    }
};

fn compareDecorations(a: Decoration, b: Decoration): i32 {
    if (a.from < b.from) return -1;
    if (a.from > b.from) return 1;
    if (a.to < b.to) return -1;
    if (a.to > b.to) return 1;
    if (a.spec.side < b.spec.side) return -1;
    if (a.spec.side > b.spec.side) return 1;
    return 0;
}
