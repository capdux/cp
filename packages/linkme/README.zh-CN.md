[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# linkme

> 版本：`0.3.38` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe cross-crate distributed slice registration (`DistributedSlice`) in pure CP (1:1 port of crates.io/linkme)

## 安装与导入

```bash
cap add linkme
```

```cp
import { DistributedSlice } from "linkme";
```

## 核心导出 API

- `export fn DistributedSlice(comptime T: type): type;`
- `export fn SliceIterator(comptime T: type): type;`
- `export fn StaticDistributedSlice(comptime T: type, comptime MAX_LEN: usize): type;`
- `export fn LinkedSectionView(comptime T: type): type;`
- `export fn sectionByteSpan(comptime T: type, count: usize): usize;`
- `export fn isValidSectionByteSize(comptime T: type, byte_len: usize): bool;`
- `export fn isValidSectionName(name: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`linkme@0.3.38`)，许可证：MIT OR Apache-2.0
