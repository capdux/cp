// Tests for d3-axis (npm/d3-axis@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TOP,
    RIGHT,
    BOTTOM,
    LEFT,
    AxisScale,
    axisTop,
    axisRight,
    axisBottom,
    axisLeft,
} from "../../packages/d3-axis/src/index.cp";

test("d3-axis: axisBottom and axisTop domainPath and ticks", () => {
    const alloc = std.testing.allocator;
    const sc = AxisScale.linear(0.0, 100.0, 0.0, 500.0);

    let ax = axisBottom(sc);
    * = ax.ticks(5);
    let layout = try ax.render(alloc);
    defer layout.deinit(alloc);

    expect(layout.orient).toBe(BOTTOM);
    expect(std.mem.eql(u8, layout.text_anchor, "middle")).toBe(true);
    expect(std.mem.eql(u8, layout.coord_axis, "y")).toBe(true);
    expect(std.mem.eql(u8, layout.domain_path, "M0.5,6V0.5H500.5V6")).toBe(true);
    expect(layout.ticks.len).toBe(6);
    expect(layout.ticks[0].value).toBe(0.0);
    expect(layout.ticks[5].value).toBe(100.0);
    expect(layout.ticks[0].line_coord).toBe(6.0);
    expect(layout.ticks[0].text_coord).toBe(9.0);
    expect(std.mem.eql(u8, layout.ticks[0].dy, "0.71em")).toBe(true);
    expect(std.mem.eql(u8, layout.ticks[0].transform, "translate(0.5,0)")).toBe(true);

    let topAx = axisTop(sc);
    * = topAx.tickSizeOuter(0.0).offset(0.0);
    let topLayout = try topAx.render(alloc);
    defer topLayout.deinit(alloc);
    expect(topLayout.orient).toBe(TOP);
    expect(std.mem.eql(u8, topLayout.domain_path, "M0,0H500")).toBe(true);
    expect(topLayout.ticks[0].line_coord).toBe(-6.0);
    expect(std.mem.eql(u8, topLayout.ticks[0].dy, "0em")).toBe(true);
});

test("d3-axis: axisLeft and axisRight with custom tickValues and band scale", () => {
    const alloc = std.testing.allocator;
    const sc = AxisScale.linear(0.0, 10.0, 200.0, 0.0);
    const custom: [3]f64 = [0.0, 5.0, 10.0];

    let leftAx = axisLeft(sc);
    * = leftAx.tickValues(&custom).tickSize(8.0).tickPadding(4.0);
    let leftLayout = try leftAx.render(alloc);
    defer leftLayout.deinit(alloc);

    expect(leftLayout.orient).toBe(LEFT);
    expect(std.mem.eql(u8, leftLayout.text_anchor, "end")).toBe(true);
    expect(std.mem.eql(u8, leftLayout.coord_axis, "x")).toBe(true);
    expect(std.mem.eql(u8, leftLayout.domain_path, "M-8,200.5H0.5V0.5H-8")).toBe(true);
    expect(leftLayout.ticks.len).toBe(3);
    expect(leftLayout.ticks[1].position).toBe(100.5);
    expect(leftLayout.ticks[1].line_coord).toBe(-8.0);
    expect(leftLayout.ticks[1].text_coord).toBe(-12.0);
    expect(std.mem.eql(u8, leftLayout.ticks[1].dy, "0.32em")).toBe(true);
    expect(std.mem.eql(u8, leftLayout.ticks[1].transform, "translate(0,100.5)")).toBe(true);

    const bandSc = AxisScale.band(0.0, 2.0, 0.0, 100.0, 20.0, true);
    let rightAx = axisRight(bandSc);
    * = rightAx.tickValues(&custom[0..2]).offset(0.0);
    let rightLayout = try rightAx.render(alloc);
    defer rightLayout.deinit(alloc);

    expect(rightLayout.orient).toBe(RIGHT);
    expect(std.mem.eql(u8, rightLayout.text_anchor, "start")).toBe(true);
    expect(rightLayout.ticks[0].position).toBe(10.0);
});
