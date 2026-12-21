// Application Default Credentials (ADC) Flow: GCE metadata server & environment discovery

const std = @import("std");
import { HttpClient, HttpRequest } from "./client.cp";
import { joinStrings, nowUnixSec } from "./helper.cp";
import { TokenInfo } from "./types.cp";

pub const DEFAULT_GCE_METADATA_URL: []const u8 = "http://metadata.google.internal/computeMetadata/v1/instance/service-accounts/default/token";
pub const GOOGLE_APPLICATION_CREDENTIALS_ENV: []const u8 = "GOOGLE_APPLICATION_CREDENTIALS";

/// Options for configuring the Application Default Credentials flow.
pub struct ApplicationDefaultCredentialsFlowOpts {
    metadata_url: ([]u8)? = null,

    static fn defaultOpts(): ApplicationDefaultCredentialsFlowOpts { return ApplicationDefaultCredentialsFlowOpts{}; }
    static fn withMetadataUrl(alloc: std.mem.Allocator, url: []const u8): ApplicationDefaultCredentialsFlowOpts! {
        return ApplicationDefaultCredentialsFlowOpts{ metadata_url: unsafe { alloc.dupe(u8, url) }? };
    }

    fn clone(alloc: std.mem.Allocator): ApplicationDefaultCredentialsFlowOpts! {
        const u: ([]u8)? = if (m := _.metadata_url) unsafe { alloc.dupe(u8, m) }? else null;
        return ApplicationDefaultCredentialsFlowOpts{ metadata_url: u };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (m := _.metadata_url) unsafe { alloc.free(m); }
        _.metadata_url = null;
    }
}

pub enum AdcDiscoveryKind: u8 { ServiceAccountFile, InstanceMetadata }

pub struct AdcDiscoveryResult {
    kind: AdcDiscoveryKind = .InstanceMetadata,
    credentials_path: ([]u8)? = null,

    fn isServiceAccount(): bool { return _.kind == .ServiceAccountFile; }
    fn isInstanceMetadata(): bool { return _.kind == .InstanceMetadata; }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.credentials_path) unsafe { alloc.free(p); }
        _.credentials_path = null;
    }
}

pub fn discoverAdcFromEnvValue(alloc: std.mem.Allocator, env_value: ([]const u8)?): AdcDiscoveryResult! {
    if (val := env_value) {
        if (val.len > 0) {
            return AdcDiscoveryResult{ kind: .ServiceAccountFile, credentials_path: unsafe { alloc.dupe(u8, val) }? };
        }
    }
    return AdcDiscoveryResult{ kind: .InstanceMetadata, credentials_path: null };
}

pub fn discoverAdcFromEnvironment(alloc: std.mem.Allocator): AdcDiscoveryResult! {
    const raw = std.c.getenv("GOOGLE_APPLICATION_CREDENTIALS");
    const env_val: ([]const u8)? = if (p := raw) std.mem.span(p) else null;
    return discoverAdcFromEnvValue(alloc, env_val);
}

/// Flow that obtains OAuth2 access tokens from the GCE Instance Metadata Server.
pub struct ApplicationDefaultCredentialsFlow {
    metadata_url: []u8 = [],

    static fn init(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts): ApplicationDefaultCredentialsFlow! {
        let base: []const u8 = DEFAULT_GCE_METADATA_URL;
        if (m := opts.metadata_url) base = m;
        return ApplicationDefaultCredentialsFlow{ metadata_url: unsafe { alloc.dupe(u8, base) }? };
    }

    fn buildMetadataRequest(alloc: std.mem.Allocator, scopes: []const ([]const u8)): HttpRequest! {
        const scope_csv = joinStrings(alloc, scopes, ",")?;
        defer { unsafe { alloc.free(scope_csv); } }
        const uri = std.fmt.allocPrint(alloc, "{s}?scopes={s}", .{ _.metadata_url, scope_csv })?;
        defer { unsafe { alloc.free(uri); } }
        let req = HttpRequest.get(alloc, uri)?;
        errdefer req.deinit(alloc);
        req.addHeader(alloc, "Metadata-Flavor", "Google")?;
        return req;
    }

    fn tokenAt(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        let req = _.buildMetadataRequest(alloc, scopes)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return TokenInfo.fromJsonAt(alloc, resp.body, now_unix_sec);
    }

    fn token(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.metadata_url.len > 0) unsafe { alloc.free(_.metadata_url); }
        _.metadata_url = [];
    }
}
