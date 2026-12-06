[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dlv

> 版本：`1.1.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safely get a dot-notated path within a nested object, with ability to return a default if the full key path does not exist or the value is undefined (npm dlv 1:1 port in pure CP)

## 安装与导入

```bash
cap add dlv
```

```cp
import { dlvStrEq } from "dlv";
```

## 核心导出 API

- `export enum ValueKind`
- `export fn dlvStrEq(a: string, b: string): bool;`
- `export fn parseIndex(seg: string): usize?;`
- `export fn stepProperty(cur: Value, segment: string): Value;`
- `export fn dlv(obj: Value?, key: string, def: Value?): Value?;`
- `export fn dlvPath(obj: Value?, path: &[]string, def: Value?): Value?;`
- `export fn dlvString(obj: Value?, key: string, def: string): string;`
- `export fn dlvInt(obj: Value?, key: string, def: i64): i64;`
- `export fn dlvFloat(obj: Value?, key: string, def: f64): f64;`
- `export fn dlvBool(obj: Value?, key: string, def: bool): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`dlv@1.1.3`)，许可证：MIT
