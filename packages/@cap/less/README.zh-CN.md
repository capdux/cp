[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/less

> 版本：`0.13.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Less 4.x native Rust compiler (undercoat) C-ABI bindings & cap:task plugin for CP (zero Node.js)

## 安装与导入

```bash
cap add @cap/less
```

```cp
import { version } from "@cap/less";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LessOutput;`
- `export fn lessVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lessPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`undercoat@0.13.0`)，许可证：MIT
