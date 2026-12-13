[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# vscode-uri

> Version: `3.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The URI implementation used by VS Code and its extensions (npm vscode-uri 1:1 port in pure CP)

## Install & Import

```bash
cap add vscode-uri
```

```cp
import { isSchemeChar } from "vscode-uri";
```

## Core Exported API

- `export enum UriError`
- `export class UriComponents`
- `export class UriChange`
- `export class UriJson`
- `export class ParsedUriParts`
- `export class URI`
- `export class Utils`
- `export fn isSchemeChar(c: u8): bool;`
- `export fn isSchemeStartChar(c: u8): bool;`
- `export fn isValidScheme(scheme: &[]u8): bool;`
- `export fn validateUriComponents(scheme: &[]u8, authority: &[]u8, path: &[]u8, strict: bool): !void;`
- `export fn schemeFix(scheme: &[]u8, strict: bool): &[]u8;`
- `export fn referenceResolution(allocator: std.mem.Allocator, scheme: &[]u8, path_in: &[]u8): ![]u8;`
- `export fn encodeReservedTable(code: u8): (&[]u8)?;`
- `export fn isUnreservedChar(code: u8, isPath: bool, isAuthority: bool): bool;`
- `export fn encodeURIComponentFast(allocator: std.mem.Allocator, uriComponent: &[]u8, isPath: bool, isAuthority: bool): ![]u8;`
- `export fn encodeURIComponentMinimal(allocator: std.mem.Allocator, path_in: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn isValidUtf8Slice(bytes: &[]u8): bool;`
- `export fn tryDecodeHexRun(allocator: std.mem.Allocator, run: &[]u8): !([]u8)?;`
- `export fn decodeURIComponentGraceful(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn percentDecode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn splitRfc3986(value: &[]u8): ParsedUriParts;`
- `export fn toLowerAsciiAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn encodeWithMode(allocator: std.mem.Allocator, input: &[]u8, isPath: bool, isAuthority: bool, skipEncoding: bool): ![]u8;`
- `export fn formatUri(allocator: std.mem.Allocator, uri: URI, skipEncoding: bool): ![]u8;`
- `export fn uriToFsPathPlatform(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool, win: bool): ![]u8;`
- `export fn uriToFsPath(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool): ![]u8;`
- `export fn posixNormalize(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn posixJoin(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;`
- `export fn posixResolve(allocator: std.mem.Allocator, base: &[]u8, parts: &[]&[]u8): ![]u8;`
- `export fn posixDirname(input: &[]u8): &[]u8;`
- `export fn posixBasename(input: &[]u8): &[]u8;`
- `export fn posixExtname(input: &[]u8): &[]u8;`
