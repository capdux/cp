// Cytoscape Core Viewport & Camera Controller (zoom, pan, fit, center, reset, extent, resize)
// Ported from cytoscape/src/core/viewport.mjs
const std = @import("std");
import { Point, BoundingBox, modelToRenderedPosition, renderedToModelPosition } from "./math.cp";
import { clampF64 } from "./util.cp";

pub enum SelectionType {
    Single,
    Additive,
}

pub struct Viewport {
    pub zoomLevel: f64 = 1.0,
    pub minZoomLevel: f64 = 1e-50,
    pub maxZoomLevel: f64 = 1e50,
    pub panPos: Point = Point.zero(),
    pub widthPx: f64 = 800.0,
    pub heightPx: f64 = 600.0,
    pub zoomingEnabled: bool = true,
    pub userZoomingEnabled: bool = true,
    pub panningEnabled: bool = true,
    pub userPanningEnabled: bool = true,
    pub boxSelectionEnabled: bool = true,
    pub selectionType: SelectionType = SelectionType.Single,
    pub autolock: bool = false,
    pub autoungrabify: bool = false,
    pub autounselectify: bool = false,

    pub static fn init(width: f64, height: f64): Viewport {
        return Viewport{
            widthPx: if (width > 0.0) width else 800.0,
            heightPx: if (height > 0.0) height else 600.0,
        };
    }

    pub fn setZoom(*_, level: f64, renderedCenter: Point?): bool {
        if (!_.zoomingEnabled) return false;
        const clamped = clampF64(level, _.minZoomLevel, _.maxZoomLevel);
        if (clamped <= 0.0) return false;

        if (rc := renderedCenter) {
            // Keep `rc` fixed in model space while zooming
            const modelPt = renderedToModelPosition(rc, _.zoomLevel, _.panPos);
            _.zoomLevel = clamped;
            _.panPos = Point{
                x: rc.x - modelPt.x * clamped,
                y: rc.y - modelPt.y * clamped,
            };
        } else {
            _.zoomLevel = clamped;
        }
        return true;
    }

    pub fn setPan(*_, p: Point): bool {
        if (!_.panningEnabled) return false;
        _.panPos = p;
        return true;
    }

    pub fn panBy(*_, delta: Point): bool {
        if (!_.panningEnabled) return false;
        _.panPos.x += delta.x;
        _.panPos.y += delta.y;
        return true;
    }

    pub fn reset(*_): bool {
        if (!_.zoomingEnabled || !_.panningEnabled) return false;
        _.zoomLevel = 1.0;
        _.panPos = Point.zero();
        return true;
    }

    /// Fit the viewport camera to display `bb` with `padding` pixels of margin.
    pub fn fitBox(*_, bb: BoundingBox, padding: f64): bool {
        if (!_.zoomingEnabled || !_.panningEnabled || bb.isEmpty()) return false;
        const availW = @max(_.widthPx - 2.0 * padding, 1.0);
        const availH = @max(_.heightPx - 2.0 * padding, 1.0);
        const zx = if (bb.w > 1e-6) availW / bb.w else _.zoomLevel;
        const zy = if (bb.h > 1e-6) availH / bb.h else _.zoomLevel;
        const newZoom = clampF64(@min(zx, zy), _.minZoomLevel, _.maxZoomLevel);
        _.zoomLevel = newZoom;
        const c = bb.center();
        _.panPos = Point{
            x: _.widthPx * 0.5 - c.x * newZoom,
            y: _.heightPx * 0.5 - c.y * newZoom,
        };
        return true;
    }

    /// Center the viewport on `bb` without changing zoom level.
    pub fn centerBox(*_, bb: BoundingBox): bool {
        if (!_.panningEnabled || bb.isEmpty()) return false;
        const c = bb.center();
        _.panPos = Point{
            x: _.widthPx * 0.5 - c.x * _.zoomLevel,
            y: _.heightPx * 0.5 - c.y * _.zoomLevel,
        };
        return true;
    }

    pub fn resize(*_, width: f64, height: f64) {
        if (width > 0.0) _.widthPx = width;
        if (height > 0.0) _.heightPx = height;
    }

    /// Visible model-space bounding box of the viewport (`cy.extent()`).
    pub fn extent(): BoundingBox {
        const p1 = renderedToModelPosition(Point.zero(), _.zoomLevel, _.panPos);
        const p2 = renderedToModelPosition(Point{ x: _.widthPx, y: _.heightPx }, _.zoomLevel, _.panPos);
        return BoundingBox.fromCoords(p1.x, p1.y, p2.x, p2.y);
    }

    pub fn modelToRendered(p: Point): Point {
        return modelToRenderedPosition(p, _.zoomLevel, _.panPos);
    }

    pub fn renderedToModel(p: Point): Point {
        return renderedToModelPosition(p, _.zoomLevel, _.panPos);
    }
}
