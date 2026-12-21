// Source: npm/are-we-there-yet@4.0.2 (https://github.com/npm/are-we-there-yet, ISC) | Upstream LOC: 205 -> CP LOC: 238 (116.1%)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub error TrackerError { CircularTrackerGroup }
pub type ChangeFn = *const fn (ctx: (*anyopaque)?, name: []const u8, completed: f64, tracker_id: usize) -> void;
pub struct Listener { cb: ChangeFn, ctx: (*anyopaque)? }
let g_tracker_id: usize = 0;
fn nextTrackerId() -> usize { g_tracker_id += 1; return g_tracker_id; }
fn emitListeners(listeners: []const Listener, name: []const u8, comp: f64, id: usize) {
    for (l of listeners) l.cb(l.ctx, name, comp, id);
}

fn removeListenerFrom(listeners: *std.ArrayList(Listener), cb: ChangeFn, ctx: (*anyopaque)?) {
    let i: usize = 0;
    while (i < listeners.items.len) {
        if (listeners.items[i].cb == cb and listeners.items[i].ctx == ctx) {
            * = listeners.orderedRemove(i);
        } else {
            i += 1;
        }
    }
}

pub struct Tracker {
    alloc: std.mem.Allocator,
    id: usize,
    name: []const u8,
    workDone: f64 = 0,
    workTodo: f64 = 0,
    listeners: std.ArrayList(Listener) = .empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, todo: f64) -> Tracker {
        return Tracker{ alloc: alloc, id: nextTrackerId(), name: name, workTodo: todo };
    }
    pub fn deinit(*_) { _.listeners.deinit(_.alloc); }
    pub fn onChange(*_, cb: ChangeFn, ctx: (*anyopaque)?) -> !void {
        try _.listeners.append(_.alloc, Listener{ cb: cb, ctx: ctx });
    }
    pub fn removeListener(*_, cb: ChangeFn, ctx: (*anyopaque)?) { removeListenerFrom(&_.listeners, cb, ctx); }
    pub fn completed() -> f64 { return if (_.workTodo == 0) 0 else _.workDone / _.workTodo; }
    pub fn addWork(*_, work: f64) {
        _.workTodo += work;
        emitListeners(_.listeners.items, _.name, _.completed(), _.id);
    }
    pub fn completeWork(*_, work: f64) {
        _.workDone += work;
        if (_.workDone > _.workTodo) _.workDone = _.workTodo;
        emitListeners(_.listeners.items, _.name, _.completed(), _.id);
    }
    pub fn finish(*_) {
        _.workTodo = 1;
        _.workDone = 1;
        emitListeners(_.listeners.items, _.name, 1, _.id);
    }
}

pub struct TrackerStream {
    tracker: Tracker,
    name: []const u8,
    id: usize,
    listeners: std.ArrayList(Listener) = .empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, size: f64) -> TrackerStream {
        const t = Tracker.init(alloc, name, size);
        return TrackerStream{ tracker: t, name: name, id: t.id };
    }
    pub fn deinit(*_) {
        _.listeners.deinit(_.tracker.alloc);
        _.tracker.deinit();
    }
    pub fn onChange(*_, cb: ChangeFn, ctx: (*anyopaque)?) -> !void {
        try _.listeners.append(_.tracker.alloc, Listener{ cb: cb, ctx: ctx });
    }
    pub fn removeListener(*_, cb: ChangeFn, ctx: (*anyopaque)?) { removeListenerFrom(&_.listeners, cb, ctx); }
    pub fn transform(*_, data: []const u8) -> []const u8 {
        const amount: f64 = if (data.len > 0) @floatFromInt(data.len) else 1;
        _.tracker.completeWork(amount);
        emitListeners(_.listeners.items, _.name, _.completed(), _.id);
        return data;
    }
    pub fn flush(*_) { _.finish(); }
    pub fn completed() -> f64 { return _.tracker.completed(); }
    pub fn addWork(*_, work: f64) {
        _.tracker.addWork(work);
        emitListeners(_.listeners.items, _.name, _.completed(), _.id);
    }
    pub fn finish(*_) {
        _.tracker.finish();
        emitListeners(_.listeners.items, _.name, 1, _.id);
    }
}

pub union(enum) TrackerUnit {
    tracker: *Tracker,
    stream: *TrackerStream,
    group: *TrackerGroup,

    pub fn unitId() -> usize { return match (_) { .tracker => |t| t.id, .stream => |s| s.id, .group => |g| g.id }; }
    pub fn unitName() -> []const u8 { return match (_) { .tracker => |t| t.name, .stream => |s| s.name, .group => |g| g.name }; }
    pub fn unitCompleted() -> f64 { return match (_) { .tracker => |t| t.completed(), .stream => |s| s.completed(), .group => |g| g.completed() }; }
    pub fn unitFinish() { match (_) { .tracker => |t| t.finish(), .stream => |s| s.finish(), .group => |g| g.finish() } }
    pub fn unitOnChange(cb: ChangeFn, ctx: (*anyopaque)?) -> !void {
        match (_) { .tracker => |t| try t.onChange(cb, ctx), .stream => |s| try s.onChange(cb, ctx), .group => |g| try g.onChange(cb, ctx) }
    }
    pub fn unitRemoveListener(cb: ChangeFn, ctx: (*anyopaque)?) {
        match (_) { .tracker => |t| t.removeListener(cb, ctx), .stream => |s| s.removeListener(cb, ctx), .group => |g| g.removeListener(cb, ctx) }
    }
}

struct GroupEntry { unit: TrackerUnit, weight: f64, completion: f64, owned: bool }

fn bubbleChange(ctx: (*anyopaque)?, name: []const u8, comp: f64, tracker_id: usize) {
    const raw = ctx orelse return;
    let group: *TrackerGroup = unsafe { @ptrCast(@alignCast(raw)) };
    for (i of 0..group.entries.items.len) {
        if (group.entries.items[i].unit.unitId() == tracker_id) {
            group.entries.items[i].completion = comp;
            break;
        }
    }
    if (group.finished) return;
    emitListeners(group.listeners.items, if (name.len > 0) name else group.name, group.completed(), group.id);
}

pub struct TrackerGroup {
    alloc: std.mem.Allocator,
    id: usize,
    name: []const u8,
    parentGroup: (*TrackerGroup)? = null,
    entries: std.ArrayList(GroupEntry) = .empty,
    totalWeight: f64 = 0,
    finished: bool = false,
    listeners: std.ArrayList(Listener) = .empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8) -> TrackerGroup {
        return TrackerGroup{ alloc: alloc, id: nextTrackerId(), name: name };
    }
    pub fn deinit(*_) {
        for (e of _.entries.items) {
            e.unit.unitRemoveListener(bubbleChange, _);
            if (e.owned) {
                match (e.unit) {
                    .tracker => |t| { t.deinit(); unsafe { _.alloc.destroy(t); } },
                    .stream => |s| { s.deinit(); unsafe { _.alloc.destroy(s); } },
                    .group => |g| { g.deinit(); unsafe { _.alloc.destroy(g); } },
                }
            }
        }
        _.entries.deinit(_.alloc);
        _.listeners.deinit(_.alloc);
    }
    pub fn onChange(*_, cb: ChangeFn, ctx: (*anyopaque)?) -> !void {
        try _.listeners.append(_.alloc, Listener{ cb: cb, ctx: ctx });
    }
    pub fn removeListener(*_, cb: ChangeFn, ctx: (*anyopaque)?) { removeListenerFrom(&_.listeners, cb, ctx); }
    pub fn nameInTree(alloc: std.mem.Allocator) -> ![]u8 {
        let names = ManagedVec<[]const u8>.init(alloc);
        try names.push(_.name);
        let cur: (*TrackerGroup)? = _.parentGroup;
        while (g := cur) {
            try names.push(g.name);
            cur = g.parentGroup;
        }
        std.mem.reverse([]const u8, names.items);
        return std.mem.join(alloc, "/", names.items);
    }
    pub fn addUnit(*_, unit: TrackerUnit, weight_opt: f64?) -> !TrackerUnit {
        return _.addUnitInternal(unit, weight_opt, false);
    }
    fn addUnitInternal(*_, unit: TrackerUnit, weight_opt: f64?, owned: bool) -> !TrackerUnit {
        if (unit == .group) {
            let g = unit.group;
            let toTest: (*TrackerGroup)? = _;
            while (curr := toTest) {
                if (g == curr) return TrackerError.CircularTrackerGroup;
                toTest = curr.parentGroup;
            }
            g.parentGroup = _;
        }
        const raw_w = weight_opt orelse 1.0;
        const w: f64 = if (raw_w == 0) 1.0 else raw_w;
        const comp = unit.unitCompleted();
        _.totalWeight += w;
        try _.entries.append(_.alloc, GroupEntry{ unit: unit, weight: w, completion: comp, owned: owned });
        try unit.unitOnChange(bubbleChange, _);
        if (!_.finished) emitListeners(_.listeners.items, unit.unitName(), comp, unit.unitId());
        return unit;
    }
    pub fn completed() -> f64 {
        if (_.entries.items.len == 0 or _.totalWeight == 0) return 0;
        const valPerWeight = 1.0 / _.totalWeight;
        let sum: f64 = 0;
        for (e of _.entries.items) sum += valPerWeight * e.weight * e.completion;
        return sum;
    }
    pub fn newGroup(*_, name: []const u8, weight: f64?) -> !*TrackerGroup {
        let g = try unsafe { _.alloc.create(TrackerGroup) };
        g.* = TrackerGroup.init(_.alloc, name);
        * = try _.addUnitInternal(TrackerUnit{ group: g }, weight, true);
        return g;
    }
    pub fn newItem(*_, name: []const u8, todo: f64, weight: f64?) -> !*Tracker {
        let t = try unsafe { _.alloc.create(Tracker) };
        t.* = Tracker.init(_.alloc, name, todo);
        * = try _.addUnitInternal(TrackerUnit{ tracker: t }, weight, true);
        return t;
    }
    pub fn newStream(*_, name: []const u8, todo: f64, weight: f64?) -> !*TrackerStream {
        let s = try unsafe { _.alloc.create(TrackerStream) };
        s.* = TrackerStream.init(_.alloc, name, todo);
        * = try _.addUnitInternal(TrackerUnit{ stream: s }, weight, true);
        return s;
    }
    pub fn finish(*_) {
        _.finished = true;
        if (_.entries.items.len == 0) * = _.newItem("", 0, 1) catch {};
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].unit.unitFinish();
            _.entries.items[i].completion = 1;
            _.entries.items[i].unit.unitRemoveListener(bubbleChange, _);
        }
        emitListeners(_.listeners.items, _.name, 1, _.id);
    }
    pub fn debug(alloc: std.mem.Allocator, depth: usize) -> ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendNTimes(alloc, ' ', depth);
        const header = try std.fmt.allocPrint(alloc, "{s}: {d}\n", .{ if (_.name.len > 0) _.name else "top", _.completed() });
        defer { unsafe { alloc.free(header); } }
        try out.appendSlice(alloc, header);
        for (e of _.entries.items) {
            match (e.unit) {
                .group => |g| { const sub = try g.debug(alloc, depth + 1); defer unsafe { alloc.free(sub); } try out.appendSlice(alloc, sub); },
                else => {
                    try out.appendNTimes(alloc, ' ', depth + 1);
                    const line = try std.fmt.allocPrint(alloc, "{s}: {d}\n", .{ e.unit.unitName(), e.unit.unitCompleted() });
                    defer { unsafe { alloc.free(line); } }
                    try out.appendSlice(alloc, line);
                },
            }
        }
        return out.toOwnedSlice(alloc);
    }
}
