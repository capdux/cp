[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# page-size

> 版本：`0.6.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CP 官方生态包 page-size

## 安装与导入

```bash
cap add page-size
```

```cp
import { get } from "page-size";
```

## 核心导出 API

- `export fn get(): usize;`
- `export fn get_granularity(): usize;`
- `export fn getGranularity(): usize;`
- `export fn resetCache();`
- `export fn isPageAligned(addr: usize): bool;`
- `export fn alignUp(size: usize): usize;`
- `export fn alignDown(size: usize): usize;`
- `export fn pageCount(size: usize): usize;`
- `export fn get_helper(): usize;`
- `export fn get_granularity_helper(): usize;`
- `export fn detect_page_size(): usize;`
- `export fn detect_granularity(): usize;`
- `export fn is_unix(): bool;`
- `export fn is_wasm(): bool;`
- `export fn is_windows(): bool;`
- `export fn unix_get(): usize;`
- `export fn wasm_get(): usize;`
- `export fn wasm_get_granularity(): usize;`
- `export fn windows_get(): usize;`
- `export fn windows_get_granularity(): usize;`
- `export fn stub_get(): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`page_size@0.6.0`)，许可证：MIT/Apache-2.0
