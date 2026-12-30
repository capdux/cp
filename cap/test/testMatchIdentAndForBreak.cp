struct FilterCtx {
    only_indices: ([]const u32)?,
}

fn countMatchingIndices(limit: usize, ctx: FilterCtx): usize {
    let matched_count: usize = 0;
    let i: usize = 0;
    while (i < limit) {
        defer i += 1;
        if (allowed := ctx.only_indices) {
            let match = false;
            for (idx of allowed) {
                if (idx == i) {
                    match = true;
                    break;
                }
            }
            if (!match) continue;
        }
        matched_count += 1;
    }
    return matched_count;
}

fn classifyWithRealMatch(v: u32, opt: u32?): u32 {
    let base: u32 = match (v) {
        0 => 100,
        1 => 200,
        else => 300,
    };
    let bonus: u32 = match v {
        0 => 1,
        else => 2,
    };
    if (match := opt) {
        return base + bonus + match;
    }
    return base + bonus;
}

fn checkContextualKeywords(opt: u32?): u32 {
    let from: u32 = 3;
    let ref: u32 = 4;
    let async: bool = false;
    let switch: bool = false;
    let match: u32 = 0;
    if (!async) {
        switch = true;
    }
    if (switch) {
        match = from + ref;
    }
    if (v := opt) {
        match += v;
    }
    return match;
}

fn main() {
    const indices: [3]u32 = [1, 3, 5];
    const ctx_some = FilterCtx { only_indices: &indices };
    const ctx_none = FilterCtx { only_indices: null };

    const c1 = countMatchingIndices(7, ctx_some);
    if (c1 != 3) {
        @panic("expected countMatchingIndices(7, [1,3,5]) == 3");
    }

    const c2 = countMatchingIndices(7, ctx_none);
    if (c2 != 7) {
        @panic("expected countMatchingIndices(7, null) == 7");
    }

    const m1 = classifyWithRealMatch(0, 5);
    if (m1 != 106) {
        @panic("expected classifyWithRealMatch(0, 5) == 106");
    }

    const m2 = classifyWithRealMatch(2, null);
    if (m2 != 302) {
        @panic("expected classifyWithRealMatch(2, null) == 302");
    }

    const k1 = checkContextualKeywords(10);
    if (k1 != 17) {
        @panic("expected checkContextualKeywords(10) == 17");
    }

    @print("testMatchIdentAndForBreak passed!");
}
