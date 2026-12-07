// Types and environment resolution for gix-prompt
const std = @import("std");

pub const PromptError = error {
    TerminalPromptsDisabled,
    UnsupportedPlatform,
    TtyIoFailed,
    TerminalConfigurationFailed,
    InvalidUtf8,
    OutOfMemory,
};

/// The way the user is prompted.
pub enum Mode {
    visible,
    hidden,
    disable,
}

/// Environment snapshot used by `Options.applyEnvironmentWith`.
pub struct PromptEnv {
    pub git_askpass: ([]const u8)? = null,
    pub ssh_askpass: ([]const u8)? = null,
    pub git_terminal_prompt: ([]const u8)? = null,

    pub static fn fromProcess(): PromptEnv {
        return PromptEnv {
            git_askpass: getEnvSlice("GIT_ASKPASS"),
            ssh_askpass: getEnvSlice("SSH_ASKPASS"),
            git_terminal_prompt: getEnvSlice("GIT_TERMINAL_PROMPT"),
        };
    }
}

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    return std.mem.span(raw);
}

/// Parse a Git config boolean value (matching `gix_config_value::Boolean`).
pub fn parseGitBoolean(raw: []const u8): bool? {
    if (raw.len == 0) return false;
    if (std.ascii.eqlIgnoreCase(raw, "true") || std.ascii.eqlIgnoreCase(raw, "yes") ||
        std.ascii.eqlIgnoreCase(raw, "on") || std.mem.eql(u8, raw, "1")) return true;
    if (std.ascii.eqlIgnoreCase(raw, "false") || std.ascii.eqlIgnoreCase(raw, "no") ||
        std.ascii.eqlIgnoreCase(raw, "off") || std.mem.eql(u8, raw, "0")) return false;
    return null;
}

/// The options used in `ask()`.
pub struct Options {
    pub askpass: ([]const u8)? = null,
    pub mode: Mode = .hidden,

    pub fn applyEnvironment(use_git_askpass: bool, use_ssh_askpass: bool, use_git_terminal_prompt: bool): Options {
        return _.applyEnvironmentWith(PromptEnv.fromProcess(), use_git_askpass, use_ssh_askpass, use_git_terminal_prompt);
    }

    pub fn applyEnvironmentWith(env: PromptEnv, use_git_askpass: bool, use_ssh_askpass: bool, use_git_terminal_prompt: bool): Options {
        let out = Options { askpass: _.askpass, mode: _.mode };
        if (use_git_askpass) {
            if (ap := env.git_askpass) out.askpass = ap;
        }
        if (out.askpass == null && use_ssh_askpass) {
            if (ap := env.ssh_askpass) out.askpass = ap;
        }
        if (use_git_terminal_prompt) {
            if (val := env.git_terminal_prompt) {
                if (allow := parseGitBoolean(val)) {
                    if (!allow) out.mode = .disable;
                }
            }
        }
        return out;
    }
}
