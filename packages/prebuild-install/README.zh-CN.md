[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prebuild-install

> 版本：`7.1.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Prebuilt native binary URL resolver, cache manager, proxy config, and installer planner (npm/prebuild-install@7.1.3)

## 安装与导入

```bash
cap add prebuild-install
```

```cp
import { isUnsupportedElectron } from "prebuild-install";
```

## 核心导出 API

- `export fn isUnsupportedElectron(opts: &RcConfig): bool;`
- `export fn isNodeAddonPath(entry_name: &[]u8): bool;`
- `export fn planInstall(allocator: std.mem.Allocator, pkg: &PackageMeta, opts: &RcConfig, env: &EnvConfig): !InstallPlan;`
