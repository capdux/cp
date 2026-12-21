const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { PrettyOptions, parseCliArgs } from "./options.cp";

pub struct DestinationConfig {
    destFd: i32 = 1,
    destPath: string? = null,
    append: bool = true,
    mkdir: bool = false,
    sync: bool = false,
    minLength: usize = 0,
}

pub struct CliConfig {
    options: PrettyOptions = PrettyOptions {},
    destination: DestinationConfig = DestinationConfig {},
    configPath: string? = null,
    showHelp: bool = false,
    showVersion: bool = false,
}

pub fn buildSafeSonicBoom(destPath: string?, destFd: i32, append: bool, mkdir: bool, sync: bool): DestinationConfig {
    return DestinationConfig {
        destFd: if (destPath != null) -1 else destFd,
        destPath: destPath,
        append: append,
        mkdir: mkdir,
        sync: sync,
        minLength: if (sync) 0 else 4096,
    };
}

pub fn parseDestinationSpec(spec: string): DestinationConfig {
    if (fd := (std.fmt.parseInt(i32, spec, 10) catch null)) {
        return buildSafeSonicBoom(null, fd, true, false, false);
    }
    return buildSafeSonicBoom(spec, -1, true, true, false);
}

pub fn applyJsonConfig(allocator: std.mem.Allocator, opts: *PrettyOptions, jsonText: string): !void {
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    const parsed = std.json.parseFromSlice(std.json.Value, aa, jsonText, .{}) catch return;
    if (parsed.value != .object) return;
    const obj = &parsed.value.object;

    if (v := obj.get("colorize")) {
        if (v == .bool) opts.colorize = v.bool;
    }
    if (v := obj.get("colorizeObjects")) {
        if (v == .bool) opts.colorizeObjects = v.bool;
    }
    if (v := obj.get("crlf")) {
        if (v == .bool) opts.crlf = v.bool;
    }
    if (v := obj.get("hideObject")) {
        if (v == .bool) opts.hideObject = v.bool;
    }
    if (v := obj.get("levelFirst")) {
        if (v == .bool) opts.levelFirst = v.bool;
    }
    if (v := obj.get("singleLine")) {
        if (v == .bool) opts.singleLine = v.bool;
    }
    if (v := obj.get("useOnlyCustomProps")) {
        if (v == .bool) opts.useOnlyCustomProps = v.bool;
    }
    if (v := obj.get("translateTime")) {
        if (v == .bool) {
            opts.translateTime = v.bool;
        } else if (v == .string) {
            opts.translateTime = true;
            opts.translateTimeFormat = try unsafe { allocator.dupe(u8, v.string) };
        }
    }
    if (v := obj.get("messageKey")) {
        if (v == .string) opts.messageKey = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("levelKey")) {
        if (v == .string) opts.levelKey = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("timestampKey")) {
        if (v == .string) opts.timestampKey = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("ignore")) {
        if (v == .string) opts.ignore = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("include")) {
        if (v == .string) opts.include = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("minimumLevel")) {
        if (v == .string) opts.minimumLevel = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("messageFormat")) {
        if (v == .string) opts.messageFormat = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("customLevels")) {
        if (v == .string) opts.customLevels = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("customColors")) {
        if (v == .string) opts.customColors = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("errorLikeObjectKeys")) {
        if (v == .string) opts.errorLikeObjectKeys = try unsafe { allocator.dupe(u8, v.string) };
    }
    if (v := obj.get("errorProps")) {
        if (v == .string) opts.errorProps = try unsafe { allocator.dupe(u8, v.string) };
    }
}

pub fn parseFullCli(args: []const string): CliConfig {
    let cfg = CliConfig {
        options: parseCliArgs(args),
    };
    let i: usize = 0;
    while (i < args.len) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
            cfg.showHelp = true;
        } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--version")) {
            cfg.showVersion = true;
        } else if (std.mem.eql(u8, arg, "--config") && i + 1 < args.len) {
            cfg.configPath = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-D") || std.mem.eql(u8, arg, "--destination")) && i + 1 < args.len) {
            cfg.destination = parseDestinationSpec(args[i + 1]);
            i += 1;
        } else if (std.mem.eql(u8, arg, "--sync")) {
            cfg.destination.sync = true;
            cfg.destination.minLength = 0;
        } else if (std.mem.eql(u8, arg, "--no-append")) {
            cfg.destination.append = false;
        } else if (std.mem.eql(u8, arg, "--mkdir")) {
            cfg.destination.mkdir = true;
        }
        i += 1;
    }
    return cfg;
}

pub fn defaultRcFileNames(): [4]string {
    return [
        ".pino-prettyrc",
        ".pino-prettyrc.json",
        "pino-pretty.config.cjs",
        "pino-pretty.config.js",
    ];
}

pub fn isBooleanOptionFlag(flag: string): bool {
    const cleaned = trim(flag);
    return eqIgnoreCase(cleaned, "colorize") ||
        eqIgnoreCase(cleaned, "colorizeObjects") ||
        eqIgnoreCase(cleaned, "crlf") ||
        eqIgnoreCase(cleaned, "hideObject") ||
        eqIgnoreCase(cleaned, "levelFirst") ||
        eqIgnoreCase(cleaned, "singleLine") ||
        eqIgnoreCase(cleaned, "useOnlyCustomProps") ||
        eqIgnoreCase(cleaned, "sync") ||
        eqIgnoreCase(cleaned, "append") ||
        eqIgnoreCase(cleaned, "mkdir");
}

pub fn cliHelpText(): string {
    return "Usage: pino-pretty [options]\n" ++
        "  -c, --colorize            Colorize log output\n" ++
        "  -f, --levelFirst          Display level before timestamp\n" ++
        "  -H, --hideObject          Hide extra log object properties\n" ++
        "  -i, --ignore <keys>       Comma-separated keys to ignore\n" ++
        "  -I, --include <keys>      Comma-separated keys to include\n" ++
        "  -L, --minimumLevel <lvl>  Minimum level to display\n" ++
        "  -m, --messageKey <key>    Key for log message (default: msg)\n" ++
        "  -o, --messageFormat <fmt> Custom message format template\n" ++
        "  -S, --singleLine          Print objects on a single line\n" ++
        "  -t, --translateTime [fmt] Format epoch timestamps\n";
}
