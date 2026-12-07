// Tests for triple-beam (npm/triple-beam@1.4.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BeamSymbol,
    LEVEL,
    MESSAGE,
    SPLAT,
    configs,
    cli,
    npm,
    syslog,
} from "../../packages/triple-beam/src/index.cp";

test("triple-beam: shared symbols LEVEL, MESSAGE, SPLAT", () => {
    expect(LEVEL.eql(BeamSymbol.forKey("level"))).toBe(true);
    expect(MESSAGE.eql(BeamSymbol.forKey("message"))).toBe(true);
    expect(SPLAT.eql(BeamSymbol.forKey("splat"))).toBe(true);
    expect(LEVEL.eql(MESSAGE)).toBe(false);
    expect(std.mem.eql(u8, LEVEL.description(), "level")).toBe(true);
    expect(std.mem.eql(u8, MESSAGE.description(), "message")).toBe(true);
    expect(std.mem.eql(u8, SPLAT.description(), "splat")).toBe(true);
});

test("triple-beam: cli config levels and colors", () => {
    expect(configs.cli.levelCount()).toBe(10);
    expect(configs.cli.colorCount()).toBe(10);
    expect(configs.cli.levelOf("error").?).toBe(0);
    expect(configs.cli.levelOf("warn").?).toBe(1);
    expect(configs.cli.levelOf("help").?).toBe(2);
    expect(configs.cli.levelOf("data").?).toBe(3);
    expect(configs.cli.levelOf("info").?).toBe(4);
    expect(configs.cli.levelOf("debug").?).toBe(5);
    expect(configs.cli.levelOf("prompt").?).toBe(6);
    expect(configs.cli.levelOf("verbose").?).toBe(7);
    expect(configs.cli.levelOf("input").?).toBe(8);
    expect(configs.cli.levelOf("silly").?).toBe(9);
    expect(configs.cli.levelOf("nonexistent") == null).toBe(true);

    expect(std.mem.eql(u8, configs.cli.colorOf("error").?, "red")).toBe(true);
    expect(std.mem.eql(u8, configs.cli.colorOf("warn").?, "yellow")).toBe(true);
    expect(std.mem.eql(u8, configs.cli.colorOf("help").?, "cyan")).toBe(true);
    expect(std.mem.eql(u8, configs.cli.colorOf("info").?, "green")).toBe(true);
    expect(std.mem.eql(u8, configs.cli.colorOf("silly").?, "magenta")).toBe(true);
    expect(cli.hasLevel("prompt")).toBe(true);
    expect(cli.hasLevel("emerg")).toBe(false);
});

test("triple-beam: npm config levels and colors", () => {
    expect(configs.npm.levelCount()).toBe(7);
    expect(configs.npm.levelOf("error").?).toBe(0);
    expect(configs.npm.levelOf("warn").?).toBe(1);
    expect(configs.npm.levelOf("info").?).toBe(2);
    expect(configs.npm.levelOf("http").?).toBe(3);
    expect(configs.npm.levelOf("verbose").?).toBe(4);
    expect(configs.npm.levelOf("debug").?).toBe(5);
    expect(configs.npm.levelOf("silly").?).toBe(6);

    expect(std.mem.eql(u8, npm.colorOf("http").?, "green")).toBe(true);
    expect(std.mem.eql(u8, npm.colorOf("verbose").?, "cyan")).toBe(true);
    expect(std.mem.eql(u8, npm.colorOf("debug").?, "blue")).toBe(true);
    expect(std.mem.eql(u8, npm.levelNameByValue(3).?, "http")).toBe(true);
});

test("triple-beam: syslog config levels and colors", () => {
    expect(configs.syslog.levelCount()).toBe(8);
    expect(configs.syslog.levelOf("emerg").?).toBe(0);
    expect(configs.syslog.levelOf("alert").?).toBe(1);
    expect(configs.syslog.levelOf("crit").?).toBe(2);
    expect(configs.syslog.levelOf("error").?).toBe(3);
    expect(configs.syslog.levelOf("warning").?).toBe(4);
    expect(configs.syslog.levelOf("notice").?).toBe(5);
    expect(configs.syslog.levelOf("info").?).toBe(6);
    expect(configs.syslog.levelOf("debug").?).toBe(7);

    expect(std.mem.eql(u8, syslog.colorOf("emerg").?, "red")).toBe(true);
    expect(std.mem.eql(u8, syslog.colorOf("alert").?, "yellow")).toBe(true);
    expect(std.mem.eql(u8, syslog.colorOf("notice").?, "yellow")).toBe(true);
    expect(std.mem.eql(u8, syslog.colorOf("info").?, "green")).toBe(true);
    expect(std.mem.eql(u8, syslog.colorOf("debug").?, "blue")).toBe(true);

    const lookedUp = configs.byName("syslog").?;
    expect(lookedUp.levelOf("crit").?).toBe(2);
    expect(configs.byName("unknown") == null).toBe(true);
});
