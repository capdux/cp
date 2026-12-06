[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# kstring

> 版本：`2.0.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Key String: optimized for map keys (KString, KStringCow, KStringRef, StackString, backend) — 1:1 port of crates.io/kstring

## 安装与导入

```bash
cap add kstring
```

```cp
import { kstringRefToOwned } from "kstring";
```

## 核心导出 API

- `export fn kstringRefToOwned(r: KStringRef): KString;`
- `export fn kstringToCow(ks: KString): KStringCow;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`kstring@2.0.5`)，许可证：MIT OR Apache-2.0
