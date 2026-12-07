# multibase@0.9.3 (Agent Quickref)

> IPFS/IPLD self-describing multibase encoder and decoder (Base2/8/10/16/32/36/45/58/64/Identity) for CP | License: MIT
> Import: `import { ... } from "multibase";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Base`

## Functions
- `export fn encode(alloc: std.mem.Allocator, base: Base, input: &[]u8): []u8 ! MultibaseError;`
- `export fn decode(alloc: std.mem.Allocator, input: &[]u8): Decoded ! MultibaseError;`
- `export fn encodeHexAlloc(alloc: std.mem.Allocator, input: &[]u8, upper: bool): []u8 ! MultibaseError;`
- `export fn decodeHexAlloc(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;`
- `export fn encodeBs58Alloc(alloc: std.mem.Allocator, input: &[]u8, alpha: Base58Alphabet): []u8 ! MultibaseError;`
- `export fn decodeBs58Alloc(alloc: std.mem.Allocator, input: &[]u8, alpha: Base58Alphabet): []u8 ! MultibaseError;`
- `export fn encodeBits(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, bits: u5, pad: bool): []u8 ! MultibaseError;`
- `export fn buildLookup(alphabet: &[]u8, case_insensitive: bool): [256]u8;`
- `export fn decodeBits(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, bits: u5, require_pad: bool, case_insensitive: bool): []u8 ! MultibaseError;`
- `export fn encodeBaseX(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8): []u8 ! MultibaseError;`
- `export fn decodeBaseX(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, case_insensitive: bool): []u8 ! MultibaseError;`
- `export fn encodeBase45(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;`
- `export fn base45Val(ch: u8): u8;`
- `export fn decodeBase45(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;`
- `export fn encodeBase256Emoji(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;`
- `export fn decodeBase256Emoji(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;`
