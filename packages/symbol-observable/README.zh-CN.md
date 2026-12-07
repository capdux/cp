[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# symbol-observable

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Symbol.observable ponyfill and canonical observable symbol descriptor

## 安装与导入

```bash
cap add symbol-observable
```

```cp
import { resolveRoot } from "symbol-observable";
```

## 核心导出 API

- `export enum ObservableSymbolKind`
- `export fn resolveRoot(candidates: GlobalCandidates): (&mut RootEnv)?;`
- `export fn symbolObservablePonyfill(root: &mut RootEnv): ObservableSymbol;`
- `export fn symbolObservable(): ObservableSymbol;`
- `export fn isObservableKey(key: string): bool;`
