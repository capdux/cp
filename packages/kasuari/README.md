[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# kasuari

> Version: `0.4.13` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cassowary incremental linear constraint solving algorithm in pure CP (crates.io/kasuari 1:1 port)

## Install & Import

```bash
cap add kasuari
```

```cp
import { variable } from "kasuari";
```

## Core Exported API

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
## Upstream Source & License

- **Upstream**: `crates.io` (`kasuari@0.4.13`) (https://github.com/ratatui/kasuari), License: MIT OR Apache-2.0
