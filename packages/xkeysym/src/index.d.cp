// Type definitions for CP

export class KeyCode {
    value: RawKeyCode,
    fn init(v: RawKeyCode): KeyCode;
    fn fromU8(v: u8): KeyCode;
    fn fromU16(v: u16): KeyCode;
    fn raw(): RawKeyCode;
    fn equals(other: KeyCode): bool;
}

export fn lookupKeysymName(raw: RawKeysym): (&[]u8)?;
export fn lookupKeysymFromName(s: &[]u8): RawKeysym?;
export class CasePair {
    upper: Keysym,
    lower: Keysym,
}

export class Keysym {
    value: RawKeysym,
    fn init(v: RawKeysym): Keysym;
    fn noSymbol(): Keysym;
    fn fromName(s: &[]u8): Keysym?;
    fn raw(): RawKeysym;
    fn equals(other: Keysym): bool;
    fn name(): (&[]u8)?;
    fn isKeypadKey(): bool;
    fn isPrivateKeypadKey(): bool;
    fn isCursorKey(): bool;
    fn isPfKey(): bool;
    fn isFunctionKey(): bool;
    fn isMiscFunctionKey(): bool;
    fn isModifierKey(): bool;
    fn keyChar(): u21?;
    fn fromChar(ch: u21): Keysym;
}

export fn convertCase(ks: Keysym): CasePair;
export fn keysym(keycode: KeyCode, column_in: u8, min_keycode: KeyCode, keysyms_per_keycode: u8, keysyms: &[]RawKeysym): Keysym?;
export class KeysymTableA {
}

export class KeysymTableB {
}

export fn keysymToUnicode(ks: u16): u16?;
export fn unicodeToKeysym(ucs: u16): u16?;
export fn keysymNamePart1(raw: u32): (&[]u8)?;
export fn keysymFromNamePart1(s: &[]u8): u32?;
export fn keysymNamePart2(raw: u32): (&[]u8)?;
export fn keysymFromNamePart2(s: &[]u8): u32?;
export fn keysymNamePart3(raw: u32): (&[]u8)?;
export fn keysymFromNamePart3(s: &[]u8): u32?;
