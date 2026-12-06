[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# bcrypt-pbkdf

> 版本：`1.0.2` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Port of the OpenBSD bcrypt_pbkdf function to pure CP (npm bcrypt-pbkdf 1:1 port)

## 安装与导入

```bash
cap add bcrypt-pbkdf
```

```cp
import { blowfishF } from "bcrypt-pbkdf";
```

## 核心导出 API

- `export fn blowfishF(s_box: &[4][256]u32, val: u32): u32;`
- `export fn stream2word(data: &[]u8, j_ptr: &mut usize): u32;`
- `export fn hash(sha2pass: &[]u8, sha2salt: &[]u8, out: []u8);`
- `export fn sha512Hash(input: &[]u8, out: &mut [64]u8);`
- `export fn pbkdf(allocator: std.mem.Allocator, pass: &[]u8, salt: &[]u8, key: []u8, rounds: u32): i32;`
