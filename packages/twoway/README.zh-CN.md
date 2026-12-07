[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# twoway

> 版本：`0.2.2` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast O(n) time / O(1) space Two-Way substring & byte-slice search (find_bytes, rfind_bytes, find_str, rfind_str, SIMD fast-path, BMH, StrSearcher) for CP

## 安装与导入

```bash
cap add twoway
```

```cp
import { find_bytes } from "twoway";
```

## 核心导出 API

- `export fn find_bytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn find_str(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfind_bytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfind_str(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn findBytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfindBytes(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn findStr(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn rfindStr(text: &[]u8, pattern: &[]u8): usize?;`
- `export fn containsBytes(text: &[]u8, pattern: &[]u8): bool;`
- `export fn containsStr(text: &[]u8, pattern: &[]u8): bool;`
- `export fn isPrefixOf(pattern: &[]u8, text: &[]u8): bool;`
- `export fn isSuffixOf(pattern: &[]u8, text: &[]u8): bool;`
- `export fn countMatches(text: &[]u8, pattern: &[]u8): usize;`
- `export fn findBytesPureTwoWay(text: &[]u8, pattern: &[]u8): usize?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`twoway@0.2.2`)，许可证：MIT/Apache-2.0
