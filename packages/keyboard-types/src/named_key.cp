// keyboard-types/src/named_key.cp — Complete W3C UI Events NamedKey enum.
// 1:1 port of crates.io/keyboard-types@0.8.3/src/named_key.rs.

const std = @import("std");

/// Named (non-printable) logical key values (W3C UI Events KeyboardEvent `key`).
pub enum NamedKey: u16 {
    Unidentified = 0,
    Alt = 1,
    AltGraph = 2,
    CapsLock = 3,
    Control = 4,
    Fn = 5,
    FnLock = 6,
    Meta = 7,
    NumLock = 8,
    ScrollLock = 9,
    Shift = 10,
    Symbol = 11,
    SymbolLock = 12,
    Hyper = 13,
    Super = 14,
    Enter = 15,
    Tab = 16,
    ArrowDown = 17,
    ArrowLeft = 18,
    ArrowRight = 19,
    ArrowUp = 20,
    End = 21,
    Home = 22,
    PageDown = 23,
    PageUp = 24,
    Backspace = 25,
    Clear = 26,
    Copy = 27,
    CrSel = 28,
    Cut = 29,
    Delete = 30,
    EraseEof = 31,
    ExSel = 32,
    Insert = 33,
    Paste = 34,
    Redo = 35,
    Undo = 36,
    Accept = 37,
    Again = 38,
    Attn = 39,
    Cancel = 40,
    ContextMenu = 41,
    Escape = 42,
    Execute = 43,
    Find = 44,
    Help = 45,
    Pause = 46,
    Play = 47,
    Props = 48,
    Select = 49,
    ZoomIn = 50,
    ZoomOut = 51,
    BrightnessDown = 52,
    BrightnessUp = 53,
    Eject = 54,
    LogOff = 55,
    Power = 56,
    PowerOff = 57,
    PrintScreen = 58,
    Hibernate = 59,
    Standby = 60,
    WakeUp = 61,
    AllCandidates = 62,
    Alphanumeric = 63,
    CodeInput = 64,
    Compose = 65,
    Convert = 66,
    Dead = 67,
    FinalMode = 68,
    GroupFirst = 69,
    GroupLast = 70,
    GroupNext = 71,
    GroupPrevious = 72,
    ModeChange = 73,
    NextCandidate = 74,
    NonConvert = 75,
    PreviousCandidate = 76,
    Process = 77,
    SingleCandidate = 78,
    HangulMode = 79,
    HanjaMode = 80,
    JunjaMode = 81,
    Eisu = 82,
    Hankaku = 83,
    Hiragana = 84,
    HiraganaKatakana = 85,
    KanaMode = 86,
    KanjiMode = 87,
    Katakana = 88,
    Romaji = 89,
    Zenkaku = 90,
    ZenkakuHankaku = 91,
    Soft1 = 92,
    Soft2 = 93,
    Soft3 = 94,
    Soft4 = 95,
    ChannelDown = 96,
    ChannelUp = 97,
    Close = 98,
    MailForward = 99,
    MailReply = 100,
    MailSend = 101,
    MediaClose = 102,
    MediaFastForward = 103,
    MediaPause = 104,
    MediaPlay = 105,
    MediaPlayPause = 106,
    MediaRecord = 107,
    MediaRewind = 108,
    MediaStop = 109,
    MediaTrackNext = 110,
    MediaTrackPrevious = 111,
    New = 112,
    Open = 113,
    Print = 114,
    Save = 115,
    SpellCheck = 116,
    Key11 = 117,
    Key12 = 118,
    AudioBalanceLeft = 119,
    AudioBalanceRight = 120,
    AudioBassBoostDown = 121,
    AudioBassBoostToggle = 122,
    AudioBassBoostUp = 123,
    AudioFaderFront = 124,
    AudioFaderRear = 125,
    AudioSurroundModeNext = 126,
    AudioTrebleDown = 127,
    AudioTrebleUp = 128,
    AudioVolumeDown = 129,
    AudioVolumeUp = 130,
    AudioVolumeMute = 131,
    MicrophoneToggle = 132,
    MicrophoneVolumeDown = 133,
    MicrophoneVolumeUp = 134,
    MicrophoneVolumeMute = 135,
    SpeechCorrectionList = 136,
    SpeechInputToggle = 137,
    LaunchApplication1 = 138,
    LaunchApplication2 = 139,
    LaunchCalendar = 140,
    LaunchContacts = 141,
    LaunchMail = 142,
    LaunchMediaPlayer = 143,
    LaunchMusicPlayer = 144,
    LaunchPhone = 145,
    LaunchScreenSaver = 146,
    LaunchSpreadsheet = 147,
    LaunchWebBrowser = 148,
    LaunchWebCam = 149,
    LaunchWordProcessor = 150,
    BrowserBack = 151,
    BrowserFavorites = 152,
    BrowserForward = 153,
    BrowserHome = 154,
    BrowserRefresh = 155,
    BrowserSearch = 156,
    BrowserStop = 157,
    AppSwitch = 158,
    Call = 159,
    Camera = 160,
    CameraFocus = 161,
    EndCall = 162,
    GoBack = 163,
    GoHome = 164,
    HeadsetHook = 165,
    LastNumberRedial = 166,
    Notification = 167,
    MannerMode = 168,
    VoiceDial = 169,
    TV = 170,
    TV3DMode = 171,
    TVAntennaCable = 172,
    TVAudioDescription = 173,
    TVAudioDescriptionMixDown = 174,
    TVAudioDescriptionMixUp = 175,
    TVContentsMenu = 176,
    TVDataService = 177,
    TVInput = 178,
    TVInputComponent1 = 179,
    TVInputComponent2 = 180,
    TVInputComposite1 = 181,
    TVInputComposite2 = 182,
    TVInputHDMI1 = 183,
    TVInputHDMI2 = 184,
    TVInputHDMI3 = 185,
    TVInputHDMI4 = 186,
    TVInputVGA1 = 187,
    TVMediaContext = 188,
    TVNetwork = 189,
    TVNumberEntry = 190,
    TVPower = 191,
    TVRadioService = 192,
    TVSatellite = 193,
    TVSatelliteBS = 194,
    TVSatelliteCS = 195,
    TVSatelliteToggle = 196,
    TVTerrestrialAnalog = 197,
    TVTerrestrialDigital = 198,
    TVTimer = 199,
    AVRInput = 200,
    AVRPower = 201,
    ColorF0Red = 202,
    ColorF1Green = 203,
    ColorF2Yellow = 204,
    ColorF3Blue = 205,
    ColorF4Grey = 206,
    ColorF5Brown = 207,
    ClosedCaptionToggle = 208,
    Dimmer = 209,
    DisplaySwap = 210,
    DVR = 211,
    Exit = 212,
    FavoriteClear0 = 213,
    FavoriteClear1 = 214,
    FavoriteClear2 = 215,
    FavoriteClear3 = 216,
    FavoriteRecall0 = 217,
    FavoriteRecall1 = 218,
    FavoriteRecall2 = 219,
    FavoriteRecall3 = 220,
    FavoriteStore0 = 221,
    FavoriteStore1 = 222,
    FavoriteStore2 = 223,
    FavoriteStore3 = 224,
    Guide = 225,
    GuideNextDay = 226,
    GuidePreviousDay = 227,
    Info = 228,
    InstantReplay = 229,
    Link = 230,
    ListProgram = 231,
    LiveContent = 232,
    Lock = 233,
    MediaApps = 234,
    MediaAudioTrack = 235,
    MediaLast = 236,
    MediaSkipBackward = 237,
    MediaSkipForward = 238,
    MediaStepBackward = 239,
    MediaStepForward = 240,
    MediaTopMenu = 241,
    NavigateIn = 242,
    NavigateNext = 243,
    NavigateOut = 244,
    NavigatePrevious = 245,
    NextFavoriteChannel = 246,
    NextUserProfile = 247,
    OnDemand = 248,
    Pairing = 249,
    PinPDown = 250,
    PinPMove = 251,
    PinPToggle = 252,
    PinPUp = 253,
    PlaySpeedDown = 254,
    PlaySpeedReset = 255,
    PlaySpeedUp = 256,
    RandomToggle = 257,
    RcLowBattery = 258,
    RecordSpeedNext = 259,
    RfBypass = 260,
    ScanChannelsToggle = 261,
    ScreenModeNext = 262,
    Settings = 263,
    SplitScreenToggle = 264,
    STBInput = 265,
    STBPower = 266,
    Subtitle = 267,
    Teletext = 268,
    VideoModeNext = 269,
    Wink = 270,
    ZoomToggle = 271,
    F1 = 272,
    F2 = 273,
    F3 = 274,
    F4 = 275,
    F5 = 276,
    F6 = 277,
    F7 = 278,
    F8 = 279,
    F9 = 280,
    F10 = 281,
    F11 = 282,
    F12 = 283,
    F13 = 284,
    F14 = 285,
    F15 = 286,
    F16 = 287,
    F17 = 288,
    F18 = 289,
    F19 = 290,
    F20 = 291,
    F21 = 292,
    F22 = 293,
    F23 = 294,
    F24 = 295,
    F25 = 296,
    F26 = 297,
    F27 = 298,
    F28 = 299,
    F29 = 300,
    F30 = 301,
    F31 = 302,
    F32 = 303,
    F33 = 304,
    F34 = 305,
    F35 = 306,

    /// Return the default unidentified named key.
    pub static fn default(): NamedKey { return NamedKey.Unidentified; }

    /// Return the W3C UI Events `key` string representation.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Unidentified => "Unidentified",
            .Alt => "Alt",
            .AltGraph => "AltGraph",
            .CapsLock => "CapsLock",
            .Control => "Control",
            .Fn => "Fn",
            .FnLock => "FnLock",
            .Meta => "Meta",
            .NumLock => "NumLock",
            .ScrollLock => "ScrollLock",
            .Shift => "Shift",
            .Symbol => "Symbol",
            .SymbolLock => "SymbolLock",
            .Hyper => "Hyper",
            .Super => "Super",
            .Enter => "Enter",
            .Tab => "Tab",
            .ArrowDown => "ArrowDown",
            .ArrowLeft => "ArrowLeft",
            .ArrowRight => "ArrowRight",
            .ArrowUp => "ArrowUp",
            .End => "End",
            .Home => "Home",
            .PageDown => "PageDown",
            .PageUp => "PageUp",
            .Backspace => "Backspace",
            .Clear => "Clear",
            .Copy => "Copy",
            .CrSel => "CrSel",
            .Cut => "Cut",
            .Delete => "Delete",
            .EraseEof => "EraseEof",
            .ExSel => "ExSel",
            .Insert => "Insert",
            .Paste => "Paste",
            .Redo => "Redo",
            .Undo => "Undo",
            .Accept => "Accept",
            .Again => "Again",
            .Attn => "Attn",
            .Cancel => "Cancel",
            .ContextMenu => "ContextMenu",
            .Escape => "Escape",
            .Execute => "Execute",
            .Find => "Find",
            .Help => "Help",
            .Pause => "Pause",
            .Play => "Play",
            .Props => "Props",
            .Select => "Select",
            .ZoomIn => "ZoomIn",
            .ZoomOut => "ZoomOut",
            .BrightnessDown => "BrightnessDown",
            .BrightnessUp => "BrightnessUp",
            .Eject => "Eject",
            .LogOff => "LogOff",
            .Power => "Power",
            .PowerOff => "PowerOff",
            .PrintScreen => "PrintScreen",
            .Hibernate => "Hibernate",
            .Standby => "Standby",
            .WakeUp => "WakeUp",
            .AllCandidates => "AllCandidates",
            .Alphanumeric => "Alphanumeric",
            .CodeInput => "CodeInput",
            .Compose => "Compose",
            .Convert => "Convert",
            .Dead => "Dead",
            .FinalMode => "FinalMode",
            .GroupFirst => "GroupFirst",
            .GroupLast => "GroupLast",
            .GroupNext => "GroupNext",
            .GroupPrevious => "GroupPrevious",
            .ModeChange => "ModeChange",
            .NextCandidate => "NextCandidate",
            .NonConvert => "NonConvert",
            .PreviousCandidate => "PreviousCandidate",
            .Process => "Process",
            .SingleCandidate => "SingleCandidate",
            .HangulMode => "HangulMode",
            .HanjaMode => "HanjaMode",
            .JunjaMode => "JunjaMode",
            .Eisu => "Eisu",
            .Hankaku => "Hankaku",
            .Hiragana => "Hiragana",
            .HiraganaKatakana => "HiraganaKatakana",
            .KanaMode => "KanaMode",
            .KanjiMode => "KanjiMode",
            .Katakana => "Katakana",
            .Romaji => "Romaji",
            .Zenkaku => "Zenkaku",
            .ZenkakuHankaku => "ZenkakuHankaku",
            .Soft1 => "Soft1",
            .Soft2 => "Soft2",
            .Soft3 => "Soft3",
            .Soft4 => "Soft4",
            .ChannelDown => "ChannelDown",
            .ChannelUp => "ChannelUp",
            .Close => "Close",
            .MailForward => "MailForward",
            .MailReply => "MailReply",
            .MailSend => "MailSend",
            .MediaClose => "MediaClose",
            .MediaFastForward => "MediaFastForward",
            .MediaPause => "MediaPause",
            .MediaPlay => "MediaPlay",
            .MediaPlayPause => "MediaPlayPause",
            .MediaRecord => "MediaRecord",
            .MediaRewind => "MediaRewind",
            .MediaStop => "MediaStop",
            .MediaTrackNext => "MediaTrackNext",
            .MediaTrackPrevious => "MediaTrackPrevious",
            .New => "New",
            .Open => "Open",
            .Print => "Print",
            .Save => "Save",
            .SpellCheck => "SpellCheck",
            .Key11 => "Key11",
            .Key12 => "Key12",
            .AudioBalanceLeft => "AudioBalanceLeft",
            .AudioBalanceRight => "AudioBalanceRight",
            .AudioBassBoostDown => "AudioBassBoostDown",
            .AudioBassBoostToggle => "AudioBassBoostToggle",
            .AudioBassBoostUp => "AudioBassBoostUp",
            .AudioFaderFront => "AudioFaderFront",
            .AudioFaderRear => "AudioFaderRear",
            .AudioSurroundModeNext => "AudioSurroundModeNext",
            .AudioTrebleDown => "AudioTrebleDown",
            .AudioTrebleUp => "AudioTrebleUp",
            .AudioVolumeDown => "AudioVolumeDown",
            .AudioVolumeUp => "AudioVolumeUp",
            .AudioVolumeMute => "AudioVolumeMute",
            .MicrophoneToggle => "MicrophoneToggle",
            .MicrophoneVolumeDown => "MicrophoneVolumeDown",
            .MicrophoneVolumeUp => "MicrophoneVolumeUp",
            .MicrophoneVolumeMute => "MicrophoneVolumeMute",
            .SpeechCorrectionList => "SpeechCorrectionList",
            .SpeechInputToggle => "SpeechInputToggle",
            .LaunchApplication1 => "LaunchApplication1",
            .LaunchApplication2 => "LaunchApplication2",
            .LaunchCalendar => "LaunchCalendar",
            .LaunchContacts => "LaunchContacts",
            .LaunchMail => "LaunchMail",
            .LaunchMediaPlayer => "LaunchMediaPlayer",
            .LaunchMusicPlayer => "LaunchMusicPlayer",
            .LaunchPhone => "LaunchPhone",
            .LaunchScreenSaver => "LaunchScreenSaver",
            .LaunchSpreadsheet => "LaunchSpreadsheet",
            .LaunchWebBrowser => "LaunchWebBrowser",
            .LaunchWebCam => "LaunchWebCam",
            .LaunchWordProcessor => "LaunchWordProcessor",
            .BrowserBack => "BrowserBack",
            .BrowserFavorites => "BrowserFavorites",
            .BrowserForward => "BrowserForward",
            .BrowserHome => "BrowserHome",
            .BrowserRefresh => "BrowserRefresh",
            .BrowserSearch => "BrowserSearch",
            .BrowserStop => "BrowserStop",
            .AppSwitch => "AppSwitch",
            .Call => "Call",
            .Camera => "Camera",
            .CameraFocus => "CameraFocus",
            .EndCall => "EndCall",
            .GoBack => "GoBack",
            .GoHome => "GoHome",
            .HeadsetHook => "HeadsetHook",
            .LastNumberRedial => "LastNumberRedial",
            .Notification => "Notification",
            .MannerMode => "MannerMode",
            .VoiceDial => "VoiceDial",
            .TV => "TV",
            .TV3DMode => "TV3DMode",
            .TVAntennaCable => "TVAntennaCable",
            .TVAudioDescription => "TVAudioDescription",
            .TVAudioDescriptionMixDown => "TVAudioDescriptionMixDown",
            .TVAudioDescriptionMixUp => "TVAudioDescriptionMixUp",
            .TVContentsMenu => "TVContentsMenu",
            .TVDataService => "TVDataService",
            .TVInput => "TVInput",
            .TVInputComponent1 => "TVInputComponent1",
            .TVInputComponent2 => "TVInputComponent2",
            .TVInputComposite1 => "TVInputComposite1",
            .TVInputComposite2 => "TVInputComposite2",
            .TVInputHDMI1 => "TVInputHDMI1",
            .TVInputHDMI2 => "TVInputHDMI2",
            .TVInputHDMI3 => "TVInputHDMI3",
            .TVInputHDMI4 => "TVInputHDMI4",
            .TVInputVGA1 => "TVInputVGA1",
            .TVMediaContext => "TVMediaContext",
            .TVNetwork => "TVNetwork",
            .TVNumberEntry => "TVNumberEntry",
            .TVPower => "TVPower",
            .TVRadioService => "TVRadioService",
            .TVSatellite => "TVSatellite",
            .TVSatelliteBS => "TVSatelliteBS",
            .TVSatelliteCS => "TVSatelliteCS",
            .TVSatelliteToggle => "TVSatelliteToggle",
            .TVTerrestrialAnalog => "TVTerrestrialAnalog",
            .TVTerrestrialDigital => "TVTerrestrialDigital",
            .TVTimer => "TVTimer",
            .AVRInput => "AVRInput",
            .AVRPower => "AVRPower",
            .ColorF0Red => "ColorF0Red",
            .ColorF1Green => "ColorF1Green",
            .ColorF2Yellow => "ColorF2Yellow",
            .ColorF3Blue => "ColorF3Blue",
            .ColorF4Grey => "ColorF4Grey",
            .ColorF5Brown => "ColorF5Brown",
            .ClosedCaptionToggle => "ClosedCaptionToggle",
            .Dimmer => "Dimmer",
            .DisplaySwap => "DisplaySwap",
            .DVR => "DVR",
            .Exit => "Exit",
            .FavoriteClear0 => "FavoriteClear0",
            .FavoriteClear1 => "FavoriteClear1",
            .FavoriteClear2 => "FavoriteClear2",
            .FavoriteClear3 => "FavoriteClear3",
            .FavoriteRecall0 => "FavoriteRecall0",
            .FavoriteRecall1 => "FavoriteRecall1",
            .FavoriteRecall2 => "FavoriteRecall2",
            .FavoriteRecall3 => "FavoriteRecall3",
            .FavoriteStore0 => "FavoriteStore0",
            .FavoriteStore1 => "FavoriteStore1",
            .FavoriteStore2 => "FavoriteStore2",
            .FavoriteStore3 => "FavoriteStore3",
            .Guide => "Guide",
            .GuideNextDay => "GuideNextDay",
            .GuidePreviousDay => "GuidePreviousDay",
            .Info => "Info",
            .InstantReplay => "InstantReplay",
            .Link => "Link",
            .ListProgram => "ListProgram",
            .LiveContent => "LiveContent",
            .Lock => "Lock",
            .MediaApps => "MediaApps",
            .MediaAudioTrack => "MediaAudioTrack",
            .MediaLast => "MediaLast",
            .MediaSkipBackward => "MediaSkipBackward",
            .MediaSkipForward => "MediaSkipForward",
            .MediaStepBackward => "MediaStepBackward",
            .MediaStepForward => "MediaStepForward",
            .MediaTopMenu => "MediaTopMenu",
            .NavigateIn => "NavigateIn",
            .NavigateNext => "NavigateNext",
            .NavigateOut => "NavigateOut",
            .NavigatePrevious => "NavigatePrevious",
            .NextFavoriteChannel => "NextFavoriteChannel",
            .NextUserProfile => "NextUserProfile",
            .OnDemand => "OnDemand",
            .Pairing => "Pairing",
            .PinPDown => "PinPDown",
            .PinPMove => "PinPMove",
            .PinPToggle => "PinPToggle",
            .PinPUp => "PinPUp",
            .PlaySpeedDown => "PlaySpeedDown",
            .PlaySpeedReset => "PlaySpeedReset",
            .PlaySpeedUp => "PlaySpeedUp",
            .RandomToggle => "RandomToggle",
            .RcLowBattery => "RcLowBattery",
            .RecordSpeedNext => "RecordSpeedNext",
            .RfBypass => "RfBypass",
            .ScanChannelsToggle => "ScanChannelsToggle",
            .ScreenModeNext => "ScreenModeNext",
            .Settings => "Settings",
            .SplitScreenToggle => "SplitScreenToggle",
            .STBInput => "STBInput",
            .STBPower => "STBPower",
            .Subtitle => "Subtitle",
            .Teletext => "Teletext",
            .VideoModeNext => "VideoModeNext",
            .Wink => "Wink",
            .ZoomToggle => "ZoomToggle",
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
        };
    }

    /// Parse a W3C UI Events `key` string into a `NamedKey` variant.
    pub static fn fromStr(s: []const u8): NamedKey? {
        if (std.mem.eql(u8, s, "Unidentified")) return NamedKey.Unidentified;
        if (std.mem.eql(u8, s, "Alt")) return NamedKey.Alt;
        if (std.mem.eql(u8, s, "AltGraph")) return NamedKey.AltGraph;
        if (std.mem.eql(u8, s, "CapsLock")) return NamedKey.CapsLock;
        if (std.mem.eql(u8, s, "Control")) return NamedKey.Control;
        if (std.mem.eql(u8, s, "Fn")) return NamedKey.Fn;
        if (std.mem.eql(u8, s, "FnLock")) return NamedKey.FnLock;
        if (std.mem.eql(u8, s, "Meta")) return NamedKey.Meta;
        if (std.mem.eql(u8, s, "NumLock")) return NamedKey.NumLock;
        if (std.mem.eql(u8, s, "ScrollLock")) return NamedKey.ScrollLock;
        if (std.mem.eql(u8, s, "Shift")) return NamedKey.Shift;
        if (std.mem.eql(u8, s, "Symbol")) return NamedKey.Symbol;
        if (std.mem.eql(u8, s, "SymbolLock")) return NamedKey.SymbolLock;
        if (std.mem.eql(u8, s, "Hyper")) return NamedKey.Hyper;
        if (std.mem.eql(u8, s, "Super")) return NamedKey.Super;
        if (std.mem.eql(u8, s, "Enter")) return NamedKey.Enter;
        if (std.mem.eql(u8, s, "Tab")) return NamedKey.Tab;
        if (std.mem.eql(u8, s, "ArrowDown")) return NamedKey.ArrowDown;
        if (std.mem.eql(u8, s, "ArrowLeft")) return NamedKey.ArrowLeft;
        if (std.mem.eql(u8, s, "ArrowRight")) return NamedKey.ArrowRight;
        if (std.mem.eql(u8, s, "ArrowUp")) return NamedKey.ArrowUp;
        if (std.mem.eql(u8, s, "End")) return NamedKey.End;
        if (std.mem.eql(u8, s, "Home")) return NamedKey.Home;
        if (std.mem.eql(u8, s, "PageDown")) return NamedKey.PageDown;
        if (std.mem.eql(u8, s, "PageUp")) return NamedKey.PageUp;
        if (std.mem.eql(u8, s, "Backspace")) return NamedKey.Backspace;
        if (std.mem.eql(u8, s, "Clear")) return NamedKey.Clear;
        if (std.mem.eql(u8, s, "Copy")) return NamedKey.Copy;
        if (std.mem.eql(u8, s, "CrSel")) return NamedKey.CrSel;
        if (std.mem.eql(u8, s, "Cut")) return NamedKey.Cut;
        if (std.mem.eql(u8, s, "Delete")) return NamedKey.Delete;
        if (std.mem.eql(u8, s, "EraseEof")) return NamedKey.EraseEof;
        if (std.mem.eql(u8, s, "ExSel")) return NamedKey.ExSel;
        if (std.mem.eql(u8, s, "Insert")) return NamedKey.Insert;
        if (std.mem.eql(u8, s, "Paste")) return NamedKey.Paste;
        if (std.mem.eql(u8, s, "Redo")) return NamedKey.Redo;
        if (std.mem.eql(u8, s, "Undo")) return NamedKey.Undo;
        if (std.mem.eql(u8, s, "Accept")) return NamedKey.Accept;
        if (std.mem.eql(u8, s, "Again")) return NamedKey.Again;
        if (std.mem.eql(u8, s, "Attn")) return NamedKey.Attn;
        if (std.mem.eql(u8, s, "Cancel")) return NamedKey.Cancel;
        if (std.mem.eql(u8, s, "ContextMenu")) return NamedKey.ContextMenu;
        if (std.mem.eql(u8, s, "Escape")) return NamedKey.Escape;
        if (std.mem.eql(u8, s, "Execute")) return NamedKey.Execute;
        if (std.mem.eql(u8, s, "Find")) return NamedKey.Find;
        if (std.mem.eql(u8, s, "Help")) return NamedKey.Help;
        if (std.mem.eql(u8, s, "Pause")) return NamedKey.Pause;
        if (std.mem.eql(u8, s, "Play")) return NamedKey.Play;
        if (std.mem.eql(u8, s, "Props")) return NamedKey.Props;
        if (std.mem.eql(u8, s, "Select")) return NamedKey.Select;
        if (std.mem.eql(u8, s, "ZoomIn")) return NamedKey.ZoomIn;
        if (std.mem.eql(u8, s, "ZoomOut")) return NamedKey.ZoomOut;
        if (std.mem.eql(u8, s, "BrightnessDown")) return NamedKey.BrightnessDown;
        if (std.mem.eql(u8, s, "BrightnessUp")) return NamedKey.BrightnessUp;
        if (std.mem.eql(u8, s, "Eject")) return NamedKey.Eject;
        if (std.mem.eql(u8, s, "LogOff")) return NamedKey.LogOff;
        if (std.mem.eql(u8, s, "Power")) return NamedKey.Power;
        if (std.mem.eql(u8, s, "PowerOff")) return NamedKey.PowerOff;
        if (std.mem.eql(u8, s, "PrintScreen")) return NamedKey.PrintScreen;
        if (std.mem.eql(u8, s, "Hibernate")) return NamedKey.Hibernate;
        if (std.mem.eql(u8, s, "Standby")) return NamedKey.Standby;
        if (std.mem.eql(u8, s, "WakeUp")) return NamedKey.WakeUp;
        if (std.mem.eql(u8, s, "AllCandidates")) return NamedKey.AllCandidates;
        if (std.mem.eql(u8, s, "Alphanumeric")) return NamedKey.Alphanumeric;
        if (std.mem.eql(u8, s, "CodeInput")) return NamedKey.CodeInput;
        if (std.mem.eql(u8, s, "Compose")) return NamedKey.Compose;
        if (std.mem.eql(u8, s, "Convert")) return NamedKey.Convert;
        if (std.mem.eql(u8, s, "Dead")) return NamedKey.Dead;
        if (std.mem.eql(u8, s, "FinalMode")) return NamedKey.FinalMode;
        if (std.mem.eql(u8, s, "GroupFirst")) return NamedKey.GroupFirst;
        if (std.mem.eql(u8, s, "GroupLast")) return NamedKey.GroupLast;
        if (std.mem.eql(u8, s, "GroupNext")) return NamedKey.GroupNext;
        if (std.mem.eql(u8, s, "GroupPrevious")) return NamedKey.GroupPrevious;
        if (std.mem.eql(u8, s, "ModeChange")) return NamedKey.ModeChange;
        if (std.mem.eql(u8, s, "NextCandidate")) return NamedKey.NextCandidate;
        if (std.mem.eql(u8, s, "NonConvert")) return NamedKey.NonConvert;
        if (std.mem.eql(u8, s, "PreviousCandidate")) return NamedKey.PreviousCandidate;
        if (std.mem.eql(u8, s, "Process")) return NamedKey.Process;
        if (std.mem.eql(u8, s, "SingleCandidate")) return NamedKey.SingleCandidate;
        if (std.mem.eql(u8, s, "HangulMode")) return NamedKey.HangulMode;
        if (std.mem.eql(u8, s, "HanjaMode")) return NamedKey.HanjaMode;
        if (std.mem.eql(u8, s, "JunjaMode")) return NamedKey.JunjaMode;
        if (std.mem.eql(u8, s, "Eisu")) return NamedKey.Eisu;
        if (std.mem.eql(u8, s, "Hankaku")) return NamedKey.Hankaku;
        if (std.mem.eql(u8, s, "Hiragana")) return NamedKey.Hiragana;
        if (std.mem.eql(u8, s, "HiraganaKatakana")) return NamedKey.HiraganaKatakana;
        if (std.mem.eql(u8, s, "KanaMode")) return NamedKey.KanaMode;
        if (std.mem.eql(u8, s, "KanjiMode")) return NamedKey.KanjiMode;
        if (std.mem.eql(u8, s, "Katakana")) return NamedKey.Katakana;
        if (std.mem.eql(u8, s, "Romaji")) return NamedKey.Romaji;
        if (std.mem.eql(u8, s, "Zenkaku")) return NamedKey.Zenkaku;
        if (std.mem.eql(u8, s, "ZenkakuHankaku")) return NamedKey.ZenkakuHankaku;
        if (std.mem.eql(u8, s, "Soft1")) return NamedKey.Soft1;
        if (std.mem.eql(u8, s, "Soft2")) return NamedKey.Soft2;
        if (std.mem.eql(u8, s, "Soft3")) return NamedKey.Soft3;
        if (std.mem.eql(u8, s, "Soft4")) return NamedKey.Soft4;
        if (std.mem.eql(u8, s, "ChannelDown")) return NamedKey.ChannelDown;
        if (std.mem.eql(u8, s, "ChannelUp")) return NamedKey.ChannelUp;
        if (std.mem.eql(u8, s, "Close")) return NamedKey.Close;
        if (std.mem.eql(u8, s, "MailForward")) return NamedKey.MailForward;
        if (std.mem.eql(u8, s, "MailReply")) return NamedKey.MailReply;
        if (std.mem.eql(u8, s, "MailSend")) return NamedKey.MailSend;
        if (std.mem.eql(u8, s, "MediaClose")) return NamedKey.MediaClose;
        if (std.mem.eql(u8, s, "MediaFastForward")) return NamedKey.MediaFastForward;
        if (std.mem.eql(u8, s, "MediaPause")) return NamedKey.MediaPause;
        if (std.mem.eql(u8, s, "MediaPlay")) return NamedKey.MediaPlay;
        if (std.mem.eql(u8, s, "MediaPlayPause")) return NamedKey.MediaPlayPause;
        if (std.mem.eql(u8, s, "MediaRecord")) return NamedKey.MediaRecord;
        if (std.mem.eql(u8, s, "MediaRewind")) return NamedKey.MediaRewind;
        if (std.mem.eql(u8, s, "MediaStop")) return NamedKey.MediaStop;
        if (std.mem.eql(u8, s, "MediaTrackNext")) return NamedKey.MediaTrackNext;
        if (std.mem.eql(u8, s, "MediaTrackPrevious")) return NamedKey.MediaTrackPrevious;
        if (std.mem.eql(u8, s, "New")) return NamedKey.New;
        if (std.mem.eql(u8, s, "Open")) return NamedKey.Open;
        if (std.mem.eql(u8, s, "Print")) return NamedKey.Print;
        if (std.mem.eql(u8, s, "Save")) return NamedKey.Save;
        if (std.mem.eql(u8, s, "SpellCheck")) return NamedKey.SpellCheck;
        if (std.mem.eql(u8, s, "Key11")) return NamedKey.Key11;
        if (std.mem.eql(u8, s, "Key12")) return NamedKey.Key12;
        if (std.mem.eql(u8, s, "AudioBalanceLeft")) return NamedKey.AudioBalanceLeft;
        if (std.mem.eql(u8, s, "AudioBalanceRight")) return NamedKey.AudioBalanceRight;
        if (std.mem.eql(u8, s, "AudioBassBoostDown")) return NamedKey.AudioBassBoostDown;
        if (std.mem.eql(u8, s, "AudioBassBoostToggle")) return NamedKey.AudioBassBoostToggle;
        if (std.mem.eql(u8, s, "AudioBassBoostUp")) return NamedKey.AudioBassBoostUp;
        if (std.mem.eql(u8, s, "AudioFaderFront")) return NamedKey.AudioFaderFront;
        if (std.mem.eql(u8, s, "AudioFaderRear")) return NamedKey.AudioFaderRear;
        if (std.mem.eql(u8, s, "AudioSurroundModeNext")) return NamedKey.AudioSurroundModeNext;
        if (std.mem.eql(u8, s, "AudioTrebleDown")) return NamedKey.AudioTrebleDown;
        if (std.mem.eql(u8, s, "AudioTrebleUp")) return NamedKey.AudioTrebleUp;
        if (std.mem.eql(u8, s, "AudioVolumeDown")) return NamedKey.AudioVolumeDown;
        if (std.mem.eql(u8, s, "AudioVolumeUp")) return NamedKey.AudioVolumeUp;
        if (std.mem.eql(u8, s, "AudioVolumeMute")) return NamedKey.AudioVolumeMute;
        if (std.mem.eql(u8, s, "MicrophoneToggle")) return NamedKey.MicrophoneToggle;
        if (std.mem.eql(u8, s, "MicrophoneVolumeDown")) return NamedKey.MicrophoneVolumeDown;
        if (std.mem.eql(u8, s, "MicrophoneVolumeUp")) return NamedKey.MicrophoneVolumeUp;
        if (std.mem.eql(u8, s, "MicrophoneVolumeMute")) return NamedKey.MicrophoneVolumeMute;
        if (std.mem.eql(u8, s, "SpeechCorrectionList")) return NamedKey.SpeechCorrectionList;
        if (std.mem.eql(u8, s, "SpeechInputToggle")) return NamedKey.SpeechInputToggle;
        if (std.mem.eql(u8, s, "LaunchApplication1")) return NamedKey.LaunchApplication1;
        if (std.mem.eql(u8, s, "LaunchApplication2")) return NamedKey.LaunchApplication2;
        if (std.mem.eql(u8, s, "LaunchCalendar")) return NamedKey.LaunchCalendar;
        if (std.mem.eql(u8, s, "LaunchContacts")) return NamedKey.LaunchContacts;
        if (std.mem.eql(u8, s, "LaunchMail")) return NamedKey.LaunchMail;
        if (std.mem.eql(u8, s, "LaunchMediaPlayer")) return NamedKey.LaunchMediaPlayer;
        if (std.mem.eql(u8, s, "LaunchMusicPlayer")) return NamedKey.LaunchMusicPlayer;
        if (std.mem.eql(u8, s, "LaunchPhone")) return NamedKey.LaunchPhone;
        if (std.mem.eql(u8, s, "LaunchScreenSaver")) return NamedKey.LaunchScreenSaver;
        if (std.mem.eql(u8, s, "LaunchSpreadsheet")) return NamedKey.LaunchSpreadsheet;
        if (std.mem.eql(u8, s, "LaunchWebBrowser")) return NamedKey.LaunchWebBrowser;
        if (std.mem.eql(u8, s, "LaunchWebCam")) return NamedKey.LaunchWebCam;
        if (std.mem.eql(u8, s, "LaunchWordProcessor")) return NamedKey.LaunchWordProcessor;
        if (std.mem.eql(u8, s, "BrowserBack")) return NamedKey.BrowserBack;
        if (std.mem.eql(u8, s, "BrowserFavorites")) return NamedKey.BrowserFavorites;
        if (std.mem.eql(u8, s, "BrowserForward")) return NamedKey.BrowserForward;
        if (std.mem.eql(u8, s, "BrowserHome")) return NamedKey.BrowserHome;
        if (std.mem.eql(u8, s, "BrowserRefresh")) return NamedKey.BrowserRefresh;
        if (std.mem.eql(u8, s, "BrowserSearch")) return NamedKey.BrowserSearch;
        if (std.mem.eql(u8, s, "BrowserStop")) return NamedKey.BrowserStop;
        if (std.mem.eql(u8, s, "AppSwitch")) return NamedKey.AppSwitch;
        if (std.mem.eql(u8, s, "Call")) return NamedKey.Call;
        if (std.mem.eql(u8, s, "Camera")) return NamedKey.Camera;
        if (std.mem.eql(u8, s, "CameraFocus")) return NamedKey.CameraFocus;
        if (std.mem.eql(u8, s, "EndCall")) return NamedKey.EndCall;
        if (std.mem.eql(u8, s, "GoBack")) return NamedKey.GoBack;
        if (std.mem.eql(u8, s, "GoHome")) return NamedKey.GoHome;
        if (std.mem.eql(u8, s, "HeadsetHook")) return NamedKey.HeadsetHook;
        if (std.mem.eql(u8, s, "LastNumberRedial")) return NamedKey.LastNumberRedial;
        if (std.mem.eql(u8, s, "Notification")) return NamedKey.Notification;
        if (std.mem.eql(u8, s, "MannerMode")) return NamedKey.MannerMode;
        if (std.mem.eql(u8, s, "VoiceDial")) return NamedKey.VoiceDial;
        if (std.mem.eql(u8, s, "TV")) return NamedKey.TV;
        if (std.mem.eql(u8, s, "TV3DMode")) return NamedKey.TV3DMode;
        if (std.mem.eql(u8, s, "TVAntennaCable")) return NamedKey.TVAntennaCable;
        if (std.mem.eql(u8, s, "TVAudioDescription")) return NamedKey.TVAudioDescription;
        if (std.mem.eql(u8, s, "TVAudioDescriptionMixDown")) return NamedKey.TVAudioDescriptionMixDown;
        if (std.mem.eql(u8, s, "TVAudioDescriptionMixUp")) return NamedKey.TVAudioDescriptionMixUp;
        if (std.mem.eql(u8, s, "TVContentsMenu")) return NamedKey.TVContentsMenu;
        if (std.mem.eql(u8, s, "TVDataService")) return NamedKey.TVDataService;
        if (std.mem.eql(u8, s, "TVInput")) return NamedKey.TVInput;
        if (std.mem.eql(u8, s, "TVInputComponent1")) return NamedKey.TVInputComponent1;
        if (std.mem.eql(u8, s, "TVInputComponent2")) return NamedKey.TVInputComponent2;
        if (std.mem.eql(u8, s, "TVInputComposite1")) return NamedKey.TVInputComposite1;
        if (std.mem.eql(u8, s, "TVInputComposite2")) return NamedKey.TVInputComposite2;
        if (std.mem.eql(u8, s, "TVInputHDMI1")) return NamedKey.TVInputHDMI1;
        if (std.mem.eql(u8, s, "TVInputHDMI2")) return NamedKey.TVInputHDMI2;
        if (std.mem.eql(u8, s, "TVInputHDMI3")) return NamedKey.TVInputHDMI3;
        if (std.mem.eql(u8, s, "TVInputHDMI4")) return NamedKey.TVInputHDMI4;
        if (std.mem.eql(u8, s, "TVInputVGA1")) return NamedKey.TVInputVGA1;
        if (std.mem.eql(u8, s, "TVMediaContext")) return NamedKey.TVMediaContext;
        if (std.mem.eql(u8, s, "TVNetwork")) return NamedKey.TVNetwork;
        if (std.mem.eql(u8, s, "TVNumberEntry")) return NamedKey.TVNumberEntry;
        if (std.mem.eql(u8, s, "TVPower")) return NamedKey.TVPower;
        if (std.mem.eql(u8, s, "TVRadioService")) return NamedKey.TVRadioService;
        if (std.mem.eql(u8, s, "TVSatellite")) return NamedKey.TVSatellite;
        if (std.mem.eql(u8, s, "TVSatelliteBS")) return NamedKey.TVSatelliteBS;
        if (std.mem.eql(u8, s, "TVSatelliteCS")) return NamedKey.TVSatelliteCS;
        if (std.mem.eql(u8, s, "TVSatelliteToggle")) return NamedKey.TVSatelliteToggle;
        if (std.mem.eql(u8, s, "TVTerrestrialAnalog")) return NamedKey.TVTerrestrialAnalog;
        if (std.mem.eql(u8, s, "TVTerrestrialDigital")) return NamedKey.TVTerrestrialDigital;
        if (std.mem.eql(u8, s, "TVTimer")) return NamedKey.TVTimer;
        if (std.mem.eql(u8, s, "AVRInput")) return NamedKey.AVRInput;
        if (std.mem.eql(u8, s, "AVRPower")) return NamedKey.AVRPower;
        if (std.mem.eql(u8, s, "ColorF0Red")) return NamedKey.ColorF0Red;
        if (std.mem.eql(u8, s, "ColorF1Green")) return NamedKey.ColorF1Green;
        if (std.mem.eql(u8, s, "ColorF2Yellow")) return NamedKey.ColorF2Yellow;
        if (std.mem.eql(u8, s, "ColorF3Blue")) return NamedKey.ColorF3Blue;
        if (std.mem.eql(u8, s, "ColorF4Grey")) return NamedKey.ColorF4Grey;
        if (std.mem.eql(u8, s, "ColorF5Brown")) return NamedKey.ColorF5Brown;
        if (std.mem.eql(u8, s, "ClosedCaptionToggle")) return NamedKey.ClosedCaptionToggle;
        if (std.mem.eql(u8, s, "Dimmer")) return NamedKey.Dimmer;
        if (std.mem.eql(u8, s, "DisplaySwap")) return NamedKey.DisplaySwap;
        if (std.mem.eql(u8, s, "DVR")) return NamedKey.DVR;
        if (std.mem.eql(u8, s, "Exit")) return NamedKey.Exit;
        if (std.mem.eql(u8, s, "FavoriteClear0")) return NamedKey.FavoriteClear0;
        if (std.mem.eql(u8, s, "FavoriteClear1")) return NamedKey.FavoriteClear1;
        if (std.mem.eql(u8, s, "FavoriteClear2")) return NamedKey.FavoriteClear2;
        if (std.mem.eql(u8, s, "FavoriteClear3")) return NamedKey.FavoriteClear3;
        if (std.mem.eql(u8, s, "FavoriteRecall0")) return NamedKey.FavoriteRecall0;
        if (std.mem.eql(u8, s, "FavoriteRecall1")) return NamedKey.FavoriteRecall1;
        if (std.mem.eql(u8, s, "FavoriteRecall2")) return NamedKey.FavoriteRecall2;
        if (std.mem.eql(u8, s, "FavoriteRecall3")) return NamedKey.FavoriteRecall3;
        if (std.mem.eql(u8, s, "FavoriteStore0")) return NamedKey.FavoriteStore0;
        if (std.mem.eql(u8, s, "FavoriteStore1")) return NamedKey.FavoriteStore1;
        if (std.mem.eql(u8, s, "FavoriteStore2")) return NamedKey.FavoriteStore2;
        if (std.mem.eql(u8, s, "FavoriteStore3")) return NamedKey.FavoriteStore3;
        if (std.mem.eql(u8, s, "Guide")) return NamedKey.Guide;
        if (std.mem.eql(u8, s, "GuideNextDay")) return NamedKey.GuideNextDay;
        if (std.mem.eql(u8, s, "GuidePreviousDay")) return NamedKey.GuidePreviousDay;
        if (std.mem.eql(u8, s, "Info")) return NamedKey.Info;
        if (std.mem.eql(u8, s, "InstantReplay")) return NamedKey.InstantReplay;
        if (std.mem.eql(u8, s, "Link")) return NamedKey.Link;
        if (std.mem.eql(u8, s, "ListProgram")) return NamedKey.ListProgram;
        if (std.mem.eql(u8, s, "LiveContent")) return NamedKey.LiveContent;
        if (std.mem.eql(u8, s, "Lock")) return NamedKey.Lock;
        if (std.mem.eql(u8, s, "MediaApps")) return NamedKey.MediaApps;
        if (std.mem.eql(u8, s, "MediaAudioTrack")) return NamedKey.MediaAudioTrack;
        if (std.mem.eql(u8, s, "MediaLast")) return NamedKey.MediaLast;
        if (std.mem.eql(u8, s, "MediaSkipBackward")) return NamedKey.MediaSkipBackward;
        if (std.mem.eql(u8, s, "MediaSkipForward")) return NamedKey.MediaSkipForward;
        if (std.mem.eql(u8, s, "MediaStepBackward")) return NamedKey.MediaStepBackward;
        if (std.mem.eql(u8, s, "MediaStepForward")) return NamedKey.MediaStepForward;
        if (std.mem.eql(u8, s, "MediaTopMenu")) return NamedKey.MediaTopMenu;
        if (std.mem.eql(u8, s, "NavigateIn")) return NamedKey.NavigateIn;
        if (std.mem.eql(u8, s, "NavigateNext")) return NamedKey.NavigateNext;
        if (std.mem.eql(u8, s, "NavigateOut")) return NamedKey.NavigateOut;
        if (std.mem.eql(u8, s, "NavigatePrevious")) return NamedKey.NavigatePrevious;
        if (std.mem.eql(u8, s, "NextFavoriteChannel")) return NamedKey.NextFavoriteChannel;
        if (std.mem.eql(u8, s, "NextUserProfile")) return NamedKey.NextUserProfile;
        if (std.mem.eql(u8, s, "OnDemand")) return NamedKey.OnDemand;
        if (std.mem.eql(u8, s, "Pairing")) return NamedKey.Pairing;
        if (std.mem.eql(u8, s, "PinPDown")) return NamedKey.PinPDown;
        if (std.mem.eql(u8, s, "PinPMove")) return NamedKey.PinPMove;
        if (std.mem.eql(u8, s, "PinPToggle")) return NamedKey.PinPToggle;
        if (std.mem.eql(u8, s, "PinPUp")) return NamedKey.PinPUp;
        if (std.mem.eql(u8, s, "PlaySpeedDown")) return NamedKey.PlaySpeedDown;
        if (std.mem.eql(u8, s, "PlaySpeedReset")) return NamedKey.PlaySpeedReset;
        if (std.mem.eql(u8, s, "PlaySpeedUp")) return NamedKey.PlaySpeedUp;
        if (std.mem.eql(u8, s, "RandomToggle")) return NamedKey.RandomToggle;
        if (std.mem.eql(u8, s, "RcLowBattery")) return NamedKey.RcLowBattery;
        if (std.mem.eql(u8, s, "RecordSpeedNext")) return NamedKey.RecordSpeedNext;
        if (std.mem.eql(u8, s, "RfBypass")) return NamedKey.RfBypass;
        if (std.mem.eql(u8, s, "ScanChannelsToggle")) return NamedKey.ScanChannelsToggle;
        if (std.mem.eql(u8, s, "ScreenModeNext")) return NamedKey.ScreenModeNext;
        if (std.mem.eql(u8, s, "Settings")) return NamedKey.Settings;
        if (std.mem.eql(u8, s, "SplitScreenToggle")) return NamedKey.SplitScreenToggle;
        if (std.mem.eql(u8, s, "STBInput")) return NamedKey.STBInput;
        if (std.mem.eql(u8, s, "STBPower")) return NamedKey.STBPower;
        if (std.mem.eql(u8, s, "Subtitle")) return NamedKey.Subtitle;
        if (std.mem.eql(u8, s, "Teletext")) return NamedKey.Teletext;
        if (std.mem.eql(u8, s, "VideoModeNext")) return NamedKey.VideoModeNext;
        if (std.mem.eql(u8, s, "Wink")) return NamedKey.Wink;
        if (std.mem.eql(u8, s, "ZoomToggle")) return NamedKey.ZoomToggle;
        if (std.mem.eql(u8, s, "F1")) return NamedKey.F1;
        if (std.mem.eql(u8, s, "F2")) return NamedKey.F2;
        if (std.mem.eql(u8, s, "F3")) return NamedKey.F3;
        if (std.mem.eql(u8, s, "F4")) return NamedKey.F4;
        if (std.mem.eql(u8, s, "F5")) return NamedKey.F5;
        if (std.mem.eql(u8, s, "F6")) return NamedKey.F6;
        if (std.mem.eql(u8, s, "F7")) return NamedKey.F7;
        if (std.mem.eql(u8, s, "F8")) return NamedKey.F8;
        if (std.mem.eql(u8, s, "F9")) return NamedKey.F9;
        if (std.mem.eql(u8, s, "F10")) return NamedKey.F10;
        if (std.mem.eql(u8, s, "F11")) return NamedKey.F11;
        if (std.mem.eql(u8, s, "F12")) return NamedKey.F12;
        if (std.mem.eql(u8, s, "F13")) return NamedKey.F13;
        if (std.mem.eql(u8, s, "F14")) return NamedKey.F14;
        if (std.mem.eql(u8, s, "F15")) return NamedKey.F15;
        if (std.mem.eql(u8, s, "F16")) return NamedKey.F16;
        if (std.mem.eql(u8, s, "F17")) return NamedKey.F17;
        if (std.mem.eql(u8, s, "F18")) return NamedKey.F18;
        if (std.mem.eql(u8, s, "F19")) return NamedKey.F19;
        if (std.mem.eql(u8, s, "F20")) return NamedKey.F20;
        if (std.mem.eql(u8, s, "F21")) return NamedKey.F21;
        if (std.mem.eql(u8, s, "F22")) return NamedKey.F22;
        if (std.mem.eql(u8, s, "F23")) return NamedKey.F23;
        if (std.mem.eql(u8, s, "F24")) return NamedKey.F24;
        if (std.mem.eql(u8, s, "F25")) return NamedKey.F25;
        if (std.mem.eql(u8, s, "F26")) return NamedKey.F26;
        if (std.mem.eql(u8, s, "F27")) return NamedKey.F27;
        if (std.mem.eql(u8, s, "F28")) return NamedKey.F28;
        if (std.mem.eql(u8, s, "F29")) return NamedKey.F29;
        if (std.mem.eql(u8, s, "F30")) return NamedKey.F30;
        if (std.mem.eql(u8, s, "F31")) return NamedKey.F31;
        if (std.mem.eql(u8, s, "F32")) return NamedKey.F32;
        if (std.mem.eql(u8, s, "F33")) return NamedKey.F33;
        if (std.mem.eql(u8, s, "F34")) return NamedKey.F34;
        if (std.mem.eql(u8, s, "F35")) return NamedKey.F35;
        return null;
    }

    /// Return `true` if this named key is a W3C modifier key.
    pub fn isModifier(): bool {
        return switch (_) {
            .Alt, .AltGraph, .CapsLock, .Control, .Fn, .FnLock, .Meta, .NumLock, .ScrollLock, .Shift, .Symbol, .SymbolLock, .Hyper, .Super => true,
            else => false,
        };
    }

    /// Return `true` if this named key is a W3C whitespace key (`Enter`, `Tab`).
    pub fn isWhitespace(): bool {
        return switch (_) {
            .Enter, .Tab => true,
            else => false,
        };
    }

    /// Return `true` if this named key is a W3C navigation key (`Arrow*`, `Home`, `End`, `PageUp`, `PageDown`).
    pub fn isNavigation(): bool {
        return switch (_) {
            .ArrowDown, .ArrowLeft, .ArrowRight, .ArrowUp, .End, .Home, .PageDown, .PageUp => true,
            else => false,
        };
    }

    /// Return `true` if this named key is a W3C editing key (`Backspace`, `Delete`, `Insert`, `Clear`, etc.).
    pub fn isEditing(): bool {
        return switch (_) {
            .Backspace, .Clear, .Copy, .CrSel, .Cut, .Delete, .EraseEof, .ExSel, .Insert, .Paste, .Redo, .Undo => true,
            else => false,
        };
    }

    /// Return `true` if this named key is a function key (`F1`..`F35`).
    pub fn isFunction(): bool {
        const label = _.toStr();
        return label.len >= 2 && label[0] == 'F' && label[1] >= '0' && label[1] <= '9';
    }

    /// Return `true` if this named key is a multimedia control key.
    pub fn isMedia(): bool {
        return std.mem.startsWith(u8, _.toStr(), "Media") || std.mem.startsWith(u8, _.toStr(), "Audio");
    }
}
