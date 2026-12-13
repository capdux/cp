// packages/xkeysym/src/core.cp — KeyCode, Keysym, Classification, Unicode Conversion & Case Folding

import {
    KEY_NoSymbol, KEY_BackSpace, KEY_Clear, KEY_Return, KEY_Escape, KEY_Delete,
    KEY_Home, KEY_Select, KEY_Break, KEY_KP_Space, KEY_KP_Tab, KEY_KP_Enter,
    KEY_KP_F1, KEY_KP_F4, KEY_KP_Equal, KEY_KP_Multiply, KEY_KP_9,
    KEY_F1, KEY_F35, KEY_Shift_L, KEY_Hyper_R, KEY_ISO_Lock, KEY_ISO_Level5_Lock,
    KEY_Mode_switch, KEY_Num_Lock, KEY_space,
    KEY_A, KEY_Z, KEY_a, KEY_z,
    KEY_Agrave, KEY_Odiaeresis, KEY_agrave, KEY_odiaeresis,
    KEY_Ooblique, KEY_Thorn, KEY_oslash, KEY_thorn,
    KEY_Aogonek, KEY_aogonek, KEY_Lstroke, KEY_Sacute, KEY_lstroke, KEY_sacute,
    KEY_Scaron, KEY_Zacute, KEY_scaron, KEY_zacute,
    KEY_Zcaron, KEY_Zabovedot, KEY_zcaron, KEY_zabovedot,
    KEY_Racute, KEY_Tcedilla, KEY_racute, KEY_tcedilla,
    KEY_Hstroke, KEY_Hcircumflex, KEY_hstroke, KEY_hcircumflex,
    KEY_Gbreve, KEY_Jcircumflex, KEY_gbreve, KEY_jcircumflex,
    KEY_Cabovedot, KEY_Scircumflex, KEY_cabovedot, KEY_scircumflex,
    KEY_Rcedilla, KEY_Tslash, KEY_rcedilla, KEY_tslash,
    KEY_ENG, KEY_eng, KEY_Amacron, KEY_Umacron, KEY_amacron, KEY_umacron,
    KEY_Serbian_DJE, KEY_Serbian_DZE, KEY_Serbian_dje, KEY_Serbian_dze,
    KEY_Cyrillic_YU, KEY_Cyrillic_HARDSIGN, KEY_Cyrillic_yu, KEY_Cyrillic_hardsign,
    KEY_Greek_ALPHAaccent, KEY_Greek_OMEGAaccent, KEY_Greek_alphaaccent, KEY_Greek_omegaaccent,
    KEY_Greek_iotaaccentdieresis, KEY_Greek_upsilonaccentdieresis,
    KEY_Greek_ALPHA, KEY_Greek_OMEGA, KEY_Greek_alpha, KEY_Greek_omega,
    KEY_Greek_finalsmallsigma,
} from "./keys_part1.cp";
import { KEY_Armenian_AYB, KEY_Armenian_fe } from "./keys_part2.cp";

import { keysymNamePart1, keysymFromNamePart1 } from "./names_part1.cp";
import { keysymNamePart2, keysymFromNamePart2 } from "./names_part2.cp";
import { keysymNamePart3, keysymFromNamePart3 } from "./names_part3.cp";
import { keysymToUnicode, unicodeToKeysym } from "./unicode_tab.cp";

pub type RawKeyCode = u32;
pub type RawKeysym = u32;

pub struct KeyCode {
    pub value: RawKeyCode;

    pub static fn init(v: RawKeyCode): KeyCode {
        return KeyCode { value: v };
    }

    pub static fn fromU8(v: u8): KeyCode {
        return KeyCode { value: @as(u32, v) };
    }

    pub static fn fromU16(v: u16): KeyCode {
        return KeyCode { value: @as(u32, v) };
    }

    pub fn raw(): RawKeyCode {
        return _.value;
    }

    pub fn equals(other: KeyCode): bool {
        return _.value == other.value;
    }
}

pub fn lookupKeysymName(raw: RawKeysym): ([]const u8)? {
    if (n := keysymNamePart1(raw)) { return n; }
    if (n := keysymNamePart2(raw)) { return n; }
    return keysymNamePart3(raw);
}

pub fn lookupKeysymFromName(s: []const u8): (RawKeysym)? {
    if (v := keysymFromNamePart1(s)) { return v; }
    if (v := keysymFromNamePart2(s)) { return v; }
    return keysymFromNamePart3(s);
}

pub struct CasePair {
    pub upper: Keysym;
    pub lower: Keysym;
}

pub struct Keysym {
    pub value: RawKeysym;

    pub static fn init(v: RawKeysym): Keysym {
        return Keysym { value: v };
    }

    pub static fn noSymbol(): Keysym {
        return Keysym { value: KEY_NoSymbol };
    }

    pub static fn fromName(s: []const u8): (Keysym)? {
        if (v := lookupKeysymFromName(s)) {
            return Keysym { value: v };
        }
        return null;
    }

    pub fn raw(): RawKeysym {
        return _.value;
    }

    pub fn equals(other: Keysym): bool {
        return _.value == other.value;
    }

    pub fn name(): ([]const u8)? {
        return lookupKeysymName(_.value);
    }

    pub fn isKeypadKey(): bool {
        return _.value >= KEY_KP_Space && _.value <= KEY_KP_Equal;
    }

    pub fn isPrivateKeypadKey(): bool {
        return _.value >= 0x11000000 && _.value <= 0x1100FFFF;
    }

    pub fn isCursorKey(): bool {
        return _.value >= KEY_Home && _.value <= KEY_Select;
    }

    pub fn isPfKey(): bool {
        return _.value >= KEY_KP_F1 && _.value <= KEY_KP_F4;
    }

    pub fn isFunctionKey(): bool {
        return _.value >= KEY_F1 && _.value <= KEY_F35;
    }

    pub fn isMiscFunctionKey(): bool {
        return _.value >= KEY_Select && _.value <= KEY_Break;
    }

    pub fn isModifierKey(): bool {
        if (_.value >= KEY_Shift_L && _.value <= KEY_Hyper_R) { return true; }
        if (_.value >= KEY_ISO_Lock && _.value <= KEY_ISO_Level5_Lock) { return true; }
        return _.value == KEY_Mode_switch || _.value == KEY_Num_Lock;
    }

    pub fn keyChar(): (u21)? {
        const ks = _.value;
        if ((ks >= 0x0020 && ks <= 0x007e) || (ks >= 0x00a0 && ks <= 0x00ff)) {
            return @intCast(ks);
        }
        if (ks == KEY_KP_Space) {
            return @intCast(KEY_space & 0x7f);
        }
        if ((ks >= KEY_BackSpace && ks <= KEY_Clear)
            || (ks >= KEY_KP_Multiply && ks <= KEY_KP_9)
            || ks == KEY_Return
            || ks == KEY_Escape
            || ks == KEY_Delete
            || ks == KEY_KP_Tab
            || ks == KEY_KP_Enter
            || ks == KEY_KP_Equal)
        {
            return @intCast(ks & 0x7f);
        }
        if (ks >= 0x0100d800 && ks <= 0x0100dfff) {
            return null;
        }
        if (ks >= 0x01000000 && ks <= 0x0110ffff) {
            return @intCast(ks - 0x01000000);
        }
        if (ks <= 0xFFFF) {
            if (ucs := keysymToUnicode(@intCast(ks))) {
                return @as(u21, ucs);
            }
        }
        return null;
    }

    pub static fn fromChar(ch: u21): Keysym {
        const ucs: u32 = @as(u32, ch);
        if ((ucs >= 0x0020 && ucs <= 0x007e) || (ucs >= 0x00a0 && ucs <= 0x00ff)) {
            return Keysym.init(ucs);
        }
        if ((ucs >= (KEY_BackSpace & 0x7f) && ucs <= (KEY_Clear & 0x7f))
            || ucs == (KEY_Return & 0x7f)
            || ucs == (KEY_Escape & 0x7f))
        {
            return Keysym.init(ucs | 0xff00);
        }
        if (ucs == (KEY_Delete & 0x7f)) {
            return Keysym.init(KEY_Delete);
        }
        if ((ucs >= 0xd800 && ucs <= 0xdfff)
            || (ucs >= 0xfdd0 && ucs <= 0xfdef)
            || ucs > 0x10ffff
            || ((ucs & 0xfffe) == 0xfffe))
        {
            return Keysym.noSymbol();
        }
        if (ucs <= 0xFFFF) {
            if (ks := unicodeToKeysym(@intCast(ucs))) {
                return Keysym.init(@as(u32, ks));
            }
        }
        return Keysym.init(ucs | 0x01000000);
    }
}

pub const NO_SYMBOL: Keysym = Keysym { value: KEY_NoSymbol };

pub fn convertCase(ks: Keysym): CasePair {
    let upper: u32 = ks.value;
    let lower: u32 = ks.value;
    const v = ks.value;

    if (v >= KEY_A && v <= KEY_Z) {
        lower = lower + (KEY_a - KEY_A);
    } else if (v >= KEY_a && v <= KEY_z) {
        upper = upper - (KEY_a - KEY_A);
    } else if (v >= KEY_Agrave && v <= KEY_Odiaeresis) {
        lower = lower + (KEY_agrave - KEY_Agrave);
    } else if (v >= KEY_agrave && v <= KEY_odiaeresis) {
        upper = upper - (KEY_agrave - KEY_Agrave);
    } else if (v >= KEY_Ooblique && v <= KEY_Thorn) {
        lower = lower + (KEY_oslash - KEY_Ooblique);
    } else if (v >= KEY_oslash && v <= KEY_thorn) {
        upper = upper - (KEY_oslash - KEY_Ooblique);
    } else if (v == KEY_Aogonek) {
        lower = KEY_aogonek;
    } else if (v == KEY_aogonek) {
        upper = KEY_Aogonek;
    } else if (v >= KEY_Lstroke && v <= KEY_Sacute) {
        lower = lower + (KEY_lstroke - KEY_Lstroke);
    } else if (v >= KEY_lstroke && v <= KEY_sacute) {
        upper = upper - (KEY_lstroke - KEY_Lstroke);
    } else if (v >= KEY_Scaron && v <= KEY_Zacute) {
        lower = lower + (KEY_scaron - KEY_Scaron);
    } else if (v >= KEY_scaron && v <= KEY_zacute) {
        upper = upper - (KEY_scaron - KEY_Scaron);
    } else if (v >= KEY_Zcaron && v <= KEY_Zabovedot) {
        lower = lower + (KEY_zcaron - KEY_Zcaron);
    } else if (v >= KEY_zcaron && v <= KEY_zabovedot) {
        upper = upper - (KEY_zcaron - KEY_Zcaron);
    } else if (v >= KEY_Racute && v <= KEY_Tcedilla) {
        lower = lower + (KEY_racute - KEY_Racute);
    } else if (v >= KEY_racute && v <= KEY_tcedilla) {
        upper = upper - (KEY_racute - KEY_Racute);
    } else if (v >= KEY_Hstroke && v <= KEY_Hcircumflex) {
        lower = lower + (KEY_hstroke - KEY_Hstroke);
    } else if (v >= KEY_hstroke && v <= KEY_hcircumflex) {
        upper = upper - (KEY_hstroke - KEY_Hstroke);
    } else if (v >= KEY_Gbreve && v <= KEY_Jcircumflex) {
        lower = lower + (KEY_gbreve - KEY_Gbreve);
    } else if (v >= KEY_gbreve && v <= KEY_jcircumflex) {
        upper = upper - (KEY_gbreve - KEY_Gbreve);
    } else if (v >= KEY_Cabovedot && v <= KEY_Scircumflex) {
        lower = lower + (KEY_cabovedot - KEY_Cabovedot);
    } else if (v >= KEY_cabovedot && v <= KEY_scircumflex) {
        upper = upper - (KEY_cabovedot - KEY_Cabovedot);
    } else if (v >= KEY_Rcedilla && v <= KEY_Tslash) {
        lower = lower + (KEY_rcedilla - KEY_Rcedilla);
    } else if (v >= KEY_rcedilla && v <= KEY_tslash) {
        upper = upper - (KEY_rcedilla - KEY_Rcedilla);
    } else if (v == KEY_ENG) {
        lower = KEY_eng;
    } else if (v == KEY_eng) {
        upper = KEY_ENG;
    } else if (v >= KEY_Amacron && v <= KEY_Umacron) {
        lower = lower + (KEY_amacron - KEY_Amacron);
    } else if (v >= KEY_amacron && v <= KEY_umacron) {
        upper = upper - (KEY_amacron - KEY_Amacron);
    } else if (v >= KEY_Serbian_DJE && v <= KEY_Serbian_DZE) {
        lower = lower - (KEY_Serbian_DJE - KEY_Serbian_dje);
    } else if (v >= KEY_Serbian_dje && v <= KEY_Serbian_dze) {
        upper = upper + (KEY_Serbian_DJE - KEY_Serbian_dje);
    } else if (v >= KEY_Cyrillic_YU && v <= KEY_Cyrillic_HARDSIGN) {
        lower = lower - (KEY_Cyrillic_YU - KEY_Cyrillic_yu);
    } else if (v >= KEY_Cyrillic_yu && v <= KEY_Cyrillic_hardsign) {
        upper = upper + (KEY_Cyrillic_YU - KEY_Cyrillic_yu);
    } else if (v >= KEY_Greek_ALPHAaccent && v <= KEY_Greek_OMEGAaccent) {
        lower = lower + (KEY_Greek_alphaaccent - KEY_Greek_ALPHAaccent);
    } else if (v >= KEY_Greek_alphaaccent && v <= KEY_Greek_omegaaccent
        && v != KEY_Greek_iotaaccentdieresis && v != KEY_Greek_upsilonaccentdieresis)
    {
        upper = upper - (KEY_Greek_alphaaccent - KEY_Greek_ALPHAaccent);
    } else if (v >= KEY_Greek_ALPHA && v <= KEY_Greek_OMEGA) {
        lower = lower + (KEY_Greek_alpha - KEY_Greek_ALPHA);
    } else if (v >= KEY_Greek_alpha && v <= KEY_Greek_omega && v != KEY_Greek_finalsmallsigma) {
        upper = upper - (KEY_Greek_alpha - KEY_Greek_ALPHA);
    } else if (v >= KEY_Armenian_AYB && v <= KEY_Armenian_fe) {
        lower = lower | 1;
        upper = upper & (~@as(u32, 1));
    }

    return CasePair { upper: Keysym.init(upper), lower: Keysym.init(lower) };
}

pub fn keysym(
    keycode: KeyCode,
    column_in: u8,
    min_keycode: KeyCode,
    keysyms_per_keycode: u8,
    keysyms: []const RawKeysym,
): (Keysym)? {
    let column: u8 = column_in;
    if (column >= keysyms_per_keycode && column > 3) {
        return null;
    }
    if (keycode.value < min_keycode.value) {
        return null;
    }
    const start: usize = @as(usize, keycode.value - min_keycode.value) * @as(usize, keysyms_per_keycode);
    const end: usize = start + @as(usize, keysyms_per_keycode);
    if (end > keysyms.len) {
        return null;
    }
    const row = keysyms[start..end];
    let per: usize = @as(usize, keysyms_per_keycode);
    if (column < 4) {
        if (column >= 2) {
            while (per > 1) {
                if (row[per - 1] != KEY_NoSymbol) {
                    break;
                }
                per = per - 1;
            }
            if (per <= 2) {
                column = column % 2;
            }
        }
        const alt_column: usize = @as(usize, column | 1);
        if (per <= alt_column || row[alt_column] == KEY_NoSymbol) {
            const base_idx: usize = @as(usize, column) & (~@as(usize, 1));
            if (base_idx >= row.len) {
                return null;
            }
            const pair = convertCase(Keysym.init(row[base_idx]));
            if ((column & 1) == 0) {
                return pair.upper;
            }
            return pair.lower;
        }
    }
    const col_idx: usize = @as(usize, column);
    if (col_idx >= row.len) {
        return null;
    }
    return Keysym.init(row[col_idx]);
}
