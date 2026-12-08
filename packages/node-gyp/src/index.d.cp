// Type definitions for CP

import { trim, eqIgnoreCase } from "cap:ascii";
import { Logger, LogLevel } from "./log_util.cp";
export enum GypCommand {
    Build = 0,
    Clean = 1,
    Configure = 2,
    Rebuild = 3,
    Install = 4,
    List = 5,
    Remove = 6,
    Help = 7,
    Version = 8,
    Unknown = 9
}

export fn resolveCommand(name: string): GypCommand;
export fn commandName(cmd: GypCommand): string;
export class GypOpts {
    debug: bool,
    ensure: bool,
    silent: bool,
    verbose: bool,
    silly: bool,
    help: bool,
    version: bool,
    target: string,
    arch: string,
    distUrl: string,
    devdir: string,
    directory: string,
    python: string,
    msvsVersion: string,
    loglevel: string,
    jobs: usize,
}

export class TodoItem {
    command: GypCommand,
    rawName: string,
}

export class Gyp {
    version: string,
    opts: GypOpts,
    logger: Logger,
    todo: std.ArrayListUnmanaged(TodoItem),
    remainArgs: std.ArrayListUnmanaged(string),
    fn init(): Gyp;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseArgv(_: auto, alloc: std.mem.Allocator, argv: &[]string): !void;
    fn usage(): string;
}

export fn parseFlagValue(arg: string, prefix: string): string?;
export fn formatErrorMessage(alloc: std.mem.Allocator, errName: string, detail: string): ![]u8;
export fn formatIssueMessage(alloc: std.mem.Allocator, nodeVersion: string, osName: string): ![]u8;
