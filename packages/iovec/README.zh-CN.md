[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# iovec

> 版本：`0.1.4` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Portable scatter/gather vectored I/O byte slice wrapper (POSIX iovec / Windows WSABUF / WASM) — 1:1 port of crates.io/iovec

## 安装与导入

```bash
cap add iovec
```

```cp
import { iovecsAsOsSlice } from "iovec";
```

## 核心导出 API

- `export fn iovecsAsOsSlice(iov: &[]IoVec): &[]PosixIoVecConst;`
- `export fn iovecsAsOsSliceMut(iov: []IoVecMut): []PosixIoVec;`
- `export fn totalBytes(iovs: &[]IoVec): usize;`
- `export fn gatherInto(iovs: &[]IoVec, dst: []u8): usize;`
- `export fn scatterFrom(src: &[]u8, iovs: []IoVecMut): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`iovec@0.1.4`)，许可证：MIT/Apache-2.0
