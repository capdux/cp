# bcrypt-pbkdf@1.0.2 (Agent Quickref)

> Port of the OpenBSD bcrypt_pbkdf function to pure CP (npm bcrypt-pbkdf 1:1 port) | License: BSD-3-Clause
> Import: `import { ... } from "bcrypt-pbkdf";` | Full types: `src/index.d.cp`

## Functions
- `export fn blowfishF(s_box: &[4][256]u32, val: u32): u32;`
- `export fn stream2word(data: &[]u8, j_ptr: &mut usize): u32;`
- `export fn hash(sha2pass: &[]u8, sha2salt: &[]u8, out: []u8);`
- `export fn sha512Hash(input: &[]u8, out: &mut [64]u8);`
- `export fn pbkdf(allocator: std.mem.Allocator, pass: &[]u8, salt: &[]u8, key: []u8, rounds: u32): i32;`
