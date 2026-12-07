// Type definitions for CP

export enum Target {
    stdout,
    stderr
}

export union Fallback {
    default_space: void,
    disabled: void,
    custom: FallbackFn,
}

export class Options {
    target: Target,
    fallback: Fallback,
    supported_override: bool?,
}

export class TerminalEnv {
    is_tty: bool,
    force_hyperlink: (&[]u8)?,
    domterm: (&[]u8)?,
    vte_version: (&[]u8)?,
    term_program: (&[]u8)?,
    term_program_version: (&[]u8)?,
    term: (&[]u8)?,
    colorterm: (&[]u8)?,
    wt_session: (&[]u8)?,
    konsole_version: (&[]u8)?,
    kitty_window_id: (&[]u8)?,
    netlify: (&[]u8)?,
    ci: (&[]u8)?,
    teamcity_version: (&[]u8)?,
}

export fn parseMajorMinor(ver: &[]u8): [2]u32;
export fn supportsHyperlinksEnv(env: TerminalEnv): bool;
export fn ansiLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;
export fn isSupported(): bool;
export fn isStderrSupported(): bool;
export fn terminalLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;
export fn terminalLinkDefault(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;
export fn terminalLinkStderr(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;
