import {
    DropCursorOptions,
    Rect,
    PosAtCoords,
    DragEvent,
    DropNodeInfo,
    EditorMetrics,
    dropCursor,
    destroy,
    computeTarget,
    dragover,
    dragend,
    drop,
    dragleave,
    tickRemoval,
    update,
    overlayClassFor,
    isDropEventName
} from "prosemirror-dropcursor";
const std = @import("std");

fn main(): !void {
    let view = dropCursor(DropCursorOptions { color: "red", width: 2.0, className: "my-drop" });
    if (view.width != 2.0) return error.BadWidth;
    if (!std.mem.eql(u8, view.color.?, "red")) return error.BadColor;
    if (!view.active) return error.NotActive;

    const metrics = EditorMetrics {
        editable: true,
        editorRect: Rect { left: 10.0, right: 810.0, top: 20.0, bottom: 620.0 },
        offsetWidth: 800.0,
        offsetHeight: 600.0,
        parentRect: Rect { left: 10.0, right: 810.0, top: 20.0, bottom: 620.0 },
        parentOffsetWidth: 800.0,
        parentOffsetHeight: 600.0,
        docVersion: 1,
        hasDraggingSlice: true,
        snappedDropPoint: 12,
    };
    const ev = DragEvent { clientX: 50.0, clientY: 100.0, relatedInside: false };
    const pos = PosAtCoords { pos: 10, inside: 0 };
    const before = DropNodeInfo { rect: Rect { left: 20.0, right: 420.0, top: 30.0, bottom: 80.0 } };
    const after = DropNodeInfo { rect: Rect { left: 20.0, right: 420.0, top: 90.0, bottom: 140.0 } };
    const coords = Rect { left: 50.0, right: 50.0, top: 80.0, bottom: 96.0 };

    dragover(&view, metrics, ev, pos, null, before, after, coords, 1000);
    if (view.cursorPos.? != 12) return error.BadSnappedPos;
    if (!view.overlay.visible || !view.overlay.isBlock) return error.ExpectedBlockOverlay;
    if (view.overlay.widthPx != 400.0) return error.BadBlockWidth;
    if (view.overlay.heightPx != 2.0) return error.BadBlockHeight;
    if (view.overlay.topPx != 64.0) return error.BadBlockTop;

    // Disabled drop cursor node returns null
    const disabledNode = DropNodeInfo { disableDropCursor: true };
    if (computeTarget(metrics, pos, disabledNode, null, ev) != null) return error.ExpectedDisabledNull;

    // Doc update refreshes overlay
    let metrics2 = metrics;
    metrics2.docVersion = 2;
    metrics2.snappedDropPoint = 15;
    update(&view, metrics2, pos, null, null, null, coords);
    if (view.cursorPos.? != 15 || view.overlay.isBlock) return error.ExpectedInlineAfterUpdate;

    // Removal schedule on drop
    drop(&view, 2000);
    if (tickRemoval(&view, 2010)) return error.TooEarly;
    if (!tickRemoval(&view, 2020)) return error.ExpectedRemoval;
    if (view.cursorPos != null || view.overlay.visible) return error.ShouldBeCleared;

    // dragend & dragleave
    dragover(&view, metrics, ev, pos, null, before, after, coords, 3000);
    dragleave(&view, DragEvent { relatedInside: false });
    if (view.cursorPos != null) return error.ExpectedClearOnLeave;

    dragend(&view, 4000);
    if (view.removalDeadlineMs.? != 4020) return error.BadDragendDeadline;

    if (!std.mem.eql(u8, overlayClassFor(true), "prosemirror-dropcursor-block")) return error.BadClass;
    if (!isDropEventName("dragover") || isDropEventName("click")) return error.BadEventName;

    destroy(&view);
    if (view.active) return error.ShouldBeInactive;
}
