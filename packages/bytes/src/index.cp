// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes — Unified 1:1 Parity Port of crates.io `bytes` v1.11.1 + Zero-Heap Byte Size Utilities
//
// Provides abstractions for working with bytes:
// - `Buf` & `BufMut` traits with full BE/LE/NE primitive readers & writers
// - `Bytes` (zero-copy immutable byte buffer with vtable/storage modes)
// - `BytesMut` (mutable byte buffer implementing `Buf` & `BufMut`, 100% backward-compatible)
// - `UninitSlice` (safe write-only uninitialized slice with 6 range-indexing operations)
// - `ChainBuf`, `ChainBufMut`, `TakeBuf`, `LimitBufMut`, `IntoIter`, `Reader`, `Writer`
// - `SliceBuf`, `CursorBuf`, `VecDequeBuf`, `DerefBuf`, `SliceBufMut`, `VecBufMut`, `DerefBufMut`
// - `BytesReader`, `TryGetError`, `IoSlice`, `BytesRef`, `DebugFmt`/`LowerHexFmt`/`UpperHexFmt`
// - `@cfg(FEATURE_SERDE)` `BytesVisitor`, `BytesMutVisitor`, `SerdeSerializeBytes`
// - Backward-compatible IEC/SI byte size parser & formatter (`parse`, `parseBytes`, `formatBytes`, etc.)

export * from "./size.cp";
export * from "./error.cp";
export * from "./uninit_slice.cp";
export * from "./buf.cp";
export * from "./buf_impls.cp";
export * from "./buf_mut.cp";
export * from "./bytes.cp";
export * from "./bytes_mut.cp";
export * from "./adapters.cp";
export * from "./fmt_serde.cp";
