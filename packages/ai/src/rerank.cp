// Document Reranking (rerank, RankedDocument, score sorting, topN, Reciprocal Rank Fusion)
// (1:1 port of ai@7.1.1 src/rerank/*).

import { AIError, invalidArgumentError } from "./errors.cp";
import {
    RerankingModelV2,
    RerankingModelV2CallOptions,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct RankedDocument {
    original_index: usize = 0,
    score: f64 = 0.0,
    document: string = "",
}

pub struct RerankOptions {
    model: RerankingModelV2,
    query: string,
    documents: []const string = [],
    top_n: usize? = null,
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct RerankResult {
    ranking: []const RankedDocument = [],
    original_documents: []const string = [],
    reranked_documents: []const string = [],
    warnings: []const CallWarning = [],
    response: ResponseMetadata = ResponseMetadata{},
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub fn rerank(allocator: std.mem.Allocator, opts: RerankOptions): !RerankResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    if (opts.documents.len == 0) {
        return RerankResult{ original_documents: opts.documents };
    }
    let rerank_fn = opts.model.do_rerank;
    if (rerank_fn == null) {
        let e = try invalidArgumentError(allocator, "model", opts.model.model_id, "Reranking model does not implement do_rerank");
        return RerankResult{ original_documents: opts.documents, err_info: e };
    }

    let res = try rerank_fn.?(allocator, opts.model.ctx_id, RerankingModelV2CallOptions{
        query: opts.query,
        documents: opts.documents,
        top_n: opts.top_n,
        headers: opts.headers,
        provider_options: opts.provider_options,
    });
    if (ei := res.err_info) {
        return RerankResult{ original_documents: opts.documents, err_info: ei };
    }

    let ranked = ManagedVec<RankedDocument>.init(allocator);
    for (item of res.ranking) {
        if (item.index < opts.documents.len) {
            try ranked.push(RankedDocument{
                original_index: item.index,
                score: item.relevance_score,
                document: opts.documents[item.index],
            });
        }
    }

    sortRankedDocumentsDesc(ranked.items);

    let limit = ranked.items.len;
    if (tn := opts.top_n) {
        if (tn < limit) limit = tn;
    }

    let final_ranking = try unsafe { allocator.alloc(RankedDocument, limit) };
    let reranked_docs = try unsafe { allocator.alloc(string, limit) };
    let i: usize = 0;
    while (i < limit) {
        final_ranking[i] = ranked.items[i];
        reranked_docs[i] = ranked.items[i].document;
        i += 1;
    }
    ranked.deinit();

    return RerankResult{
        ranking: final_ranking,
        original_documents: opts.documents,
        reranked_documents: reranked_docs,
        warnings: res.warnings,
        response: res.response,
        provider_metadata: res.provider_metadata,
    };
}

pub fn sortRankedDocumentsDesc(items: []RankedDocument) {
    let i: usize = 1;
    while (i < items.len) {
        let key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].score < key.score) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

pub fn minMaxNormalizeScores(allocator: std.mem.Allocator, items: []const RankedDocument): ![]RankedDocument {
    let out = try unsafe { allocator.alloc(RankedDocument, items.len) };
    if (items.len == 0) return out;
    let min_s = items[0].score;
    let max_s = items[0].score;
    for (it of items) {
        if (it.score < min_s) min_s = it.score;
        if (it.score > max_s) max_s = it.score;
    }
    let span = max_s - min_s;
    let i: usize = 0;
    while (i < items.len) {
        out[i] = items[i];
        out[i].score = if (span == 0.0) 1.0 else (items[i].score - min_s) / span;
        i += 1;
    }
    return out;
}

pub fn reciprocalRankFusion(
    allocator: std.mem.Allocator,
    rankings: []const []const usize,
    doc_count: usize,
    k_constant: f64
): ![]RankedDocument {
    let k = if (k_constant > 0.0) k_constant else 60.0;
    let scores = try unsafe { allocator.alloc(f64, doc_count) };
    defer { unsafe { allocator.free(scores); } }
    @memset(scores, 0.0);

    for (ranking of rankings) {
        let rank: usize = 0;
        while (rank < ranking.len) {
            let doc_idx = ranking[rank];
            if (doc_idx < doc_count) {
                scores[doc_idx] += 1.0 / (k + @as(f64, @floatFromInt(rank + 1)));
            }
            rank += 1;
        }
    }

    let out = try unsafe { allocator.alloc(RankedDocument, doc_count) };
    let i: usize = 0;
    while (i < doc_count) {
        out[i] = RankedDocument{
            original_index: i,
            score: scores[i],
            document: "",
        };
        i += 1;
    }
    sortRankedDocumentsDesc(out);
    return out;
}
