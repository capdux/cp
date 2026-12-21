// External Account Credentials Flow (Workload Identity Federation / RFC 8693 STS Token Exchange)
// Supports File, Url (Text / Json), and Aws credential sources plus optional service account impersonation.

const std = @import("std");
import { strEq, trim } from "cap:ascii";
import { HttpClient, HttpHeader, HttpRequest } from "./client.cp";
import { OAuthErr } from "./error.cp";
import { FormPair, formUrlEncodePairs, joinStrings, jsonGetField, jsonGetString, nowUnixSec, parseJsonValue, readFileBytes } from "./helper.cp";
import { executeImpersonationTokenAt } from "./service_account_impersonator.cp";
import { TokenInfo } from "./types.cp";

pub const STS_GRANT_TYPE: []const u8 = "urn:ietf:params:oauth:grant-type:token-exchange";
pub const STS_REQUESTED_TOKEN_TYPE: []const u8 = "urn:ietf:params:oauth:token-type:access_token";
pub const CLOUD_PLATFORM_SCOPE: []const u8 = "https://www.googleapis.com/auth/cloud-platform";

pub enum UrlCredentialSourceFormatKind: u8 { Text, Json }

pub struct UrlCredentialSourceFormat {
    kind: UrlCredentialSourceFormatKind = .Text,
    subject_token_field_name: ([]u8)? = null,

    static fn text(): UrlCredentialSourceFormat { return UrlCredentialSourceFormat{}; }
    static fn jsonField(alloc: std.mem.Allocator, field_name: []const u8): UrlCredentialSourceFormat! {
        return UrlCredentialSourceFormat{ kind: .Json, subject_token_field_name: unsafe { alloc.dupe(u8, field_name) }? };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.subject_token_field_name) unsafe { alloc.free(s); }
        _.subject_token_field_name = null;
    }
}

/// AWS IMDS/STS credential source configuration (Google AIP-4117).
pub struct AwsCredentialSource {
    environment_id: []u8 = [],
    region_url: ([]u8)? = null,
    url: ([]u8)? = null,
    regional_cred_verification_url: []u8 = [],
    imdsv2_session_token_url: ([]u8)? = null,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.environment_id.len > 0) unsafe { alloc.free(_.environment_id); }
        if (v := _.region_url) unsafe { alloc.free(v); }
        if (v := _.url) unsafe { alloc.free(v); }
        if (_.regional_cred_verification_url.len > 0) unsafe { alloc.free(_.regional_cred_verification_url); }
        if (v := _.imdsv2_session_token_url) unsafe { alloc.free(v); }
        _.environment_id = [];
        _.region_url = null;
        _.url = null;
        _.regional_cred_verification_url = [];
        _.imdsv2_session_token_url = null;
    }
}

pub enum CredentialSourceKind: u8 { File, Url, Aws }

pub struct CredentialSource {
    kind: CredentialSourceKind = .File,
    file: []u8 = [],
    url: []u8 = [],
    headers: std.ArrayList(HttpHeader) = std.ArrayList(HttpHeader).empty,
    format: UrlCredentialSourceFormat = UrlCredentialSourceFormat.text(),
    aws: AwsCredentialSource = AwsCredentialSource{},

    static fn fromFile(alloc: std.mem.Allocator, file_path: []const u8): CredentialSource! {
        return CredentialSource{ kind: .File, file: unsafe { alloc.dupe(u8, file_path) }? };
    }

    static fn fromUrl(alloc: std.mem.Allocator, url: []const u8, format: UrlCredentialSourceFormat): CredentialSource! {
        return CredentialSource{ kind: .Url, url: unsafe { alloc.dupe(u8, url) }?, format: format };
    }

    static fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): CredentialSource! {
        if (val != .object) return OAuthErr.CredentialSourceError;
        if (file_path := jsonGetString(val, "file")) return CredentialSource.fromFile(alloc, file_path);

        if (env_id := jsonGetString(val, "environment_id")) {
            const ver_url = jsonGetString(val, "regional_cred_verification_url") ?? return OAuthErr.CredentialSourceError;
            let aws = AwsCredentialSource{
                environment_id: unsafe { alloc.dupe(u8, env_id) }?,
                regional_cred_verification_url: unsafe { alloc.dupe(u8, ver_url) }?,
            };
            errdefer aws.deinit(alloc);
            if (v := jsonGetString(val, "region_url")) aws.region_url = unsafe { alloc.dupe(u8, v) }?;
            if (v := jsonGetString(val, "url")) aws.url = unsafe { alloc.dupe(u8, v) }?;
            if (v := jsonGetString(val, "imdsv2_session_token_url")) aws.imdsv2_session_token_url = unsafe { alloc.dupe(u8, v) }?;
            return CredentialSource{ kind: .Aws, aws: aws };
        }

        if (u := jsonGetString(val, "url")) {
            let fmt = UrlCredentialSourceFormat.text();
            if (fmt_val := jsonGetField(val, "format")) {
                if (fmt_val == .object && strEq(jsonGetString(fmt_val, "type") ?? "text", "json")) {
                    const field_name = jsonGetString(fmt_val, "subject_token_field_name") ?? return OAuthErr.CredentialSourceError;
                    fmt = UrlCredentialSourceFormat.jsonField(alloc, field_name)?;
                }
            }
            errdefer fmt.deinit(alloc);

            let cs = CredentialSource.fromUrl(alloc, u, fmt)?;
            errdefer cs.deinit(alloc);
            if (hdr_val := jsonGetField(val, "headers")) {
                switch (hdr_val) {
                    .object obj => {
                        let it = obj.iterator();
                        while (entry := it.next()) {
                            switch (entry.value_ptr.*) {
                                .string hv => cs.headers.append(alloc, HttpHeader.init(alloc, entry.key_ptr.*, hv)?)?,
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
            return cs;
        }
        return OAuthErr.CredentialSourceError;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.file.len > 0) unsafe { alloc.free(_.file); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        _.format.deinit(alloc);
        _.aws.deinit(alloc);
        _.file = [];
        _.url = [];
    }
}

pub struct ExternalAccountSecret {
    audience: []u8 = [],
    subject_token_type: []u8 = [],
    service_account_impersonation_url: ([]u8)? = null,
    token_url: []u8 = [],
    credential_source: CredentialSource = CredentialSource{},
    key_type: []u8 = [],

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): ExternalAccountSecret! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;

        const aud = jsonGetString(root, "audience") ?? return OAuthErr.JsonError;
        const stt = jsonGetString(root, "subject_token_type") ?? return OAuthErr.JsonError;
        const turl = jsonGetString(root, "token_url") ?? return OAuthErr.JsonError;
        const kt = jsonGetString(root, "type") ?? "external_account";
        const cs_val = jsonGetField(root, "credential_source") ?? return OAuthErr.CredentialSourceError;

        let cs = CredentialSource.fromJsonValue(alloc, cs_val)?;
        errdefer cs.deinit(alloc);
        let out = ExternalAccountSecret{
            audience: unsafe { alloc.dupe(u8, aud) }?,
            subject_token_type: unsafe { alloc.dupe(u8, stt) }?,
            token_url: unsafe { alloc.dupe(u8, turl) }?,
            credential_source: cs,
            key_type: unsafe { alloc.dupe(u8, kt) }?,
        };
        errdefer out.deinit(alloc);
        if (imp := jsonGetString(root, "service_account_impersonation_url")) out.service_account_impersonation_url = unsafe { alloc.dupe(u8, imp) }?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.audience.len > 0) unsafe { alloc.free(_.audience); }
        if (_.subject_token_type.len > 0) unsafe { alloc.free(_.subject_token_type); }
        if (imp := _.service_account_impersonation_url) unsafe { alloc.free(imp); }
        if (_.token_url.len > 0) unsafe { alloc.free(_.token_url); }
        if (_.key_type.len > 0) unsafe { alloc.free(_.key_type); }
        _.credential_source.deinit(alloc);
        _.audience = []; _.subject_token_type = []; _.service_account_impersonation_url = null;
        _.token_url = []; _.key_type = [];
    }
}

pub fn parseExternalAccountSecret(alloc: std.mem.Allocator, json_bytes: []const u8): ExternalAccountSecret! {
    return ExternalAccountSecret.fromJson(alloc, json_bytes);
}

pub fn readExternalAccountSecret(alloc: std.mem.Allocator, path: []const u8): ExternalAccountSecret! {
    const data = readFileBytes(alloc, path)?;
    defer { unsafe { alloc.free(data); } }
    return ExternalAccountSecret.fromJson(alloc, data);
}

pub struct ExternalAccountFlow {
    secret: ExternalAccountSecret = ExternalAccountSecret{},

    static fn init(secret: ExternalAccountSecret): ExternalAccountFlow { return ExternalAccountFlow{ secret: secret }; }

    fn resolveSubjectToken(alloc: std.mem.Allocator, client: *HttpClient): ([]u8)! {
        return switch (_.secret.credential_source.kind) {
            .File => {
                const raw = readFileBytes(alloc, _.secret.credential_source.file) catch return OAuthErr.CredentialSourceError;
                defer { unsafe { alloc.free(raw); } }
                return unsafe { alloc.dupe(u8, trim(raw)) };
            },
            .Url => {
                let req = HttpRequest.get(alloc, _.secret.credential_source.url)?;
                defer req.deinit(alloc);
                for (h of _.secret.credential_source.headers.items) req.addHeader(alloc, h.name, h.value)?;
                let resp = client.send(alloc, req)?;
                defer resp.deinit(alloc);
                if (_.secret.credential_source.format.kind == .Text) return unsafe { alloc.dupe(u8, trim(resp.body)) };

                const field_name = _.secret.credential_source.format.subject_token_field_name ?? return OAuthErr.CredentialSourceError;
                let arena = std.heap.ArenaAllocator.init(alloc);
                defer arena.deinit();
                const root = parseJsonValue(arena.allocator(), resp.body) catch return OAuthErr.CredentialSourceError;
                if (root != .object) return OAuthErr.CredentialSourceError;
                const tok_str = jsonGetString(root, field_name) ?? return OAuthErr.CredentialSourceError;
                return unsafe { alloc.dupe(u8, tok_str) };
            },
            .Aws => {
                const aws_url = _.secret.credential_source.aws.url ?? return OAuthErr.CredentialSourceError;
                let req = HttpRequest.get(alloc, aws_url)?;
                defer req.deinit(alloc);
                let resp = client.send(alloc, req)?;
                defer resp.deinit(alloc);
                return unsafe { alloc.dupe(u8, trim(resp.body)) };
            },
        };
    }

    fn buildStsRequest(alloc: std.mem.Allocator, subject_token: []const u8, scopes: []const ([]const u8)): HttpRequest! {
        let scope_buf: ([]u8)? = null;
        defer if (sb := scope_buf) unsafe { alloc.free(sb); }
        const scope_str: []const u8 = if (_.secret.service_account_impersonation_url != null) CLOUD_PLATFORM_SCOPE else blk: {
            const joined = joinStrings(alloc, scopes, " ")?;
            scope_buf = joined;
            break :blk joined;
        };
        const pairs: [6]FormPair = [
            FormPair{ key: "audience", value: _.secret.audience },
            FormPair{ key: "grant_type", value: STS_GRANT_TYPE },
            FormPair{ key: "requested_token_type", value: STS_REQUESTED_TOKEN_TYPE },
            FormPair{ key: "subject_token_type", value: _.secret.subject_token_type },
            FormPair{ key: "subject_token", value: subject_token },
            FormPair{ key: "scope", value: scope_str },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, _.secret.token_url, body);
    }

    fn tokenAt(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        const subject_token = _.resolveSubjectToken(alloc, client)?;
        defer { unsafe { alloc.free(subject_token); } }
        let sts_req = _.buildStsRequest(alloc, subject_token, scopes)?;
        defer sts_req.deinit(alloc);
        let sts_resp = client.send(alloc, sts_req)?;
        defer sts_resp.deinit(alloc);

        let token_info = TokenInfo.fromJsonAt(alloc, sts_resp.body, now_unix_sec)?;
        if (imp_url := _.secret.service_account_impersonation_url) {
            defer token_info.deinit(alloc);
            const sts_access = token_info.access_token ?? return OAuthErr.MissingAccessToken;
            return executeImpersonationTokenAt(alloc, client, imp_url, true, sts_access, scopes, now_unix_sec);
        }
        return token_info;
    }

    fn token(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) { _.secret.deinit(alloc); }
}
