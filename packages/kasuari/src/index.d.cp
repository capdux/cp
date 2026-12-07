// Type definitions for CP

import { Variable } from "./variable.cp";
import { Term } from "./term.cp";
import { Expression } from "./expression.cp";
import { RelationalOperator, WeightedRelation } from "./relations.cp";
import { Strength } from "./strength.cp";
import { Constraint, PartialConstraint } from "./constraint.cp";
export fn variable(): Variable;
export fn term(v: Variable, coeff: f64): Term;
export fn constantExpr(c: f64): Expression;
export fn varExpr(v: Variable): !Expression;
export fn eqConst(v: Variable, c: f64, s: Strength): !Constraint;
export fn leConst(v: Variable, c: f64, s: Strength): !Constraint;
export fn geConst(v: Variable, c: f64, s: Strength): !Constraint;
export fn eqVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;
export fn leVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;
export fn geVar(lhs: Variable, rhs: Variable, offset: f64, s: Strength): !Constraint;
export fn partial(ex: Expression, rel: WeightedRelation): PartialConstraint;
