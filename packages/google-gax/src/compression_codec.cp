// packages/google-gax/src/compression_codec.cp
// gRPC message compression negotiation (`grpc-encoding`, `grpc-accept-encoding`,
// threshold policies, and compression savings metrics).

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";

/// Supported gRPC message compression algorithms.
pub enum GrpcCompression {
    Identity = 0,
    Gzip = 1,
    Deflate = 2,
}

pub fn compressionName(c: GrpcCompression): string {
    return switch (c) {
        GrpcCompression.Identity => "identity",
        GrpcCompression.Gzip => "gzip",
        GrpcCompression.Deflate => "deflate",
    };
}

pub fn parseCompression(raw: string): GrpcCompression? {
    const s = trim(raw);
    if (eqIgnoreCase(s, "identity")) return GrpcCompression.Identity;
    if (eqIgnoreCase(s, "gzip")) return GrpcCompression.Gzip;
    if (eqIgnoreCase(s, "deflate")) return GrpcCompression.Deflate;
    return null;
}

/// Negotiate the best mutually supported compression algorithm from a server's `grpc-accept-encoding` header.
pub fn negotiateCompression(acceptEncodingHeader: string, preferred: GrpcCompression): GrpcCompression {
    if (preferred == GrpcCompression.Identity) return GrpcCompression.Identity;
    let hasGzip = false;
    let hasDeflate = false;

    let it = std.mem.splitScalar(u8, acceptEncodingHeader, ',');
    while (tokRaw := it.next()) {
        const tok = trim(tokRaw);
        if (eqIgnoreCase(tok, "gzip")) hasGzip = true;
        if (eqIgnoreCase(tok, "deflate")) hasDeflate = true;
    }

    if (preferred == GrpcCompression.Gzip && hasGzip) return GrpcCompression.Gzip;
    if (preferred == GrpcCompression.Deflate && hasDeflate) return GrpcCompression.Deflate;
    if (hasGzip) return GrpcCompression.Gzip;
    if (hasDeflate) return GrpcCompression.Deflate;
    return GrpcCompression.Identity;
}

/// Policy deciding whether a specific payload should be compressed based on minimum byte size.
pub struct CompressionPolicy {
    pub algorithm: GrpcCompression = GrpcCompression.Identity;
    pub minPayloadBytes: usize = 1024;

    pub fn shouldCompress(payloadLen: usize): bool {
        if (_.algorithm == GrpcCompression.Identity) return false;
        return payloadLen >= _.minPayloadBytes;
    }
}

/// Tracks wire compression ratio and total bytes saved across RPC frames.
pub struct CompressionStats {
    pub framesCompressed: u64;
    pub framesUncompressed: u64;
    pub rawBytesTotal: u64;
    pub wireBytesTotal: u64;

    pub static fn init(): CompressionStats {
        return CompressionStats{
            framesCompressed: 0,
            framesUncompressed: 0,
            rawBytesTotal: 0,
            wireBytesTotal: 0,
        };
    }

    pub fn record(*_, rawBytes: usize, wireBytes: usize, compressed: bool) {
        if (compressed) {
            _.framesCompressed += 1;
        } else {
            _.framesUncompressed += 1;
        }
        _.rawBytesTotal += u64(rawBytes);
        _.wireBytesTotal += u64(wireBytes);
    }

    pub fn compressionRatio(): f64 {
        if (_.rawBytesTotal == 0) return 1.0;
        return f64(_.wireBytesTotal) / f64(_.rawBytesTotal);
    }

    pub fn bytesSaved(): u64 {
        if (_.rawBytesTotal > _.wireBytesTotal) return _.rawBytesTotal - _.wireBytesTotal;
        return 0;
    }
}
