// Tests for abstract-logging (npm/abstract-logging@2.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LEVELS,
    AbstractLogger,
    create,
    noop,
} from "abstract-logging";

test("abstract-logging: all no-op log methods and child work", () => {
    const log = create();
    log.fatal("fatal msg");
    log.err("error msg");
    log.warn("warn msg");
    log.info("info msg");
    log.debug("debug msg");
    log.trace("trace msg");
    noop("noop msg");

    const child_log = log.child("sub");
    child_log.info("child info");
    expect(log.levels.len).toBe(6);
    expect(std.mem.eql(u8, LEVELS[0], "fatal")).toBe(true);
    expect(std.mem.eql(u8, LEVELS[1], "error")).toBe(true);
    expect(std.mem.eql(u8, LEVELS[5], "trace")).toBe(true);
});
