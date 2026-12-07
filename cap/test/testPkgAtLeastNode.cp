// Tests for at-least-node (npm/at-least-node@1.0.0)
import { test, expect } from "cap:test";
import { atLeastNode, atLeastVersion, DEFAULT_NODE_VERSION } from "at-least-node";

test("at-least-node: version comparison matrix", () => {
    expect(atLeastVersion("18.12.1", "18.12.1")).toBe(true);
    expect(atLeastVersion("18.12.2", "18.12.1")).toBe(true);
    expect(atLeastVersion("18.13.0", "18.12.9")).toBe(true);
    expect(atLeastVersion("20.0.0", "18.99.99")).toBe(true);
    expect(atLeastVersion("18.12.0", "18.12.1")).toBe(false);
    expect(atLeastVersion("18.11.9", "18.12.0")).toBe(false);
    expect(atLeastVersion("16.20.2", "18.0.0")).toBe(false);
    expect(atLeastVersion("invalid", "18.0.0")).toBe(false);
    expect(atLeastVersion("18.0.0", "invalid")).toBe(false);
});

test("at-least-node: default runtime check", () => {
    expect(atLeastNode("10.0.0")).toBe(true);
    expect(atLeastNode(DEFAULT_NODE_VERSION)).toBe(true);
    expect(atLeastNode("99.0.0")).toBe(false);
});
