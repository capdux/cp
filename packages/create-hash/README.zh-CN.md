[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# create-hash

> 版本：`1.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Node crypto.createHash compatible factory supporting md5, sha1, sha224, sha256, sha384, sha512, rmd160 (port of crypto-browserify/createHash)

## 安装与导入

```bash
cap add create-hash
```

```cp
import { createHash } from "create-hash";
```

## 核心导出 API

- `export fn createHash(alg: &[]u8): !Hash;`
- `export fn md5(data: &[]u8): [16]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`create-hash@1.2.0`)，许可证：MIT
