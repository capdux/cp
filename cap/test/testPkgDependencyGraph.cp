// cap/test/testPkgDependencyGraph.cp — Tests for dependency-graph package
const std = @import("std");
import { test, expect } from "cap:test";
import { DepGraph, DepGraphOptions, DepGraphError, formatCycleError } from "dependency-graph";

test("dependency-graph: addNode, data, removeNode, size, clone", () => {
    const alloc = std.testing.allocator;
    let g = DepGraph.init(alloc, DepGraphOptions {});
    defer g.deinit();

    try g.addNode("a");
    try g.addNodeWithData("b", "beta");
    try g.addNode("a"); // duplicate no-op
    expect(g.size()).toBe(2);
    expect(g.hasNode("a")).toBe(true);
    expect(g.hasNode("c")).toBe(false);
    expect(std.mem.eql(u8, try g.getNodeData("a"), "a")).toBe(true);
    expect(std.mem.eql(u8, try g.getNodeData("b"), "beta")).toBe(true);

    try g.setNodeData("b", "BETA");
    expect(std.mem.eql(u8, try g.getNodeData("b"), "BETA")).toBe(true);

    * = try g.addDependency("a", "b");
    let cloned = try g.clone();
    defer cloned.deinit();
    expect(cloned.size()).toBe(2);

    g.removeNode("b");
    expect(g.size()).toBe(1);
    expect(cloned.size()).toBe(2);

    const missing = g.getNodeData("b");
    expect(missing == DepGraphError.NodeDoesNotExist).toBe(true);
});

test("dependency-graph: dependenciesOf, dependantsOf, overallOrder, entryNodes", () => {
    const alloc = std.testing.allocator;
    let g = DepGraph.init(alloc, DepGraphOptions {});
    defer g.deinit();

    try g.addNode("a");
    try g.addNode("b");
    try g.addNode("c");
    try g.addNode("d");
    * = try g.addDependency("a", "b");
    * = try g.addDependency("b", "c");
    * = try g.addDependency("a", "d");

    const deps = try g.dependenciesOf("a", false);
    defer alloc.free(deps);
    expect(deps.len).toBe(3);
    expect(std.mem.eql(u8, deps[0], "c")).toBe(true);
    expect(std.mem.eql(u8, deps[1], "b")).toBe(true);
    expect(std.mem.eql(u8, deps[2], "d")).toBe(true);

    const leaves = try g.dependenciesOf("a", true);
    defer alloc.free(leaves);
    expect(leaves.len).toBe(2);
    expect(std.mem.eql(u8, leaves[0], "c")).toBe(true);
    expect(std.mem.eql(u8, leaves[1], "d")).toBe(true);

    const dpts = try g.dependentsOf("c", false);
    defer alloc.free(dpts);
    expect(dpts.len).toBe(2);
    expect(std.mem.eql(u8, dpts[0], "a")).toBe(true);
    expect(std.mem.eql(u8, dpts[1], "b")).toBe(true);

    const entries = try g.entryNodes();
    defer alloc.free(entries);
    expect(entries.len).toBe(1);
    expect(std.mem.eql(u8, entries[0], "a")).toBe(true);

    const order = try g.overallOrder(false);
    defer alloc.free(order);
    expect(order.len).toBe(4);
    expect(std.mem.eql(u8, order[0], "c")).toBe(true);
    expect(std.mem.eql(u8, order[1], "b")).toBe(true);
    expect(std.mem.eql(u8, order[2], "d")).toBe(true);
    expect(std.mem.eql(u8, order[3], "a")).toBe(true);
});

test("dependency-graph: cycle detection and circular mode", () => {
    const alloc = std.testing.allocator;
    let g = DepGraph.init(alloc, DepGraphOptions {});
    defer g.deinit();

    try g.addNode("a");
    try g.addNode("b");
    try g.addNode("c");
    * = try g.addDependency("a", "b");
    * = try g.addDependency("b", "c");
    * = try g.addDependency("c", "a");

    const res = g.overallOrder(false);
    expect(res == DepGraphError.DependencyCycleFound).toBe(true);
    const msg = try formatCycleError(alloc, g.cyclePath());
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "Dependency Cycle Found: a -> b -> c -> a")).toBe(true);

    let cg = DepGraph.init(alloc, DepGraphOptions { .circular = true });
    defer cg.deinit();
    try cg.addNode("a");
    try cg.addNode("b");
    * = try cg.addDependency("a", "b");
    * = try cg.addDependency("b", "a");
    const corder = try cg.overallOrder(false);
    defer alloc.free(corder);
    expect(corder.len).toBe(2);
});
