// Cross-platform keyboard accelerator mapping tables (2/2) from muda@0.22.2/src/accelerator/
const std = @import("std");
import { PlatformKeyMapping } from "./accelerator_tables_01.cp";

// gtk: F30 -> 'F30'
pub fn mudaKeyMap_gtk_F30(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F30",
        native_repr: "'F30'",
        is_function_key: true,
    };
}

// gtk: F31 -> 'F31'
pub fn mudaKeyMap_gtk_F31(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F31",
        native_repr: "'F31'",
        is_function_key: true,
    };
}

// gtk: F32 -> 'F32'
pub fn mudaKeyMap_gtk_F32(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F32",
        native_repr: "'F32'",
        is_function_key: true,
    };
}

// gtk: F33 -> 'F33'
pub fn mudaKeyMap_gtk_F33(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F33",
        native_repr: "'F33'",
        is_function_key: true,
    };
}

// gtk: F34 -> 'F34'
pub fn mudaKeyMap_gtk_F34(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F34",
        native_repr: "'F34'",
        is_function_key: true,
    };
}

// gtk: F35 -> 'F35'
pub fn mudaKeyMap_gtk_F35(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "F35",
        native_repr: "'F35'",
        is_function_key: true,
    };
}

// gtk: BrightnessDown -> 'MonBrightnessDown'
pub fn mudaKeyMap_gtk_BrightnessDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrightnessDown",
        native_repr: "'MonBrightnessDown'",
        is_function_key: false,
    };
}

// gtk: BrightnessUp -> 'MonBrightnessUp'
pub fn mudaKeyMap_gtk_BrightnessUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "BrightnessUp",
        native_repr: "'MonBrightnessUp'",
        is_function_key: false,
    };
}

// gtk: DisplayToggleIntExt -> 'Display'
pub fn mudaKeyMap_gtk_DisplayToggleIntExt(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "DisplayToggleIntExt",
        native_repr: "'Display'",
        is_function_key: false,
    };
}

// gtk: MailForward -> 'MailForward'
pub fn mudaKeyMap_gtk_MailForward(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MailForward",
        native_repr: "'MailForward'",
        is_function_key: false,
    };
}

// gtk: MicrophoneMuteToggle -> 'AudioMicMute'
pub fn mudaKeyMap_gtk_MicrophoneMuteToggle(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MicrophoneMuteToggle",
        native_repr: "'AudioMicMute'",
        is_function_key: false,
    };
}

// gtk: Alt -> 'Alt_L'
pub fn mudaKeyMap_gtk_Alt(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Alt",
        native_repr: "'Alt_L'",
        is_function_key: false,
    };
}

// gtk: AltGraph -> 'ISO_Level3_Shift'
pub fn mudaKeyMap_gtk_AltGraph(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "AltGraph",
        native_repr: "'ISO_Level3_Shift'",
        is_function_key: false,
    };
}

// gtk: Control -> 'Control_L'
pub fn mudaKeyMap_gtk_Control(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Control",
        native_repr: "'Control_L'",
        is_function_key: false,
    };
}

// gtk: Meta -> 'Meta_L'
pub fn mudaKeyMap_gtk_Meta(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Meta",
        native_repr: "'Meta_L'",
        is_function_key: false,
    };
}

// gtk: Shift -> 'Shift_L'
pub fn mudaKeyMap_gtk_Shift(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Shift",
        native_repr: "'Shift_L'",
        is_function_key: false,
    };
}

// gtk: Clear -> 'Clear'
pub fn mudaKeyMap_gtk_Clear(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Clear",
        native_repr: "'Clear'",
        is_function_key: false,
    };
}

// gtk: CrSel -> '3270_CursorSelect'
pub fn mudaKeyMap_gtk_CrSel(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "CrSel",
        native_repr: "'3270_CursorSelect'",
        is_function_key: false,
    };
}

// gtk: EraseEof -> '3270_EraseEOF'
pub fn mudaKeyMap_gtk_EraseEof(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "EraseEof",
        native_repr: "'3270_EraseEOF'",
        is_function_key: false,
    };
}

// gtk: ExSel -> '3270_ExSelect'
pub fn mudaKeyMap_gtk_ExSel(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ExSel",
        native_repr: "'3270_ExSelect'",
        is_function_key: false,
    };
}

// gtk: Redo -> 'Redo'
pub fn mudaKeyMap_gtk_Redo(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Redo",
        native_repr: "'Redo'",
        is_function_key: false,
    };
}

// gtk: Attn -> '3270_Attn'
pub fn mudaKeyMap_gtk_Attn(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Attn",
        native_repr: "'3270_Attn'",
        is_function_key: false,
    };
}

// gtk: Cancel -> 'Cancel'
pub fn mudaKeyMap_gtk_Cancel(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Cancel",
        native_repr: "'Cancel'",
        is_function_key: false,
    };
}

// gtk: Execute -> 'Execute'
pub fn mudaKeyMap_gtk_Execute(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Execute",
        native_repr: "'Execute'",
        is_function_key: false,
    };
}

// gtk: Play -> 'AudioPlay'
pub fn mudaKeyMap_gtk_Play(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Play",
        native_repr: "'AudioPlay'",
        is_function_key: false,
    };
}

// gtk: ZoomIn -> 'ZoomIn'
pub fn mudaKeyMap_gtk_ZoomIn(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ZoomIn",
        native_repr: "'ZoomIn'",
        is_function_key: false,
    };
}

// gtk: ZoomOut -> 'ZoomOut'
pub fn mudaKeyMap_gtk_ZoomOut(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ZoomOut",
        native_repr: "'ZoomOut'",
        is_function_key: false,
    };
}

// gtk: LogOff -> 'LogOff'
pub fn mudaKeyMap_gtk_LogOff(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LogOff",
        native_repr: "'LogOff'",
        is_function_key: false,
    };
}

// gtk: PowerOff -> 'PowerOff'
pub fn mudaKeyMap_gtk_PowerOff(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "PowerOff",
        native_repr: "'PowerOff'",
        is_function_key: false,
    };
}

// gtk: Hibernate -> 'Hibernate'
pub fn mudaKeyMap_gtk_Hibernate(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Hibernate",
        native_repr: "'Hibernate'",
        is_function_key: false,
    };
}

// gtk: Standby -> 'Standby'
pub fn mudaKeyMap_gtk_Standby(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Standby",
        native_repr: "'Standby'",
        is_function_key: false,
    };
}

// gtk: Alphanumeric -> 'Hangul'
pub fn mudaKeyMap_gtk_Alphanumeric(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Alphanumeric",
        native_repr: "'Hangul'",
        is_function_key: false,
    };
}

// gtk: Compose -> 'Multi_key'
pub fn mudaKeyMap_gtk_Compose(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Compose",
        native_repr: "'Multi_key'",
        is_function_key: false,
    };
}

// gtk: FinalMode -> 'Hangul_Jeonja'
pub fn mudaKeyMap_gtk_FinalMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "FinalMode",
        native_repr: "'Hangul_Jeonja'",
        is_function_key: false,
    };
}

// gtk: GroupFirst -> 'ISO_First_Group'
pub fn mudaKeyMap_gtk_GroupFirst(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "GroupFirst",
        native_repr: "'ISO_First_Group'",
        is_function_key: false,
    };
}

// gtk: GroupLast -> 'ISO_Last_Group'
pub fn mudaKeyMap_gtk_GroupLast(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "GroupLast",
        native_repr: "'ISO_Last_Group'",
        is_function_key: false,
    };
}

// gtk: GroupNext -> 'ISO_Next_Group'
pub fn mudaKeyMap_gtk_GroupNext(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "GroupNext",
        native_repr: "'ISO_Next_Group'",
        is_function_key: false,
    };
}

// gtk: GroupPrevious -> 'ISO_Prev_Group'
pub fn mudaKeyMap_gtk_GroupPrevious(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "GroupPrevious",
        native_repr: "'ISO_Prev_Group'",
        is_function_key: false,
    };
}

// gtk: ModeChange -> 'Mode_switch'
pub fn mudaKeyMap_gtk_ModeChange(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ModeChange",
        native_repr: "'Mode_switch'",
        is_function_key: false,
    };
}

// gtk: NextCandidate -> 'Hangul_MultipleCandidate'
pub fn mudaKeyMap_gtk_NextCandidate(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "NextCandidate",
        native_repr: "'Hangul_MultipleCandidate'",
        is_function_key: false,
    };
}

// gtk: PreviousCandidate -> 'Hangul_PreviousCandidate'
pub fn mudaKeyMap_gtk_PreviousCandidate(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "PreviousCandidate",
        native_repr: "'Hangul_PreviousCandidate'",
        is_function_key: false,
    };
}

// gtk: SingleCandidate -> 'Hangul_SingleCandidate'
pub fn mudaKeyMap_gtk_SingleCandidate(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "SingleCandidate",
        native_repr: "'Hangul_SingleCandidate'",
        is_function_key: false,
    };
}

// gtk: HangulMode -> 'Hangul'
pub fn mudaKeyMap_gtk_HangulMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "HangulMode",
        native_repr: "'Hangul'",
        is_function_key: false,
    };
}

// gtk: HanjaMode -> 'Hangul_Hanja'
pub fn mudaKeyMap_gtk_HanjaMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "HanjaMode",
        native_repr: "'Hangul_Hanja'",
        is_function_key: false,
    };
}

// gtk: JunjaMode -> 'Hangul_Jeonja'
pub fn mudaKeyMap_gtk_JunjaMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "JunjaMode",
        native_repr: "'Hangul_Jeonja'",
        is_function_key: false,
    };
}

// gtk: Eisu -> 'Eisu_toggle'
pub fn mudaKeyMap_gtk_Eisu(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Eisu",
        native_repr: "'Eisu_toggle'",
        is_function_key: false,
    };
}

// gtk: HiraganaKatakana -> 'Hiragana_Katakana'
pub fn mudaKeyMap_gtk_HiraganaKatakana(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "HiraganaKatakana",
        native_repr: "'Hiragana_Katakana'",
        is_function_key: false,
    };
}

// gtk: KanjiMode -> 'Kanji'
pub fn mudaKeyMap_gtk_KanjiMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "KanjiMode",
        native_repr: "'Kanji'",
        is_function_key: false,
    };
}

// gtk: Romaji -> 'Romaji'
pub fn mudaKeyMap_gtk_Romaji(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Romaji",
        native_repr: "'Romaji'",
        is_function_key: false,
    };
}

// gtk: Zenkaku -> 'Zenkaku'
pub fn mudaKeyMap_gtk_Zenkaku(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Zenkaku",
        native_repr: "'Zenkaku'",
        is_function_key: false,
    };
}

// gtk: ZenkakuHankaku -> 'Zenkaku_Hankaku'
pub fn mudaKeyMap_gtk_ZenkakuHankaku(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ZenkakuHankaku",
        native_repr: "'Zenkaku_Hankaku'",
        is_function_key: false,
    };
}

// gtk: Close -> 'Close'
pub fn mudaKeyMap_gtk_Close(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Close",
        native_repr: "'Close'",
        is_function_key: false,
    };
}

// gtk: MailReply -> 'Reply'
pub fn mudaKeyMap_gtk_MailReply(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MailReply",
        native_repr: "'Reply'",
        is_function_key: false,
    };
}

// gtk: MailSend -> 'Send'
pub fn mudaKeyMap_gtk_MailSend(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MailSend",
        native_repr: "'Send'",
        is_function_key: false,
    };
}

// gtk: New -> 'New'
pub fn mudaKeyMap_gtk_New(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "New",
        native_repr: "'New'",
        is_function_key: false,
    };
}

// gtk: Save -> 'Save'
pub fn mudaKeyMap_gtk_Save(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Save",
        native_repr: "'Save'",
        is_function_key: false,
    };
}

// gtk: SpellCheck -> 'Spell'
pub fn mudaKeyMap_gtk_SpellCheck(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "SpellCheck",
        native_repr: "'Spell'",
        is_function_key: false,
    };
}

// gtk: MicrophoneToggle -> 'AudioMicMute'
pub fn mudaKeyMap_gtk_MicrophoneToggle(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MicrophoneToggle",
        native_repr: "'AudioMicMute'",
        is_function_key: false,
    };
}

// gtk: MicrophoneVolumeMute -> 'AudioMicMute'
pub fn mudaKeyMap_gtk_MicrophoneVolumeMute(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MicrophoneVolumeMute",
        native_repr: "'AudioMicMute'",
        is_function_key: false,
    };
}

// gtk: LaunchApplication1 -> 'Launch1'
pub fn mudaKeyMap_gtk_LaunchApplication1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchApplication1",
        native_repr: "'Launch1'",
        is_function_key: false,
    };
}

// gtk: LaunchApplication2 -> 'Launch2'
pub fn mudaKeyMap_gtk_LaunchApplication2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchApplication2",
        native_repr: "'Launch2'",
        is_function_key: false,
    };
}

// gtk: LaunchCalendar -> 'Calendar'
pub fn mudaKeyMap_gtk_LaunchCalendar(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchCalendar",
        native_repr: "'Calendar'",
        is_function_key: false,
    };
}

// gtk: LaunchMediaPlayer -> 'AudioMedia'
pub fn mudaKeyMap_gtk_LaunchMediaPlayer(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchMediaPlayer",
        native_repr: "'AudioMedia'",
        is_function_key: false,
    };
}

// gtk: LaunchMusicPlayer -> 'Music'
pub fn mudaKeyMap_gtk_LaunchMusicPlayer(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchMusicPlayer",
        native_repr: "'Music'",
        is_function_key: false,
    };
}

// gtk: LaunchPhone -> 'Phone'
pub fn mudaKeyMap_gtk_LaunchPhone(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchPhone",
        native_repr: "'Phone'",
        is_function_key: false,
    };
}

// gtk: LaunchWebBrowser -> 'WWW'
pub fn mudaKeyMap_gtk_LaunchWebBrowser(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchWebBrowser",
        native_repr: "'WWW'",
        is_function_key: false,
    };
}

// gtk: LaunchWebCam -> 'WebCam'
pub fn mudaKeyMap_gtk_LaunchWebCam(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchWebCam",
        native_repr: "'WebCam'",
        is_function_key: false,
    };
}

// gtk: LaunchWordProcessor -> 'Word'
pub fn mudaKeyMap_gtk_LaunchWordProcessor(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "LaunchWordProcessor",
        native_repr: "'Word'",
        is_function_key: false,
    };
}

// gtk: DisplaySwap -> 'Display'
pub fn mudaKeyMap_gtk_DisplaySwap(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "DisplaySwap",
        native_repr: "'Display'",
        is_function_key: false,
    };
}

// gtk: MediaApps -> 'AudioMedia'
pub fn mudaKeyMap_gtk_MediaApps(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaApps",
        native_repr: "'AudioMedia'",
        is_function_key: false,
    };
}

// gtk: MediaSkipForward -> 'AudioForward'
pub fn mudaKeyMap_gtk_MediaSkipForward(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaSkipForward",
        native_repr: "'AudioForward'",
        is_function_key: false,
    };
}

// gtk: MediaTopMenu -> 'TopMenu'
pub fn mudaKeyMap_gtk_MediaTopMenu(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "MediaTopMenu",
        native_repr: "'TopMenu'",
        is_function_key: false,
    };
}

// gtk: RandomToggle -> 'AudioRandomPlay'
pub fn mudaKeyMap_gtk_RandomToggle(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "RandomToggle",
        native_repr: "'AudioRandomPlay'",
        is_function_key: false,
    };
}

// gtk: Settings -> 'Tools'
pub fn mudaKeyMap_gtk_Settings(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Settings",
        native_repr: "'Tools'",
        is_function_key: false,
    };
}

// gtk: Subtitle -> 'Subtitle'
pub fn mudaKeyMap_gtk_Subtitle(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "Subtitle",
        native_repr: "'Subtitle'",
        is_function_key: false,
    };
}

// gtk: ColorF0Red -> 'Red'
pub fn mudaKeyMap_gtk_ColorF0Red(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ColorF0Red",
        native_repr: "'Red'",
        is_function_key: false,
    };
}

// gtk: ColorF1Green -> 'Green'
pub fn mudaKeyMap_gtk_ColorF1Green(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ColorF1Green",
        native_repr: "'Green'",
        is_function_key: false,
    };
}

// gtk: ColorF2Yellow -> 'Yellow'
pub fn mudaKeyMap_gtk_ColorF2Yellow(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ColorF2Yellow",
        native_repr: "'Yellow'",
        is_function_key: false,
    };
}

// gtk: ColorF3Blue -> 'Blue'
pub fn mudaKeyMap_gtk_ColorF3Blue(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk",
        key_code: "ColorF3Blue",
        native_repr: "'Blue'",
        is_function_key: false,
    };
}

// gtk4: Backquote -> 'grave'
pub fn mudaKeyMap_gtk4_Backquote(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Backquote",
        native_repr: "'grave'",
        is_function_key: false,
    };
}

// gtk4: Backslash -> 'backslash'
pub fn mudaKeyMap_gtk4_Backslash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Backslash",
        native_repr: "'backslash'",
        is_function_key: false,
    };
}

// gtk4: BracketLeft -> 'bracketleft'
pub fn mudaKeyMap_gtk4_BracketLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "BracketLeft",
        native_repr: "'bracketleft'",
        is_function_key: false,
    };
}

// gtk4: BracketRight -> 'bracketright'
pub fn mudaKeyMap_gtk4_BracketRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "BracketRight",
        native_repr: "'bracketright'",
        is_function_key: false,
    };
}

// gtk4: Comma -> 'comma'
pub fn mudaKeyMap_gtk4_Comma(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Comma",
        native_repr: "'comma'",
        is_function_key: false,
    };
}

// gtk4: Digit0 -> '0'
pub fn mudaKeyMap_gtk4_Digit0(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit0",
        native_repr: "'0'",
        is_function_key: false,
    };
}

// gtk4: Digit1 -> '1'
pub fn mudaKeyMap_gtk4_Digit1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit1",
        native_repr: "'1'",
        is_function_key: false,
    };
}

// gtk4: Digit2 -> '2'
pub fn mudaKeyMap_gtk4_Digit2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit2",
        native_repr: "'2'",
        is_function_key: false,
    };
}

// gtk4: Digit3 -> '3'
pub fn mudaKeyMap_gtk4_Digit3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit3",
        native_repr: "'3'",
        is_function_key: false,
    };
}

// gtk4: Digit4 -> '4'
pub fn mudaKeyMap_gtk4_Digit4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit4",
        native_repr: "'4'",
        is_function_key: false,
    };
}

// gtk4: Digit5 -> '5'
pub fn mudaKeyMap_gtk4_Digit5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit5",
        native_repr: "'5'",
        is_function_key: false,
    };
}

// gtk4: Digit6 -> '6'
pub fn mudaKeyMap_gtk4_Digit6(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit6",
        native_repr: "'6'",
        is_function_key: false,
    };
}

// gtk4: Digit7 -> '7'
pub fn mudaKeyMap_gtk4_Digit7(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit7",
        native_repr: "'7'",
        is_function_key: false,
    };
}

// gtk4: Digit8 -> '8'
pub fn mudaKeyMap_gtk4_Digit8(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit8",
        native_repr: "'8'",
        is_function_key: false,
    };
}

// gtk4: Digit9 -> '9'
pub fn mudaKeyMap_gtk4_Digit9(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Digit9",
        native_repr: "'9'",
        is_function_key: false,
    };
}

// gtk4: Equal -> 'equal'
pub fn mudaKeyMap_gtk4_Equal(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Equal",
        native_repr: "'equal'",
        is_function_key: false,
    };
}

// gtk4: IntlBackslash -> 'less'
pub fn mudaKeyMap_gtk4_IntlBackslash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "IntlBackslash",
        native_repr: "'less'",
        is_function_key: false,
    };
}

// gtk4: IntlRo -> 'Romaji'
pub fn mudaKeyMap_gtk4_IntlRo(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "IntlRo",
        native_repr: "'Romaji'",
        is_function_key: false,
    };
}

// gtk4: IntlYen -> 'yen'
pub fn mudaKeyMap_gtk4_IntlYen(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "IntlYen",
        native_repr: "'yen'",
        is_function_key: false,
    };
}

// gtk4: KeyA -> 'a'
pub fn mudaKeyMap_gtk4_KeyA(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyA",
        native_repr: "'a'",
        is_function_key: false,
    };
}

// gtk4: KeyB -> 'b'
pub fn mudaKeyMap_gtk4_KeyB(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyB",
        native_repr: "'b'",
        is_function_key: false,
    };
}

// gtk4: KeyC -> 'c'
pub fn mudaKeyMap_gtk4_KeyC(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyC",
        native_repr: "'c'",
        is_function_key: false,
    };
}

// gtk4: KeyD -> 'd'
pub fn mudaKeyMap_gtk4_KeyD(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyD",
        native_repr: "'d'",
        is_function_key: false,
    };
}

// gtk4: KeyE -> 'e'
pub fn mudaKeyMap_gtk4_KeyE(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyE",
        native_repr: "'e'",
        is_function_key: false,
    };
}

// gtk4: KeyF -> 'f'
pub fn mudaKeyMap_gtk4_KeyF(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyF",
        native_repr: "'f'",
        is_function_key: false,
    };
}

// gtk4: KeyG -> 'g'
pub fn mudaKeyMap_gtk4_KeyG(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyG",
        native_repr: "'g'",
        is_function_key: false,
    };
}

// gtk4: KeyH -> 'h'
pub fn mudaKeyMap_gtk4_KeyH(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyH",
        native_repr: "'h'",
        is_function_key: false,
    };
}

// gtk4: KeyI -> 'i'
pub fn mudaKeyMap_gtk4_KeyI(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyI",
        native_repr: "'i'",
        is_function_key: false,
    };
}

// gtk4: KeyJ -> 'j'
pub fn mudaKeyMap_gtk4_KeyJ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyJ",
        native_repr: "'j'",
        is_function_key: false,
    };
}

// gtk4: KeyK -> 'k'
pub fn mudaKeyMap_gtk4_KeyK(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyK",
        native_repr: "'k'",
        is_function_key: false,
    };
}

// gtk4: KeyL -> 'l'
pub fn mudaKeyMap_gtk4_KeyL(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyL",
        native_repr: "'l'",
        is_function_key: false,
    };
}

// gtk4: KeyM -> 'm'
pub fn mudaKeyMap_gtk4_KeyM(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyM",
        native_repr: "'m'",
        is_function_key: false,
    };
}

// gtk4: KeyN -> 'n'
pub fn mudaKeyMap_gtk4_KeyN(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyN",
        native_repr: "'n'",
        is_function_key: false,
    };
}

// gtk4: KeyO -> 'o'
pub fn mudaKeyMap_gtk4_KeyO(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyO",
        native_repr: "'o'",
        is_function_key: false,
    };
}

// gtk4: KeyP -> 'p'
pub fn mudaKeyMap_gtk4_KeyP(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyP",
        native_repr: "'p'",
        is_function_key: false,
    };
}

// gtk4: KeyQ -> 'q'
pub fn mudaKeyMap_gtk4_KeyQ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyQ",
        native_repr: "'q'",
        is_function_key: false,
    };
}

// gtk4: KeyR -> 'r'
pub fn mudaKeyMap_gtk4_KeyR(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyR",
        native_repr: "'r'",
        is_function_key: false,
    };
}

// gtk4: KeyS -> 's'
pub fn mudaKeyMap_gtk4_KeyS(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyS",
        native_repr: "'s'",
        is_function_key: false,
    };
}

// gtk4: KeyT -> 't'
pub fn mudaKeyMap_gtk4_KeyT(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyT",
        native_repr: "'t'",
        is_function_key: false,
    };
}

// gtk4: KeyU -> 'u'
pub fn mudaKeyMap_gtk4_KeyU(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyU",
        native_repr: "'u'",
        is_function_key: false,
    };
}

// gtk4: KeyV -> 'v'
pub fn mudaKeyMap_gtk4_KeyV(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyV",
        native_repr: "'v'",
        is_function_key: false,
    };
}

// gtk4: KeyW -> 'w'
pub fn mudaKeyMap_gtk4_KeyW(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyW",
        native_repr: "'w'",
        is_function_key: false,
    };
}

// gtk4: KeyX -> 'x'
pub fn mudaKeyMap_gtk4_KeyX(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyX",
        native_repr: "'x'",
        is_function_key: false,
    };
}

// gtk4: KeyY -> 'y'
pub fn mudaKeyMap_gtk4_KeyY(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyY",
        native_repr: "'y'",
        is_function_key: false,
    };
}

// gtk4: KeyZ -> 'z'
pub fn mudaKeyMap_gtk4_KeyZ(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KeyZ",
        native_repr: "'z'",
        is_function_key: false,
    };
}

// gtk4: Minus -> 'minus'
pub fn mudaKeyMap_gtk4_Minus(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Minus",
        native_repr: "'minus'",
        is_function_key: false,
    };
}

// gtk4: Period -> 'period'
pub fn mudaKeyMap_gtk4_Period(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Period",
        native_repr: "'period'",
        is_function_key: false,
    };
}

// gtk4: Quote -> 'apostrophe'
pub fn mudaKeyMap_gtk4_Quote(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Quote",
        native_repr: "'apostrophe'",
        is_function_key: false,
    };
}

// gtk4: Semicolon -> 'semicolon'
pub fn mudaKeyMap_gtk4_Semicolon(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Semicolon",
        native_repr: "'semicolon'",
        is_function_key: false,
    };
}

// gtk4: Slash -> 'slash'
pub fn mudaKeyMap_gtk4_Slash(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Slash",
        native_repr: "'slash'",
        is_function_key: false,
    };
}

// gtk4: AltLeft -> 'Alt_L'
pub fn mudaKeyMap_gtk4_AltLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "AltLeft",
        native_repr: "'Alt_L'",
        is_function_key: false,
    };
}

// gtk4: AltRight -> 'Alt_R'
pub fn mudaKeyMap_gtk4_AltRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "AltRight",
        native_repr: "'Alt_R'",
        is_function_key: false,
    };
}

// gtk4: Backspace -> 'BackSpace'
pub fn mudaKeyMap_gtk4_Backspace(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Backspace",
        native_repr: "'BackSpace'",
        is_function_key: false,
    };
}

// gtk4: CapsLock -> 'Caps_Lock'
pub fn mudaKeyMap_gtk4_CapsLock(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "CapsLock",
        native_repr: "'Caps_Lock'",
        is_function_key: false,
    };
}

// gtk4: ContextMenu -> 'Menu'
pub fn mudaKeyMap_gtk4_ContextMenu(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ContextMenu",
        native_repr: "'Menu'",
        is_function_key: false,
    };
}

// gtk4: ControlLeft -> 'Control_L'
pub fn mudaKeyMap_gtk4_ControlLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ControlLeft",
        native_repr: "'Control_L'",
        is_function_key: false,
    };
}

// gtk4: ControlRight -> 'Control_R'
pub fn mudaKeyMap_gtk4_ControlRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ControlRight",
        native_repr: "'Control_R'",
        is_function_key: false,
    };
}

// gtk4: Enter -> 'Return'
pub fn mudaKeyMap_gtk4_Enter(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Enter",
        native_repr: "'Return'",
        is_function_key: false,
    };
}

// gtk4: MetaLeft -> 'Meta_L'
pub fn mudaKeyMap_gtk4_MetaLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "MetaLeft",
        native_repr: "'Meta_L'",
        is_function_key: false,
    };
}

// gtk4: MetaRight -> 'Meta_R'
pub fn mudaKeyMap_gtk4_MetaRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "MetaRight",
        native_repr: "'Meta_R'",
        is_function_key: false,
    };
}

// gtk4: ShiftLeft -> 'Shift_L'
pub fn mudaKeyMap_gtk4_ShiftLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ShiftLeft",
        native_repr: "'Shift_L'",
        is_function_key: false,
    };
}

// gtk4: ShiftRight -> 'Shift_R'
pub fn mudaKeyMap_gtk4_ShiftRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ShiftRight",
        native_repr: "'Shift_R'",
        is_function_key: false,
    };
}

// gtk4: Space -> 'space'
pub fn mudaKeyMap_gtk4_Space(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Space",
        native_repr: "'space'",
        is_function_key: false,
    };
}

// gtk4: Tab -> 'Tab'
pub fn mudaKeyMap_gtk4_Tab(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Tab",
        native_repr: "'Tab'",
        is_function_key: false,
    };
}

// gtk4: Convert -> 'Henkan_Mode'
pub fn mudaKeyMap_gtk4_Convert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Convert",
        native_repr: "'Henkan_Mode'",
        is_function_key: false,
    };
}

// gtk4: KanaMode -> 'Kana_Lock'
pub fn mudaKeyMap_gtk4_KanaMode(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "KanaMode",
        native_repr: "'Kana_Lock'",
        is_function_key: false,
    };
}

// gtk4: Lang1 -> 'Hangul'
pub fn mudaKeyMap_gtk4_Lang1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Lang1",
        native_repr: "'Hangul'",
        is_function_key: false,
    };
}

// gtk4: Lang2 -> 'Hangul_Hanja'
pub fn mudaKeyMap_gtk4_Lang2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Lang2",
        native_repr: "'Hangul_Hanja'",
        is_function_key: false,
    };
}

// gtk4: Lang3 -> 'Katakana'
pub fn mudaKeyMap_gtk4_Lang3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Lang3",
        native_repr: "'Katakana'",
        is_function_key: false,
    };
}

// gtk4: Lang4 -> 'Hiragana'
pub fn mudaKeyMap_gtk4_Lang4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Lang4",
        native_repr: "'Hiragana'",
        is_function_key: false,
    };
}

// gtk4: Lang5 -> 'Zenkaku_Hankaku'
pub fn mudaKeyMap_gtk4_Lang5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Lang5",
        native_repr: "'Zenkaku_Hankaku'",
        is_function_key: false,
    };
}

// gtk4: NonConvert -> 'Muhenkan'
pub fn mudaKeyMap_gtk4_NonConvert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NonConvert",
        native_repr: "'Muhenkan'",
        is_function_key: false,
    };
}

// gtk4: Delete -> 'Delete'
pub fn mudaKeyMap_gtk4_Delete(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Delete",
        native_repr: "'Delete'",
        is_function_key: false,
    };
}

// gtk4: End -> 'End'
pub fn mudaKeyMap_gtk4_End(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "End",
        native_repr: "'End'",
        is_function_key: false,
    };
}

// gtk4: Help -> 'Help'
pub fn mudaKeyMap_gtk4_Help(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Help",
        native_repr: "'Help'",
        is_function_key: false,
    };
}

// gtk4: Home -> 'Home'
pub fn mudaKeyMap_gtk4_Home(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Home",
        native_repr: "'Home'",
        is_function_key: false,
    };
}

// gtk4: Insert -> 'Insert'
pub fn mudaKeyMap_gtk4_Insert(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Insert",
        native_repr: "'Insert'",
        is_function_key: false,
    };
}

// gtk4: PageDown -> 'Page_Down'
pub fn mudaKeyMap_gtk4_PageDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "PageDown",
        native_repr: "'Page_Down'",
        is_function_key: false,
    };
}

// gtk4: PageUp -> 'Page_Up'
pub fn mudaKeyMap_gtk4_PageUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "PageUp",
        native_repr: "'Page_Up'",
        is_function_key: false,
    };
}

// gtk4: ArrowDown -> 'Down'
pub fn mudaKeyMap_gtk4_ArrowDown(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ArrowDown",
        native_repr: "'Down'",
        is_function_key: false,
    };
}

// gtk4: ArrowLeft -> 'Left'
pub fn mudaKeyMap_gtk4_ArrowLeft(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ArrowLeft",
        native_repr: "'Left'",
        is_function_key: false,
    };
}

// gtk4: ArrowRight -> 'Right'
pub fn mudaKeyMap_gtk4_ArrowRight(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ArrowRight",
        native_repr: "'Right'",
        is_function_key: false,
    };
}

// gtk4: ArrowUp -> 'Up'
pub fn mudaKeyMap_gtk4_ArrowUp(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "ArrowUp",
        native_repr: "'Up'",
        is_function_key: false,
    };
}

// gtk4: NumLock -> 'Num_Lock'
pub fn mudaKeyMap_gtk4_NumLock(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumLock",
        native_repr: "'Num_Lock'",
        is_function_key: false,
    };
}

// gtk4: Numpad0 -> 'KP_0'
pub fn mudaKeyMap_gtk4_Numpad0(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad0",
        native_repr: "'KP_0'",
        is_function_key: false,
    };
}

// gtk4: Numpad1 -> 'KP_1'
pub fn mudaKeyMap_gtk4_Numpad1(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad1",
        native_repr: "'KP_1'",
        is_function_key: false,
    };
}

// gtk4: Numpad2 -> 'KP_2'
pub fn mudaKeyMap_gtk4_Numpad2(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad2",
        native_repr: "'KP_2'",
        is_function_key: false,
    };
}

// gtk4: Numpad3 -> 'KP_3'
pub fn mudaKeyMap_gtk4_Numpad3(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad3",
        native_repr: "'KP_3'",
        is_function_key: false,
    };
}

// gtk4: Numpad4 -> 'KP_4'
pub fn mudaKeyMap_gtk4_Numpad4(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad4",
        native_repr: "'KP_4'",
        is_function_key: false,
    };
}

// gtk4: Numpad5 -> 'KP_5'
pub fn mudaKeyMap_gtk4_Numpad5(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad5",
        native_repr: "'KP_5'",
        is_function_key: false,
    };
}

// gtk4: Numpad6 -> 'KP_6'
pub fn mudaKeyMap_gtk4_Numpad6(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad6",
        native_repr: "'KP_6'",
        is_function_key: false,
    };
}

// gtk4: Numpad7 -> 'KP_7'
pub fn mudaKeyMap_gtk4_Numpad7(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad7",
        native_repr: "'KP_7'",
        is_function_key: false,
    };
}

// gtk4: Numpad8 -> 'KP_8'
pub fn mudaKeyMap_gtk4_Numpad8(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad8",
        native_repr: "'KP_8'",
        is_function_key: false,
    };
}

// gtk4: Numpad9 -> 'KP_9'
pub fn mudaKeyMap_gtk4_Numpad9(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "Numpad9",
        native_repr: "'KP_9'",
        is_function_key: false,
    };
}

// gtk4: NumpadAdd -> 'KP_Add'
pub fn mudaKeyMap_gtk4_NumpadAdd(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadAdd",
        native_repr: "'KP_Add'",
        is_function_key: false,
    };
}

// gtk4: NumpadBackspace -> 'BackSpace'
pub fn mudaKeyMap_gtk4_NumpadBackspace(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadBackspace",
        native_repr: "'BackSpace'",
        is_function_key: false,
    };
}

// gtk4: NumpadClear -> 'Clear'
pub fn mudaKeyMap_gtk4_NumpadClear(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadClear",
        native_repr: "'Clear'",
        is_function_key: false,
    };
}

// gtk4: NumpadComma -> 'KP_Separator'
pub fn mudaKeyMap_gtk4_NumpadComma(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadComma",
        native_repr: "'KP_Separator'",
        is_function_key: false,
    };
}

// gtk4: NumpadDecimal -> 'KP_Decimal'
pub fn mudaKeyMap_gtk4_NumpadDecimal(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadDecimal",
        native_repr: "'KP_Decimal'",
        is_function_key: false,
    };
}

// gtk4: NumpadDivide -> 'KP_Divide'
pub fn mudaKeyMap_gtk4_NumpadDivide(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadDivide",
        native_repr: "'KP_Divide'",
        is_function_key: false,
    };
}

// gtk4: NumpadEnter -> 'KP_Enter'
pub fn mudaKeyMap_gtk4_NumpadEnter(): PlatformKeyMapping {
    return PlatformKeyMapping {
        platform: "gtk4",
        key_code: "NumpadEnter",
        native_repr: "'KP_Enter'",
        is_function_key: false,
    };
}

pub const MUDA_KEYMAP_PART2_COUNT: usize = 180;
