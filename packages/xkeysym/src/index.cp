// Source: crates.io/xkeysym@0.2.1 (https://github.com/notgull/xkeysym, MIT OR Apache-2.0 OR Zlib) | Upstream LOC: 14113 -> CP LOC: 11993 (85.0%)
//
// Pure CP 1:1 port of crates.io/xkeysym@0.2.1 (X11 keysym constants, name lookup, Unicode mapping & keyboard mapping)

export {
    RawKeyCode, RawKeysym, KeyCode, Keysym, CasePair, NO_SYMBOL,
    lookupKeysymName, lookupKeysymFromName, convertCase, keysym,
} from "./core.cp";

export { KeysymTableA } from "./keysym_consts_part1.cp";
export { KeysymTableB } from "./keysym_consts_part2.cp";
export { KEYSYMTAB_LEN, keysymToUnicode, unicodeToKeysym } from "./unicode_tab.cp";
export { keysymNamePart1, keysymFromNamePart1 } from "./names_part1.cp";
export { keysymNamePart2, keysymFromNamePart2 } from "./names_part2.cp";
export { keysymNamePart3, keysymFromNamePart3 } from "./names_part3.cp";
export {
    KEY_NoSymbol, KEY_VoidSymbol, KEY_BackSpace, KEY_Tab, KEY_Return, KEY_Escape, KEY_Delete,
    KEY_Home, KEY_Left, KEY_Up, KEY_Right, KEY_Down, KEY_Page_Up, KEY_Page_Down, KEY_End,
    KEY_Shift_L, KEY_Shift_R, KEY_Control_L, KEY_Control_R, KEY_Alt_L, KEY_Alt_R,
    KEY_Super_L, KEY_Super_R, KEY_Caps_Lock, KEY_Num_Lock,
    KEY_F1, KEY_F2, KEY_F12, KEY_KP_Space, KEY_KP_Enter, KEY_KP_0, KEY_KP_9,
    KEY_space, KEY_A, KEY_Z, KEY_a, KEY_z, KEY_0, KEY_9,
} from "./keys_part1.cp";
