[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# get-port-please

> Version: `3.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get an available TCP port to listen

## Install & Import

```bash
cap add get-port-please
```

```cp
import { isUnsafePort } from "get-port-please";
```

## Core Exported API

- `export error GetPortError { UnableToFindPort, UnableToFindRandomPort, TimeoutWaitingForPort, InvalidPort, OutOfMemory }`
- `export class GetPortOptions`
- `export class WaitForPortOptions`
- `export class SocketAddressOptions`
- `export fn isUnsafePort(port: u16): bool;`
- `export fn isSafePort(port: u16): bool;`
- `export fn logVerbose(verbose: bool, msg: &[]u8);`
- `export fn generateRange(alloc: std.mem.Allocator, start_port: u16, end_port: u16): []u16 ! GetPortError;`
- `export fn isValidHostname(hostname: &[]u8): bool;`
- `export fn validateHostname(hostname: (&[]u8)?, is_public: bool, verbose: bool): (&[]u8)?;`
- `export fn fmtOnHost(alloc: std.mem.Allocator, hostname: (&[]u8)?): []u8 ! GetPortError;`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn parseHostToIpv4(host: (&[]u8)?): Ipv4Addr?;`
- `export fn tryPort(port: u16, host: (&[]u8)?): u16?;`
- `export fn getLocalHosts(alloc: std.mem.Allocator, additional: &[](&[]u8)?): [](&[]u8)? ! GetPortError;`
- `export fn findPort(ports: &[]u16, host: (&[]u8)?): u16?;`
- `export fn checkPortHosts(port: u16, hosts: &[](&[]u8)?, verbose: bool): u16?;`
- `export fn checkPort(port: u16, host: (&[]u8)?, verbose: bool): u16?;`
- `export fn getRandomPort(host: (&[]u8)?): u16 ! GetPortError;`
- `export fn parseEnvPort(): u16?;`
- `export fn getPort(alloc: std.mem.Allocator, user_opts: GetPortOptions): u16 ! GetPortError;`
- `export fn waitForPort(port: u16, opts: WaitForPortOptions): void ! GetPortError;`
- `export fn getSocketAddress(alloc: std.mem.Allocator, opts: SocketAddressOptions): []u8 ! GetPortError;`
- `export fn cleanSocket(path: &[]u8);`
- `export fn isSocketSupported(alloc: std.mem.Allocator): bool;`
