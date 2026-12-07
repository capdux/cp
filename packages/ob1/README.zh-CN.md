[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ob1

> 版本：`0.88.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Type-safe zero-based and one-based integer offset arithmetic (Meta/Metro ob1)

## 安装与导入

```bash
cap add ob1
```

```cp
import { add } from "ob1";
```

## 核心导出 API

- `export fn add(a: Number0, b: Number0): Number0;`
- `export fn add10(a: Number1, b: Number0): Number1;`
- `export fn sub(a: Number0, b: Number0): Number0;`
- `export fn sub11(a: Number1, b: Number1): Number0;`
- `export fn get0(x: Number0): i64;`
- `export fn get1(x: Number1): i64;`
- `export fn add1(x: i64): Number1;`
- `export fn sub1(x: Number1): Number0;`
- `export fn neg(x: Number0): Number0;`
- `export fn add0(x: i64): Number0;`
- `export fn inc(x: Number0): Number0;`
- `export fn inc1(x: Number1): Number1;`
