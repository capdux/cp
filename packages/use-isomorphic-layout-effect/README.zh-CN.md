[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# use-isomorphic-layout-effect

> 版本：`1.2.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

useLayoutEffect that does not warn during server-side rendering (ported from npm/use-isomorphic-layout-effect@1.2.1)

## 安装与导入

```bash
cap add use-isomorphic-layout-effect
```

```cp
import { selectIsomorphicLayoutEffect } from "use-isomorphic-layout-effect";
```

## 核心导出 API

- `export class DomEnvironment`
- `export enum EffectKind`
- `export fn selectIsomorphicLayoutEffect(env: DomEnvironment): EffectKind;`
- `export fn runIsomorphicLayoutEffect(env: DomEnvironment, cb: &(usize) => bool, dep_hash: usize): EffectKind;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`use-isomorphic-layout-effect@1.2.1`)（https://github.com/Andarist/use-isomorphic-layout-effect），许可证：MIT
