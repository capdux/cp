# cluster-key-slot@1.1.2 (Agent Quickref)

> Calculate Redis Cluster hash slot using CRC16-XMODEM with {hashtag} extraction and multi-key validation (npm cluster-key-slot 1:1 port in pure CP) | License: Apache-2.0
> Import: `import { ... } from "cluster-key-slot";` | Full types: `src/index.d.cp`

## Functions
- `export fn crc16(bytes: &[]u8): u16;`
- `export fn toUTF8Array(allocator: std.mem.Allocator, units: &[]u16): ![]u8;`
- `export fn extractHashTag(key: &[]u8): &[]u8;`
- `export fn generate(key: &[]u8): u16;`
- `export fn calculate(key: &[]u8): u16;`
- `export fn generateMulti(keys: &[]&[]u8): i32;`
