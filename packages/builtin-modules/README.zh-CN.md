[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# builtin-modules

> 版本：`5.5.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

List of the Node.js builtin modules (1:1 port of sindresorhus/builtin-modules@5.5.0)

## 安装与导入

```bash
cap add builtin-modules
```

```cp
import { builtinModules } from "builtin-modules";
```

## 核心导出 API

- `export fn builtinModules(): &[]&[]u8;`
- `export fn isBuiltin(name: &[]u8): bool;`
- `export fn isNodePrefixOnly(name: &[]u8): bool;`
