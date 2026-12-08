// CLI argument parsing and test filtering for libtest-mimic.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// Possible values for the `--color` option.
pub enum ColorSetting {
    /// Colorize output if stdout is a tty and tests are run serially (default).
    Auto,
    /// Always colorize output.
    Always,
    /// Never colorize output.
    Never,

    pub static fn defaultValue(): ColorSetting {
        return ColorSetting.Auto;
    }

    pub static fn parse(s: []const u8): ColorSetting? {
        if (eqIgnoreCase(s, "auto")) return ColorSetting.Auto;
        if (eqIgnoreCase(s, "always")) return ColorSetting.Always;
        if (eqIgnoreCase(s, "never")) return ColorSetting.Never;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            ColorSetting.Auto => "auto",
            ColorSetting.Always => "always",
            ColorSetting.Never => "never",
        };
    }
}

/// Possible values for the `-Z` option.
pub enum UnstableFlags {
    UnstableOptions,

    pub static fn parse(s: []const u8): UnstableFlags? {
        if (std.mem.eql(u8, s, "unstable-options")) {
            return UnstableFlags.UnstableOptions;
        }
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            UnstableFlags.UnstableOptions => "unstable-options",
        };
    }
}

/// Possible values for the `--format` option.
pub enum FormatSetting {
    /// One line per test. Output for humans. (default)
    Pretty,
    /// One character per test. Useful for test suites with many tests.
    Terse,
    /// JSON output.
    Json,

    pub static fn defaultValue(): FormatSetting {
        return FormatSetting.Pretty;
    }

    pub static fn parse(s: []const u8): FormatSetting? {
        if (eqIgnoreCase(s, "pretty")) return FormatSetting.Pretty;
        if (eqIgnoreCase(s, "terse")) return FormatSetting.Terse;
        if (eqIgnoreCase(s, "json")) return FormatSetting.Json;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            FormatSetting.Pretty => "pretty",
            FormatSetting.Terse => "terse",
            FormatSetting.Json => "json",
        };
    }
}

/// Error returned when parsing CLI arguments fails.
pub enum ParseArgsErrorKind {
    HelpRequested,
    UnknownFlag,
    MissingValue,
    InvalidValue,
    ConflictingFlags,
    UnexpectedPositional,
    OutOfMemory,
}

pub struct ParseArgsError {
    pub kind: ParseArgsErrorKind,
    pub detail: []const u8,
}

pub enum ParseArgsResult {
    ok: Arguments,
    err: ParseArgsError,
}

/// Command line arguments mirroring `libtest-mimic::Arguments`.
pub struct Arguments {
    /// Run ignored and non-ignored tests.
    pub include_ignored: bool,
    /// Run only ignored tests.
    pub ignored: bool,
    /// Run tests, but not benchmarks.
    pub run_tests: bool,
    /// Run benchmarks, but not tests.
    pub bench: bool,
    /// Only list all tests and benchmarks.
    pub list: bool,
    /// No-op, ignored (libtest-mimic always runs in no-capture mode).
    pub nocapture: bool,
    /// No-op, ignored.
    pub show_output: bool,
    /// No-op, ignored. Flag only exists for CLI compatibility with libtest.
    pub unstable_flags: UnstableFlags?,
    /// If set, filters are matched exactly rather than by substring.
    pub exact: bool,
    /// If set, display only one character per test instead of one line.
    pub quiet: bool,
    /// Number of threads used for parallel testing.
    pub test_threads: usize?,
    /// Path of the logfile.
    pub logfile: ([]const u8)?,
    /// A list of skip filters.
    pub skip: std.ArrayList([]const u8),
    /// Specifies whether or not to color the output.
    pub color: ColorSetting?,
    /// Specifies the format of the output.
    pub format: FormatSetting?,
    /// Filter string. Only tests which contain this string are run.
    pub filter: ([]const u8)?,

    pub static fn defaultValue(): Arguments {
        return Arguments {
            include_ignored: false,
            ignored: false,
            run_tests: false,
            bench: false,
            list: false,
            nocapture: false,
            show_output: false,
            unstable_flags: null,
            exact: false,
            quiet: false,
            test_threads: null,
            logfile: null,
            skip: std.ArrayList([]const u8).empty,
            color: null,
            format: null,
            filter: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.skip.deinit(alloc);
    }

    /// Returns usage/help text matching libtest-mimic's clap template.
    pub static fn helpText(): []const u8 {
        return "USAGE: [OPTIONS] [FILTER]\n\n" ++
            "ARGS:\n" ++
            "  [FILTER]  The FILTER string is tested against the name of all tests\n\n" ++
            "OPTIONS:\n" ++
            "      --include-ignored          Run ignored tests\n" ++
            "      --ignored                  Run ignored tests\n" ++
            "      --test                     Run tests and not benchmarks\n" ++
            "      --bench                    Run benchmarks instead of tests\n" ++
            "      --list                     List all tests and benchmarks\n" ++
            "      --nocapture                No-op (always runs in no-capture mode)\n" ++
            "      --show-output              No-op\n" ++
            "  -Z <UNSTABLE_FLAGS>            Unstable options\n" ++
            "      --exact                    Exactly match filters rather than by substring\n" ++
            "  -q, --quiet                    Display one character per test\n" ++
            "      --test-threads <N>         Number of threads used for parallel testing\n" ++
            "      --logfile <PATH>           Write logs to the specified file\n" ++
            "      --skip <FILTER>            Skip tests whose names contain FILTER\n" ++
            "      --color <auto|always|never> Configure coloring of output\n" ++
            "      --format <pretty|terse|json> Configure formatting of output\n" ++
            "  -h, --help                     Print help\n\n" ++
            "By default, all tests are run in parallel. This can be altered with the\n" ++
            "--test-threads flag when running tests (set it to 1).\n";
    }

    /// Parses CLI arguments from an explicit slice (element 0 is the binary name,
    /// matching `Arguments::from_iter` in Rust).
    pub static fn fromSlice(alloc: std.mem.Allocator, argv: []const []const u8): ParseArgsResult {
        if (argv.len == 0) {
            return ParseArgsResult { ok: Arguments.defaultValue() };
        }
        return Arguments.parseSliceNoBin(alloc, argv[1..]);
    }

    /// Parses CLI arguments where the binary name has already been stripped.
    pub static fn parseSliceNoBin(alloc: std.mem.Allocator, raw_args: []const []const u8): ParseArgsResult {
        let out = Arguments.defaultValue();
        let i: usize = 0;
        let positional_only = false;

        while (i < raw_args.len) {
            const arg = raw_args[i];
            i += 1;

            if (!positional_only && std.mem.eql(u8, arg, "--")) {
                positional_only = true;
                continue;
            }

            if (positional_only || arg.len == 0 || arg[0] != '-') {
                if (out.filter != null) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError {
                            kind: ParseArgsErrorKind.UnexpectedPositional,
                            detail: arg,
                        },
                    };
                }
                out.filter = arg;
                continue;
            }

            if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError {
                        kind: ParseArgsErrorKind.HelpRequested,
                        detail: arg,
                    },
                };
            } else if (std.mem.eql(u8, arg, "--include-ignored")) {
                out.include_ignored = true;
            } else if (std.mem.eql(u8, arg, "--ignored")) {
                out.ignored = true;
            } else if (std.mem.eql(u8, arg, "--test")) {
                out.run_tests = true;
            } else if (std.mem.eql(u8, arg, "--bench")) {
                out.bench = true;
            } else if (std.mem.eql(u8, arg, "--list")) {
                out.list = true;
            } else if (std.mem.eql(u8, arg, "--nocapture")) {
                out.nocapture = true;
            } else if (std.mem.eql(u8, arg, "--show-output")) {
                out.show_output = true;
            } else if (std.mem.eql(u8, arg, "--exact")) {
                out.exact = true;
            } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
                out.quiet = true;
            } else if (std.mem.eql(u8, arg, "-Z")) {
                if (i >= raw_args.len) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "-Z" },
                    };
                }
                const val = raw_args[i];
                i += 1;
                const parsed = UnstableFlags.parse(val);
                if (parsed == null) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.InvalidValue, detail: val },
                    };
                }
                out.unstable_flags = parsed;
            } else if (std.mem.startsWith(u8, arg, "-Z") && arg.len > 2) {
                const val = arg[2..];
                const parsed = UnstableFlags.parse(val);
                if (parsed == null) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.InvalidValue, detail: val },
                    };
                }
                out.unstable_flags = parsed;
            } else if (val := extractOptionValue(arg, "--test-threads", raw_args, &i)) {
                const n = std.fmt.parseInt(usize, val, 10) catch {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.InvalidValue, detail: val },
                    };
                };
                out.test_threads = n;
            } else if (std.mem.eql(u8, arg, "--test-threads")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "--test-threads" },
                };
            } else if (val := extractOptionValue(arg, "--logfile", raw_args, &i)) {
                out.logfile = val;
            } else if (std.mem.eql(u8, arg, "--logfile")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "--logfile" },
                };
            } else if (val := extractOptionValue(arg, "--skip", raw_args, &i)) {
                out.skip.append(alloc, val) catch {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.OutOfMemory, detail: "--skip" },
                    };
                };
            } else if (std.mem.eql(u8, arg, "--skip")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "--skip" },
                };
            } else if (val := extractOptionValue(arg, "--color", raw_args, &i)) {
                const parsed = ColorSetting.parse(val);
                if (parsed == null) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.InvalidValue, detail: val },
                    };
                }
                out.color = parsed;
            } else if (std.mem.eql(u8, arg, "--color")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "--color" },
                };
            } else if (val := extractOptionValue(arg, "--format", raw_args, &i)) {
                const parsed = FormatSetting.parse(val);
                if (parsed == null) {
                    out.deinit(alloc);
                    return ParseArgsResult {
                        err: ParseArgsError { kind: ParseArgsErrorKind.InvalidValue, detail: val },
                    };
                }
                out.format = parsed;
            } else if (std.mem.eql(u8, arg, "--format")) {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.MissingValue, detail: "--format" },
                };
            } else {
                out.deinit(alloc);
                return ParseArgsResult {
                    err: ParseArgsError { kind: ParseArgsErrorKind.UnknownFlag, detail: arg },
                };
            }
        }

        // Validate mutual exclusions matching clap annotations.
        if (out.run_tests && out.bench) {
            out.deinit(alloc);
            return ParseArgsResult {
                err: ParseArgsError {
                    kind: ParseArgsErrorKind.ConflictingFlags,
                    detail: "--test conflicts with --bench",
                },
            };
        }
        if (out.quiet && out.format != null) {
            out.deinit(alloc);
            return ParseArgsResult {
                err: ParseArgsError {
                    kind: ParseArgsErrorKind.ConflictingFlags,
                    detail: "--quiet conflicts with --format",
                },
            };
        }

        return ParseArgsResult { ok: out };
    }

    /// Returns the effective output format taking `--quiet` into account.
    pub fn effectiveFormat(): FormatSetting {
        if (_.quiet) return FormatSetting.Terse;
        if (f := _.format) return f;
        return FormatSetting.Pretty;
    }

    /// Returns the effective color setting.
    pub fn effectiveColor(): ColorSetting {
        if (c := _.color) return c;
        return ColorSetting.Auto;
    }
}

fn extractOptionValue(
    arg: []const u8,
    flag: []const u8,
    raw_args: []const []const u8,
    idx: *usize,
): ([]const u8)? {
    if (std.mem.eql(u8, arg, flag)) {
        if (idx.* < raw_args.len) {
            const v = raw_args[idx.*];
            idx.* += 1;
            return v;
        }
        return null;
    }
    if (arg.len > flag.len && std.mem.startsWith(u8, arg, flag) && arg[flag.len] == '=') {
        return arg[flag.len + 1 ..];
    }
    return null;
}

/// Checks if `haystack` contains `needle`.
pub fn strContains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}
