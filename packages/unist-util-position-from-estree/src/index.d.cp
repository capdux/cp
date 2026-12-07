// Type definitions for CP

export class UnistPoint {
    line: usize,
    column: usize,
    offset: usize?,
}

export class UnistPosition {
    start: UnistPoint,
    end: UnistPoint,
}

export class RangeLike {
    start: i64?,
    end: i64?,
}

export class PointLike {
    line: i64?,
    column: i64?,
}

export class LocLike {
    start: PointLike?,
    end: PointLike?,
}

export class NodeLike {
    loc: LocLike?,
    range: RangeLike?,
    start: i64?,
    end: i64?,
}

export fn numberOrUndefined(value: i64?): usize?;
export fn truthyOrFallback(primary: i64?, fallback: i64?): i64?;
export fn pointOrUndefined(estree_point: PointLike?, estree_offset: i64?): UnistPoint?;
export fn positionFromEstree(node: NodeLike?): UnistPosition?;
