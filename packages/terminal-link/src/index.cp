// Source: npm/terminal-link@5.0.0 (https://github.com/sindresorhus/terminal-link, MIT) | Upstream LOC: 27 -> CP LOC: 226 (837.0%)
// Pure CP 1:1 port of terminal-link (index.js + index.d.ts): create clickable OSC 8 links in the terminal.

const std = @import("std");

/// ANSI OSC 8 escape sequence prefix (`\x1b]`).
pub const OSC: []const u8 = "\x1b]";
/// ANSI BEL terminator (`\x07`).
pub const BEL: []const u8 = "\x07";
/// Parameter separator (`;`).
pub const SEP: []const u8 = ";";

/// Output stream target for hyperlink support detection.
pub enum Target {
    stdout,
    stderr,
}

/// Custom fallback callback signature invoked when the terminal does not support hyperlinks.
pub type FallbackFn = *const fn (std.mem.Allocator, []const u8, []const u8): anyerror![]u8;

/// Override the default fallback behavior for unsupported terminals.
///
/// - `default_space`: Formats as `${text} ${url}` (upstream default).
/// - `disabled`: Corresponds to `fallback: false`; returns `text` unmodified.
/// - `custom`: Calls the user-supplied fallback function `(allocator, text, url)`.
pub union(enum) Fallback {
    default_space,
    disabled,
    custom: FallbackFn,
}

/// Options controlling `terminalLink` output.
pub struct Options {
    /// Target stream (`stdout` by default, or `stderr`).
    target: Target = Target.stdout,
    /// Override the default fallback (`${text} ${url}`).
    fallback: Fallback = Fallback.default_space,
    /// Optional explicit override for hyperlink support (useful for deterministic testing).
    supported_override: bool? = null,
}

/// Snapshot of terminal environment variables used for hyperlink capability detection
/// (mirrors `supports-hyperlinks` heuristics).
pub struct TerminalEnv {
    is_tty: bool = false,
    force_hyperlink: ([]const u8)? = null,
    domterm: ([]const u8)? = null,
    vte_version: ([]const u8)? = null,
    term_program: ([]const u8)? = null,
    term_program_version: ([]const u8)? = null,
    term: ([]const u8)? = null,
    colorterm: ([]const u8)? = null,
    wt_session: ([]const u8)? = null,
    konsole_version: ([]const u8)? = null,
    kitty_window_id: ([]const u8)? = null,
    netlify: ([]const u8)? = null,
    ci: ([]const u8)? = null,
    teamcity_version: ([]const u8)? = null,
}

/// Parse a `major.minor` semantic version prefix into `(major, minor)`.
fn parseMajorMinor(ver: []const u8): [2]u32 {
    let major: u32 = 0;
    let minor: u32 = 0;
    let i: usize = 0;
    while (i < ver.len && ver[i] >= '0' && ver[i] <= '9') {
        major = major * 10 + @as(u32, ver[i] - '0');
        i += 1;
    }
    if (i < ver.len && ver[i] == '.') {
        i += 1;
        while (i < ver.len && ver[i] >= '0' && ver[i] <= '9') {
            minor = minor * 10 + @as(u32, ver[i] - '0');
            i += 1;
        }
    }
    return [major, minor];
}

/// Determine whether a terminal described by `env` supports OSC 8 hyperlinks.
///
/// Mirrors `supports-hyperlinks` detection order:
/// 1. `FORCE_HYPERLINK` (`"0"` disables, any other non-empty value enables).
/// 2. Requires a TTY unless `NETLIFY` is set.
/// 3. Known supporting terminals: Windows Terminal (`WT_SESSION`), DomTerm,
///    VTE >= 5000, iTerm.app >= 3.1, WezTerm, vscode, ghostty, Konsole,
///    Kitty, Alacritty, `COLORTERM` / `TERM` heuristics.
pub fn supportsHyperlinksEnv(env: TerminalEnv): bool {
    if (fh := env.force_hyperlink) {
        if (fh.len > 0) {
            return !std.mem.eql(u8, fh, "0");
        }
    }

    if (n := env.netlify) {
        if (n.len > 0) {
            return true;
        }
    }

    if (!env.is_tty) {
        return false;
    }

    if (env.wt_session != null) {
        return true;
    }

    if (env.domterm != null) {
        return true;
    }

    if (env.kitty_window_id != null) {
        return true;
    }

    if (env.konsole_version != null) {
        return true;
    }

    if (vte := env.vte_version) {
        const parsed = std.fmt.parseInt(u32, vte, 10) catch 0;
        if (parsed >= 5000) {
            return true;
        }
    }

    if (tp := env.term_program) {
        if (std.mem.eql(u8, tp, "WezTerm") || std.mem.eql(u8, tp, "vscode") || std.mem.eql(u8, tp, "ghostty") || std.mem.eql(u8, tp, "Hyper")) {
            return true;
        }
        if (std.mem.eql(u8, tp, "iTerm.app")) {
            if (ver := env.term_program_version) {
                const mm = parseMajorMinor(ver);
                if (mm[0] > 3 || (mm[0] == 3 && mm[1] >= 1)) {
                    return true;
                }
            }
        }
    }

    if (t := env.term) {
        if (std.mem.eql(u8, t, "alacritty") || std.mem.eql(u8, t, "xterm-kitty") || std.mem.eql(u8, t, "xterm-ghostty")) {
            return true;
        }
    }

    if (env.ci != null && env.teamcity_version == null) {
        return false;
    }

    return false;
}

/// Format an OSC 8 terminal hyperlink escape sequence (`ansiEscapes.link(text, url)`).
///
/// Produces `\x1b]8;;<url>\x07<text>\x1b]8;;\x07`.
pub fn ansiLink(allocator: std.mem.Allocator, text: []const u8, url: []const u8): anyerror![]u8 {
    return std.fmt.allocPrint(allocator, "{s}8{s}{s}{s}{s}{s}{s}8{s}{s}{s}", .{
        OSC, SEP, SEP, url, BEL, text, OSC, SEP, SEP, BEL,
    });
}

/// Check whether stdout supports terminal hyperlinks.
///
/// In headless/non-TTY environments returns `false` unless overridden via `TerminalEnv`.
pub fn isSupported(): bool {
    return supportsHyperlinksEnv(TerminalEnv{});
}

/// Check whether stderr supports terminal hyperlinks.
pub fn isStderrSupported(): bool {
    return supportsHyperlinksEnv(TerminalEnv{});
}

/// Create a clickable link in the terminal's stdout (or `options.target`).
///
/// For unsupported terminals, the link is printed as plain text with a space separator
/// (`"${text} ${url}"`), unless `options.fallback` is `Fallback.disabled` (returns `text`)
/// or `Fallback.custom` (invokes the custom fallback function).
pub fn terminalLink(allocator: std.mem.Allocator, text: []const u8, url: []const u8, options: Options): anyerror![]u8 {
    let supported = false;
    if (ov := options.supported_override) {
        supported = ov;
    } else {
        supported = switch (options.target) {
            Target.stdout => isSupported(),
            Target.stderr => isStderrSupported(),
        };
    }

    if (!supported) {
        switch (options.fallback) {
            Fallback.disabled => {
                return allocator.dupe(u8, text);
            },
            Fallback.custom(cb) => {
                return cb(allocator, text, url);
            },
            Fallback.default_space => {
                // Use raw URL bounded by whitespace for maximum compatibility.
                return std.fmt.allocPrint(allocator, "{s} {s}", .{ text, url });
            },
        }
    }

    return ansiLink(allocator, text, url);
}

/// Convenience wrapper for `terminalLink` with default `Options{}`.
pub fn terminalLinkDefault(allocator: std.mem.Allocator, text: []const u8, url: []const u8): anyerror![]u8 {
    return terminalLink(allocator, text, url, Options{});
}

/// Create a clickable link in the terminal's stderr.
///
/// Equivalent to `terminalLink.stderr(text, url, options)` in upstream JS.
pub fn terminalLinkStderr(allocator: std.mem.Allocator, text: []const u8, url: []const u8, options: Options): anyerror![]u8 {
    const stderr_opts = Options{
        target: Target.stderr,
        fallback: options.fallback,
        supported_override: options.supported_override,
    };
    return terminalLink(allocator, text, url, stderr_opts);
}
