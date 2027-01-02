// Cytoscape Event object, EventType enumeration, and EventQueue
// Ported from cytoscape/src/event.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Point } from "./math.cp";
import { Value, PropertyMap, eqlIgnoreCase } from "./util.cp";

pub enum EventType {
    Custom,
    // User input device events
    MouseDown,
    MouseUp,
    Click,
    MouseOver,
    MouseOut,
    MouseMove,
    TouchStart,
    TouchMove,
    TouchEnd,
    // High-level graph events
    TapStart,
    VMouseDown,
    TapDrag,
    VMouseMove,
    TapDragOver,
    TapDragOut,
    TapEnd,
    VMouseUp,
    Tap,
    VClick,
    DblTap,
    DblClick,
    TapHold,
    CxTapStart,
    CxTapEnd,
    CxTap,
    CxDrag,
    BoxStart,
    BoxEnd,
    BoxSelect,
    Box,
    // Collection events
    Add,
    Remove,
    Move,
    Select,
    Unselect,
    TapSelect,
    TapUnselect,
    Lock,
    Unlock,
    GrabOn,
    Grab,
    Drag,
    FreeOn,
    Free,
    DragFreeOn,
    DragFree,
    Position,
    Bounds,
    Data,
    Scratch,
    Style,
    Background,
    // Core graph events
    LayoutStart,
    LayoutReady,
    LayoutStop,
    Ready,
    Destroy,
    Render,
    Pan,
    Zoom,
    PinchStart,
    PinchEnd,
    Viewport,
    Resize,
    ScrollZoom,
}

pub fn eventTypeToName(t: EventType): []const u8 {
    switch (t) {
        EventType.Custom => return "custom",
        EventType.MouseDown => return "mousedown",
        EventType.MouseUp => return "mouseup",
        EventType.Click => return "click",
        EventType.MouseOver => return "mouseover",
        EventType.MouseOut => return "mouseout",
        EventType.MouseMove => return "mousemove",
        EventType.TouchStart => return "touchstart",
        EventType.TouchMove => return "touchmove",
        EventType.TouchEnd => return "touchend",
        EventType.TapStart => return "tapstart",
        EventType.VMouseDown => return "vmousedown",
        EventType.TapDrag => return "tapdrag",
        EventType.VMouseMove => return "vmousemove",
        EventType.TapDragOver => return "tapdragover",
        EventType.TapDragOut => return "tapdragout",
        EventType.TapEnd => return "tapend",
        EventType.VMouseUp => return "vmouseup",
        EventType.Tap => return "tap",
        EventType.VClick => return "vclick",
        EventType.DblTap => return "dbltap",
        EventType.DblClick => return "dblclick",
        EventType.TapHold => return "taphold",
        EventType.CxTapStart => return "cxttapstart",
        EventType.CxTapEnd => return "cxttapend",
        EventType.CxTap => return "cxttap",
        EventType.CxDrag => return "cxtdrag",
        EventType.BoxStart => return "boxstart",
        EventType.BoxEnd => return "boxend",
        EventType.BoxSelect => return "boxselect",
        EventType.Box => return "box",
        EventType.Add => return "add",
        EventType.Remove => return "remove",
        EventType.Move => return "move",
        EventType.Select => return "select",
        EventType.Unselect => return "unselect",
        EventType.TapSelect => return "tapselect",
        EventType.TapUnselect => return "tapunselect",
        EventType.Lock => return "lock",
        EventType.Unlock => return "unlock",
        EventType.GrabOn => return "grabon",
        EventType.Grab => return "grab",
        EventType.Drag => return "drag",
        EventType.FreeOn => return "freeon",
        EventType.Free => return "free",
        EventType.DragFreeOn => return "dragfreeon",
        EventType.DragFree => return "dragfree",
        EventType.Position => return "position",
        EventType.Bounds => return "bounds",
        EventType.Data => return "data",
        EventType.Scratch => return "scratch",
        EventType.Style => return "style",
        EventType.Background => return "background",
        EventType.LayoutStart => return "layoutstart",
        EventType.LayoutReady => return "layoutready",
        EventType.LayoutStop => return "layoutstop",
        EventType.Ready => return "ready",
        EventType.Destroy => return "destroy",
        EventType.Render => return "render",
        EventType.Pan => return "pan",
        EventType.Zoom => return "zoom",
        EventType.PinchStart => return "pinchstart",
        EventType.PinchEnd => return "pinchend",
        EventType.Viewport => return "viewport",
        EventType.Resize => return "resize",
        EventType.ScrollZoom => return "scrollzoom",
    }
}

pub fn eventNameToType(name: []const u8): EventType {
    if (eqlIgnoreCase(name, "mousedown")) return EventType.MouseDown;
    if (eqlIgnoreCase(name, "mouseup")) return EventType.MouseUp;
    if (eqlIgnoreCase(name, "click")) return EventType.Click;
    if (eqlIgnoreCase(name, "mouseover")) return EventType.MouseOver;
    if (eqlIgnoreCase(name, "mouseout")) return EventType.MouseOut;
    if (eqlIgnoreCase(name, "mousemove")) return EventType.MouseMove;
    if (eqlIgnoreCase(name, "tapstart")) return EventType.TapStart;
    if (eqlIgnoreCase(name, "tapend")) return EventType.TapEnd;
    if (eqlIgnoreCase(name, "tap")) return EventType.Tap;
    if (eqlIgnoreCase(name, "dbltap")) return EventType.DblTap;
    if (eqlIgnoreCase(name, "taphold")) return EventType.TapHold;
    if (eqlIgnoreCase(name, "add")) return EventType.Add;
    if (eqlIgnoreCase(name, "remove")) return EventType.Remove;
    if (eqlIgnoreCase(name, "move")) return EventType.Move;
    if (eqlIgnoreCase(name, "select")) return EventType.Select;
    if (eqlIgnoreCase(name, "unselect")) return EventType.Unselect;
    if (eqlIgnoreCase(name, "lock")) return EventType.Lock;
    if (eqlIgnoreCase(name, "unlock")) return EventType.Unlock;
    if (eqlIgnoreCase(name, "grab")) return EventType.Grab;
    if (eqlIgnoreCase(name, "drag")) return EventType.Drag;
    if (eqlIgnoreCase(name, "free")) return EventType.Free;
    if (eqlIgnoreCase(name, "position")) return EventType.Position;
    if (eqlIgnoreCase(name, "data")) return EventType.Data;
    if (eqlIgnoreCase(name, "scratch")) return EventType.Scratch;
    if (eqlIgnoreCase(name, "style")) return EventType.Style;
    if (eqlIgnoreCase(name, "layoutstart")) return EventType.LayoutStart;
    if (eqlIgnoreCase(name, "layoutready")) return EventType.LayoutReady;
    if (eqlIgnoreCase(name, "layoutstop")) return EventType.LayoutStop;
    if (eqlIgnoreCase(name, "ready")) return EventType.Ready;
    if (eqlIgnoreCase(name, "destroy")) return EventType.Destroy;
    if (eqlIgnoreCase(name, "render")) return EventType.Render;
    if (eqlIgnoreCase(name, "pan")) return EventType.Pan;
    if (eqlIgnoreCase(name, "zoom")) return EventType.Zoom;
    if (eqlIgnoreCase(name, "viewport")) return EventType.Viewport;
    if (eqlIgnoreCase(name, "resize")) return EventType.Resize;
    return EventType.Custom;
}

/// Cytoscape Event object carrying target element index (or null for core), namespace, position, and propagation flags.
pub struct CytoscapeEvent {
    pub eventType: EventType = EventType.Custom,
    pub typeName: []const u8 = "",
    pub namespace: []const u8 = "",
    pub targetElementIdx: usize? = null,
    pub timeStamp: i64 = 0,
    pub position: Point? = null,
    pub renderedPosition: Point? = null,
    pub defaultPrevented: bool = false,
    pub propagationStopped: bool = false,
    pub immediatePropagationStopped: bool = false,
    pub bubbles: bool = true,
    pub extra: PropertyMap = PropertyMap.init(),

    pub static fn init(typeName: []const u8): CytoscapeEvent {
        let baseName = typeName;
        let ns: []const u8 = "";
        if (dot := std.mem.indexOfScalar(u8, typeName, '.')) {
            baseName = typeName[0..dot];
            ns = typeName[dot + 1..];
        }
        return CytoscapeEvent{
            eventType: eventNameToType(baseName),
            typeName: baseName,
            namespace: ns,
        };
    }

    pub static fn initForElement(typeName: []const u8, elemIdx: usize): CytoscapeEvent {
        let ev = CytoscapeEvent.init(typeName);
        ev.targetElementIdx = elemIdx;
        return ev;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.extra.deinit(allocator);
    }

    pub fn preventDefault(*_) {
        _.defaultPrevented = true;
    }

    pub fn isDefaultPrevented(): bool {
        return _.defaultPrevented;
    }

    pub fn stopPropagation(*_) {
        _.propagationStopped = true;
    }

    pub fn isPropagationStopped(): bool {
        return _.propagationStopped;
    }

    pub fn stopImmediatePropagation(*_) {
        _.propagationStopped = true;
        _.immediatePropagationStopped = true;
    }

    pub fn isImmediatePropagationStopped(): bool {
        return _.immediatePropagationStopped;
    }

    pub fn isCoreTarget(): bool {
        return _.targetElementIdx == null;
    }

    pub fn setExtra(*_, allocator: std.mem.Allocator, key: []const u8, val: Value): !void {
        try _.extra.set(allocator, key, val);
    }

    pub fn getExtra(key: []const u8): Value? {
        return _.extra.get(key);
    }
}

/// Recorded event log entry for headless testing & inspection.
pub struct EventRecord {
    pub typeName: []u8,
    pub namespace: []u8,
    pub targetElementIdx: usize?,
    pub timeStamp: i64,
}

pub struct EventLog {
    pub records: ManagedVec<EventRecord> = ManagedVec<EventRecord>.init(std.heap.page_allocator),

    pub static fn init(): EventLog {
        return EventLog{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (r of _.records.items) {
            unsafe { allocator.free(r.typeName); }
            unsafe { allocator.free(r.namespace); }
        }
        _.records.deinit();
    }

    pub fn push(*_, allocator: std.mem.Allocator, ev: CytoscapeEvent): !void {
        const tn = try unsafe { allocator.dupe(u8, ev.typeName) };
        errdefer { unsafe { allocator.free(tn); } }
        const ns = try unsafe { allocator.dupe(u8, ev.namespace) };
        if (_.records.capacity() == 0) _.records.alloc = allocator;
        try _.records.push(EventRecord{
            typeName: tn,
            namespace: ns,
            targetElementIdx: ev.targetElementIdx,
            timeStamp: ev.timeStamp,
        });
    }

    pub fn countByType(typeName: []const u8): usize {
        let count: usize = 0;
        for (r of _.records.items) {
            if (std.mem.eql(u8, r.typeName, typeName)) count += 1;
        }
        return count;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (r of _.records.items) {
            unsafe { allocator.free(r.typeName); }
            unsafe { allocator.free(r.namespace); }
        }
        _.records.clearRetainingCapacity();
    }
}
