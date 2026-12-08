// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export class DropCursorOptions {
    color: string?,
    useColor: bool,
    width: f64,
    className: string?,
}

export class Rect {
    left: f64,
    right: f64,
    top: f64,
    bottom: f64,
}

export class PosAtCoords {
    pos: usize,
    inside: i64,
}

export class DragEvent {
    clientX: f64,
    clientY: f64,
    relatedInside: bool,
}

export class DropNodeInfo {
    inlineContent: bool,
    nodeSize: usize,
    disableDropCursor: bool,
    rect: Rect,
}

export class OverlayStyle {
    visible: bool,
    isBlock: bool,
    leftPx: f64,
    topPx: f64,
    widthPx: f64,
    heightPx: f64,
    zIndex: i32,
    color: string?,
    className: string?,
}

export class EditorMetrics {
    editable: bool,
    editorRect: Rect,
    offsetWidth: f64,
    offsetHeight: f64,
    parentRect: Rect,
    parentOffsetWidth: f64,
    parentOffsetHeight: f64,
    parentScrollLeft: f64,
    parentScrollTop: f64,
    parentIsStaticBody: bool,
    pageXOffset: f64,
    pageYOffset: f64,
    docVersion: u64,
    hasDraggingSlice: bool,
    snappedDropPoint: usize?,
}

export class DropCursorView {
    width: f64,
    color: string?,
    className: string?,
    cursorPos: usize?,
    overlay: OverlayStyle,
    removalDeadlineMs: u64?,
    lastDragEvent: DragEvent?,
    docVersion: u64,
    active: bool,
}

export fn dropCursor(options: DropCursorOptions): DropCursorView;
export fn destroy(view: &mut DropCursorView);
export fn computeTarget(metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, disablePred: ((PosAtCoords, DragEvent) => bool)?, event: DragEvent): usize?;
export fn updateOverlay(view: &mut DropCursorView, metrics: EditorMetrics, parentInlineContent: bool, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect);
export fn setCursor(view: &mut DropCursorView, pos: usize?, metrics: EditorMetrics, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect?);
export fn scheduleRemoval(view: &mut DropCursorView, nowMs: u64, timeoutMs: u64);
export fn tickRemoval(view: &mut DropCursorView, nowMs: u64): bool;
export fn update(view: &mut DropCursorView, metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect);
export fn dragover(view: &mut DropCursorView, metrics: EditorMetrics, event: DragEvent, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect, nowMs: u64);
export fn dragend(view: &mut DropCursorView, nowMs: u64);
export fn drop(view: &mut DropCursorView, nowMs: u64);
export fn dragleave(view: &mut DropCursorView, event: DragEvent);
export fn overlayClassFor(isBlock: bool): string;
export fn isDropEventName(name: string): bool;
