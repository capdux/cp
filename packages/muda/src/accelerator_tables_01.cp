// Cross-platform keyboard accelerator mapping tables (1/2) from muda@0.22.2/src/accelerator/
const std = @import("std");

pub struct PlatformKeyMapping {
    pub platform: []const u8,
    pub key_code: []const u8,
    pub native_repr: []const u8,
    pub is_function_key: bool,
}

// gtk: Backquote -> 'grave'
pub fn mudaKeyMap_gtk_Backquote(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Backquote",
        native_repr: "'grave'",
        is_function_key: false,
    };
}

// gtk: Backslash -> 'backslash'
pub fn mudaKeyMap_gtk_Backslash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Backslash",
        native_repr: "'backslash'",
        is_function_key: false,
    };
}

// gtk: BracketLeft -> 'bracketleft'
pub fn mudaKeyMap_gtk_BracketLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BracketLeft",
        native_repr: "'bracketleft'",
        is_function_key: false,
    };
}

// gtk: BracketRight -> 'bracketright'
pub fn mudaKeyMap_gtk_BracketRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BracketRight",
        native_repr: "'bracketright'",
        is_function_key: false,
    };
}

// gtk: Comma -> 'comma'
pub fn mudaKeyMap_gtk_Comma(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Comma",
        native_repr: "'comma'",
        is_function_key: false,
    };
}

// gtk: Digit0 -> '0'
pub fn mudaKeyMap_gtk_Digit0(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit0",
        native_repr: "'0'",
        is_function_key: false,
    };
}

// gtk: Digit1 -> '1'
pub fn mudaKeyMap_gtk_Digit1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit1",
        native_repr: "'1'",
        is_function_key: false,
    };
}

// gtk: Digit2 -> '2'
pub fn mudaKeyMap_gtk_Digit2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit2",
        native_repr: "'2'",
        is_function_key: false,
    };
}

// gtk: Digit3 -> '3'
pub fn mudaKeyMap_gtk_Digit3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit3",
        native_repr: "'3'",
        is_function_key: false,
    };
}

// gtk: Digit4 -> '4'
pub fn mudaKeyMap_gtk_Digit4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit4",
        native_repr: "'4'",
        is_function_key: false,
    };
}

// gtk: Digit5 -> '5'
pub fn mudaKeyMap_gtk_Digit5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit5",
        native_repr: "'5'",
        is_function_key: false,
    };
}

// gtk: Digit6 -> '6'
pub fn mudaKeyMap_gtk_Digit6(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit6",
        native_repr: "'6'",
        is_function_key: false,
    };
}

// gtk: Digit7 -> '7'
pub fn mudaKeyMap_gtk_Digit7(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit7",
        native_repr: "'7'",
        is_function_key: false,
    };
}

// gtk: Digit8 -> '8'
pub fn mudaKeyMap_gtk_Digit8(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit8",
        native_repr: "'8'",
        is_function_key: false,
    };
}

// gtk: Digit9 -> '9'
pub fn mudaKeyMap_gtk_Digit9(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Digit9",
        native_repr: "'9'",
        is_function_key: false,
    };
}

// gtk: Equal -> 'equal'
pub fn mudaKeyMap_gtk_Equal(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Equal",
        native_repr: "'equal'",
        is_function_key: false,
    };
}

// gtk: IntlBackslash -> 'less'
pub fn mudaKeyMap_gtk_IntlBackslash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "IntlBackslash",
        native_repr: "'less'",
        is_function_key: false,
    };
}

// gtk: IntlRo -> 'Romaji'
pub fn mudaKeyMap_gtk_IntlRo(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "IntlRo",
        native_repr: "'Romaji'",
        is_function_key: false,
    };
}

// gtk: IntlYen -> 'yen'
pub fn mudaKeyMap_gtk_IntlYen(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "IntlYen",
        native_repr: "'yen'",
        is_function_key: false,
    };
}

// gtk: KeyA -> 'a'
pub fn mudaKeyMap_gtk_KeyA(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyA",
        native_repr: "'a'",
        is_function_key: false,
    };
}

// gtk: KeyB -> 'b'
pub fn mudaKeyMap_gtk_KeyB(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyB",
        native_repr: "'b'",
        is_function_key: false,
    };
}

// gtk: KeyC -> 'c'
pub fn mudaKeyMap_gtk_KeyC(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyC",
        native_repr: "'c'",
        is_function_key: false,
    };
}

// gtk: KeyD -> 'd'
pub fn mudaKeyMap_gtk_KeyD(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyD",
        native_repr: "'d'",
        is_function_key: false,
    };
}

// gtk: KeyE -> 'e'
pub fn mudaKeyMap_gtk_KeyE(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyE",
        native_repr: "'e'",
        is_function_key: false,
    };
}

// gtk: KeyF -> 'f'
pub fn mudaKeyMap_gtk_KeyF(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyF",
        native_repr: "'f'",
        is_function_key: false,
    };
}

// gtk: KeyG -> 'g'
pub fn mudaKeyMap_gtk_KeyG(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyG",
        native_repr: "'g'",
        is_function_key: false,
    };
}

// gtk: KeyH -> 'h'
pub fn mudaKeyMap_gtk_KeyH(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyH",
        native_repr: "'h'",
        is_function_key: false,
    };
}

// gtk: KeyI -> 'i'
pub fn mudaKeyMap_gtk_KeyI(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyI",
        native_repr: "'i'",
        is_function_key: false,
    };
}

// gtk: KeyJ -> 'j'
pub fn mudaKeyMap_gtk_KeyJ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyJ",
        native_repr: "'j'",
        is_function_key: false,
    };
}

// gtk: KeyK -> 'k'
pub fn mudaKeyMap_gtk_KeyK(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyK",
        native_repr: "'k'",
        is_function_key: false,
    };
}

// gtk: KeyL -> 'l'
pub fn mudaKeyMap_gtk_KeyL(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyL",
        native_repr: "'l'",
        is_function_key: false,
    };
}

// gtk: KeyM -> 'm'
pub fn mudaKeyMap_gtk_KeyM(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyM",
        native_repr: "'m'",
        is_function_key: false,
    };
}

// gtk: KeyN -> 'n'
pub fn mudaKeyMap_gtk_KeyN(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyN",
        native_repr: "'n'",
        is_function_key: false,
    };
}

// gtk: KeyO -> 'o'
pub fn mudaKeyMap_gtk_KeyO(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyO",
        native_repr: "'o'",
        is_function_key: false,
    };
}

// gtk: KeyP -> 'p'
pub fn mudaKeyMap_gtk_KeyP(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyP",
        native_repr: "'p'",
        is_function_key: false,
    };
}

// gtk: KeyQ -> 'q'
pub fn mudaKeyMap_gtk_KeyQ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyQ",
        native_repr: "'q'",
        is_function_key: false,
    };
}

// gtk: KeyR -> 'r'
pub fn mudaKeyMap_gtk_KeyR(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyR",
        native_repr: "'r'",
        is_function_key: false,
    };
}

// gtk: KeyS -> 's'
pub fn mudaKeyMap_gtk_KeyS(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyS",
        native_repr: "'s'",
        is_function_key: false,
    };
}

// gtk: KeyT -> 't'
pub fn mudaKeyMap_gtk_KeyT(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyT",
        native_repr: "'t'",
        is_function_key: false,
    };
}

// gtk: KeyU -> 'u'
pub fn mudaKeyMap_gtk_KeyU(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyU",
        native_repr: "'u'",
        is_function_key: false,
    };
}

// gtk: KeyV -> 'v'
pub fn mudaKeyMap_gtk_KeyV(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyV",
        native_repr: "'v'",
        is_function_key: false,
    };
}

// gtk: KeyW -> 'w'
pub fn mudaKeyMap_gtk_KeyW(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyW",
        native_repr: "'w'",
        is_function_key: false,
    };
}

// gtk: KeyX -> 'x'
pub fn mudaKeyMap_gtk_KeyX(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyX",
        native_repr: "'x'",
        is_function_key: false,
    };
}

// gtk: KeyY -> 'y'
pub fn mudaKeyMap_gtk_KeyY(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyY",
        native_repr: "'y'",
        is_function_key: false,
    };
}

// gtk: KeyZ -> 'z'
pub fn mudaKeyMap_gtk_KeyZ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KeyZ",
        native_repr: "'z'",
        is_function_key: false,
    };
}

// gtk: Minus -> 'minus'
pub fn mudaKeyMap_gtk_Minus(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Minus",
        native_repr: "'minus'",
        is_function_key: false,
    };
}

// gtk: Period -> 'period'
pub fn mudaKeyMap_gtk_Period(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Period",
        native_repr: "'period'",
        is_function_key: false,
    };
}

// gtk: Quote -> 'apostrophe'
pub fn mudaKeyMap_gtk_Quote(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Quote",
        native_repr: "'apostrophe'",
        is_function_key: false,
    };
}

// gtk: Semicolon -> 'semicolon'
pub fn mudaKeyMap_gtk_Semicolon(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Semicolon",
        native_repr: "'semicolon'",
        is_function_key: false,
    };
}

// gtk: Slash -> 'slash'
pub fn mudaKeyMap_gtk_Slash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Slash",
        native_repr: "'slash'",
        is_function_key: false,
    };
}

// gtk: AltLeft -> 'Alt_L'
pub fn mudaKeyMap_gtk_AltLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AltLeft",
        native_repr: "'Alt_L'",
        is_function_key: false,
    };
}

// gtk: AltRight -> 'Alt_R'
pub fn mudaKeyMap_gtk_AltRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AltRight",
        native_repr: "'Alt_R'",
        is_function_key: false,
    };
}

// gtk: Backspace -> 'BackSpace'
pub fn mudaKeyMap_gtk_Backspace(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Backspace",
        native_repr: "'BackSpace'",
        is_function_key: false,
    };
}

// gtk: CapsLock -> 'Caps_Lock'
pub fn mudaKeyMap_gtk_CapsLock(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "CapsLock",
        native_repr: "'Caps_Lock'",
        is_function_key: false,
    };
}

// gtk: ContextMenu -> 'Menu'
pub fn mudaKeyMap_gtk_ContextMenu(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ContextMenu",
        native_repr: "'Menu'",
        is_function_key: false,
    };
}

// gtk: ControlLeft -> 'Control_L'
pub fn mudaKeyMap_gtk_ControlLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ControlLeft",
        native_repr: "'Control_L'",
        is_function_key: false,
    };
}

// gtk: ControlRight -> 'Control_R'
pub fn mudaKeyMap_gtk_ControlRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ControlRight",
        native_repr: "'Control_R'",
        is_function_key: false,
    };
}

// gtk: Enter -> 'Return'
pub fn mudaKeyMap_gtk_Enter(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Enter",
        native_repr: "'Return'",
        is_function_key: false,
    };
}

// gtk: MetaLeft -> 'Meta_L'
pub fn mudaKeyMap_gtk_MetaLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MetaLeft",
        native_repr: "'Meta_L'",
        is_function_key: false,
    };
}

// gtk: MetaRight -> 'Meta_R'
pub fn mudaKeyMap_gtk_MetaRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MetaRight",
        native_repr: "'Meta_R'",
        is_function_key: false,
    };
}

// gtk: ShiftLeft -> 'Shift_L'
pub fn mudaKeyMap_gtk_ShiftLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ShiftLeft",
        native_repr: "'Shift_L'",
        is_function_key: false,
    };
}

// gtk: ShiftRight -> 'Shift_R'
pub fn mudaKeyMap_gtk_ShiftRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ShiftRight",
        native_repr: "'Shift_R'",
        is_function_key: false,
    };
}

// gtk: Space -> 'space'
pub fn mudaKeyMap_gtk_Space(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Space",
        native_repr: "'space'",
        is_function_key: false,
    };
}

// gtk: Tab -> 'Tab'
pub fn mudaKeyMap_gtk_Tab(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Tab",
        native_repr: "'Tab'",
        is_function_key: false,
    };
}

// gtk: Convert -> 'Henkan_Mode'
pub fn mudaKeyMap_gtk_Convert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Convert",
        native_repr: "'Henkan_Mode'",
        is_function_key: false,
    };
}

// gtk: KanaMode -> 'Kana_Lock'
pub fn mudaKeyMap_gtk_KanaMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KanaMode",
        native_repr: "'Kana_Lock'",
        is_function_key: false,
    };
}

// gtk: Lang1 -> 'Hangul'
pub fn mudaKeyMap_gtk_Lang1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Lang1",
        native_repr: "'Hangul'",
        is_function_key: false,
    };
}

// gtk: Lang2 -> 'Hangul_Hanja'
pub fn mudaKeyMap_gtk_Lang2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Lang2",
        native_repr: "'Hangul_Hanja'",
        is_function_key: false,
    };
}

// gtk: Lang3 -> 'Katakana'
pub fn mudaKeyMap_gtk_Lang3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Lang3",
        native_repr: "'Katakana'",
        is_function_key: false,
    };
}

// gtk: Lang4 -> 'Hiragana'
pub fn mudaKeyMap_gtk_Lang4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Lang4",
        native_repr: "'Hiragana'",
        is_function_key: false,
    };
}

// gtk: Lang5 -> 'Zenkaku_Hankaku'
pub fn mudaKeyMap_gtk_Lang5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Lang5",
        native_repr: "'Zenkaku_Hankaku'",
        is_function_key: false,
    };
}

// gtk: NonConvert -> 'Muhenkan'
pub fn mudaKeyMap_gtk_NonConvert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NonConvert",
        native_repr: "'Muhenkan'",
        is_function_key: false,
    };
}

// gtk: Delete -> 'Delete'
pub fn mudaKeyMap_gtk_Delete(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Delete",
        native_repr: "'Delete'",
        is_function_key: false,
    };
}

// gtk: End -> 'End'
pub fn mudaKeyMap_gtk_End(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "End",
        native_repr: "'End'",
        is_function_key: false,
    };
}

// gtk: Help -> 'Help'
pub fn mudaKeyMap_gtk_Help(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Help",
        native_repr: "'Help'",
        is_function_key: false,
    };
}

// gtk: Home -> 'Home'
pub fn mudaKeyMap_gtk_Home(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Home",
        native_repr: "'Home'",
        is_function_key: false,
    };
}

// gtk: Insert -> 'Insert'
pub fn mudaKeyMap_gtk_Insert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Insert",
        native_repr: "'Insert'",
        is_function_key: false,
    };
}

// gtk: PageDown -> 'Page_Down'
pub fn mudaKeyMap_gtk_PageDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "PageDown",
        native_repr: "'Page_Down'",
        is_function_key: false,
    };
}

// gtk: PageUp -> 'Page_Up'
pub fn mudaKeyMap_gtk_PageUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "PageUp",
        native_repr: "'Page_Up'",
        is_function_key: false,
    };
}

// gtk: ArrowDown -> 'Down'
pub fn mudaKeyMap_gtk_ArrowDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ArrowDown",
        native_repr: "'Down'",
        is_function_key: false,
    };
}

// gtk: ArrowLeft -> 'Left'
pub fn mudaKeyMap_gtk_ArrowLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ArrowLeft",
        native_repr: "'Left'",
        is_function_key: false,
    };
}

// gtk: ArrowRight -> 'Right'
pub fn mudaKeyMap_gtk_ArrowRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ArrowRight",
        native_repr: "'Right'",
        is_function_key: false,
    };
}

// gtk: ArrowUp -> 'Up'
pub fn mudaKeyMap_gtk_ArrowUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ArrowUp",
        native_repr: "'Up'",
        is_function_key: false,
    };
}

// gtk: NumLock -> 'Num_Lock'
pub fn mudaKeyMap_gtk_NumLock(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumLock",
        native_repr: "'Num_Lock'",
        is_function_key: false,
    };
}

// gtk: Numpad0 -> 'KP_0'
pub fn mudaKeyMap_gtk_Numpad0(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad0",
        native_repr: "'KP_0'",
        is_function_key: false,
    };
}

// gtk: Numpad1 -> 'KP_1'
pub fn mudaKeyMap_gtk_Numpad1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad1",
        native_repr: "'KP_1'",
        is_function_key: false,
    };
}

// gtk: Numpad2 -> 'KP_2'
pub fn mudaKeyMap_gtk_Numpad2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad2",
        native_repr: "'KP_2'",
        is_function_key: false,
    };
}

// gtk: Numpad3 -> 'KP_3'
pub fn mudaKeyMap_gtk_Numpad3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad3",
        native_repr: "'KP_3'",
        is_function_key: false,
    };
}

// gtk: Numpad4 -> 'KP_4'
pub fn mudaKeyMap_gtk_Numpad4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad4",
        native_repr: "'KP_4'",
        is_function_key: false,
    };
}

// gtk: Numpad5 -> 'KP_5'
pub fn mudaKeyMap_gtk_Numpad5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad5",
        native_repr: "'KP_5'",
        is_function_key: false,
    };
}

// gtk: Numpad6 -> 'KP_6'
pub fn mudaKeyMap_gtk_Numpad6(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad6",
        native_repr: "'KP_6'",
        is_function_key: false,
    };
}

// gtk: Numpad7 -> 'KP_7'
pub fn mudaKeyMap_gtk_Numpad7(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad7",
        native_repr: "'KP_7'",
        is_function_key: false,
    };
}

// gtk: Numpad8 -> 'KP_8'
pub fn mudaKeyMap_gtk_Numpad8(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad8",
        native_repr: "'KP_8'",
        is_function_key: false,
    };
}

// gtk: Numpad9 -> 'KP_9'
pub fn mudaKeyMap_gtk_Numpad9(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Numpad9",
        native_repr: "'KP_9'",
        is_function_key: false,
    };
}

// gtk: NumpadAdd -> 'KP_Add'
pub fn mudaKeyMap_gtk_NumpadAdd(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadAdd",
        native_repr: "'KP_Add'",
        is_function_key: false,
    };
}

// gtk: NumpadBackspace -> 'BackSpace'
pub fn mudaKeyMap_gtk_NumpadBackspace(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadBackspace",
        native_repr: "'BackSpace'",
        is_function_key: false,
    };
}

// gtk: NumpadClear -> 'Clear'
pub fn mudaKeyMap_gtk_NumpadClear(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadClear",
        native_repr: "'Clear'",
        is_function_key: false,
    };
}

// gtk: NumpadComma -> 'KP_Separator'
pub fn mudaKeyMap_gtk_NumpadComma(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadComma",
        native_repr: "'KP_Separator'",
        is_function_key: false,
    };
}

// gtk: NumpadDecimal -> 'KP_Decimal'
pub fn mudaKeyMap_gtk_NumpadDecimal(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadDecimal",
        native_repr: "'KP_Decimal'",
        is_function_key: false,
    };
}

// gtk: NumpadDivide -> 'KP_Divide'
pub fn mudaKeyMap_gtk_NumpadDivide(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadDivide",
        native_repr: "'KP_Divide'",
        is_function_key: false,
    };
}

// gtk: NumpadEnter -> 'KP_Enter'
pub fn mudaKeyMap_gtk_NumpadEnter(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadEnter",
        native_repr: "'KP_Enter'",
        is_function_key: false,
    };
}

// gtk: NumpadEqual -> 'KP_Equal'
pub fn mudaKeyMap_gtk_NumpadEqual(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadEqual",
        native_repr: "'KP_Equal'",
        is_function_key: false,
    };
}

// gtk: NumpadHash -> 'numbersign'
pub fn mudaKeyMap_gtk_NumpadHash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadHash",
        native_repr: "'numbersign'",
        is_function_key: false,
    };
}

// gtk: NumpadMultiply -> 'KP_Multiply'
pub fn mudaKeyMap_gtk_NumpadMultiply(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadMultiply",
        native_repr: "'KP_Multiply'",
        is_function_key: false,
    };
}

// gtk: NumpadParenLeft -> 'parenleft'
pub fn mudaKeyMap_gtk_NumpadParenLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadParenLeft",
        native_repr: "'parenleft'",
        is_function_key: false,
    };
}

// gtk: NumpadParenRight -> 'parenright'
pub fn mudaKeyMap_gtk_NumpadParenRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadParenRight",
        native_repr: "'parenright'",
        is_function_key: false,
    };
}

// gtk: NumpadStar -> 'asterisk'
pub fn mudaKeyMap_gtk_NumpadStar(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadStar",
        native_repr: "'asterisk'",
        is_function_key: false,
    };
}

// gtk: NumpadSubtract -> 'KP_Subtract'
pub fn mudaKeyMap_gtk_NumpadSubtract(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NumpadSubtract",
        native_repr: "'KP_Subtract'",
        is_function_key: false,
    };
}

// gtk: Escape -> 'Escape'
pub fn mudaKeyMap_gtk_Escape(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Escape",
        native_repr: "'Escape'",
        is_function_key: false,
    };
}

// gtk: PrintScreen -> 'Print'
pub fn mudaKeyMap_gtk_PrintScreen(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "PrintScreen",
        native_repr: "'Print'",
        is_function_key: false,
    };
}

// gtk: ScrollLock -> 'Scroll_Lock'
pub fn mudaKeyMap_gtk_ScrollLock(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ScrollLock",
        native_repr: "'Scroll_Lock'",
        is_function_key: false,
    };
}

// gtk: Pause -> 'Pause'
pub fn mudaKeyMap_gtk_Pause(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Pause",
        native_repr: "'Pause'",
        is_function_key: false,
    };
}

// gtk: BrowserBack -> 'Back'
pub fn mudaKeyMap_gtk_BrowserBack(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserBack",
        native_repr: "'Back'",
        is_function_key: false,
    };
}

// gtk: BrowserFavorites -> 'Favorites'
pub fn mudaKeyMap_gtk_BrowserFavorites(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserFavorites",
        native_repr: "'Favorites'",
        is_function_key: false,
    };
}

// gtk: BrowserForward -> 'Forward'
pub fn mudaKeyMap_gtk_BrowserForward(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserForward",
        native_repr: "'Forward'",
        is_function_key: false,
    };
}

// gtk: BrowserHome -> 'HomePage'
pub fn mudaKeyMap_gtk_BrowserHome(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserHome",
        native_repr: "'HomePage'",
        is_function_key: false,
    };
}

// gtk: BrowserRefresh -> 'Refresh'
pub fn mudaKeyMap_gtk_BrowserRefresh(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserRefresh",
        native_repr: "'Refresh'",
        is_function_key: false,
    };
}

// gtk: BrowserSearch -> 'Search'
pub fn mudaKeyMap_gtk_BrowserSearch(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserSearch",
        native_repr: "'Search'",
        is_function_key: false,
    };
}

// gtk: BrowserStop -> 'Stop'
pub fn mudaKeyMap_gtk_BrowserStop(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrowserStop",
        native_repr: "'Stop'",
        is_function_key: false,
    };
}

// gtk: Eject -> 'Eject'
pub fn mudaKeyMap_gtk_Eject(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Eject",
        native_repr: "'Eject'",
        is_function_key: false,
    };
}

// gtk: LaunchApp1 -> 'Launch1'
pub fn mudaKeyMap_gtk_LaunchApp1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchApp1",
        native_repr: "'Launch1'",
        is_function_key: false,
    };
}

// gtk: LaunchApp2 -> 'Launch2'
pub fn mudaKeyMap_gtk_LaunchApp2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchApp2",
        native_repr: "'Launch2'",
        is_function_key: false,
    };
}

// gtk: LaunchMail -> 'Mail'
pub fn mudaKeyMap_gtk_LaunchMail(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchMail",
        native_repr: "'Mail'",
        is_function_key: false,
    };
}

// gtk: LaunchScreenSaver -> 'ScreenSaver'
pub fn mudaKeyMap_gtk_LaunchScreenSaver(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchScreenSaver",
        native_repr: "'ScreenSaver'",
        is_function_key: false,
    };
}

// gtk: MediaFastForward -> 'AudioForward'
pub fn mudaKeyMap_gtk_MediaFastForward(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaFastForward",
        native_repr: "'AudioForward'",
        is_function_key: false,
    };
}

// gtk: MediaPause -> 'AudioPause'
pub fn mudaKeyMap_gtk_MediaPause(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaPause",
        native_repr: "'AudioPause'",
        is_function_key: false,
    };
}

// gtk: MediaPlay -> 'AudioPlay'
pub fn mudaKeyMap_gtk_MediaPlay(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaPlay",
        native_repr: "'AudioPlay'",
        is_function_key: false,
    };
}

// gtk: MediaPlayPause -> 'AudioPlay'
pub fn mudaKeyMap_gtk_MediaPlayPause(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaPlayPause",
        native_repr: "'AudioPlay'",
        is_function_key: false,
    };
}

// gtk: MediaRecord -> 'AudioRecord'
pub fn mudaKeyMap_gtk_MediaRecord(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaRecord",
        native_repr: "'AudioRecord'",
        is_function_key: false,
    };
}

// gtk: MediaRewind -> 'AudioRewind'
pub fn mudaKeyMap_gtk_MediaRewind(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaRewind",
        native_repr: "'AudioRewind'",
        is_function_key: false,
    };
}

// gtk: MediaSelect -> 'AudioMedia'
pub fn mudaKeyMap_gtk_MediaSelect(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaSelect",
        native_repr: "'AudioMedia'",
        is_function_key: false,
    };
}

// gtk: MediaStop -> 'AudioStop'
pub fn mudaKeyMap_gtk_MediaStop(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaStop",
        native_repr: "'AudioStop'",
        is_function_key: false,
    };
}

// gtk: MediaTrackNext -> 'AudioNext'
pub fn mudaKeyMap_gtk_MediaTrackNext(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaTrackNext",
        native_repr: "'AudioNext'",
        is_function_key: false,
    };
}

// gtk: MediaTrackPrevious -> 'AudioPrev'
pub fn mudaKeyMap_gtk_MediaTrackPrevious(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaTrackPrevious",
        native_repr: "'AudioPrev'",
        is_function_key: false,
    };
}

// gtk: Power -> 'PowerOff'
pub fn mudaKeyMap_gtk_Power(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Power",
        native_repr: "'PowerOff'",
        is_function_key: false,
    };
}

// gtk: Sleep -> 'Sleep'
pub fn mudaKeyMap_gtk_Sleep(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Sleep",
        native_repr: "'Sleep'",
        is_function_key: false,
    };
}

// gtk: AudioVolumeDown -> 'AudioLowerVolume'
pub fn mudaKeyMap_gtk_AudioVolumeDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AudioVolumeDown",
        native_repr: "'AudioLowerVolume'",
        is_function_key: false,
    };
}

// gtk: AudioVolumeMute -> 'AudioMute'
pub fn mudaKeyMap_gtk_AudioVolumeMute(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AudioVolumeMute",
        native_repr: "'AudioMute'",
        is_function_key: false,
    };
}

// gtk: AudioVolumeUp -> 'AudioRaiseVolume'
pub fn mudaKeyMap_gtk_AudioVolumeUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AudioVolumeUp",
        native_repr: "'AudioRaiseVolume'",
        is_function_key: false,
    };
}

// gtk: WakeUp -> 'WakeUp'
pub fn mudaKeyMap_gtk_WakeUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "WakeUp",
        native_repr: "'WakeUp'",
        is_function_key: false,
    };
}

// gtk: Hyper -> 'Hyper_L'
pub fn mudaKeyMap_gtk_Hyper(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Hyper",
        native_repr: "'Hyper_L'",
        is_function_key: false,
    };
}

// gtk: Super -> 'Super_L'
pub fn mudaKeyMap_gtk_Super(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Super",
        native_repr: "'Super_L'",
        is_function_key: false,
    };
}

// gtk: Copy -> 'Copy'
pub fn mudaKeyMap_gtk_Copy(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Copy",
        native_repr: "'Copy'",
        is_function_key: false,
    };
}

// gtk: Cut -> 'Cut'
pub fn mudaKeyMap_gtk_Cut(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Cut",
        native_repr: "'Cut'",
        is_function_key: false,
    };
}

// gtk: Find -> 'Find'
pub fn mudaKeyMap_gtk_Find(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Find",
        native_repr: "'Find'",
        is_function_key: false,
    };
}

// gtk: Open -> 'Open'
pub fn mudaKeyMap_gtk_Open(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Open",
        native_repr: "'Open'",
        is_function_key: false,
    };
}

// gtk: Paste -> 'Paste'
pub fn mudaKeyMap_gtk_Paste(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Paste",
        native_repr: "'Paste'",
        is_function_key: false,
    };
}

// gtk: Select -> 'Select'
pub fn mudaKeyMap_gtk_Select(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Select",
        native_repr: "'Select'",
        is_function_key: false,
    };
}

// gtk: Undo -> 'Undo'
pub fn mudaKeyMap_gtk_Undo(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Undo",
        native_repr: "'Undo'",
        is_function_key: false,
    };
}

// gtk: Hiragana -> 'Hiragana'
pub fn mudaKeyMap_gtk_Hiragana(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Hiragana",
        native_repr: "'Hiragana'",
        is_function_key: false,
    };
}

// gtk: Katakana -> 'Katakana'
pub fn mudaKeyMap_gtk_Katakana(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Katakana",
        native_repr: "'Katakana'",
        is_function_key: false,
    };
}

// gtk: F1 -> 'F1'
pub fn mudaKeyMap_gtk_F1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F1",
        native_repr: "'F1'",
        is_function_key: true,
    };
}

// gtk: F2 -> 'F2'
pub fn mudaKeyMap_gtk_F2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F2",
        native_repr: "'F2'",
        is_function_key: true,
    };
}

// gtk: F3 -> 'F3'
pub fn mudaKeyMap_gtk_F3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F3",
        native_repr: "'F3'",
        is_function_key: true,
    };
}

// gtk: F4 -> 'F4'
pub fn mudaKeyMap_gtk_F4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F4",
        native_repr: "'F4'",
        is_function_key: true,
    };
}

// gtk: F5 -> 'F5'
pub fn mudaKeyMap_gtk_F5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F5",
        native_repr: "'F5'",
        is_function_key: true,
    };
}

// gtk: F6 -> 'F6'
pub fn mudaKeyMap_gtk_F6(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F6",
        native_repr: "'F6'",
        is_function_key: true,
    };
}

// gtk: F7 -> 'F7'
pub fn mudaKeyMap_gtk_F7(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F7",
        native_repr: "'F7'",
        is_function_key: true,
    };
}

// gtk: F8 -> 'F8'
pub fn mudaKeyMap_gtk_F8(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F8",
        native_repr: "'F8'",
        is_function_key: true,
    };
}

// gtk: F9 -> 'F9'
pub fn mudaKeyMap_gtk_F9(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F9",
        native_repr: "'F9'",
        is_function_key: true,
    };
}

// gtk: F10 -> 'F10'
pub fn mudaKeyMap_gtk_F10(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F10",
        native_repr: "'F10'",
        is_function_key: true,
    };
}

// gtk: F11 -> 'F11'
pub fn mudaKeyMap_gtk_F11(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F11",
        native_repr: "'F11'",
        is_function_key: true,
    };
}

// gtk: F12 -> 'F12'
pub fn mudaKeyMap_gtk_F12(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F12",
        native_repr: "'F12'",
        is_function_key: true,
    };
}

// gtk: F13 -> 'F13'
pub fn mudaKeyMap_gtk_F13(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F13",
        native_repr: "'F13'",
        is_function_key: true,
    };
}

// gtk: F14 -> 'F14'
pub fn mudaKeyMap_gtk_F14(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F14",
        native_repr: "'F14'",
        is_function_key: true,
    };
}

// gtk: F15 -> 'F15'
pub fn mudaKeyMap_gtk_F15(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F15",
        native_repr: "'F15'",
        is_function_key: true,
    };
}

// gtk: F16 -> 'F16'
pub fn mudaKeyMap_gtk_F16(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F16",
        native_repr: "'F16'",
        is_function_key: true,
    };
}

// gtk: F17 -> 'F17'
pub fn mudaKeyMap_gtk_F17(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F17",
        native_repr: "'F17'",
        is_function_key: true,
    };
}

// gtk: F18 -> 'F18'
pub fn mudaKeyMap_gtk_F18(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F18",
        native_repr: "'F18'",
        is_function_key: true,
    };
}

// gtk: F19 -> 'F19'
pub fn mudaKeyMap_gtk_F19(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F19",
        native_repr: "'F19'",
        is_function_key: true,
    };
}

// gtk: F20 -> 'F20'
pub fn mudaKeyMap_gtk_F20(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F20",
        native_repr: "'F20'",
        is_function_key: true,
    };
}

// gtk: F21 -> 'F21'
pub fn mudaKeyMap_gtk_F21(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F21",
        native_repr: "'F21'",
        is_function_key: true,
    };
}

// gtk: F22 -> 'F22'
pub fn mudaKeyMap_gtk_F22(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F22",
        native_repr: "'F22'",
        is_function_key: true,
    };
}

// gtk: F23 -> 'F23'
pub fn mudaKeyMap_gtk_F23(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F23",
        native_repr: "'F23'",
        is_function_key: true,
    };
}

// gtk: F24 -> 'F24'
pub fn mudaKeyMap_gtk_F24(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F24",
        native_repr: "'F24'",
        is_function_key: true,
    };
}

// gtk: F25 -> 'F25'
pub fn mudaKeyMap_gtk_F25(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F25",
        native_repr: "'F25'",
        is_function_key: true,
    };
}

// gtk: F26 -> 'F26'
pub fn mudaKeyMap_gtk_F26(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F26",
        native_repr: "'F26'",
        is_function_key: true,
    };
}

// gtk: F27 -> 'F27'
pub fn mudaKeyMap_gtk_F27(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F27",
        native_repr: "'F27'",
        is_function_key: true,
    };
}

// gtk: F28 -> 'F28'
pub fn mudaKeyMap_gtk_F28(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F28",
        native_repr: "'F28'",
        is_function_key: true,
    };
}

// gtk: F29 -> 'F29'
pub fn mudaKeyMap_gtk_F29(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F29",
        native_repr: "'F29'",
        is_function_key: true,
    };
}

pub const MUDA_KEYMAP_PART1_COUNT: usize = 180;
