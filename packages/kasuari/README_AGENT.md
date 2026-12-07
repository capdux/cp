# kasuari@0.4.13 (Agent Quickref)

> Cassowary incremental linear constraint solving algorithm in pure CP (crates.io/kasuari 1:1 port) | License: MIT OR Apache-2.0
> Import: `import { ... } from "kasuari";` | Full types: `src/index.d.cp`

## Functions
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
