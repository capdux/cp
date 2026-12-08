// metro-symbolicate/src/cli.cp — CLI argument parsing and mode dispatch for metro-symbolicate
const std = @import("std");
import { strEq } from "cap:ascii";
import { SymbolicationOptions, SymbolicationError, NameSource } from "./symbolication.cp";

pub enum SymbolicateMode {
    StackTrace,
    SinglePosition,
    Attribution,
    ProfilerMap,
    ChromeTrace,
    HeapSnapshot,
}

pub struct SymbolicateCliArgs {
    pub map_path: ([]const u8)? = null,
    pub mode: SymbolicateMode = SymbolicateMode.StackTrace,
    pub options: SymbolicationOptions = SymbolicationOptions{},
    pub target_file: ([]const u8)? = null,
    pub line: i32? = null,
    pub column: i32? = null,
    pub module_filename: ([]const u8)? = null,
    pub hermes_crash: bool = false,
}

fn parseIntArg(val: []const u8): !i32 {
    return std.fmt.parseInt(i32, val, 10) catch return SymbolicationError.InvalidArguments;
}

/// Parse `metro-symbolicate` CLI flags into a structured `SymbolicateCliArgs`.
pub fn parseCliArgs(argv: []const []const u8): !SymbolicateCliArgs {
    let res = SymbolicateCliArgs{};
    let positional_count: usize = 0;
    let i: usize = 0;

    while (i < argv.len) {
        const arg = argv[i];
        if (strEq(arg, "--no-function-names")) {
            res.options.name_source = NameSource.IdentifierNames;
        } else if (strEq(arg, "--hermes-crash")) {
            res.hermes_crash = true;
            res.options.input_line_start = 1;
            res.options.input_column_start = 0;
        } else if (strEq(arg, "--attribution")) {
            res.mode = SymbolicateMode.Attribution;
        } else if (strEq(arg, "--profiler-map")) {
            res.mode = SymbolicateMode.ProfilerMap;
            if (i + 1 < argv.len) {
                i += 1;
                res.target_file = argv[i];
            }
        } else if (strEq(arg, "--chrome-trace")) {
            res.mode = SymbolicateMode.ChromeTrace;
            if (i + 1 < argv.len) {
                i += 1;
                res.target_file = argv[i];
            }
        } else if (strEq(arg, "--heap-snapshot")) {
            res.mode = SymbolicateMode.HeapSnapshot;
            if (i + 1 < argv.len) {
                i += 1;
                res.target_file = argv[i];
            }
        } else if (strEq(arg, "--input-line-start") && i + 1 < argv.len) {
            i += 1;
            res.options.input_line_start = try parseIntArg(argv[i]);
        } else if (strEq(arg, "--input-column-start") && i + 1 < argv.len) {
            i += 1;
            res.options.input_column_start = try parseIntArg(argv[i]);
        } else if (strEq(arg, "--output-line-start") && i + 1 < argv.len) {
            i += 1;
            res.options.output_line_start = try parseIntArg(argv[i]);
        } else if (strEq(arg, "--output-column-start") && i + 1 < argv.len) {
            i += 1;
            res.options.output_column_start = try parseIntArg(argv[i]);
        } else if (std.mem.startsWith(u8, arg, "--")) {
            return SymbolicationError.InvalidArguments;
        } else {
            if (positional_count == 0) {
                res.map_path = arg;
            } else if (positional_count == 1) {
                res.line = try parseIntArg(arg);
                res.mode = SymbolicateMode.SinglePosition;
            } else if (positional_count == 2) {
                res.column = try parseIntArg(arg);
            } else if (positional_count == 3) {
                res.module_filename = arg;
            }
            positional_count += 1;
        }
        i += 1;
    }

    if (res.map_path == null) {
        return SymbolicationError.InvalidArguments;
    }
    return res;
}
