// Tests for if-chain (crates.io/if_chain@1.0.3)
const std = @import("std");
import {
    ChainOutcome,
    Chain,
    GuardChain,
    matchesAny,
    allGuards,
    ClauseKind,
    ChainClause,
    evalClauses,
} from "if-chain";

enum Robot {
    Nano,
    Biscuit1,
    Biscuit2,
}

fn isPositive(x: i32): bool {
    return x > 0;
}

fn doubleVal(x: i32): i32 {
    return x * 2;
}

fn halfIfEven(x: i32): i32? {
    if (@rem(x, 2) == 0) return @divTrunc(x, 2);
    return null;
}

fn onThenVal(x: i32): i32 {
    return x + 100;
}

fn onElseVal(): i32 {
    return -1;
}

fn main(): !void {
    // 1. Fluent Chain<i32>
    const c1 = Chain<i32>.some(20)
        .when(true)
        .filter(isPositive)
        .andThen(halfIfEven)
        .letMap(doubleVal);
    if (!c1.isMatched() || c1.unwrapOr(0) != 20) return error.Chain1Failed;
    if (c1.thenElse(i32, onThenVal, onElseVal) != 120) return error.ThenElseFailed;

    // 2. Short-circuiting fallback
    const c2 = Chain<i32>.some(21).andThen(halfIfEven).letMap(doubleVal);
    if (c2.isMatched() || c2.unwrapOr(99) != 99) return error.Chain2Failed;
    if (c2.thenElse(i32, onThenVal, onElseVal) != -1) return error.Chain2FallbackFailed;

    // 3. Multi-pattern matching (mirrors upstream Robot test)
    const biscuits: [2]Robot = [Robot.Biscuit1, Robot.Biscuit2];
    if (matchesAny(Robot, Robot.Nano, &biscuits)) return error.NanoShouldNotMatch;
    if (!matchesAny(Robot, Robot.Biscuit1, &biscuits)) return error.Biscuit1ShouldMatch;
    if (!matchesAny(Robot, Robot.Biscuit2, &biscuits)) return error.Biscuit2ShouldMatch;

    const rc = Chain<Robot>.some(Robot.Biscuit2).ifIn(&biscuits);
    if (!rc.isMatched()) return error.ChainIfInFailed;

    // 4. GuardChain with ifSome, letAssign, ifCond, ifAny
    let gc = GuardChain.begin();
    let y: i32 = 0;
    let z: i32 = 0;
    const maybe_x: i32? = 42;
    * = gc.ifSome(i32, maybe_x, &y)
        .ifCond(y > 7)
        .letAssign(i32, y + 8, &z)
        .ifCond(z == 50);
    if (!gc.passed() || y != 42 || z != 50) return error.GuardChainFailed;
    if (gc.thenValue(i32, z, -1) != 50) return error.GuardThenValueFailed;

    // GuardChain failure tracking
    let gc2 = GuardChain.begin();
    const none_x: i32? = null;
    let dummy: i32 = 0;
    * = gc2.ifCond(true).ifSome(i32, none_x, &dummy).ifCond(true);
    if (gc2.passed()) return error.GuardChain2ShouldFail;
    if ((gc2.failed_step ?? 0) != 2) return error.WrongFailedStep;

    // 5. Declarative clauses (including empty chain = Matched)
    const empty: [0]ChainClause = [];
    if (evalClauses(&empty) != ChainOutcome.Matched) return error.EmptyChainFailed;

    const clauses: [3]ChainClause = [
        ChainClause.ifLetSome(true),
        ChainClause.letBind(),
        ChainClause.ifCond(true),
    ];
    if (evalClauses(&clauses) != ChainOutcome.Matched) return error.ClausesFailed;

    const failing: [2]ChainClause = [
        ChainClause.ifLetSome(true),
        ChainClause.ifLetMulti(false),
    ];
    if (evalClauses(&failing) != ChainOutcome.Fallback) return error.FailingClausesFailed;

    const g_ok: [3]bool = [true, true, true];
    const g_bad: [3]bool = [true, false, true];
    if (!allGuards(&g_ok) || allGuards(&g_bad)) return error.AllGuardsFailed;
}
