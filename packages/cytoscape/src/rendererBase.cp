// Cytoscape Renderer Base: Spatial Hit-Testing, Box Selection, Grab/Drag State, and Viewport Projection
// Ported from cytoscape/src/extensions/renderer/base/{index, grab-state, redraw, load-listeners}.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { parseNodeShapeKind, checkPointInNodeShape } from "./rendererNodeShapes.cp";
import { computeEdgeGeometry, hitTestEdgeGeometry } from "./rendererCoordMath.cp";

pub struct HitTestResult {
    pub elementIdx: usize? = null,
    pub isNode: bool = false,
    pub isEdge: bool = false,
}

pub struct RendererBase {
    pub headless: bool = true,
    pub redrawCount: usize = 0,
    pub dirty: bool = true,
    pub grabbedNodeIdx: usize? = null,
    pub dragStartModel: Point = Point.zero(),
    pub hoverElementIdx: usize? = null,

    pub static fn init(headless: bool): RendererBase {
        return RendererBase{ headless: headless };
    }

    pub fn invalidate(*_) {
        _.dirty = true;
    }

    pub fn notifyRedraw(*_) {
        _.redrawCount += 1;
        _.dirty = false;
    }

    /// Find top-most element (highest z-order) at model coordinate `(x, y)`.
    pub fn findNearestElement(allocator: std.mem.Allocator, store: *const GraphStore, x: f64, y: f64): !HitTestResult {
        let all = try Collection.allActive(allocator, store);
        defer all.deinit(allocator);
        let sorted = try all.zsort(allocator, store);
        defer sorted.deinit(allocator);

        // Search in reverse z-order (front-most first)
        let i = sorted.ids.items.len;
        while (i > 0) {
            i -= 1;
            const idx = sorted.ids.items[i];
            const elem = &store.elements.items[idx];
            if (!elem.isVisible() || !elem.style.events) continue;

            if (elem.isNode()) {
                const shape = parseNodeShapeKind(elem.style.shape);
                const hit = try checkPointInNodeShape(
                    allocator,
                    shape,
                    x, y,
                    elem.position.x, elem.position.y,
                    elem.width, elem.height,
                    elem.style.borderWidth * 0.5,
                    elem.style.cornerRadius,
                );
                if (hit) {
                    return HitTestResult{ elementIdx: idx, isNode: true, isEdge: false };
                }
            } else {
                let geom = try computeEdgeGeometry(allocator, store, idx, 0, 1);
                defer geom.deinit(allocator);
                const threshold = @max(elem.style.lineWidth * 0.5, 4.0);
                if (hitTestEdgeGeometry(&geom, Point{ x: x, y: y }, threshold)) {
                    return HitTestResult{ elementIdx: idx, isNode: false, isEdge: true };
                }
            }
        }
        return HitTestResult{};
    }

    /// Find all active elements whose bounding box intersects `box`.
    pub fn findElementsInBox(allocator: std.mem.Allocator, store: *const GraphStore, box: BoundingBox): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < store.elements.items.len) {
            if (!store.elements.items[i].removed && store.elements.items[i].isVisible()) {
                const bb = store.elementBoundingBox(i);
                if (bb.intersects(box)) {
                    * = try out.addIndex(allocator, i);
                }
            }
            i += 1;
        }
        return out;
    }

    /// Begin dragging a grabbable node at model position `pos`.
    pub fn startGrab(*_, store: *GraphStore, nodeIdx: usize, pos: Point): bool {
        if (nodeIdx >= store.elements.items.len || store.elements.items[nodeIdx].removed) return false;
        const elem = &store.elements.items[nodeIdx];
        if (!elem.isNode() || !elem.grabbable || elem.locked) return false;
        store.elements.items[nodeIdx].grabbed = true;
        _.grabbedNodeIdx = nodeIdx;
        _.dragStartModel = pos;
        return true;
    }

    /// Update grabbed node position during drag.
    pub fn dragMove(*_, store: *GraphStore, newModelPos: Point): bool {
        const gIdx = _.grabbedNodeIdx orelse return false;
        if (gIdx >= store.elements.items.len || store.elements.items[gIdx].locked) return false;
        const dx = newModelPos.x - _.dragStartModel.x;
        const dy = newModelPos.y - _.dragStartModel.y;
        store.elements.items[gIdx].position.x += dx;
        store.elements.items[gIdx].position.y += dy;
        _.dragStartModel = newModelPos;
        _.dirty = true;
        return true;
    }

    /// Release currently grabbed node.
    pub fn endGrab(*_, store: *GraphStore): bool {
        const gIdx = _.grabbedNodeIdx orelse return false;
        if (gIdx < store.elements.items.len) {
            store.elements.items[gIdx].grabbed = false;
        }
        _.grabbedNodeIdx = null;
        return true;
    }
}
