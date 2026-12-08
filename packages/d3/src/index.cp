// Source: npm/d3@7.9.2 (https://github.com/d3/d3, ISC) | Upstream LOC: 35 -> CP LOC: 36 (102.9%)
const std = @import("std");
import * as array from "d3-array";
import * as axis from "d3-axis";
import * as chord from "d3-chord";
import * as contour from "d3-contour";
import * as delaunay from "d3-delaunay";
import * as dsv from "d3-dsv";
import * as ease from "d3-ease";
import * as fetch from "d3-fetch";
import * as force from "d3-force";
import * as format from "d3-format";
import * as hierarchy from "d3-hierarchy";
import * as interpolate from "d3-interpolate";
import * as path from "d3-path";
import * as polygon from "d3-polygon";
import * as random from "d3-random";
import * as scale from "d3-scale";
import * as shape from "d3-shape";
import * as time from "d3-time";
import * as timeFormat from "d3-time-format";

pub const version: []const u8 = "7.9.2";

export {
    array, axis, chord, contour, delaunay,
    dsv, ease, fetch, force, format,
    hierarchy, interpolate, path, polygon, random,
    scale, shape, time, timeFormat,
};

pub fn hasModule(name: []const u8): bool {
    const mods: [19][]const u8 = ["d3-array", "d3-axis", "d3-chord", "d3-contour", "d3-delaunay", "d3-dsv", "d3-ease", "d3-fetch", "d3-force", "d3-format", "d3-hierarchy", "d3-interpolate", "d3-path", "d3-polygon", "d3-random", "d3-scale", "d3-shape", "d3-time", "d3-time-format"];
    for (m of mods) { if (std.mem.eql(u8, m, name)) return true; }
    return false;
}
