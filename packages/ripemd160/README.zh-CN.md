[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ripemd160

> 版本：`2.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming RIPEMD-160 cryptographic hash API compatible with npm ripemd160 / hash-base.

## 安装与导入

```bash
cap add ripemd160
```

```cp
import { parseInputEncoding } from "ripemd160";
```

## 核心导出 API

- `export enum InputEncoding`
- `export enum DigestEncoding`
- `export fn parseInputEncoding(name: string): InputEncoding ! RipemdError;`
- `export fn parseDigestEncoding(name: string): DigestEncoding ! RipemdError;`
- `export fn createHash(): RIPEMD160;`
- `export fn ripemd160(data: &[]u8): [DIGEST_LEN]u8;`
- `export fn ripemd160Hex(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn ripemd160Base64(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn verifyHex(data: &[]u8, expected_hex: string): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`ripemd160@2.0.3`)，许可证：MIT
