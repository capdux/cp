// Type definitions for CP

export enum UriError {
    SchemeMissing,
    SchemeIllegalCharacters,
    PathMustStartWithSlash,
    PathCannotStartWithDoubleSlash,
    OutOfMemory
}

export class UriComponents {
    scheme: &[]u8,
    authority: &[]u8,
    path: &[]u8,
    query: &[]u8,
    fragment: &[]u8,
}

export class UriChange {
    scheme: (&[]u8)?,
    authority: (&[]u8)?,
    path: (&[]u8)?,
    query: (&[]u8)?,
    fragment: (&[]u8)?,
    clearScheme: bool,
    clearAuthority: bool,
    clearPath: bool,
    clearQuery: bool,
    clearFragment: bool,
}

export class UriJson {
    mid: i32,
    scheme: &[]u8,
    authority: &[]u8,
    path: &[]u8,
    query: &[]u8,
    fragment: &[]u8,
    external: (&[]u8)?,
    fsPath: (&[]u8)?,
    sep: u8?,
}

export fn isSchemeChar(c: u8): bool;
export fn isSchemeStartChar(c: u8): bool;
export fn isValidScheme(scheme: &[]u8): bool;
export fn validateUriComponents(scheme: &[]u8, authority: &[]u8, path: &[]u8, strict: bool): !void;
export fn schemeFix(scheme: &[]u8, strict: bool): &[]u8;
export fn referenceResolution(allocator: std.mem.Allocator, scheme: &[]u8, path_in: &[]u8): ![]u8;
export fn encodeReservedTable(code: u8): (&[]u8)?;
export fn isUnreservedChar(code: u8, isPath: bool, isAuthority: bool): bool;
export fn encodeURIComponentFast(allocator: std.mem.Allocator, uriComponent: &[]u8, isPath: bool, isAuthority: bool): ![]u8;
export fn encodeURIComponentMinimal(allocator: std.mem.Allocator, path_in: &[]u8): ![]u8;
export fn hexVal(c: u8): u8?;
export fn isValidUtf8Slice(bytes: &[]u8): bool;
export fn tryDecodeHexRun(allocator: std.mem.Allocator, run: &[]u8): !([]u8)?;
export fn decodeURIComponentGraceful(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn percentDecode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export class ParsedUriParts {
    scheme: &[]u8,
    authority: &[]u8,
    path: &[]u8,
    query: &[]u8,
    fragment: &[]u8,
}

export fn splitRfc3986(value: &[]u8): ParsedUriParts;
export fn toLowerAsciiAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn encodeWithMode(allocator: std.mem.Allocator, input: &[]u8, isPath: bool, isAuthority: bool, skipEncoding: bool): ![]u8;
export fn formatUri(allocator: std.mem.Allocator, uri: URI, skipEncoding: bool): ![]u8;
export fn uriToFsPathPlatform(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool, win: bool): ![]u8;
export fn uriToFsPath(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool): ![]u8;
export class URI {
    allocator: std.mem.Allocator,
    scheme: []u8,
    authority: []u8,
    path: []u8,
    query: []u8,
    fragment: []u8,
    cached_formatted: ([]u8)?,
    cached_fs_path: ([]u8)?,
    fn deinit(_: auto);
    fn init(alloc: std.mem.Allocator, scheme_in: &[]u8, authority_in: &[]u8, path_in: &[]u8, query_in: &[]u8, fragment_in: &[]u8, strict: bool): !URI;
    fn parse(alloc: std.mem.Allocator, value: &[]u8, strict: bool): !URI;
    fn filePlatform(alloc: std.mem.Allocator, fs_path: &[]u8, win: bool): !URI;
    fn file(alloc: std.mem.Allocator, fs_path: &[]u8): !URI;
    fn from(alloc: std.mem.Allocator, components: UriComponents): !URI;
    fn revive(alloc: std.mem.Allocator, data: UriJson): !URI;
    fn isUri(components: UriComponents): bool;
    fn with(change: UriChange): !URI;
    fn fsPath(_: auto): !&[]u8;
    fn toString(_: auto, skipEncoding: bool): !&[]u8;
    fn toStringOwned(alloc: std.mem.Allocator, skipEncoding: bool): ![]u8;
    fn toJSON(): UriJson;
    fn eql(other: URI): bool;
}

export fn posixNormalize(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn posixJoin(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;
export fn posixResolve(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;
export fn posixDirname(input: &[]u8): &[]u8;
export fn posixBasename(input: &[]u8): &[]u8;
export fn posixExtname(input: &[]u8): &[]u8;
export class Utils {
    fn joinPath(uri: URI, paths: &[]&[]u8): !URI;
    fn resolvePath(uri: URI, paths: &[]&[]u8): !URI;
    fn dirname(uri: URI): !URI;
    fn basename(uri: URI): &[]u8;
    fn extname(uri: URI): &[]u8;
}

