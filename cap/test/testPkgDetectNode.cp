// Tests for detect-node (npm detect-node@2.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    NODE_PROCESS_TAG,
    isNode,
    isBrowserEntry,
    defaultExport,
    detectNode,
    detectBrowserEntry,
    detectNodeFromTag,
    detectNodeFromEnv,
    RuntimeInfo,
} from "../../packages/detect-node/src/index.cp";

test("1. detect-node — native runtime & browser entry constants", () => {
    expect(isNode).toBe(true);
    expect(defaultExport).toBe(true);
    expect(detectNode()).toBe(true);
    expect(isBrowserEntry).toBe(false);
    expect(detectBrowserEntry()).toBe(false);
    expect(std.mem.eql(u8, NODE_PROCESS_TAG, "[object process]")).toBe(true);
});

test("2. detect-node — Object.prototype.toString tag matching", () => {
    expect(detectNodeFromTag("[object process]")).toBe(true);
    expect(detectNodeFromTag("[object Object]")).toBe(false);
    expect(detectNodeFromTag("[object Number]")).toBe(false);
    expect(detectNodeFromTag("[object Window]")).toBe(false);
    expect(detectNodeFromTag("")).toBe(false);
});

test("3. detect-node — environment & RuntimeInfo", () => {
    expect(detectNodeFromEnv(true, "[object process]")).toBe(true);
    expect(detectNodeFromEnv(true, "[object Object]")).toBe(false);
    expect(detectNodeFromEnv(true, null)).toBe(false);
    expect(detectNodeFromEnv(false, "[object process]")).toBe(false);

    const info = RuntimeInfo.detect();
    expect(info.is_node).toBe(true);
    expect(info.is_browser).toBe(false);
    expect(std.mem.eql(u8, info.object_tag, "[object process]")).toBe(true);

    const browserInfo = RuntimeInfo.fromTag("[object Window]");
    expect(browserInfo.is_node).toBe(false);
    expect(browserInfo.is_browser).toBe(true);
});
