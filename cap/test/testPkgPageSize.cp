// Tests for page-size (crates.io/page_size@0.6.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_PAGE_SIZE,
    WASM_PAGE_SIZE,
    get,
    get_granularity,
    getGranularity,
    resetCache,
    isPageAligned,
    alignUp,
    alignDown,
    pageCount,
    detect_page_size,
    detect_granularity,
    wasm_get,
    wasm_get_granularity,
    stub_get,
} from "page-size";

test("page-size: get and get_granularity return valid powers of two", () => {
    resetCache();
    const ps = get();
    const gran = get_granularity();
    expect(ps >= 4096).toBe(true);
    expect(gran >= ps).toBe(true);
    expect((ps & (ps - 1)) == 0).toBe(true);
    expect((gran & (gran - 1)) == 0).toBe(true);

    // Cached repeat calls must match
    expect(get()).toBe(ps);
    expect(getGranularity()).toBe(gran);
    expect(detect_page_size()).toBe(ps);
    expect(detect_granularity()).toBe(gran);
});

test("page-size: alignment and pageCount helpers", () => {
    const ps = get();
    expect(isPageAligned(0)).toBe(true);
    expect(isPageAligned(ps)).toBe(true);
    expect(isPageAligned(ps * 3)).toBe(true);
    expect(isPageAligned(ps + 1)).toBe(false);

    expect(alignUp(0)).toBe(0);
    expect(alignUp(1)).toBe(ps);
    expect(alignUp(ps)).toBe(ps);
    expect(alignUp(ps + 1)).toBe(ps * 2);

    expect(alignDown(0)).toBe(0);
    expect(alignDown(ps - 1)).toBe(0);
    expect(alignDown(ps)).toBe(ps);
    expect(alignDown(ps + 123)).toBe(ps);

    expect(pageCount(0)).toBe(0);
    expect(pageCount(1)).toBe(1);
    expect(pageCount(ps)).toBe(1);
    expect(pageCount(ps + 1)).toBe(2);

    expect(DEFAULT_PAGE_SIZE).toBe(4096);
    expect(WASM_PAGE_SIZE).toBe(65536);
    expect(wasm_get()).toBe(65536);
    expect(wasm_get_granularity()).toBe(65536);
    expect(stub_get()).toBe(4096);
});
