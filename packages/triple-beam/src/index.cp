// Source: npm/triple-beam@1.4.1 (https://github.com/winstonjs/triple-beam, MIT) | Upstream LOC: 194 -> CP LOC: 192 (99.0%)
const std = @import("std");

/// Shareable symbol constant matching JS `Symbol.for(key)` semantics.
pub struct BeamSymbol {
    pub key: string,

    pub static fn forKey(key: string): BeamSymbol {
        return BeamSymbol { key: key };
    }

    pub fn eql(other: BeamSymbol): bool {
        return std.mem.eql(u8, _.key, other.key);
    }

    pub fn description(): string {
        return _.key;
    }
}

/// Non-enumerable / semi-hidden level identifier to allow the readable
/// level property to be mutable for operations like colorization.
pub const LEVEL: BeamSymbol = BeamSymbol { key: "level" };

/// Non-enumerable / semi-hidden message identifier to allow the final
/// message property to not have side effects on another.
pub const MESSAGE: BeamSymbol = BeamSymbol { key: "message" };

/// Non-enumerable / semi-hidden splat identifier to allow the extracted
/// splat property to be hidden.
pub const SPLAT: BeamSymbol = BeamSymbol { key: "splat" };

/// Single logging level entry pairing a level name with its numeric severity.
pub struct LevelEntry {
    pub name: string,
    pub value: u8,
}

/// Single logging color entry pairing a level name with its ANSI color name.
pub struct ColorEntry {
    pub name: string,
    pub color: string,
}

/// Logging configuration preset containing ordered level severities and colors.
pub struct LogConfig {
    pub levels: []const LevelEntry,
    pub colors: []const ColorEntry,

    pub fn levelOf(name: string): u8? {
        for (i of 0.._.levels.len) {
            if (std.mem.eql(u8, _.levels[i].name, name)) {
                return _.levels[i].value;
            }
        }
        return null;
    }

    pub fn colorOf(name: string): string? {
        for (i of 0.._.colors.len) {
            if (std.mem.eql(u8, _.colors[i].name, name)) {
                return _.colors[i].color;
            }
        }
        return null;
    }

    pub fn hasLevel(name: string): bool {
        return _.levelOf(name) != null;
    }

    pub fn levelCount(): usize {
        return _.levels.len;
    }

    pub fn colorCount(): usize {
        return _.colors.len;
    }

    pub fn levelNameByValue(val: u8): string? {
        for (i of 0.._.levels.len) {
            if (_.levels[i].value == val) {
                return _.levels[i].name;
            }
        }
        return null;
    }
}

/// Default levels for the CLI configuration (config/cli.js).
pub const CLI_LEVELS: [10]LevelEntry = [
    LevelEntry { name: "error", value: 0 },
    LevelEntry { name: "warn", value: 1 },
    LevelEntry { name: "help", value: 2 },
    LevelEntry { name: "data", value: 3 },
    LevelEntry { name: "info", value: 4 },
    LevelEntry { name: "debug", value: 5 },
    LevelEntry { name: "prompt", value: 6 },
    LevelEntry { name: "verbose", value: 7 },
    LevelEntry { name: "input", value: 8 },
    LevelEntry { name: "silly", value: 9 },
];

/// Default colors for the CLI configuration (config/cli.js).
pub const CLI_COLORS: [10]ColorEntry = [
    ColorEntry { name: "error", color: "red" },
    ColorEntry { name: "warn", color: "yellow" },
    ColorEntry { name: "help", color: "cyan" },
    ColorEntry { name: "data", color: "grey" },
    ColorEntry { name: "info", color: "green" },
    ColorEntry { name: "debug", color: "blue" },
    ColorEntry { name: "prompt", color: "grey" },
    ColorEntry { name: "verbose", color: "cyan" },
    ColorEntry { name: "input", color: "grey" },
    ColorEntry { name: "silly", color: "magenta" },
];

/// Default levels for the npm configuration (config/npm.js).
pub const NPM_LEVELS: [7]LevelEntry = [
    LevelEntry { name: "error", value: 0 },
    LevelEntry { name: "warn", value: 1 },
    LevelEntry { name: "info", value: 2 },
    LevelEntry { name: "http", value: 3 },
    LevelEntry { name: "verbose", value: 4 },
    LevelEntry { name: "debug", value: 5 },
    LevelEntry { name: "silly", value: 6 },
];

/// Default colors for the npm configuration (config/npm.js).
pub const NPM_COLORS: [7]ColorEntry = [
    ColorEntry { name: "error", color: "red" },
    ColorEntry { name: "warn", color: "yellow" },
    ColorEntry { name: "info", color: "green" },
    ColorEntry { name: "http", color: "green" },
    ColorEntry { name: "verbose", color: "cyan" },
    ColorEntry { name: "debug", color: "blue" },
    ColorEntry { name: "silly", color: "magenta" },
];

/// Default levels for the syslog configuration (config/syslog.js).
pub const SYSLOG_LEVELS: [8]LevelEntry = [
    LevelEntry { name: "emerg", value: 0 },
    LevelEntry { name: "alert", value: 1 },
    LevelEntry { name: "crit", value: 2 },
    LevelEntry { name: "error", value: 3 },
    LevelEntry { name: "warning", value: 4 },
    LevelEntry { name: "notice", value: 5 },
    LevelEntry { name: "info", value: 6 },
    LevelEntry { name: "debug", value: 7 },
];

/// Default colors for the syslog configuration (config/syslog.js).
pub const SYSLOG_COLORS: [8]ColorEntry = [
    ColorEntry { name: "emerg", color: "red" },
    ColorEntry { name: "alert", color: "yellow" },
    ColorEntry { name: "crit", color: "red" },
    ColorEntry { name: "error", color: "red" },
    ColorEntry { name: "warning", color: "red" },
    ColorEntry { name: "notice", color: "yellow" },
    ColorEntry { name: "info", color: "green" },
    ColorEntry { name: "debug", color: "blue" },
];

/// Config set for CLI logging levels.
pub const cli: LogConfig = LogConfig { levels: &CLI_LEVELS, colors: &CLI_COLORS };

/// Config set for npm logging levels.
pub const npm: LogConfig = LogConfig { levels: &NPM_LEVELS, colors: &NPM_COLORS };

/// Config set for RFC5424 syslog logging levels.
pub const syslog: LogConfig = LogConfig { levels: &SYSLOG_LEVELS, colors: &SYSLOG_COLORS };

/// Aggregated standard configurations for winston@3 (config/index.js).
pub struct Configs {
    pub cli: LogConfig,
    pub npm: LogConfig,
    pub syslog: LogConfig,

    pub fn byName(name: string): LogConfig? {
        if (std.mem.eql(u8, name, "cli")) return _.cli;
        if (std.mem.eql(u8, name, "npm")) return _.npm;
        if (std.mem.eql(u8, name, "syslog")) return _.syslog;
        return null;
    }
}

/// Standard triple-beam configs export (`configs.cli`, `configs.npm`, `configs.syslog`).
pub const configs: Configs = Configs {
    cli: cli,
    npm: npm,
    syslog: syslog,
};
