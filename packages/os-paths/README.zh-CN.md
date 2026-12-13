[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# os-paths

> 版本：`7.4.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cross-platform OS standard directory paths (home and temp)

## 安装与导入

```bash
cap add os-paths
```

```cp
import { home } from "os-paths";
```

## 核心导出 API

- `export enum Platform`
- `export class EnvEntry`
- `export class OsPaths`
- `export fn home(alloc: std.mem.Allocator): !([]u8)?;`
- `export fn temp(alloc: std.mem.Allocator): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`os-paths@7.4.0`)（https://github.com/rivy/js.os-paths），许可证：MIT
