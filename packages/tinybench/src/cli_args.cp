// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Full CLI argument parser, numeric value parsers, Cargo metadata helpers, and
// usage/version text generators mirroring `criterion/src/lib.rs::configure_from_args`.

import { TextBuf, LargeBuf } from "./error.cp";
import { formatFixed } from "./format.cp";
import { BenchmarkConfig, SamplingMode } from "./benchmark.cp";
import {
    CRITERION_VERSION, DEFAULT_OUTPUT_DIR, DEFAULT_BASELINE_NAME,
    CriterionMode, ListFormat, PlottingBackend, BenchmarkFilter, BaselinePolicy,
    CriterionCliOptions, Criterion,
} from "./criterion.cp";

const FEATURE_STD: bool = true;

/// Result of parsing an unsigned 64-bit integer from an ASCII decimal slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ParsedU64 {
    pub valid: bool;
    pub value: u64;
}

/// Parses an ASCII unsigned integer (e.g. `"100"`, `"100000"`).
pub fn parseU64Ascii(s: []const u8): ParsedU64 {
    if (s.len == 0) {
        return ParsedU64 { valid: false, value: 0 };
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < 48 || c > 57) {
            return ParsedU64 { valid: false, value: 0 };
        }
        acc = acc * 10 + ((c - 48) as u64);
        i += 1;
    }
    return ParsedU64 { valid: true, value: acc };
}

/// Result of parsing a floating-point number from an ASCII decimal slice.
@[Copy, Clone, PartialEq, Debug]
pub struct ParsedF64 {
    pub valid: bool;
    pub value: f64;
}

/// Parses an ASCII floating-point number (e.g. `"0.05"`, `"3.5"`, `"0.95"`).
pub fn parseF64Ascii(s: []const u8): ParsedF64 {
    if (s.len == 0) {
        return ParsedF64 { valid: false, value: 0.0 };
    }
    let i: usize = 0;
    let neg = false;
    if (s[0] == 45) {
        neg = true;
        i = 1;
    } else if (s[0] == 43) {
        i = 1;
    }
    if (i >= s.len) {
        return ParsedF64 { valid: false, value: 0.0 };
    }
    let int_part: f64 = 0.0;
    let frac_part: f64 = 0.0;
    let frac_div: f64 = 1.0;
    let seen_dot = false;
    let seen_digit = false;
    while (i < s.len) {
        const c = s[i];
        if (c == 46) {
            if (seen_dot) {
                return ParsedF64 { valid: false, value: 0.0 };
            }
            seen_dot = true;
        } else if (c >= 48 && c <= 57) {
            seen_digit = true;
            const d = (c - 48) as f64;
            if (!seen_dot) {
                int_part = int_part * 10.0 + d;
            } else {
                frac_div = frac_div * 10.0;
                frac_part += d / frac_div;
            }
        } else {
            return ParsedF64 { valid: false, value: 0.0 };
        }
        i += 1;
    }
    if (!seen_digit) {
        return ParsedF64 { valid: false, value: 0.0 };
    }
    const res = int_part + frac_part;
    return ParsedF64 { valid: true, value: if (neg) { 0.0 - res } else { res } };
}

/// Splits a `--key=value` CLI argument into `(key, value)` if `=` is present.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct KeyValueArg {
    pub has_value: bool;
    pub key: TextBuf;
    pub value: TextBuf;

    /// Parses a raw CLI token into `KeyValueArg`.
    pub static fn split(arg: []const u8): KeyValueArg {
        let eq_pos: usize = arg.len;
        let i: usize = 0;
        while (i < arg.len) {
            if (arg[i] == 61) {
                eq_pos = i;
                break;
            }
            i += 1;
        }
        if (eq_pos < arg.len) {
            return KeyValueArg {
                has_value: true,
                key: TextBuf.fromSlice(arg[0..eq_pos]),
                value: TextBuf.fromSlice(arg[eq_pos + 1..arg.len]),
            };
        }
        return KeyValueArg {
            has_value: false,
            key: TextBuf.fromSlice(arg),
            value: TextBuf.empty(),
        };
    }
}

/// Output format selector for `--output-format` CLI option.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OutputFormat {
    /// Default Criterion rich CLI output.
    Criterion,
    /// Quiet minimal output.
    Quiet,
    /// Verbose detailed statistical output.
    Verbose,
    /// Rust libtest `bencher` format.
    Bencher,
}

/// Diagnostic result produced by full Criterion CLI parsing.
@[Copy, Clone, PartialEq, Debug]
pub struct CliParseResult {
    pub options: CriterionCliOptions;
    pub output_format: OutputFormat;
    pub exact_filter: bool;
    pub show_help: bool;
    pub show_version: bool;
    pub unknown_flag_count: usize;
    pub last_error: TextBuf;
}

/// Full-featured Criterion CLI parser supporting both `--flag=value` and `--flag value`
/// forms for every official Criterion CLI option (`criterion/src/lib.rs::configure_from_args`).
pub struct CriterionArgParser {
    pub options: CriterionCliOptions;
    pub output_format: OutputFormat;
    pub exact_filter: bool;
    pub show_help: bool;
    pub show_version: bool;
    pub unknown_flag_count: usize;
    pub last_error: TextBuf;
    pub filter_raw: TextBuf;
    pub has_filter: bool;

    /// Constructs a new `CriterionArgParser` with default options.
    pub static fn create(): CriterionArgParser {
        return CriterionArgParser {
            options: CriterionCliOptions.defaultOptions(),
            output_format: OutputFormat.Criterion,
            exact_filter: false,
            show_help: false,
            show_version: false,
            unknown_flag_count: 0,
            last_error: TextBuf.empty(),
            filter_raw: TextBuf.empty(),
            has_filter: false,
        };
    }

    /// Applies a single `(key, val)` pair from `--key=val` or `--key val`.
    pub fn applyKeyValue(*_, key: TextBuf, val: TextBuf): bool {
        if (key.equalsSlice("--sample-size")) {
            const p = parseU64Ascii(val.asSlice());
            if (p.valid && p.value >= 10) {
                _.options.sample_size = p.value as usize;
                return true;
            }
            _.last_error = TextBuf.fromSlice("sample-size must be >= 10");
            return false;
        }
        if (key.equalsSlice("--warm-up-time")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value > 0.0) {
                _.options.warm_up_time_ns = (p.value * 1000000000.0) as u64;
                return true;
            }
            _.last_error = TextBuf.fromSlice("warm-up-time must be > 0");
            return false;
        }
        if (key.equalsSlice("--measurement-time")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value > 0.0) {
                _.options.measurement_time_ns = (p.value * 1000000000.0) as u64;
                return true;
            }
            _.last_error = TextBuf.fromSlice("measurement-time must be > 0");
            return false;
        }
        if (key.equalsSlice("--nresamples")) {
            const p = parseU64Ascii(val.asSlice());
            if (p.valid && p.value > 0) {
                _.options.nresamples = p.value as usize;
                return true;
            }
            _.last_error = TextBuf.fromSlice("nresamples must be > 0");
            return false;
        }
        if (key.equalsSlice("--noise-threshold")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value >= 0.0) {
                _.options.noise_threshold = p.value;
                return true;
            }
            _.last_error = TextBuf.fromSlice("noise-threshold must be >= 0");
            return false;
        }
        if (key.equalsSlice("--confidence-level")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value > 0.0 && p.value < 1.0) {
                _.options.confidence_level = p.value;
                return true;
            }
            _.last_error = TextBuf.fromSlice("confidence-level must be in (0, 1)");
            return false;
        }
        if (key.equalsSlice("--significance-level")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value > 0.0 && p.value < 1.0) {
                _.options.significance_level = p.value;
                return true;
            }
            _.last_error = TextBuf.fromSlice("significance-level must be in (0, 1)");
            return false;
        }
        if (key.equalsSlice("--save-baseline") || key.equalsSlice("-s")) {
            _.options.save_baseline = val;
            _.options.baseline_policy = BaselinePolicy.Save;
            return true;
        }
        if (key.equalsSlice("--baseline") || key.equalsSlice("-b")) {
            _.options.compare_baseline = val;
            _.options.baseline_policy = BaselinePolicy.CompareStrict;
            return true;
        }
        if (key.equalsSlice("--load-baseline")) {
            _.options.compare_baseline = val;
            _.options.baseline_policy = BaselinePolicy.Compare;
            return true;
        }
        if (key.equalsSlice("--profile-time")) {
            const p = parseF64Ascii(val.asSlice());
            if (p.valid && p.value > 0.0) {
                _.options.profile_time_ns = (p.value * 1000000000.0) as u64;
                _.options.mode = CriterionMode.Profile;
                return true;
            }
            _.last_error = TextBuf.fromSlice("profile-time must be > 0");
            return false;
        }
        if (key.equalsSlice("--plotting-backend")) {
            if (val.equalsSlice("gnuplot")) {
                _.options.plotting_backend = PlottingBackend.Gnuplot;
                return true;
            }
            if (val.equalsSlice("plotters")) {
                _.options.plotting_backend = PlottingBackend.Plotters;
                return true;
            }
            if (val.equalsSlice("disabled")) {
                _.options.plotting_backend = PlottingBackend.Disabled;
                return true;
            }
            return false;
        }
        if (key.equalsSlice("--color") || key.equalsSlice("-c")) {
            if (val.equalsSlice("never")) {
                _.options.color = false;
                return true;
            }
            if (val.equalsSlice("always") || val.equalsSlice("auto")) {
                _.options.color = true;
                return true;
            }
            return false;
        }
        if (key.equalsSlice("--output-format")) {
            if (val.equalsSlice("criterion")) {
                _.output_format = OutputFormat.Criterion;
                return true;
            }
            if (val.equalsSlice("quiet")) {
                _.output_format = OutputFormat.Quiet;
                return true;
            }
            if (val.equalsSlice("verbose")) {
                _.output_format = OutputFormat.Verbose;
                _.options.verbose = true;
                return true;
            }
            if (val.equalsSlice("bencher")) {
                _.output_format = OutputFormat.Bencher;
                _.options.bencher_output = true;
                return true;
            }
            return false;
        }
        if (key.equalsSlice("--format")) {
            if (val.equalsSlice("terse")) {
                _.options.list_format = ListFormat.Terse;
                return true;
            }
            if (val.equalsSlice("pretty")) {
                _.options.list_format = ListFormat.Pretty;
                return true;
            }
            return false;
        }
        return false;
    }

    /// Parses a complete slice of CLI arguments into a `CliParseResult`.
    pub fn parse(*_, args: []const []const u8): CliParseResult {
        let i: usize = 0;
        while (i < args.len) {
            const kv = KeyValueArg.split(args[i]);
            if (kv.has_value) {
                if (!_.applyKeyValue(kv.key, kv.value)) {
                    _.unknown_flag_count += 1;
                }
            } else if (kv.key.equalsSlice("--help") || kv.key.equalsSlice("-h")) {
                _.show_help = true;
            } else if (kv.key.equalsSlice("--version") || kv.key.equalsSlice("-V")) {
                _.show_version = true;
            } else if (kv.key.equalsSlice("--exact")) {
                _.exact_filter = true;
            } else if (kv.key.equalsSlice("--noplot") || kv.key.equalsSlice("-n")) {
                _.options.plotting_backend = PlottingBackend.Disabled;
            } else if (kv.key.equalsSlice("--quick")) {
                _.options.quick_mode = true;
            } else if (kv.key.equalsSlice("--verbose") || kv.key.equalsSlice("-v")) {
                _.options.verbose = true;
                _.output_format = OutputFormat.Verbose;
            } else if (kv.key.equalsSlice("--test")) {
                _.options.mode = CriterionMode.Test;
            } else if (kv.key.equalsSlice("--list")) {
                _.options.mode = CriterionMode.List;
            } else if (kv.key.equalsSlice("--bench") || kv.key.equalsSlice("--nocapture") || kv.key.equalsSlice("--show-output")) {
                // Ignored cargo test compatibility flags
            } else if (kv.key.startsWith("-") && i + 1 < args.len) {
                const next_val = TextBuf.fromSlice(args[i + 1]);
                if (_.applyKeyValue(kv.key, next_val)) {
                    i += 1;
                } else {
                    _.unknown_flag_count += 1;
                }
            } else if (!kv.key.startsWith("-")) {
                _.filter_raw = kv.key;
                _.has_filter = true;
            } else {
                _.unknown_flag_count += 1;
            }
            i += 1;
        }
        if (_.has_filter) {
            if (_.exact_filter) {
                _.options.filter = BenchmarkFilter.exact(_.filter_raw.asSlice());
            } else {
                _.options.filter = BenchmarkFilter.substring(_.filter_raw.asSlice());
            }
        }
        return CliParseResult {
            options: _.options,
            output_format: _.output_format,
            exact_filter: _.exact_filter,
            show_help: _.show_help,
            show_version: _.show_version,
            unknown_flag_count: _.unknown_flag_count,
            last_error: _.last_error,
        };
    }
}

/// Renders Criterion's `--version` banner string.
pub fn criterionVersionBanner(): TextBuf {
    let out = TextBuf.fromSlice("Criterion.rs ");
    out.pushSlice(CRITERION_VERSION);
    return out;
}

/// Renders Criterion's `--help` usage summary string.
pub fn criterionHelpText(): LargeBuf {
    let out = LargeBuf.empty();
    out.pushSlice("Criterion.rs Benchmark Harness\n\nUSAGE:\n");
    out.pushSlice("  bench [FLAGS] [OPTIONS] [FILTER]\n\nFLAGS:\n");
    out.pushSlice("  -n, --noplot      Disable plot and HTML generation\n");
    out.pushSlice("  -v, --verbose     Print additional statistical information\n");
    out.pushSlice("      --quick       Run quickly with fewer samples\n");
    out.pushSlice("      --test        Run benchmarks once to verify they work\n");
    out.pushSlice("      --list        List all benchmarks\n");
    out.pushSlice("      --exact       Match filter exactly\n\nOPTIONS:\n");
    out.pushSlice("      --sample-size <N>         Number of samples (default 100)\n");
    out.pushSlice("      --warm-up-time <S>        Warm-up duration in seconds (default 3.0)\n");
    out.pushSlice("      --measurement-time <S>    Target measurement time in seconds (default 5.0)\n");
    out.pushSlice("      --nresamples <N>          Bootstrap resample count (default 100000)\n");
    out.pushSlice("      --noise-threshold <F>     Noise threshold fraction (default 0.01)\n");
    out.pushSlice("      --confidence-level <F>    Confidence level (default 0.95)\n");
    out.pushSlice("      --significance-level <F>  Significance level (default 0.05)\n");
    out.pushSlice("  -s, --save-baseline <NAME>    Save results under baseline NAME\n");
    out.pushSlice("  -b, --baseline <NAME>         Compare against baseline NAME\n");
    return out;
}

/// Cargo workspace metadata record mirroring `criterion::cargo_target_directory`.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CargoMetadata {
    pub target_directory: TextBuf;
    pub workspace_root: TextBuf;
    pub criterion_home: TextBuf;

    /// Resolves the effective Criterion output directory (`CRITERION_HOME` or `<target>/criterion`).
    pub static fn resolve(target_dir: []const u8, criterion_home_override: []const u8): CargoMetadata {
        let out_dir = TextBuf.empty();
        if (criterion_home_override.len > 0) {
            out_dir = TextBuf.fromSlice(criterion_home_override);
        } else if (target_dir.len > 0) {
            out_dir = TextBuf.fromSlice(target_dir);
            out_dir.pushPath("criterion");
        } else {
            out_dir = TextBuf.fromSlice(DEFAULT_OUTPUT_DIR);
        }
        return CargoMetadata {
            target_directory: TextBuf.fromSlice(target_dir),
            workspace_root: TextBuf.fromSlice("."),
            criterion_home: out_dir,
        };
    }
}
