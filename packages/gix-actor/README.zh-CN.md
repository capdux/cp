[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-actor

> 版本：`0.45.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A way to identify git actors (Identity, IdentityRef, Signature, SignatureRef, decode) — 1:1 port of crates.io/gix-actor

## 安装与导入

```bash
cap add gix-actor
```

```cp
import { validatedToken } from "gix-actor";
```

## 核心导出 API

- `export enum ActorErrorKind`
- `export fn validatedToken(token: &[]u8): TokenResult;`
- `export fn isTimeByte(b: u8): bool;`
- `export fn decodeIdentity(input: &mut &[]u8): IdentityRefResult;`
- `export fn decode(input: &mut &[]u8): SignatureRefResult;`
- `export fn appendBytes(dst: &mut []u8, src: &[]u8);`
- `export fn trimAsciiWhitespace(s: &[]u8): &[]u8;`
- `export fn isAsciiWhitespace(b: u8): bool;`
- `export fn cmpBytes(a: &[]u8, b: &[]u8): i32;`
- `export fn parseSignedI64Strict(s: &[]u8): i64?;`
- `export fn parseRawTime(raw: &[]u8): TimeResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-actor@0.45.0`)，许可证：MIT OR Apache-2.0
