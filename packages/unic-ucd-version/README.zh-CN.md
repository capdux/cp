[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unic-ucd-version

> 版本：`0.9.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UNIC — UCD — Version (Unicode Character Database version constant) — 1:1 port of crates.io/unic-ucd-version

## 安装与导入

```bash
cap add unic-ucd-version
```

```cp
import { unicodeVersion } from "unic-ucd-version";
```

## 核心导出 API

- `export fn unicodeVersion(): UnicodeVersion;`
- `export fn isAtLeast(major: u16, minor: u16, micro: u16): bool;`
- `export fn compareVersion(other: UnicodeVersion): Ordering;`
- `export fn isValidUnicodeVersion(ver: UnicodeVersion): bool;`
- `export fn matchesTuple(major: u16, minor: u16, micro: u16): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unic-ucd-version@0.9.0`)，许可证：MIT/Apache-2.0
