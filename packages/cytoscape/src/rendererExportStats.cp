// Cytoscape Render Scene Statistics, Ink-Ratio Diagnostics, and Multi-Page Tiled Print Planner
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { BoundingBox, Point } from "./math.cp";
import { DrawCommandList, DrawOpKind } from "./rendererCanvas.cp";

pub struct SceneRenderStats {
    pub visibleNodes: usize = 0,
    pub visibleEdges: usize = 0,
    pub hiddenElements: usize = 0,
    pub totalDrawCommands: usize = 0,
    pub fillCommands: usize = 0,
    pub strokeCommands: usize = 0,
    pub textCommands: usize = 0,
    pub sceneBounds: BoundingBox = BoundingBox.empty(),
    pub nodeAreaRatio: f64 = 0.0,
}

/// Analyze a rendered scene and command buffer for diagnostics & performance profiling.
pub fn analyzeRenderScene(store: *const GraphStore, cmds: *const DrawCommandList): SceneRenderStats {
    let stats = SceneRenderStats{
        totalDrawCommands: cmds.len(),
        fillCommands: cmds.countByKind(DrawOpKind.Fill),
        strokeCommands: cmds.countByKind(DrawOpKind.Stroke),
        textCommands: cmds.countByKind(DrawOpKind.FillText),
    };

    let nodeAreaSum: f64 = 0.0;
    let i: usize = 0;
    while (i < store.elements.items.len) {
        const elem = &store.elements.items[i];
        if (elem.removed) {
            i += 1;
            continue;
        }
        if (!elem.isVisible()) {
            stats.hiddenElements += 1;
            i += 1;
            continue;
        }
        const bb = store.elementBoundingBox(i);
        stats.sceneBounds.includeBox(bb);
        if (elem.isNode()) {
            stats.visibleNodes += 1;
            if (!elem.isParent()) {
                nodeAreaSum += elem.width * elem.height;
            }
        } else {
            stats.visibleEdges += 1;
        }
        i += 1;
    }

    const totalArea = stats.sceneBounds.area();
    if (totalArea > 1.0) {
        stats.nodeAreaRatio = nodeAreaSum / totalArea;
    }
    return stats;
}

/// Single print/export tile descriptor for splitting large graphs into high-DPI pages.
pub struct ExportTile {
    pub row: usize,
    pub col: usize,
    pub modelBox: BoundingBox,
}

/// Plan a grid of model-space tiles covering `sceneBounds` at `tileWidth x tileHeight` with optional `overlap`.
pub fn planExportTiles(
    allocator: std.mem.Allocator,
    sceneBounds: BoundingBox,
    tileWidth: f64,
    tileHeight: f64,
    overlap: f64,
): !ManagedVec<ExportTile> {
    let tiles = ManagedVec<ExportTile>.init(allocator);
    errdefer tiles.deinit();
    if (sceneBounds.isEmpty() || tileWidth <= 1.0 || tileHeight <= 1.0) return tiles;

    const stepX = @max(tileWidth - overlap, 1.0);
    const stepY = @max(tileHeight - overlap, 1.0);
    const cols = @max(@as(usize, @intFromFloat(@ceil(sceneBounds.w / stepX))), @as(usize, 1));
    const rows = @max(@as(usize, @intFromFloat(@ceil(sceneBounds.h / stepY))), @as(usize, 1));

    let r: usize = 0;
    while (r < rows) {
        let c: usize = 0;
        while (c < cols) {
            const x1 = sceneBounds.x1 + @as(f64, @floatFromInt(c)) * stepX;
            const y1 = sceneBounds.y1 + @as(f64, @floatFromInt(r)) * stepY;
            try tiles.push(ExportTile{
                row: r,
                col: c,
                modelBox: BoundingBox.fromXYWH(x1, y1, tileWidth, tileHeight),
            });
            c += 1;
        }
        r += 1;
    }
    return tiles;
}
