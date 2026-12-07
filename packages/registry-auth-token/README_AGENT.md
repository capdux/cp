# registry-auth-token@5.1.1 (Agent Quickref)

> Get the auth token set for an npm registry from .npmrc configuration (Basic/Bearer/legacy auth, recursive path lookup, registryUrl resolver) | License: MIT
> Import: `import { ... } from "registry-auth-token";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum AuthType`

## Functions
- `export fn lookupEntry(entries: &[]KvEntry, key: &[]u8): (&[]u8)?;`
- `export fn parseNpmrc(alloc: std.mem.Allocator, content: &[]u8): ![]KvEntry;`
- `export fn freeNpmrc(alloc: std.mem.Allocator, entries: []KvEntry);`
- `export fn replaceEnvVar(alloc: std.mem.Allocator, raw: &[]u8, env: &[]KvEntry): !([]u8)?;`
- `export fn lookupWithSlash(alloc: std.mem.Allocator, npmrc: &[]KvEntry, reg_url: &[]u8, suffix: &[]u8): !(&[]u8)?;`
- `export fn getAuthInfoForUrl(alloc: std.mem.Allocator, reg_url: &[]u8, npmrc: &[]KvEntry, env: &[]KvEntry): !AuthToken?;`
- `export fn splitHostAndPath(raw_url: &[]u8): HostPath;`
- `export fn parentPathLen(path: &[]u8, len: usize): usize;`
- `export fn getRegistryAuthInfo(alloc: std.mem.Allocator, check_url: &[]u8, opts: AuthOptions): !AuthToken?;`
- `export fn getRegistryAuthToken(alloc: std.mem.Allocator, check_url: (&[]u8)?, opts: AuthOptions): !AuthToken?;`
- `export fn getRegistryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc: &[]KvEntry): ![]u8;`
