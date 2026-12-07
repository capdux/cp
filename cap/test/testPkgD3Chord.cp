// Tests for d3-chord (npm/d3-chord@3.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TAU,
    ascending,
    descending,
    chord,
    chordDirected,
    chordTranspose,
    ribbon,
    ribbonArrow,
} from "../../packages/d3-chord/src/index.cp";

fn approx(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

test("d3-chord: undirected chord layout groups, angles, and sorting", () => {
    const alloc = std.testing.allocator;
    const matrix: [9]f64 = [
        0.0, 10.0, 5.0,
        10.0, 0.0, 15.0,
        5.0, 15.0, 0.0,
    ];
    let layout = chord();
    * = layout.padAngle(0.05).sortGroups(descending).sortChords(ascending);
    let res = try layout.compute(alloc, &matrix, 3);
    defer res.deinit(alloc);

    expect(res.groups.len).toBe(3);
    expect(res.chords.len).toBe(3);
    expect(res.groups[0].value).toBe(15.0);
    expect(res.groups[1].value).toBe(25.0);
    expect(res.groups[2].value).toBe(20.0);

    // Total group arc spans + 3 * padAngle == TAU
    let span: f64 = 0.0;
    for (i of 0..res.groups.len) {
        span += res.groups[i].endAngle - res.groups[i].startAngle;
    }
    expect(approx(span + 3.0 * 0.05, TAU, 1e-9)).toBe(true);

    // Chords sorted ascending by source.value + target.value: (5+5=10), (10+10=20), (15+15=30)
    expect(res.chords[0].source.value + res.chords[0].target.value).toBe(10.0);
    expect(res.chords[1].source.value + res.chords[1].target.value).toBe(20.0);
    expect(res.chords[2].source.value + res.chords[2].target.value).toBe(30.0);
});

test("d3-chord: directed and transpose layouts", () => {
    const alloc = std.testing.allocator;
    const matrix: [4]f64 = [
        0.0, 4.0,
        1.0, 0.0,
    ];
    let dir = chordDirected();
    let dres = try dir.compute(alloc, &matrix, 2);
    defer dres.deinit(alloc);
    expect(dres.groups.len).toBe(2);
    expect(dres.chords.len).toBe(2);
    expect(dres.groups[0].value).toBe(5.0);
    expect(dres.groups[1].value).toBe(5.0);

    let tr = chordTranspose();
    let tres = try tr.compute(alloc, &matrix, 2);
    defer tres.deinit(alloc);
    expect(tres.groups[0].value).toBe(1.0);
    expect(tres.groups[1].value).toBe(4.0);
    expect(tres.chords.len).toBe(1);
});

test("d3-chord: ribbon and ribbonArrow SVG path generation", () => {
    const alloc = std.testing.allocator;
    const matrix: [4]f64 = [
        0.0, 10.0,
        10.0, 0.0,
    ];
    let layout = chord();
    let res = try layout.compute(alloc, &matrix, 2);
    defer res.deinit(alloc);

    let rib = ribbon();
    * = rib.radius(100.0).padAngle(0.02);
    const d = try rib.path(alloc, res.chords[0]);
    defer alloc.free(d);
    expect(d.len > 10).toBe(true);
    expect(d[0] == 'M').toBe(true);
    expect(d[d.len - 1] == 'Z').toBe(true);
    expect(std.mem.indexOf(u8, d, "A100,100,") != null).toBe(true);
    expect(std.mem.indexOf(u8, d, "Q0,0,") != null).toBe(true);

    let arrow = ribbonArrow();
    * = arrow.sourceRadius(100.0).targetRadius(90.0).headRadius(12.0);
    const da = try arrow.path(alloc, res.chords[0]);
    defer alloc.free(da);
    expect(da[0] == 'M').toBe(true);
    expect(da[da.len - 1] == 'Z').toBe(true);
    expect(std.mem.indexOf(u8, da, "L") != null).toBe(true);
});
