// Cytoscape Core Instance: unified graph controller wiring store, styles, events, animations, layouts, viewport, and renderer
// Ported from cytoscape/src/core/{index, add-remove, data, events, layout, style, search}.mjs
const std = @import("std");
import { VERSION, PropertyMap, Value } from "./util.cp";
import { Point, BoundingBox } from "./math.cp";
import { CyEventEmitter, EventCallback } from "./emitter.cp";
import { CytoscapeEvent } from "./event.cp";
import { AnimationManager, AnimationOptions } from "./animation.cp";
import { StyleSheet } from "./styleSheet.cp";
import { GraphStore, Element, ElementGroup, ElementSpec, NO_ELEM } from "./element.cp";
import { applyStyleSheetToElement, updateAllStyles } from "./selectorMatching.cp";
import { Collection } from "./collection.cp";
import { collectionBoundingBox, BoundingBoxOptions } from "./collectionDimensions.cp";
import { Viewport } from "./coreViewport.cp";
import { exportCytoscapeJson, exportDot, exportGraphML } from "./coreExport.cp";
import { RendererBase, HitTestResult } from "./rendererBase.cp";
import { DrawCommandList, renderToDrawCommands, renderToSvg } from "./rendererCanvas.cp";
import { LayoutRunStats, LayoutBounds } from "./layoutBase.cp";
import { runNullLayout, NullLayoutOptions } from "./layoutNull.cp";
import { runPresetLayout, PresetLayoutOptions } from "./layoutPreset.cp";
import { runRandomLayout, RandomLayoutOptions } from "./layoutRandom.cp";
import { runGridLayout, GridLayoutOptions } from "./layoutGrid.cp";
import { runCircleLayout, CircleLayoutOptions } from "./layoutCircle.cp";
import { runConcentricLayout, ConcentricLayoutOptions } from "./layoutConcentric.cp";
import { runBreadthfirstLayout, BreadthfirstLayoutOptions } from "./layoutBreadthfirst.cp";
import { runCoseLayout, CoseLayoutOptions } from "./layoutCose.cp";

pub struct CytoscapeOptions {
    pub width: f64 = 800.0,
    pub height: f64 = 600.0,
    pub headless: bool = true,
    pub styleCss: []const u8 = "",
    pub zoom: f64 = 1.0,
    pub pan: Point = Point.zero(),
    pub minZoom: f64 = 1e-50,
    pub maxZoom: f64 = 1e50,
    pub zoomingEnabled: bool = true,
    pub panningEnabled: bool = true,
    pub boxSelectionEnabled: bool = true,
}

pub struct Cytoscape {
    pub allocator: std.mem.Allocator,
    pub store: GraphStore = GraphStore.init(),
    pub stylesheet: StyleSheet = StyleSheet.init(),
    pub emitter: CyEventEmitter = CyEventEmitter.init(),
    pub animations: AnimationManager = AnimationManager.init(),
    pub viewport: Viewport = Viewport.init(800.0, 600.0),
    pub renderer: RendererBase = RendererBase.init(true),
    pub coreData: PropertyMap = PropertyMap.init(),
    pub coreScratch: PropertyMap = PropertyMap.init(),
    pub mounted: bool = false,
    pub isDestroyed: bool = false,

    pub static fn init(allocator: std.mem.Allocator, opts: CytoscapeOptions): !Cytoscape {
        let cy = Cytoscape{
            allocator: allocator,
            store: GraphStore.init(),
            stylesheet: StyleSheet.init(),
            emitter: CyEventEmitter.init(),
            animations: AnimationManager.init(),
            viewport: Viewport.init(opts.width, opts.height),
            renderer: RendererBase.init(opts.headless),
            coreData: PropertyMap.init(),
            coreScratch: PropertyMap.init(),
            mounted: !opts.headless,
            isDestroyed: false,
        };
        errdefer cy.deinit();

        cy.viewport.minZoomLevel = opts.minZoom;
        cy.viewport.maxZoomLevel = opts.maxZoom;
        cy.viewport.zoomingEnabled = opts.zoomingEnabled;
        cy.viewport.panningEnabled = opts.panningEnabled;
        cy.viewport.boxSelectionEnabled = opts.boxSelectionEnabled;
        * = cy.viewport.setZoom(opts.zoom, null);
        * = cy.viewport.setPan(opts.pan);

        try cy.stylesheet.resetToDefault(allocator);
        if (opts.styleCss.len > 0) {
            try cy.stylesheet.fromString(allocator, opts.styleCss);
        }
        return cy;
    }

    pub fn deinit(*_) {
        _.destroy();
        _.store.deinit(_.allocator);
        _.stylesheet.deinit(_.allocator);
        _.emitter.deinit(_.allocator);
        _.animations.deinit(_.allocator);
        _.coreData.deinit(_.allocator);
        _.coreScratch.deinit(_.allocator);
    }

    pub fn version(): []const u8 {
        return VERSION;
    }

    pub fn headless(): bool {
        return _.renderer.headless;
    }

    pub fn mount(*_) {
        _.mounted = true;
        _.renderer.headless = false;
    }

    pub fn unmount(*_) {
        _.mounted = false;
        _.renderer.headless = true;
    }

    pub fn destroyed(): bool {
        return _.isDestroyed;
    }

    pub fn destroy(*_) {
        if (!_.isDestroyed) {
            * = _.emitter.emitSimple(_.allocator, "destroy") catch 0;
            _.animations.stopAll(true, false);
            _.isDestroyed = true;
        }
    }

    // -----------------------------------------------------------------------
    // Element CRUD & Queries
    // -----------------------------------------------------------------------

    pub fn addNode(*_, id: []const u8, pos: Point): !usize {
        const idx = try _.store.addNode(_.allocator, id, pos, "", "");
        try applyStyleSheetToElement(_.allocator, &_.store, &_.stylesheet, idx);
        _.renderer.invalidate();
        if (_.store.batchDepth == 0) {
            let ev = CytoscapeEvent.initForElement("add", idx);
            defer ev.deinit(_.allocator);
            * = try _.emitter.emit(_.allocator, &ev);
        }
        return idx;
    }

    pub fn addChildNode(*_, id: []const u8, parentId: []const u8, pos: Point, classes: []const u8): !usize {
        const idx = try _.store.addNode(_.allocator, id, pos, parentId, classes);
        try applyStyleSheetToElement(_.allocator, &_.store, &_.stylesheet, idx);
        _.renderer.invalidate();
        return idx;
    }

    pub fn addEdge(*_, id: []const u8, sourceId: []const u8, targetId: []const u8): !usize {
        const idx = try _.store.addEdge(_.allocator, id, sourceId, targetId, "");
        try applyStyleSheetToElement(_.allocator, &_.store, &_.stylesheet, idx);
        _.renderer.invalidate();
        if (_.store.batchDepth == 0) {
            let ev = CytoscapeEvent.initForElement("add", idx);
            defer ev.deinit(_.allocator);
            * = try _.emitter.emit(_.allocator, &ev);
        }
        return idx;
    }

    pub fn add(*_, spec: ElementSpec): !usize {
        const idx = try _.store.addElementSpec(_.allocator, spec);
        try applyStyleSheetToElement(_.allocator, &_.store, &_.stylesheet, idx);
        _.renderer.invalidate();
        return idx;
    }

    pub fn removeById(*_, id: []const u8): bool {
        const idx = _.store.getIndexById(id) orelse return false;
        const ok = _.store.removeElement(idx);
        if (ok) _.renderer.invalidate();
        return ok;
    }

    pub fn restoreByIdx(*_, idx: usize): !bool {
        const ok = try _.store.restoreElement(_.allocator, idx);
        if (ok) _.renderer.invalidate();
        return ok;
    }

    pub fn getElementById(id: []const u8): usize? {
        return _.store.getIndexById(id);
    }

    pub fn elements(): !Collection {
        return try Collection.allActive(_.allocator, &_.store);
    }

    pub fn nodes(): !Collection {
        return try Collection.allNodes(_.allocator, &_.store);
    }

    pub fn edges(): !Collection {
        return try Collection.allEdges(_.allocator, &_.store);
    }

    pub fn filter(selectorStr: []const u8): !Collection {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try all.filter(_.allocator, &_.store, selectorStr);
    }

    pub fn nodeCount(): usize {
        return _.store.activeNodeCount;
    }

    pub fn edgeCount(): usize {
        return _.store.activeEdgeCount;
    }

    // -----------------------------------------------------------------------
    // Batching & Stylesheet
    // -----------------------------------------------------------------------

    pub fn startBatch(*_) {
        _.store.batchDepth += 1;
    }

    pub fn endBatch(*_) {
        if (_.store.batchDepth > 0) _.store.batchDepth -= 1;
        if (_.store.batchDepth == 0) {
            * = updateAllStyles(_.allocator, &_.store, &_.stylesheet) catch {};
            _.renderer.invalidate();
        }
    }

    pub fn setStyleCss(*_, css: []const u8): !void {
        try _.stylesheet.fromString(_.allocator, css);
        try updateAllStyles(_.allocator, &_.store, &_.stylesheet);
        _.renderer.invalidate();
    }

    pub fn updateStyle(*_): !void {
        try updateAllStyles(_.allocator, &_.store, &_.stylesheet);
        _.renderer.invalidate();
    }

    // -----------------------------------------------------------------------
    // Viewport Delegation
    // -----------------------------------------------------------------------

    pub fn zoom(): f64 {
        return _.viewport.zoomLevel;
    }

    pub fn setZoom(*_, level: f64): bool {
        const ok = _.viewport.setZoom(level, null);
        if (ok) {
            * = _.emitter.emitSimple(_.allocator, "zoom") catch 0;
            * = _.emitter.emitSimple(_.allocator, "viewport") catch 0;
        }
        return ok;
    }

    pub fn pan(): Point {
        return _.viewport.panPos;
    }

    pub fn setPan(*_, p: Point): bool {
        const ok = _.viewport.setPan(p);
        if (ok) {
            * = _.emitter.emitSimple(_.allocator, "pan") catch 0;
            * = _.emitter.emitSimple(_.allocator, "viewport") catch 0;
        }
        return ok;
    }

    pub fn fit(*_, padding: f64): !bool {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        const bb = collectionBoundingBox(&_.store, &all, BoundingBoxOptions{});
        return _.viewport.fitBox(bb, padding);
    }

    pub fn center(*_): !bool {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        const bb = collectionBoundingBox(&_.store, &all, BoundingBoxOptions{});
        return _.viewport.centerBox(bb);
    }

    pub fn reset(*_): bool {
        return _.viewport.reset();
    }

    // -----------------------------------------------------------------------
    // Events & Animations
    // -----------------------------------------------------------------------

    pub fn on(*_, eventsStr: []const u8, cb: EventCallback?, ctx: usize): !u64 {
        return try _.emitter.on(_.allocator, eventsStr, "", cb, ctx);
    }

    pub fn one(*_, eventsStr: []const u8, cb: EventCallback?, ctx: usize): !u64 {
        return try _.emitter.one(_.allocator, eventsStr, "", cb, ctx);
    }

    pub fn off(*_, eventsStr: []const u8): !usize {
        return try _.emitter.off(_.allocator, eventsStr, "");
    }

    pub fn emit(*_, eventSpec: []const u8): !usize {
        return try _.emitter.emitSimple(_.allocator, eventSpec);
    }

    pub fn animateNode(*_, nodeIdx: usize, opts: AnimationOptions): !u64 {
        if (nodeIdx >= _.store.elements.items.len) return error.InvalidElement;
        _.store.elements.items[nodeIdx].animated = true;
        return try _.animations.enqueueElement(_.allocator, nodeIdx, _.store.elements.items[nodeIdx].position, opts);
    }

    pub fn stepAnimations(*_, deltaMs: f64): usize {
        const stepped = _.animations.stepAll(deltaMs);
        for (anim of _.animations.animations.items) {
            if (idx := anim.targetElementIdx) {
                if (idx < _.store.elements.items.len) {
                    if (anim.options.targetPosition != null) {
                        _.store.elements.items[idx].position = anim.currentPosition;
                    }
                    if (anim.completed()) {
                        _.store.elements.items[idx].animated = false;
                    }
                }
            } else {
                if (anim.options.targetZoom != null) _.viewport.zoomLevel = anim.currentZoom;
                if (anim.options.targetPan != null) _.viewport.panPos = anim.currentPan;
            }
        }
        return stepped;
    }

    // -----------------------------------------------------------------------
    // Built-In Layout Dispatchers
    // -----------------------------------------------------------------------

    pub fn layoutNull(*_): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runNullLayout(_.allocator, &_.store, &all, NullLayoutOptions{});
    }

    pub fn layoutPreset(*_, opts: PresetLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runPresetLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutRandom(*_, opts: RandomLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runRandomLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutGrid(*_, opts: GridLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runGridLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutCircle(*_, opts: CircleLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runCircleLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutConcentric(*_, opts: ConcentricLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runConcentricLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutBreadthfirst(*_, opts: BreadthfirstLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runBreadthfirstLayout(_.allocator, &_.store, &all, opts);
    }

    pub fn layoutCose(*_, opts: CoseLayoutOptions): !LayoutRunStats {
        let all = try _.elements();
        defer all.deinit(_.allocator);
        return try runCoseLayout(_.allocator, &_.store, &all, opts);
    }

    // -----------------------------------------------------------------------
    // Export & Headless Rendering
    // -----------------------------------------------------------------------

    pub fn json(): ![]u8 {
        return try exportCytoscapeJson(_.allocator, &_.store, _.viewport);
    }

    pub fn toDot(directed: bool): ![]u8 {
        return try exportDot(_.allocator, &_.store, directed);
    }

    pub fn toGraphML(directed: bool): ![]u8 {
        return try exportGraphML(_.allocator, &_.store, directed);
    }

    pub fn renderCommands(): !DrawCommandList {
        return try renderToDrawCommands(_.allocator, &_.store, _.viewport.zoomLevel, _.viewport.panPos);
    }

    pub fn toSvg(padding: f64): ![]u8 {
        return try renderToSvg(_.allocator, &_.store, _.viewport.widthPx, _.viewport.heightPx, padding);
    }

    pub fn hitTest(x: f64, y: f64): !HitTestResult {
        return try _.renderer.findNearestElement(_.allocator, &_.store, x, y);
    }
}
