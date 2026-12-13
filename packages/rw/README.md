[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rw

> Version: `1.3.3` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Now stdin and stdout are files (sync/callback file & stream reader/writer with dash support)

## Install & Import

```bash
cap add rw
```

```cp
import { encode } from "rw";
```

## Core Exported API

- `export enum Encoding`
- `export class Decoder`
- `export fn encode(alloc: std.mem.Allocator, data: &[]u8, opts: WriteOptions): []u8 ! RwError;`
- `export fn mapErrno(err_code: i32): RwError;`
- `export fn openFlagsForWrite(flag: &[]u8): std.c.O;`
- `export fn readFromFd(alloc: std.mem.Allocator, fd: i32, encoding: Encoding): []u8 ! RwError;`
- `export fn writeToFd(fd: i32, data: &[]u8): void ! RwError;`
- `export fn readFileSync(alloc: std.mem.Allocator, filename: &[]u8, opts: ReadOptions): []u8 ! RwError;`
- `export fn writeFileSync(filename: &[]u8, data: &[]u8, opts: WriteOptions): void ! RwError;`
- `export fn readFile(alloc: std.mem.Allocator, filename: &[]u8, opts: ReadOptions, cb: ReadCallback?);`
- `export fn writeFile(filename: &[]u8, data: &[]u8, opts: WriteOptions, cb: WriteCallback?);`
- `export fn resolveDashRead(path: &[]u8): &[]u8;`
- `export fn resolveDashWrite(path: &[]u8): &[]u8;`
- `export fn dashReadFileSync(alloc: std.mem.Allocator, path: &[]u8, opts: ReadOptions): []u8 ! RwError;`
- `export fn dashWriteFileSync(path: &[]u8, data: &[]u8, opts: WriteOptions): void ! RwError;`
- `export fn dashReadFile(alloc: std.mem.Allocator, path: &[]u8, opts: ReadOptions, cb: ReadCallback?);`
- `export fn dashWriteFile(path: &[]u8, data: &[]u8, opts: WriteOptions, cb: WriteCallback?);`
