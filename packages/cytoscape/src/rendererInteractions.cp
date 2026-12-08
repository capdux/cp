// Cytoscape Renderer Pointer / Mouse / Touch Interaction State Machine
// Faithfully ported from cytoscape/src/extensions/renderer/base/load-listeners.mjs (2234 upstream LOC)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, dist } from "./math.cp";
import { Viewport, SelectionType } from "./coreViewport.cp";
import { RendererBase } from "./rendererBase.cp";
import { CyEventEmitter } from "./emitter.cp";
import { CytoscapeEvent } from "./event.cp";
import { clampF64 } from "./util.cp";

pub enum PointerMode {
    Idle,
    Panning,
    DraggingNode,
    BoxSelecting,
    PinchZooming,
}

pub struct PointerConfig {
    pub tapThresholdPx: f64 = 4.0,
    pub dblTapIntervalMs: i64 = 350,
    pub tapHoldDurationMs: i64 = 500,
    pub wheelSensitivity: f64 = 1.0,
    pub minPinchDistPx: f64 = 8.0,
}

pub struct InteractionController {
    pub mode: PointerMode = PointerMode.Idle,
    pub config: PointerConfig = PointerConfig{},
    pub pointerDown: bool = false,
    pub downRendered: Point = Point.zero(),
    pub lastRendered: Point = Point.zero(),
    pub downModel: Point = Point.zero(),
    pub downTimeMs: i64 = 0,
    pub lastTapTimeMs: i64 = -10000,
    pub lastTapElementIdx: usize? = null,
    pub downElementIdx: usize? = null,
    pub hoveredElementIdx: usize? = null,
    pub boxStartModel: Point = Point.zero(),
    pub boxEndModel: Point = Point.zero(),
    pub pinchStartDist: f64 = 0.0,
    pub pinchStartZoom: f64 = 1.0,
    pub shiftHeld: bool = false,
    pub ctrlHeld: bool = false,
    pub totalDragDistPx: f64 = 0.0,

    pub static fn init(): InteractionController {
        return InteractionController{};
    }

    /// Handle pointer/mouse down at rendered coordinates `(rx, ry)` at `timeMs`.
    pub fn onPointerDown(
        *_,
        allocator: std.mem.Allocator,
        store: *GraphStore,
        viewport: *Viewport,
        renderer: *RendererBase,
        emitter: *CyEventEmitter,
        rx: f64,
        ry: f64,
        timeMs: i64,
        shiftKey: bool,
        ctrlKey: bool,
    ): !void {
        const rPt = Point{ x: rx, y: ry };
        const mPt = viewport.renderedToModel(rPt);
        _.pointerDown = true;
        _.downRendered = rPt;
        _.lastRendered = rPt;
        _.downModel = mPt;
        _.downTimeMs = timeMs;
        _.shiftHeld = shiftKey;
        _.ctrlHeld = ctrlKey;
        _.totalDragDistPx = 0.0;

        const hit = try renderer.findNearestElement(allocator, store, mPt.x, mPt.y);
        _.downElementIdx = hit.elementIdx;

        if (hit.elementIdx != null) {
            const idx = hit.elementIdx orelse 0;
            store.elements.items[idx].active = true;
            let ev = CytoscapeEvent.initForElement("tapstart", idx);
            ev.position = mPt;
            ev.renderedPosition = rPt;
            ev.timeStamp = timeMs;
            defer ev.deinit(allocator);
            * = try emitter.emit(allocator, &ev);

            if (hit.isNode && !viewport.autolock && !viewport.autoungrabify) {
                if (renderer.startGrab(store, idx, mPt)) {
                    _.mode = PointerMode.DraggingNode;
                    let gev = CytoscapeEvent.initForElement("grab", idx);
                    gev.position = mPt;
                    gev.timeStamp = timeMs;
                    defer gev.deinit(allocator);
                    * = try emitter.emit(allocator, &gev);
                }
            }
        } else {
            // Background click: box select if shift held & enabled, otherwise pan
            if (shiftKey && viewport.boxSelectionEnabled) {
                _.mode = PointerMode.BoxSelecting;
                _.boxStartModel = mPt;
                _.boxEndModel = mPt;
                let ev = CytoscapeEvent.init("boxstart");
                ev.position = mPt;
                ev.timeStamp = timeMs;
                defer ev.deinit(allocator);
                * = try emitter.emit(allocator, &ev);
            } else if (viewport.panningEnabled && viewport.userPanningEnabled) {
                _.mode = PointerMode.Panning;
            }
        }
    }

    /// Handle pointer move at rendered coordinates `(rx, ry)`.
    pub fn onPointerMove(
        *_,
        allocator: std.mem.Allocator,
        store: *GraphStore,
        viewport: *Viewport,
        renderer: *RendererBase,
        emitter: *CyEventEmitter,
        rx: f64,
        ry: f64,
        timeMs: i64,
    ): !void {
        const rPt = Point{ x: rx, y: ry };
        const mPt = viewport.renderedToModel(rPt);
        const dxR = rPt.x - _.lastRendered.x;
        const dyR = rPt.y - _.lastRendered.y;
        _.totalDragDistPx += @sqrt(dxR * dxR + dyR * dyR);

        if (!_.pointerDown) {
            // Hover enter / leave tracking
            const hit = try renderer.findNearestElement(allocator, store, mPt.x, mPt.y);
            if (hit.elementIdx != _.hoveredElementIdx) {
                if (prev := _.hoveredElementIdx) {
                    let outEv = CytoscapeEvent.initForElement("mouseout", prev);
                    outEv.timeStamp = timeMs;
                    defer outEv.deinit(allocator);
                    * = try emitter.emit(allocator, &outEv);
                }
                if (cur := hit.elementIdx) {
                    let overEv = CytoscapeEvent.initForElement("mouseover", cur);
                    overEv.timeStamp = timeMs;
                    defer overEv.deinit(allocator);
                    * = try emitter.emit(allocator, &overEv);
                }
                _.hoveredElementIdx = hit.elementIdx;
            }
            _.lastRendered = rPt;
            return;
        }

        switch (_.mode) {
            PointerMode.Panning => {
                if (viewport.panBy(Point{ x: dxR, y: dyR })) {
                    renderer.invalidate();
                    let ev = CytoscapeEvent.init("pan");
                    ev.timeStamp = timeMs;
                    defer ev.deinit(allocator);
                    * = try emitter.emit(allocator, &ev);
                }
            },
            PointerMode.DraggingNode => {
                if (renderer.dragMove(store, mPt)) {
                    if (gIdx := renderer.grabbedNodeIdx) {
                        let ev = CytoscapeEvent.initForElement("drag", gIdx);
                        ev.position = mPt;
                        ev.timeStamp = timeMs;
                        defer ev.deinit(allocator);
                        * = try emitter.emit(allocator, &ev);
                    }
                }
            },
            PointerMode.BoxSelecting => {
                _.boxEndModel = mPt;
            },
            else => {},
        }
        _.lastRendered = rPt;
    }

    /// Handle pointer up: emit tap / dbltap, finish drag or box selection, update selection state.
    pub fn onPointerUp(
        *_,
        allocator: std.mem.Allocator,
        store: *GraphStore,
        viewport: *Viewport,
        renderer: *RendererBase,
        emitter: *CyEventEmitter,
        rx: f64,
        ry: f64,
        timeMs: i64,
    ): !void {
        const rPt = Point{ x: rx, y: ry };
        const mPt = viewport.renderedToModel(rPt);
        const wasTap = _.totalDragDistPx <= _.config.tapThresholdPx;

        if (_.mode == PointerMode.DraggingNode) {
            if (gIdx := renderer.grabbedNodeIdx) {
                * = renderer.endGrab(store);
                let fev = CytoscapeEvent.initForElement("free", gIdx);
                fev.position = mPt;
                fev.timeStamp = timeMs;
                defer fev.deinit(allocator);
                * = try emitter.emit(allocator, &fev);
            }
        } else if (_.mode == PointerMode.BoxSelecting) {
            const box = BoundingBox.fromCoords(_.boxStartModel.x, _.boxStartModel.y, _.boxEndModel.x, _.boxEndModel.y);
            let inside = try renderer.findElementsInBox(allocator, store, box);
            defer inside.deinit(allocator);
            if (!viewport.autounselectify) {
                inside.select(store);
            }
            let bev = CytoscapeEvent.init("boxend");
            bev.timeStamp = timeMs;
            defer bev.deinit(allocator);
            * = try emitter.emit(allocator, &bev);
        }

        if (downIdx := _.downElementIdx) {
            if (downIdx < store.elements.items.len) {
                store.elements.items[downIdx].active = false;
            }
            if (wasTap) {
                // Handle element selection on tap
                if (!viewport.autounselectify && downIdx < store.elements.items.len && store.elements.items[downIdx].selectable) {
                    const additive = viewport.selectionType == SelectionType.Additive || _.shiftHeld || _.ctrlHeld;
                    if (!additive) {
                        let i: usize = 0;
                        while (i < store.elements.items.len) {
                            if (i != downIdx) store.elements.items[i].selected = false;
                            i += 1;
                        }
                    }
                    store.elements.items[downIdx].selected = true;
                    let sev = CytoscapeEvent.initForElement("select", downIdx);
                    sev.timeStamp = timeMs;
                    defer sev.deinit(allocator);
                    * = try emitter.emit(allocator, &sev);
                }

                let tev = CytoscapeEvent.initForElement("tap", downIdx);
                tev.position = mPt;
                tev.renderedPosition = rPt;
                tev.timeStamp = timeMs;
                defer tev.deinit(allocator);
                * = try emitter.emit(allocator, &tev);

                // Check double-tap
                if (timeMs - _.lastTapTimeMs <= _.config.dblTapIntervalMs && _.lastTapElementIdx == downIdx) {
                    let dtev = CytoscapeEvent.initForElement("dbltap", downIdx);
                    dtev.position = mPt;
                    dtev.timeStamp = timeMs;
                    defer dtev.deinit(allocator);
                    * = try emitter.emit(allocator, &dtev);
                    _.lastTapTimeMs = -10000;
                } else {
                    _.lastTapTimeMs = timeMs;
                    _.lastTapElementIdx = downIdx;
                }
            }
        } else if (wasTap) {
            // Tap on background clears selection
            if (!viewport.autounselectify && !_.shiftHeld && !_.ctrlHeld) {
                let i: usize = 0;
                while (i < store.elements.items.len) {
                    store.elements.items[i].selected = false;
                    i += 1;
                }
            }
            let tev = CytoscapeEvent.init("tap");
            tev.position = mPt;
            tev.renderedPosition = rPt;
            tev.timeStamp = timeMs;
            defer tev.deinit(allocator);
            * = try emitter.emit(allocator, &tev);
        }

        _.pointerDown = false;
        _.mode = PointerMode.Idle;
        _.downElementIdx = null;
    }

    /// Handle mouse wheel zoom centered at rendered point `(rx, ry)`.
    pub fn onWheel(
        *_,
        allocator: std.mem.Allocator,
        viewport: *Viewport,
        renderer: *RendererBase,
        emitter: *CyEventEmitter,
        rx: f64,
        ry: f64,
        deltaY: f64,
        timeMs: i64,
    ): !bool {
        if (!viewport.zoomingEnabled || !viewport.userZoomingEnabled) return false;
        const factor = std.math.pow(f64, 10.0, -deltaY * 0.001 * _.config.wheelSensitivity);
        const newZoom = viewport.zoomLevel * factor;
        const ok = viewport.setZoom(newZoom, Point{ x: rx, y: ry });
        if (ok) {
            renderer.invalidate();
            let ev = CytoscapeEvent.init("zoom");
            ev.renderedPosition = Point{ x: rx, y: ry };
            ev.timeStamp = timeMs;
            defer ev.deinit(allocator);
            * = try emitter.emit(allocator, &ev);
        }
        return ok;
    }

    /// Begin two-finger pinch-to-zoom gesture.
    pub fn onPinchStart(*_, viewport: *const Viewport, p1: Point, p2: Point) {
        _.pinchStartDist = @max(dist(p1.x, p1.y, p2.x, p2.y), _.config.minPinchDistPx);
        _.pinchStartZoom = viewport.zoomLevel;
        _.mode = PointerMode.PinchZooming;
    }

    /// Update pinch-to-zoom gesture with new touch coordinates.
    pub fn onPinchMove(*_, viewport: *Viewport, renderer: *RendererBase, p1: Point, p2: Point): bool {
        if (_.mode != PointerMode.PinchZooming || !viewport.zoomingEnabled || !viewport.userZoomingEnabled) return false;
        const curDist = @max(dist(p1.x, p1.y, p2.x, p2.y), _.config.minPinchDistPx);
        const ratio = curDist / _.pinchStartDist;
        const mid = Point{ x: (p1.x + p2.x) * 0.5, y: (p1.y + p2.y) * 0.5 };
        const ok = viewport.setZoom(_.pinchStartZoom * ratio, mid);
        if (ok) renderer.invalidate();
        return ok;
    }

    pub fn onPinchEnd(*_) {
        if (_.mode == PointerMode.PinchZooming) {
            _.mode = PointerMode.Idle;
        }
    }
}
