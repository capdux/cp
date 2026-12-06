// CLI helper logic mirroring `rapidhash/src/main.rs` (version selection, formatting, and dispatch).
// 1:1 port of `rapidhash/src/main.rs`.

const std = @import("std");
import { RapidSecretsV1, rapidhashV1Inline } from "./v1.cp";
import { RapidSecretsV2, rapidhashV2Inline } from "./v2.cp";
import { RapidSecrets, rapidhashV3Inline, rapidhashV3MicroInline, rapidhashV3NanoInline } from "./v3.cp";

/// Supported rapidhash algorithm versions selectable via CLI or API.
pub enum RapidhashVersion {
    V1,
    V2_0,
    V2_1,
    V2_2,
    V3,
    V3Micro,
    V3Nano,
}

/// Output display format for `rapidhash` CLI (`decimal` or `hex`).
pub enum OutputFormat {
    Decimal,
    Hex,
    HexUpper,
}

/// Parsed CLI options mirroring `rapidhash` binary flags.
pub struct RapidhashCliOptions {
    pub version: RapidhashVersion = RapidhashVersion.V3;
    pub seed: u64 = 0;
    pub has_custom_seed: bool = false;
    pub protected: bool = false;
    pub avalanche: bool = true;
    pub compact: bool = false;
    pub format: OutputFormat = OutputFormat.Decimal;

    pub static fn defaultOptions(): RapidhashCliOptions {
        return RapidhashCliOptions {};
    }
}

/// Parse a version string (`"1"`, `"v1"`, `"2.0"`, `"2.1"`, `"2.2"`, `"3"`, `"v3"`, `"micro"`, `"nano"`).
pub fn parseVersion(s: []const u8): RapidhashVersion? {
    if (std.mem.eql(u8, s, "1") || std.mem.eql(u8, s, "v1")) return RapidhashVersion.V1;
    if (std.mem.eql(u8, s, "2.0") || std.mem.eql(u8, s, "v2.0")) return RapidhashVersion.V2_0;
    if (std.mem.eql(u8, s, "2.1") || std.mem.eql(u8, s, "v2.1")) return RapidhashVersion.V2_1;
    if (std.mem.eql(u8, s, "2.2") || std.mem.eql(u8, s, "v2.2") || std.mem.eql(u8, s, "2")) return RapidhashVersion.V2_2;
    if (std.mem.eql(u8, s, "3") || std.mem.eql(u8, s, "v3")) return RapidhashVersion.V3;
    if (std.mem.eql(u8, s, "micro") || std.mem.eql(u8, s, "v3-micro")) return RapidhashVersion.V3Micro;
    if (std.mem.eql(u8, s, "nano") || std.mem.eql(u8, s, "v3-nano")) return RapidhashVersion.V3Nano;
    return null;
}

/// Hash a byte slice according to `RapidhashCliOptions`.
pub fn hashWithCliOptions(data: []const u8, opts: RapidhashCliOptions): u64 {
    match (opts.version) {
        RapidhashVersion.V1 => {
            const sec = if (opts.has_custom_seed) RapidSecretsV1.seedCpp(opts.seed) else RapidSecretsV1.defaultSecrets();
            return rapidhashV1Inline(data, sec, opts.avalanche, opts.compact, opts.protected, false);
        }
        RapidhashVersion.V2_0 => {
            const sec = if (opts.has_custom_seed) RapidSecretsV2.seedCpp(opts.seed) else RapidSecretsV2.defaultSecrets();
            return rapidhashV2Inline(data, sec, 0, opts.avalanche, opts.compact, opts.protected);
        }
        RapidhashVersion.V2_1 => {
            const sec = if (opts.has_custom_seed) RapidSecretsV2.seedCpp(opts.seed) else RapidSecretsV2.defaultSecrets();
            return rapidhashV2Inline(data, sec, 1, opts.avalanche, opts.compact, opts.protected);
        }
        RapidhashVersion.V2_2 => {
            const sec = if (opts.has_custom_seed) RapidSecretsV2.seedCpp(opts.seed) else RapidSecretsV2.defaultSecrets();
            return rapidhashV2Inline(data, sec, 2, opts.avalanche, opts.compact, opts.protected);
        }
        RapidhashVersion.V3 => {
            const sec = if (opts.has_custom_seed) RapidSecrets.seedCpp(opts.seed) else RapidSecrets.defaultSecrets();
            return rapidhashV3Inline(data, sec, opts.avalanche, opts.compact, opts.protected);
        }
        RapidhashVersion.V3Micro => {
            const sec = if (opts.has_custom_seed) RapidSecrets.seedCpp(opts.seed) else RapidSecrets.defaultSecrets();
            return rapidhashV3MicroInline(data, sec, opts.avalanche, opts.protected);
        }
        RapidhashVersion.V3Nano => {
            const sec = if (opts.has_custom_seed) RapidSecrets.seedCpp(opts.seed) else RapidSecrets.defaultSecrets();
            return rapidhashV3NanoInline(data, sec, opts.avalanche, opts.protected);
        }
    }
}

/// Format a 64-bit hash digest according to `OutputFormat`.
pub fn formatHashDigest(allocator: std.mem.Allocator, digest: u64, fmt: OutputFormat): ![]u8 {
    match (fmt) {
        OutputFormat.Decimal => return std.fmt.allocPrint(allocator, "{d}", .{ digest }),
        OutputFormat.Hex => return std.fmt.allocPrint(allocator, "{x:0>16}", .{ digest }),
        OutputFormat.HexUpper => return std.fmt.allocPrint(allocator, "{X:0>16}", .{ digest }),
    }
}
