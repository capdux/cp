// Text-to-Speech Generation (generateSpeech, GeneratedAudioFile, audio format helpers)
// (1:1 port of ai@7.1.1 src/generate-speech/*).

import { AIError, noSpeechGeneratedError } from "./errors.cp";
import {
    SpeechModelV2,
    SpeechModelV2CallOptions,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair, eqlIgnoreCase, encodeBase64, decodeBase64, detectMediaType } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub enum AudioFormat {
    Mp3,
    Wav,
    Opus,
    Aac,
    Flac,
    Pcm,
    Ogg,
}

pub fn audioFormatName(fmt: AudioFormat): string {
    switch (fmt) {
        .Mp3 => return "mp3",
        .Wav => return "wav",
        .Opus => return "opus",
        .Aac => return "aac",
        .Flac => return "flac",
        .Pcm => return "pcm",
        .Ogg => return "ogg",
    }
}

pub fn audioFormatMediaType(fmt: AudioFormat): string {
    switch (fmt) {
        .Mp3 => return "audio/mpeg",
        .Wav => return "audio/wav",
        .Opus => return "audio/opus",
        .Aac => return "audio/aac",
        .Flac => return "audio/flac",
        .Pcm => return "audio/pcm",
        .Ogg => return "audio/ogg",
    }
}

pub fn parseAudioFormat(s: string): AudioFormat {
    if (eqlIgnoreCase(s, "wav") || eqlIgnoreCase(s, "audio/wav")) return .Wav;
    if (eqlIgnoreCase(s, "opus") || eqlIgnoreCase(s, "audio/opus")) return .Opus;
    if (eqlIgnoreCase(s, "aac") || eqlIgnoreCase(s, "audio/aac")) return .Aac;
    if (eqlIgnoreCase(s, "flac") || eqlIgnoreCase(s, "audio/flac")) return .Flac;
    if (eqlIgnoreCase(s, "pcm") || eqlIgnoreCase(s, "audio/pcm")) return .Pcm;
    if (eqlIgnoreCase(s, "ogg") || eqlIgnoreCase(s, "audio/ogg")) return .Ogg;
    return .Mp3;
}

pub struct GeneratedAudioFile {
    base64_data: string = "",
    bytes: []const u8 = [],
    media_type: string = "audio/mpeg",
    format: AudioFormat = .Mp3,
    sample_rate: u32 = 24000,
    channels: u8 = 1,

    pub fn byteLen(): usize {
        return _.bytes.len;
    }
}

pub struct GenerateSpeechOptions {
    model: SpeechModelV2,
    text: string,
    voice: string = "alloy",
    output_format: AudioFormat = .Mp3,
    instructions: string = "",
    speed: f64? = null,
    language: string = "",
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct GenerateSpeechResult {
    audio: GeneratedAudioFile? = null,
    warnings: []const CallWarning = [],
    responses: []const ResponseMetadata = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub fn generateSpeech(allocator: std.mem.Allocator, opts: GenerateSpeechOptions): !GenerateSpeechResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    let gen_fn = opts.model.do_generate;
    if (gen_fn == null) {
        return GenerateSpeechResult{
            err_info: noSpeechGeneratedError("Speech model does not implement do_generate."),
        };
    }

    let res = try gen_fn.?(allocator, opts.model.ctx_id, SpeechModelV2CallOptions{
        text: opts.text,
        voice: opts.voice,
        output_format: audioFormatName(opts.output_format),
        instructions: opts.instructions,
        speed: opts.speed,
        language: opts.language,
        headers: opts.headers,
        provider_options: opts.provider_options,
    });
    if (ei := res.err_info) {
        return GenerateSpeechResult{ err_info: ei };
    }

    let bytes = res.audio_bytes;
    let b64 = res.audio_base64;
    if (bytes.len == 0 && b64.len > 0) {
        bytes = try decodeBase64(allocator, b64);
    } else if (bytes.len > 0 && b64.len == 0) {
        b64 = try encodeBase64(allocator, bytes);
    }

    if (bytes.len == 0) {
        return GenerateSpeechResult{
            warnings: res.warnings,
            err_info: noSpeechGeneratedError("No audio bytes returned by speech model."),
        };
    }

    let detected = detectMediaType(bytes);
    let mt = if (res.media_type.len > 0)
        res.media_type
    else if (!eqlIgnoreCase(detected, "application/octet-stream"))
        detected
    else
        audioFormatMediaType(opts.output_format);

    let responses = try unsafe { allocator.alloc(ResponseMetadata, 1) };
    responses[0] = res.response;

    return GenerateSpeechResult{
        audio: GeneratedAudioFile{
            base64_data: b64,
            bytes: bytes,
            media_type: mt,
            format: parseAudioFormat(mt),
        },
        warnings: res.warnings,
        responses: responses,
        provider_metadata: res.provider_metadata,
    };
}

pub fn estimateSpeechDurationMs(text: string, speed: f64): u64 {
    if (text.len == 0) return 0;
    let words: u64 = 0;
    let in_word: bool = false;
    for (c of text) {
        let ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
        if (!ws && !in_word) {
            words += 1;
            in_word = true;
        } else if (ws) {
            in_word = false;
        }
    }
    if (words == 0) words = 1;
    let rate = if (speed > 0.1) speed else 1.0;
    // Average ~150 words per minute = 400ms per word
    let ms_f: f64 = (@as(f64, @floatFromInt(words)) * 400.0) / rate;
    return @intFromFloat(ms_f);
}
