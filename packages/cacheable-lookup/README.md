[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cacheable-lookup

> Version: `7.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A cacheable dns.lookup(...) that respects TTL.

## Install & Import

```bash
cap add cacheable-lookup
```

```cp
import { map4to6 } from "cacheable-lookup";
```

## Core Exported API

- `export enum LookupSource`
- `export class RawDnsRecord`
- `export class DnsEntry`
- `export class IfaceInfo`
- `export class LookupOptions`
- `export class LookupStats`
- `export class CacheableLookupOptions`
- `export class ResolverBackend`
- `export class CachedHost`
- `export class HttpAgentStub`
- `export class CacheableLookup`
- `export fn map4to6(alloc: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(DnsEntry)): !void;`
- `export fn freeEntries(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(DnsEntry));`
