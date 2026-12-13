// packages/xkeysym/src/names_part1.cp — X11 Keysym <-> Name Lookup Tables (Part 1)

const std = @import("std");

pub fn keysymNamePart1(raw: u32): ([]const u8)? {
    switch (raw) {
        0x0 => return "XK_NoSymbol",
        0xffffff => return "XK_VoidSymbol",
        0xff08 => return "XK_BackSpace",
        0xff09 => return "XK_Tab",
        0xff0a => return "XK_Linefeed",
        0xff0b => return "XK_Clear",
        0xff0d => return "XK_Return",
        0xff13 => return "XK_Pause",
        0xff14 => return "XK_Scroll_Lock",
        0xff15 => return "XK_Sys_Req",
        0xff1b => return "XK_Escape",
        0xffff => return "XK_Delete",
        0xff20 => return "XK_Multi_key",
        0xff37 => return "XK_Codeinput",
        0xff3c => return "XK_SingleCandidate",
        0xff3d => return "XK_MultipleCandidate",
        0xff3e => return "XK_PreviousCandidate",
        0xff21 => return "XK_Kanji",
        0xff22 => return "XK_Muhenkan",
        0xff23 => return "XK_Henkan_Mode",
        0xff24 => return "XK_Romaji",
        0xff25 => return "XK_Hiragana",
        0xff26 => return "XK_Katakana",
        0xff27 => return "XK_Hiragana_Katakana",
        0xff28 => return "XK_Zenkaku",
        0xff29 => return "XK_Hankaku",
        0xff2a => return "XK_Zenkaku_Hankaku",
        0xff2b => return "XK_Touroku",
        0xff2c => return "XK_Massyo",
        0xff2d => return "XK_Kana_Lock",
        0xff2e => return "XK_Kana_Shift",
        0xff2f => return "XK_Eisu_Shift",
        0xff30 => return "XK_Eisu_toggle",
        0xff50 => return "XK_Home",
        0xff51 => return "XK_Left",
        0xff52 => return "XK_Up",
        0xff53 => return "XK_Right",
        0xff54 => return "XK_Down",
        0xff55 => return "XK_Prior",
        0xff56 => return "XK_Next",
        0xff57 => return "XK_End",
        0xff58 => return "XK_Begin",
        0xff60 => return "XK_Select",
        0xff61 => return "XK_Print",
        0xff62 => return "XK_Execute",
        0xff63 => return "XK_Insert",
        0xff65 => return "XK_Undo",
        0xff66 => return "XK_Redo",
        0xff67 => return "XK_Menu",
        0xff68 => return "XK_Find",
        0xff69 => return "XK_Cancel",
        0xff6a => return "XK_Help",
        0xff6b => return "XK_Break",
        0xff7e => return "XK_Mode_switch",
        0xff7f => return "XK_Num_Lock",
        0xff80 => return "XK_KP_Space",
        0xff89 => return "XK_KP_Tab",
        0xff8d => return "XK_KP_Enter",
        0xff91 => return "XK_KP_F1",
        0xff92 => return "XK_KP_F2",
        0xff93 => return "XK_KP_F3",
        0xff94 => return "XK_KP_F4",
        0xff95 => return "XK_KP_Home",
        0xff96 => return "XK_KP_Left",
        0xff97 => return "XK_KP_Up",
        0xff98 => return "XK_KP_Right",
        0xff99 => return "XK_KP_Down",
        0xff9a => return "XK_KP_Prior",
        0xff9b => return "XK_KP_Next",
        0xff9c => return "XK_KP_End",
        0xff9d => return "XK_KP_Begin",
        0xff9e => return "XK_KP_Insert",
        0xff9f => return "XK_KP_Delete",
        0xffbd => return "XK_KP_Equal",
        0xffaa => return "XK_KP_Multiply",
        0xffab => return "XK_KP_Add",
        0xffac => return "XK_KP_Separator",
        0xffad => return "XK_KP_Subtract",
        0xffae => return "XK_KP_Decimal",
        0xffaf => return "XK_KP_Divide",
        0xffb0 => return "XK_KP_0",
        0xffb1 => return "XK_KP_1",
        0xffb2 => return "XK_KP_2",
        0xffb3 => return "XK_KP_3",
        0xffb4 => return "XK_KP_4",
        0xffb5 => return "XK_KP_5",
        0xffb6 => return "XK_KP_6",
        0xffb7 => return "XK_KP_7",
        0xffb8 => return "XK_KP_8",
        0xffb9 => return "XK_KP_9",
        0xffbe => return "XK_F1",
        0xffbf => return "XK_F2",
        0xffc0 => return "XK_F3",
        0xffc1 => return "XK_F4",
        0xffc2 => return "XK_F5",
        0xffc3 => return "XK_F6",
        0xffc4 => return "XK_F7",
        0xffc5 => return "XK_F8",
        0xffc6 => return "XK_F9",
        0xffc7 => return "XK_F10",
        0xffc8 => return "XK_F11",
        0xffc9 => return "XK_F12",
        0xffca => return "XK_F13",
        0xffcb => return "XK_F14",
        0xffcc => return "XK_F15",
        0xffcd => return "XK_F16",
        0xffce => return "XK_F17",
        0xffcf => return "XK_F18",
        0xffd0 => return "XK_F19",
        0xffd1 => return "XK_F20",
        0xffd2 => return "XK_F21",
        0xffd3 => return "XK_F22",
        0xffd4 => return "XK_F23",
        0xffd5 => return "XK_F24",
        0xffd6 => return "XK_F25",
        0xffd7 => return "XK_F26",
        0xffd8 => return "XK_F27",
        0xffd9 => return "XK_F28",
        0xffda => return "XK_F29",
        0xffdb => return "XK_F30",
        0xffdc => return "XK_F31",
        0xffdd => return "XK_F32",
        0xffde => return "XK_F33",
        0xffdf => return "XK_F34",
        0xffe0 => return "XK_F35",
        0xffe1 => return "XK_Shift_L",
        0xffe2 => return "XK_Shift_R",
        0xffe3 => return "XK_Control_L",
        0xffe4 => return "XK_Control_R",
        0xffe5 => return "XK_Caps_Lock",
        0xffe6 => return "XK_Shift_Lock",
        0xffe7 => return "XK_Meta_L",
        0xffe8 => return "XK_Meta_R",
        0xffe9 => return "XK_Alt_L",
        0xffea => return "XK_Alt_R",
        0xffeb => return "XK_Super_L",
        0xffec => return "XK_Super_R",
        0xffed => return "XK_Hyper_L",
        0xffee => return "XK_Hyper_R",
        0xfe01 => return "XK_ISO_Lock",
        0xfe02 => return "XK_ISO_Level2_Latch",
        0xfe03 => return "XK_ISO_Level3_Shift",
        0xfe04 => return "XK_ISO_Level3_Latch",
        0xfe05 => return "XK_ISO_Level3_Lock",
        0xfe11 => return "XK_ISO_Level5_Shift",
        0xfe12 => return "XK_ISO_Level5_Latch",
        0xfe13 => return "XK_ISO_Level5_Lock",
        0xfe06 => return "XK_ISO_Group_Latch",
        0xfe07 => return "XK_ISO_Group_Lock",
        0xfe08 => return "XK_ISO_Next_Group",
        0xfe09 => return "XK_ISO_Next_Group_Lock",
        0xfe0a => return "XK_ISO_Prev_Group",
        0xfe0b => return "XK_ISO_Prev_Group_Lock",
        0xfe0c => return "XK_ISO_First_Group",
        0xfe0d => return "XK_ISO_First_Group_Lock",
        0xfe0e => return "XK_ISO_Last_Group",
        0xfe0f => return "XK_ISO_Last_Group_Lock",
        0xfe20 => return "XK_ISO_Left_Tab",
        0xfe21 => return "XK_ISO_Move_Line_Up",
        0xfe22 => return "XK_ISO_Move_Line_Down",
        0xfe23 => return "XK_ISO_Partial_Line_Up",
        0xfe24 => return "XK_ISO_Partial_Line_Down",
        0xfe25 => return "XK_ISO_Partial_Space_Left",
        0xfe26 => return "XK_ISO_Partial_Space_Right",
        0xfe27 => return "XK_ISO_Set_Margin_Left",
        0xfe28 => return "XK_ISO_Set_Margin_Right",
        0xfe29 => return "XK_ISO_Release_Margin_Left",
        0xfe2a => return "XK_ISO_Release_Margin_Right",
        0xfe2b => return "XK_ISO_Release_Both_Margins",
        0xfe2c => return "XK_ISO_Fast_Cursor_Left",
        0xfe2d => return "XK_ISO_Fast_Cursor_Right",
        0xfe2e => return "XK_ISO_Fast_Cursor_Up",
        0xfe2f => return "XK_ISO_Fast_Cursor_Down",
        0xfe30 => return "XK_ISO_Continuous_Underline",
        0xfe31 => return "XK_ISO_Discontinuous_Underline",
        0xfe32 => return "XK_ISO_Emphasize",
        0xfe33 => return "XK_ISO_Center_Object",
        0xfe34 => return "XK_ISO_Enter",
        0xfe50 => return "XK_dead_grave",
        0xfe51 => return "XK_dead_acute",
        0xfe52 => return "XK_dead_circumflex",
        0xfe53 => return "XK_dead_tilde",
        0xfe54 => return "XK_dead_macron",
        0xfe55 => return "XK_dead_breve",
        0xfe56 => return "XK_dead_abovedot",
        0xfe57 => return "XK_dead_diaeresis",
        0xfe58 => return "XK_dead_abovering",
        0xfe59 => return "XK_dead_doubleacute",
        0xfe5a => return "XK_dead_caron",
        0xfe5b => return "XK_dead_cedilla",
        0xfe5c => return "XK_dead_ogonek",
        0xfe5d => return "XK_dead_iota",
        0xfe5e => return "XK_dead_voiced_sound",
        0xfe5f => return "XK_dead_semivoiced_sound",
        0xfe60 => return "XK_dead_belowdot",
        0xfe61 => return "XK_dead_hook",
        0xfe62 => return "XK_dead_horn",
        0xfe63 => return "XK_dead_stroke",
        0xfe64 => return "XK_dead_abovecomma",
        0xfe65 => return "XK_dead_abovereversedcomma",
        0xfe66 => return "XK_dead_doublegrave",
        0xfe67 => return "XK_dead_belowring",
        0xfe68 => return "XK_dead_belowmacron",
        0xfe69 => return "XK_dead_belowcircumflex",
        0xfe6a => return "XK_dead_belowtilde",
        0xfe6b => return "XK_dead_belowbreve",
        0xfe6c => return "XK_dead_belowdiaeresis",
        0xfe6d => return "XK_dead_invertedbreve",
        0xfe6e => return "XK_dead_belowcomma",
        0xfe6f => return "XK_dead_currency",
        0xfe90 => return "XK_dead_lowline",
        0xfe91 => return "XK_dead_aboveverticalline",
        0xfe92 => return "XK_dead_belowverticalline",
        0xfe93 => return "XK_dead_longsolidusoverlay",
        0xfe80 => return "XK_dead_a",
        0xfe81 => return "XK_dead_A",
        0xfe82 => return "XK_dead_e",
        0xfe83 => return "XK_dead_E",
        0xfe84 => return "XK_dead_i",
        0xfe85 => return "XK_dead_I",
        0xfe86 => return "XK_dead_o",
        0xfe87 => return "XK_dead_O",
        0xfe88 => return "XK_dead_u",
        0xfe89 => return "XK_dead_U",
        0xfe8a => return "XK_dead_small_schwa",
        0xfe8b => return "XK_dead_capital_schwa",
        0xfe8c => return "XK_dead_greek",
        0xfe8d => return "XK_dead_hamza",
        0xfed0 => return "XK_First_Virtual_Screen",
        0xfed1 => return "XK_Prev_Virtual_Screen",
        0xfed2 => return "XK_Next_Virtual_Screen",
        0xfed4 => return "XK_Last_Virtual_Screen",
        0xfed5 => return "XK_Terminate_Server",
        0xfe70 => return "XK_AccessX_Enable",
        0xfe71 => return "XK_AccessX_Feedback_Enable",
        0xfe72 => return "XK_RepeatKeys_Enable",
        0xfe73 => return "XK_SlowKeys_Enable",
        0xfe74 => return "XK_BounceKeys_Enable",
        0xfe75 => return "XK_StickyKeys_Enable",
        0xfe76 => return "XK_MouseKeys_Enable",
        0xfe77 => return "XK_MouseKeys_Accel_Enable",
        0xfe78 => return "XK_Overlay1_Enable",
        0xfe79 => return "XK_Overlay2_Enable",
        0xfe7a => return "XK_AudibleBell_Enable",
        0xfee0 => return "XK_Pointer_Left",
        0xfee1 => return "XK_Pointer_Right",
        0xfee2 => return "XK_Pointer_Up",
        0xfee3 => return "XK_Pointer_Down",
        0xfee4 => return "XK_Pointer_UpLeft",
        0xfee5 => return "XK_Pointer_UpRight",
        0xfee6 => return "XK_Pointer_DownLeft",
        0xfee7 => return "XK_Pointer_DownRight",
        0xfee8 => return "XK_Pointer_Button_Dflt",
        0xfee9 => return "XK_Pointer_Button1",
        0xfeea => return "XK_Pointer_Button2",
        0xfeeb => return "XK_Pointer_Button3",
        0xfeec => return "XK_Pointer_Button4",
        0xfeed => return "XK_Pointer_Button5",
        0xfeee => return "XK_Pointer_DblClick_Dflt",
        0xfeef => return "XK_Pointer_DblClick1",
        0xfef0 => return "XK_Pointer_DblClick2",
        0xfef1 => return "XK_Pointer_DblClick3",
        0xfef2 => return "XK_Pointer_DblClick4",
        0xfef3 => return "XK_Pointer_DblClick5",
        0xfef4 => return "XK_Pointer_Drag_Dflt",
        0xfef5 => return "XK_Pointer_Drag1",
        0xfef6 => return "XK_Pointer_Drag2",
        0xfef7 => return "XK_Pointer_Drag3",
        0xfef8 => return "XK_Pointer_Drag4",
        0xfefd => return "XK_Pointer_Drag5",
        0xfef9 => return "XK_Pointer_EnableKeys",
        0xfefa => return "XK_Pointer_Accelerate",
        0xfefb => return "XK_Pointer_DfltBtnNext",
        0xfefc => return "XK_Pointer_DfltBtnPrev",
        0xfea0 => return "XK_ch",
        0xfea1 => return "XK_Ch",
        0xfea2 => return "XK_CH",
        0xfea3 => return "XK_c_h",
        0xfea4 => return "XK_C_h",
        0xfea5 => return "XK_C_H",
        0xfd01 => return "XK_3270_Duplicate",
        0xfd02 => return "XK_3270_FieldMark",
        0xfd03 => return "XK_3270_Right2",
        0xfd04 => return "XK_3270_Left2",
        0xfd05 => return "XK_3270_BackTab",
        0xfd06 => return "XK_3270_EraseEOF",
        0xfd07 => return "XK_3270_EraseInput",
        0xfd08 => return "XK_3270_Reset",
        0xfd09 => return "XK_3270_Quit",
        0xfd0a => return "XK_3270_PA1",
        0xfd0b => return "XK_3270_PA2",
        0xfd0c => return "XK_3270_PA3",
        0xfd0d => return "XK_3270_Test",
        0xfd0e => return "XK_3270_Attn",
        0xfd0f => return "XK_3270_CursorBlink",
        0xfd10 => return "XK_3270_AltCursor",
        0xfd11 => return "XK_3270_KeyClick",
        0xfd12 => return "XK_3270_Jump",
        0xfd13 => return "XK_3270_Ident",
        0xfd14 => return "XK_3270_Rule",
        0xfd15 => return "XK_3270_Copy",
        0xfd16 => return "XK_3270_Play",
        0xfd17 => return "XK_3270_Setup",
        0xfd18 => return "XK_3270_Record",
        0xfd19 => return "XK_3270_ChangeScreen",
        0xfd1a => return "XK_3270_DeleteWord",
        0xfd1b => return "XK_3270_ExSelect",
        0xfd1c => return "XK_3270_CursorSelect",
        0xfd1d => return "XK_3270_PrintScreen",
        0xfd1e => return "XK_3270_Enter",
        0x20 => return "XK_space",
        0x21 => return "XK_exclam",
        0x22 => return "XK_quotedbl",
        0x23 => return "XK_numbersign",
        0x24 => return "XK_dollar",
        0x25 => return "XK_percent",
        0x26 => return "XK_ampersand",
        0x27 => return "XK_apostrophe",
        0x28 => return "XK_parenleft",
        0x29 => return "XK_parenright",
        0x2a => return "XK_asterisk",
        0x2b => return "XK_plus",
        0x2c => return "XK_comma",
        0x2d => return "XK_minus",
        0x2e => return "XK_period",
        0x2f => return "XK_slash",
        0x30 => return "XK_0",
        0x31 => return "XK_1",
        0x32 => return "XK_2",
        0x33 => return "XK_3",
        0x34 => return "XK_4",
        0x35 => return "XK_5",
        0x36 => return "XK_6",
        0x37 => return "XK_7",
        0x38 => return "XK_8",
        0x39 => return "XK_9",
        0x3a => return "XK_colon",
        0x3b => return "XK_semicolon",
        0x3c => return "XK_less",
        0x3d => return "XK_equal",
        0x3e => return "XK_greater",
        0x3f => return "XK_question",
        0x40 => return "XK_at",
        0x41 => return "XK_A",
        0x42 => return "XK_B",
        0x43 => return "XK_C",
        0x44 => return "XK_D",
        0x45 => return "XK_E",
        0x46 => return "XK_F",
        0x47 => return "XK_G",
        0x48 => return "XK_H",
        0x49 => return "XK_I",
        0x4a => return "XK_J",
        0x4b => return "XK_K",
        0x4c => return "XK_L",
        0x4d => return "XK_M",
        0x4e => return "XK_N",
        0x4f => return "XK_O",
        0x50 => return "XK_P",
        0x51 => return "XK_Q",
        0x52 => return "XK_R",
        0x53 => return "XK_S",
        0x54 => return "XK_T",
        0x55 => return "XK_U",
        0x56 => return "XK_V",
        0x57 => return "XK_W",
        0x58 => return "XK_X",
        0x59 => return "XK_Y",
        0x5a => return "XK_Z",
        0x5b => return "XK_bracketleft",
        0x5c => return "XK_backslash",
        0x5d => return "XK_bracketright",
        0x5e => return "XK_asciicircum",
        0x5f => return "XK_underscore",
        0x60 => return "XK_grave",
        0x61 => return "XK_a",
        0x62 => return "XK_b",
        0x63 => return "XK_c",
        0x64 => return "XK_d",
        0x65 => return "XK_e",
        0x66 => return "XK_f",
        0x67 => return "XK_g",
        0x68 => return "XK_h",
        0x69 => return "XK_i",
        0x6a => return "XK_j",
        0x6b => return "XK_k",
        0x6c => return "XK_l",
        0x6d => return "XK_m",
        0x6e => return "XK_n",
        0x6f => return "XK_o",
        0x70 => return "XK_p",
        0x71 => return "XK_q",
        0x72 => return "XK_r",
        0x73 => return "XK_s",
        0x74 => return "XK_t",
        0x75 => return "XK_u",
        0x76 => return "XK_v",
        0x77 => return "XK_w",
        0x78 => return "XK_x",
        0x79 => return "XK_y",
        0x7a => return "XK_z",
        0x7b => return "XK_braceleft",
        0x7c => return "XK_bar",
        0x7d => return "XK_braceright",
        0x7e => return "XK_asciitilde",
        0xa0 => return "XK_nobreakspace",
        0xa1 => return "XK_exclamdown",
        0xa2 => return "XK_cent",
        0xa3 => return "XK_sterling",
        0xa4 => return "XK_currency",
        0xa5 => return "XK_yen",
        0xa6 => return "XK_brokenbar",
        0xa7 => return "XK_section",
        0xa8 => return "XK_diaeresis",
        0xa9 => return "XK_copyright",
        0xaa => return "XK_ordfeminine",
        0xab => return "XK_guillemotleft",
        0xac => return "XK_notsign",
        0xad => return "XK_hyphen",
        0xae => return "XK_registered",
        0xaf => return "XK_macron",
        0xb0 => return "XK_degree",
        0xb1 => return "XK_plusminus",
        0xb2 => return "XK_twosuperior",
        0xb3 => return "XK_threesuperior",
        0xb4 => return "XK_acute",
        0xb5 => return "XK_mu",
        0xb6 => return "XK_paragraph",
        0xb7 => return "XK_periodcentered",
        0xb8 => return "XK_cedilla",
        0xb9 => return "XK_onesuperior",
        0xba => return "XK_masculine",
        0xbb => return "XK_guillemotright",
        0xbc => return "XK_onequarter",
        0xbd => return "XK_onehalf",
        0xbe => return "XK_threequarters",
        0xbf => return "XK_questiondown",
        0xc0 => return "XK_Agrave",
        0xc1 => return "XK_Aacute",
        0xc2 => return "XK_Acircumflex",
        0xc3 => return "XK_Atilde",
        0xc4 => return "XK_Adiaeresis",
        0xc5 => return "XK_Aring",
        0xc6 => return "XK_AE",
        0xc7 => return "XK_Ccedilla",
        0xc8 => return "XK_Egrave",
        0xc9 => return "XK_Eacute",
        0xca => return "XK_Ecircumflex",
        0xcb => return "XK_Ediaeresis",
        0xcc => return "XK_Igrave",
        0xcd => return "XK_Iacute",
        0xce => return "XK_Icircumflex",
        0xcf => return "XK_Idiaeresis",
        0xd0 => return "XK_ETH",
        0xd1 => return "XK_Ntilde",
        0xd2 => return "XK_Ograve",
        0xd3 => return "XK_Oacute",
        0xd4 => return "XK_Ocircumflex",
        0xd5 => return "XK_Otilde",
        0xd6 => return "XK_Odiaeresis",
        0xd7 => return "XK_multiply",
        0xd8 => return "XK_Oslash",
        0xd9 => return "XK_Ugrave",
        0xda => return "XK_Uacute",
        0xdb => return "XK_Ucircumflex",
        0xdc => return "XK_Udiaeresis",
        0xdd => return "XK_Yacute",
        0xde => return "XK_THORN",
        0xdf => return "XK_ssharp",
        0xe0 => return "XK_agrave",
        0xe1 => return "XK_aacute",
        0xe2 => return "XK_acircumflex",
        0xe3 => return "XK_atilde",
        0xe4 => return "XK_adiaeresis",
        0xe5 => return "XK_aring",
        0xe6 => return "XK_ae",
        0xe7 => return "XK_ccedilla",
        0xe8 => return "XK_egrave",
        0xe9 => return "XK_eacute",
        0xea => return "XK_ecircumflex",
        0xeb => return "XK_ediaeresis",
        0xec => return "XK_igrave",
        0xed => return "XK_iacute",
        0xee => return "XK_icircumflex",
        0xef => return "XK_idiaeresis",
        0xf0 => return "XK_eth",
        0xf1 => return "XK_ntilde",
        0xf2 => return "XK_ograve",
        0xf3 => return "XK_oacute",
        0xf4 => return "XK_ocircumflex",
        0xf5 => return "XK_otilde",
        0xf6 => return "XK_odiaeresis",
        0xf7 => return "XK_division",
        0xf8 => return "XK_oslash",
        0xf9 => return "XK_ugrave",
        0xfa => return "XK_uacute",
        0xfb => return "XK_ucircumflex",
        0xfc => return "XK_udiaeresis",
        0xfd => return "XK_yacute",
        0xfe => return "XK_thorn",
        0xff => return "XK_ydiaeresis",
        0x1a1 => return "XK_Aogonek",
        0x1a2 => return "XK_breve",
        0x1a3 => return "XK_Lstroke",
        0x1a5 => return "XK_Lcaron",
        0x1a6 => return "XK_Sacute",
        0x1a9 => return "XK_Scaron",
        0x1aa => return "XK_Scedilla",
        0x1ab => return "XK_Tcaron",
        0x1ac => return "XK_Zacute",
        0x1ae => return "XK_Zcaron",
        0x1af => return "XK_Zabovedot",
        0x1b1 => return "XK_aogonek",
        0x1b2 => return "XK_ogonek",
        0x1b3 => return "XK_lstroke",
        0x1b5 => return "XK_lcaron",
        0x1b6 => return "XK_sacute",
        0x1b7 => return "XK_caron",
        0x1b9 => return "XK_scaron",
        0x1ba => return "XK_scedilla",
        0x1bb => return "XK_tcaron",
        0x1bc => return "XK_zacute",
        0x1bd => return "XK_doubleacute",
        0x1be => return "XK_zcaron",
        0x1bf => return "XK_zabovedot",
        0x1c0 => return "XK_Racute",
        0x1c3 => return "XK_Abreve",
        0x1c5 => return "XK_Lacute",
        0x1c6 => return "XK_Cacute",
        0x1c8 => return "XK_Ccaron",
        0x1ca => return "XK_Eogonek",
        0x1cc => return "XK_Ecaron",
        0x1cf => return "XK_Dcaron",
        0x1d0 => return "XK_Dstroke",
        0x1d1 => return "XK_Nacute",
        0x1d2 => return "XK_Ncaron",
        0x1d5 => return "XK_Odoubleacute",
        0x1d8 => return "XK_Rcaron",
        0x1d9 => return "XK_Uring",
        0x1db => return "XK_Udoubleacute",
        0x1de => return "XK_Tcedilla",
        0x1e0 => return "XK_racute",
        0x1e3 => return "XK_abreve",
        0x1e5 => return "XK_lacute",
        0x1e6 => return "XK_cacute",
        0x1e8 => return "XK_ccaron",
        0x1ea => return "XK_eogonek",
        0x1ec => return "XK_ecaron",
        0x1ef => return "XK_dcaron",
        0x1f0 => return "XK_dstroke",
        0x1f1 => return "XK_nacute",
        0x1f2 => return "XK_ncaron",
        0x1f5 => return "XK_odoubleacute",
        0x1f8 => return "XK_rcaron",
        0x1f9 => return "XK_uring",
        0x1fb => return "XK_udoubleacute",
        0x1fe => return "XK_tcedilla",
        0x1ff => return "XK_abovedot",
        0x2a1 => return "XK_Hstroke",
        0x2a6 => return "XK_Hcircumflex",
        0x2a9 => return "XK_Iabovedot",
        0x2ab => return "XK_Gbreve",
        0x2ac => return "XK_Jcircumflex",
        0x2b1 => return "XK_hstroke",
        0x2b6 => return "XK_hcircumflex",
        0x2b9 => return "XK_idotless",
        0x2bb => return "XK_gbreve",
        0x2bc => return "XK_jcircumflex",
        0x2c5 => return "XK_Cabovedot",
        0x2c6 => return "XK_Ccircumflex",
        0x2d5 => return "XK_Gabovedot",
        0x2d8 => return "XK_Gcircumflex",
        0x2dd => return "XK_Ubreve",
        0x2de => return "XK_Scircumflex",
        0x2e5 => return "XK_cabovedot",
        0x2e6 => return "XK_ccircumflex",
        0x2f5 => return "XK_gabovedot",
        0x2f8 => return "XK_gcircumflex",
        0x2fd => return "XK_ubreve",
        0x2fe => return "XK_scircumflex",
        0x3a2 => return "XK_kra",
        0x3a3 => return "XK_Rcedilla",
        0x3a5 => return "XK_Itilde",
        0x3a6 => return "XK_Lcedilla",
        0x3aa => return "XK_Emacron",
        0x3ab => return "XK_Gcedilla",
        0x3ac => return "XK_Tslash",
        0x3b3 => return "XK_rcedilla",
        0x3b5 => return "XK_itilde",
        0x3b6 => return "XK_lcedilla",
        0x3ba => return "XK_emacron",
        0x3bb => return "XK_gcedilla",
        0x3bc => return "XK_tslash",
        0x3bd => return "XK_ENG",
        0x3bf => return "XK_eng",
        0x3c0 => return "XK_Amacron",
        0x3c7 => return "XK_Iogonek",
        0x3cc => return "XK_Eabovedot",
        0x3cf => return "XK_Imacron",
        0x3d1 => return "XK_Ncedilla",
        0x3d2 => return "XK_Omacron",
        0x3d3 => return "XK_Kcedilla",
        0x3d9 => return "XK_Uogonek",
        0x3dd => return "XK_Utilde",
        0x3de => return "XK_Umacron",
        0x3e0 => return "XK_amacron",
        0x3e7 => return "XK_iogonek",
        0x3ec => return "XK_eabovedot",
        0x3ef => return "XK_imacron",
        0x3f1 => return "XK_ncedilla",
        0x3f2 => return "XK_omacron",
        0x3f3 => return "XK_kcedilla",
        0x3f9 => return "XK_uogonek",
        0x3fd => return "XK_utilde",
        0x3fe => return "XK_umacron",
        0x1000174 => return "XK_Wcircumflex",
        0x1000175 => return "XK_wcircumflex",
        0x1000176 => return "XK_Ycircumflex",
        0x1000177 => return "XK_ycircumflex",
        0x1001e02 => return "XK_Babovedot",
        0x1001e03 => return "XK_babovedot",
        0x1001e0a => return "XK_Dabovedot",
        0x1001e0b => return "XK_dabovedot",
        0x1001e1e => return "XK_Fabovedot",
        0x1001e1f => return "XK_fabovedot",
        0x1001e40 => return "XK_Mabovedot",
        0x1001e41 => return "XK_mabovedot",
        0x1001e56 => return "XK_Pabovedot",
        0x1001e57 => return "XK_pabovedot",
        0x1001e60 => return "XK_Sabovedot",
        0x1001e61 => return "XK_sabovedot",
        0x1001e6a => return "XK_Tabovedot",
        0x1001e6b => return "XK_tabovedot",
        0x1001e80 => return "XK_Wgrave",
        0x1001e81 => return "XK_wgrave",
        0x1001e82 => return "XK_Wacute",
        0x1001e83 => return "XK_wacute",
        0x1001e84 => return "XK_Wdiaeresis",
        0x1001e85 => return "XK_wdiaeresis",
        0x1001ef2 => return "XK_Ygrave",
        0x1001ef3 => return "XK_ygrave",
        0x13bc => return "XK_OE",
        0x13bd => return "XK_oe",
        0x13be => return "XK_Ydiaeresis",
        0x47e => return "XK_overline",
        0x4a1 => return "XK_kana_fullstop",
        0x4a2 => return "XK_kana_openingbracket",
        0x4a3 => return "XK_kana_closingbracket",
        0x4a4 => return "XK_kana_comma",
        0x4a5 => return "XK_kana_conjunctive",
        0x4a6 => return "XK_kana_WO",
        0x4a7 => return "XK_kana_a",
        0x4a8 => return "XK_kana_i",
        0x4a9 => return "XK_kana_u",
        0x4aa => return "XK_kana_e",
        0x4ab => return "XK_kana_o",
        0x4ac => return "XK_kana_ya",
        0x4ad => return "XK_kana_yu",
        0x4ae => return "XK_kana_yo",
        0x4af => return "XK_kana_tsu",
        0x4b0 => return "XK_prolongedsound",
        0x4b1 => return "XK_kana_A",
        0x4b2 => return "XK_kana_I",
        0x4b3 => return "XK_kana_U",
        0x4b4 => return "XK_kana_E",
        0x4b5 => return "XK_kana_O",
        0x4b6 => return "XK_kana_KA",
        0x4b7 => return "XK_kana_KI",
        0x4b8 => return "XK_kana_KU",
        0x4b9 => return "XK_kana_KE",
        0x4ba => return "XK_kana_KO",
        0x4bb => return "XK_kana_SA",
        0x4bc => return "XK_kana_SHI",
        0x4bd => return "XK_kana_SU",
        0x4be => return "XK_kana_SE",
        0x4bf => return "XK_kana_SO",
        0x4c0 => return "XK_kana_TA",
        0x4c1 => return "XK_kana_CHI",
        0x4c2 => return "XK_kana_TSU",
        0x4c3 => return "XK_kana_TE",
        0x4c4 => return "XK_kana_TO",
        0x4c5 => return "XK_kana_NA",
        0x4c6 => return "XK_kana_NI",
        0x4c7 => return "XK_kana_NU",
        0x4c8 => return "XK_kana_NE",
        0x4c9 => return "XK_kana_NO",
        0x4ca => return "XK_kana_HA",
        0x4cb => return "XK_kana_HI",
        0x4cc => return "XK_kana_FU",
        0x4cd => return "XK_kana_HE",
        0x4ce => return "XK_kana_HO",
        0x4cf => return "XK_kana_MA",
        0x4d0 => return "XK_kana_MI",
        0x4d1 => return "XK_kana_MU",
        0x4d2 => return "XK_kana_ME",
        0x4d3 => return "XK_kana_MO",
        0x4d4 => return "XK_kana_YA",
        0x4d5 => return "XK_kana_YU",
        0x4d6 => return "XK_kana_YO",
        0x4d7 => return "XK_kana_RA",
        0x4d8 => return "XK_kana_RI",
        0x4d9 => return "XK_kana_RU",
        0x4da => return "XK_kana_RE",
        0x4db => return "XK_kana_RO",
        0x4dc => return "XK_kana_WA",
        0x4dd => return "XK_kana_N",
        0x4de => return "XK_voicedsound",
        0x4df => return "XK_semivoicedsound",
        0x10006f0 => return "XK_Farsi_0",
        0x10006f1 => return "XK_Farsi_1",
        0x10006f2 => return "XK_Farsi_2",
        0x10006f3 => return "XK_Farsi_3",
        0x10006f4 => return "XK_Farsi_4",
        0x10006f5 => return "XK_Farsi_5",
        0x10006f6 => return "XK_Farsi_6",
        0x10006f7 => return "XK_Farsi_7",
        0x10006f8 => return "XK_Farsi_8",
        0x10006f9 => return "XK_Farsi_9",
        0x100066a => return "XK_Arabic_percent",
        0x1000670 => return "XK_Arabic_superscript_alef",
        0x1000679 => return "XK_Arabic_tteh",
        0x100067e => return "XK_Arabic_peh",
        0x1000686 => return "XK_Arabic_tcheh",
        0x1000688 => return "XK_Arabic_ddal",
        0x1000691 => return "XK_Arabic_rreh",
        0x5ac => return "XK_Arabic_comma",
        0x10006d4 => return "XK_Arabic_fullstop",
        0x1000660 => return "XK_Arabic_0",
        0x1000661 => return "XK_Arabic_1",
        0x1000662 => return "XK_Arabic_2",
        0x1000663 => return "XK_Arabic_3",
        0x1000664 => return "XK_Arabic_4",
        0x1000665 => return "XK_Arabic_5",
        0x1000666 => return "XK_Arabic_6",
        0x1000667 => return "XK_Arabic_7",
        0x1000668 => return "XK_Arabic_8",
        0x1000669 => return "XK_Arabic_9",
        0x5bb => return "XK_Arabic_semicolon",
        0x5bf => return "XK_Arabic_question_mark",
        0x5c1 => return "XK_Arabic_hamza",
        0x5c2 => return "XK_Arabic_maddaonalef",
        0x5c3 => return "XK_Arabic_hamzaonalef",
        0x5c4 => return "XK_Arabic_hamzaonwaw",
        0x5c5 => return "XK_Arabic_hamzaunderalef",
        0x5c6 => return "XK_Arabic_hamzaonyeh",
        0x5c7 => return "XK_Arabic_alef",
        0x5c8 => return "XK_Arabic_beh",
        0x5c9 => return "XK_Arabic_tehmarbuta",
        0x5ca => return "XK_Arabic_teh",
        0x5cb => return "XK_Arabic_theh",
        0x5cc => return "XK_Arabic_jeem",
        0x5cd => return "XK_Arabic_hah",
        0x5ce => return "XK_Arabic_khah",
        0x5cf => return "XK_Arabic_dal",
        0x5d0 => return "XK_Arabic_thal",
        0x5d1 => return "XK_Arabic_ra",
        0x5d2 => return "XK_Arabic_zain",
        0x5d3 => return "XK_Arabic_seen",
        0x5d4 => return "XK_Arabic_sheen",
        0x5d5 => return "XK_Arabic_sad",
        0x5d6 => return "XK_Arabic_dad",
        0x5d7 => return "XK_Arabic_tah",
        0x5d8 => return "XK_Arabic_zah",
        0x5d9 => return "XK_Arabic_ain",
        0x5da => return "XK_Arabic_ghain",
        0x5e0 => return "XK_Arabic_tatweel",
        0x5e1 => return "XK_Arabic_feh",
        0x5e2 => return "XK_Arabic_qaf",
        0x5e3 => return "XK_Arabic_kaf",
        0x5e4 => return "XK_Arabic_lam",
        0x5e5 => return "XK_Arabic_meem",
        0x5e6 => return "XK_Arabic_noon",
        0x5e7 => return "XK_Arabic_ha",
        0x5e8 => return "XK_Arabic_waw",
        0x5e9 => return "XK_Arabic_alefmaksura",
        0x5ea => return "XK_Arabic_yeh",
        0x5eb => return "XK_Arabic_fathatan",
        0x5ec => return "XK_Arabic_dammatan",
        0x5ed => return "XK_Arabic_kasratan",
        0x5ee => return "XK_Arabic_fatha",
        0x5ef => return "XK_Arabic_damma",
        0x5f0 => return "XK_Arabic_kasra",
        0x5f1 => return "XK_Arabic_shadda",
        0x5f2 => return "XK_Arabic_sukun",
        0x1000653 => return "XK_Arabic_madda_above",
        0x1000654 => return "XK_Arabic_hamza_above",
        0x1000655 => return "XK_Arabic_hamza_below",
        0x1000698 => return "XK_Arabic_jeh",
        0x10006a4 => return "XK_Arabic_veh",
        0x10006a9 => return "XK_Arabic_keheh",
        0x10006af => return "XK_Arabic_gaf",
        0x10006ba => return "XK_Arabic_noon_ghunna",
        0x10006be => return "XK_Arabic_heh_doachashmee",
        0x10006cc => return "XK_Farsi_yeh",
        0x10006d2 => return "XK_Arabic_yeh_baree",
        0x10006c1 => return "XK_Arabic_heh_goal",
        0x1000492 => return "XK_Cyrillic_GHE_bar",
        0x1000493 => return "XK_Cyrillic_ghe_bar",
        0x1000496 => return "XK_Cyrillic_ZHE_descender",
        0x1000497 => return "XK_Cyrillic_zhe_descender",
        0x100049a => return "XK_Cyrillic_KA_descender",
        0x100049b => return "XK_Cyrillic_ka_descender",
        0x100049c => return "XK_Cyrillic_KA_vertstroke",
        0x100049d => return "XK_Cyrillic_ka_vertstroke",
        0x10004a2 => return "XK_Cyrillic_EN_descender",
        0x10004a3 => return "XK_Cyrillic_en_descender",
        0x10004ae => return "XK_Cyrillic_U_straight",
        0x10004af => return "XK_Cyrillic_u_straight",
        0x10004b0 => return "XK_Cyrillic_U_straight_bar",
        0x10004b1 => return "XK_Cyrillic_u_straight_bar",
        0x10004b2 => return "XK_Cyrillic_HA_descender",
        0x10004b3 => return "XK_Cyrillic_ha_descender",
        0x10004b6 => return "XK_Cyrillic_CHE_descender",
        0x10004b7 => return "XK_Cyrillic_che_descender",
        0x10004b8 => return "XK_Cyrillic_CHE_vertstroke",
        0x10004b9 => return "XK_Cyrillic_che_vertstroke",
        else => return null,
    }
}

pub fn keysymFromNamePart1(s: []const u8): (u32)? {
    if (std.mem.eql(u8, s, "XK_NoSymbol")) { return 0x0; }
    if (std.mem.eql(u8, s, "XK_VoidSymbol")) { return 0xffffff; }
    if (std.mem.eql(u8, s, "XK_BackSpace")) { return 0xff08; }
    if (std.mem.eql(u8, s, "XK_Tab")) { return 0xff09; }
    if (std.mem.eql(u8, s, "XK_Linefeed")) { return 0xff0a; }
    if (std.mem.eql(u8, s, "XK_Clear")) { return 0xff0b; }
    if (std.mem.eql(u8, s, "XK_Return")) { return 0xff0d; }
    if (std.mem.eql(u8, s, "XK_Pause")) { return 0xff13; }
    if (std.mem.eql(u8, s, "XK_Scroll_Lock")) { return 0xff14; }
    if (std.mem.eql(u8, s, "XK_Sys_Req")) { return 0xff15; }
    if (std.mem.eql(u8, s, "XK_Escape")) { return 0xff1b; }
    if (std.mem.eql(u8, s, "XK_Delete")) { return 0xffff; }
    if (std.mem.eql(u8, s, "XK_Multi_key")) { return 0xff20; }
    if (std.mem.eql(u8, s, "XK_Codeinput")) { return 0xff37; }
    if (std.mem.eql(u8, s, "XK_SingleCandidate")) { return 0xff3c; }
    if (std.mem.eql(u8, s, "XK_MultipleCandidate")) { return 0xff3d; }
    if (std.mem.eql(u8, s, "XK_PreviousCandidate")) { return 0xff3e; }
    if (std.mem.eql(u8, s, "XK_Kanji")) { return 0xff21; }
    if (std.mem.eql(u8, s, "XK_Muhenkan")) { return 0xff22; }
    if (std.mem.eql(u8, s, "XK_Henkan_Mode")) { return 0xff23; }
    if (std.mem.eql(u8, s, "XK_Romaji")) { return 0xff24; }
    if (std.mem.eql(u8, s, "XK_Hiragana")) { return 0xff25; }
    if (std.mem.eql(u8, s, "XK_Katakana")) { return 0xff26; }
    if (std.mem.eql(u8, s, "XK_Hiragana_Katakana")) { return 0xff27; }
    if (std.mem.eql(u8, s, "XK_Zenkaku")) { return 0xff28; }
    if (std.mem.eql(u8, s, "XK_Hankaku")) { return 0xff29; }
    if (std.mem.eql(u8, s, "XK_Zenkaku_Hankaku")) { return 0xff2a; }
    if (std.mem.eql(u8, s, "XK_Touroku")) { return 0xff2b; }
    if (std.mem.eql(u8, s, "XK_Massyo")) { return 0xff2c; }
    if (std.mem.eql(u8, s, "XK_Kana_Lock")) { return 0xff2d; }
    if (std.mem.eql(u8, s, "XK_Kana_Shift")) { return 0xff2e; }
    if (std.mem.eql(u8, s, "XK_Eisu_Shift")) { return 0xff2f; }
    if (std.mem.eql(u8, s, "XK_Eisu_toggle")) { return 0xff30; }
    if (std.mem.eql(u8, s, "XK_Home")) { return 0xff50; }
    if (std.mem.eql(u8, s, "XK_Left")) { return 0xff51; }
    if (std.mem.eql(u8, s, "XK_Up")) { return 0xff52; }
    if (std.mem.eql(u8, s, "XK_Right")) { return 0xff53; }
    if (std.mem.eql(u8, s, "XK_Down")) { return 0xff54; }
    if (std.mem.eql(u8, s, "XK_Prior")) { return 0xff55; }
    if (std.mem.eql(u8, s, "XK_Next")) { return 0xff56; }
    if (std.mem.eql(u8, s, "XK_End")) { return 0xff57; }
    if (std.mem.eql(u8, s, "XK_Begin")) { return 0xff58; }
    if (std.mem.eql(u8, s, "XK_Select")) { return 0xff60; }
    if (std.mem.eql(u8, s, "XK_Print")) { return 0xff61; }
    if (std.mem.eql(u8, s, "XK_Execute")) { return 0xff62; }
    if (std.mem.eql(u8, s, "XK_Insert")) { return 0xff63; }
    if (std.mem.eql(u8, s, "XK_Undo")) { return 0xff65; }
    if (std.mem.eql(u8, s, "XK_Redo")) { return 0xff66; }
    if (std.mem.eql(u8, s, "XK_Menu")) { return 0xff67; }
    if (std.mem.eql(u8, s, "XK_Find")) { return 0xff68; }
    if (std.mem.eql(u8, s, "XK_Cancel")) { return 0xff69; }
    if (std.mem.eql(u8, s, "XK_Help")) { return 0xff6a; }
    if (std.mem.eql(u8, s, "XK_Break")) { return 0xff6b; }
    if (std.mem.eql(u8, s, "XK_Mode_switch")) { return 0xff7e; }
    if (std.mem.eql(u8, s, "XK_Num_Lock")) { return 0xff7f; }
    if (std.mem.eql(u8, s, "XK_KP_Space")) { return 0xff80; }
    if (std.mem.eql(u8, s, "XK_KP_Tab")) { return 0xff89; }
    if (std.mem.eql(u8, s, "XK_KP_Enter")) { return 0xff8d; }
    if (std.mem.eql(u8, s, "XK_KP_F1")) { return 0xff91; }
    if (std.mem.eql(u8, s, "XK_KP_F2")) { return 0xff92; }
    if (std.mem.eql(u8, s, "XK_KP_F3")) { return 0xff93; }
    if (std.mem.eql(u8, s, "XK_KP_F4")) { return 0xff94; }
    if (std.mem.eql(u8, s, "XK_KP_Home")) { return 0xff95; }
    if (std.mem.eql(u8, s, "XK_KP_Left")) { return 0xff96; }
    if (std.mem.eql(u8, s, "XK_KP_Up")) { return 0xff97; }
    if (std.mem.eql(u8, s, "XK_KP_Right")) { return 0xff98; }
    if (std.mem.eql(u8, s, "XK_KP_Down")) { return 0xff99; }
    if (std.mem.eql(u8, s, "XK_KP_Prior")) { return 0xff9a; }
    if (std.mem.eql(u8, s, "XK_KP_Next")) { return 0xff9b; }
    if (std.mem.eql(u8, s, "XK_KP_End")) { return 0xff9c; }
    if (std.mem.eql(u8, s, "XK_KP_Begin")) { return 0xff9d; }
    if (std.mem.eql(u8, s, "XK_KP_Insert")) { return 0xff9e; }
    if (std.mem.eql(u8, s, "XK_KP_Delete")) { return 0xff9f; }
    if (std.mem.eql(u8, s, "XK_KP_Equal")) { return 0xffbd; }
    if (std.mem.eql(u8, s, "XK_KP_Multiply")) { return 0xffaa; }
    if (std.mem.eql(u8, s, "XK_KP_Add")) { return 0xffab; }
    if (std.mem.eql(u8, s, "XK_KP_Separator")) { return 0xffac; }
    if (std.mem.eql(u8, s, "XK_KP_Subtract")) { return 0xffad; }
    if (std.mem.eql(u8, s, "XK_KP_Decimal")) { return 0xffae; }
    if (std.mem.eql(u8, s, "XK_KP_Divide")) { return 0xffaf; }
    if (std.mem.eql(u8, s, "XK_KP_0")) { return 0xffb0; }
    if (std.mem.eql(u8, s, "XK_KP_1")) { return 0xffb1; }
    if (std.mem.eql(u8, s, "XK_KP_2")) { return 0xffb2; }
    if (std.mem.eql(u8, s, "XK_KP_3")) { return 0xffb3; }
    if (std.mem.eql(u8, s, "XK_KP_4")) { return 0xffb4; }
    if (std.mem.eql(u8, s, "XK_KP_5")) { return 0xffb5; }
    if (std.mem.eql(u8, s, "XK_KP_6")) { return 0xffb6; }
    if (std.mem.eql(u8, s, "XK_KP_7")) { return 0xffb7; }
    if (std.mem.eql(u8, s, "XK_KP_8")) { return 0xffb8; }
    if (std.mem.eql(u8, s, "XK_KP_9")) { return 0xffb9; }
    if (std.mem.eql(u8, s, "XK_F1")) { return 0xffbe; }
    if (std.mem.eql(u8, s, "XK_F2")) { return 0xffbf; }
    if (std.mem.eql(u8, s, "XK_F3")) { return 0xffc0; }
    if (std.mem.eql(u8, s, "XK_F4")) { return 0xffc1; }
    if (std.mem.eql(u8, s, "XK_F5")) { return 0xffc2; }
    if (std.mem.eql(u8, s, "XK_F6")) { return 0xffc3; }
    if (std.mem.eql(u8, s, "XK_F7")) { return 0xffc4; }
    if (std.mem.eql(u8, s, "XK_F8")) { return 0xffc5; }
    if (std.mem.eql(u8, s, "XK_F9")) { return 0xffc6; }
    if (std.mem.eql(u8, s, "XK_F10")) { return 0xffc7; }
    if (std.mem.eql(u8, s, "XK_F11")) { return 0xffc8; }
    if (std.mem.eql(u8, s, "XK_F12")) { return 0xffc9; }
    if (std.mem.eql(u8, s, "XK_F13")) { return 0xffca; }
    if (std.mem.eql(u8, s, "XK_F14")) { return 0xffcb; }
    if (std.mem.eql(u8, s, "XK_F15")) { return 0xffcc; }
    if (std.mem.eql(u8, s, "XK_F16")) { return 0xffcd; }
    if (std.mem.eql(u8, s, "XK_F17")) { return 0xffce; }
    if (std.mem.eql(u8, s, "XK_F18")) { return 0xffcf; }
    if (std.mem.eql(u8, s, "XK_F19")) { return 0xffd0; }
    if (std.mem.eql(u8, s, "XK_F20")) { return 0xffd1; }
    if (std.mem.eql(u8, s, "XK_F21")) { return 0xffd2; }
    if (std.mem.eql(u8, s, "XK_F22")) { return 0xffd3; }
    if (std.mem.eql(u8, s, "XK_F23")) { return 0xffd4; }
    if (std.mem.eql(u8, s, "XK_F24")) { return 0xffd5; }
    if (std.mem.eql(u8, s, "XK_F25")) { return 0xffd6; }
    if (std.mem.eql(u8, s, "XK_F26")) { return 0xffd7; }
    if (std.mem.eql(u8, s, "XK_F27")) { return 0xffd8; }
    if (std.mem.eql(u8, s, "XK_F28")) { return 0xffd9; }
    if (std.mem.eql(u8, s, "XK_F29")) { return 0xffda; }
    if (std.mem.eql(u8, s, "XK_F30")) { return 0xffdb; }
    if (std.mem.eql(u8, s, "XK_F31")) { return 0xffdc; }
    if (std.mem.eql(u8, s, "XK_F32")) { return 0xffdd; }
    if (std.mem.eql(u8, s, "XK_F33")) { return 0xffde; }
    if (std.mem.eql(u8, s, "XK_F34")) { return 0xffdf; }
    if (std.mem.eql(u8, s, "XK_F35")) { return 0xffe0; }
    if (std.mem.eql(u8, s, "XK_Shift_L")) { return 0xffe1; }
    if (std.mem.eql(u8, s, "XK_Shift_R")) { return 0xffe2; }
    if (std.mem.eql(u8, s, "XK_Control_L")) { return 0xffe3; }
    if (std.mem.eql(u8, s, "XK_Control_R")) { return 0xffe4; }
    if (std.mem.eql(u8, s, "XK_Caps_Lock")) { return 0xffe5; }
    if (std.mem.eql(u8, s, "XK_Shift_Lock")) { return 0xffe6; }
    if (std.mem.eql(u8, s, "XK_Meta_L")) { return 0xffe7; }
    if (std.mem.eql(u8, s, "XK_Meta_R")) { return 0xffe8; }
    if (std.mem.eql(u8, s, "XK_Alt_L")) { return 0xffe9; }
    if (std.mem.eql(u8, s, "XK_Alt_R")) { return 0xffea; }
    if (std.mem.eql(u8, s, "XK_Super_L")) { return 0xffeb; }
    if (std.mem.eql(u8, s, "XK_Super_R")) { return 0xffec; }
    if (std.mem.eql(u8, s, "XK_Hyper_L")) { return 0xffed; }
    if (std.mem.eql(u8, s, "XK_Hyper_R")) { return 0xffee; }
    if (std.mem.eql(u8, s, "XK_ISO_Lock")) { return 0xfe01; }
    if (std.mem.eql(u8, s, "XK_ISO_Level2_Latch")) { return 0xfe02; }
    if (std.mem.eql(u8, s, "XK_ISO_Level3_Shift")) { return 0xfe03; }
    if (std.mem.eql(u8, s, "XK_ISO_Level3_Latch")) { return 0xfe04; }
    if (std.mem.eql(u8, s, "XK_ISO_Level3_Lock")) { return 0xfe05; }
    if (std.mem.eql(u8, s, "XK_ISO_Level5_Shift")) { return 0xfe11; }
    if (std.mem.eql(u8, s, "XK_ISO_Level5_Latch")) { return 0xfe12; }
    if (std.mem.eql(u8, s, "XK_ISO_Level5_Lock")) { return 0xfe13; }
    if (std.mem.eql(u8, s, "XK_ISO_Group_Latch")) { return 0xfe06; }
    if (std.mem.eql(u8, s, "XK_ISO_Group_Lock")) { return 0xfe07; }
    if (std.mem.eql(u8, s, "XK_ISO_Next_Group")) { return 0xfe08; }
    if (std.mem.eql(u8, s, "XK_ISO_Next_Group_Lock")) { return 0xfe09; }
    if (std.mem.eql(u8, s, "XK_ISO_Prev_Group")) { return 0xfe0a; }
    if (std.mem.eql(u8, s, "XK_ISO_Prev_Group_Lock")) { return 0xfe0b; }
    if (std.mem.eql(u8, s, "XK_ISO_First_Group")) { return 0xfe0c; }
    if (std.mem.eql(u8, s, "XK_ISO_First_Group_Lock")) { return 0xfe0d; }
    if (std.mem.eql(u8, s, "XK_ISO_Last_Group")) { return 0xfe0e; }
    if (std.mem.eql(u8, s, "XK_ISO_Last_Group_Lock")) { return 0xfe0f; }
    if (std.mem.eql(u8, s, "XK_ISO_Left_Tab")) { return 0xfe20; }
    if (std.mem.eql(u8, s, "XK_ISO_Move_Line_Up")) { return 0xfe21; }
    if (std.mem.eql(u8, s, "XK_ISO_Move_Line_Down")) { return 0xfe22; }
    if (std.mem.eql(u8, s, "XK_ISO_Partial_Line_Up")) { return 0xfe23; }
    if (std.mem.eql(u8, s, "XK_ISO_Partial_Line_Down")) { return 0xfe24; }
    if (std.mem.eql(u8, s, "XK_ISO_Partial_Space_Left")) { return 0xfe25; }
    if (std.mem.eql(u8, s, "XK_ISO_Partial_Space_Right")) { return 0xfe26; }
    if (std.mem.eql(u8, s, "XK_ISO_Set_Margin_Left")) { return 0xfe27; }
    if (std.mem.eql(u8, s, "XK_ISO_Set_Margin_Right")) { return 0xfe28; }
    if (std.mem.eql(u8, s, "XK_ISO_Release_Margin_Left")) { return 0xfe29; }
    if (std.mem.eql(u8, s, "XK_ISO_Release_Margin_Right")) { return 0xfe2a; }
    if (std.mem.eql(u8, s, "XK_ISO_Release_Both_Margins")) { return 0xfe2b; }
    if (std.mem.eql(u8, s, "XK_ISO_Fast_Cursor_Left")) { return 0xfe2c; }
    if (std.mem.eql(u8, s, "XK_ISO_Fast_Cursor_Right")) { return 0xfe2d; }
    if (std.mem.eql(u8, s, "XK_ISO_Fast_Cursor_Up")) { return 0xfe2e; }
    if (std.mem.eql(u8, s, "XK_ISO_Fast_Cursor_Down")) { return 0xfe2f; }
    if (std.mem.eql(u8, s, "XK_ISO_Continuous_Underline")) { return 0xfe30; }
    if (std.mem.eql(u8, s, "XK_ISO_Discontinuous_Underline")) { return 0xfe31; }
    if (std.mem.eql(u8, s, "XK_ISO_Emphasize")) { return 0xfe32; }
    if (std.mem.eql(u8, s, "XK_ISO_Center_Object")) { return 0xfe33; }
    if (std.mem.eql(u8, s, "XK_ISO_Enter")) { return 0xfe34; }
    if (std.mem.eql(u8, s, "XK_dead_grave")) { return 0xfe50; }
    if (std.mem.eql(u8, s, "XK_dead_acute")) { return 0xfe51; }
    if (std.mem.eql(u8, s, "XK_dead_circumflex")) { return 0xfe52; }
    if (std.mem.eql(u8, s, "XK_dead_tilde")) { return 0xfe53; }
    if (std.mem.eql(u8, s, "XK_dead_macron")) { return 0xfe54; }
    if (std.mem.eql(u8, s, "XK_dead_breve")) { return 0xfe55; }
    if (std.mem.eql(u8, s, "XK_dead_abovedot")) { return 0xfe56; }
    if (std.mem.eql(u8, s, "XK_dead_diaeresis")) { return 0xfe57; }
    if (std.mem.eql(u8, s, "XK_dead_abovering")) { return 0xfe58; }
    if (std.mem.eql(u8, s, "XK_dead_doubleacute")) { return 0xfe59; }
    if (std.mem.eql(u8, s, "XK_dead_caron")) { return 0xfe5a; }
    if (std.mem.eql(u8, s, "XK_dead_cedilla")) { return 0xfe5b; }
    if (std.mem.eql(u8, s, "XK_dead_ogonek")) { return 0xfe5c; }
    if (std.mem.eql(u8, s, "XK_dead_iota")) { return 0xfe5d; }
    if (std.mem.eql(u8, s, "XK_dead_voiced_sound")) { return 0xfe5e; }
    if (std.mem.eql(u8, s, "XK_dead_semivoiced_sound")) { return 0xfe5f; }
    if (std.mem.eql(u8, s, "XK_dead_belowdot")) { return 0xfe60; }
    if (std.mem.eql(u8, s, "XK_dead_hook")) { return 0xfe61; }
    if (std.mem.eql(u8, s, "XK_dead_horn")) { return 0xfe62; }
    if (std.mem.eql(u8, s, "XK_dead_stroke")) { return 0xfe63; }
    if (std.mem.eql(u8, s, "XK_dead_abovecomma")) { return 0xfe64; }
    if (std.mem.eql(u8, s, "XK_dead_abovereversedcomma")) { return 0xfe65; }
    if (std.mem.eql(u8, s, "XK_dead_doublegrave")) { return 0xfe66; }
    if (std.mem.eql(u8, s, "XK_dead_belowring")) { return 0xfe67; }
    if (std.mem.eql(u8, s, "XK_dead_belowmacron")) { return 0xfe68; }
    if (std.mem.eql(u8, s, "XK_dead_belowcircumflex")) { return 0xfe69; }
    if (std.mem.eql(u8, s, "XK_dead_belowtilde")) { return 0xfe6a; }
    if (std.mem.eql(u8, s, "XK_dead_belowbreve")) { return 0xfe6b; }
    if (std.mem.eql(u8, s, "XK_dead_belowdiaeresis")) { return 0xfe6c; }
    if (std.mem.eql(u8, s, "XK_dead_invertedbreve")) { return 0xfe6d; }
    if (std.mem.eql(u8, s, "XK_dead_belowcomma")) { return 0xfe6e; }
    if (std.mem.eql(u8, s, "XK_dead_currency")) { return 0xfe6f; }
    if (std.mem.eql(u8, s, "XK_dead_lowline")) { return 0xfe90; }
    if (std.mem.eql(u8, s, "XK_dead_aboveverticalline")) { return 0xfe91; }
    if (std.mem.eql(u8, s, "XK_dead_belowverticalline")) { return 0xfe92; }
    if (std.mem.eql(u8, s, "XK_dead_longsolidusoverlay")) { return 0xfe93; }
    if (std.mem.eql(u8, s, "XK_dead_a")) { return 0xfe80; }
    if (std.mem.eql(u8, s, "XK_dead_A")) { return 0xfe81; }
    if (std.mem.eql(u8, s, "XK_dead_e")) { return 0xfe82; }
    if (std.mem.eql(u8, s, "XK_dead_E")) { return 0xfe83; }
    if (std.mem.eql(u8, s, "XK_dead_i")) { return 0xfe84; }
    if (std.mem.eql(u8, s, "XK_dead_I")) { return 0xfe85; }
    if (std.mem.eql(u8, s, "XK_dead_o")) { return 0xfe86; }
    if (std.mem.eql(u8, s, "XK_dead_O")) { return 0xfe87; }
    if (std.mem.eql(u8, s, "XK_dead_u")) { return 0xfe88; }
    if (std.mem.eql(u8, s, "XK_dead_U")) { return 0xfe89; }
    if (std.mem.eql(u8, s, "XK_dead_small_schwa")) { return 0xfe8a; }
    if (std.mem.eql(u8, s, "XK_dead_capital_schwa")) { return 0xfe8b; }
    if (std.mem.eql(u8, s, "XK_dead_greek")) { return 0xfe8c; }
    if (std.mem.eql(u8, s, "XK_dead_hamza")) { return 0xfe8d; }
    if (std.mem.eql(u8, s, "XK_First_Virtual_Screen")) { return 0xfed0; }
    if (std.mem.eql(u8, s, "XK_Prev_Virtual_Screen")) { return 0xfed1; }
    if (std.mem.eql(u8, s, "XK_Next_Virtual_Screen")) { return 0xfed2; }
    if (std.mem.eql(u8, s, "XK_Last_Virtual_Screen")) { return 0xfed4; }
    if (std.mem.eql(u8, s, "XK_Terminate_Server")) { return 0xfed5; }
    if (std.mem.eql(u8, s, "XK_AccessX_Enable")) { return 0xfe70; }
    if (std.mem.eql(u8, s, "XK_AccessX_Feedback_Enable")) { return 0xfe71; }
    if (std.mem.eql(u8, s, "XK_RepeatKeys_Enable")) { return 0xfe72; }
    if (std.mem.eql(u8, s, "XK_SlowKeys_Enable")) { return 0xfe73; }
    if (std.mem.eql(u8, s, "XK_BounceKeys_Enable")) { return 0xfe74; }
    if (std.mem.eql(u8, s, "XK_StickyKeys_Enable")) { return 0xfe75; }
    if (std.mem.eql(u8, s, "XK_MouseKeys_Enable")) { return 0xfe76; }
    if (std.mem.eql(u8, s, "XK_MouseKeys_Accel_Enable")) { return 0xfe77; }
    if (std.mem.eql(u8, s, "XK_Overlay1_Enable")) { return 0xfe78; }
    if (std.mem.eql(u8, s, "XK_Overlay2_Enable")) { return 0xfe79; }
    if (std.mem.eql(u8, s, "XK_AudibleBell_Enable")) { return 0xfe7a; }
    if (std.mem.eql(u8, s, "XK_Pointer_Left")) { return 0xfee0; }
    if (std.mem.eql(u8, s, "XK_Pointer_Right")) { return 0xfee1; }
    if (std.mem.eql(u8, s, "XK_Pointer_Up")) { return 0xfee2; }
    if (std.mem.eql(u8, s, "XK_Pointer_Down")) { return 0xfee3; }
    if (std.mem.eql(u8, s, "XK_Pointer_UpLeft")) { return 0xfee4; }
    if (std.mem.eql(u8, s, "XK_Pointer_UpRight")) { return 0xfee5; }
    if (std.mem.eql(u8, s, "XK_Pointer_DownLeft")) { return 0xfee6; }
    if (std.mem.eql(u8, s, "XK_Pointer_DownRight")) { return 0xfee7; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button_Dflt")) { return 0xfee8; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button1")) { return 0xfee9; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button2")) { return 0xfeea; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button3")) { return 0xfeeb; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button4")) { return 0xfeec; }
    if (std.mem.eql(u8, s, "XK_Pointer_Button5")) { return 0xfeed; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick_Dflt")) { return 0xfeee; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick1")) { return 0xfeef; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick2")) { return 0xfef0; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick3")) { return 0xfef1; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick4")) { return 0xfef2; }
    if (std.mem.eql(u8, s, "XK_Pointer_DblClick5")) { return 0xfef3; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag_Dflt")) { return 0xfef4; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag1")) { return 0xfef5; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag2")) { return 0xfef6; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag3")) { return 0xfef7; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag4")) { return 0xfef8; }
    if (std.mem.eql(u8, s, "XK_Pointer_Drag5")) { return 0xfefd; }
    if (std.mem.eql(u8, s, "XK_Pointer_EnableKeys")) { return 0xfef9; }
    if (std.mem.eql(u8, s, "XK_Pointer_Accelerate")) { return 0xfefa; }
    if (std.mem.eql(u8, s, "XK_Pointer_DfltBtnNext")) { return 0xfefb; }
    if (std.mem.eql(u8, s, "XK_Pointer_DfltBtnPrev")) { return 0xfefc; }
    if (std.mem.eql(u8, s, "XK_ch")) { return 0xfea0; }
    if (std.mem.eql(u8, s, "XK_Ch")) { return 0xfea1; }
    if (std.mem.eql(u8, s, "XK_CH")) { return 0xfea2; }
    if (std.mem.eql(u8, s, "XK_c_h")) { return 0xfea3; }
    if (std.mem.eql(u8, s, "XK_C_h")) { return 0xfea4; }
    if (std.mem.eql(u8, s, "XK_C_H")) { return 0xfea5; }
    if (std.mem.eql(u8, s, "XK_3270_Duplicate")) { return 0xfd01; }
    if (std.mem.eql(u8, s, "XK_3270_FieldMark")) { return 0xfd02; }
    if (std.mem.eql(u8, s, "XK_3270_Right2")) { return 0xfd03; }
    if (std.mem.eql(u8, s, "XK_3270_Left2")) { return 0xfd04; }
    if (std.mem.eql(u8, s, "XK_3270_BackTab")) { return 0xfd05; }
    if (std.mem.eql(u8, s, "XK_3270_EraseEOF")) { return 0xfd06; }
    if (std.mem.eql(u8, s, "XK_3270_EraseInput")) { return 0xfd07; }
    if (std.mem.eql(u8, s, "XK_3270_Reset")) { return 0xfd08; }
    if (std.mem.eql(u8, s, "XK_3270_Quit")) { return 0xfd09; }
    if (std.mem.eql(u8, s, "XK_3270_PA1")) { return 0xfd0a; }
    if (std.mem.eql(u8, s, "XK_3270_PA2")) { return 0xfd0b; }
    if (std.mem.eql(u8, s, "XK_3270_PA3")) { return 0xfd0c; }
    if (std.mem.eql(u8, s, "XK_3270_Test")) { return 0xfd0d; }
    if (std.mem.eql(u8, s, "XK_3270_Attn")) { return 0xfd0e; }
    if (std.mem.eql(u8, s, "XK_3270_CursorBlink")) { return 0xfd0f; }
    if (std.mem.eql(u8, s, "XK_3270_AltCursor")) { return 0xfd10; }
    if (std.mem.eql(u8, s, "XK_3270_KeyClick")) { return 0xfd11; }
    if (std.mem.eql(u8, s, "XK_3270_Jump")) { return 0xfd12; }
    if (std.mem.eql(u8, s, "XK_3270_Ident")) { return 0xfd13; }
    if (std.mem.eql(u8, s, "XK_3270_Rule")) { return 0xfd14; }
    if (std.mem.eql(u8, s, "XK_3270_Copy")) { return 0xfd15; }
    if (std.mem.eql(u8, s, "XK_3270_Play")) { return 0xfd16; }
    if (std.mem.eql(u8, s, "XK_3270_Setup")) { return 0xfd17; }
    if (std.mem.eql(u8, s, "XK_3270_Record")) { return 0xfd18; }
    if (std.mem.eql(u8, s, "XK_3270_ChangeScreen")) { return 0xfd19; }
    if (std.mem.eql(u8, s, "XK_3270_DeleteWord")) { return 0xfd1a; }
    if (std.mem.eql(u8, s, "XK_3270_ExSelect")) { return 0xfd1b; }
    if (std.mem.eql(u8, s, "XK_3270_CursorSelect")) { return 0xfd1c; }
    if (std.mem.eql(u8, s, "XK_3270_PrintScreen")) { return 0xfd1d; }
    if (std.mem.eql(u8, s, "XK_3270_Enter")) { return 0xfd1e; }
    if (std.mem.eql(u8, s, "XK_space")) { return 0x20; }
    if (std.mem.eql(u8, s, "XK_exclam")) { return 0x21; }
    if (std.mem.eql(u8, s, "XK_quotedbl")) { return 0x22; }
    if (std.mem.eql(u8, s, "XK_numbersign")) { return 0x23; }
    if (std.mem.eql(u8, s, "XK_dollar")) { return 0x24; }
    if (std.mem.eql(u8, s, "XK_percent")) { return 0x25; }
    if (std.mem.eql(u8, s, "XK_ampersand")) { return 0x26; }
    if (std.mem.eql(u8, s, "XK_apostrophe")) { return 0x27; }
    if (std.mem.eql(u8, s, "XK_parenleft")) { return 0x28; }
    if (std.mem.eql(u8, s, "XK_parenright")) { return 0x29; }
    if (std.mem.eql(u8, s, "XK_asterisk")) { return 0x2a; }
    if (std.mem.eql(u8, s, "XK_plus")) { return 0x2b; }
    if (std.mem.eql(u8, s, "XK_comma")) { return 0x2c; }
    if (std.mem.eql(u8, s, "XK_minus")) { return 0x2d; }
    if (std.mem.eql(u8, s, "XK_period")) { return 0x2e; }
    if (std.mem.eql(u8, s, "XK_slash")) { return 0x2f; }
    if (std.mem.eql(u8, s, "XK_0")) { return 0x30; }
    if (std.mem.eql(u8, s, "XK_1")) { return 0x31; }
    if (std.mem.eql(u8, s, "XK_2")) { return 0x32; }
    if (std.mem.eql(u8, s, "XK_3")) { return 0x33; }
    if (std.mem.eql(u8, s, "XK_4")) { return 0x34; }
    if (std.mem.eql(u8, s, "XK_5")) { return 0x35; }
    if (std.mem.eql(u8, s, "XK_6")) { return 0x36; }
    if (std.mem.eql(u8, s, "XK_7")) { return 0x37; }
    if (std.mem.eql(u8, s, "XK_8")) { return 0x38; }
    if (std.mem.eql(u8, s, "XK_9")) { return 0x39; }
    if (std.mem.eql(u8, s, "XK_colon")) { return 0x3a; }
    if (std.mem.eql(u8, s, "XK_semicolon")) { return 0x3b; }
    if (std.mem.eql(u8, s, "XK_less")) { return 0x3c; }
    if (std.mem.eql(u8, s, "XK_equal")) { return 0x3d; }
    if (std.mem.eql(u8, s, "XK_greater")) { return 0x3e; }
    if (std.mem.eql(u8, s, "XK_question")) { return 0x3f; }
    if (std.mem.eql(u8, s, "XK_at")) { return 0x40; }
    if (std.mem.eql(u8, s, "XK_A")) { return 0x41; }
    if (std.mem.eql(u8, s, "XK_B")) { return 0x42; }
    if (std.mem.eql(u8, s, "XK_C")) { return 0x43; }
    if (std.mem.eql(u8, s, "XK_D")) { return 0x44; }
    if (std.mem.eql(u8, s, "XK_E")) { return 0x45; }
    if (std.mem.eql(u8, s, "XK_F")) { return 0x46; }
    if (std.mem.eql(u8, s, "XK_G")) { return 0x47; }
    if (std.mem.eql(u8, s, "XK_H")) { return 0x48; }
    if (std.mem.eql(u8, s, "XK_I")) { return 0x49; }
    if (std.mem.eql(u8, s, "XK_J")) { return 0x4a; }
    if (std.mem.eql(u8, s, "XK_K")) { return 0x4b; }
    if (std.mem.eql(u8, s, "XK_L")) { return 0x4c; }
    if (std.mem.eql(u8, s, "XK_M")) { return 0x4d; }
    if (std.mem.eql(u8, s, "XK_N")) { return 0x4e; }
    if (std.mem.eql(u8, s, "XK_O")) { return 0x4f; }
    if (std.mem.eql(u8, s, "XK_P")) { return 0x50; }
    if (std.mem.eql(u8, s, "XK_Q")) { return 0x51; }
    if (std.mem.eql(u8, s, "XK_R")) { return 0x52; }
    if (std.mem.eql(u8, s, "XK_S")) { return 0x53; }
    if (std.mem.eql(u8, s, "XK_T")) { return 0x54; }
    if (std.mem.eql(u8, s, "XK_U")) { return 0x55; }
    if (std.mem.eql(u8, s, "XK_V")) { return 0x56; }
    if (std.mem.eql(u8, s, "XK_W")) { return 0x57; }
    if (std.mem.eql(u8, s, "XK_X")) { return 0x58; }
    if (std.mem.eql(u8, s, "XK_Y")) { return 0x59; }
    if (std.mem.eql(u8, s, "XK_Z")) { return 0x5a; }
    if (std.mem.eql(u8, s, "XK_bracketleft")) { return 0x5b; }
    if (std.mem.eql(u8, s, "XK_backslash")) { return 0x5c; }
    if (std.mem.eql(u8, s, "XK_bracketright")) { return 0x5d; }
    if (std.mem.eql(u8, s, "XK_asciicircum")) { return 0x5e; }
    if (std.mem.eql(u8, s, "XK_underscore")) { return 0x5f; }
    if (std.mem.eql(u8, s, "XK_grave")) { return 0x60; }
    if (std.mem.eql(u8, s, "XK_a")) { return 0x61; }
    if (std.mem.eql(u8, s, "XK_b")) { return 0x62; }
    if (std.mem.eql(u8, s, "XK_c")) { return 0x63; }
    if (std.mem.eql(u8, s, "XK_d")) { return 0x64; }
    if (std.mem.eql(u8, s, "XK_e")) { return 0x65; }
    if (std.mem.eql(u8, s, "XK_f")) { return 0x66; }
    if (std.mem.eql(u8, s, "XK_g")) { return 0x67; }
    if (std.mem.eql(u8, s, "XK_h")) { return 0x68; }
    if (std.mem.eql(u8, s, "XK_i")) { return 0x69; }
    if (std.mem.eql(u8, s, "XK_j")) { return 0x6a; }
    if (std.mem.eql(u8, s, "XK_k")) { return 0x6b; }
    if (std.mem.eql(u8, s, "XK_l")) { return 0x6c; }
    if (std.mem.eql(u8, s, "XK_m")) { return 0x6d; }
    if (std.mem.eql(u8, s, "XK_n")) { return 0x6e; }
    if (std.mem.eql(u8, s, "XK_o")) { return 0x6f; }
    if (std.mem.eql(u8, s, "XK_p")) { return 0x70; }
    if (std.mem.eql(u8, s, "XK_q")) { return 0x71; }
    if (std.mem.eql(u8, s, "XK_r")) { return 0x72; }
    if (std.mem.eql(u8, s, "XK_s")) { return 0x73; }
    if (std.mem.eql(u8, s, "XK_t")) { return 0x74; }
    if (std.mem.eql(u8, s, "XK_u")) { return 0x75; }
    if (std.mem.eql(u8, s, "XK_v")) { return 0x76; }
    if (std.mem.eql(u8, s, "XK_w")) { return 0x77; }
    if (std.mem.eql(u8, s, "XK_x")) { return 0x78; }
    if (std.mem.eql(u8, s, "XK_y")) { return 0x79; }
    if (std.mem.eql(u8, s, "XK_z")) { return 0x7a; }
    if (std.mem.eql(u8, s, "XK_braceleft")) { return 0x7b; }
    if (std.mem.eql(u8, s, "XK_bar")) { return 0x7c; }
    if (std.mem.eql(u8, s, "XK_braceright")) { return 0x7d; }
    if (std.mem.eql(u8, s, "XK_asciitilde")) { return 0x7e; }
    if (std.mem.eql(u8, s, "XK_nobreakspace")) { return 0xa0; }
    if (std.mem.eql(u8, s, "XK_exclamdown")) { return 0xa1; }
    if (std.mem.eql(u8, s, "XK_cent")) { return 0xa2; }
    if (std.mem.eql(u8, s, "XK_sterling")) { return 0xa3; }
    if (std.mem.eql(u8, s, "XK_currency")) { return 0xa4; }
    if (std.mem.eql(u8, s, "XK_yen")) { return 0xa5; }
    if (std.mem.eql(u8, s, "XK_brokenbar")) { return 0xa6; }
    if (std.mem.eql(u8, s, "XK_section")) { return 0xa7; }
    if (std.mem.eql(u8, s, "XK_diaeresis")) { return 0xa8; }
    if (std.mem.eql(u8, s, "XK_copyright")) { return 0xa9; }
    if (std.mem.eql(u8, s, "XK_ordfeminine")) { return 0xaa; }
    if (std.mem.eql(u8, s, "XK_guillemotleft")) { return 0xab; }
    if (std.mem.eql(u8, s, "XK_notsign")) { return 0xac; }
    if (std.mem.eql(u8, s, "XK_hyphen")) { return 0xad; }
    if (std.mem.eql(u8, s, "XK_registered")) { return 0xae; }
    if (std.mem.eql(u8, s, "XK_macron")) { return 0xaf; }
    if (std.mem.eql(u8, s, "XK_degree")) { return 0xb0; }
    if (std.mem.eql(u8, s, "XK_plusminus")) { return 0xb1; }
    if (std.mem.eql(u8, s, "XK_twosuperior")) { return 0xb2; }
    if (std.mem.eql(u8, s, "XK_threesuperior")) { return 0xb3; }
    if (std.mem.eql(u8, s, "XK_acute")) { return 0xb4; }
    if (std.mem.eql(u8, s, "XK_mu")) { return 0xb5; }
    if (std.mem.eql(u8, s, "XK_paragraph")) { return 0xb6; }
    if (std.mem.eql(u8, s, "XK_periodcentered")) { return 0xb7; }
    if (std.mem.eql(u8, s, "XK_cedilla")) { return 0xb8; }
    if (std.mem.eql(u8, s, "XK_onesuperior")) { return 0xb9; }
    if (std.mem.eql(u8, s, "XK_masculine")) { return 0xba; }
    if (std.mem.eql(u8, s, "XK_guillemotright")) { return 0xbb; }
    if (std.mem.eql(u8, s, "XK_onequarter")) { return 0xbc; }
    if (std.mem.eql(u8, s, "XK_onehalf")) { return 0xbd; }
    if (std.mem.eql(u8, s, "XK_threequarters")) { return 0xbe; }
    if (std.mem.eql(u8, s, "XK_questiondown")) { return 0xbf; }
    if (std.mem.eql(u8, s, "XK_Agrave")) { return 0xc0; }
    if (std.mem.eql(u8, s, "XK_Aacute")) { return 0xc1; }
    if (std.mem.eql(u8, s, "XK_Acircumflex")) { return 0xc2; }
    if (std.mem.eql(u8, s, "XK_Atilde")) { return 0xc3; }
    if (std.mem.eql(u8, s, "XK_Adiaeresis")) { return 0xc4; }
    if (std.mem.eql(u8, s, "XK_Aring")) { return 0xc5; }
    if (std.mem.eql(u8, s, "XK_AE")) { return 0xc6; }
    if (std.mem.eql(u8, s, "XK_Ccedilla")) { return 0xc7; }
    if (std.mem.eql(u8, s, "XK_Egrave")) { return 0xc8; }
    if (std.mem.eql(u8, s, "XK_Eacute")) { return 0xc9; }
    if (std.mem.eql(u8, s, "XK_Ecircumflex")) { return 0xca; }
    if (std.mem.eql(u8, s, "XK_Ediaeresis")) { return 0xcb; }
    if (std.mem.eql(u8, s, "XK_Igrave")) { return 0xcc; }
    if (std.mem.eql(u8, s, "XK_Iacute")) { return 0xcd; }
    if (std.mem.eql(u8, s, "XK_Icircumflex")) { return 0xce; }
    if (std.mem.eql(u8, s, "XK_Idiaeresis")) { return 0xcf; }
    if (std.mem.eql(u8, s, "XK_ETH")) { return 0xd0; }
    if (std.mem.eql(u8, s, "XK_Ntilde")) { return 0xd1; }
    if (std.mem.eql(u8, s, "XK_Ograve")) { return 0xd2; }
    if (std.mem.eql(u8, s, "XK_Oacute")) { return 0xd3; }
    if (std.mem.eql(u8, s, "XK_Ocircumflex")) { return 0xd4; }
    if (std.mem.eql(u8, s, "XK_Otilde")) { return 0xd5; }
    if (std.mem.eql(u8, s, "XK_Odiaeresis")) { return 0xd6; }
    if (std.mem.eql(u8, s, "XK_multiply")) { return 0xd7; }
    if (std.mem.eql(u8, s, "XK_Oslash")) { return 0xd8; }
    if (std.mem.eql(u8, s, "XK_Ugrave")) { return 0xd9; }
    if (std.mem.eql(u8, s, "XK_Uacute")) { return 0xda; }
    if (std.mem.eql(u8, s, "XK_Ucircumflex")) { return 0xdb; }
    if (std.mem.eql(u8, s, "XK_Udiaeresis")) { return 0xdc; }
    if (std.mem.eql(u8, s, "XK_Yacute")) { return 0xdd; }
    if (std.mem.eql(u8, s, "XK_THORN")) { return 0xde; }
    if (std.mem.eql(u8, s, "XK_ssharp")) { return 0xdf; }
    if (std.mem.eql(u8, s, "XK_agrave")) { return 0xe0; }
    if (std.mem.eql(u8, s, "XK_aacute")) { return 0xe1; }
    if (std.mem.eql(u8, s, "XK_acircumflex")) { return 0xe2; }
    if (std.mem.eql(u8, s, "XK_atilde")) { return 0xe3; }
    if (std.mem.eql(u8, s, "XK_adiaeresis")) { return 0xe4; }
    if (std.mem.eql(u8, s, "XK_aring")) { return 0xe5; }
    if (std.mem.eql(u8, s, "XK_ae")) { return 0xe6; }
    if (std.mem.eql(u8, s, "XK_ccedilla")) { return 0xe7; }
    if (std.mem.eql(u8, s, "XK_egrave")) { return 0xe8; }
    if (std.mem.eql(u8, s, "XK_eacute")) { return 0xe9; }
    if (std.mem.eql(u8, s, "XK_ecircumflex")) { return 0xea; }
    if (std.mem.eql(u8, s, "XK_ediaeresis")) { return 0xeb; }
    if (std.mem.eql(u8, s, "XK_igrave")) { return 0xec; }
    if (std.mem.eql(u8, s, "XK_iacute")) { return 0xed; }
    if (std.mem.eql(u8, s, "XK_icircumflex")) { return 0xee; }
    if (std.mem.eql(u8, s, "XK_idiaeresis")) { return 0xef; }
    if (std.mem.eql(u8, s, "XK_eth")) { return 0xf0; }
    if (std.mem.eql(u8, s, "XK_ntilde")) { return 0xf1; }
    if (std.mem.eql(u8, s, "XK_ograve")) { return 0xf2; }
    if (std.mem.eql(u8, s, "XK_oacute")) { return 0xf3; }
    if (std.mem.eql(u8, s, "XK_ocircumflex")) { return 0xf4; }
    if (std.mem.eql(u8, s, "XK_otilde")) { return 0xf5; }
    if (std.mem.eql(u8, s, "XK_odiaeresis")) { return 0xf6; }
    if (std.mem.eql(u8, s, "XK_division")) { return 0xf7; }
    if (std.mem.eql(u8, s, "XK_oslash")) { return 0xf8; }
    if (std.mem.eql(u8, s, "XK_ugrave")) { return 0xf9; }
    if (std.mem.eql(u8, s, "XK_uacute")) { return 0xfa; }
    if (std.mem.eql(u8, s, "XK_ucircumflex")) { return 0xfb; }
    if (std.mem.eql(u8, s, "XK_udiaeresis")) { return 0xfc; }
    if (std.mem.eql(u8, s, "XK_yacute")) { return 0xfd; }
    if (std.mem.eql(u8, s, "XK_thorn")) { return 0xfe; }
    if (std.mem.eql(u8, s, "XK_ydiaeresis")) { return 0xff; }
    if (std.mem.eql(u8, s, "XK_Aogonek")) { return 0x1a1; }
    if (std.mem.eql(u8, s, "XK_breve")) { return 0x1a2; }
    if (std.mem.eql(u8, s, "XK_Lstroke")) { return 0x1a3; }
    if (std.mem.eql(u8, s, "XK_Lcaron")) { return 0x1a5; }
    if (std.mem.eql(u8, s, "XK_Sacute")) { return 0x1a6; }
    if (std.mem.eql(u8, s, "XK_Scaron")) { return 0x1a9; }
    if (std.mem.eql(u8, s, "XK_Scedilla")) { return 0x1aa; }
    if (std.mem.eql(u8, s, "XK_Tcaron")) { return 0x1ab; }
    if (std.mem.eql(u8, s, "XK_Zacute")) { return 0x1ac; }
    if (std.mem.eql(u8, s, "XK_Zcaron")) { return 0x1ae; }
    if (std.mem.eql(u8, s, "XK_Zabovedot")) { return 0x1af; }
    if (std.mem.eql(u8, s, "XK_aogonek")) { return 0x1b1; }
    if (std.mem.eql(u8, s, "XK_ogonek")) { return 0x1b2; }
    if (std.mem.eql(u8, s, "XK_lstroke")) { return 0x1b3; }
    if (std.mem.eql(u8, s, "XK_lcaron")) { return 0x1b5; }
    if (std.mem.eql(u8, s, "XK_sacute")) { return 0x1b6; }
    if (std.mem.eql(u8, s, "XK_caron")) { return 0x1b7; }
    if (std.mem.eql(u8, s, "XK_scaron")) { return 0x1b9; }
    if (std.mem.eql(u8, s, "XK_scedilla")) { return 0x1ba; }
    if (std.mem.eql(u8, s, "XK_tcaron")) { return 0x1bb; }
    if (std.mem.eql(u8, s, "XK_zacute")) { return 0x1bc; }
    if (std.mem.eql(u8, s, "XK_doubleacute")) { return 0x1bd; }
    if (std.mem.eql(u8, s, "XK_zcaron")) { return 0x1be; }
    if (std.mem.eql(u8, s, "XK_zabovedot")) { return 0x1bf; }
    if (std.mem.eql(u8, s, "XK_Racute")) { return 0x1c0; }
    if (std.mem.eql(u8, s, "XK_Abreve")) { return 0x1c3; }
    if (std.mem.eql(u8, s, "XK_Lacute")) { return 0x1c5; }
    if (std.mem.eql(u8, s, "XK_Cacute")) { return 0x1c6; }
    if (std.mem.eql(u8, s, "XK_Ccaron")) { return 0x1c8; }
    if (std.mem.eql(u8, s, "XK_Eogonek")) { return 0x1ca; }
    if (std.mem.eql(u8, s, "XK_Ecaron")) { return 0x1cc; }
    if (std.mem.eql(u8, s, "XK_Dcaron")) { return 0x1cf; }
    if (std.mem.eql(u8, s, "XK_Dstroke")) { return 0x1d0; }
    if (std.mem.eql(u8, s, "XK_Nacute")) { return 0x1d1; }
    if (std.mem.eql(u8, s, "XK_Ncaron")) { return 0x1d2; }
    if (std.mem.eql(u8, s, "XK_Odoubleacute")) { return 0x1d5; }
    if (std.mem.eql(u8, s, "XK_Rcaron")) { return 0x1d8; }
    if (std.mem.eql(u8, s, "XK_Uring")) { return 0x1d9; }
    if (std.mem.eql(u8, s, "XK_Udoubleacute")) { return 0x1db; }
    if (std.mem.eql(u8, s, "XK_Tcedilla")) { return 0x1de; }
    if (std.mem.eql(u8, s, "XK_racute")) { return 0x1e0; }
    if (std.mem.eql(u8, s, "XK_abreve")) { return 0x1e3; }
    if (std.mem.eql(u8, s, "XK_lacute")) { return 0x1e5; }
    if (std.mem.eql(u8, s, "XK_cacute")) { return 0x1e6; }
    if (std.mem.eql(u8, s, "XK_ccaron")) { return 0x1e8; }
    if (std.mem.eql(u8, s, "XK_eogonek")) { return 0x1ea; }
    if (std.mem.eql(u8, s, "XK_ecaron")) { return 0x1ec; }
    if (std.mem.eql(u8, s, "XK_dcaron")) { return 0x1ef; }
    if (std.mem.eql(u8, s, "XK_dstroke")) { return 0x1f0; }
    if (std.mem.eql(u8, s, "XK_nacute")) { return 0x1f1; }
    if (std.mem.eql(u8, s, "XK_ncaron")) { return 0x1f2; }
    if (std.mem.eql(u8, s, "XK_odoubleacute")) { return 0x1f5; }
    if (std.mem.eql(u8, s, "XK_rcaron")) { return 0x1f8; }
    if (std.mem.eql(u8, s, "XK_uring")) { return 0x1f9; }
    if (std.mem.eql(u8, s, "XK_udoubleacute")) { return 0x1fb; }
    if (std.mem.eql(u8, s, "XK_tcedilla")) { return 0x1fe; }
    if (std.mem.eql(u8, s, "XK_abovedot")) { return 0x1ff; }
    if (std.mem.eql(u8, s, "XK_Hstroke")) { return 0x2a1; }
    if (std.mem.eql(u8, s, "XK_Hcircumflex")) { return 0x2a6; }
    if (std.mem.eql(u8, s, "XK_Iabovedot")) { return 0x2a9; }
    if (std.mem.eql(u8, s, "XK_Gbreve")) { return 0x2ab; }
    if (std.mem.eql(u8, s, "XK_Jcircumflex")) { return 0x2ac; }
    if (std.mem.eql(u8, s, "XK_hstroke")) { return 0x2b1; }
    if (std.mem.eql(u8, s, "XK_hcircumflex")) { return 0x2b6; }
    if (std.mem.eql(u8, s, "XK_idotless")) { return 0x2b9; }
    if (std.mem.eql(u8, s, "XK_gbreve")) { return 0x2bb; }
    if (std.mem.eql(u8, s, "XK_jcircumflex")) { return 0x2bc; }
    if (std.mem.eql(u8, s, "XK_Cabovedot")) { return 0x2c5; }
    if (std.mem.eql(u8, s, "XK_Ccircumflex")) { return 0x2c6; }
    if (std.mem.eql(u8, s, "XK_Gabovedot")) { return 0x2d5; }
    if (std.mem.eql(u8, s, "XK_Gcircumflex")) { return 0x2d8; }
    if (std.mem.eql(u8, s, "XK_Ubreve")) { return 0x2dd; }
    if (std.mem.eql(u8, s, "XK_Scircumflex")) { return 0x2de; }
    if (std.mem.eql(u8, s, "XK_cabovedot")) { return 0x2e5; }
    if (std.mem.eql(u8, s, "XK_ccircumflex")) { return 0x2e6; }
    if (std.mem.eql(u8, s, "XK_gabovedot")) { return 0x2f5; }
    if (std.mem.eql(u8, s, "XK_gcircumflex")) { return 0x2f8; }
    if (std.mem.eql(u8, s, "XK_ubreve")) { return 0x2fd; }
    if (std.mem.eql(u8, s, "XK_scircumflex")) { return 0x2fe; }
    if (std.mem.eql(u8, s, "XK_kra")) { return 0x3a2; }
    if (std.mem.eql(u8, s, "XK_Rcedilla")) { return 0x3a3; }
    if (std.mem.eql(u8, s, "XK_Itilde")) { return 0x3a5; }
    if (std.mem.eql(u8, s, "XK_Lcedilla")) { return 0x3a6; }
    if (std.mem.eql(u8, s, "XK_Emacron")) { return 0x3aa; }
    if (std.mem.eql(u8, s, "XK_Gcedilla")) { return 0x3ab; }
    if (std.mem.eql(u8, s, "XK_Tslash")) { return 0x3ac; }
    if (std.mem.eql(u8, s, "XK_rcedilla")) { return 0x3b3; }
    if (std.mem.eql(u8, s, "XK_itilde")) { return 0x3b5; }
    if (std.mem.eql(u8, s, "XK_lcedilla")) { return 0x3b6; }
    if (std.mem.eql(u8, s, "XK_emacron")) { return 0x3ba; }
    if (std.mem.eql(u8, s, "XK_gcedilla")) { return 0x3bb; }
    if (std.mem.eql(u8, s, "XK_tslash")) { return 0x3bc; }
    if (std.mem.eql(u8, s, "XK_ENG")) { return 0x3bd; }
    if (std.mem.eql(u8, s, "XK_eng")) { return 0x3bf; }
    if (std.mem.eql(u8, s, "XK_Amacron")) { return 0x3c0; }
    if (std.mem.eql(u8, s, "XK_Iogonek")) { return 0x3c7; }
    if (std.mem.eql(u8, s, "XK_Eabovedot")) { return 0x3cc; }
    if (std.mem.eql(u8, s, "XK_Imacron")) { return 0x3cf; }
    if (std.mem.eql(u8, s, "XK_Ncedilla")) { return 0x3d1; }
    if (std.mem.eql(u8, s, "XK_Omacron")) { return 0x3d2; }
    if (std.mem.eql(u8, s, "XK_Kcedilla")) { return 0x3d3; }
    if (std.mem.eql(u8, s, "XK_Uogonek")) { return 0x3d9; }
    if (std.mem.eql(u8, s, "XK_Utilde")) { return 0x3dd; }
    if (std.mem.eql(u8, s, "XK_Umacron")) { return 0x3de; }
    if (std.mem.eql(u8, s, "XK_amacron")) { return 0x3e0; }
    if (std.mem.eql(u8, s, "XK_iogonek")) { return 0x3e7; }
    if (std.mem.eql(u8, s, "XK_eabovedot")) { return 0x3ec; }
    if (std.mem.eql(u8, s, "XK_imacron")) { return 0x3ef; }
    if (std.mem.eql(u8, s, "XK_ncedilla")) { return 0x3f1; }
    if (std.mem.eql(u8, s, "XK_omacron")) { return 0x3f2; }
    if (std.mem.eql(u8, s, "XK_kcedilla")) { return 0x3f3; }
    if (std.mem.eql(u8, s, "XK_uogonek")) { return 0x3f9; }
    if (std.mem.eql(u8, s, "XK_utilde")) { return 0x3fd; }
    if (std.mem.eql(u8, s, "XK_umacron")) { return 0x3fe; }
    if (std.mem.eql(u8, s, "XK_Wcircumflex")) { return 0x1000174; }
    if (std.mem.eql(u8, s, "XK_wcircumflex")) { return 0x1000175; }
    if (std.mem.eql(u8, s, "XK_Ycircumflex")) { return 0x1000176; }
    if (std.mem.eql(u8, s, "XK_ycircumflex")) { return 0x1000177; }
    if (std.mem.eql(u8, s, "XK_Babovedot")) { return 0x1001e02; }
    if (std.mem.eql(u8, s, "XK_babovedot")) { return 0x1001e03; }
    if (std.mem.eql(u8, s, "XK_Dabovedot")) { return 0x1001e0a; }
    if (std.mem.eql(u8, s, "XK_dabovedot")) { return 0x1001e0b; }
    if (std.mem.eql(u8, s, "XK_Fabovedot")) { return 0x1001e1e; }
    if (std.mem.eql(u8, s, "XK_fabovedot")) { return 0x1001e1f; }
    if (std.mem.eql(u8, s, "XK_Mabovedot")) { return 0x1001e40; }
    if (std.mem.eql(u8, s, "XK_mabovedot")) { return 0x1001e41; }
    if (std.mem.eql(u8, s, "XK_Pabovedot")) { return 0x1001e56; }
    if (std.mem.eql(u8, s, "XK_pabovedot")) { return 0x1001e57; }
    if (std.mem.eql(u8, s, "XK_Sabovedot")) { return 0x1001e60; }
    if (std.mem.eql(u8, s, "XK_sabovedot")) { return 0x1001e61; }
    if (std.mem.eql(u8, s, "XK_Tabovedot")) { return 0x1001e6a; }
    if (std.mem.eql(u8, s, "XK_tabovedot")) { return 0x1001e6b; }
    if (std.mem.eql(u8, s, "XK_Wgrave")) { return 0x1001e80; }
    if (std.mem.eql(u8, s, "XK_wgrave")) { return 0x1001e81; }
    if (std.mem.eql(u8, s, "XK_Wacute")) { return 0x1001e82; }
    if (std.mem.eql(u8, s, "XK_wacute")) { return 0x1001e83; }
    if (std.mem.eql(u8, s, "XK_Wdiaeresis")) { return 0x1001e84; }
    if (std.mem.eql(u8, s, "XK_wdiaeresis")) { return 0x1001e85; }
    if (std.mem.eql(u8, s, "XK_Ygrave")) { return 0x1001ef2; }
    if (std.mem.eql(u8, s, "XK_ygrave")) { return 0x1001ef3; }
    if (std.mem.eql(u8, s, "XK_OE")) { return 0x13bc; }
    if (std.mem.eql(u8, s, "XK_oe")) { return 0x13bd; }
    if (std.mem.eql(u8, s, "XK_Ydiaeresis")) { return 0x13be; }
    if (std.mem.eql(u8, s, "XK_overline")) { return 0x47e; }
    if (std.mem.eql(u8, s, "XK_kana_fullstop")) { return 0x4a1; }
    if (std.mem.eql(u8, s, "XK_kana_openingbracket")) { return 0x4a2; }
    if (std.mem.eql(u8, s, "XK_kana_closingbracket")) { return 0x4a3; }
    if (std.mem.eql(u8, s, "XK_kana_comma")) { return 0x4a4; }
    if (std.mem.eql(u8, s, "XK_kana_conjunctive")) { return 0x4a5; }
    if (std.mem.eql(u8, s, "XK_kana_WO")) { return 0x4a6; }
    if (std.mem.eql(u8, s, "XK_kana_a")) { return 0x4a7; }
    if (std.mem.eql(u8, s, "XK_kana_i")) { return 0x4a8; }
    if (std.mem.eql(u8, s, "XK_kana_u")) { return 0x4a9; }
    if (std.mem.eql(u8, s, "XK_kana_e")) { return 0x4aa; }
    if (std.mem.eql(u8, s, "XK_kana_o")) { return 0x4ab; }
    if (std.mem.eql(u8, s, "XK_kana_ya")) { return 0x4ac; }
    if (std.mem.eql(u8, s, "XK_kana_yu")) { return 0x4ad; }
    if (std.mem.eql(u8, s, "XK_kana_yo")) { return 0x4ae; }
    if (std.mem.eql(u8, s, "XK_kana_tsu")) { return 0x4af; }
    if (std.mem.eql(u8, s, "XK_prolongedsound")) { return 0x4b0; }
    if (std.mem.eql(u8, s, "XK_kana_A")) { return 0x4b1; }
    if (std.mem.eql(u8, s, "XK_kana_I")) { return 0x4b2; }
    if (std.mem.eql(u8, s, "XK_kana_U")) { return 0x4b3; }
    if (std.mem.eql(u8, s, "XK_kana_E")) { return 0x4b4; }
    if (std.mem.eql(u8, s, "XK_kana_O")) { return 0x4b5; }
    if (std.mem.eql(u8, s, "XK_kana_KA")) { return 0x4b6; }
    if (std.mem.eql(u8, s, "XK_kana_KI")) { return 0x4b7; }
    if (std.mem.eql(u8, s, "XK_kana_KU")) { return 0x4b8; }
    if (std.mem.eql(u8, s, "XK_kana_KE")) { return 0x4b9; }
    if (std.mem.eql(u8, s, "XK_kana_KO")) { return 0x4ba; }
    if (std.mem.eql(u8, s, "XK_kana_SA")) { return 0x4bb; }
    if (std.mem.eql(u8, s, "XK_kana_SHI")) { return 0x4bc; }
    if (std.mem.eql(u8, s, "XK_kana_SU")) { return 0x4bd; }
    if (std.mem.eql(u8, s, "XK_kana_SE")) { return 0x4be; }
    if (std.mem.eql(u8, s, "XK_kana_SO")) { return 0x4bf; }
    if (std.mem.eql(u8, s, "XK_kana_TA")) { return 0x4c0; }
    if (std.mem.eql(u8, s, "XK_kana_CHI")) { return 0x4c1; }
    if (std.mem.eql(u8, s, "XK_kana_TSU")) { return 0x4c2; }
    if (std.mem.eql(u8, s, "XK_kana_TE")) { return 0x4c3; }
    if (std.mem.eql(u8, s, "XK_kana_TO")) { return 0x4c4; }
    if (std.mem.eql(u8, s, "XK_kana_NA")) { return 0x4c5; }
    if (std.mem.eql(u8, s, "XK_kana_NI")) { return 0x4c6; }
    if (std.mem.eql(u8, s, "XK_kana_NU")) { return 0x4c7; }
    if (std.mem.eql(u8, s, "XK_kana_NE")) { return 0x4c8; }
    if (std.mem.eql(u8, s, "XK_kana_NO")) { return 0x4c9; }
    if (std.mem.eql(u8, s, "XK_kana_HA")) { return 0x4ca; }
    if (std.mem.eql(u8, s, "XK_kana_HI")) { return 0x4cb; }
    if (std.mem.eql(u8, s, "XK_kana_FU")) { return 0x4cc; }
    if (std.mem.eql(u8, s, "XK_kana_HE")) { return 0x4cd; }
    if (std.mem.eql(u8, s, "XK_kana_HO")) { return 0x4ce; }
    if (std.mem.eql(u8, s, "XK_kana_MA")) { return 0x4cf; }
    if (std.mem.eql(u8, s, "XK_kana_MI")) { return 0x4d0; }
    if (std.mem.eql(u8, s, "XK_kana_MU")) { return 0x4d1; }
    if (std.mem.eql(u8, s, "XK_kana_ME")) { return 0x4d2; }
    if (std.mem.eql(u8, s, "XK_kana_MO")) { return 0x4d3; }
    if (std.mem.eql(u8, s, "XK_kana_YA")) { return 0x4d4; }
    if (std.mem.eql(u8, s, "XK_kana_YU")) { return 0x4d5; }
    if (std.mem.eql(u8, s, "XK_kana_YO")) { return 0x4d6; }
    if (std.mem.eql(u8, s, "XK_kana_RA")) { return 0x4d7; }
    if (std.mem.eql(u8, s, "XK_kana_RI")) { return 0x4d8; }
    if (std.mem.eql(u8, s, "XK_kana_RU")) { return 0x4d9; }
    if (std.mem.eql(u8, s, "XK_kana_RE")) { return 0x4da; }
    if (std.mem.eql(u8, s, "XK_kana_RO")) { return 0x4db; }
    if (std.mem.eql(u8, s, "XK_kana_WA")) { return 0x4dc; }
    if (std.mem.eql(u8, s, "XK_kana_N")) { return 0x4dd; }
    if (std.mem.eql(u8, s, "XK_voicedsound")) { return 0x4de; }
    if (std.mem.eql(u8, s, "XK_semivoicedsound")) { return 0x4df; }
    if (std.mem.eql(u8, s, "XK_Farsi_0")) { return 0x10006f0; }
    if (std.mem.eql(u8, s, "XK_Farsi_1")) { return 0x10006f1; }
    if (std.mem.eql(u8, s, "XK_Farsi_2")) { return 0x10006f2; }
    if (std.mem.eql(u8, s, "XK_Farsi_3")) { return 0x10006f3; }
    if (std.mem.eql(u8, s, "XK_Farsi_4")) { return 0x10006f4; }
    if (std.mem.eql(u8, s, "XK_Farsi_5")) { return 0x10006f5; }
    if (std.mem.eql(u8, s, "XK_Farsi_6")) { return 0x10006f6; }
    if (std.mem.eql(u8, s, "XK_Farsi_7")) { return 0x10006f7; }
    if (std.mem.eql(u8, s, "XK_Farsi_8")) { return 0x10006f8; }
    if (std.mem.eql(u8, s, "XK_Farsi_9")) { return 0x10006f9; }
    if (std.mem.eql(u8, s, "XK_Arabic_percent")) { return 0x100066a; }
    if (std.mem.eql(u8, s, "XK_Arabic_superscript_alef")) { return 0x1000670; }
    if (std.mem.eql(u8, s, "XK_Arabic_tteh")) { return 0x1000679; }
    if (std.mem.eql(u8, s, "XK_Arabic_peh")) { return 0x100067e; }
    if (std.mem.eql(u8, s, "XK_Arabic_tcheh")) { return 0x1000686; }
    if (std.mem.eql(u8, s, "XK_Arabic_ddal")) { return 0x1000688; }
    if (std.mem.eql(u8, s, "XK_Arabic_rreh")) { return 0x1000691; }
    if (std.mem.eql(u8, s, "XK_Arabic_comma")) { return 0x5ac; }
    if (std.mem.eql(u8, s, "XK_Arabic_fullstop")) { return 0x10006d4; }
    if (std.mem.eql(u8, s, "XK_Arabic_0")) { return 0x1000660; }
    if (std.mem.eql(u8, s, "XK_Arabic_1")) { return 0x1000661; }
    if (std.mem.eql(u8, s, "XK_Arabic_2")) { return 0x1000662; }
    if (std.mem.eql(u8, s, "XK_Arabic_3")) { return 0x1000663; }
    if (std.mem.eql(u8, s, "XK_Arabic_4")) { return 0x1000664; }
    if (std.mem.eql(u8, s, "XK_Arabic_5")) { return 0x1000665; }
    if (std.mem.eql(u8, s, "XK_Arabic_6")) { return 0x1000666; }
    if (std.mem.eql(u8, s, "XK_Arabic_7")) { return 0x1000667; }
    if (std.mem.eql(u8, s, "XK_Arabic_8")) { return 0x1000668; }
    if (std.mem.eql(u8, s, "XK_Arabic_9")) { return 0x1000669; }
    if (std.mem.eql(u8, s, "XK_Arabic_semicolon")) { return 0x5bb; }
    if (std.mem.eql(u8, s, "XK_Arabic_question_mark")) { return 0x5bf; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamza")) { return 0x5c1; }
    if (std.mem.eql(u8, s, "XK_Arabic_maddaonalef")) { return 0x5c2; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamzaonalef")) { return 0x5c3; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamzaonwaw")) { return 0x5c4; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamzaunderalef")) { return 0x5c5; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamzaonyeh")) { return 0x5c6; }
    if (std.mem.eql(u8, s, "XK_Arabic_alef")) { return 0x5c7; }
    if (std.mem.eql(u8, s, "XK_Arabic_beh")) { return 0x5c8; }
    if (std.mem.eql(u8, s, "XK_Arabic_tehmarbuta")) { return 0x5c9; }
    if (std.mem.eql(u8, s, "XK_Arabic_teh")) { return 0x5ca; }
    if (std.mem.eql(u8, s, "XK_Arabic_theh")) { return 0x5cb; }
    if (std.mem.eql(u8, s, "XK_Arabic_jeem")) { return 0x5cc; }
    if (std.mem.eql(u8, s, "XK_Arabic_hah")) { return 0x5cd; }
    if (std.mem.eql(u8, s, "XK_Arabic_khah")) { return 0x5ce; }
    if (std.mem.eql(u8, s, "XK_Arabic_dal")) { return 0x5cf; }
    if (std.mem.eql(u8, s, "XK_Arabic_thal")) { return 0x5d0; }
    if (std.mem.eql(u8, s, "XK_Arabic_ra")) { return 0x5d1; }
    if (std.mem.eql(u8, s, "XK_Arabic_zain")) { return 0x5d2; }
    if (std.mem.eql(u8, s, "XK_Arabic_seen")) { return 0x5d3; }
    if (std.mem.eql(u8, s, "XK_Arabic_sheen")) { return 0x5d4; }
    if (std.mem.eql(u8, s, "XK_Arabic_sad")) { return 0x5d5; }
    if (std.mem.eql(u8, s, "XK_Arabic_dad")) { return 0x5d6; }
    if (std.mem.eql(u8, s, "XK_Arabic_tah")) { return 0x5d7; }
    if (std.mem.eql(u8, s, "XK_Arabic_zah")) { return 0x5d8; }
    if (std.mem.eql(u8, s, "XK_Arabic_ain")) { return 0x5d9; }
    if (std.mem.eql(u8, s, "XK_Arabic_ghain")) { return 0x5da; }
    if (std.mem.eql(u8, s, "XK_Arabic_tatweel")) { return 0x5e0; }
    if (std.mem.eql(u8, s, "XK_Arabic_feh")) { return 0x5e1; }
    if (std.mem.eql(u8, s, "XK_Arabic_qaf")) { return 0x5e2; }
    if (std.mem.eql(u8, s, "XK_Arabic_kaf")) { return 0x5e3; }
    if (std.mem.eql(u8, s, "XK_Arabic_lam")) { return 0x5e4; }
    if (std.mem.eql(u8, s, "XK_Arabic_meem")) { return 0x5e5; }
    if (std.mem.eql(u8, s, "XK_Arabic_noon")) { return 0x5e6; }
    if (std.mem.eql(u8, s, "XK_Arabic_ha")) { return 0x5e7; }
    if (std.mem.eql(u8, s, "XK_Arabic_waw")) { return 0x5e8; }
    if (std.mem.eql(u8, s, "XK_Arabic_alefmaksura")) { return 0x5e9; }
    if (std.mem.eql(u8, s, "XK_Arabic_yeh")) { return 0x5ea; }
    if (std.mem.eql(u8, s, "XK_Arabic_fathatan")) { return 0x5eb; }
    if (std.mem.eql(u8, s, "XK_Arabic_dammatan")) { return 0x5ec; }
    if (std.mem.eql(u8, s, "XK_Arabic_kasratan")) { return 0x5ed; }
    if (std.mem.eql(u8, s, "XK_Arabic_fatha")) { return 0x5ee; }
    if (std.mem.eql(u8, s, "XK_Arabic_damma")) { return 0x5ef; }
    if (std.mem.eql(u8, s, "XK_Arabic_kasra")) { return 0x5f0; }
    if (std.mem.eql(u8, s, "XK_Arabic_shadda")) { return 0x5f1; }
    if (std.mem.eql(u8, s, "XK_Arabic_sukun")) { return 0x5f2; }
    if (std.mem.eql(u8, s, "XK_Arabic_madda_above")) { return 0x1000653; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamza_above")) { return 0x1000654; }
    if (std.mem.eql(u8, s, "XK_Arabic_hamza_below")) { return 0x1000655; }
    if (std.mem.eql(u8, s, "XK_Arabic_jeh")) { return 0x1000698; }
    if (std.mem.eql(u8, s, "XK_Arabic_veh")) { return 0x10006a4; }
    if (std.mem.eql(u8, s, "XK_Arabic_keheh")) { return 0x10006a9; }
    if (std.mem.eql(u8, s, "XK_Arabic_gaf")) { return 0x10006af; }
    if (std.mem.eql(u8, s, "XK_Arabic_noon_ghunna")) { return 0x10006ba; }
    if (std.mem.eql(u8, s, "XK_Arabic_heh_doachashmee")) { return 0x10006be; }
    if (std.mem.eql(u8, s, "XK_Farsi_yeh")) { return 0x10006cc; }
    if (std.mem.eql(u8, s, "XK_Arabic_yeh_baree")) { return 0x10006d2; }
    if (std.mem.eql(u8, s, "XK_Arabic_heh_goal")) { return 0x10006c1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_GHE_bar")) { return 0x1000492; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ghe_bar")) { return 0x1000493; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ZHE_descender")) { return 0x1000496; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_zhe_descender")) { return 0x1000497; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_KA_descender")) { return 0x100049a; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ka_descender")) { return 0x100049b; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_KA_vertstroke")) { return 0x100049c; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ka_vertstroke")) { return 0x100049d; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_EN_descender")) { return 0x10004a2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_en_descender")) { return 0x10004a3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_U_straight")) { return 0x10004ae; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_u_straight")) { return 0x10004af; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_U_straight_bar")) { return 0x10004b0; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_u_straight_bar")) { return 0x10004b1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_HA_descender")) { return 0x10004b2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ha_descender")) { return 0x10004b3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_CHE_descender")) { return 0x10004b6; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_che_descender")) { return 0x10004b7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_CHE_vertstroke")) { return 0x10004b8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_che_vertstroke")) { return 0x10004b9; }
    return null;
}
