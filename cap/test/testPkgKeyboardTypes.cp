// cap/test/testPkgKeyboardTypes.cp — Comprehensive tests for keyboard-types package
import { test, expect } from "cap:test";
import {
    Code,
    NamedKey,
    Modifiers,
    Location,
    KeyState,
    Key,
    CompositionState,
    CompositionEvent,
    KeyboardEvent,
    Shortcut,
    ShortcutMatcher,
    KeyInputState,
    normalisedKeyValue,
    keyCode,
    keyLocation,
    isShiftedCharacter,
    sendKeys,
} from "keyboard-types";

const std = @import("std");

test("keyboard-types: Code, NamedKey, Location, KeyState, Modifiers", () => {
    expect(std.mem.eql(u8, Code.KeyA.toStr(), "KeyA")).toBe(true);
    expect(Code.fromStr("KeyA") == Code.KeyA).toBe(true);
    expect(Code.fromStr("NumpadEnter") == Code.NumpadEnter).toBe(true);
    expect(Code.NumpadEnter.isNumpad()).toBe(true);
    expect(Code.F12.isFunctionKey()).toBe(true);
    expect(Code.fromStr("NonExistent") == null).toBe(true);

    expect(std.mem.eql(u8, NamedKey.Enter.toStr(), "Enter")).toBe(true);
    expect(NamedKey.fromStr("Escape") == NamedKey.Escape).toBe(true);
    expect(NamedKey.fromStr("ArrowUp") == NamedKey.ArrowUp).toBe(true);

    expect(Location.fromU32(3) == Location.Numpad).toBe(true);
    expect(Location.Right.toU32() == 2).toBe(true);
    expect(KeyState.Down.isDown() && !KeyState.Down.isUp()).toBe(true);
    expect(std.mem.eql(u8, KeyState.Up.domEventName(), "keyup")).toBe(true);

    let mods = Modifiers.CONTROL.unionWith(Modifiers.SHIFT);
    expect(mods.ctrl() && mods.shift() && !mods.alt() && !mods.meta()).toBe(true);
    let mbuf: [64]u8 = undefined;
    expect(std.mem.eql(u8, mods.formatInto(&mbuf), "Ctrl+Shift")).toBe(true);
});

test("keyboard-types: Key, KeyboardEvent, CompositionEvent, and ShortcutMatcher", () => {
    const k_enter = Key.fromStr("Enter");
    expect(k_enter.isNamed() && k_enter.asNamed().? == NamedKey.Enter).toBe(true);

    const k_a = Key.fromStr("a");
    expect(k_a.isCharacter() && std.mem.eql(u8, k_a.asCharacter().?, "a")).toBe(true);
    expect(k_a.eqlIgnoreAsciiCase(Key.character("A"))).toBe(true);

    const ev = KeyboardEvent.keyDown(Key.character("c"), Code.KeyC)
        .withModifiers(Modifiers.CONTROL);
    expect(ev.isDown() && ev.modifiers.ctrl()).toBe(true);

    const sc = Shortcut.parse("Ctrl+C").?;
    expect(sc.matchesEvent(ev)).toBe(true);

    let matcher = ShortcutMatcher<u32>.fromEvent(ev);
    * = matcher
        .shortcut(Modifiers.EMPTY, Key.named(NamedKey.Tab), 1)
        .shortcut(Modifiers.CONTROL, Key.character("C"), 42)
        .optionalShortcut(false, Modifiers.META, Key.character("Q"), 99);
    expect(matcher.isMatched()).toBe(true);
    expect(matcher.result().? == 42).toBe(true);
    expect(matcher.otherwise(0).? == 42).toBe(true);

    // CompositionEvent
    const comp = CompositionEvent.update("nihon");
    expect(comp.state == CompositionState.Update).toBe(true);
    expect(std.mem.eql(u8, comp.data, "nihon")).toBe(true);
});

test("keyboard-types: WebDriver KeyInputState and sendKeys", () => {
    expect(normalisedKeyValue(0xE006, "").asNamed().? == NamedKey.Enter).toBe(true);
    expect(keyCode(0xE050) == Code.ShiftRight).toBe(true);
    expect(keyLocation(0xE050) == Location.Right).toBe(true);
    expect(keyLocation(0xE029) == Location.Numpad).toBe(true);
    expect(isShiftedCharacter('A')).toBe(true);
    expect(!isShiftedCharacter('a')).toBe(true);

    let state = KeyInputState.init();
    const ev_a = state.dispatchKeydown('a', "a");
    expect(ev_a.state == KeyState.Down && ev_a.code == Code.KeyA && !ev_a.repeat).toBe(true);

    const ev_shift = state.dispatchKeydown(0xE050, "");
    expect(ev_shift.key.asNamed().? == NamedKey.Shift).toBe(true);
    expect(ev_shift.code == Code.ShiftRight && ev_shift.location == Location.Right).toBe(true);
    expect(ev_shift.modifiers.shift()).toBe(true);

    const up_shift = state.dispatchKeyup(0xE050, "");
    expect(up_shift != null && !up_shift.?.modifiers.shift()).toBe(true);

    let seq = sendKeys("Hi");
    defer seq.deinit();
    // 'H' => ShiftDown + HDown + HUp + ShiftUp (4), 'i' => iDown + iUp (2) => 6 events
    expect(seq.len == 6).toBe(true);
});
