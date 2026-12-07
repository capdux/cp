// Type definitions for CP

export class GlobrexOptions {
    extended: bool,
    globstar: bool,
    strict: bool,
    filepath: bool,
    flags: &[]u8,
    isWin: bool,
}

export fn defaultOptions(): GlobrexOptions;
export class GlobrexPathResult {
    regex: []u8,
    flags: []u8,
    segments: [][]u8,
    globstar: []u8,
    fn deinit(allocator: std.mem.Allocator);
}

export class GlobrexResult {
    regex: []u8,
    flags: []u8,
    path: GlobrexPathResult?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum AddOnly {
    Both,
    Regex,
    Path
}

export class AddOpts {
    split: bool,
    last: bool,
    only: AddOnly,
}

export fn hasFlag(flags: &[]u8, flag: u8): bool;
export class GlobrexBuilder {
    allocator: std.mem.Allocator,
    opts: GlobrexOptions,
    hasGFlag: bool,
    sep: &[]u8,
    globstarSegment: &[]u8,
    wildcardSegment: &[]u8,
    regexBuf: std.ArrayList(u8),
    segmentBuf: std.ArrayList(u8),
    pathRegexBuf: std.ArrayList(u8),
    pathSegments: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, opts: GlobrexOptions): GlobrexBuilder;
    fn deinit(_: auto);
    fn appendStr(_: auto, str: &[]u8, addOpts: AddOpts): !void;
    fn appendByte(_: auto, ch: u8, addOpts: AddOpts): !void;
    fn appendEscapedByte(_: auto, ch: u8, addOpts: AddOpts): !void;
}

export fn globrex(allocator: std.mem.Allocator, glob: &[]u8, opts: GlobrexOptions): !GlobrexResult;
