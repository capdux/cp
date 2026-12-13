// Type definitions for CP

export error UrlError { RelativeUrlWithoutBase, InvalidPort, InvalidDomainCharacter, SchemeRequiresHost, MissingRepositoryPath, EmptyLocalPath, HostTooLong, InvalidUtf8, InvalidRemoteHelperName, InvalidUrlStructure, UserWithoutHost, HomeDirNotFound, UnsupportedAlternativeForm, OutOfMemory }

export enum SchemeKind {
    File,
    Git,
    Ssh,
    Http,
    Https,
    Ext,
    Helper,
    HelperUrl
}

export class Scheme {
    kind: SchemeKind,
    customName: (&[]u8)?,
    fn file(): Scheme;
    fn git(): Scheme;
    fn ssh(): Scheme;
    fn http(): Scheme;
    fn https(): Scheme;
    fn ext(): Scheme;
    fn helper(name: &[]u8): Scheme;
    fn helperUrl(name: &[]u8): Scheme;
    fn fromStr(value: &[]u8): Scheme;
    fn asStr(): &[]u8;
    fn defaultPort(): u16?;
    fn isHttp(): bool;
    fn isSshOrGit(): bool;
    fn isRemoteHelperForm(): bool;
    fn eql(other: Scheme): bool;
}

export enum ForUserKind {
    Current,
    Name
}

export class ForUser {
    kind: ForUserKind,
    name: (&[]u8)?,
    fn current(): ForUser;
    fn named(username: &[]u8): ForUser;
    fn intoName(): (&[]u8)?;
    fn eql(other: ForUser): bool;
}

export class ParsedExpandPath {
    user: ForUser?,
    path: &[]u8,
}

export fn expandPathParse(allocator: std.mem.Allocator, path: &[]u8): !ParsedExpandPath;
export fn expandPathForShell(allocator: std.mem.Allocator, path: &[]u8): !&[]u8;
export fn expandPathWith(allocator: std.mem.Allocator, user: ForUser?, path: &[]u8, resolvedHome: (&[]u8)?): !&[]u8;
export fn expandPath(allocator: std.mem.Allocator, user: ForUser?, path: &[]u8, currentHome: (&[]u8)?): !&[]u8;
export class ParsedUrl {
    scheme: &[]u8,
    username: &[]u8,
    password: (&[]u8)?,
    host: (&[]u8)?,
    port: u16?,
    path: &[]u8,
    pathWithPercentEscapes: (&[]u8)?,
    fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedUrl;
}

export class HostPort {
    host: (&[]u8)?,
    port: u16?,
}

export fn isValidSchemeChar(c: u8): bool;
export fn containsWhitespace(input: &[]u8): bool;
export fn hasValidPercentEncoding(input: &[]u8): bool;
export fn percentDecodeBytes(allocator: std.mem.Allocator, input: &[]u8): !&[]u8;
export fn percentDecodedLen(input: &[]u8): usize;
export fn percentDecodeUtf8(allocator: std.mem.Allocator, input: &[]u8): !&[]u8;
export fn needsHttpPathEncode(b: u8): bool;
export fn needsUserinfoEncode(b: u8, encodeColon: bool): bool;
export fn percentEncodeHttpPath(allocator: std.mem.Allocator, input: &[]u8): !&[]u8;
export fn percentEncodeUserinfo(allocator: std.mem.Allocator, input: &[]u8, encodeColon: bool): !&[]u8;
export fn toAsciiLower(allocator: std.mem.Allocator, input: &[]u8): !&[]u8;
export fn isValidIpv4(s: &[]u8): bool;
export fn isValidIpv6(s: &[]u8): bool;
export fn normalizeIpv6Literal(allocator: std.mem.Allocator, host: &[]u8): (&[]u8)?;
export fn isNormalizableHostname(host: &[]u8): bool;
export fn normalizeHttpHostname(allocator: std.mem.Allocator, host: &[]u8): !&[]u8;
export fn normalizeGitHostname(allocator: std.mem.Allocator, host: &[]u8): !&[]u8;
export fn parseHostPort(allocator: std.mem.Allocator, hostPort: &[]u8, allowUnbracketedIpv6: bool, strictAuthority: bool): !HostPort;
export enum ArgumentSafetyKind {
    Absent,
    Usable,
    Dangerous
}

export class ArgumentSafety {
    kind: ArgumentSafetyKind,
    value: (&[]u8)?,
    fn absent(): ArgumentSafety;
    fn usable(v: &[]u8): ArgumentSafety;
    fn dangerous(v: &[]u8): ArgumentSafety;
    fn asUsable(): (&[]u8)?;
    fn isDangerous(): bool;
    fn eql(other: ArgumentSafety): bool;
}

export class QueryPair {
    name: &[]u8,
    value: &[]u8,
}

export class PathComponents {
    path: &[]u8,
    hasQuery: bool,
    query: &[]QueryPair,
    fragment: (&[]u8)?,
}

export fn looksLikeCommandLineOption(b: &[]u8): bool;
export fn isValidRemoteHelperName(input: &[]u8): bool;
export class Url {
    scheme: Scheme,
    user: (&[]u8)?,
    password: (&[]u8)?,
    host: (&[]u8)?,
    serializeAlternativeForm: bool,
    port: u16?,
    path: &[]u8,
    pathWithPercentEscapes: (&[]u8)?,
    fn defaultUrl(): Url;
    fn fromPartsUnchecked(scheme: Scheme, user: (&[]u8)?, password: (&[]u8)?, host: (&[]u8)?, port: u16?, path: &[]u8, serializeAlternativeForm: bool): Url;
    fn setUser(_: auto, newUser: (&[]u8)?): (&[]u8)?;
    fn setPassword(_: auto, newPassword: (&[]u8)?): (&[]u8)?;
    fn withRequestAlternateForm(useAlternateForm: bool): Url;
    fn getUser(): (&[]u8)?;
    fn userAsArgument(): ArgumentSafety;
    fn userArgumentSafe(): (&[]u8)?;
    fn getPassword(): (&[]u8)?;
    fn getHost(): (&[]u8)?;
    fn hostUnbracketed(): (&[]u8)?;
    fn hostAsArgument(): ArgumentSafety;
    fn hostArgumentSafe(): (&[]u8)?;
    fn retainedPercentEscapedPath(allocator: std.mem.Allocator): (&[]u8)?;
    fn originalPath(allocator: std.mem.Allocator): &[]u8;
    fn pathQueryFragment(allocator: std.mem.Allocator): !PathComponents;
    fn pathArgumentSafe(): (&[]u8)?;
    fn pathIsRoot(): bool;
    fn portOrDefault(): u16?;
    fn hostNeedsBrackets(): bool;
    fn canonicalize(_: auto, allocator: std.mem.Allocator, currentDir: &[]u8): !bool;
    fn canonicalized(allocator: std.mem.Allocator, currentDir: &[]u8): !Url;
    fn clone(): Url;
    fn eql(other: Url): bool;
    fn toBString(allocator: std.mem.Allocator): !&[]u8;
    fn toDisplayString(allocator: std.mem.Allocator): !&[]u8;
    fn serializeAlternative(allocator: std.mem.Allocator): !&[]u8;
    fn serializeCanonical(allocator: std.mem.Allocator): !&[]u8;
}

export enum UrlKind {
    Url,
    Scp,
    Local
}

export enum InputSchemeKind {
    Url,
    Scp,
    Local,
    RemoteHelper
}

export class InputScheme {
    kind: InputSchemeKind,
    pos: usize,
}

export fn findRemoteHelperEnd(input: &[]u8): usize?;
export fn findScheme(input: &[]u8): InputScheme;
export fn parseRemoteHelper(allocator: std.mem.Allocator, input: &[]u8, helperEnd: usize): !Url;
export fn parseUrl(allocator: std.mem.Allocator, input: &[]u8, protocolEnd: usize): !Url;
export fn parseScp(allocator: std.mem.Allocator, input: &[]u8, colon: usize): !Url;
export fn parseFileUrl(allocator: std.mem.Allocator, input: &[]u8, protocolColon: usize): !Url;
export fn parseLocal(allocator: std.mem.Allocator, input: &[]u8): !Url;
export fn parse(allocator: std.mem.Allocator, input: &[]u8): !Url;
export fn fromParts(allocator: std.mem.Allocator, scheme: Scheme, user: (&[]u8)?, password: (&[]u8)?, host: (&[]u8)?, port: u16?, path: &[]u8, serializeAlternativeForm: bool): !Url;
