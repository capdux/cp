// cap/test/testPkgCursorIcon.cp — Tests for cursor-icon package
const std = @import("std");
import { test, expect } from "cap:test";
import { CursorIcon, ParseError, CursorIconError, ALL_CURSOR_ICONS } from "cursor-icon";

test("cursor-icon: name, altNames, default, and fromStr", () => {
    expect(CursorIcon.default() == CursorIcon.Default).toBe(true);
    expect(std.mem.eql(u8, CursorIcon.Pointer.name(), "pointer")).toBe(true);
    expect(std.mem.eql(u8, CursorIcon.NeswResize.name(), "nesw-resize")).toBe(true);
    expect(std.mem.eql(u8, CursorIcon.DndAsk.name(), "dnd-ask")).toBe(true);
    expect(std.mem.eql(u8, CursorIcon.AllResize.name(), "all-resize")).toBe(true);

    const parsed = try CursorIcon.fromStr("pointer");
    expect(parsed == CursorIcon.Pointer).toBe(true);

    const parsed_nesw = try CursorIcon.fromStr("nesw-resize");
    expect(parsed_nesw == CursorIcon.NeswResize).toBe(true);

    const def_alts = CursorIcon.Default.altNames();
    expect(def_alts.len).toBe(4);
    expect(std.mem.eql(u8, def_alts[0], "left_ptr")).toBe(true);

    const ctx_alts = CursorIcon.ContextMenu.altNames();
    expect(ctx_alts.len).toBe(0);

    expect(ALL_CURSOR_ICONS.len).toBe(36);
    expect(std.mem.eql(u8, ParseError.message(), "failed to parse cursor icon")).toBe(true);
});
