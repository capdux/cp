# connect@3.7.0 (Agent Quickref)

> Extensible HTTP middleware dispatcher framework with route prefix mounting, URL stripping, and error middleware (migrated from npm/connect@3.7.0) | License: MIT
> Import: `import { ... } from "connect";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum NextAction`
- `export enum LayerKind`

## Functions
- `export fn getProtohost(url: &[]u8): (&[]u8)?;`
- `export fn extractPathname(url: &[]u8): &[]u8;`
- `export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn createServer(): ConnectApp;`
