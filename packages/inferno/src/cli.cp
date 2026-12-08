// packages/inferno/src/cli.cp
// CLI argument parsers and runner helpers corresponding to all 11 `inferno` binaries
// (`inferno-flamegraph`, `inferno-diff-folded`, and `inferno-collapse-*`).

const std = @import("std");
import {
    DEFAULT_NTHREADS,
    parseUsize,
    parseF64,
    stripPrefix,
} from "./collapse/common.cp";
import { DtraceOptions, DtraceFolder } from "./collapse/dtrace.cp";
import { PerfOptions, PerfFolder } from "./collapse/perf.cp";
import { GhcSource, GhcprofOptions, GhcprofFolder } from "./collapse/ghcprof.cp";
import { SampleOptions, SampleFolder } from "./collapse/sample.cp";
import { VsprofFolder } from "./collapse/vsprof.cp";
import { VtuneOptions, VtuneFolder } from "./collapse/vtune.cp";
import { XctraceFolder } from "./collapse/xctrace.cp";
import { RecursiveOptions, RecursiveFolder } from "./collapse/recursive.cp";
import { GuessOptions, GuessFolder } from "./collapse/guess.cp";
import { DifferentialOptions, diffFromSlices } from "./differential.cp";
import {
    Palette,
    BackgroundColor,
    SearchColor,
    StrokeColor,
    parseHexColor,
    Direction,
    TextTruncateDirection,
    DEFAULT_TITLE,
    DEFAULT_CHART_TITLE,
    FlamegraphOptions,
    fromSlice,
} from "./flamegraph/flamegraph.cp";

pub err CliError {
    MissingValue,
    InvalidArgument,
    ConflictingFlags,
    UnknownFlag,
}

/// Helper to read the value for a flag `--key=val` or `--key val`.
struct FlagValue {
    value: []const u8,
    consumed_next: bool,
}

fn readFlagValue(args: []const []const u8, idx: usize, inline_val: ([]const u8)?): FlagValue! {
    if (iv := inline_val) {
        return FlagValue { value: iv, consumed_next: false };
    }
    if (idx + 1 >= args.len) {
        return error.MissingValue;
    }
    return FlagValue { value: args[idx + 1], consumed_next: true };
}

// =========================================================================
// inferno-flamegraph CLI options
// =========================================================================

pub struct FlamegraphCliConfig {
    pub alloc: std.mem.Allocator,
    pub consistent_palette: bool,
    pub quiet: bool,
    pub verbose: u8,
    pub nameattr_path: ([]const u8)?,
    pub infiles: std.ArrayListUnmanaged([]const u8),
    pub base_owned: std.ArrayListUnmanaged([]const u8),
    pub options: FlamegraphOptions,

    pub static fn init(alloc: std.mem.Allocator): FlamegraphCliConfig {
        return FlamegraphCliConfig {
            alloc: alloc,
            consistent_palette: false,
            quiet: false,
            verbose: 0,
            nameattr_path: null,
            infiles: .empty,
            base_owned: .empty,
            options: FlamegraphOptions.defaultOptions(),
        };
    }

    pub fn deinit(*_) {
        _.infiles.deinit(_.alloc);
        _.base_owned.deinit(_.alloc);
    }
}

/// Parse command-line arguments for `inferno-flamegraph`.
pub fn parseFlamegraphArgs(alloc: std.mem.Allocator, args: []const []const u8): FlamegraphCliConfig! {
    let cfg = FlamegraphCliConfig.init(alloc);
    errdefer cfg.deinit();

    let colors_explicit = false;
    let title_explicit = false;
    let inverted = false;
    let i: usize = 0;

    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--cp")) {
            cfg.consistent_palette = true;
        } else if (std.mem.eql(u8, arg, "--hash")) {
            cfg.options.hash = true;
        } else if (std.mem.eql(u8, arg, "--deterministic")) {
            cfg.options.deterministic = true;
        } else if (std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--inverted")) {
            inverted = true;
        } else if (std.mem.eql(u8, arg, "--truncate-text-right")) {
            cfg.options.text_truncate_direction = TextTruncateDirection.Right;
        } else if (std.mem.eql(u8, arg, "--negate")) {
            cfg.options.negate_differentials = true;
        } else if (std.mem.eql(u8, arg, "--no-javascript")) {
            cfg.options.no_javascript = true;
        } else if (std.mem.eql(u8, arg, "--no-sort")) {
            cfg.options.no_sort = true;
        } else if (std.mem.eql(u8, arg, "--pretty-xml")) {
            cfg.options.pretty_xml = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "--reverse")) {
            cfg.options.reverse_stack_order = true;
        } else if (std.mem.eql(u8, arg, "--colordiffusion")) {
            cfg.options.color_diffusion = true;
        } else if (std.mem.eql(u8, arg, "--flamechart")) {
            cfg.options.flame_chart = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (std.mem.eql(u8, arg, "-c") || std.mem.eql(u8, arg, "--colors") || std.mem.startsWith(u8, arg, "--colors=")) {
            const iv = stripPrefix(arg, "--colors=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.colors = Palette.fromStr(fv.value) ?? return error.InvalidArgument;
            colors_explicit = true;
        } else if (std.mem.eql(u8, arg, "--bgcolors") || std.mem.startsWith(u8, arg, "--bgcolors=")) {
            const iv = stripPrefix(arg, "--bgcolors=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.bgcolors = BackgroundColor.fromStr(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--countname") || std.mem.startsWith(u8, arg, "--countname=")) {
            const iv = stripPrefix(arg, "--countname=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.count_name = fv.value;
        } else if (std.mem.eql(u8, arg, "--factor") || std.mem.startsWith(u8, arg, "--factor=")) {
            const iv = stripPrefix(arg, "--factor=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.factor = parseF64(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--fontsize") || std.mem.startsWith(u8, arg, "--fontsize=")) {
            const iv = stripPrefix(arg, "--fontsize=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.font_size = parseUsize(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--fonttype") || std.mem.startsWith(u8, arg, "--fonttype=")) {
            const iv = stripPrefix(arg, "--fonttype=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.font_type = fv.value;
        } else if (std.mem.eql(u8, arg, "--fontwidth") || std.mem.startsWith(u8, arg, "--fontwidth=")) {
            const iv = stripPrefix(arg, "--fontwidth=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.font_width = parseF64(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--uicolor") || std.mem.startsWith(u8, arg, "--uicolor=")) {
            const iv = stripPrefix(arg, "--uicolor=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.uicolor = parseHexColor(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--height") || std.mem.startsWith(u8, arg, "--height=")) {
            const iv = stripPrefix(arg, "--height=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.frame_height = parseUsize(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--minwidth") || std.mem.startsWith(u8, arg, "--minwidth=")) {
            const iv = stripPrefix(arg, "--minwidth=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.min_width = parseF64(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--nameattr") || std.mem.startsWith(u8, arg, "--nameattr=")) {
            const iv = stripPrefix(arg, "--nameattr=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.nameattr_path = fv.value;
        } else if (std.mem.eql(u8, arg, "--nametype") || std.mem.startsWith(u8, arg, "--nametype=")) {
            const iv = stripPrefix(arg, "--nametype=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.name_type = fv.value;
        } else if (std.mem.eql(u8, arg, "--notes") || std.mem.startsWith(u8, arg, "--notes=")) {
            const iv = stripPrefix(arg, "--notes=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.notes = fv.value;
        } else if (std.mem.eql(u8, arg, "--search-color") || std.mem.startsWith(u8, arg, "--search-color=")) {
            const iv = stripPrefix(arg, "--search-color=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.search_color = SearchColor.fromStr(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--stroke-color") || std.mem.startsWith(u8, arg, "--stroke-color=")) {
            const iv = stripPrefix(arg, "--stroke-color=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.stroke_color = StrokeColor.fromStr(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--subtitle") || std.mem.startsWith(u8, arg, "--subtitle=")) {
            const iv = stripPrefix(arg, "--subtitle=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.subtitle = fv.value;
        } else if (std.mem.eql(u8, arg, "--title") || std.mem.startsWith(u8, arg, "--title=")) {
            const iv = stripPrefix(arg, "--title=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.title = fv.value;
            title_explicit = true;
        } else if (std.mem.eql(u8, arg, "--width") || std.mem.startsWith(u8, arg, "--width=")) {
            const iv = stripPrefix(arg, "--width=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.image_width = parseUsize(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--base") || std.mem.startsWith(u8, arg, "--base=")) {
            const iv = stripPrefix(arg, "--base=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            try cfg.base_owned.append(alloc, fv.value);
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else {
            try cfg.infiles.append(alloc, arg);
        }
    }

    // Conflict checks matching upstream clap definitions.
    if (cfg.options.hash && cfg.options.deterministic) {
        return error.ConflictingFlags;
    }
    if (cfg.options.reverse_stack_order && cfg.options.no_sort) {
        return error.ConflictingFlags;
    }
    if (cfg.options.color_diffusion && colors_explicit) {
        return error.ConflictingFlags;
    }
    if (cfg.options.flame_chart && (cfg.options.no_sort || cfg.options.reverse_stack_order)) {
        return error.ConflictingFlags;
    }

    if (inverted) {
        cfg.options.direction = Direction.Inverted;
        if (!title_explicit && std.mem.eql(u8, cfg.options.title, DEFAULT_TITLE)) {
            cfg.options.title = "Icicle Graph";
        }
    }
    if (cfg.options.flame_chart && !title_explicit && std.mem.eql(u8, cfg.options.title, DEFAULT_TITLE)) {
        cfg.options.title = DEFAULT_CHART_TITLE;
    }
    cfg.options.base = cfg.base_owned.items;

    return cfg;
}

// =========================================================================
// inferno-diff-folded CLI options
// =========================================================================

pub struct DiffFoldedCliConfig {
    pub path1: ([]const u8)? = null,
    pub path2: ([]const u8)? = null,
    pub quiet: bool = false,
    pub verbose: u8 = 0,
    pub options: DifferentialOptions = DifferentialOptions.defaultOptions(),
}

/// Parse command-line arguments for `inferno-diff-folded`.
pub fn parseDiffFoldedArgs(args: []const []const u8): DiffFoldedCliConfig! {
    let cfg = DiffFoldedCliConfig {};
    for (arg of args) {
        if (std.mem.eql(u8, arg, "-n") || std.mem.eql(u8, arg, "--normalize")) {
            cfg.options.normalize = true;
        } else if (std.mem.eql(u8, arg, "-s") || std.mem.eql(u8, arg, "--strip-hex")) {
            cfg.options.strip_hex = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else if (cfg.path1 == null) {
            cfg.path1 = arg;
        } else if (cfg.path2 == null) {
            cfg.path2 = arg;
        } else {
            return error.InvalidArgument;
        }
    }
    return cfg;
}

// =========================================================================
// inferno-collapse-* CLI options
// =========================================================================

pub struct CollapsePerfCliConfig {
    pub alloc: std.mem.Allocator,
    pub infile: ([]const u8)?,
    pub quiet: bool,
    pub verbose: u8,
    pub skip_after_owned: std.ArrayListUnmanaged([]const u8),
    pub options: PerfOptions,

    pub static fn init(alloc: std.mem.Allocator): CollapsePerfCliConfig {
        return CollapsePerfCliConfig {
            alloc: alloc,
            infile: null,
            quiet: false,
            verbose: 0,
            skip_after_owned: .empty,
            options: PerfOptions.defaultOptions(),
        };
    }

    pub fn deinit(*_) {
        _.skip_after_owned.deinit(_.alloc);
    }
}

/// Parse command-line arguments for `inferno-collapse-perf`.
pub fn parseCollapsePerfArgs(alloc: std.mem.Allocator, args: []const []const u8): CollapsePerfCliConfig! {
    let cfg = CollapsePerfCliConfig.init(alloc);
    errdefer cfg.deinit();

    let all_annotations = false;
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--addrs")) {
            cfg.options.include_addrs = true;
        } else if (std.mem.eql(u8, arg, "--all")) {
            all_annotations = true;
        } else if (std.mem.eql(u8, arg, "--jit")) {
            cfg.options.annotate_jit = true;
        } else if (std.mem.eql(u8, arg, "--kernel")) {
            cfg.options.annotate_kernel = true;
        } else if (std.mem.eql(u8, arg, "--pid")) {
            cfg.options.include_pid = true;
        } else if (std.mem.eql(u8, arg, "--tid")) {
            cfg.options.include_tid = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (std.mem.eql(u8, arg, "--event-filter") || std.mem.startsWith(u8, arg, "--event-filter=")) {
            const iv = stripPrefix(arg, "--event-filter=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.event_filter = fv.value;
        } else if (std.mem.eql(u8, arg, "-n") || std.mem.eql(u8, arg, "--nthreads") || std.mem.startsWith(u8, arg, "--nthreads=")) {
            const iv = stripPrefix(arg, "--nthreads=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.nthreads = parseUsize(fv.value) ?? return error.InvalidArgument;
        } else if (std.mem.eql(u8, arg, "--skip-after") || std.mem.startsWith(u8, arg, "--skip-after=")) {
            const iv = stripPrefix(arg, "--skip-after=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            try cfg.skip_after_owned.append(alloc, fv.value);
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else {
            cfg.infile = arg;
        }
    }

    if (all_annotations) {
        cfg.options.annotate_jit = true;
        cfg.options.annotate_kernel = true;
    }
    cfg.options.skip_after = cfg.skip_after_owned.items;
    return cfg;
}

pub struct CollapseDtraceCliConfig {
    pub infile: ([]const u8)? = null,
    pub quiet: bool = false,
    pub verbose: u8 = 0,
    pub options: DtraceOptions = DtraceOptions.defaultOptions(),
}

/// Parse command-line arguments for `inferno-collapse-dtrace`.
pub fn parseCollapseDtraceArgs(args: []const []const u8): CollapseDtraceCliConfig! {
    let cfg = CollapseDtraceCliConfig {};
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--includeoffset")) {
            cfg.options.includeoffset = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (std.mem.eql(u8, arg, "-n") || std.mem.eql(u8, arg, "--nthreads") || std.mem.startsWith(u8, arg, "--nthreads=")) {
            const iv = stripPrefix(arg, "--nthreads=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            cfg.options.nthreads = parseUsize(fv.value) ?? return error.InvalidArgument;
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else {
            cfg.infile = arg;
        }
    }
    return cfg;
}

pub struct CollapseGhcprofCliConfig {
    pub infile: ([]const u8)? = null,
    pub quiet: bool = false,
    pub verbose: u8 = 0,
    pub options: GhcprofOptions = GhcprofOptions.defaultOptions(),
}

/// Parse command-line arguments for `inferno-collapse-ghcprof`.
pub fn parseCollapseGhcprofArgs(args: []const []const u8): CollapseGhcprofCliConfig! {
    let cfg = CollapseGhcprofCliConfig {};
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--source") || std.mem.startsWith(u8, arg, "--source=")) {
            const iv = stripPrefix(arg, "--source=");
            const fv = try readFlagValue(args, i, iv);
            if (fv.consumed_next) i += 1;
            if (std.mem.eql(u8, fv.value, "percent-time") || std.mem.eql(u8, fv.value, "time")) {
                cfg.options.source = GhcSource.PercentTime;
            } else if (std.mem.eql(u8, fv.value, "ticks")) {
                cfg.options.source = GhcSource.Ticks;
            } else if (std.mem.eql(u8, fv.value, "bytes")) {
                cfg.options.source = GhcSource.Bytes;
            } else {
                return error.InvalidArgument;
            }
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else {
            cfg.infile = arg;
        }
    }
    return cfg;
}

pub struct CollapseNoModulesCliConfig {
    pub infile: ([]const u8)? = null,
    pub no_modules: bool = false,
    pub quiet: bool = false,
    pub verbose: u8 = 0,
}

/// Parse command-line arguments for `inferno-collapse-sample` and `inferno-collapse-vtune`.
pub fn parseCollapseNoModulesArgs(args: []const []const u8): CollapseNoModulesCliConfig! {
    let cfg = CollapseNoModulesCliConfig {};
    for (arg of args) {
        if (std.mem.eql(u8, arg, "--no-modules")) {
            cfg.no_modules = true;
        } else if (std.mem.eql(u8, arg, "-q") || std.mem.eql(u8, arg, "--quiet")) {
            cfg.quiet = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            cfg.verbose +|= 1;
        } else if (arg.len > 1 && arg[0] == '-') {
            return error.UnknownFlag;
        } else {
            cfg.infile = arg;
        }
    }
    return cfg;
}

/// Subcommand dispatch enum covering all 11 `inferno` CLI binaries.
pub enum InfernoCommand {
    Flamegraph,
    DiffFolded,
    CollapsePerf,
    CollapseDtrace,
    CollapseSample,
    CollapseVtune,
    CollapseVsprof,
    CollapseGhcprof,
    CollapseXctrace,
    CollapseRecursive,
    CollapseGuess,
}

/// Run any `inferno` subcommand in-memory against `input` (and optional `input2` for `DiffFolded`).
pub fn runInfernoCommand(
    alloc: std.mem.Allocator,
    cmd: InfernoCommand,
    args: []const []const u8,
    input: []const u8,
    input2: ([]const u8)?,
    out: *std.ArrayListUnmanaged(u8),
)! {
    if (cmd == InfernoCommand.Flamegraph) {
        let cfg = try parseFlamegraphArgs(alloc, args);
        defer cfg.deinit();
        try fromSlice(alloc, &cfg.options, input, out);
    } else if (cmd == InfernoCommand.DiffFolded) {
        const cfg = try parseDiffFoldedArgs(args);
        const second = input2 ?? "";
        try diffFromSlices(alloc, cfg.options, input, second, out);
    } else if (cmd == InfernoCommand.CollapsePerf) {
        let cfg = try parseCollapsePerfArgs(alloc, args);
        defer cfg.deinit();
        let folder = PerfFolder.fromOptions(alloc, cfg.options);
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseDtrace) {
        const cfg = try parseCollapseDtraceArgs(args);
        let folder = DtraceFolder.fromOptions(alloc, cfg.options);
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseSample) {
        const cfg = try parseCollapseNoModulesArgs(args);
        let folder = SampleFolder.fromOptions(alloc, SampleOptions { no_modules: cfg.no_modules });
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseVtune) {
        const cfg = try parseCollapseNoModulesArgs(args);
        let folder = VtuneFolder.fromOptions(alloc, VtuneOptions { no_modules: cfg.no_modules });
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseVsprof) {
        let folder = VsprofFolder.init(alloc);
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseGhcprof) {
        const cfg = try parseCollapseGhcprofArgs(args);
        let folder = GhcprofFolder.fromOptions(alloc, cfg.options);
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseXctrace) {
        let folder = XctraceFolder.init(alloc);
        defer folder.deinit();
        try folder.collapse(input, out);
    } else if (cmd == InfernoCommand.CollapseRecursive) {
        let folder = RecursiveFolder.fromOptions(alloc, RecursiveOptions { nthreads: DEFAULT_NTHREADS });
        try folder.collapse(input, out);
    } else {
        let folder = GuessFolder.fromOptions(alloc, GuessOptions { nthreads: DEFAULT_NTHREADS });
        try folder.collapse(input, out);
    }
}
