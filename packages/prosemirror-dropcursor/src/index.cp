// Source: npm/prosemirror-dropcursor@1.8.4 (https://code.haverbeke.berlin/prosemirror/prosemirror-dropcursor, MIT) | Upstream LOC: 186 -> CP LOC: 221 (118.8%)
import { eqIgnoreCase } from "cap:ascii";

pub struct DropCursorOptions {
    color: string? = "black",
    useColor: bool = true,
    width: f64 = 1.0,
    className: string? = null,
}

pub struct Rect {
    left: f64 = 0.0,
    right: f64 = 0.0,
    top: f64 = 0.0,
    bottom: f64 = 0.0,
}

pub struct PosAtCoords {
    pos: usize = 0,
    inside: i64 = -1,
}

pub struct DragEvent {
    clientX: f64 = 0.0,
    clientY: f64 = 0.0,
    relatedInside: bool = false,
}

pub struct DropNodeInfo {
    inlineContent: bool = false,
    nodeSize: usize = 1,
    disableDropCursor: bool = false,
    rect: Rect = Rect {},
}

pub struct OverlayStyle {
    visible: bool = false,
    isBlock: bool = false,
    leftPx: f64 = 0.0,
    topPx: f64 = 0.0,
    widthPx: f64 = 0.0,
    heightPx: f64 = 0.0,
    zIndex: i32 = 50,
    color: string? = null,
    className: string? = null,
}

pub struct EditorMetrics {
    editable: bool = true,
    editorRect: Rect = Rect { left: 0.0, right: 800.0, top: 0.0, bottom: 600.0 },
    offsetWidth: f64 = 800.0,
    offsetHeight: f64 = 600.0,
    parentRect: Rect = Rect { left: 0.0, right: 800.0, top: 0.0, bottom: 600.0 },
    parentOffsetWidth: f64 = 800.0,
    parentOffsetHeight: f64 = 600.0,
    parentScrollLeft: f64 = 0.0,
    parentScrollTop: f64 = 0.0,
    parentIsStaticBody: bool = false,
    pageXOffset: f64 = 0.0,
    pageYOffset: f64 = 0.0,
    docVersion: u64 = 0,
    hasDraggingSlice: bool = false,
    snappedDropPoint: usize? = null,
}

pub struct DropCursorView {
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

pub fn dropCursor(options: DropCursorOptions): DropCursorView {
    const resolvedColor: string? = if (!options.useColor) null else (options.color orelse "black");
    return DropCursorView {
        width: if (options.width > 0.0) options.width else 1.0,
        color: resolvedColor,
        className: options.className,
        cursorPos: null,
        overlay: OverlayStyle { color: resolvedColor, className: options.className },
        removalDeadlineMs: null,
        lastDragEvent: null,
        docVersion: 0,
        active: true,
    };
}

pub fn destroy(view: *DropCursorView) {
    setCursor(view, null, EditorMetrics {}, null, null, null);
    view.active = false;
    view.removalDeadlineMs = null;
    view.lastDragEvent = null;
}

pub fn computeTarget(metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, disablePred: (fn (PosAtCoords, DragEvent): bool)?, event: DragEvent): usize? {
    const pos = posInfo orelse return null;
    if (pos.inside >= 0) {
        if (node := nodeInfo) { if (node.disableDropCursor) return null; }
        if (pred := disablePred) { if (pred(pos, event)) return null; }
    }
    let target = pos.pos;
    if (metrics.hasDraggingSlice) {
        if (pt := metrics.snappedDropPoint) { target = pt; }
    }
    return target;
}

pub fn updateOverlay(view: *DropCursorView, metrics: EditorMetrics, parentInlineContent: bool, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect) {
    if (view.cursorPos == null) return;
    const isBlock = !parentInlineContent;
    const scaleX = if (metrics.offsetWidth > 0.0) (metrics.editorRect.right - metrics.editorRect.left) / metrics.offsetWidth else 1.0;
    const scaleY = if (metrics.offsetHeight > 0.0) (metrics.editorRect.bottom - metrics.editorRect.top) / metrics.offsetHeight else 1.0;

    let rect = Rect {};
    let hasBlockRect = false;
    if (isBlock && (beforeNode != null || afterNode != null)) {
        const baseRect = if (b := beforeNode) b.rect else afterNode.?.rect;
        let top = if (beforeNode != null) baseRect.bottom else baseRect.top;
        if (beforeNode != null && afterNode != null) top = (top + afterNode.?.rect.top) / 2.0;
        const halfWidth = (view.width / 2.0) * scaleY;
        rect = Rect { left: baseRect.left, right: baseRect.right, top: top - halfWidth, bottom: top + halfWidth };
        hasBlockRect = true;
    }
    if (!hasBlockRect) {
        const halfWidth = (view.width / 2.0) * scaleX;
        rect = Rect { left: coordsAtPos.left - halfWidth, right: coordsAtPos.left + halfWidth, top: coordsAtPos.top, bottom: coordsAtPos.bottom };
    }

    let parentLeft: f64 = 0.0;
    let parentTop: f64 = 0.0;
    if (metrics.parentIsStaticBody) {
        parentLeft = -metrics.pageXOffset;
        parentTop = -metrics.pageYOffset;
    } else {
        const pScaleX = if (metrics.parentOffsetWidth > 0.0) (metrics.parentRect.right - metrics.parentRect.left) / metrics.parentOffsetWidth else 1.0;
        const pScaleY = if (metrics.parentOffsetHeight > 0.0) (metrics.parentRect.bottom - metrics.parentRect.top) / metrics.parentOffsetHeight else 1.0;
        parentLeft = metrics.parentRect.left - metrics.parentScrollLeft * pScaleX;
        parentTop = metrics.parentRect.top - metrics.parentScrollTop * pScaleY;
    }

    view.overlay = OverlayStyle {
        visible: true, isBlock: isBlock,
        leftPx: (rect.left - parentLeft) / scaleX,
        topPx: (rect.top - parentTop) / scaleY,
        widthPx: (rect.right - rect.left) / scaleX,
        heightPx: (rect.bottom - rect.top) / scaleY,
        zIndex: 50, color: view.color, className: view.className,
    };
}

pub fn setCursor(view: *DropCursorView, pos: usize?, metrics: EditorMetrics, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect?) {
    if (pos == view.cursorPos) return;
    view.cursorPos = pos;
    if (pos == null) {
        view.overlay.visible = false;
    } else {
        updateOverlay(view, metrics, beforeNode == null && afterNode == null, beforeNode, afterNode, coordsAtPos orelse Rect {});
    }
}

pub fn scheduleRemoval(view: *DropCursorView, nowMs: u64, timeoutMs: u64) {
    view.removalDeadlineMs = nowMs + timeoutMs;
}

pub fn tickRemoval(view: *DropCursorView, nowMs: u64): bool {
    if (deadline := view.removalDeadlineMs) {
        if (nowMs >= deadline) {
            view.removalDeadlineMs = null;
            setCursor(view, null, EditorMetrics {}, null, null, null);
            return true;
        }
    }
    return false;
}

pub fn update(view: *DropCursorView, metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect) {
    if (view.cursorPos != null && view.docVersion != metrics.docVersion) {
        view.docVersion = metrics.docVersion;
        if (ev := view.lastDragEvent) {
            const target = computeTarget(metrics, posInfo, nodeInfo, null, ev);
            if (target == view.cursorPos) {
                updateOverlay(view, metrics, beforeNode == null && afterNode == null, beforeNode, afterNode, coordsAtPos);
            } else {
                setCursor(view, target, metrics, beforeNode, afterNode, coordsAtPos);
            }
        } else {
            updateOverlay(view, metrics, beforeNode == null && afterNode == null, beforeNode, afterNode, coordsAtPos);
        }
    }
}

pub fn dragover(view: *DropCursorView, metrics: EditorMetrics, event: DragEvent, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect, nowMs: u64) {
    if (!metrics.editable) return;
    view.lastDragEvent = event;
    const target = computeTarget(metrics, posInfo, nodeInfo, null, event);
    if (target != null) {
        setCursor(view, target, metrics, beforeNode, afterNode, coordsAtPos);
        scheduleRemoval(view, nowMs, 5000);
    }
}

pub fn dragend(view: *DropCursorView, nowMs: u64) { scheduleRemoval(view, nowMs, 20); }
pub fn drop(view: *DropCursorView, nowMs: u64) { scheduleRemoval(view, nowMs, 20); }

pub fn dragleave(view: *DropCursorView, event: DragEvent) {
    if (!event.relatedInside) setCursor(view, null, EditorMetrics {}, null, null, null);
}

pub fn overlayClassFor(isBlock: bool): string {
    return if (isBlock) "prosemirror-dropcursor-block" else "prosemirror-dropcursor-inline";
}

pub fn isDropEventName(name: string): bool {
    return eqIgnoreCase(name, "dragover") || eqIgnoreCase(name, "dragend") ||
        eqIgnoreCase(name, "drop") || eqIgnoreCase(name, "dragleave");
}
