// Type definitions for CP

export enum PhysKeyCode {
    A,
    B,
    Backslash,
    C,
    CapsLock,
    Comma,
    D,
    Backspace,
    DownArrow,
    E,
    End,
    Equal,
    Escape,
    F,
    F1,
    F10,
    F11,
    F12,
    F13,
    F14,
    F15,
    F16,
    F17,
    F18,
    F19,
    F2,
    F20,
    F21,
    F22,
    F23,
    F24,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    Delete,
    Function,
    G,
    Grave,
    H,
    Help,
    Home,
    I,
    Insert,
    J,
    K,
    K0,
    K1,
    K2,
    K3,
    K4,
    K5,
    K6,
    K7,
    K8,
    K9,
    Keypad0,
    Keypad1,
    Keypad2,
    Keypad3,
    Keypad4,
    Keypad5,
    Keypad6,
    Keypad7,
    Keypad8,
    Keypad9,
    KeypadClear,
    KeypadDecimal,
    KeypadDelete,
    KeypadDivide,
    KeypadEnter,
    KeypadEquals,
    KeypadSubtract,
    KeypadMultiply,
    KeypadAdd,
    L,
    LeftAlt,
    LeftArrow,
    LeftBracket,
    LeftControl,
    LeftShift,
    LeftWindows,
    M,
    Minus,
    VolumeMute,
    N,
    NumLock,
    O,
    P,
    PageDown,
    PageUp,
    Period,
    Q,
    Quote,
    R,
    Return,
    RightAlt,
    RightArrow,
    RightBracket,
    RightControl,
    RightShift,
    RightWindows,
    S,
    Semicolon,
    Slash,
    Space,
    T,
    Tab,
    U,
    UpArrow,
    V,
    VolumeDown,
    VolumeUp,
    W,
    X,
    Y,
    Z
}

export class Point {
    x: isize,
    y: isize,
    fn init(x: isize, y: isize): Point;
}

export class PointF {
    x: f32,
    y: f32,
    fn init(x: f32, y: f32): PointF;
}

export class ScreenPoint {
    x: isize,
    y: isize,
    fn init(x: isize, y: isize): ScreenPoint;
}

export enum UIKeyCapRendering {
    UnixLong,
    Emacs,
    AppleSymbols,
    WindowsLong,
    WindowsSymbols
}

export class KeyboardLedStatus {
    bits: u8,
    fn empty(): KeyboardLedStatus;
    fn fromBits(bits: u8): KeyboardLedStatus;
    fn contains(mask: u8): bool;
    fn isEmpty(): bool;
    fn insert(_: auto, mask: u8);
    fn remove(_: auto, mask: u8);
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class ModifierToStringArgs {
    separator: &[]u8,
    want_none: bool,
    ui_key_cap_rendering: UIKeyCapRendering?,
    fn defaultArgs(): ModifierToStringArgs;
}

export class Modifiers {
    bits: u16,
    fn empty(): Modifiers;
    fn fromBits(bits: u16): Modifiers;
    fn isEmpty(): bool;
    fn contains(mask: u16): bool;
    fn intersects(mask: u16): bool;
    fn with(mask: u16): Modifiers;
    fn without(mask: u16): Modifiers;
    fn eql(other: Modifiers): bool;
    fn encodeXterm(): u8;
    fn removePositionalMods(): Modifiers;
    fn fromStr(s: &[]u8): !Modifiers;
    fn toStringWithSeparator(alloc: std.mem.Allocator, args: ModifierToStringArgs): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class KittyKeyboardFlags {
    bits: u16,
    fn empty(): KittyKeyboardFlags;
    fn fromBits(bits: u16): KittyKeyboardFlags;
    fn contains(mask: u16): bool;
    fn with(mask: u16): KittyKeyboardFlags;
}

export class WindowDecorations {
    bits: u8,
    fn defaultDecorations(): WindowDecorations;
    fn fromBits(bits: u8): WindowDecorations;
    fn contains(mask: u8): bool;
    fn eql(other: WindowDecorations): bool;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn fromStr(s: &[]u8): !WindowDecorations;
}

export enum IntegratedTitleButton {
    Hide,
    Maximize,
    Close
}

export enum IntegratedTitleButtonAlignment {
    Right,
    Left
}

export enum IntegratedTitleButtonStyle {
    Windows,
    Gnome,
    MacOsNative
}

export class MouseButtons {
    bits: u8,
    fn empty(): MouseButtons;
    fn fromBits(bits: u8): MouseButtons;
    fn contains(mask: u8): bool;
}

export enum MousePress {
    Left,
    Right,
    Middle
}

export enum MouseEventKindTag {
    Move,
    Press,
    Release,
    VertWheel,
    HorzWheel
}

export class MouseEventKind {
    tag: MouseEventKindTag,
    button: MousePress,
    wheel_delta: i16,
    fn move(): MouseEventKind;
    fn press(btn: MousePress): MouseEventKind;
    fn release(btn: MousePress): MouseEventKind;
    fn vertWheel(delta: i16): MouseEventKind;
    fn horzWheel(delta: i16): MouseEventKind;
}

export class MouseEvent {
    kind: MouseEventKind,
    coords: Point,
    screen_coords: ScreenPoint,
    mouse_buttons: MouseButtons,
    modifiers: Modifiers,
}

export class Handled {
    flag: std.atomic.Value(bool),
    fn init(): Handled;
    fn setHandled(_: auto);
    fn isHandled(): bool;
}

export enum KeyCodeKind {
    Char,
    Composed,
    RawCode,
    Physical,
    Numpad,
    Function,
    Hyper,
    Super,
    Meta,
    Cancel,
    Clear,
    Shift,
    LeftShift,
    RightShift,
    Control,
    LeftControl,
    RightControl,
    Alt,
    LeftAlt,
    RightAlt,
    Pause,
    CapsLock,
    VoidSymbol,
    PageUp,
    PageDown,
    End,
    Home,
    LeftArrow,
    RightArrow,
    UpArrow,
    DownArrow,
    Select,
    Print,
    Execute,
    PrintScreen,
    Insert,
    Help,
    LeftWindows,
    RightWindows,
    Applications,
    Sleep,
    Multiply,
    Add,
    Separator,
    Subtract,
    Decimal,
    Divide,
    NumLock,
    ScrollLock,
    Copy,
    Cut,
    Paste,
    BrowserBack,
    BrowserForward,
    BrowserRefresh,
    BrowserStop,
    BrowserSearch,
    BrowserFavorites,
    BrowserHome,
    VolumeMute,
    VolumeDown,
    VolumeUp,
    MediaNextTrack,
    MediaPrevTrack,
    MediaStop,
    MediaPlayPause,
    ApplicationLeftArrow,
    ApplicationRightArrow,
    ApplicationUpArrow,
    ApplicationDownArrow,
    KeyPadHome,
    KeyPadEnd,
    KeyPadPageUp,
    KeyPadPageDown,
    KeyPadBegin
}

export class NormalizedKey {
    key: KeyCode,
    modifiers: Modifiers,
}

export class KeyCode {
    kind: KeyCodeKind,
    char_val: u32,
    composed_val: &[]u8,
    raw_val: u32,
    phys_val: PhysKeyCode,
    num_val: u8,
    fn named(kind: KeyCodeKind): KeyCode;
    fn fromChar(c: u32): KeyCode;
    fn fromRawCode(raw: u32): KeyCode;
    fn fromPhysical(p: PhysKeyCode): KeyCode;
    fn fromNumpad(n: u8): KeyCode;
    fn fromFunction(n: u8): KeyCode;
    fn composed(s: &[]u8): KeyCode;
    fn eql(other: KeyCode): bool;
    fn isModifier(): bool;
    fn normalizeShift(modifiers: Modifiers): NormalizedKey;
    fn toPhys(): PhysKeyCode?;
    fn fromStr(s: &[]u8): !KeyCode;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn physToKeyCode(phys: PhysKeyCode): KeyCode;
export fn normalizeShiftKey(key: KeyCode, modifiers: Modifiers): NormalizedKey;
export fn isAsciiControl(c: u32): u32?;
export fn normalizeCtrlKey(key: KeyCode, modifiers: Modifiers): NormalizedKey;
export fn usLayoutUnshift(c: u32): u32;
export fn ctrlMapping(c: u32): u32?;
export class RawKeyEvent {
    key: KeyCode,
    modifiers: Modifiers,
    leds: KeyboardLedStatus,
    phys_code: PhysKeyCode?,
    raw_code: u32,
    scan_code: u32,
    repeat_count: u16,
    key_is_down: bool,
    handled: Handled,
    fn init(key: KeyCode, modifiers: Modifiers, key_is_down: bool): RawKeyEvent;
    fn setHandled(_: auto);
    fn isHandled(): bool;
    fn kittyFunctionCode(): u32?;
}

export fn csiUEncode(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), c_in: u32, mods: Modifiers): !void;
export class KeyEvent {
    key: KeyCode,
    modifiers: Modifiers,
    leds: KeyboardLedStatus,
    repeat_count: u16,
    key_is_down: bool,
    raw: RawKeyEvent?,
    win32_uni_char: u32?,
    fn init(key: KeyCode, modifiers: Modifiers, key_is_down: bool): KeyEvent;
    fn normalizeShift(_: auto);
    fn normalizeCtrl(_: auto);
    fn resurfacePositionalModifierKey(_: auto);
    fn encodeWin32InputMode(alloc: std.mem.Allocator): !([]u8)?;
    fn encodeKitty(alloc: std.mem.Allocator, flags: KittyKeyboardFlags): ![]u8;
}

