// @agent/telemetry/rollup — Lightweight zero-allocation TraceRollup summary struct
// and streaming TraceRollupBuilder helper.
// Ported losslessly from `lib/agent/tracer.cp`.

/// Aggregate telemetry rollup across all spans in a trace.
pub struct TraceRollup {
    pub total_spans: usize = 0;
    pub error_spans: usize = 0;
    pub llm_calls: usize = 0;
    pub tool_calls: usize = 0;
    pub total_prompt_tokens: u64 = 0;
    pub total_completion_tokens: u64 = 0;
    pub total_cost_micro_usd: u64 = 0;
    pub total_duration_ms: i64 = 0;

    /// Returns the combined prompt + completion token count across all spans.
    pub fn totalTokens(): u64 {
        return _.total_prompt_tokens + _.total_completion_tokens;
    }
}

/// Zero-allocation streaming builder for computing a `TraceRollup` across spans
/// with monotonic duration clamping (`end_ms >= start_ms`) and wall-clock span envelope.
pub struct TraceRollupBuilder {
    pub total_spans: usize = 0;
    pub error_spans: usize = 0;
    pub llm_calls: usize = 0;
    pub tool_calls: usize = 0;
    pub total_prompt_tokens: u64 = 0;
    pub total_completion_tokens: u64 = 0;
    pub total_cost_micro_usd: u64 = 0;
    pub has_spans: bool = false;
    pub min_start_ms: i64 = 0;
    pub max_end_ms: i64 = 0;

    pub static fn init(): TraceRollupBuilder {
        return TraceRollupBuilder {};
    }

    pub fn reset(*_) {
        _.total_spans = 0;
        _.error_spans = 0;
        _.llm_calls = 0;
        _.tool_calls = 0;
        _.total_prompt_tokens = 0;
        _.total_completion_tokens = 0;
        _.total_cost_micro_usd = 0;
        _.has_spans = false;
        _.min_start_ms = 0;
        _.max_end_ms = 0;
    }

    /// Accumulates one span's telemetry metrics into the rollup.
    /// Clamps `end_ms` to `>= start_ms` for monotonic duration safety.
    pub fn addSpan(
        *_,
        is_error: bool,
        is_llm: bool,
        is_tool: bool,
        prompt_tokens: u64,
        completion_tokens: u64,
        cost_micro_usd: u64,
        start_ms: i64,
        end_ms: i64,
    ) {
        const eff_end: i64 = if (end_ms < start_ms) start_ms else end_ms;

        _.total_spans += 1;
        if (is_error) {
            _.error_spans += 1;
        }
        if (is_llm) {
            _.llm_calls += 1;
        }
        if (is_tool) {
            _.tool_calls += 1;
        }
        _.total_prompt_tokens += prompt_tokens;
        _.total_completion_tokens += completion_tokens;
        _.total_cost_micro_usd += cost_micro_usd;

        if (!_.has_spans) {
            _.has_spans = true;
            _.min_start_ms = start_ms;
            _.max_end_ms = eff_end;
        } else {
            if (start_ms < _.min_start_ms) {
                _.min_start_ms = start_ms;
            }
            if (eff_end > _.max_end_ms) {
                _.max_end_ms = eff_end;
            }
        }
    }

    /// Finalizes and returns the immutable `TraceRollup` snapshot.
    pub fn build(): TraceRollup {
        if (!_.has_spans || _.total_spans == 0) {
            return TraceRollup {};
        }
        const total_dur: i64 = if (_.max_end_ms > _.min_start_ms) {
            _.max_end_ms - _.min_start_ms
        } else {
            0
        };
        return TraceRollup {
            total_spans: _.total_spans,
            error_spans: _.error_spans,
            llm_calls: _.llm_calls,
            tool_calls: _.tool_calls,
            total_prompt_tokens: _.total_prompt_tokens,
            total_completion_tokens: _.total_completion_tokens,
            total_cost_micro_usd: _.total_cost_micro_usd,
            total_duration_ms: total_dur,
        };
    }
}
