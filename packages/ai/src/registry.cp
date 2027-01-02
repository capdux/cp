// Provider Registry, Custom Providers, and File/Skill Upload Helpers
// (1:1 port of ai@7.1.1 src/registry/*, src/upload-file/*, src/upload-skill/*).

import { ManagedVec } from "cap:col";
import { strEq } from "cap:ascii";
import { AIError, ModelTypeKind, noSuchModelError, noSuchProviderError } from "./errors.cp";
import {
    LanguageModelV2,
    EmbeddingModelV2,
    ImageModelV2,
    SpeechModelV2,
    TranscriptionModelV2,
    VideoModelV2,
    RerankingModelV2,
} from "./types.cp";
import { indexOfChar, generatePrefixedId, detectMediaType } from "./util.cp";
const std = @import("std");

pub struct NamedLanguageModel {
    id: string,
    model: LanguageModelV2,
}

pub struct NamedEmbeddingModel {
    id: string,
    model: EmbeddingModelV2,
}

pub struct NamedImageModel {
    id: string,
    model: ImageModelV2,
}

pub struct NamedSpeechModel {
    id: string,
    model: SpeechModelV2,
}

pub struct NamedTranscriptionModel {
    id: string,
    model: TranscriptionModelV2,
}

pub struct NamedVideoModel {
    id: string,
    model: VideoModelV2,
}

pub struct NamedRerankingModel {
    id: string,
    model: RerankingModelV2,
}

pub struct CustomProviderConfig {
    id: string = "custom",
    language_models: []const NamedLanguageModel = [],
    embedding_models: []const NamedEmbeddingModel = [],
    image_models: []const NamedImageModel = [],
    speech_models: []const NamedSpeechModel = [],
    transcription_models: []const NamedTranscriptionModel = [],
    video_models: []const NamedVideoModel = [],
    reranking_models: []const NamedRerankingModel = [],
    fallback: (*const ProviderV2)? = null,
}

pub struct ProviderV2 {
    id: string = "custom",
    language_models: []const NamedLanguageModel = [],
    embedding_models: []const NamedEmbeddingModel = [],
    image_models: []const NamedImageModel = [],
    speech_models: []const NamedSpeechModel = [],
    transcription_models: []const NamedTranscriptionModel = [],
    video_models: []const NamedVideoModel = [],
    reranking_models: []const NamedRerankingModel = [],
    fallback: (*const ProviderV2)? = null,

    pub fn languageModel(model_id: string): LanguageModelV2? {
        for (entry of _.language_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.languageModel(model_id);
        return null;
    }

    pub fn embeddingModel(model_id: string): EmbeddingModelV2? {
        for (entry of _.embedding_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.embeddingModel(model_id);
        return null;
    }

    pub fn imageModel(model_id: string): ImageModelV2? {
        for (entry of _.image_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.imageModel(model_id);
        return null;
    }

    pub fn speechModel(model_id: string): SpeechModelV2? {
        for (entry of _.speech_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.speechModel(model_id);
        return null;
    }

    pub fn transcriptionModel(model_id: string): TranscriptionModelV2? {
        for (entry of _.transcription_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.transcriptionModel(model_id);
        return null;
    }

    pub fn videoModel(model_id: string): VideoModelV2? {
        for (entry of _.video_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.videoModel(model_id);
        return null;
    }

    pub fn rerankingModel(model_id: string): RerankingModelV2? {
        for (entry of _.reranking_models) {
            if (strEq(entry.id, model_id)) return entry.model;
        }
        if (fb := _.fallback) return fb.rerankingModel(model_id);
        return null;
    }
}

pub fn customProvider(cfg: CustomProviderConfig): ProviderV2 {
    return ProviderV2{
        id: cfg.id,
        language_models: cfg.language_models,
        embedding_models: cfg.embedding_models,
        image_models: cfg.image_models,
        speech_models: cfg.speech_models,
        transcription_models: cfg.transcription_models,
        video_models: cfg.video_models,
        reranking_models: cfg.reranking_models,
        fallback: cfg.fallback,
    };
}

// ============================================================================
// ProviderRegistry (Resolves "provider:model" identifiers)
// ============================================================================

pub struct ParsedModelId {
    provider_id: string,
    model_id: string,
}

pub fn parseRegistryModelId(full_id: string, separator: u8): ParsedModelId? {
    let idx = indexOfChar(full_id, separator);
    if (idx == null) return null;
    let i = idx.?;
    if (i == 0 || i + 1 >= full_id.len) return null;
    return ParsedModelId{
        provider_id: full_id[0..i],
        model_id: full_id[i + 1 ..],
    };
}

pub struct ProviderRegistry {
    separator: u8 = ':',
    providers: ManagedVec<ProviderV2> = ManagedVec<ProviderV2>.init(std.heap.page_allocator),

    pub static fn init(separator: u8): ProviderRegistry {
        return ProviderRegistry{
            separator: if (separator == 0) ':' else separator,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.providers.deinit();
    }

    pub fn registerProvider(*_, allocator: std.mem.Allocator, provider: ProviderV2)! {
        let i: usize = 0;
        while (i < _.providers.items.len) {
            if (strEq(_.providers.items[i].id, provider.id)) {
                _.providers.items[i] = provider;
                return;
            }
            i += 1;
        }
        if (_.providers.buf.len == 0) _.providers.alloc = allocator;
        try _.providers.push(provider);
    }

    pub fn getProvider(provider_id: string): ProviderV2? {
        for (p of _.providers.items) {
            if (strEq(p.id, provider_id)) return p;
        }
        return null;
    }

    pub fn languageModel(full_id: string): !LanguageModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.languageModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn embeddingModel(full_id: string): !EmbeddingModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.embeddingModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn imageModel(full_id: string): !ImageModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.imageModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn speechModel(full_id: string): !SpeechModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.speechModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn transcriptionModel(full_id: string): !TranscriptionModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.transcriptionModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn videoModel(full_id: string): !VideoModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.videoModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn rerankingModel(full_id: string): !RerankingModelV2 {
        let parsed = parseRegistryModelId(full_id, _.separator) orelse return error.InvalidModelIdFormat;
        let prov = _.getProvider(parsed.provider_id) orelse return error.NoSuchProvider;
        return prov.rerankingModel(parsed.model_id) orelse return error.NoSuchModel;
    }

    pub fn providerCount(): usize {
        return _.providers.items.len;
    }
}

pub fn createProviderRegistry(
    allocator: std.mem.Allocator,
    providers: []const ProviderV2,
    separator: u8
): !ProviderRegistry {
    let reg = ProviderRegistry.init(separator);
    errdefer reg.deinit(allocator);
    for (p of providers) {
        try reg.registerProvider(allocator, p);
    }
    return reg;
}

// ============================================================================
// Upload File & Upload Skill Helpers (ai@7.1.1 src/upload-file & upload-skill)
// ============================================================================

pub struct UploadFileOptions {
    filename: string,
    data: []const u8,
    media_type: string = "",
    purpose: string = "assistants",
}

pub struct UploadFileResult {
    file_id: string = "",
    filename: string = "",
    media_type: string = "",
    byte_size: usize = 0,
    purpose: string = "",
}

pub fn prepareFileUpload(allocator: std.mem.Allocator, opts: UploadFileOptions): !UploadFileResult {
    let fid = try generatePrefixedId(allocator, "file", 14);
    let mt = if (opts.media_type.len > 0) opts.media_type else detectMediaType(opts.data);
    return UploadFileResult{
        file_id: fid,
        filename: opts.filename,
        media_type: mt,
        byte_size: opts.data.len,
        purpose: opts.purpose,
    };
}

pub struct UploadSkillOptions {
    name: string,
    description: string = "",
    instructions: string = "",
}

pub struct UploadSkillResult {
    skill_id: string = "",
    name: string = "",
    description: string = "",
    instruction_bytes: usize = 0,
}

pub fn prepareSkillUpload(allocator: std.mem.Allocator, opts: UploadSkillOptions): !UploadSkillResult {
    let sid = try generatePrefixedId(allocator, "skill", 12);
    return UploadSkillResult{
        skill_id: sid,
        name: opts.name,
        description: opts.description,
        instruction_bytes: opts.instructions.len,
    };
}
