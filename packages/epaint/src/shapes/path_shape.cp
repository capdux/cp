// packages/epaint/src/shapes/path_shape.cp — PathShape (epaint::shapes::PathShape)
const std = @import("std");
import { Pos2, Rect } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { PathStroke } from "../stroke.cp";

/// A polyline or closed convex polygon path which can be stroked and/or filled.
pub struct PathShape {
    /// Vertices of the path (filled paths prefer clockwise order).
    points: std.ArrayListUnmanaged(Pos2) = .empty,
    /// If true, connect last point back to first (required for non-transparent fill).
    closed: bool = false,
    /// Fill color (only supported for convex closed polygons).
    fill: Color32 = Color32.TRANSPARENT,
    /// Color and thickness of the outline stroke.
    stroke: PathStroke = PathStroke.NONE,

    /// Create an open polyline through `pts`.
    pub static fn line(alloc: std.mem.Allocator, pts: []const Pos2, stroke_in: PathStroke): PathShape! {
        let list: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, pts)?;
        return PathShape{
            points: list,
            closed: false,
            fill: Color32.TRANSPARENT,
            stroke: stroke_in,
        };
    }

    /// Create a closed polyline loop through `pts`.
    pub static fn closedLine(alloc: std.mem.Allocator, pts: []const Pos2, stroke_in: PathStroke): PathShape! {
        let list: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, pts)?;
        return PathShape{
            points: list,
            closed: true,
            fill: Color32.TRANSPARENT,
            stroke: stroke_in,
        };
    }

    /// Create a filled convex polygon with optional stroke.
    pub static fn convexPolygon(alloc: std.mem.Allocator, pts: []const Pos2, fill_color: Color32, stroke_in: PathStroke): PathShape! {
        let list: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, pts)?;
        return PathShape{
            points: list,
            closed: true,
            fill: fill_color,
            stroke: stroke_in,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.points.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): PathShape! {
        let list: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, _.points.items)?;
        return PathShape{
            points: list,
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
    }

    /// Visual bounding rectangle including stroke width.
    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        return Rect.fromPoints(_.points.items).expand(_.stroke.width * 0.5);
    }

    pub fn eq(other: *const PathShape): bool {
        if (_.closed != other.closed || !_.fill.eql(other.fill) || !_.stroke.eq(other.stroke)) return false;
        if (_.points.items.len != other.points.items.len) return false;
        for (i of 0.._.points.items.len) {
            if (!_.points.items[i].eq(other.points.items[i])) return false;
        }
        return true;
    }
}
