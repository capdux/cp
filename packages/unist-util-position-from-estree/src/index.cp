// Source: npm/unist-util-position-from-estree@2.0.0 (https://github.com/syntax-tree/unist-util-position-from-estree, MIT) | Upstream LOC: 78 -> CP LOC: 87 (111.5%)

pub struct UnistPoint {
    line: usize,
    column: usize,
    offset: usize? = null,
}

pub struct UnistPosition {
    start: UnistPoint,
    end: UnistPoint,
}

pub struct RangeLike {
    start: i64? = null,
    end: i64? = null,
}

pub struct PointLike {
    line: i64? = null,
    column: i64? = null,
}

pub struct LocLike {
    start: PointLike? = null,
    end: PointLike? = null,
}

pub struct NodeLike {
    loc: LocLike? = null,
    range: RangeLike? = null,
    start: i64? = null,
    end: i64? = null,
}

fn numberOrUndefined(value: i64?): usize? {
    if (v := value) {
        if (v > -1) {
            return @intCast(v);
        }
    }
    return null;
}

fn truthyOrFallback(primary: i64?, fallback: i64?): i64? {
    if (p := primary) {
        if (p != 0) {
            return p;
        }
    }
    return fallback;
}

fn pointOrUndefined(estree_point: PointLike?, estree_offset: i64?): UnistPoint? {
    if (pt := estree_point) {
        const line_opt = numberOrUndefined(pt.line);
        const col_opt = numberOrUndefined(pt.column);
        if (line := line_opt) {
            if (line > 0) {
                if (column := col_opt) {
                    return UnistPoint{
                        line: line,
                        column: column + 1,
                        offset: numberOrUndefined(estree_offset),
                    };
                }
            }
        }
    }
    return null;
}

/// Turn an estree `node` into a unist `position`.
pub fn positionFromEstree(node: NodeLike?): UnistPosition? {
    const node_like = node ?? NodeLike{};
    const loc = node_like.loc ?? LocLike{};
    const range = node_like.range ?? RangeLike{};
    const start = pointOrUndefined(loc.start, truthyOrFallback(range.start, node_like.start));
    const end = pointOrUndefined(loc.end, truthyOrFallback(range.end, node_like.end));

    if (s := start) {
        if (e := end) {
            return UnistPosition{ start: s, end: e };
        }
    }
    return null;
}
