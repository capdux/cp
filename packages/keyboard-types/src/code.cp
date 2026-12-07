// keyboard-types/src/code.cp — Complete W3C UI Events KeyboardEvent.code enum.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/code.rs.

const std = @import("std");

/// Physical key position on a keyboard (W3C UI Events KeyboardEvent `code`).
pub enum Code: u16 {
    Backquote = 0,
    Backslash = 1,
    BracketLeft = 2,
    BracketRight = 3,
    Comma = 4,
    Digit0 = 5,
    Digit1 = 6,
    Digit2 = 7,
    Digit3 = 8,
    Digit4 = 9,
    Digit5 = 10,
    Digit6 = 11,
    Digit7 = 12,
    Digit8 = 13,
    Digit9 = 14,
    Equal = 15,
    IntlBackslash = 16,
    IntlRo = 17,
    IntlYen = 18,
    KeyA = 19,
    KeyB = 20,
    KeyC = 21,
    KeyD = 22,
    KeyE = 23,
    KeyF = 24,
    KeyG = 25,
    KeyH = 26,
    KeyI = 27,
    KeyJ = 28,
    KeyK = 29,
    KeyL = 30,
    KeyM = 31,
    KeyN = 32,
    KeyO = 33,
    KeyP = 34,
    KeyQ = 35,
    KeyR = 36,
    KeyS = 37,
    KeyT = 38,
    KeyU = 39,
    KeyV = 40,
    KeyW = 41,
    KeyX = 42,
    KeyY = 43,
    KeyZ = 44,
    Minus = 45,
    Period = 46,
    Quote = 47,
    Semicolon = 48,
    Slash = 49,
    AltLeft = 50,
    AltRight = 51,
    Backspace = 52,
    CapsLock = 53,
    ContextMenu = 54,
    ControlLeft = 55,
    ControlRight = 56,
    Enter = 57,
    MetaLeft = 58,
    MetaRight = 59,
    ShiftLeft = 60,
    ShiftRight = 61,
    Space = 62,
    Tab = 63,
    Convert = 64,
    KanaMode = 65,
    Lang1 = 66,
    Lang2 = 67,
    Lang3 = 68,
    Lang4 = 69,
    Lang5 = 70,
    NonConvert = 71,
    Delete = 72,
    End = 73,
    Help = 74,
    Home = 75,
    Insert = 76,
    PageDown = 77,
    PageUp = 78,
    ArrowDown = 79,
    ArrowLeft = 80,
    ArrowRight = 81,
    ArrowUp = 82,
    NumLock = 83,
    Numpad0 = 84,
    Numpad1 = 85,
    Numpad2 = 86,
    Numpad3 = 87,
    Numpad4 = 88,
    Numpad5 = 89,
    Numpad6 = 90,
    Numpad7 = 91,
    Numpad8 = 92,
    Numpad9 = 93,
    NumpadAdd = 94,
    NumpadBackspace = 95,
    NumpadClear = 96,
    NumpadClearEntry = 97,
    NumpadComma = 98,
    NumpadDecimal = 99,
    NumpadDivide = 100,
    NumpadEnter = 101,
    NumpadEqual = 102,
    NumpadHash = 103,
    NumpadMemoryAdd = 104,
    NumpadMemoryClear = 105,
    NumpadMemoryRecall = 106,
    NumpadMemoryStore = 107,
    NumpadMemorySubtract = 108,
    NumpadMultiply = 109,
    NumpadParenLeft = 110,
    NumpadParenRight = 111,
    NumpadStar = 112,
    NumpadSubtract = 113,
    Escape = 114,
    Fn = 115,
    FnLock = 116,
    PrintScreen = 117,
    ScrollLock = 118,
    Pause = 119,
    BrowserBack = 120,
    BrowserFavorites = 121,
    BrowserForward = 122,
    BrowserHome = 123,
    BrowserRefresh = 124,
    BrowserSearch = 125,
    BrowserStop = 126,
    Eject = 127,
    LaunchApp1 = 128,
    LaunchApp2 = 129,
    LaunchMail = 130,
    MediaPlayPause = 131,
    MediaSelect = 132,
    MediaStop = 133,
    MediaTrackNext = 134,
    MediaTrackPrevious = 135,
    Power = 136,
    Sleep = 137,
    AudioVolumeDown = 138,
    AudioVolumeMute = 139,
    AudioVolumeUp = 140,
    WakeUp = 141,
    Hyper = 142,
    Super = 143,
    Turbo = 144,
    Abort = 145,
    Resume = 146,
    Suspend = 147,
    Again = 148,
    Copy = 149,
    Cut = 150,
    Find = 151,
    Open = 152,
    Paste = 153,
    Props = 154,
    Select = 155,
    Undo = 156,
    Hiragana = 157,
    Katakana = 158,
    Unidentified = 159,
    F1 = 160,
    F2 = 161,
    F3 = 162,
    F4 = 163,
    F5 = 164,
    F6 = 165,
    F7 = 166,
    F8 = 167,
    F9 = 168,
    F10 = 169,
    F11 = 170,
    F12 = 171,
    F13 = 172,
    F14 = 173,
    F15 = 174,
    F16 = 175,
    F17 = 176,
    F18 = 177,
    F19 = 178,
    F20 = 179,
    F21 = 180,
    F22 = 181,
    F23 = 182,
    F24 = 183,
    F25 = 184,
    F26 = 185,
    F27 = 186,
    F28 = 187,
    F29 = 188,
    F30 = 189,
    F31 = 190,
    F32 = 191,
    F33 = 192,
    F34 = 193,
    F35 = 194,
    BrightnessDown = 195,
    BrightnessUp = 196,
    DisplayToggleIntExt = 197,
    KeyboardLayoutSelect = 198,
    LaunchAssistant = 199,
    LaunchControlPanel = 200,
    LaunchScreenSaver = 201,
    MailForward = 202,
    MailReply = 203,
    MailSend = 204,
    MediaFastForward = 205,
    MediaPause = 206,
    MediaPlay = 207,
    MediaRecord = 208,
    MediaRewind = 209,
    MicrophoneMuteToggle = 210,
    PrivacyScreenToggle = 211,
    KeyboardBacklightToggle = 212,
    SelectTask = 213,
    ShowAllWindows = 214,
    ZoomToggle = 215,

    /// Return the default unidentified key code.
    pub static fn default(): Code { return Code.Unidentified; }

    /// Return the W3C UI Events `code` string representation.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Backquote => "Backquote",
            .Backslash => "Backslash",
            .BracketLeft => "BracketLeft",
            .BracketRight => "BracketRight",
            .Comma => "Comma",
            .Digit0 => "Digit0",
            .Digit1 => "Digit1",
            .Digit2 => "Digit2",
            .Digit3 => "Digit3",
            .Digit4 => "Digit4",
            .Digit5 => "Digit5",
            .Digit6 => "Digit6",
            .Digit7 => "Digit7",
            .Digit8 => "Digit8",
            .Digit9 => "Digit9",
            .Equal => "Equal",
            .IntlBackslash => "IntlBackslash",
            .IntlRo => "IntlRo",
            .IntlYen => "IntlYen",
            .KeyA => "KeyA",
            .KeyB => "KeyB",
            .KeyC => "KeyC",
            .KeyD => "KeyD",
            .KeyE => "KeyE",
            .KeyF => "KeyF",
            .KeyG => "KeyG",
            .KeyH => "KeyH",
            .KeyI => "KeyI",
            .KeyJ => "KeyJ",
            .KeyK => "KeyK",
            .KeyL => "KeyL",
            .KeyM => "KeyM",
            .KeyN => "KeyN",
            .KeyO => "KeyO",
            .KeyP => "KeyP",
            .KeyQ => "KeyQ",
            .KeyR => "KeyR",
            .KeyS => "KeyS",
            .KeyT => "KeyT",
            .KeyU => "KeyU",
            .KeyV => "KeyV",
            .KeyW => "KeyW",
            .KeyX => "KeyX",
            .KeyY => "KeyY",
            .KeyZ => "KeyZ",
            .Minus => "Minus",
            .Period => "Period",
            .Quote => "Quote",
            .Semicolon => "Semicolon",
            .Slash => "Slash",
            .AltLeft => "AltLeft",
            .AltRight => "AltRight",
            .Backspace => "Backspace",
            .CapsLock => "CapsLock",
            .ContextMenu => "ContextMenu",
            .ControlLeft => "ControlLeft",
            .ControlRight => "ControlRight",
            .Enter => "Enter",
            .MetaLeft => "MetaLeft",
            .MetaRight => "MetaRight",
            .ShiftLeft => "ShiftLeft",
            .ShiftRight => "ShiftRight",
            .Space => "Space",
            .Tab => "Tab",
            .Convert => "Convert",
            .KanaMode => "KanaMode",
            .Lang1 => "Lang1",
            .Lang2 => "Lang2",
            .Lang3 => "Lang3",
            .Lang4 => "Lang4",
            .Lang5 => "Lang5",
            .NonConvert => "NonConvert",
            .Delete => "Delete",
            .End => "End",
            .Help => "Help",
            .Home => "Home",
            .Insert => "Insert",
            .PageDown => "PageDown",
            .PageUp => "PageUp",
            .ArrowDown => "ArrowDown",
            .ArrowLeft => "ArrowLeft",
            .ArrowRight => "ArrowRight",
            .ArrowUp => "ArrowUp",
            .NumLock => "NumLock",
            .Numpad0 => "Numpad0",
            .Numpad1 => "Numpad1",
            .Numpad2 => "Numpad2",
            .Numpad3 => "Numpad3",
            .Numpad4 => "Numpad4",
            .Numpad5 => "Numpad5",
            .Numpad6 => "Numpad6",
            .Numpad7 => "Numpad7",
            .Numpad8 => "Numpad8",
            .Numpad9 => "Numpad9",
            .NumpadAdd => "NumpadAdd",
            .NumpadBackspace => "NumpadBackspace",
            .NumpadClear => "NumpadClear",
            .NumpadClearEntry => "NumpadClearEntry",
            .NumpadComma => "NumpadComma",
            .NumpadDecimal => "NumpadDecimal",
            .NumpadDivide => "NumpadDivide",
            .NumpadEnter => "NumpadEnter",
            .NumpadEqual => "NumpadEqual",
            .NumpadHash => "NumpadHash",
            .NumpadMemoryAdd => "NumpadMemoryAdd",
            .NumpadMemoryClear => "NumpadMemoryClear",
            .NumpadMemoryRecall => "NumpadMemoryRecall",
            .NumpadMemoryStore => "NumpadMemoryStore",
            .NumpadMemorySubtract => "NumpadMemorySubtract",
            .NumpadMultiply => "NumpadMultiply",
            .NumpadParenLeft => "NumpadParenLeft",
            .NumpadParenRight => "NumpadParenRight",
            .NumpadStar => "NumpadStar",
            .NumpadSubtract => "NumpadSubtract",
            .Escape => "Escape",
            .Fn => "Fn",
            .FnLock => "FnLock",
            .PrintScreen => "PrintScreen",
            .ScrollLock => "ScrollLock",
            .Pause => "Pause",
            .BrowserBack => "BrowserBack",
            .BrowserFavorites => "BrowserFavorites",
            .BrowserForward => "BrowserForward",
            .BrowserHome => "BrowserHome",
            .BrowserRefresh => "BrowserRefresh",
            .BrowserSearch => "BrowserSearch",
            .BrowserStop => "BrowserStop",
            .Eject => "Eject",
            .LaunchApp1 => "LaunchApp1",
            .LaunchApp2 => "LaunchApp2",
            .LaunchMail => "LaunchMail",
            .MediaPlayPause => "MediaPlayPause",
            .MediaSelect => "MediaSelect",
            .MediaStop => "MediaStop",
            .MediaTrackNext => "MediaTrackNext",
            .MediaTrackPrevious => "MediaTrackPrevious",
            .Power => "Power",
            .Sleep => "Sleep",
            .AudioVolumeDown => "AudioVolumeDown",
            .AudioVolumeMute => "AudioVolumeMute",
            .AudioVolumeUp => "AudioVolumeUp",
            .WakeUp => "WakeUp",
            .Hyper => "Hyper",
            .Super => "Super",
            .Turbo => "Turbo",
            .Abort => "Abort",
            .Resume => "Resume",
            .Suspend => "Suspend",
            .Again => "Again",
            .Copy => "Copy",
            .Cut => "Cut",
            .Find => "Find",
            .Open => "Open",
            .Paste => "Paste",
            .Props => "Props",
            .Select => "Select",
            .Undo => "Undo",
            .Hiragana => "Hiragana",
            .Katakana => "Katakana",
            .Unidentified => "Unidentified",
            .F1 => "F1",
            .F2 => "F2",
            .F3 => "F3",
            .F4 => "F4",
            .F5 => "F5",
            .F6 => "F6",
            .F7 => "F7",
            .F8 => "F8",
            .F9 => "F9",
            .F10 => "F10",
            .F11 => "F11",
            .F12 => "F12",
            .F13 => "F13",
            .F14 => "F14",
            .F15 => "F15",
            .F16 => "F16",
            .F17 => "F17",
            .F18 => "F18",
            .F19 => "F19",
            .F20 => "F20",
            .F21 => "F21",
            .F22 => "F22",
            .F23 => "F23",
            .F24 => "F24",
            .F25 => "F25",
            .F26 => "F26",
            .F27 => "F27",
            .F28 => "F28",
            .F29 => "F29",
            .F30 => "F30",
            .F31 => "F31",
            .F32 => "F32",
            .F33 => "F33",
            .F34 => "F34",
            .F35 => "F35",
            .BrightnessDown => "BrightnessDown",
            .BrightnessUp => "BrightnessUp",
            .DisplayToggleIntExt => "DisplayToggleIntExt",
            .KeyboardLayoutSelect => "KeyboardLayoutSelect",
            .LaunchAssistant => "LaunchAssistant",
            .LaunchControlPanel => "LaunchControlPanel",
            .LaunchScreenSaver => "LaunchScreenSaver",
            .MailForward => "MailForward",
            .MailReply => "MailReply",
            .MailSend => "MailSend",
            .MediaFastForward => "MediaFastForward",
            .MediaPause => "MediaPause",
            .MediaPlay => "MediaPlay",
            .MediaRecord => "MediaRecord",
            .MediaRewind => "MediaRewind",
            .MicrophoneMuteToggle => "MicrophoneMuteToggle",
            .PrivacyScreenToggle => "PrivacyScreenToggle",
            .KeyboardBacklightToggle => "KeyboardBacklightToggle",
            .SelectTask => "SelectTask",
            .ShowAllWindows => "ShowAllWindows",
            .ZoomToggle => "ZoomToggle",
        };
    }

    /// Parse a W3C UI Events `code` string into a `Code` variant.
    pub static fn fromStr(s: []const u8): Code? {
        if (std.mem.eql(u8, s, "Backquote")) return Code.Backquote;
        if (std.mem.eql(u8, s, "Backslash")) return Code.Backslash;
        if (std.mem.eql(u8, s, "BracketLeft")) return Code.BracketLeft;
        if (std.mem.eql(u8, s, "BracketRight")) return Code.BracketRight;
        if (std.mem.eql(u8, s, "Comma")) return Code.Comma;
        if (std.mem.eql(u8, s, "Digit0")) return Code.Digit0;
        if (std.mem.eql(u8, s, "Digit1")) return Code.Digit1;
        if (std.mem.eql(u8, s, "Digit2")) return Code.Digit2;
        if (std.mem.eql(u8, s, "Digit3")) return Code.Digit3;
        if (std.mem.eql(u8, s, "Digit4")) return Code.Digit4;
        if (std.mem.eql(u8, s, "Digit5")) return Code.Digit5;
        if (std.mem.eql(u8, s, "Digit6")) return Code.Digit6;
        if (std.mem.eql(u8, s, "Digit7")) return Code.Digit7;
        if (std.mem.eql(u8, s, "Digit8")) return Code.Digit8;
        if (std.mem.eql(u8, s, "Digit9")) return Code.Digit9;
        if (std.mem.eql(u8, s, "Equal")) return Code.Equal;
        if (std.mem.eql(u8, s, "IntlBackslash")) return Code.IntlBackslash;
        if (std.mem.eql(u8, s, "IntlRo")) return Code.IntlRo;
        if (std.mem.eql(u8, s, "IntlYen")) return Code.IntlYen;
        if (std.mem.eql(u8, s, "KeyA")) return Code.KeyA;
        if (std.mem.eql(u8, s, "KeyB")) return Code.KeyB;
        if (std.mem.eql(u8, s, "KeyC")) return Code.KeyC;
        if (std.mem.eql(u8, s, "KeyD")) return Code.KeyD;
        if (std.mem.eql(u8, s, "KeyE")) return Code.KeyE;
        if (std.mem.eql(u8, s, "KeyF")) return Code.KeyF;
        if (std.mem.eql(u8, s, "KeyG")) return Code.KeyG;
        if (std.mem.eql(u8, s, "KeyH")) return Code.KeyH;
        if (std.mem.eql(u8, s, "KeyI")) return Code.KeyI;
        if (std.mem.eql(u8, s, "KeyJ")) return Code.KeyJ;
        if (std.mem.eql(u8, s, "KeyK")) return Code.KeyK;
        if (std.mem.eql(u8, s, "KeyL")) return Code.KeyL;
        if (std.mem.eql(u8, s, "KeyM")) return Code.KeyM;
        if (std.mem.eql(u8, s, "KeyN")) return Code.KeyN;
        if (std.mem.eql(u8, s, "KeyO")) return Code.KeyO;
        if (std.mem.eql(u8, s, "KeyP")) return Code.KeyP;
        if (std.mem.eql(u8, s, "KeyQ")) return Code.KeyQ;
        if (std.mem.eql(u8, s, "KeyR")) return Code.KeyR;
        if (std.mem.eql(u8, s, "KeyS")) return Code.KeyS;
        if (std.mem.eql(u8, s, "KeyT")) return Code.KeyT;
        if (std.mem.eql(u8, s, "KeyU")) return Code.KeyU;
        if (std.mem.eql(u8, s, "KeyV")) return Code.KeyV;
        if (std.mem.eql(u8, s, "KeyW")) return Code.KeyW;
        if (std.mem.eql(u8, s, "KeyX")) return Code.KeyX;
        if (std.mem.eql(u8, s, "KeyY")) return Code.KeyY;
        if (std.mem.eql(u8, s, "KeyZ")) return Code.KeyZ;
        if (std.mem.eql(u8, s, "Minus")) return Code.Minus;
        if (std.mem.eql(u8, s, "Period")) return Code.Period;
        if (std.mem.eql(u8, s, "Quote")) return Code.Quote;
        if (std.mem.eql(u8, s, "Semicolon")) return Code.Semicolon;
        if (std.mem.eql(u8, s, "Slash")) return Code.Slash;
        if (std.mem.eql(u8, s, "AltLeft")) return Code.AltLeft;
        if (std.mem.eql(u8, s, "AltRight")) return Code.AltRight;
        if (std.mem.eql(u8, s, "Backspace")) return Code.Backspace;
        if (std.mem.eql(u8, s, "CapsLock")) return Code.CapsLock;
        if (std.mem.eql(u8, s, "ContextMenu")) return Code.ContextMenu;
        if (std.mem.eql(u8, s, "ControlLeft")) return Code.ControlLeft;
        if (std.mem.eql(u8, s, "ControlRight")) return Code.ControlRight;
        if (std.mem.eql(u8, s, "Enter")) return Code.Enter;
        if (std.mem.eql(u8, s, "MetaLeft")) return Code.MetaLeft;
        if (std.mem.eql(u8, s, "MetaRight")) return Code.MetaRight;
        if (std.mem.eql(u8, s, "ShiftLeft")) return Code.ShiftLeft;
        if (std.mem.eql(u8, s, "ShiftRight")) return Code.ShiftRight;
        if (std.mem.eql(u8, s, "Space")) return Code.Space;
        if (std.mem.eql(u8, s, "Tab")) return Code.Tab;
        if (std.mem.eql(u8, s, "Convert")) return Code.Convert;
        if (std.mem.eql(u8, s, "KanaMode")) return Code.KanaMode;
        if (std.mem.eql(u8, s, "Lang1")) return Code.Lang1;
        if (std.mem.eql(u8, s, "Lang2")) return Code.Lang2;
        if (std.mem.eql(u8, s, "Lang3")) return Code.Lang3;
        if (std.mem.eql(u8, s, "Lang4")) return Code.Lang4;
        if (std.mem.eql(u8, s, "Lang5")) return Code.Lang5;
        if (std.mem.eql(u8, s, "NonConvert")) return Code.NonConvert;
        if (std.mem.eql(u8, s, "Delete")) return Code.Delete;
        if (std.mem.eql(u8, s, "End")) return Code.End;
        if (std.mem.eql(u8, s, "Help")) return Code.Help;
        if (std.mem.eql(u8, s, "Home")) return Code.Home;
        if (std.mem.eql(u8, s, "Insert")) return Code.Insert;
        if (std.mem.eql(u8, s, "PageDown")) return Code.PageDown;
        if (std.mem.eql(u8, s, "PageUp")) return Code.PageUp;
        if (std.mem.eql(u8, s, "ArrowDown")) return Code.ArrowDown;
        if (std.mem.eql(u8, s, "ArrowLeft")) return Code.ArrowLeft;
        if (std.mem.eql(u8, s, "ArrowRight")) return Code.ArrowRight;
        if (std.mem.eql(u8, s, "ArrowUp")) return Code.ArrowUp;
        if (std.mem.eql(u8, s, "NumLock")) return Code.NumLock;
        if (std.mem.eql(u8, s, "Numpad0")) return Code.Numpad0;
        if (std.mem.eql(u8, s, "Numpad1")) return Code.Numpad1;
        if (std.mem.eql(u8, s, "Numpad2")) return Code.Numpad2;
        if (std.mem.eql(u8, s, "Numpad3")) return Code.Numpad3;
        if (std.mem.eql(u8, s, "Numpad4")) return Code.Numpad4;
        if (std.mem.eql(u8, s, "Numpad5")) return Code.Numpad5;
        if (std.mem.eql(u8, s, "Numpad6")) return Code.Numpad6;
        if (std.mem.eql(u8, s, "Numpad7")) return Code.Numpad7;
        if (std.mem.eql(u8, s, "Numpad8")) return Code.Numpad8;
        if (std.mem.eql(u8, s, "Numpad9")) return Code.Numpad9;
        if (std.mem.eql(u8, s, "NumpadAdd")) return Code.NumpadAdd;
        if (std.mem.eql(u8, s, "NumpadBackspace")) return Code.NumpadBackspace;
        if (std.mem.eql(u8, s, "NumpadClear")) return Code.NumpadClear;
        if (std.mem.eql(u8, s, "NumpadClearEntry")) return Code.NumpadClearEntry;
        if (std.mem.eql(u8, s, "NumpadComma")) return Code.NumpadComma;
        if (std.mem.eql(u8, s, "NumpadDecimal")) return Code.NumpadDecimal;
        if (std.mem.eql(u8, s, "NumpadDivide")) return Code.NumpadDivide;
        if (std.mem.eql(u8, s, "NumpadEnter")) return Code.NumpadEnter;
        if (std.mem.eql(u8, s, "NumpadEqual")) return Code.NumpadEqual;
        if (std.mem.eql(u8, s, "NumpadHash")) return Code.NumpadHash;
        if (std.mem.eql(u8, s, "NumpadMemoryAdd")) return Code.NumpadMemoryAdd;
        if (std.mem.eql(u8, s, "NumpadMemoryClear")) return Code.NumpadMemoryClear;
        if (std.mem.eql(u8, s, "NumpadMemoryRecall")) return Code.NumpadMemoryRecall;
        if (std.mem.eql(u8, s, "NumpadMemoryStore")) return Code.NumpadMemoryStore;
        if (std.mem.eql(u8, s, "NumpadMemorySubtract")) return Code.NumpadMemorySubtract;
        if (std.mem.eql(u8, s, "NumpadMultiply")) return Code.NumpadMultiply;
        if (std.mem.eql(u8, s, "NumpadParenLeft")) return Code.NumpadParenLeft;
        if (std.mem.eql(u8, s, "NumpadParenRight")) return Code.NumpadParenRight;
        if (std.mem.eql(u8, s, "NumpadStar")) return Code.NumpadStar;
        if (std.mem.eql(u8, s, "NumpadSubtract")) return Code.NumpadSubtract;
        if (std.mem.eql(u8, s, "Escape")) return Code.Escape;
        if (std.mem.eql(u8, s, "Fn")) return Code.Fn;
        if (std.mem.eql(u8, s, "FnLock")) return Code.FnLock;
        if (std.mem.eql(u8, s, "PrintScreen")) return Code.PrintScreen;
        if (std.mem.eql(u8, s, "ScrollLock")) return Code.ScrollLock;
        if (std.mem.eql(u8, s, "Pause")) return Code.Pause;
        if (std.mem.eql(u8, s, "BrowserBack")) return Code.BrowserBack;
        if (std.mem.eql(u8, s, "BrowserFavorites")) return Code.BrowserFavorites;
        if (std.mem.eql(u8, s, "BrowserForward")) return Code.BrowserForward;
        if (std.mem.eql(u8, s, "BrowserHome")) return Code.BrowserHome;
        if (std.mem.eql(u8, s, "BrowserRefresh")) return Code.BrowserRefresh;
        if (std.mem.eql(u8, s, "BrowserSearch")) return Code.BrowserSearch;
        if (std.mem.eql(u8, s, "BrowserStop")) return Code.BrowserStop;
        if (std.mem.eql(u8, s, "Eject")) return Code.Eject;
        if (std.mem.eql(u8, s, "LaunchApp1")) return Code.LaunchApp1;
        if (std.mem.eql(u8, s, "LaunchApp2")) return Code.LaunchApp2;
        if (std.mem.eql(u8, s, "LaunchMail")) return Code.LaunchMail;
        if (std.mem.eql(u8, s, "MediaPlayPause")) return Code.MediaPlayPause;
        if (std.mem.eql(u8, s, "MediaSelect")) return Code.MediaSelect;
        if (std.mem.eql(u8, s, "MediaStop")) return Code.MediaStop;
        if (std.mem.eql(u8, s, "MediaTrackNext")) return Code.MediaTrackNext;
        if (std.mem.eql(u8, s, "MediaTrackPrevious")) return Code.MediaTrackPrevious;
        if (std.mem.eql(u8, s, "Power")) return Code.Power;
        if (std.mem.eql(u8, s, "Sleep")) return Code.Sleep;
        if (std.mem.eql(u8, s, "AudioVolumeDown")) return Code.AudioVolumeDown;
        if (std.mem.eql(u8, s, "AudioVolumeMute")) return Code.AudioVolumeMute;
        if (std.mem.eql(u8, s, "AudioVolumeUp")) return Code.AudioVolumeUp;
        if (std.mem.eql(u8, s, "WakeUp")) return Code.WakeUp;
        if (std.mem.eql(u8, s, "Hyper")) return Code.Hyper;
        if (std.mem.eql(u8, s, "Super")) return Code.Super;
        if (std.mem.eql(u8, s, "Turbo")) return Code.Turbo;
        if (std.mem.eql(u8, s, "Abort")) return Code.Abort;
        if (std.mem.eql(u8, s, "Resume")) return Code.Resume;
        if (std.mem.eql(u8, s, "Suspend")) return Code.Suspend;
        if (std.mem.eql(u8, s, "Again")) return Code.Again;
        if (std.mem.eql(u8, s, "Copy")) return Code.Copy;
        if (std.mem.eql(u8, s, "Cut")) return Code.Cut;
        if (std.mem.eql(u8, s, "Find")) return Code.Find;
        if (std.mem.eql(u8, s, "Open")) return Code.Open;
        if (std.mem.eql(u8, s, "Paste")) return Code.Paste;
        if (std.mem.eql(u8, s, "Props")) return Code.Props;
        if (std.mem.eql(u8, s, "Select")) return Code.Select;
        if (std.mem.eql(u8, s, "Undo")) return Code.Undo;
        if (std.mem.eql(u8, s, "Hiragana")) return Code.Hiragana;
        if (std.mem.eql(u8, s, "Katakana")) return Code.Katakana;
        if (std.mem.eql(u8, s, "Unidentified")) return Code.Unidentified;
        if (std.mem.eql(u8, s, "F1")) return Code.F1;
        if (std.mem.eql(u8, s, "F2")) return Code.F2;
        if (std.mem.eql(u8, s, "F3")) return Code.F3;
        if (std.mem.eql(u8, s, "F4")) return Code.F4;
        if (std.mem.eql(u8, s, "F5")) return Code.F5;
        if (std.mem.eql(u8, s, "F6")) return Code.F6;
        if (std.mem.eql(u8, s, "F7")) return Code.F7;
        if (std.mem.eql(u8, s, "F8")) return Code.F8;
        if (std.mem.eql(u8, s, "F9")) return Code.F9;
        if (std.mem.eql(u8, s, "F10")) return Code.F10;
        if (std.mem.eql(u8, s, "F11")) return Code.F11;
        if (std.mem.eql(u8, s, "F12")) return Code.F12;
        if (std.mem.eql(u8, s, "F13")) return Code.F13;
        if (std.mem.eql(u8, s, "F14")) return Code.F14;
        if (std.mem.eql(u8, s, "F15")) return Code.F15;
        if (std.mem.eql(u8, s, "F16")) return Code.F16;
        if (std.mem.eql(u8, s, "F17")) return Code.F17;
        if (std.mem.eql(u8, s, "F18")) return Code.F18;
        if (std.mem.eql(u8, s, "F19")) return Code.F19;
        if (std.mem.eql(u8, s, "F20")) return Code.F20;
        if (std.mem.eql(u8, s, "F21")) return Code.F21;
        if (std.mem.eql(u8, s, "F22")) return Code.F22;
        if (std.mem.eql(u8, s, "F23")) return Code.F23;
        if (std.mem.eql(u8, s, "F24")) return Code.F24;
        if (std.mem.eql(u8, s, "F25")) return Code.F25;
        if (std.mem.eql(u8, s, "F26")) return Code.F26;
        if (std.mem.eql(u8, s, "F27")) return Code.F27;
        if (std.mem.eql(u8, s, "F28")) return Code.F28;
        if (std.mem.eql(u8, s, "F29")) return Code.F29;
        if (std.mem.eql(u8, s, "F30")) return Code.F30;
        if (std.mem.eql(u8, s, "F31")) return Code.F31;
        if (std.mem.eql(u8, s, "F32")) return Code.F32;
        if (std.mem.eql(u8, s, "F33")) return Code.F33;
        if (std.mem.eql(u8, s, "F34")) return Code.F34;
        if (std.mem.eql(u8, s, "F35")) return Code.F35;
        if (std.mem.eql(u8, s, "BrightnessDown")) return Code.BrightnessDown;
        if (std.mem.eql(u8, s, "BrightnessUp")) return Code.BrightnessUp;
        if (std.mem.eql(u8, s, "DisplayToggleIntExt")) return Code.DisplayToggleIntExt;
        if (std.mem.eql(u8, s, "KeyboardLayoutSelect")) return Code.KeyboardLayoutSelect;
        if (std.mem.eql(u8, s, "LaunchAssistant")) return Code.LaunchAssistant;
        if (std.mem.eql(u8, s, "LaunchControlPanel")) return Code.LaunchControlPanel;
        if (std.mem.eql(u8, s, "LaunchScreenSaver")) return Code.LaunchScreenSaver;
        if (std.mem.eql(u8, s, "MailForward")) return Code.MailForward;
        if (std.mem.eql(u8, s, "MailReply")) return Code.MailReply;
        if (std.mem.eql(u8, s, "MailSend")) return Code.MailSend;
        if (std.mem.eql(u8, s, "MediaFastForward")) return Code.MediaFastForward;
        if (std.mem.eql(u8, s, "MediaPause")) return Code.MediaPause;
        if (std.mem.eql(u8, s, "MediaPlay")) return Code.MediaPlay;
        if (std.mem.eql(u8, s, "MediaRecord")) return Code.MediaRecord;
        if (std.mem.eql(u8, s, "MediaRewind")) return Code.MediaRewind;
        if (std.mem.eql(u8, s, "MicrophoneMuteToggle")) return Code.MicrophoneMuteToggle;
        if (std.mem.eql(u8, s, "PrivacyScreenToggle")) return Code.PrivacyScreenToggle;
        if (std.mem.eql(u8, s, "KeyboardBacklightToggle")) return Code.KeyboardBacklightToggle;
        if (std.mem.eql(u8, s, "SelectTask")) return Code.SelectTask;
        if (std.mem.eql(u8, s, "ShowAllWindows")) return Code.ShowAllWindows;
        if (std.mem.eql(u8, s, "ZoomToggle")) return Code.ZoomToggle;
        return null;
    }

    /// Return `true` if this is a numpad physical key.
    pub fn isNumpad(): bool {
        return std.mem.startsWith(u8, _.toStr(), "Numpad");
    }

    /// Return `true` if this is a function key (F1..F35).
    pub fn isFunctionKey(): bool {
        const label = _.toStr();
        return label.len >= 2 && label[0] == 'F' && label[1] >= '0' && label[1] <= '9';
    }
}
