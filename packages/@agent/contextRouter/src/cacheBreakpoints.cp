// Origin: Losslessly merged from lib/agent/cachePlan.cp | 2026-12-18
// Zero-heap-allocation multi-turn LLM Prompt-Cache breakpoint planner and prefix stability analyzer
// modeled after Anthropic / OpenAI Prefix Caching economics (write overhead vs multi-turn read savings).

pub enum PromptBlockKind {
    SystemPrompt,
    ToolDefs,
    FewShot,
    DocContext,
    HistoryTurn,
    CurrentUser,
}

pub struct PromptBlockDesc {
    pub index: u16 = 0;
    pub kind: PromptBlockKind = PromptBlockKind.SystemPrompt;
    pub tokens: u32 = 0;
    pub content_hash: u64 = 0;
    pub volatile_flag: bool = false;
}

pub struct CachePlanConfig {
    pub max_breakpoints: u8 = 4;
    pub min_cacheable_tokens: u32 = 1024;
    pub expected_future_turns: u32 = 3;
    pub write_overhead_pct: u32 = 25;
    pub read_discount_pct: u32 = 90;
}

pub struct CachePlanResult {
    pub breakpoint_count: usize = 0;
    pub cached_prefix_tokens: u32 = 0;
    pub estimated_net_savings_tokens: i64 = 0;
    pub worth_caching: bool = false;
}

pub fn planPromptCacheBreakpoints(
    blocks: []const PromptBlockDesc,
    cfg: CachePlanConfig,
    out_breakpoint_indices: *[]u16,
): CachePlanResult? {
    if (cfg.max_breakpoints == 0) return null;
    if (cfg.read_discount_pct > 100) return null;

    if (blocks.len == 0) {
        return CachePlanResult{
            breakpoint_count: 0,
            cached_prefix_tokens: 0,
            estimated_net_savings_tokens: 0,
            worth_caching: false,
        };
    }

    let stable_end: usize = 0;
    let stable_tokens_u64: u64 = 0;
    while (stable_end < blocks.len) : (stable_end += 1) {
        const blk = blocks[stable_end];
        if (blk.volatile_flag || blk.kind == PromptBlockKind.CurrentUser) {
            break;
        }
        stable_tokens_u64 += u64(blk.tokens);
    }

    const stable_tokens: u32 = if (stable_tokens_u64 > 0xFFFFFFFF) 0xFFFFFFFF else u32(stable_tokens_u64);

    if (stable_end == 0 || stable_tokens < cfg.min_cacheable_tokens) {
        return CachePlanResult{
            breakpoint_count: 0,
            cached_prefix_tokens: 0,
            estimated_net_savings_tokens: 0,
            worth_caching: false,
        };
    }

    const write_extra_u: u64 = (stable_tokens * u64(cfg.write_overhead_pct)) / 100;
    const read_savings_u: u64 = (stable_tokens * u64(cfg.read_discount_pct) * u64(cfg.expected_future_turns)) / 100;
    const net_savings: i64 = i64(read_savings_u) - i64(write_extra_u);

    if (net_savings <= 0) {
        return CachePlanResult{
            breakpoint_count: 0,
            cached_prefix_tokens: 0,
            estimated_net_savings_tokens: net_savings,
            worth_caching: false,
        };
    }

    const cfg_cap: usize = usize(cfg.max_breakpoints);
    const cap: usize = if (cfg_cap < out_breakpoint_indices.len) cfg_cap else out_breakpoint_indices.len;

    if (cap == 0) {
        return CachePlanResult{
            breakpoint_count: 0,
            cached_prefix_tokens: 0,
            estimated_net_savings_tokens: net_savings,
            worth_caching: false,
        };
    }

    let bp_count: usize = 0;
    let cum_tokens: u64 = 0;
    let since_last_bp: u64 = 0;

    let i: usize = 0;
    while (i + 1 < stable_end) : (i += 1) {
        cum_tokens += u64(blocks[i].tokens);
        since_last_bp += u64(blocks[i].tokens);

        if (bp_count + 1 < cap && cum_tokens >= u64(cfg.min_cacheable_tokens)) {
            const kind_boundary = blocks[i].kind != blocks[i + 1].kind;
            const stride_boundary = since_last_bp >= u64(cfg.min_cacheable_tokens);
            if (kind_boundary || stride_boundary) {
                out_breakpoint_indices[bp_count] = blocks[i].index;
                bp_count += 1;
                since_last_bp = 0;
            }
        }
    }

    out_breakpoint_indices[bp_count] = blocks[stable_end - 1].index;
    bp_count += 1;

    return CachePlanResult{
        breakpoint_count: bp_count,
        cached_prefix_tokens: stable_tokens,
        estimated_net_savings_tokens: net_savings,
        worth_caching: true,
    };
}

pub fn computePrefixMatchTokens(
    prev_blocks: []const PromptBlockDesc,
    curr_blocks: []const PromptBlockDesc,
): u32 {
    const limit: usize = if (prev_blocks.len < curr_blocks.len) prev_blocks.len else curr_blocks.len;
    let matched: u64 = 0;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const p = prev_blocks[i];
        const c = curr_blocks[i];
        if (p.content_hash != c.content_hash || p.kind != c.kind || p.tokens != c.tokens) {
            break;
        }
        matched += u64(c.tokens);
    }
    if (matched > 0xFFFFFFFF) return 0xFFFFFFFF;
    return u32(matched);
}
