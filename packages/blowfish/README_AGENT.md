# blowfish@0.10.0 (Agent Quickref)

> Blowfish block cipher (big-endian, little-endian, and bcrypt salted key expansion) | License: MIT OR Apache-2.0
> Import: `import { ... } from "blowfish";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ByteOrder`

## Functions
- `export fn nextU32Wrap(buf: &[]u8, offset: &mut usize): u32;`
- `export fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32;`
- `export fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8;`
