// Comprehensive tests for packages/wezterm-input-types (crates.io/wezterm-input-types@0.1.0)
const std = @import("std");
import {
    PhysKeyCode,
    Modifiers,
    ModifierToStringArgs,
    UIKeyCapRendering,
    KeyboardLedStatus,
    KittyKeyboardFlags,
    WindowDecorations,
    KeyCode,
    KeyCodeKind,
    physToKeyCode,
    isAsciiControl,
    usLayoutUnshift,
    ctrlMapping,
    RawKeyEvent,
    KeyEvent,
} from "../../packages/wezterm-input-types/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testKeyCodeAndPhysKey(alloc: std.mem.Allocator): !void {
    const k_a = try KeyCode.fromStr("a");
    try assertTrue(k_a.kind == KeyCodeKind.Char && k_a.char_val == 'a');
    try assertTrue(k_a.toPhys().? == PhysKeyCode.A);

    const k_enter = try KeyCode.fromStr("Enter");
    try assertTrue(k_enter.kind == KeyCodeKind.Char && k_enter.char_val == '\r');

    const k_f12 = try KeyCode.fromStr("F12");
    try assertTrue(k_f12.kind == KeyCodeKind.Function && k_f12.num_val == 12);
    const f12_s = try k_f12.toString(alloc);
    defer alloc.free(f12_s);
    try assertEqStr(f12_s, "F12");

    const k_np = try KeyCode.fromStr("Numpad7");
    try assertTrue(k_np.kind == KeyCodeKind.Numpad && k_np.num_val == 7);

    const phys_lshift = try PhysKeyCode.fromStr("LeftShift");
    try assertTrue(phys_lshift.isModifier());
    try assertTrue(physToKeyCode(phys_lshift).kind == KeyCodeKind.LeftShift);

    const comp1 = KeyCode.composed("x");
    try assertTrue(comp1.kind == KeyCodeKind.Char && comp1.char_val == 'x');
    const comp2 = KeyCode.composed("ab");
    try assertTrue(comp2.kind == KeyCodeKind.Composed);

    try assertTrue(usLayoutUnshift('!') == '1');
    try assertTrue(usLayoutUnshift('A') == 'a');
    try assertTrue(ctrlMapping('c').? == 0x03);
    try assertTrue(isAsciiControl(0x03).? == 'c');
}

fn testModifiersAndWindowDecorations(alloc: std.mem.Allocator): !void {
    const mods = try Modifiers.fromStr("CTRL | SHIFT | OPT");
    try assertTrue(mods.contains(Modifiers.CTRL));
    try assertTrue(mods.contains(Modifiers.SHIFT));
    try assertTrue(mods.contains(Modifiers.ALT));
    try assertTrue(mods.encodeXterm() == 7);

    const s_default = try mods.toString(alloc);
    defer alloc.free(s_default);
    try assertEqStr(s_default, "SHIFT|ALT|CTRL");

    const s_emacs = try mods.toStringWithSeparator(alloc, ModifierToStringArgs {
        separator: "-",
        want_none: false,
        ui_key_cap_rendering: UIKeyCapRendering.Emacs,
    });
    defer alloc.free(s_emacs);
    try assertEqStr(s_emacs, "S-M-C");

    const deco = try WindowDecorations.fromStr("TITLE | RESIZE | INTEGRATED_BUTTONS");
    const dec_str = try deco.toString(alloc);
    defer alloc.free(dec_str);
    try assertEqStr(dec_str, "TITLE|RESIZE|INTEGRATED_BUTTONS");

    let leds = KeyboardLedStatus.fromBits(KeyboardLedStatus.CAPS_LOCK | KeyboardLedStatus.NUM_LOCK);
    const led_s = try leds.toString(alloc);
    defer alloc.free(led_s);
    try assertEqStr(led_s, "CAPS_LOCK|NUM_LOCK");
}

fn testKeyEventAndKittyEncoding(alloc: std.mem.Allocator): !void {
    // Normalize shift
    let ev1 = KeyEvent.init(KeyCode.fromChar('c'), Modifiers.fromBits(Modifiers.SHIFT | Modifiers.CTRL), true);
    ev1.normalizeShift();
    try assertTrue(ev1.key.char_val == 'C');
    try assertTrue(!ev1.modifiers.contains(Modifiers.SHIFT));
    try assertTrue(ev1.modifiers.contains(Modifiers.CTRL));

    // Normalize ctrl
    let ev2 = KeyEvent.init(KeyCode.fromChar(0x03), Modifiers.fromBits(Modifiers.CTRL), true);
    ev2.normalizeCtrl();
    try assertTrue(ev2.key.char_val == 'c');

    // Kitty protocol: Ctrl+a with DISAMBIGUATE_ESCAPE_CODES -> \x1b[97;5u
    const ev_ctrl_a = KeyEvent.init(KeyCode.fromChar('a'), Modifiers.fromBits(Modifiers.CTRL), true);
    const kitty_ctrl_a = try ev_ctrl_a.encodeKitty(alloc, KittyKeyboardFlags.fromBits(KittyKeyboardFlags.DISAMBIGUATE_ESCAPE_CODES));
    defer alloc.free(kitty_ctrl_a);
    try assertEqStr(kitty_ctrl_a, "\x1b[97;5u");

    // Kitty protocol: F1 with REPORT_EVENT_TYPES key release -> \x1b[11;1:3~
    const ev_f1_up = KeyEvent.init(KeyCode.fromFunction(1), Modifiers.empty(), false);
    const kitty_f1_up = try ev_f1_up.encodeKitty(alloc, KittyKeyboardFlags.fromBits(KittyKeyboardFlags.REPORT_EVENT_TYPES));
    defer alloc.free(kitty_f1_up);
    try assertEqStr(kitty_f1_up, "\x1b[11;1:3~");

    // Kitty protocol: UpArrow with Shift -> \x1b[1;2A
    const ev_up = KeyEvent.init(KeyCode.named(KeyCodeKind.UpArrow), Modifiers.fromBits(Modifiers.SHIFT), true);
    const kitty_up = try ev_up.encodeKitty(alloc, KittyKeyboardFlags.fromBits(KittyKeyboardFlags.DISAMBIGUATE_ESCAPE_CODES));
    defer alloc.free(kitty_up);
    try assertEqStr(kitty_up, "\x1b[1;2A");

    // Win32 input mode
    let raw = RawKeyEvent.init(KeyCode.fromChar('a'), Modifiers.empty(), true);
    raw.raw_code = 65;
    raw.scan_code = 30;
    let ev_w32 = KeyEvent.init(KeyCode.fromChar('a'), Modifiers.empty(), true);
    ev_w32.raw = raw;
    const w32 = (try ev_w32.encodeWin32InputMode(alloc)).?;
    defer alloc.free(w32);
    try assertEqStr(w32, "\x1b[65;30;97;1;0;1_");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testKeyCodeAndPhysKey(alloc);
    try testModifiersAndWindowDecorations(alloc);
    try testKeyEventAndKittyEncoding(alloc);
    std.debug.print("PASS: testPkgWeztermInputTypes\n", .{});
}
