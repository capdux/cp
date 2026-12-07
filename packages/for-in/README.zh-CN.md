[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# for-in

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Iterate over the own enumerable properties of an object with early-stop callback

## 安装与导入

```bash
cap add for-in
```

```cp
import { forIn } from "for-in";
```

## 核心导出 API

- `export fn forIn(obj: JsonValue, cb: ForInCallback, ctx: CtxPtr): usize;`
