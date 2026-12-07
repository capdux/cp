// Tests for tiny-warning (npm/tiny-warning@1.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    warning,
    setProduction,
    isProduction,
    warningCount,
    lastWarning,
    resetWarnings,
} from "tiny-warning";

test("tiny-warning: logs warning when condition is false in dev mode", () => {
    setProduction(false);
    resetWarnings();
    expect(isProduction()).toBe(false);

    warning(true, "should not fire");
    expect(warningCount()).toBe(0);
    expect(lastWarning().len).toBe(0);

    warning(false, "deprecated api");
    expect(warningCount()).toBe(1);
    expect(std.mem.eql(u8, lastWarning(), "Warning: deprecated api")).toBe(true);
});

test("tiny-warning: suppresses warnings in production mode", () => {
    setProduction(true);
    resetWarnings();
    expect(isProduction()).toBe(true);

    warning(false, "ignored in prod");
    expect(warningCount()).toBe(0);
    expect(lastWarning().len).toBe(0);

    setProduction(false);
});
