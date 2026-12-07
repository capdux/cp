// Type definitions for CP

export error TrackerError { CircularTrackerGroup }

export class Listener {
    cb: ChangeFn,
    ctx: (&mut anyopaque)?,
}

export fn nextTrackerId(): usize;
export fn emitListeners(listeners: &[]Listener, name: &[]u8, comp: f64, id: usize);
export fn removeListenerFrom(listeners: &mut std.ArrayList(Listener), cb: ChangeFn, ctx: (&mut anyopaque)?);
export class Tracker {
    alloc: std.mem.Allocator,
    id: usize,
    name: &[]u8,
    workDone: f64,
    workTodo: f64,
    listeners: std.ArrayList(Listener),
    fn init(alloc: std.mem.Allocator, name: &[]u8, todo: f64): Tracker;
    fn deinit(_: auto);
    fn onChange(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?): !void;
    fn removeListener(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?);
    fn completed(): f64;
    fn addWork(_: auto, work: f64);
    fn completeWork(_: auto, work: f64);
    fn finish(_: auto);
}

export class TrackerStream {
    tracker: Tracker,
    name: &[]u8,
    id: usize,
    listeners: std.ArrayList(Listener),
    fn init(alloc: std.mem.Allocator, name: &[]u8, size: f64): TrackerStream;
    fn deinit(_: auto);
    fn onChange(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?): !void;
    fn removeListener(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?);
    fn transform(_: auto, data: &[]u8): &[]u8;
    fn flush(_: auto);
    fn completed(): f64;
    fn addWork(_: auto, work: f64);
    fn finish(_: auto);
}

export union TrackerUnit {
    tracker: &mut Tracker,
    stream: &mut TrackerStream,
    group: &mut TrackerGroup,
    fn unitId(): usize;
    fn unitName(): &[]u8;
    fn unitCompleted(): f64;
    fn unitFinish();
    fn unitOnChange(cb: ChangeFn, ctx: (&mut anyopaque)?): !void;
    fn unitRemoveListener(cb: ChangeFn, ctx: (&mut anyopaque)?);
}

export class GroupEntry {
    unit: TrackerUnit,
    weight: f64,
    completion: f64,
    owned: bool,
}

export fn bubbleChange(ctx: (&mut anyopaque)?, name: &[]u8, comp: f64, tracker_id: usize);
export class TrackerGroup {
    alloc: std.mem.Allocator,
    id: usize,
    name: &[]u8,
    parentGroup: (&mut TrackerGroup)?,
    entries: std.ArrayList(GroupEntry),
    totalWeight: f64,
    finished: bool,
    listeners: std.ArrayList(Listener),
    fn init(alloc: std.mem.Allocator, name: &[]u8): TrackerGroup;
    fn deinit(_: auto);
    fn onChange(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?): !void;
    fn removeListener(_: auto, cb: ChangeFn, ctx: (&mut anyopaque)?);
    fn nameInTree(alloc: std.mem.Allocator): ![]u8;
    fn addUnit(_: auto, unit: TrackerUnit, weight_opt: f64?): !TrackerUnit;
    fn addUnitInternal(_: auto, unit: TrackerUnit, weight_opt: f64?, owned: bool): !TrackerUnit;
    fn completed(): f64;
    fn newGroup(_: auto, name: &[]u8, weight: f64?): !&mut TrackerGroup;
    fn newItem(_: auto, name: &[]u8, todo: f64, weight: f64?): !&mut Tracker;
    fn newStream(_: auto, name: &[]u8, todo: f64, weight: f64?): !&mut TrackerStream;
    fn finish(_: auto);
    fn debug(alloc: std.mem.Allocator, depth: usize): ![]u8;
}

