# netmask@2.1.2 (Agent Quickref)

> Parse and lookup IP network blocks | License: MIT
> Import: `import { ... } from "netmask";` | Full types: `src/index.d.cp`

## Functions
- `export fn long2ip(allocator: std.mem.Allocator, longVal: u32): ![]u8;`
- `export fn parseNum(s: &[]u8): !ParsedNum;`
- `export fn ip2long(ip: &[]u8): !u32;`
- `export fn parseHexGroup(g: &[]u8): !u16;`
- `export fn parseIPv6Pure(ip: &[]u8): !u128;`
- `export fn ip6bigint(ipInput: &[]u8): !u128;`
- `export fn bigint2ip6(allocator: std.mem.Allocator, nInput: u128): ![]u8;`
- `export fn countDots(s: &[]u8): usize;`
- `export fn ipv4MaskFromBits(bits: u32): u32;`
- `export fn ipv6MaskFromBits(bits: u32): u128;`
