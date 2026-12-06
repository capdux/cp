// Type definitions for CP

export class KeyEvent {
    key: &[]u8,
    keyCode: u16,
    shiftKey: bool,
    ctrlKey: bool,
    altKey: bool,
    metaKey: bool,
}

export class PlatformFlags {
    mac: bool,
    ie: bool,
}

export fn buildBaseTable(): [256](&[]u8)?;
export fn buildShiftTable(): [256](&[]u8)?;
export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn baseKeyName(code: u16): (&[]u8)?;
export fn shiftKeyName(code: u16): (&[]u8)?;
export fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags): &[]u8;
export fn keyName(event: KeyEvent): &[]u8;
