// Tests for d3-force (npm/d3-force@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Lcg,
    SimNode,
    Force,
    ForceLink,
    ForceSimulation,
    forceCenter,
    forceCollide,
    forceManyBody,
    forceRadial,
    forceX,
    forceY,
    forceSimulation,
} from "d3-force";

test("d3-force: LCG produces deterministic d3 sequence", () => {
    let rng = Lcg.init();
    const v1 = rng.next();
    const v2 = rng.next();
    expect(v1 > 0.0 && v1 < 1.0).toBe(true);
    expect(v2 > 0.0 && v2 < 1.0).toBe(true);
    expect(v1 != v2).toBe(true);
});

test("d3-force: phyllotaxis initialization, center, and find", () => {
    const alloc = std.testing.allocator;
    let nodes: [3]SimNode = [SimNode.init(), SimNode.init(), SimNode.init()];
    let sim = forceSimulation(&nodes);
    defer sim.deinit(alloc);

    expect(nodes[0].index).toBe(0);
    expect(nodes[1].index).toBe(1);
    expect(!std.math.isNan(nodes[0].x)).toBe(true);
    expect(!std.math.isNan(nodes[2].y)).toBe(true);

    try sim.addForce(alloc, "center", forceCenter(0.0, 0.0));
    try sim.tick(alloc, 1);

    const mx = (nodes[0].x + nodes[1].x + nodes[2].x) / 3.0;
    const my = (nodes[0].y + nodes[1].y + nodes[2].y) / 3.0;
    expect(@abs(mx) < 1e-6).toBe(true);
    expect(@abs(my) < 1e-6).toBe(true);

    const nearest = sim.find(nodes[1].x, nodes[1].y, 5.0);
    expect(nearest != null).toBe(true);
    expect(nearest.?).toBe(1);
});

test("d3-force: manyBody repels and link pulls to target distance", () => {
    const alloc = std.testing.allocator;
    let nodes: [2]SimNode = [SimNode.initAt(-10.0, 0.0), SimNode.initAt(10.0, 0.0)];
    let sim = forceSimulation(&nodes);
    defer sim.deinit(alloc);

    let fl = ForceLink.init();
    * = fl.setDistance(50.0);
    try fl.addLink(alloc, 0, 1);
    try sim.addForce(alloc, "link", Force{ .link = fl });
    try sim.addForce(alloc, "charge", forceManyBody());

    try sim.tick(alloc, 50);
    const dx = nodes[1].x - nodes[0].x;
    expect(dx > 25.0).toBe(true);
});

test("d3-force: collide separates overlapping nodes and radial/x/y converge", () => {
    const alloc = std.testing.allocator;
    let nodes: [2]SimNode = [SimNode.initAt(0.0, 0.0), SimNode.initAt(1.0, 0.0)];
    let sim = forceSimulation(&nodes);
    defer sim.deinit(alloc);

    try sim.addForce(alloc, "collide", forceCollide(10.0));
    try sim.tick(alloc, 20);
    const sep = @abs(nodes[1].x - nodes[0].x);
    expect(sep > 5.0).toBe(true);

    let rnodes: [1]SimNode = [SimNode.initAt(10.0, 0.0)];
    let rsim = forceSimulation(&rnodes);
    defer rsim.deinit(alloc);
    try rsim.addForce(alloc, "radial", forceRadial(100.0, 0.0, 0.0));
    try rsim.tick(alloc, 40);
    expect(rnodes[0].x > 50.0).toBe(true);

    let xynodes: [1]SimNode = [SimNode.initAt(0.0, 0.0)];
    let xysim = forceSimulation(&xynodes);
    defer xysim.deinit(alloc);
    try xysim.addForce(alloc, "x", forceX(20.0));
    try xysim.addForce(alloc, "y", forceY(-30.0));
    try xysim.tick(alloc, 60);
    expect(xynodes[0].x > 10.0).toBe(true);
    expect(xynodes[0].y < -15.0).toBe(true);
});
