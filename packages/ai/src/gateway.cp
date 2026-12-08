// AI Gateway Client, Model Pricing Catalog, Cost Estimator & Budget Enforcement
// (1:1 port of @ai-sdk/gateway exports re-exported from ai@7.1.1 src/index.ts).

import { strEq } from "cap:ascii";
import { LanguageModelV2, LanguageModelUsage } from "./types.cp";
import { ProviderRegistry, parseRegistryModelId } from "./registry.cp";
import { HeaderPair, eqlIgnoreCase } from "./util.cp";
const std = @import("std");

pub struct ModelPricing {
    model_id: string,
    provider: string,
    input_usd_per_million: f64,
    output_usd_per_million: f64,
    cached_input_usd_per_million: f64 = 0.0,
    context_window_tokens: u64 = 128000,
}

pub const MODEL_PRICING_CATALOG: []const ModelPricing = &.{
    ModelPricing{ model_id: "gpt-4o", provider: "openai", input_usd_per_million: 2.50, output_usd_per_million: 10.00, cached_input_usd_per_million: 1.25, context_window_tokens: 128000 },
    ModelPricing{ model_id: "gpt-4o-mini", provider: "openai", input_usd_per_million: 0.15, output_usd_per_million: 0.60, cached_input_usd_per_million: 0.075, context_window_tokens: 128000 },
    ModelPricing{ model_id: "o3-mini", provider: "openai", input_usd_per_million: 1.10, output_usd_per_million: 4.40, cached_input_usd_per_million: 0.55, context_window_tokens: 200000 },
    ModelPricing{ model_id: "claude-3-7-sonnet", provider: "anthropic", input_usd_per_million: 3.00, output_usd_per_million: 15.00, cached_input_usd_per_million: 0.30, context_window_tokens: 200000 },
    ModelPricing{ model_id: "claude-3-5-haiku", provider: "anthropic", input_usd_per_million: 0.80, output_usd_per_million: 4.00, cached_input_usd_per_million: 0.08, context_window_tokens: 200000 },
    ModelPricing{ model_id: "gemini-2.5-pro", provider: "google", input_usd_per_million: 1.25, output_usd_per_million: 10.00, cached_input_usd_per_million: 0.31, context_window_tokens: 1000000 },
    ModelPricing{ model_id: "gemini-2.5-flash", provider: "google", input_usd_per_million: 0.15, output_usd_per_million: 0.60, cached_input_usd_per_million: 0.0375, context_window_tokens: 1000000 },
    ModelPricing{ model_id: "deepseek-chat", provider: "deepseek", input_usd_per_million: 0.27, output_usd_per_million: 1.10, cached_input_usd_per_million: 0.07, context_window_tokens: 64000 },
    ModelPricing{ model_id: "deepseek-reasoner", provider: "deepseek", input_usd_per_million: 0.55, output_usd_per_million: 2.19, cached_input_usd_per_million: 0.14, context_window_tokens: 64000 },
    ModelPricing{ model_id: "mistral-large-latest", provider: "mistral", input_usd_per_million: 2.00, output_usd_per_million: 6.00, cached_input_usd_per_million: 2.00, context_window_tokens: 128000 },
    ModelPricing{ model_id: "llama-3.3-70b-instruct", provider: "meta", input_usd_per_million: 0.59, output_usd_per_million: 0.79, cached_input_usd_per_million: 0.59, context_window_tokens: 128000 },
};

pub fn lookupModelPricing(model_id: string): ModelPricing? {
    // Strip optional "provider/" or "provider:" prefix
    let bare = model_id;
    let i: usize = 0;
    while (i < model_id.len) {
        if (model_id[i] == '/' || model_id[i] == ':') {
            bare = model_id[i + 1 ..];
            break;
        }
        i += 1;
    }
    for (p of MODEL_PRICING_CATALOG) {
        if (eqlIgnoreCase(p.model_id, bare)) return p;
    }
    return null;
}

pub struct CostEstimate {
    input_cost_usd: f64 = 0.0,
    cached_input_cost_usd: f64 = 0.0,
    output_cost_usd: f64 = 0.0,
    total_cost_usd: f64 = 0.0,
}

pub fn estimateUsageCostUsd(model_id: string, usage: LanguageModelUsage): CostEstimate? {
    let pricing = lookupModelPricing(model_id) orelse return null;
    let uncached_in = if (usage.input_tokens > usage.cached_input_tokens)
        usage.input_tokens - usage.cached_input_tokens
    else
        0;
    let in_cost = (@as(f64, @floatFromInt(uncached_in)) / 1000000.0) * pricing.input_usd_per_million;
    let cached_cost = (@as(f64, @floatFromInt(usage.cached_input_tokens)) / 1000000.0) * pricing.cached_input_usd_per_million;
    let out_cost = (@as(f64, @floatFromInt(usage.output_tokens)) / 1000000.0) * pricing.output_usd_per_million;
    return CostEstimate{
        input_cost_usd: in_cost,
        cached_input_cost_usd: cached_cost,
        output_cost_usd: out_cost,
        total_cost_usd: in_cost + cached_cost + out_cost,
    };
}

// ============================================================================
// Gateway Client & Budget Tracker (createGateway / gateway)
// ============================================================================

pub struct GatewayOptions {
    base_url: string = "https://ai-gateway.vercel.sh/v1",
    api_key: string = "",
    headers: []const HeaderPair = [],
    max_budget_usd: f64? = null,
}

pub struct GatewayProviderMetadata {
    gateway_request_id: string = "",
    routed_provider: string = "",
    routed_model: string = "",
    cost_usd: f64 = 0.0,
    cached: bool = false,
}

pub struct GatewayClient {
    options: GatewayOptions = GatewayOptions{},
    registry: (*const ProviderRegistry)? = null,
    spent_usd: f64 = 0.0,
    request_count: u64 = 0,

    pub static fn init(opts: GatewayOptions, registry: (*const ProviderRegistry)?): GatewayClient {
        return GatewayClient{
            options: opts,
            registry: registry,
        };
    }

    pub fn resolveModel(gateway_model_id: string): !LanguageModelV2 {
        let reg = _.registry orelse return error.NoRegistryAttached;
        // Support both "openai/gpt-4o" and "openai:gpt-4o"
        if (m := reg.languageModel(gateway_model_id) catch null) {
            return m;
        }
        // Try splitting on '/'
        let slash: usize? = null;
        let i: usize = 0;
        while (i < gateway_model_id.len) {
            if (gateway_model_id[i] == '/') {
                slash = i;
                break;
            }
            i += 1;
        }
        if (idx := slash) {
            let prov_id = gateway_model_id[0..idx];
            let mod_id = gateway_model_id[idx + 1 ..];
            if (prov := reg.getProvider(prov_id)) {
                if (m := prov.languageModel(mod_id)) return m;
            }
        }
        return error.NoSuchModel;
    }

    pub fn recordSpend(*_, cost_usd: f64): !void {
        _.request_count += 1;
        _.spent_usd += cost_usd;
        if (cap := _.options.max_budget_usd) {
            if (_.spent_usd > cap) return error.GatewayBudgetExceeded;
        }
    }

    pub fn remainingBudgetUsd(): f64? {
        if (cap := _.options.max_budget_usd) {
            let rem = cap - _.spent_usd;
            return if (rem < 0.0) 0.0 else rem;
        }
        return null;
    }
}

pub fn createGateway(opts: GatewayOptions, registry: (*const ProviderRegistry)?): GatewayClient {
    return GatewayClient.init(opts, registry);
}
