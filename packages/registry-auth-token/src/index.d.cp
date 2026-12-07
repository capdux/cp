// Type definitions for CP

import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { IniDoc } from "cap:ini";
export enum AuthType {
    Bearer,
    Basic
}

export class KvEntry {
    key: &[]u8,
    value: &[]u8,
}

export class AuthToken {
    token: []u8,
    kind: AuthType,
    username: ([]u8)?,
    password: ([]u8)?,
    fn deinit(alloc: std.mem.Allocator);
}

export class AuthOptions {
    npmrc: &[]KvEntry,
    recursive: bool,
    env: &[]KvEntry,
}

export fn lookupEntry(entries: &[]KvEntry, key: &[]u8): (&[]u8)?;
export fn parseNpmrc(alloc: std.mem.Allocator, content: &[]u8): ![]KvEntry;
export fn freeNpmrc(alloc: std.mem.Allocator, entries: []KvEntry);
export fn replaceEnvVar(alloc: std.mem.Allocator, raw: &[]u8, env: &[]KvEntry): !([]u8)?;
export fn lookupWithSlash(alloc: std.mem.Allocator, npmrc: &[]KvEntry, reg_url: &[]u8, suffix: &[]u8): !(&[]u8)?;
export fn getAuthInfoForUrl(alloc: std.mem.Allocator, reg_url: &[]u8, npmrc: &[]KvEntry, env: &[]KvEntry): !AuthToken?;
export class HostPath {
    host: &[]u8,
    path: &[]u8,
}

export fn splitHostAndPath(raw_url: &[]u8): HostPath;
export fn parentPathLen(path: &[]u8, len: usize): usize;
export fn getRegistryAuthInfo(alloc: std.mem.Allocator, check_url: &[]u8, opts: AuthOptions): !AuthToken?;
export fn getRegistryAuthToken(alloc: std.mem.Allocator, check_url: (&[]u8)?, opts: AuthOptions): !AuthToken?;
export fn getRegistryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc: &[]KvEntry): ![]u8;
