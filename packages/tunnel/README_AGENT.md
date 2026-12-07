# tunnel@0.0.6 (Agent Quickref)

> Node HTTP/HTTPS Agents for tunneling proxies. | License: MIT
> Import: `import { ... } from "tunnel";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TunnelMode`

## Functions
- `export fn stripPort(host_header: &[]u8): &[]u8;`
- `export fn toOptions(host: &[]u8, port: u16, local_address: (&[]u8)?): RequestTarget;`
- `export fn mergeProxyOptions(base: ProxyOptions, overrides: ProxyOptions): ProxyOptions;`
- `export fn isDebugEnabled(env_val: (&[]u8)?): bool;`
- `export fn httpOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
