[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# iovec

> Version: `0.1.4` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Portable scatter/gather vectored I/O byte slice wrapper (POSIX iovec / Windows WSABUF / WASM) — 1:1 port of crates.io/iovec

## Install & Import

```bash
cap add iovec
```

```cp
import { iovecsAsOsSlice } from "iovec";
```

## Core Exported API

- `export class IoVec`
- `export class IoVecMut`
- `export fn iovecsAsOsSlice(iov: &[]IoVec): &[]PosixIoVecConst;`
- `export fn iovecsAsOsSliceMut(iov: []IoVecMut): []PosixIoVec;`
- `export fn totalBytes(iovs: &[]IoVec): usize;`
- `export fn gatherInto(iovs: &[]IoVec, dst: []u8): usize;`
- `export fn scatterFrom(src: &[]u8, iovs: []IoVecMut): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`iovec@0.1.4`) (https://github.com/carllerche/iovec), License: MIT/Apache-2.0
