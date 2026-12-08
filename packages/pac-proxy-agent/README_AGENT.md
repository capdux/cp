# pac-proxy-agent@9.1.1 (Agent Quickref)

> PAC (Proxy Auto-Config) proxy directive parser, credential sanitizer, SHA-1 script hash cache, and fallback routing (migrated from npm/pac-proxy-agent@9.1.1) | License: MIT
> Import: `import { ... } from "pac-proxy-agent";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ProxyDirectiveKind`

## Functions
- `export fn stripPacPrefix(uri: &[]u8): &[]u8;`
- `export fn isIpHost(host: &[]u8): bool;`
- `export fn resolveServername(explicit_servername: (&[]u8)?, host: &[]u8): (&[]u8)?;`
- `export fn sanitizeProxyResultCredentials(allocator: std.mem.Allocator, result: &[]u8): ![]u8;`
- `export fn parsePacResult(allocator: std.mem.Allocator, result: &[]u8, fallback_to_direct: bool): !std.ArrayList(ProxyDirective);`
