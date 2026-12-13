// cap/test/testPkgXkeysym.cp — Comprehensive test suite for packages/xkeysym (crates.io/xkeysym@0.2.1)

const std = @import("std");
import {
    RawKeyCode,
    RawKeysym,
    KeyCode,
    Keysym,
    CasePair,
    NO_SYMBOL,
    lookupKeysymName,
    lookupKeysymFromName,
    convertCase,
    keysym,
    KeysymTableA,
    KeysymTableB,
    KEYSYMTAB_LEN,
    keysymToUnicode,
    unicodeToKeysym,
    KEY_NoSymbol,
    KEY_BackSpace,
    KEY_Return,
    KEY_Escape,
    KEY_Home,
    KEY_Shift_L,
    KEY_F1,
    KEY_KP_Space,
    KEY_KP_Enter,
    KEY_A,
    KEY_a,
    KEY_space,
} from "../../packages/xkeysym/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    // 1. KeyCode basics
    const kc = KeyCode.fromU8(38);
    assertTrue(kc.raw() == 38, "KeyCode.fromU8");
    assertTrue(kc.equals(KeyCode.init(38)), "KeyCode.equals");

    // 2. Keysym constants & classification
    assertTrue(NO_SYMBOL.raw() == KEY_NoSymbol, "NO_SYMBOL");
    assertTrue(Keysym.init(KEY_Shift_L).isModifierKey(), "Shift_L isModifierKey");
    assertTrue(!Keysym.init(KEY_A).isModifierKey(), "A !isModifierKey");
    assertTrue(Keysym.init(KEY_F1).isFunctionKey(), "F1 isFunctionKey");
    assertTrue(Keysym.init(KEY_Home).isCursorKey(), "Home isCursorKey");
    assertTrue(Keysym.init(KEY_KP_Space).isKeypadKey(), "KP_Space isKeypadKey");
    assertTrue(Keysym.init(KEY_KP_Enter).isKeypadKey(), "KP_Enter isKeypadKey");
    assertTrue(Keysym.init(0x11000010).isPrivateKeypadKey(), "isPrivateKeypadKey");
    assertTrue(KeysymTableA.BackSpace == KEY_BackSpace, "KeysymTableA.BackSpace");
    assertTrue(KeysymTableB.Reset != 0, "KeysymTableB.Reset");

    // 3. Name <-> Keysym roundtrip
    const ret_name = Keysym.init(KEY_Return).name();
    assertTrue(ret_name != null, "Return name not null");
    assertTrue(std.mem.eql(u8, ret_name.?, "XK_Return"), "Return name == XK_Return");

    const parsed = Keysym.fromName("XK_Escape");
    assertTrue(parsed != null, "fromName XK_Escape");
    assertTrue(parsed.?.raw() == KEY_Escape, "XK_Escape raw match");

    const parsed_b = lookupKeysymFromName("osfXK_Copy");
    assertTrue(parsed_b != null, "lookupKeysymFromName osfXK_Copy");
    const name_b = lookupKeysymName(parsed_b.?);
    assertTrue(name_b != null && std.mem.eql(u8, name_b.?, "osfXK_Copy"), "roundtrip osfXK_Copy");

    // 4. Unicode <-> Keysym
    assertTrue(KEYSYMTAB_LEN == 763, "KEYSYMTAB_LEN == 763");
    const ch_a = Keysym.init(KEY_a).keyChar();
    assertTrue(ch_a != null && ch_a.? == 'a', "keyChar('a')");
    const ch_ret = Keysym.init(KEY_Return).keyChar();
    assertTrue(ch_ret != null && ch_ret.? == 0x0d, "keyChar(Return) == CR");
    const ks_a = Keysym.fromChar('a');
    assertTrue(ks_a.raw() == KEY_a, "fromChar('a')");
    const ks_euro = Keysym.fromChar(0x20AC);
    const ch_euro = ks_euro.keyChar();
    assertTrue(ch_euro != null && ch_euro.? == 0x20AC, "Euro sign roundtrip");
    const tab_u = keysymToUnicode(0x01a1);
    assertTrue(tab_u != null && tab_u.? == 0x0104, "Aogonek -> U+0104");
    const tab_k = unicodeToKeysym(0x0104);
    assertTrue(tab_k != null && tab_k.? == 0x01a1, "U+0104 -> Aogonek");

    // 5. Case conversion
    const pair = convertCase(Keysym.init(KEY_a));
    assertTrue(pair.upper.raw() == KEY_A && pair.lower.raw() == KEY_a, "convertCase a -> (A, a)");
    const pair2 = convertCase(Keysym.init(KEY_A));
    assertTrue(pair2.upper.raw() == KEY_A && pair2.lower.raw() == KEY_a, "convertCase A -> (A, a)");

    // 6. X11 keyboard mapping lookup
    let map_buf: [4]RawKeysym = std.mem.zeroes([4]RawKeysym);
    map_buf[0] = KEY_a;
    map_buf[1] = KEY_NoSymbol;
    map_buf[2] = KEY_NoSymbol;
    map_buf[3] = KEY_NoSymbol;
    const k0 = keysym(KeyCode.init(8), 0, KeyCode.init(8), 4, map_buf[0..]);
    const k1 = keysym(KeyCode.init(8), 1, KeyCode.init(8), 4, map_buf[0..]);
    assertTrue(k0 != null && k0.?.raw() == KEY_A, "keysym col 0 upper");
    assertTrue(k1 != null && k1.?.raw() == KEY_a, "keysym col 1 lower");

    std.debug.print("testPkgXkeysym: ALL PASSED\n", .{});
}
