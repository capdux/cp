// Type definitions for CP

export fn describeMudaError(err: MudaError): &[]u8;
export class MenuCounter {
    next_val: std.atomic.Value(u32),
    fn init(start: u32): MenuCounter;
    fn next(_: auto): u32;
}

export class MenuId {
    value: []u8,
    fn init(allocator: std.mem.Allocator, id: &[]u8): !MenuId;
    fn fromCounter(allocator: std.mem.Allocator, counter: &mut MenuCounter): !MenuId;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MenuId;
    fn asStr(): &[]u8;
    fn eql(other: MenuId): bool;
    fn eqlStr(other: &[]u8): bool;
}

export class MenuEvent {
    id: MenuId,
    fn init(allocator: std.mem.Allocator, id: &[]u8): !MenuEvent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn idStr(): &[]u8;
}

export class MenuEventChannel {
    queue: std.ArrayList(MenuEvent),
    handler: MenuEventHandlerFn?,
    handler_user_data: usize,
    dispatched_total: usize,
    fn init(): MenuEventChannel;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setEventHandler(_: auto, handler: MenuEventHandlerFn?, user_data: usize);
    fn send(_: auto, allocator: std.mem.Allocator, id: &[]u8): !void;
    fn tryRecv(_: auto): MenuEvent?;
    fn pendingCount(): usize;
}

export class BoolStateCell {
    value: std.atomic.Value(bool),
    revision: std.atomic.Value(u64),
    fn init(initial: bool): BoolStateCell;
    fn get(): bool;
    fn set(_: auto, next: bool);
    fn toggle(_: auto): bool;
    fn currentRevision(): u64;
}

import { MudaError } from "./error.cp";
export enum NativeIcon {
    Add,
    Advanced,
    Bluetooth,
    Bookmarks,
    Caution,
    ColorPanel,
    ColumnView,
    Computer,
    EnterFullScreen,
    Everyone,
    ExitFullScreen,
    FlowView,
    Folder,
    FolderBurnable,
    FolderSmart,
    FollowLinkFreestanding,
    FontPanel,
    GoLeft,
    GoRight,
    Home,
    IChatTheater,
    IconView,
    Info,
    InvalidDataFreestanding,
    LeftFacingTriangle,
    ListView,
    LockLocked,
    LockUnlocked,
    MenuMixedState,
    MenuOnState,
    MobileMe,
    MultipleDocuments,
    Network,
    Path,
    PreferencesGeneral,
    QuickLook,
    RefreshFreestanding,
    Refresh,
    Remove,
    RevealFreestanding,
    RightFacingTriangle,
    Share,
    Slideshow,
    SmartBadge,
    StatusAvailable,
    StatusNone,
    StatusPartiallyAvailable,
    StatusUnavailable,
    StopProgressFreestanding,
    StopProgress,
    TrashEmpty,
    TrashFull,
    User,
    UserAccounts,
    UserGroup,
    UserGuest
}

export class MudaRgbaIcon {
    rgba: []u8,
    width: u32,
    height: u32,
    fn fromRgba(allocator: std.mem.Allocator, rgba: &[]u8, width: u32, height: u32): !MudaRgbaIcon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MudaRgbaIcon;
    fn toBgra(allocator: std.mem.Allocator): ![]u8;
}

export class AboutMetadata {
    name: ([]u8)?,
    version: ([]u8)?,
    short_version: ([]u8)?,
    authors: std.ArrayList([]u8),
    comments: ([]u8)?,
    copyright: ([]u8)?,
    license: ([]u8)?,
    website: ([]u8)?,
    website_label: ([]u8)?,
    credits: ([]u8)?,
    icon: MudaRgbaIcon?,
    fn init(): AboutMetadata;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setName(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn setVersion(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn setShortVersion(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn addAuthor(_: auto, allocator: std.mem.Allocator, author: &[]u8): !void;
    fn setCopyright(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn setLicense(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn setWebsite(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn clone(allocator: std.mem.Allocator): !AboutMetadata;
}

import { MudaError } from "./error.cp";
export class Modifiers {
    bits: u32,
    fn empty(): Modifiers;
    fn fromBits(bits: u32): Modifiers;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): Modifiers;
    fn isEmpty(): bool;
    fn toWin32FVirt(): u8;
    fn toMacOsModifierMask(): u64;
    fn toGdkModifierType(): u32;
}

export enum KeyCode {
    KeyA,
    KeyB,
    KeyC,
    KeyD,
    KeyE,
    KeyF,
    KeyG,
    KeyH,
    KeyI,
    KeyJ,
    KeyK,
    KeyL,
    KeyM,
    KeyN,
    KeyO,
    KeyP,
    KeyQ,
    KeyR,
    KeyS,
    KeyT,
    KeyU,
    KeyV,
    KeyW,
    KeyX,
    KeyY,
    KeyZ,
    Digit0,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    Enter,
    Escape,
    Backspace,
    Tab,
    Space,
    Delete,
    Insert,
    Home,
    End,
    PageUp,
    PageDown,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    Minus,
    Equal,
    BracketLeft,
    BracketRight,
    Backslash,
    Semicolon,
    Quote,
    Backquote,
    Comma,
    Period,
    Slash
}

export fn parseKeyCode(token: &[]u8): !KeyCode;
export fn keyCodeToWin32Vk(code: KeyCode): u16;
export fn keyCodeToGdkKeyval(code: KeyCode): u32;
export class Accelerator {
    mods: Modifiers,
    key: KeyCode,
    fn init(mods: Modifiers?, key: KeyCode): Accelerator;
    fn parse(text: &[]u8, is_macos: bool): !Accelerator;
    fn id(): u32;
    fn formatDisplay(allocator: std.mem.Allocator): ![]u8;
    fn formatGtkAccelerator(allocator: std.mem.Allocator): ![]u8;
}

export class PlatformKeyMapping {
    platform: &[]u8,
    key_code: &[]u8,
    native_repr: &[]u8,
    is_function_key: bool,
}

export fn mudaKeyMap_gtk_Backquote(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Backslash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BracketLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BracketRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Comma(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit0(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit6(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit7(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit8(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Digit9(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Equal(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_IntlBackslash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_IntlRo(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_IntlYen(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyA(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyB(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyC(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyD(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyE(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyF(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyG(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyH(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyI(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyJ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyK(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyL(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyM(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyN(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyO(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyP(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyQ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyR(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyS(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyT(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyU(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyV(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyW(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyX(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyY(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KeyZ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Minus(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Period(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Quote(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Semicolon(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Slash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AltLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AltRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Backspace(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_CapsLock(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ContextMenu(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ControlLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ControlRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Enter(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MetaLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MetaRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ShiftLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ShiftRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Space(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Tab(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Convert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KanaMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Lang1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Lang2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Lang3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Lang4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Lang5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NonConvert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Delete(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_End(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Help(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Home(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Insert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_PageDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_PageUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ArrowDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ArrowLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ArrowRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ArrowUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumLock(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad0(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad6(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad7(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad8(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Numpad9(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadAdd(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadBackspace(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadClear(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadComma(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadDecimal(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadDivide(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadEnter(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadEqual(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadHash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadMultiply(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadParenLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadParenRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadStar(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NumpadSubtract(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Escape(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_PrintScreen(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ScrollLock(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Pause(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserBack(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserFavorites(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserForward(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserHome(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserRefresh(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserSearch(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrowserStop(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Eject(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchApp1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchApp2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchMail(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchScreenSaver(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaFastForward(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaPause(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaPlay(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaPlayPause(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaRecord(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaRewind(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaSelect(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaStop(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaTrackNext(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaTrackPrevious(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Power(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Sleep(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AudioVolumeDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AudioVolumeMute(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AudioVolumeUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_WakeUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Hyper(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Super(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Copy(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Cut(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Find(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Open(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Paste(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Select(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Undo(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Hiragana(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Katakana(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F6(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F7(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F8(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F9(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F10(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F11(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F12(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F13(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F14(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F15(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F16(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F17(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F18(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F19(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F20(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F21(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F22(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F23(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F24(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F25(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F26(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F27(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F28(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F29(): PlatformKeyMapping;
import { PlatformKeyMapping } from "./accelerator_tables_01.cp";
export fn mudaKeyMap_gtk_F30(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F31(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F32(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F33(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F34(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_F35(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrightnessDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_BrightnessUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_DisplayToggleIntExt(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MailForward(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MicrophoneMuteToggle(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Alt(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_AltGraph(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Control(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Meta(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Shift(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Clear(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_CrSel(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_EraseEof(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ExSel(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Redo(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Attn(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Cancel(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Execute(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Play(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ZoomIn(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ZoomOut(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LogOff(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_PowerOff(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Hibernate(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Standby(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Alphanumeric(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Compose(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_FinalMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_GroupFirst(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_GroupLast(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_GroupNext(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_GroupPrevious(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ModeChange(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_NextCandidate(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_PreviousCandidate(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_SingleCandidate(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_HangulMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_HanjaMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_JunjaMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Eisu(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_HiraganaKatakana(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_KanjiMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Romaji(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Zenkaku(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ZenkakuHankaku(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Close(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MailReply(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MailSend(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_New(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Save(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_SpellCheck(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MicrophoneToggle(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MicrophoneVolumeMute(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchApplication1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchApplication2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchCalendar(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchMediaPlayer(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchMusicPlayer(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchPhone(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchWebBrowser(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchWebCam(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_LaunchWordProcessor(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_DisplaySwap(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaApps(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaSkipForward(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_MediaTopMenu(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_RandomToggle(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Settings(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_Subtitle(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ColorF0Red(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ColorF1Green(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ColorF2Yellow(): PlatformKeyMapping;
export fn mudaKeyMap_gtk_ColorF3Blue(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Backquote(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Backslash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_BracketLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_BracketRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Comma(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit0(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit6(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit7(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit8(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Digit9(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Equal(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_IntlBackslash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_IntlRo(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_IntlYen(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyA(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyB(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyC(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyD(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyE(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyF(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyG(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyH(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyI(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyJ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyK(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyL(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyM(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyN(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyO(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyP(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyQ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyR(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyS(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyT(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyU(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyV(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyW(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyX(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyY(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KeyZ(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Minus(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Period(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Quote(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Semicolon(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Slash(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_AltLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_AltRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Backspace(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_CapsLock(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ContextMenu(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ControlLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ControlRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Enter(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_MetaLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_MetaRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ShiftLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ShiftRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Space(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Tab(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Convert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_KanaMode(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Lang1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Lang2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Lang3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Lang4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Lang5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NonConvert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Delete(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_End(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Help(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Home(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Insert(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_PageDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_PageUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ArrowDown(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ArrowLeft(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ArrowRight(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_ArrowUp(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumLock(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad0(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad1(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad2(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad3(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad4(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad5(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad6(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad7(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad8(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_Numpad9(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadAdd(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadBackspace(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadClear(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadComma(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadDecimal(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadDivide(): PlatformKeyMapping;
export fn mudaKeyMap_gtk4_NumpadEnter(): PlatformKeyMapping;
import { MudaError, MenuId, MenuCounter, MenuEventChannel } from "./error.cp";
import { AboutMetadata, MudaRgbaIcon, NativeIcon } from "./about_metadata.cp";
import { Accelerator } from "./accelerator.cp";
export enum MenuItemKind {
    Normal,
    Check,
    Icon,
    Predefined,
    Submenu
}

export enum PredefinedKind {
    Separator,
    Copy,
    Cut,
    Paste,
    SelectAll,
    Undo,
    Redo,
    Minimize,
    Maximize,
    Fullscreen,
    Hide,
    HideOthers,
    ShowAll,
    CloseWindow,
    Quit,
    About,
    Services,
    BringAllToFront
}

export fn defaultPredefinedText(kind: PredefinedKind): &[]u8;
export class MenuNode {
    id: MenuId,
    kind: MenuItemKind,
    text: []u8,
    enabled: bool,
    checked: bool,
    accelerator: Accelerator?,
    predefined_kind: PredefinedKind?,
    native_icon: NativeIcon?,
    rgba_icon: MudaRgbaIcon?,
    about_metadata: AboutMetadata?,
    children: std.ArrayList(MenuNode),
    fn normal(allocator: std.mem.Allocator, id: (&[]u8)?, text: &[]u8, enabled: bool, accel: Accelerator?): !MenuNode;
    fn check(allocator: std.mem.Allocator, id: (&[]u8)?, text: &[]u8, enabled: bool, checked: bool, accel: Accelerator?): !MenuNode;
    fn iconItem(allocator: std.mem.Allocator, id: (&[]u8)?, text: &[]u8, enabled: bool, icon: MudaRgbaIcon?, native: NativeIcon?, accel: Accelerator?): !MenuNode;
    fn predefined(allocator: std.mem.Allocator, kind: PredefinedKind, custom_text: (&[]u8)?, about: AboutMetadata?): !MenuNode;
    fn submenu(allocator: std.mem.Allocator, id: (&[]u8)?, text: &[]u8, enabled: bool): !MenuNode;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, child: MenuNode): !void;
    fn insert(_: auto, allocator: std.mem.Allocator, index: usize, child: MenuNode): !void;
    fn removeAt(_: auto, allocator: std.mem.Allocator, index: usize): !void;
    fn setText(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setEnabled(_: auto, enabled: bool);
    fn setChecked(_: auto, checked: bool);
    fn setAccelerator(_: auto, accel: Accelerator?);
    fn totalItemCount(): usize;
    fn findByIdMut(_: auto, target_id: &[]u8): (&mut MenuNode)?;
}

export class Menu {
    id: MenuId,
    items: std.ArrayList(MenuNode),
    attached_hwnd: usize,
    is_macos_app_menu: bool,
    fn init(allocator: std.mem.Allocator): !Menu;
    fn withId(allocator: std.mem.Allocator, id: &[]u8): !Menu;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, item: MenuNode): !void;
    fn prepend(_: auto, allocator: std.mem.Allocator, item: MenuNode): !void;
    fn insert(_: auto, allocator: std.mem.Allocator, index: usize, item: MenuNode): !void;
    fn removeAt(_: auto, allocator: std.mem.Allocator, index: usize): !void;
    fn len(): usize;
    fn totalNodes(): usize;
    fn findByIdMut(_: auto, target_id: &[]u8): (&mut MenuNode)?;
    fn activateItem(_: auto, allocator: std.mem.Allocator, target_id: &[]u8, channel: &mut MenuEventChannel): !bool;
}

export class SnapshotEntry {
    id: []u8,
    kind: MenuItemKind,
    text: []u8,
    enabled: bool,
    checked: bool,
    depth: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MenuSnapshot {
    entries: std.ArrayList(SnapshotEntry),
    fn capture(allocator: std.mem.Allocator, menu: Menu): !MenuSnapshot;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn count(): usize;
}

export fn captureRecursive(allocator: std.mem.Allocator, node: MenuNode, depth: u32, out: &mut std.ArrayList(SnapshotEntry)): !void;
import { MudaError } from "./error.cp";
import { Accelerator, keyCodeToWin32Vk, keyCodeToGdkKeyval } from "./accelerator.cp";
import { Menu, MenuNode, MenuItemKind, PredefinedKind } from "./items.cp";
export class Win32AccelEntry {
    f_virt: u8,
    key_vk: u16,
    cmd_id: u16,
}

export class DarkMenuBarTheme {
    dark_mode_enabled: bool,
    bg_color_rgb: u32,
    hot_bg_color_rgb: u32,
    text_color_rgb: u32,
    disabled_text_rgb: u32,
    bottom_border_rgb: u32,
    fn dark(): DarkMenuBarTheme;
    fn light(): DarkMenuBarTheme;
}

export class Win32MenuHandle {
    hwnd: usize,
    hmenu_id: usize,
    accel_table: std.ArrayList(Win32AccelEntry),
    theme: DarkMenuBarTheme,
    visible: bool,
    command_count: u16,
    fn initForHwnd(allocator: std.mem.Allocator, hwnd: usize, menu: Menu): !Win32MenuHandle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setVisible(_: auto, visible: bool);
    fn setTheme(_: auto, theme: DarkMenuBarTheme);
    fn accelCount(): usize;
}

export fn collectWin32Accels(allocator: std.mem.Allocator, node: MenuNode, out: &mut std.ArrayList(Win32AccelEntry), cmd_id: &mut u16): !void;
export class MacOsMenuBackend {
    is_app_menu: bool,
    item_count: usize,
    window_menu_assigned: bool,
    services_menu_assigned: bool,
    popup_show_count: usize,
    fn initForNsApp(menu: Menu): MacOsMenuBackend;
    fn showContextMenuForNsView(_: auto, x: f64, y: f64);
}

export class GtkMenuBackend {
    is_gtk4: bool,
    action_names: std.ArrayList([]u8),
    accel_strings: std.ArrayList([]u8),
    visible: bool,
    fn initFromMenu(allocator: std.mem.Allocator, menu: Menu, is_gtk4: bool): !GtkMenuBackend;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn actionCount(): usize;
}

export fn collectGtkActions(allocator: std.mem.Allocator, node: MenuNode, actions: &mut std.ArrayList([]u8), accels: &mut std.ArrayList([]u8)): !void;
export class MudaSymbolEntry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    is_platform_impl: bool,
}

export fn mudaSym01_AboutMetadata_AboutMetadata(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_FullVersion(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_NonEmpty(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_AboutMetadataBuilder(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_New(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Name(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Version(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_ShortVersion(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Authors(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Comments(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Copyright(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_License(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Website(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_WebsiteLabel(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Credits(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Icon(): MudaSymbolEntry;
export fn mudaSym01_AboutMetadata_Build(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_ContextMenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_Hpopupmenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_ShowContextMenuForHwnd(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_AttachMenuSubclassForHwnd(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_DetachMenuSubclassFromHwnd(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_ShowContextMenuForGtkWindow(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_GtkContextMenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_ShowContextMenuForNsview(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_NsMenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_ShowContextMenuForUiview(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_AsMenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_AsMenuUnchecked(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_AsSubmenu(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_AsSubmenuUnchecked(): MudaSymbolEntry;
export fn mudaSym01_ContextMenu_SnapshotHandle(): MudaSymbolEntry;
export fn mudaSym01_Error_Error(): MudaSymbolEntry;
export fn mudaSym01_Error_Result(): MudaSymbolEntry;
export fn mudaSym01_Icon_Pixel(): MudaSymbolEntry;
export fn mudaSym01_Icon_PIXELSIZE(): MudaSymbolEntry;
export fn mudaSym01_Icon_BadIcon(): MudaSymbolEntry;
export fn mudaSym01_Icon_Fmt(): MudaSymbolEntry;
export fn mudaSym01_Icon_Source(): MudaSymbolEntry;
export fn mudaSym01_Icon_RgbaIcon(): MudaSymbolEntry;
export fn mudaSym01_Icon_NoIcon(): MudaSymbolEntry;
export fn mudaSym01_Icon_FromRgba(): MudaSymbolEntry;
export fn mudaSym01_Icon_Icon(): MudaSymbolEntry;
export fn mudaSym01_Icon_FromPath(): MudaSymbolEntry;
export fn mudaSym01_Icon_FromResource(): MudaSymbolEntry;
export fn mudaSym01_Icon_NativeIcon(): MudaSymbolEntry;
export fn mudaSym01_Icon_FromId(): MudaSymbolEntry;
export fn mudaSym01_Icon_FromName(): MudaSymbolEntry;
export fn mudaSym01_Icon_From(): MudaSymbolEntry;
export fn mudaSym01_Icon_FreedesktopName(): MudaSymbolEntry;
export fn mudaSym01_Icon_StockIconId(): MudaSymbolEntry;
export fn mudaSym01_Icon_ToHicon(): MudaSymbolEntry;
export fn mudaSym01_Icon_AppkitName(): MudaSymbolEntry;
export fn mudaSym01_Icon_SfSymbolName(): MudaSymbolEntry;
export fn mudaSym01_Icon_ToNsimage(): MudaSymbolEntry;
export fn mudaSym01_Icon_NamedImg(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_MenuEvent(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_MenuEventReceiver(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_MenuEventHandler(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_MENUCHANNEL(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_MENUEVENTHANDLER(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_Id(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_Receiver(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_SetEventHandler(): MudaSymbolEntry;
export fn mudaSym01_MenuEvent_Send(): MudaSymbolEntry;
export fn mudaSym01_MenuId_MenuId(): MudaSymbolEntry;
export fn mudaSym01_MenuId_New(): MudaSymbolEntry;
export fn mudaSym01_MenuId_AsRef(): MudaSymbolEntry;
export fn mudaSym01_MenuId_From(): MudaSymbolEntry;
export fn mudaSym01_MenuId_Err(): MudaSymbolEntry;
export fn mudaSym01_MenuId_FromStr(): MudaSymbolEntry;
export fn mudaSym01_MenuId_Eq(): MudaSymbolEntry;
export fn mudaSym01_Sealed_Sealed(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuChangeEvent(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuChangeEventReceiver(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MENUCHANGECHANNEL(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Receiver(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Send(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_UnsafeSend(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_UnsafeSendDrop(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_New(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Local(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Drop(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuSnapshotHandle(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuSnapshotSource(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuItemSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_SubmenuSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_PredefinedMenuItemSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_CheckMenuItemSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_IconMenuItemSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_MenuItemKindSnapshot(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_SnapshotIcon(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_FromMenu(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_FromSubmenu(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Items(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Text(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_IsEnabled(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_Icon(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_IsSeparator(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_IsChecked(): MudaSymbolEntry;
export fn mudaSym01_Snapshot_From(): MudaSymbolEntry;
export fn mudaSym01_StateCell_StateCell(): MudaSymbolEntry;
export fn mudaSym01_StateCell_WeakStateCell(): MudaSymbolEntry;
export fn mudaSym01_StateCell_StateRef(): MudaSymbolEntry;
export fn mudaSym01_StateCell_StateRefMut(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Clone(): MudaSymbolEntry;
export fn mudaSym01_StateCell_New(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Borrow(): MudaSymbolEntry;
export fn mudaSym01_StateCell_BorrowMut(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Downgrade(): MudaSymbolEntry;
export fn mudaSym01_StateCell_PtrEq(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Upgrade(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Target(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Deref(): MudaSymbolEntry;
export fn mudaSym01_StateCell_DerefMut(): MudaSymbolEntry;
export fn mudaSym01_StateCell_Drop(): MudaSymbolEntry;
export fn mudaSym01_Util_AddOp(): MudaSymbolEntry;
export fn mudaSym01_Util_IDCOUNTER(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym02_Util_NextId(): MudaSymbolEntry;
export fn mudaSym02_Util_Counter(): MudaSymbolEntry;
export fn mudaSym02_Util_Fn(): MudaSymbolEntry;
export fn mudaSym02_Util_Next(): MudaSymbolEntry;
export fn mudaSym02_Util_StripMnemonic(): MudaSymbolEntry;
export fn mudaSym02_Util_StripsMnemonics(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_ToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_ModifiersToGdkModifierType(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_CodeToGdkKey(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_KeyToGdkKey(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_CharacterToGdkKey(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_GdkKeyFromName(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_SingleCharacter(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_CodeToGdkKeyName(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk_KeyToGdkNamedKeyName(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_ToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_ModifiersToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_CodeToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_KeyToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_GdkKeyNameToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_CharacterToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_UnicodeCharacterToGtk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_CodeToGdkKeyName(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorGtk4_KeyToGdkNamedKeyName(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_Dlsym(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_RTLDDEFAULT(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_KeyInputConstant(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_KeyInput(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_ModifierFlags(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_ModifiersToFlags(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_CodeKeyInput(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_NamedKeyInput(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorIos_CodeIsNumpad(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_KeyEquivalent(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_ModifierMask(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_ModifiersToMask(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_CodeKeyEquivalent(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_KeyKeyEquivalent(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_NamedKeyKeyEquivalent(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_CharacterKeyEquivalent(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorMacos_CodeIsNumpad(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_CMDORCTRL(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_AcceleratorParseError(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Accelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_MenuAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_New(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_GenerateHash(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Id(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Modifiers(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Key(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Matches(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Err(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_FromStr(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_Error(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TryFrom(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_SplitKeyAndModifiers(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseModifiers(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseModifier(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseCode(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseNamedCode(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_KeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseKeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseKey(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_ParseNamedKey(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestParseAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestParseAcceleratorError(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestParseKeyAcceleratorError(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestEquality(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestParseKeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_Accelerator_TestKeyAcceleratorEquality(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_VKKEYSCANKEYMASK(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_VKKEYSCANSHIFT(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_VKKEYSCANCONTROL(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_VKKEYSCANALT(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_ToAccel(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_AcceleratorToAccel(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_CodeToVk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_KeyToVk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_NamedKeyToVk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_CharacterToVk(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_Fmt(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_WriteModifiers(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_CodeDisplay(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_KeyDisplay(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_NamedKeyDisplay(): MudaSymbolEntry;
export fn mudaSym02_AcceleratorWindows_CharacterDisplay(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_CheckMenuItemBuilder(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Default(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_New(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Id(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Text(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Enabled(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Checked(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Accelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_KeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersCheck_Build(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_IconMenuItemBuilder(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Default(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_New(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Id(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Text(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Enabled(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Icon(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_NativeIcon(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Accelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_KeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersIcon_Build(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_MenuItemBuilder(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Default(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_New(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Id(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Text(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Enabled(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Accelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_KeyAccelerator(): MudaSymbolEntry;
export fn mudaSym02_BuildersNormal_Build(): MudaSymbolEntry;
export fn mudaSym02_BuildersSubmenu_SubmenuBuilder(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym03_BuildersSubmenu_Default(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Fmt(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_New(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Id(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Text(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Enabled(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Item(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Items(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Icon(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_NativeIcon(): MudaSymbolEntry;
export fn mudaSym03_BuildersSubmenu_Build(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_CheckMenuItem(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_CheckMenuItemState(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_Kind(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_Id(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_IntoId(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_Builder(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_New(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_WithId(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_NewInner(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_Text(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetText(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetAttributedTitle(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_IsEnabled(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetEnabled(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetKeyAccelerator(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetAcceleratorInner(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_IsChecked(): MudaSymbolEntry;
export fn mudaSym03_ItemsCheck_SetChecked(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_IconMenuItem(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_IconMenuItemState(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_Kind(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_Id(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_IntoId(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_Builder(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_New(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_WithId(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_WithNativeIcon(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_WithIdAndNativeIcon(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_NewInner(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_Text(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetText(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetAttributedTitle(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_IsEnabled(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetEnabled(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetKeyAccelerator(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetAcceleratorInner(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetIcon(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetNativeIcon(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_IconIsTemplate(): MudaSymbolEntry;
export fn mudaSym03_ItemsIcon_SetIconTemplated(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Menu(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_MenuState(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Drop(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Default(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_New(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_WithId(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_NewInner(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_WithItems(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_WithIdAndItems(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Id(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Append(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_AppendItems(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Prepend(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_PrependItems(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Insert(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InsertItems(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_AddMenuItem(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Remove(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_RemoveAt(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Items(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InitForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InitForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InitForHwndWithTheme(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_SetThemeForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Haccel(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_RemoveForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_RemoveForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_HideForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_HideForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_IsVisibleOnGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_GtkMenubarForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_IsVisibleOnHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InitForNsapp(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_RemoveForNsapp(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_InitForUiapp(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_RemoveForUiapp(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_Hpopupmenu(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowContextMenuForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_AttachMenuSubclassForHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_DetachMenuSubclassFromHwnd(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowContextMenuForGtkWindow(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_GtkContextMenu(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowContextMenuForUiview(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_ShowContextMenuForNsview(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_NsMenu(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_AsMenu(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_SnapshotHandle(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_MenuTheme(): MudaSymbolEntry;
export fn mudaSym03_ItemsMenu_PositionsOf(): MudaSymbolEntry;
export fn mudaSym03_Items_IsMenuItem(): MudaSymbolEntry;
export fn mudaSym03_Items_Kind(): MudaSymbolEntry;
export fn mudaSym03_Items_Id(): MudaSymbolEntry;
export fn mudaSym03_Items_IntoId(): MudaSymbolEntry;
export fn mudaSym03_Items_MenuItemKind(): MudaSymbolEntry;
export fn mudaSym03_Items_UnsafeMenuItemKind(): MudaSymbolEntry;
export fn mudaSym03_Items_New(): MudaSymbolEntry;
export fn mudaSym03_Items_Borrow(): MudaSymbolEntry;
export fn mudaSym03_Items_Clone(): MudaSymbolEntry;
export fn mudaSym03_Items_Unwrap(): MudaSymbolEntry;
export fn mudaSym03_Items_Snapshot(): MudaSymbolEntry;
export fn mudaSym03_Items_AsMenuitem(): MudaSymbolEntry;
export fn mudaSym03_Items_AsMenuitemUnchecked(): MudaSymbolEntry;
export fn mudaSym03_Items_AsSubmenu(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym04_Items_AsSubmenuUnchecked(): MudaSymbolEntry;
export fn mudaSym04_Items_AsPredefinedMenuitem(): MudaSymbolEntry;
export fn mudaSym04_Items_AsPredefinedMenuitemUnchecked(): MudaSymbolEntry;
export fn mudaSym04_Items_AsCheckMenuitem(): MudaSymbolEntry;
export fn mudaSym04_Items_AsCheckMenuitemUnchecked(): MudaSymbolEntry;
export fn mudaSym04_Items_AsIconMenuitem(): MudaSymbolEntry;
export fn mudaSym04_Items_AsIconMenuitemUnchecked(): MudaSymbolEntry;
export fn mudaSym04_Items_IconType(): MudaSymbolEntry;
export fn mudaSym04_Items_MenuItemAction(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_MenuItem(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_MenuItemState(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_Kind(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_Id(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_IntoId(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_Builder(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_New(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_WithId(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_NewInner(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_Text(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetText(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetAttributedTitle(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_IsEnabled(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetEnabled(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetKeyAccelerator(): MudaSymbolEntry;
export fn mudaSym04_ItemsNormal_SetAcceleratorInner(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_PredefinedMenuItem(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_PredefinedMenuItemState(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Kind(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Id(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_IntoId(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Separator(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_SectionHeader(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Copy(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Cut(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Paste(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_PasteAndMatchStyle(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Delete(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_SelectAll(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Undo(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Redo(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Minimize(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Maximize(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Zoom(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_ActualSize(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_ZoomIn(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_ZoomOut(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Fullscreen(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Hide(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_HideOthers(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_ShowAll(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_CloseWindow(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Quit(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_About(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Services(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_BringAllToFront(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_StartSpeaking(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_StopSpeaking(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_StartDictation(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_EmojiAndSymbols(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_New(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Text(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_SetText(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_AppName(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_PredefinedMenuItemType(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_DefaultText(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_IsSupported(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_IsEnabled(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_Accelerator(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_PhysicalAccelerator(): MudaSymbolEntry;
export fn mudaSym04_ItemsPredefined_EscapeMnemonic(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Submenu(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SubmenuState(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Drop(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Kind(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Id(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_IntoId(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Builder(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_New(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_WithId(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_NewInner(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_WithItems(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_WithIdAndItems(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Append(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_AppendItems(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Prepend(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_PrependItems(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Insert(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_InsertItems(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_AddMenuItem(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Remove(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_RemoveAt(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Items(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Text(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetText(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetAttributedTitle(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_IsEnabled(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetEnabled(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetAsWindowsMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetAsHelpMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetIcon(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetNativeIcon(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_IconIsTemplate(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SetIconTemplated(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Hpopupmenu(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_ShowContextMenuForHwnd(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_AttachMenuSubclassForHwnd(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_DetachMenuSubclassFromHwnd(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_ShowContextMenuForGtkWindow(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_GtkContextMenu(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_ShowContextMenuForUiview(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_ShowContextMenuForNsview(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_NsMenu(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_AsSubmenu(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_SnapshotHandle(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_IsEqualTo(): MudaSymbolEntry;
export fn mudaSym04_ItemsSubmenu_Contains(): MudaSymbolEntry;
export fn mudaSym04_PlatformImpl_Platform(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym05_PlatformImpl_PlatformAttachArgs(): MudaSymbolEntry;
export fn mudaSym05_PlatformImpl_PlatformAttachArgs_2(): MudaSymbolEntry;
export fn mudaSym05_PlatformImpl_ClickAction(): MudaSymbolEntry;
export fn mudaSym05_PlatformImpl_Items(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_Send(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_SendToWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_KeySequence(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_FocusedWebView(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_MenuWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_AttachedWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_ActiveWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkEditCommand_SendKeySequence(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkIcon_PlatformIcon(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkIcon_From(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkIcon_FromRgba(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkIcon_ToPixbuf(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkIcon_ToPixbufScale(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkMnemonic_ToGtkMnemonic(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtkMnemonic_FromGtkMnemonic(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_COUNTER(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_New(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_Destroy(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_Attach(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RemoveAt(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_InitForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_AttachMenubarToWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RemoveForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_HideForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_ShowForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_IsVisibleOnGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_GtkMenubarForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_ShowContextMenuForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_GtkContextMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_DropChildrenFromMenuAndDestroy(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RegisterAccelerator(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_Text(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_SetText(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_IsEnabled(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_SetEnabled(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_IsChecked(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_SetChecked(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_IconImage(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_SetIcon(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RemoveInstanceForParentAtPosition(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RemoveGtkMenuItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtkSubmenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtkItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtkPredefinedItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtkCheckItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtkIconItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_CreateGtk(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_ShowContextMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_RunPredefined(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk_ShowAboutDialog(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_EDITFOCUSDATAKEY(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_EDITFOCUSHANDLERDATAKEY(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_Send(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_TrackFocus(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_RememberFocus(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_UntrackFocus(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_EditedWidget(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_IsMenuWidget(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4EditCommand_WebViewAncestor(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4Icon_PlatformIcon(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4Icon_FromRgba(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4Icon_Texture(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_MENUICONSIZE(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_IconMenuItem(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_NAME(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_Type(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_ParentType(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_ClassInit(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_New(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_SetLabel(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_SetIcon(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_AddMenuItemControllers(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_FindSiblingPopoverMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_FindChildPopoverMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4IconMenuItem_ClearSiblingSelectedVisualState(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4Mnemonic_ToGtkMnemonic(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_COUNTER(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_INTERNALIDATTRIBUTE(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkId(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkInsertContext(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkMenuBar(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_New(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_NewContext(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_Applicaiton(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_MenuBar(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_ContextMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_Menu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_Widget(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_Destroy(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_Attach(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_AddExistingItemToInstance(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_RemoveAt(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_InitForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_AttachMenubarToWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_RemoveForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_HideForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_ShowForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_IsVisibleOnGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkMenubarForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_ShowContextMenuForGtkWindow(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkContextMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_EnsureContextMenu(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_ContextMenuApplication(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkCustomWidget(): MudaSymbolEntry;
export fn mudaSym05_PlatformImplGtk4_GtkMenuChild(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym06_PlatformImplGtk4_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_Id(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_Application(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ParentMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ReplaceRowInParent(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RemoveCustomWidget(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkSubmenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RemoveChildrenInstancesForParent(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_DetailedAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_EnsureAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_EnsureSubmenuAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_Text(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_SetText(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_IsEnabled(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_SetEnabled(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_IsAlive(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_CleanupUnusedAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RemoveInstanceForParentAtPosition(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RemoveInstancesForParent(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkPredefinedItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkSeparator(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkCheckItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_IsChecked(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_SetChecked(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtkIconItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ForEachCustomWidget(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_SetIcon(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InsertGtk(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_GioItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_GioCustomItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_GioSubmenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_InternalIdAt(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_FindRowIndex(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_FindSubmenuWidget(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_IsSameMenuModel(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_AddCustomChild(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RemoveCustomChild(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RunPredefined(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ShowAboutDialog(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_DefaultGtkApplication(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_GetCursorPos(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ScaleFactor(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_RunContextMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ConnectContextMenuActionHandlers(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4_ConnectContextMenuActionHandler(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Shortcuts(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Bindings(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_New(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_FromMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Refresh(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Collect(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Disconnect(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtk4Shortcuts_Drop(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtkCommonWebkit_ExecuteEditingCommand(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtkCommonWebkit_ExecuteEditingCommand_2(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplGtkCommonWebkit_SYMBOL(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIosIcon_PlatformIcon(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIosIcon_FromRgba(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIosIcon_ToPng(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIosIcon_ToUiimage(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_MAXICONHEIGHT(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_AppMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_AppMenuState(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Get(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_GetOrCreate(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SharedApplication(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SetAssociatedObject(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_AssociatedObjectKey(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_AssociatedObject(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_TrackTouches(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Commands(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SetAppMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_RemoveAppMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_RequestRebuild(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Rebuild(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Install(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_BuildFromResponderChain(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_InstallBuildMenuOverride(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Activate(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Build(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_BuildTarget(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_BuildContext(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_CollectSystemElements(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Elements(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Element(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Menu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Command(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_PredefinedElement(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_NewCommand(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Image(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_PredefinedSource(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_PredefinedSource_2(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_IsEditAction(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_ShowContextMenuForUiview(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_RemoveContextMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_ContextMenuDelegate(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_MenuForConfiguration(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_WillDismissMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_New(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Of(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Attach(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_RemoveAt(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_ValidateAccelerator(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_Text(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SetText(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_IsEnabled(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SetEnabled(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym06_PlatformImplIos_IsChecked(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym07_PlatformImplIos_SetChecked(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIos_SetIcon(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_LastTouch(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_TouchLocationRecorder(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_TouchesBegan(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_New(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_TrackTouches(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_Recorder(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_AddRecorder(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_MAXTOUCHAGE(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplIosTouchLocation_LastTouchLocation(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosIcon_PlatformIcon(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosIcon_FromRgba(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosIcon_GetSize(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosIcon_ToPng(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosIcon_ToNsimage(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_COUNTER(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_NSAboutPanelOptionCopyright(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_MudaMenuDelegate(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_New(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_MenuId(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_NsMenuRef(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Fmt(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Drop(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Attach(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveAt(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Destroy(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_InitForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_ShowContextMenuForNsview(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_NsMenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_IsSubmenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Text(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetText(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetAttributedTitle(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_IsEnabled(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetEnabled(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_IsChecked(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetChecked(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetIcon(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetIconTemplated(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_IconIsTemplate(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetIconInner(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveChildrenInstancesForParent(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveServicesMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveInstanceForParentAtPosition(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveNsMenuForParentItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveInstancesForParent(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveNsMenuItemForParent(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_RemoveFromNsappMenuSlots(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetAsWindowsMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SetAsHelpMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_ResolveNsMenuForNsapp(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNsSubmenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNsItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNsPredefinedItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNsCheckItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNsIconItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Action(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_ShowAboutPanel(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_Selector(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_CreateNs(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_MAXICONHEIGHT(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_MenuitemSetIconType(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_NativeNsimage(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_SCREENEDGEMARGIN(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_ShowContextMenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_FitMenuOnScreen(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacos_FitAnchor(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosNsMenuItem_MudaNSMenuItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosNsMenuItem_CustomAction(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosNsMenuItem_CustomShowAboutPanel(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosNsMenuItem_New(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosNsMenuItem_Create(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplMacosUtil_AppName(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_PlatformIcon(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_New(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_Attach(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_RemoveAt(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_Text(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_SetText(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_IsEnabled(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_SetEnabled(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_IsChecked(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_SetChecked(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplNoop_SetIcon(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_WMUAHDRAWMENU(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_WMUAHDRAWMENUITEM(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEMMETRICS0(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEMMETRICS(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUPOPUPMETRICS(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENU(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEM(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHDRAWMENUITEM(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_Win32Brush(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_Fn(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_GetOrSet(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_Drop(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_BackgroundBrush(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_BACKGROUNDBRUSH(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_BACKGROUNDCOLOR(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_SelectedBackgroundBrush(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_SELECTEDBACKGROUNDBRUSH(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_SELECTEDBACKGROUNDCOLOR(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_Draw(): MudaSymbolEntry;
export fn mudaSym07_PlatformImplWindowsDarkMenuBar_GetBitmapInfo(): MudaSymbolEntry;
import { MudaSymbolEntry } from "./muda_parity_01.cp";
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_ShouldUseDarkMode(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_DARKMODESUPPORTED(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_HUXTHEME(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_ShouldAppsUseDarkMode(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_UXTHEMESHOULDAPPSUSEDARKMODEORDINAL(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_ShouldAppsUseDarkMode_2(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_SHOULDAPPSUSEDARKMODE(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_IsDarkModeAllowedForWindow(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_UXTHEMEISDARKMODEALLOWEDFORWINDOWORDINAL(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_IsDarkModeAllowedForWindow_2(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_ISDARKMODEALLOWEDFORWINDOW(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_IsHighContrast(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsDarkMenuBar_HCFHIGHCONTRASTON(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_ConvertToBgra(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_IntoWindowsIcon(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_RaiiIcon(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_WinIcon(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_ToHbitmap(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_FromRgba(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_FromHandle(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_FromPath(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_FromResource(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_Drop(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsIcon_Fmt(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Hwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_FIRSTSYSTEMCOMMANDID(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_COMMANDIDS(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_NOCOMMANDID(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_MENUIDS(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_DispatchOnMainThread(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RunPredefinedAction(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_AcceleratorTable(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Insert(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Remove(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Rebuild(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Drop(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_AcceleratorTableRef(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_WindowState(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ParentMenu(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_PlatformMenu(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RemoveAcceleratorTableFromChildren(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_PlatformMenuItem(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_New(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Haccel(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Hpopupmenu(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_InitForHwndWithTheme(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_InitForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RemoveForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RemoveFromHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_AttachMenuSubclassForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_DetachMenuSubclassFromHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_HideForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ShowForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_IsVisibleOnHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ShowContextMenu(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetThemeForHwnd(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Attach(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RemoveAt(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_AcceleratorTables(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_FindById(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RedrawMenuBars(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_NewSubmenu(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Id(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Text(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetText(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_State(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_IsEnabled(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetEnabled(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_IsChecked(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetChecked(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetAccelerator(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SetIcon(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_CreateHbitmap(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_AttachItem(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_InsertInto(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RegisterAcceleratorTablesForSubtree(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_UnregisterAcceleratorTablesFromSubtree(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ForgetContainer(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ForgetOneParent(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_CreateIconItemInfo(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_MENUSUBCLASSID(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_MENUUPDATETHEME(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_SUBMENUSUBCLASSID(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_DispatchSelection(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_HandleItemActivate(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_RunPredefined(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ShouldUseDark(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_EditCommand(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_Run(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindows_ShowAboutDialog(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Free(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Free_2(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Owned(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_New(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Drop(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Target(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Deref(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_DerefMut(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_CounterU16(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Fn(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_Next(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_EncodeWide(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_LOWORD(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_DecodeWide(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GetInstanceHandle(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_ImageBase(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GetFunctionImpl(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GetDpiForWindow(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GetDpiForMonitor(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GETDPIFORWINDOW(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_GETDPIFORMONITOR(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_BASEDPI(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_DpiToScaleFactor(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_HwndDpi(): MudaSymbolEntry;
export fn mudaSym08_PlatformImplWindowsUtil_CastMut(): MudaSymbolEntry;
