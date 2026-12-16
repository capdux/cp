// Type definitions for CP

import { sha256Raw } from "cap:crypto";
export error EdgeTtsError { InvalidVoice, EmptyText, MalformedFrame, OutOfMemory }

export class EdgeTtsConfig {
    voice: &[]u8,
    rate: &[]u8,
    pitch: &[]u8,
    volume: &[]u8,
    output_format: &[]u8,
}

export class EdgeBinaryFrame {
    header_text: &[]u8,
    path: &[]u8,
    request_id: &[]u8,
    audio_bytes: &[]u8,
}

export fn appendSlice(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendByte(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, b: u8): !void;
export fn hasCrlfOrControl(s: &[]u8): bool;
export fn isValidVoiceName(voice: &[]u8): bool;
export fn isValidProsodyAttr(val: &[]u8): bool;
export fn extractVoiceLang(voice: &[]u8): &[]u8;
export fn trimAsciiWs(s: &[]u8): &[]u8;
export fn escapeXml(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn buildSsml(alloc: std.mem.Allocator, text: &[]u8, cfg: EdgeTtsConfig): ![]u8;
export fn buildSpeechConfigFrame(alloc: std.mem.Allocator, output_format: &[]u8, timestamp_iso: &[]u8): ![]u8;
export fn buildSsmlRequestFrame(alloc: std.mem.Allocator, request_id: &[]u8, timestamp_iso: &[]u8, ssml: &[]u8): ![]u8;
export fn computeSecMsGec(unix_sec: i64, trusted_client_token: &[]u8): [64]u8;
export fn parseBinaryAudioFrame(raw: &[]u8): !EdgeBinaryFrame;
export fn isTurnEndFrame(text_frame: &[]u8): bool;
