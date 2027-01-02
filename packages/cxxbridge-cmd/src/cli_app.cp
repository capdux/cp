// Standalone `cxxbridge` CLI argument parser, `--cfg` evaluator, output target router,
// and main execution driver for non-Cargo build systems (Bazel, Buck, CMake, Meson, Ninja).
// 1:1 port of dtolnay/cxx gen/cmd/src/{app,cfg,main,output,test}.rs.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { CXX_BRIDGE_VERSION } from "./syntax_atom.cp";
import { CfgEvaluator } from "./syntax_cfg.cp";
import { CodegenOpt, GeneratedCode, generateFromSource } from "./bridge_write.cp";
import { FullHeaderOptions, emitFullCxxHeaderAlloc } from "./bridge_cxx_header_full.cp";
import { VirtualFs } from "./bridge_fs_and_diagnostics.cp";

pub const CXXBRIDGE_CMD_VERSION: []const u8 = "1.0.206";

pub enum OutputKind {
    Stdout,
    FilePath,
}

pub struct OutputTarget {
    pub kind: OutputKind;
    pub path: []u8;

    pub static fn stdout(): OutputTarget {
        return OutputTarget{
            .kind = OutputKind.Stdout,
            .path = "",
        };
    }

    pub static fn filePath(alloc: std.mem.Allocator, p: []const u8): !OutputTarget {
        return OutputTarget{
            .kind = OutputKind.FilePath,
            .path = try unsafe { alloc.dupe(u8, p) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe { alloc.free(_.path); }
            _.path = "";
        }
    }
}

pub enum EmitKind {
    Implementation,
    Header,
    RuntimeCxxHeader,
    ShowHelp,
    ShowVersion,
}

pub struct CliOptions {
    pub input_path: ([]u8)?;
    pub emit_header: bool;
    pub emit_cxx_h: bool;
    pub show_help: bool;
    pub show_version: bool;
    pub includes: ManagedVec<[]u8>;
    pub cxx_impl_annotations: ([]u8)?;
    pub outputs: ManagedVec<OutputTarget>;
    pub cfg_flags: ManagedVec<[]u8>;

    pub static fn init(): CliOptions {
        return CliOptions{
            .input_path = null,
            .emit_header = false,
            .emit_cxx_h = false,
            .show_help = false,
            .show_version = false,
            .includes = ManagedVec<[]u8>.init(std.heap.page_allocator),
            .cxx_impl_annotations = null,
            .outputs = ManagedVec<OutputTarget>.init(std.heap.page_allocator),
            .cfg_flags = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (inp := _.input_path) {
            unsafe { alloc.free(inp); }
            _.input_path = null;
        }
        for (i of _.includes.items) unsafe { alloc.free(i); }
        _.includes.deinit();
        if (ann := _.cxx_impl_annotations) {
            unsafe { alloc.free(ann); }
            _.cxx_impl_annotations = null;
        }
        for (*o of _.outputs.items) o.deinit(alloc);
        _.outputs.deinit();
        for (c of _.cfg_flags.items) unsafe { alloc.free(c); }
        _.cfg_flags.deinit();
    }

    pub fn emitKind(): EmitKind {
        if (_.show_help) return EmitKind.ShowHelp;
        if (_.show_version) return EmitKind.ShowVersion;
        if (_.emit_cxx_h) return EmitKind.RuntimeCxxHeader;
        if (_.emit_header) return EmitKind.Header;
        return EmitKind.Implementation;
    }

    pub fn buildCfgEvaluator(alloc: std.mem.Allocator): !CfgEvaluator {
        let ev = CfgEvaluator.init();
        errdefer ev.deinit(alloc);
        for (flag of _.cfg_flags.items) {
            try ev.parseAndAddFlag(alloc, flag);
        }
        return ev;
    }
}

pub fn parseCliArgs(alloc: std.mem.Allocator, argv: []const []const u8): !CliOptions {
    let opts = CliOptions.init();
    opts.includes.alloc = alloc;
    opts.outputs.alloc = alloc;
    opts.cfg_flags.alloc = alloc;
    errdefer opts.deinit(alloc);

    let i: usize = 0;
    while (i < argv.len) {
        const arg = argv[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            opts.show_help = true;
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "-V") || std.mem.eql(u8, arg, "--version")) {
            opts.show_version = true;
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "--header")) {
            opts.emit_header = true;
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--include")) {
            if (i + 1 >= argv.len) return error.MissingFlagValue;
            try opts.includes.push(try unsafe { alloc.dupe(u8, argv[i + 1]) });
            i += 2;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "--include=")) {
            const val = arg["--include=".len..];
            try opts.includes.push(try unsafe { alloc.dupe(u8, val) });
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "--cxx-impl-annotations")) {
            if (i + 1 >= argv.len) return error.MissingFlagValue;
            if (old := opts.cxx_impl_annotations) unsafe { alloc.free(old); }
            opts.cxx_impl_annotations = try unsafe { alloc.dupe(u8, argv[i + 1]) };
            i += 2;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "--cxx-impl-annotations=")) {
            const val = arg["--cxx-impl-annotations=".len..];
            if (old := opts.cxx_impl_annotations) unsafe { alloc.free(old); }
            opts.cxx_impl_annotations = try unsafe { alloc.dupe(u8, val) };
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--output")) {
            if (i + 1 >= argv.len) return error.MissingFlagValue;
            const out_arg = argv[i + 1];
            if (std.mem.eql(u8, out_arg, "-")) {
                try opts.outputs.push(OutputTarget.stdout());
            } else {
                try opts.outputs.push(try OutputTarget.filePath(alloc, out_arg));
            }
            i += 2;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "--output=")) {
            const out_arg = arg["--output=".len..];
            if (std.mem.eql(u8, out_arg, "-")) {
                try opts.outputs.push(OutputTarget.stdout());
            } else {
                try opts.outputs.push(try OutputTarget.filePath(alloc, out_arg));
            }
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "--cfg")) {
            if (i + 1 >= argv.len) return error.MissingFlagValue;
            try opts.cfg_flags.push(try unsafe { alloc.dupe(u8, argv[i + 1]) });
            i += 2;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "--cfg=")) {
            const val = arg["--cfg=".len..];
            try opts.cfg_flags.push(try unsafe { alloc.dupe(u8, val) });
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "-") && arg.len > 1) {
            return error.UnknownCliFlag;
        }

        // Positional input Rust file path
        if (opts.input_path != null) {
            return error.TooManyPositionalArgs;
        }
        opts.input_path = try unsafe { alloc.dupe(u8, arg) };
        i += 1;
    }

    // `cxxbridge --header` with no input path emits standalone `rust/cxx.h`
    if (opts.emit_header && opts.input_path == null && !opts.show_help && !opts.show_version) {
        opts.emit_cxx_h = true;
    }

    if (opts.outputs.items.len == 0) {
        try opts.outputs.push(OutputTarget.stdout());
    }

    return opts;
}

pub struct CliRunResult {
    pub exit_code: u8;
    pub stdout_text: []u8;
    pub stderr_text: []u8;
    pub emit_kind: EmitKind;
    pub files_written: usize;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.stdout_text.len > 0) unsafe { alloc.free(_.stdout_text); }
        if (_.stderr_text.len > 0) unsafe { alloc.free(_.stderr_text); }
    }

    pub fn isOk(): bool {
        return _.exit_code == 0;
    }
}

pub fn formatUsageAlloc(alloc: std.mem.Allocator): ![]u8 {
    return try std.fmt.allocPrint(
        alloc,
        "cxxbridge {s}\n"
            ++ "USAGE:\n"
            ++ "    cxxbridge [OPTIONS] <input>\n"
            ++ "    cxxbridge --header\n\n"
            ++ "OPTIONS:\n"
            ++ "        --cfg <name=\"value\" | name>  Compilation configuration predicate\n"
            ++ "        --cxx-impl-annotations <ann> Optional annotation for generated symbols\n"
            ++ "        --header                     Emit header with declarations only\n"
            ++ "    -i, --include <header>           Any additional headers to #include\n"
            ++ "    -o, --output <file>              Path of file to write as output\n"
            ++ "    -h, --help                       Print help information\n"
            ++ "    -V, --version                    Print version information\n",
        .{CXXBRIDGE_CMD_VERSION},
    );
}

pub fn formatVersionAlloc(alloc: std.mem.Allocator): ![]u8 {
    return try std.fmt.allocPrint(alloc, "cxxbridge {s}\n", .{CXXBRIDGE_CMD_VERSION});
}

/// Executes the `cxxbridge` CLI command against an in-memory Rust source string
/// (or standalone `--header`) and writes outputs to `stdout_text` and/or `vfs`.
pub fn runCxxbridgeCli(
    alloc: std.mem.Allocator,
    argv: []const []const u8,
    input_source: ([]const u8)?,
    vfs: (*VirtualFs)?,
): !CliRunResult {
    let opts = parseCliArgs(alloc, argv) catch (e) {
        const msg = try std.fmt.allocPrint(alloc, "cxxbridge error: {s}\n", .{@errorName(e)});
        return CliRunResult{
            .exit_code = 2,
            .stdout_text = "",
            .stderr_text = msg,
            .emit_kind = EmitKind.ShowHelp,
            .files_written = 0,
        };
    };
    defer opts.deinit(alloc);

    const kind = opts.emitKind();
    switch (kind) {
        EmitKind.ShowHelp => {
            return CliRunResult{
                .exit_code = 0,
                .stdout_text = try formatUsageAlloc(alloc),
                .stderr_text = "",
                .emit_kind = kind,
                .files_written = 0,
            };
        },
        EmitKind.ShowVersion => {
            return CliRunResult{
                .exit_code = 0,
                .stdout_text = try formatVersionAlloc(alloc),
                .stderr_text = "",
                .emit_kind = kind,
                .files_written = 0,
            };
        },
        EmitKind.RuntimeCxxHeader => {
            const content = try emitFullCxxHeaderAlloc(alloc, FullHeaderOptions.default());
            defer { unsafe { alloc.free(content); } }
            return try dispatchOutputs(alloc, opts, kind, content, vfs);
        },
        EmitKind.Header, EmitKind.Implementation => {
            const src = input_source orelse {
                return CliRunResult{
                    .exit_code = 1,
                    .stdout_text = "",
                    .stderr_text = try unsafe { alloc.dupe(u8, "cxxbridge error: missing input Rust source\n") },
                    .emit_kind = kind,
                    .files_written = 0,
                };
            };

            let gen_opt = CodegenOpt.default();
            defer gen_opt.deinit(alloc);
            for (inc of opts.includes.items) {
                try gen_opt.addInclude(alloc, inc);
            }
            if (ann := opts.cxx_impl_annotations) {
                try gen_opt.setAnnotations(alloc, ann);
            }
            gen_opt.cfg_eval.deinit(alloc);
            gen_opt.cfg_eval = try opts.buildCfgEvaluator(alloc);

            let gen = generateFromSource(alloc, src, gen_opt) catch (e) {
                const msg = try std.fmt.allocPrint(alloc, "cxxbridge codegen error: {s}\n", .{@errorName(e)});
                return CliRunResult{
                    .exit_code = 1,
                    .stdout_text = "",
                    .stderr_text = msg,
                    .emit_kind = kind,
                    .files_written = 0,
                };
            };
            defer gen.deinit(alloc);

            const content = if (kind == EmitKind.Header) gen.header else gen.implementation;
            return try dispatchOutputs(alloc, opts, kind, content, vfs);
        },
    }
}

fn dispatchOutputs(
    alloc: std.mem.Allocator,
    opts: CliOptions,
    kind: EmitKind,
    content: []const u8,
    vfs: (*VirtualFs)?,
): !CliRunResult {
    let stdout_buf = OwnedBytes.init(alloc);
    let written: usize = 0;

    for (target of opts.outputs.items) {
        if (target.kind == OutputKind.Stdout) {
            try stdout_buf.appendSlice(content);
        } else {
            if (fs := vfs) {
                * = try fs.writeIfChanged(alloc, target.path, content);
                written += 1;
            }
        }
    }

    return CliRunResult{
        .exit_code = 0,
        .stdout_text = try stdout_buf.toOwnedSlice(),
        .stderr_text = "",
        .emit_kind = kind,
        .files_written = written,
    };
}

/// Validates a `--cfg` predicate string (either `ident` or `ident="value"`).
pub fn isValidCfgFlagSpec(spec: []const u8): bool {
    const s = std.mem.trim(u8, spec, " \t");
    if (s.len == 0) return false;
    if (eq := std.mem.indexOfScalar(u8, s, '=')) {
        return eq > 0 && eq + 1 < s.len;
    }
    return true;
}

/// Helper to run both `--header` and implementation generation for a single Rust source in one call.
pub struct DualEmitResult {
    pub header: []u8;
    pub source: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.header); }
        unsafe { alloc.free(_.source); }
    }
}

pub fn runDualEmit(
    alloc: std.mem.Allocator,
    input_name: []const u8,
    rust_source: []const u8,
    extra_include: ([]const u8)?,
    cfg_flag: ([]const u8)?,
): !DualEmitResult {
    let h_args = ManagedVec<[]const u8>.init(alloc);
    let c_args = ManagedVec<[]const u8>.init(alloc);

    try h_args.push("--header");
    if (inc := extra_include) {
        try h_args.push("--include");
        try h_args.push(inc);
        try c_args.push("--include");
        try c_args.push(inc);
    }
    if (cf := cfg_flag) {
        try h_args.push("--cfg");
        try h_args.push(cf);
        try c_args.push("--cfg");
        try c_args.push(cf);
    }
    try h_args.push(input_name);
    try c_args.push(input_name);

    let r_hdr = try runCxxbridgeCli(alloc, h_args.items, rust_source, null);
    errdefer r_hdr.deinit(alloc);
    if (!r_hdr.isOk()) return error.HeaderEmitFailed;

    let r_src = try runCxxbridgeCli(alloc, c_args.items, rust_source, null);
    errdefer r_src.deinit(alloc);
    if (!r_src.isOk()) return error.SourceEmitFailed;

    const out_h = try unsafe { alloc.dupe(u8, r_hdr.stdout_text) };
    errdefer { unsafe { alloc.free(out_h); } }
    const out_c = try unsafe { alloc.dupe(u8, r_src.stdout_text) };
    r_hdr.deinit(alloc);
    r_src.deinit(alloc);
    return DualEmitResult{
        .header = out_h,
        .source = out_c,
    };
}
