const std = @import("std");

pub struct ColorSupport {
    level: u8;
    has_basic: bool;
    has_256: bool;
    has_16m: bool;

    pub static fn fromLevel(level: u8): ColorSupport {
        return ColorSupport {
            level: level,
            has_basic: level >= 1,
            has_256: level >= 2,
            has_16m: level >= 3,
        };
    }

    pub fn isSupported(): bool {
        return _.level > 0;
    }
}

pub struct EnvEntry { key: []const u8; value: []const u8; }

pub struct DetectOptions {
    argv: []const []const u8 = &.{};
    env: []const EnvEntry = &.{};
    is_tty: bool = true;
    is_windows: bool = false;
}

pub fn hasFlag(flag: []const u8, argv: []const []const u8): bool {
    let terminator_pos: usize = argv.len;
    for (i of 0..argv.len) {
        if (std.mem.eql(u8, argv[i], "--")) {
            terminator_pos = i;
            break;
        }
    }
    const prefix: []const u8 = if (std.mem.startsWith(u8, flag, "-")) "" else if (flag.len == 1) "-" else "--";
    for (i of 0..terminator_pos) {
        const arg = argv[i];
        if (arg.len == prefix.len + flag.len && std.mem.startsWith(u8, arg, prefix) && std.mem.endsWith(u8, arg, flag)) {
            return true;
        }
    }
    return false;
}

fn envGet(env: []const EnvEntry, key: []const u8): ([]const u8)? {
    for (entry of env) {
        if (std.mem.eql(u8, entry.key, key)) return entry.value;
    }
    return null;
}

fn envHas(env: []const EnvEntry, key: []const u8): bool {
    return envGet(env, key) != null;
}

fn envForceColor(env: []const EnvEntry): u8? {
    const val = envGet(env, "FORCE_COLOR") orelse return null;
    if (val.len == 0) return 1;
    if (std.mem.eql(u8, val, "true")) return 1;
    if (std.mem.eql(u8, val, "false")) return 0;
    const parsed = std.fmt.parseInt(u8, val, 10) catch return 1;
    return if (parsed > 3) 3 else parsed;
}

pub fn supportsColorLevel(opts: DetectOptions): u8 {
    let flag_force: u8? = null;
    if (hasFlag("no-color", opts.argv) || hasFlag("no-colors", opts.argv) || hasFlag("color=false", opts.argv)) {
        flag_force = 0;
    } else if (hasFlag("color", opts.argv) || hasFlag("colors", opts.argv) || hasFlag("color=true", opts.argv) || hasFlag("color=always", opts.argv)) {
        flag_force = 1;
    }

    const force = flag_force orelse envForceColor(opts.env);
    if (f := force) {
        if (f == 0) return 0;
    }
    if (hasFlag("color=16m", opts.argv) || hasFlag("color=full", opts.argv) || hasFlag("color=truecolor", opts.argv)) {
        return 3;
    }
    if (hasFlag("color=256", opts.argv)) return 2;

    if (envHas(opts.env, "NO_COLOR") && force == null) return 0;
    if (!opts.is_tty && force == null) return 0;

    const min_level: u8 = force orelse 0;
    if (term := envGet(opts.env, "TERM")) {
        if (std.mem.eql(u8, term, "dumb")) return min_level;
    }
    if (opts.is_windows) return if (min_level > 1) min_level else 1;

    if (envHas(opts.env, "CI")) {
        if (envHas(opts.env, "TRAVIS") || envHas(opts.env, "CIRCLECI") || envHas(opts.env, "APPVEYOR") || envHas(opts.env, "GITLAB_CI")) {
            return 1;
        }
        if (ci_name := envGet(opts.env, "CI_NAME")) {
            if (std.mem.eql(u8, ci_name, "codeship")) return 1;
        }
        return min_level;
    }

    if (ct := envGet(opts.env, "COLORTERM")) {
        if (std.mem.eql(u8, ct, "truecolor") || std.mem.eql(u8, ct, "24bit")) return 3;
    }
    if (tp := envGet(opts.env, "TERM_PROGRAM")) {
        if (std.mem.eql(u8, tp, "iTerm.app")) return 3;
        if (std.mem.eql(u8, tp, "Apple_Terminal")) return 2;
    }
    if (term := envGet(opts.env, "TERM")) {
        if (std.mem.endsWith(u8, term, "-256color") || std.mem.endsWith(u8, term, "-256")) return 2;
        if (std.mem.indexOf(u8, term, "xterm") != null || std.mem.indexOf(u8, term, "screen") != null ||
            std.mem.indexOf(u8, term, "vt100") != null || std.mem.indexOf(u8, term, "color") != null ||
            std.mem.indexOf(u8, term, "ansi") != null || std.mem.indexOf(u8, term, "cygwin") != null ||
            std.mem.indexOf(u8, term, "linux") != null) {
            return 1;
        }
    }
    if (envHas(opts.env, "COLORTERM")) return 1;
    return min_level;
}

pub fn supportsColor(opts: DetectOptions): ColorSupport {
    return ColorSupport.fromLevel(supportsColorLevel(opts));
}
