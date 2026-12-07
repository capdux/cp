# iovec@0.1.4 (Agent Quickref)

> Portable scatter/gather vectored I/O byte slice wrapper (POSIX iovec / Windows WSABUF / WASM) — 1:1 port of crates.io/iovec | License: MIT/Apache-2.0
> Import: `import { ... } from "iovec";` | Full types: `src/index.d.cp`

## Functions
- `export fn iovecsAsOsSlice(iov: &[]IoVec): &[]PosixIoVecConst;`
- `export fn iovecsAsOsSliceMut(iov: []IoVecMut): []PosixIoVec;`
- `export fn totalBytes(iovs: &[]IoVec): usize;`
- `export fn gatherInto(iovs: &[]IoVec, dst: []u8): usize;`
- `export fn scatterFrom(src: &[]u8, iovs: []IoVecMut): usize;`
