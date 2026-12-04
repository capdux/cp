// Type definitions for CP

import { Code } from "./status.cp";
import { GRPC_FRAME_INCOMPLETE, GRPC_FRAME_INVALID, GRPC_FRAME_OK, GrpcFrameHeader, decodeGrpcFrameHeader, encodeGrpcFrame } from "./codec_framing.cp";
import { formatGrpcTimeoutMillis, tryParseGrpcTimeoutMicros } from "./transport_channel_service.cp";
export fn statusName(code: u8): string;
export fn isRetryableStatus(code: u8): bool;
export fn encodeFrame(compressed: bool, payload: &[]u8, out: []u8): usize;
export fn decodeHeader(data: &[]u8, out: &mut GrpcFrameHeader): i32;
export fn parseTimeoutMicros(header: string): i64;
export fn formatTimeoutMillis(ms: u64, out: []u8): usize;
