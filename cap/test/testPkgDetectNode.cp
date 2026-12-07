// Tests for detect-node (npm detect-node@2.1.0 1:1 port)

import { test, expect } from "cap:test";
import {
    isNode,
    isBrowserEntry,
    detectNodeFromTag,
} from "../../packages/detect-node/src/index.cp";

test("1. detect-node — native runtime & browser entry constants", () => {
    expect(isNode).toBe(true);
    expect(isBrowserEntry).toBe(false);
});

test("2. detect-node — Object.prototype.toString tag matching", () => {
    expect(detectNodeFromTag("[object process]")).toBe(true);
    expect(detectNodeFromTag("[object Object]")).toBe(false);
    expect(detectNodeFromTag("[object Number]")).toBe(false);
    expect(detectNodeFromTag("[object Window]")).toBe(false);
    expect(detectNodeFromTag("")).toBe(false);
});
