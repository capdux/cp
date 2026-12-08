// goblin/src/options.cp — Unified parsing options used across ELF/PE/Mach-O

/// Binary parsing mode.
pub enum ParseMode {
    /// Fail on malformed data.
    Strict,
    /// Attempt to recover on malformed data.
    Permissive,

    pub fn isPermissive(): bool {
        return _ == ParseMode.Permissive;
    }

    pub fn isStrict(): bool {
        return _ == ParseMode.Strict;
    }

    pub static fn defaultMode(): ParseMode {
        return ParseMode.Strict;
    }
}

/// Common parsing options across ELF, PE, and Mach-O.
pub struct ParseOptions {
    /// Selected parsing mode.
    pub parse_mode: ParseMode;

    pub static fn init(): ParseOptions {
        return ParseOptions{ parse_mode: ParseMode.Strict };
    }

    pub static fn defaultOptions(): ParseOptions {
        return ParseOptions{ parse_mode: ParseMode.Strict };
    }

    pub static fn permissive(): ParseOptions {
        return ParseOptions{ parse_mode: ParseMode.Permissive };
    }

    pub static fn strict(): ParseOptions {
        return ParseOptions{ parse_mode: ParseMode.Strict };
    }

    pub fn withParseMode(mode: ParseMode): ParseOptions {
        return ParseOptions{ parse_mode: mode };
    }

    pub fn isPermissive(): bool {
        return _.parse_mode.isPermissive();
    }

    pub fn isStrict(): bool {
        return _.parse_mode.isStrict();
    }
}

/// Helper to recover a default value when permissive mode is enabled.
pub fn orPermissiveValue(comptime T: type, res: anyerror!T, permissive: bool, fallback: T): anyerror!T {
    return res catch |e| {
        if (permissive) {
            return fallback;
        }
        return e;
    };
}
