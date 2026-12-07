// Source: crates.io/supports-hyperlinks@3.2.0 (https://github.com/zkat/supports-hyperlinks, Apache-2.0) | Upstream LOC: 67 -> CP LOC: 70 (104.5%)
const std = @import("std");

pub enum Stream { Stdout, Stderr }

pub struct HyperlinkEnv {
    pub force_hyperlink: ([]const u8)? = null,
    pub domterm: ([]const u8)? = null,
    pub vte_version: ([]const u8)? = null,
    pub term_program: ([]const u8)? = null,
    pub term: ([]const u8)? = null,
    pub colorterm: ([]const u8)? = null,
    pub wt_session: ([]const u8)? = null,
    pub konsole_version: ([]const u8)? = null,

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
    if (ptr := std.c.getenv(name)) return std.mem.span(ptr);
    return null;
}

fn inList(val: []const u8, items: []const []const u8) -> bool {
    for (item of items) {
        if (std.mem.eql(u8, val, item)) return true;
    }
    return false;
}

pub fn supportsHyperlinksWithEnv(env: HyperlinkEnv) -> bool {
    if (arg := env.force_hyperlink) return !std.mem.eql(u8, std.mem.trim(u8, arg, " \t\r\n"), "0");
    if (env.domterm != null) return true;
    if (v := env.vte_version) {
        if ((std.fmt.parseInt(u32, std.mem.trim(u8, v, " \t\r\n"), 10) catch 0) >= 5000) return true;
    }
    if (p := env.term_program) {
        const progs: [7][]const u8 = ["Hyper", "iTerm.app", "terminology", "WezTerm", "vscode", "ghostty", "zed"];
        if (inList(p, &progs)) return true;
    }
    if (t := env.term) {
        const terms: [3][]const u8 = ["xterm-kitty", "alacritty", "alacritty-direct"];
        if (inList(t, &terms)) return true;
    }
    if (c := env.colorterm) {
        if (std.mem.eql(u8, c, "xfce4-terminal")) return true;
    }
    return env.wt_session != null or env.konsole_version != null;
}

pub fn supports_hyperlinks() -> bool { return supportsHyperlinksWithEnv(HyperlinkEnv.fromProcess()); }
pub fn supportsHyperlinks() -> bool { return supports_hyperlinks(); }
pub fn onWithEnv(env: HyperlinkEnv, is_tty: bool) -> bool { return (env.force_hyperlink != null or is_tty) and supportsHyperlinksWithEnv(env); }

pub fn on(stream: Stream) -> bool {
    const env = HyperlinkEnv.fromProcess();
    const fd: c_int = if (stream == .Stdout) 1 else 2;
    return (env.force_hyperlink != null or std.c.isatty(fd) != 0) and supportsHyperlinksWithEnv(env);
}
