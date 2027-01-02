// Cytoscape Headless Canvas 2D Command Emitter & Standalone SVG Renderer
// Ported from cytoscape/src/extensions/renderer/canvas/{index, drawing-elements, drawing-nodes, drawing-edges, drawing-label-text, export-image}.mjs
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { RgbaColor } from "./colors.cp";
import { parseNodeShapeKind, nodeShapeSvgPath } from "./rendererNodeShapes.cp";
import { parseArrowShapeKind, getArrowWidth, arrowSvgPath, ArrowShapeKind } from "./rendererArrowShapes.cp";
import { computeEdgeGeometry, computeNodeLabelPosition, CurveStyleKind } from "./rendererCoordMath.cp";
import { appendXmlEscapedString } from "./util.cp";

pub enum DrawOpKind {
    Save,
    Restore,
    Translate,
    Scale,
    BeginPath,
    ClosePath,
    MoveTo,
    LineTo,
    QuadraticCurveTo,
    BezierCurveTo,
    Ellipse,
    Rect,
    Fill,
    Stroke,
    FillText,
    SetFillStyle,
    SetStrokeStyle,
    SetLineWidth,
    SetAlpha,
}

pub struct DrawCommand {
    pub kind: DrawOpKind,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub x2: f64 = 0.0,
    pub y2: f64 = 0.0,
    pub x3: f64 = 0.0,
    pub y3: f64 = 0.0,
    pub value: f64 = 0.0,
    pub color: RgbaColor = RgbaColor{},
    pub text: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
        _.text = "";
    }
}

pub struct DrawCommandList {
    pub commands: ManagedVec<DrawCommand> = ManagedVec<DrawCommand>.init(std.heap.page_allocator),

    pub static fn init(): DrawCommandList {
        return DrawCommandList{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.commands.items.len) {
            _.commands.items[i].deinit(allocator);
            i += 1;
        }
        _.commands.deinit();
    }

    pub fn len(): usize {
        return _.commands.items.len;
    }

    pub fn push(*_, allocator: std.mem.Allocator, cmd: DrawCommand): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) {
            _.commands.alloc = allocator;
        }
        try _.commands.push(cmd);
    }

    pub fn countByKind(kind: DrawOpKind): usize {
        let c: usize = 0;
        for (cmd of _.commands.items) {
            if (cmd.kind == kind) c += 1;
        }
        return c;
    }
}

/// Emit a complete headless Canvas 2D draw command list for all visible elements in z-order.
pub fn renderToDrawCommands(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    zoom: f64,
    pan: Point,
): !DrawCommandList {
    let list = DrawCommandList{ commands: ManagedVec<DrawCommand>.init(allocator) };
    errdefer list.deinit(allocator);

    try list.push(allocator, DrawCommand{ kind: DrawOpKind.Save });
    try list.push(allocator, DrawCommand{ kind: DrawOpKind.Translate, x: pan.x, y: pan.y });
    try list.push(allocator, DrawCommand{ kind: DrawOpKind.Scale, x: zoom, y: zoom });

    let all = try Collection.allActive(allocator, store);
    defer all.deinit(allocator);
    let sorted = try all.zsort(allocator, store);
    defer sorted.deinit(allocator);

    for (idx of sorted.ids.items) {
        const elem = &store.elements.items[idx];
        if (!elem.isVisible()) continue;

        if (elem.isNode()) {
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Save });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetAlpha, value: elem.style.opacity * elem.style.backgroundOpacity });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetFillStyle, color: elem.style.backgroundColor });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.BeginPath });
            const shapeKind = parseNodeShapeKind(elem.style.shape);
            if (shapeKind == @import("./rendererNodeShapes.cp").NodeShapeKind.Ellipse) {
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.Ellipse,
                    x: elem.position.x,
                    y: elem.position.y,
                    x2: elem.width * 0.5,
                    y2: elem.height * 0.5,
                });
            } else {
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.Rect,
                    x: elem.position.x - elem.width * 0.5,
                    y: elem.position.y - elem.height * 0.5,
                    x2: elem.width,
                    y2: elem.height,
                });
            }
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Fill });
            if (elem.style.borderWidth > 0.0) {
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetStrokeStyle, color: elem.style.borderColor });
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetLineWidth, value: elem.style.borderWidth });
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.Stroke });
            }
            if (elem.style.label.len > 0) {
                const lp = computeNodeLabelPosition(store, idx);
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetFillStyle, color: elem.style.color });
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.FillText,
                    x: lp.x,
                    y: lp.y,
                    text: try unsafe { allocator.dupe(u8, elem.style.label) },
                });
            }
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Restore });
        } else {
            let geom = try computeEdgeGeometry(allocator, store, idx, 0, 1);
            defer geom.deinit(allocator);
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Save });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetAlpha, value: elem.style.opacity * elem.style.lineOpacity });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetStrokeStyle, color: elem.style.lineColor });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetLineWidth, value: elem.style.lineWidth });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.BeginPath });
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.MoveTo, x: geom.startPoint.x, y: geom.startPoint.y });
            if ((geom.curveKind == CurveStyleKind.Bezier || geom.curveKind == CurveStyleKind.UnbundledBezier) && geom.controlPoints.items.len >= 1) {
                const cp = geom.controlPoints.items[0];
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.QuadraticCurveTo,
                    x: cp.x, y: cp.y,
                    x2: geom.endPoint.x, y2: geom.endPoint.y,
                });
            } else if (geom.curveKind == CurveStyleKind.Loop && geom.controlPoints.items.len >= 2) {
                const cp1 = geom.controlPoints.items[0];
                const cp2 = geom.controlPoints.items[1];
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.BezierCurveTo,
                    x: cp1.x, y: cp1.y,
                    x2: cp2.x, y2: cp2.y,
                    x3: geom.endPoint.x, y3: geom.endPoint.y,
                });
            } else {
                for (cp of geom.controlPoints.items) {
                    try list.push(allocator, DrawCommand{ kind: DrawOpKind.LineTo, x: cp.x, y: cp.y });
                }
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.LineTo, x: geom.endPoint.x, y: geom.endPoint.y });
            }
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Stroke });
            if (elem.style.label.len > 0) {
                try list.push(allocator, DrawCommand{ kind: DrawOpKind.SetFillStyle, color: elem.style.color });
                try list.push(allocator, DrawCommand{
                    kind: DrawOpKind.FillText,
                    x: geom.midpoint.x,
                    y: geom.midpoint.y,
                    text: try unsafe { allocator.dupe(u8, elem.style.label) },
                });
            }
            try list.push(allocator, DrawCommand{ kind: DrawOpKind.Restore });
        }
    }

    try list.push(allocator, DrawCommand{ kind: DrawOpKind.Restore });
    return list;
}

/// Render the entire graph as a standalone SVG 1.1 document string.
pub fn renderToSvg(allocator: std.mem.Allocator, store: *const GraphStore, width: f64, height: f64, padding: f64): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let all = try Collection.allActive(allocator, store);
    defer all.deinit(allocator);
    let sorted = try all.zsort(allocator, store);
    defer sorted.deinit(allocator);

    let bb = BoundingBox.empty();
    for (idx of sorted.ids.items) {
        bb.includeBox(store.elementBoundingBox(idx));
    }
    if (bb.isEmpty()) {
        bb = BoundingBox.fromXYWH(0.0, 0.0, width, height);
    } else {
        bb.expand(padding);
    }

    const header = try std.fmt.allocPrint(
        allocator,
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{d:.0}\" height=\"{d:.0}\" viewBox=\"{d:.2} {d:.2} {d:.2} {d:.2}\">\n",
        .{ width, height, bb.x1, bb.y1, @max(bb.w, 1.0), @max(bb.h, 1.0) },
    );
    defer { unsafe { allocator.free(header); } }
    try out.appendSlice(header);

    for (idx of sorted.ids.items) {
        const elem = &store.elements.items[idx];
        if (!elem.isVisible()) continue;

        if (elem.isNode()) {
            const shapeKind = parseNodeShapeKind(elem.style.shape);
            const pathD = try nodeShapeSvgPath(allocator, shapeKind, elem.position.x, elem.position.y, elem.width, elem.height, elem.style.cornerRadius);
            defer { unsafe { allocator.free(pathD); } }
            const fillHex = try elem.style.backgroundColor.toHex(allocator);
            defer { unsafe { allocator.free(fillHex); } }
            const strokeHex = try elem.style.borderColor.toHex(allocator);
            defer { unsafe { allocator.free(strokeHex); } }

            const line = try std.fmt.allocPrint(
                allocator,
                "  <path data-id=\"{s}\" d=\"{s}\" fill=\"{s}\" fill-opacity=\"{d:.3}\" stroke=\"{s}\" stroke-width=\"{d:.2}\" />\n",
                .{ elem.id, pathD, fillHex, elem.style.opacity * elem.style.backgroundOpacity, strokeHex, elem.style.borderWidth },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);

            if (elem.style.label.len > 0) {
                const lp = computeNodeLabelPosition(store, idx);
                const txtColor = try elem.style.color.toHex(allocator);
                defer { unsafe { allocator.free(txtColor); } }
                const openTag = try std.fmt.allocPrint(
                    allocator,
                    "  <text x=\"{d:.2}\" y=\"{d:.2}\" fill=\"{s}\" font-size=\"{d:.1}\" text-anchor=\"middle\">",
                    .{ lp.x, lp.y, txtColor, elem.style.fontSize },
                );
                defer { unsafe { allocator.free(openTag); } }
                try out.appendSlice(openTag);
                try appendXmlEscapedString(allocator, &out, elem.style.label);
                try out.appendSlice("</text>\n");
            }
        } else {
            let geom = try computeEdgeGeometry(allocator, store, idx, 0, 1);
            defer geom.deinit(allocator);
            const strokeHex = try elem.style.lineColor.toHex(allocator);
            defer { unsafe { allocator.free(strokeHex); } }

            let edgeD = OwnedBytes.init(allocator);
            const mSeg = try std.fmt.allocPrint(allocator, "M {d:.2} {d:.2} ", .{ geom.startPoint.x, geom.startPoint.y });
            defer { unsafe { allocator.free(mSeg); } }
            try edgeD.appendSlice(mSeg);

            if ((geom.curveKind == CurveStyleKind.Bezier || geom.curveKind == CurveStyleKind.UnbundledBezier) && geom.controlPoints.items.len >= 1) {
                const cp = geom.controlPoints.items[0];
                const qSeg = try std.fmt.allocPrint(allocator, "Q {d:.2} {d:.2} {d:.2} {d:.2}", .{ cp.x, cp.y, geom.endPoint.x, geom.endPoint.y });
                defer { unsafe { allocator.free(qSeg); } }
                try edgeD.appendSlice(qSeg);
            } else if (geom.curveKind == CurveStyleKind.Loop && geom.controlPoints.items.len >= 2) {
                const cp1 = geom.controlPoints.items[0];
                const cp2 = geom.controlPoints.items[1];
                const cSeg = try std.fmt.allocPrint(allocator, "C {d:.2} {d:.2} {d:.2} {d:.2} {d:.2} {d:.2}", .{ cp1.x, cp1.y, cp2.x, cp2.y, geom.endPoint.x, geom.endPoint.y });
                defer { unsafe { allocator.free(cSeg); } }
                try edgeD.appendSlice(cSeg);
            } else {
                for (cp of geom.controlPoints.items) {
                    const lSeg = try std.fmt.allocPrint(allocator, "L {d:.2} {d:.2} ", .{ cp.x, cp.y });
                    defer { unsafe { allocator.free(lSeg); } }
                    try edgeD.appendSlice(lSeg);
                }
                const eSeg = try std.fmt.allocPrint(allocator, "L {d:.2} {d:.2}", .{ geom.endPoint.x, geom.endPoint.y });
                defer { unsafe { allocator.free(eSeg); } }
                try edgeD.appendSlice(eSeg);
            }

            const line = try std.fmt.allocPrint(
                allocator,
                "  <path data-id=\"{s}\" d=\"{s}\" fill=\"none\" stroke=\"{s}\" stroke-width=\"{d:.2}\" stroke-opacity=\"{d:.3}\" />\n",
                .{ elem.id, edgeD.items, strokeHex, elem.style.lineWidth, elem.style.opacity * elem.style.lineOpacity },
            );
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);

            // Target arrow
            const tgtArrow = parseArrowShapeKind(elem.style.targetArrowShape);
            if (tgtArrow != ArrowShapeKind.None) {
                const arrowSz = getArrowWidth(elem.style.lineWidth, elem.style.arrowScale);
                const arrowD = try arrowSvgPath(allocator, tgtArrow, geom.endPoint, geom.targetAngle, arrowSz);
                defer { unsafe { allocator.free(arrowD); } }
                const arrowColor = try elem.style.targetArrowColor.toHex(allocator);
                defer { unsafe { allocator.free(arrowColor); } }
                const aLine = try std.fmt.allocPrint(allocator, "  <path d=\"{s}\" fill=\"{s}\" />\n", .{ arrowD, arrowColor });
                defer { unsafe { allocator.free(aLine); } }
                try out.appendSlice(aLine);
            }
        }
    }

    try out.appendSlice("</svg>\n");
    return try out.toOwnedSlice();
}
