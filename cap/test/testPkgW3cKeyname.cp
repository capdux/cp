// Tests for w3c-keyname (npm w3c-keyname@2.2.8 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    KeyEvent,
    PlatformFlags,
    base,
    shift,
    baseKeyName,
    shiftKeyName,
    keyName,
    keyNameWithPlatform,
} from "../../packages/w3c-keyname/src/index.cp";

test("1. w3c-keyname — base and shift lookup tables (special keys, digits, F1..F24, A..Z)", () => {
    expect(std.mem.eql(u8, baseKeyName(8) ?? "", "Backspace")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(13) ?? "", "Enter")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(27) ?? "", "Escape")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(32) ?? "", " ")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(37) ?? "", "ArrowLeft")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(48) ?? "", "0")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(96) ?? "", "0")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(105) ?? "", "9")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(112) ?? "", "F1")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(123) ?? "", "F12")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(135) ?? "", "F24")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(65) ?? "", "a")).toBe(true);
    expect(std.mem.eql(u8, baseKeyName(90) ?? "", "z")).toBe(true);

    // Shift overrides
    expect(std.mem.eql(u8, shiftKeyName(48) ?? "", ")")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(49) ?? "", "!")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(65) ?? "", "A")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(90) ?? "", "Z")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(188) ?? "", "<")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(191) ?? "", "?")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(222) ?? "", "\"")).toBe(true);

    // Shift inherits base when no shift equivalent exists
    expect(std.mem.eql(u8, shiftKeyName(13) ?? "", "Enter")).toBe(true);
    expect(std.mem.eql(u8, shiftKeyName(112) ?? "", "F1")).toBe(true);
    expect(base[255] == null).toBe(true);
    expect(shift[255] == null).toBe(true);
});

test("2. w3c-keyname — keyName resolution, Edge normalization & platform quirks", () => {
    // Uses event.key directly when valid
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Enter", keyCode: 13 }), "Enter")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "", keyCode: 65, shiftKey: true }), "A")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Unidentified", keyCode: 38 }), "ArrowUp")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "", keyCode: 999 }), "Unidentified")).toBe(true);

    // Edge legacy name normalization
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Esc" }), "Escape")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Del" }), "Delete")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Left" }), "ArrowLeft")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Up" }), "ArrowUp")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Right" }), "ArrowRight")).toBe(true);
    expect(std.mem.eql(u8, keyName(KeyEvent { key: "Down" }), "ArrowDown")).toBe(true);

    // macOS Cmd+Shift ignores lowercase `.key` and uses `shift[keyCode]`
    const mac_evt = KeyEvent { key: "z", keyCode: 90, shiftKey: true, metaKey: true };
    expect(std.mem.eql(u8, keyNameWithPlatform(mac_evt, PlatformFlags { mac: true }), "Z")).toBe(true);

    // IE Shift ignores single-char `.key` and uses `shift[keyCode]`
    const ie_evt = KeyEvent { key: "1", keyCode: 49, shiftKey: true };
    expect(std.mem.eql(u8, keyNameWithPlatform(ie_evt, PlatformFlags { ie: true }), "!")).toBe(true);
});
