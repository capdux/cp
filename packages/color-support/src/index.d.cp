// Type definitions for CP

export class ColorSupportResult {
    level: u8,
    hasBasic: bool,
    has256: bool,
    has16m: bool,
    fn none(): ColorSupportResult;
    fn basic(): ColorSupportResult;
    fn color256(): ColorSupportResult;
    fn color16m(): ColorSupportResult;
}

export class ColorSupportEnv {
    TERM: (&[]u8)?,
    COLORTERM: (&[]u8)?,
    TMUX: (&[]u8)?,
    CI: (&[]u8)?,
    TEAMCITY_VERSION: (&[]u8)?,
    TRAVIS: (&[]u8)?,
    TERM_PROGRAM: (&[]u8)?,
    TERM_PROGRAM_VERSION: (&[]u8)?,
}

export class ColorSupportOptions {
    level: u8?,
    alwaysReturn: bool,
    ignoreTTY: bool,
    ignoreDumb: bool,
    ignoreCI: bool,
    isTTY: bool,
    term: (&[]u8)?,
    platform: (&[]u8)?,
    env: ColorSupportEnv,
}

export fn isTruthy(val: (&[]u8)?): bool;
export fn isLegacyITermVersion(ver: &[]u8): bool;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn matchesBasicTerm(term: &[]u8): bool;
export fn hasNone(options: ColorSupportOptions): ColorSupportResult?;
export fn hasBasic(): ColorSupportResult;
export fn has256(): ColorSupportResult;
export fn has16m(): ColorSupportResult;
export fn browserColorSupport(options: ColorSupportOptions): ColorSupportResult?;
export fn colorSupport(options: ColorSupportOptions): ColorSupportResult?;
