[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# kasuari

> 版本：`0.4.13` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cassowary incremental linear constraint solving algorithm in pure CP (crates.io/kasuari 1:1 port)

## 安装与导入

```bash
cap add kasuari
```

```cp
import { variable } from "kasuari";
```

## 核心导出 API

- `export fn variable(): Variable;`
- `export fn term(v: Variable, coeff: f64): Term;`
- `export fn constantExpr(c: f64): Expression;`
- `export fn varExpr(v: Variable): !Expression;`
- `export fn eqConst(v: Variable, c: f64, s: Strength): !Constraint;`
- `export fn leConst(v: Variable, c: f64, s: Strength): !Constraint;`
- `export fn geConst(v: Variable, c: f64, s: Strength): !Constraint;`
- `export fn eqVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;`
- `export fn leVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;`
- `export fn geVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;`
- `export fn partial(ex: Expression, rel: WeightedRelation): PartialConstraint;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`kasuari@0.4.13`)，许可证：MIT OR Apache-2.0
