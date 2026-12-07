// Type definitions for CP

export class AnsiColorEntry {
    color: &[]u8,
    class_name: &[]u8,
}

export class AnserOptions {
    json: bool,
    use_classes: bool,
    remove_empty: bool,
    clearLine: bool,
}

export class AnserJsonEntry {
    content: []u8,
    fg: ([]u8)?,
    bg: ([]u8)?,
    fg_truecolor: ([]u8)?,
    bg_truecolor: ([]u8)?,
    isInverted: bool,
    clearLine: bool,
    decoration: (&[]u8)?,
    decorations: std.ArrayListUnmanaged([]const u8),
    was_processed: bool,
    fn isEmpty(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn freeJsonEntries(alloc: std.mem.Allocator, entries: []AnserJsonEntry);
export fn setOptString(alloc: std.mem.Allocator, slot: &mut ([]u8)?, value: (&[]u8)?): !void;
export fn escapeForHtmlImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
export fn isHexDigit(c: u8): bool;
export fn isLinkChar(c: u8): bool;
export fn linkifyImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
export class CsiMatch {
    prefix: &[]u8,
    params: &[]u8,
    cmd: &[]u8,
    rest: &[]u8,
}

export fn matchCsi(text: &[]u8): CsiMatch?;
export fn jsParseInt(s: &[]u8): i32?;
export class Anser {
    fg: ([]u8)?,
    bg: ([]u8)?,
    fg_truecolor: ([]u8)?,
    bg_truecolor: ([]u8)?,
    bright: i32,
    decorations: std.ArrayListUnmanaged([]const u8),
    palette_initialized: bool,
    palette_colors: [256]([]u8)?,
    fn init(): Anser;
    fn escapeForHtml(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
    fn linkify(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
    fn ansiToHtml(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]u8;
    fn ansiToJson(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]AnserJsonEntry;
    fn ansiToText(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setupPalette(_: auto, alloc: std.mem.Allocator): !void;
    fn removeDecoration(_: auto, decoration: &[]u8);
    fn toHtml(_: auto, alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]u8;
    fn toJson(_: auto, alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]AnserJsonEntry;
    fn toText(_: auto, alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
    fn processText(_: auto, alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions, markup: bool): ![]u8;
    fn processJson(_: auto, alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions, markup: bool): ![]AnserJsonEntry;
    fn processChunkJson(_: auto, alloc: std.mem.Allocator, text: &[]u8, options: AnserOptions, markup: bool): !AnserJsonEntry;
    fn processChunkHtml(_: auto, alloc: std.mem.Allocator, text: &[]u8, options: AnserOptions, markup: bool): ![]u8;
}

export fn applyReverseDecoration(alloc: std.mem.Allocator, entry: &mut AnserJsonEntry, use_classes: bool): !void;
export fn escapeForHtml(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
export fn linkify(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
export fn ansiToHtml(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]u8;
export fn ansiToJson(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]AnserJsonEntry;
export fn ansiToText(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;
