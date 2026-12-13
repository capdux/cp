// Type definitions for CP

export class TerserOutputConfig {
    comments: bool,
    preserve_legal_comments: bool,
    ascii_only: bool,
    keep_newlines: bool,
}

export class TerserMangleConfig {
    enabled: bool,
    toplevel: bool,
    reserved: &[]&[]u8,
}

export class TerserSourceMapConfig {
    enabled: bool,
    include_sources: bool,
}

export class TerserConfig {
    output: TerserOutputConfig,
    mangle: TerserMangleConfig,
    source_map: TerserSourceMapConfig,
}

export class MinifierOptions {
    code: &[]u8,
    filename: &[]u8,
    map: (&[]u8)?,
    reserved: &[]&[]u8,
    config: TerserConfig,
}

export class MinifierResult {
    code: []u8,
    map: ([]u8)?,
    decoded_map: (&[]u8)?,
    comments_removed: usize,
    fn deinit(allocator: std.mem.Allocator);
    fn getMap(): (&[]u8)?;
}

export fn minify(allocator: std.mem.Allocator, options: MinifierOptions): !MinifierResult;
export fn minifier(allocator: std.mem.Allocator, options: MinifierOptions): !MinifierResult;
