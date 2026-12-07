[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nkeys

> 版本：`0.6.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

NATS NKey Ed25519 signing and X25519 Curve keypair library with Base32 + CRC16-XMODEM encoding

## 安装与导入

```bash
cap add nkeys
```

```cp
import { isWeakEd25519PublicKey } from "nkeys";
```

## 核心导出 API

- `export fn isWeakEd25519PublicKey(pk_bytes: [32]u8): bool;`
