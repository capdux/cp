// Source: crates.io/supports-hyperlinks@3.2.0 (https://github.com/zkat/supports-hyperlinks, Apache-2.0) | Upstream LOC: 67 -> CP LOC: 130 (194.0%)

//! Detects whether a terminal supports rendering hyperlinks (OSC 8).
//!
//! 1:1 port of `crates.io/supports-hyperlinks@3.2.0`.

const std = @import("std");

/// Possible stream sources.
pub enum Stream {
    Stdout,
    Stderr,
}

/// Snapshot of environment variables inspected by `supportsHyperlinksWithEnv`.
pub struct HyperlinkEnv {
    pub force_hyperlink: ([]const u8)? = null,
    pub domterm: ([]const u8)? = null,
    pub vte_version: ([]const u8)? = null,
    pub term_program: ([]const u8)? = null,
    pub term: ([]const u8)? = null,
    pub colorterm: ([]const u8)? = null,
    pub wt_session: ([]const u8)? = null,
    pub konsole_version: ([]const u8)? = null,

    /// Reads all relevant environment variables from the current process environment.
    pub static fn fromProcess() -> HyperlinkEnv {
        return HyperlinkEnv {
            force_hyperlink: getEnv("FORCE_HYPERLINK"),
            domterm: getEnv("DOMTERM"),
            vte_version: getEnv("VTE_VERSION"),
            term_program: getEnv("TERM_PROGRAM"),
            term: getEnv("TERM"),
            colorterm: getEnv("COLORTERM"),
            wt_session: getEnv("WT_SESSION"),
            konsole_version: getEnv("KONSOLE_VERSION"),
        };
    }
}

fn getEnv(name: [*:0]const u8) -> ([]const u8)? {
    if (ptr := std.c.getenv(name)) {
        return std.mem.span(ptr);
    }
    return null;
}

/// Returns `true` if the given environment snapshot indicates terminal hyperlink support.
pub fn supportsHyperlinksWithEnv(env: HyperlinkEnv) -> bool {
    // Hyperlinks can be forced through this env var.
    if (arg := env.force_hyperlink) {
        const trimmed = std.mem.trim(u8, arg, " \t\r\n");
        return !std.mem.eql(u8, trimmed, "0");
    }

    if (env.domterm != null) {
        // DomTerm
        return true;
    }

    if (version_str := env.vte_version) {
        // VTE-based terminals above v0.50 (Gnome Terminal, Guake, ROXTerm, etc)
        const parsed = std.fmt.parseInt(u32, std.mem.trim(u8, version_str, " \t\r\n"), 10) catch 0;
        if (parsed >= 5000) {
            return true;
        }
    }

    if (program := env.term_program) {
        if (std.mem.eql(u8, program, "Hyper") or
            std.mem.eql(u8, program, "iTerm.app") or
            std.mem.eql(u8, program, "terminology") or
            std.mem.eql(u8, program, "WezTerm") or
            std.mem.eql(u8, program, "vscode") or
            std.mem.eql(u8, program, "ghostty") or
            std.mem.eql(u8, program, "zed"))
        {
            return true;
        }
    }

    if (term := env.term) {
        if (std.mem.eql(u8, term, "xterm-kitty") or
            std.mem.eql(u8, term, "alacritty") or
            std.mem.eql(u8, term, "alacritty-direct"))
        {
            return true;
        }
    }

    if (colorterm := env.colorterm) {
        if (std.mem.eql(u8, colorterm, "xfce4-terminal")) {
            return true;
        }
    }

    // Windows Terminal and Konsole
    return env.wt_session != null or env.konsole_version != null;
}

/// Returns `true` if the current terminal, detected through various environment
/// variables, is known to support hyperlink rendering.
pub fn supports_hyperlinks() -> bool {
    return supportsHyperlinksWithEnv(HyperlinkEnv.fromProcess());
}

/// CamelCase alias for `supports_hyperlinks()`.
pub fn supportsHyperlinks() -> bool {
    return supports_hyperlinks();
}

fn isATty(stream: Stream) -> bool {
    const fd: c_int = switch (stream) {
        .Stdout => 1,
        .Stderr => 2,
    };
    return std.c.isatty(fd) != 0;
}

/// Testable version of `on()` accepting an explicit environment and TTY flag.
pub fn onWithEnv(env: HyperlinkEnv, is_tty: bool) -> bool {
    return (env.force_hyperlink != null or is_tty) and supportsHyperlinksWithEnv(env);
}

/// Returns `true` if `stream` is a TTY, and the current terminal
/// `supports_hyperlinks`.
pub fn on(stream: Stream) -> bool {
    const env = HyperlinkEnv.fromProcess();
    return (env.force_hyperlink != null or isATty(stream)) and supportsHyperlinksWithEnv(env);
}
