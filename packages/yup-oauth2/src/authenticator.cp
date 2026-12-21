// Core Authenticator, AuthenticatorBuilder, AuthFlow dispatcher, and flow-specific factory builders

const std = @import("std");
import { AccessTokenFlow } from "./access_token.cp";
import { nowUnixSec } from "./helper.cp";
import {
    AdcDiscoveryResult, ApplicationDefaultCredentialsFlow,
    ApplicationDefaultCredentialsFlowOpts, discoverAdcFromEnvironment,
} from "./application_default_credentials.cp";
import { DeviceFlowDelegate, InstalledFlowDelegate } from "./authenticator_delegate.cp";
import { AuthorizedUserFlow, AuthorizedUserSecret } from "./authorized_user.cp";
import { HttpClient } from "./client.cp";
import { DeviceFlow } from "./device.cp";
import { ExternalAccountFlow, ExternalAccountSecret } from "./external_account.cp";
import { InstalledFlow, InstalledFlowReturnMethod } from "./installed.cp";
import { RefreshFlow } from "./refresh.cp";
import { ServiceAccountFlow, ServiceAccountFlowOpts, ServiceAccountKey } from "./service_account.cp";
import { ServiceAccountImpersonationFlow } from "./service_account_impersonator.cp";
import { TokenStorage } from "./storage.cp";
import { AccessToken, ApplicationSecret, TokenInfo } from "./types.cp";

pub enum AuthFlowKind: u8 {
    DeviceFlow, InstalledFlow, ServiceAccountFlow, ServiceAccountImpersonationFlow,
    ApplicationDefaultCredentialsFlow, AuthorizedUserFlow, ExternalAccountFlow, AccessTokenFlow,
}

/// Unified OAuth 2.0 authentication flow dispatcher (matches upstream `private::AuthFlow`).
pub struct AuthFlow {
    kind: AuthFlowKind = .AccessTokenFlow,
    device: DeviceFlow = DeviceFlow{},
    installed: InstalledFlow = InstalledFlow{},
    service_account: ServiceAccountFlow = ServiceAccountFlow{},
    impersonation: ServiceAccountImpersonationFlow = ServiceAccountImpersonationFlow{},
    adc: ApplicationDefaultCredentialsFlow = ApplicationDefaultCredentialsFlow{},
    authorized_user: AuthorizedUserFlow = AuthorizedUserFlow{},
    external_account: ExternalAccountFlow = ExternalAccountFlow{},
    access_token: AccessTokenFlow = AccessTokenFlow{},

    static fn fromDevice(flow: DeviceFlow): AuthFlow { return AuthFlow{ kind: .DeviceFlow, device: flow }; }
    static fn fromInstalled(flow: InstalledFlow): AuthFlow { return AuthFlow{ kind: .InstalledFlow, installed: flow }; }
    static fn fromServiceAccount(flow: ServiceAccountFlow): AuthFlow { return AuthFlow{ kind: .ServiceAccountFlow, service_account: flow }; }
    static fn fromImpersonation(flow: ServiceAccountImpersonationFlow): AuthFlow { return AuthFlow{ kind: .ServiceAccountImpersonationFlow, impersonation: flow }; }
    static fn fromAdc(flow: ApplicationDefaultCredentialsFlow): AuthFlow { return AuthFlow{ kind: .ApplicationDefaultCredentialsFlow, adc: flow }; }
    static fn fromAuthorizedUser(flow: AuthorizedUserFlow): AuthFlow { return AuthFlow{ kind: .AuthorizedUserFlow, authorized_user: flow }; }
    static fn fromExternalAccount(flow: ExternalAccountFlow): AuthFlow { return AuthFlow{ kind: .ExternalAccountFlow, external_account: flow }; }
    static fn fromAccessToken(flow: AccessTokenFlow): AuthFlow { return AuthFlow{ kind: .AccessTokenFlow, access_token: flow }; }

    fn appSecret(): ApplicationSecret? {
        return switch (_.kind) {
            .DeviceFlow => _.device.app_secret,
            .InstalledFlow => _.installed.app_secret,
            else => null,
        };
    }

    fn tokenAt(*_, alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        return switch (_.kind) {
            .DeviceFlow => _.device.tokenAt(alloc, client, scopes, now_unix_sec),
            .InstalledFlow => _.installed.tokenAt(alloc, client, scopes, now_unix_sec),
            .ServiceAccountFlow => _.service_account.tokenAt(alloc, client, scopes, now_unix_sec),
            .ServiceAccountImpersonationFlow => _.impersonation.tokenAt(alloc, client, scopes, now_unix_sec),
            .ApplicationDefaultCredentialsFlow => _.adc.tokenAt(alloc, client, scopes, now_unix_sec),
            .AuthorizedUserFlow => _.authorized_user.tokenAt(alloc, client, scopes, now_unix_sec),
            .ExternalAccountFlow => _.external_account.tokenAt(alloc, client, scopes, now_unix_sec),
            .AccessTokenFlow => _.access_token.token(alloc, scopes),
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .DeviceFlow => _.device.deinit(alloc),
            .InstalledFlow => _.installed.deinit(alloc),
            .ServiceAccountFlow => _.service_account.deinit(alloc),
            .ServiceAccountImpersonationFlow => _.impersonation.deinit(alloc),
            .ApplicationDefaultCredentialsFlow => _.adc.deinit(alloc),
            .AuthorizedUserFlow => _.authorized_user.deinit(alloc),
            .ExternalAccountFlow => _.external_account.deinit(alloc),
            .AccessTokenFlow => _.access_token.deinit(alloc),
        }
    }
}

pub type TokenFlow = AuthFlow;

/// Authenticator fetches tokens, caches them in TokenStorage, refreshes expired tokens, and persists to disk.
pub struct Authenticator {
    http_client: HttpClient = HttpClient.initDefault(),
    storage: TokenStorage = TokenStorage.initMemory(),
    auth_flow: AuthFlow = AuthFlow{},

    fn tokenAt(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), now_unix_sec: i64): AccessToken! {
        let info = _.findTokenInfoAt(alloc, scopes, false, now_unix_sec)?;
        defer info.deinit(alloc);
        return AccessToken.fromTokenInfo(alloc, info);
    }

    fn token(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): AccessToken! {
        return _.tokenAt(alloc, scopes, nowUnixSec());
    }

    fn forceRefreshedTokenAt(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), now_unix_sec: i64): AccessToken! {
        let info = _.findTokenInfoAt(alloc, scopes, true, now_unix_sec)?;
        defer info.deinit(alloc);
        return AccessToken.fromTokenInfo(alloc, info);
    }

    fn forceToken(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): AccessToken! {
        return _.forceRefreshedTokenAt(alloc, scopes, nowUnixSec());
    }

    fn forceRefreshedToken(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): AccessToken! {
        return _.forceRefreshedTokenAt(alloc, scopes, nowUnixSec());
    }

    fn idTokenAt(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), now_unix_sec: i64): (([]u8)?)! {
        let info = _.findTokenInfoAt(alloc, scopes, false, now_unix_sec)?;
        defer info.deinit(alloc);
        return if (id := info.id_token) unsafe { alloc.dupe(u8, id) }? else null;
    }

    fn idToken(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): (([]u8)?)! {
        return _.idTokenAt(alloc, scopes, nowUnixSec());
    }

    fn findTokenInfoAt(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), force_refresh: bool, now_unix_sec: i64): TokenInfo! {
        if (tok := _.storage.get(alloc, scopes)?) {
            let owned_cached = tok;
            if (!owned_cached.isExpiredAt(now_unix_sec) && !force_refresh) return owned_cached;
            defer owned_cached.deinit(alloc);

            if (rt := owned_cached.refresh_token) {
                if (secret := _.auth_flow.appSecret()) {
                    if (new_tok := RefreshFlow.refreshTokenAt(alloc, *_.http_client, secret, rt, now_unix_sec) catch null) {
                        errdefer { let tmp = new_tok; tmp.deinit(alloc); }
                        _.storage.set(alloc, scopes, new_tok)?;
                        return new_tok;
                    }
                }
            }
        }
        let fresh = _.auth_flow.tokenAt(alloc, *_.http_client, scopes, now_unix_sec)?;
        errdefer fresh.deinit(alloc);
        _.storage.set(alloc, scopes, fresh)?;
        return fresh;
    }

    fn findTokenInfo(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8), force_refresh: bool): TokenInfo! {
        return _.findTokenInfoAt(alloc, scopes, force_refresh, nowUnixSec());
    }

    fn invalidateCache(*_, alloc: std.mem.Allocator, scopes: []const ([]const u8)): ! {
        _.storage.invalidate(alloc, scopes)?;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.http_client.deinit(alloc);
        _.storage.deinit(alloc);
        _.auth_flow.deinit(alloc);
    }
}

pub enum StorageTypeKind: u8 { Memory, Disk }

pub struct AuthenticatorBuilder {
    http_client: HttpClient = HttpClient.initDefault(),
    storage_kind: StorageTypeKind = .Memory,
    disk_path: ([]u8)? = null,
    auth_flow: AuthFlow = AuthFlow{},
    built: bool = false,

    static fn init(auth_flow: AuthFlow, client: HttpClient): AuthenticatorBuilder {
        return AuthenticatorBuilder{ http_client: client, auth_flow: auth_flow };
    }

    fn withHttpClient(*_, client: HttpClient): *AuthenticatorBuilder { _.http_client = client; return _; }
    fn withTimeoutMs(*_, timeout_ms: u64): *AuthenticatorBuilder { _.http_client.setTimeoutMs(timeout_ms); return _; }

    fn persistTokensToDisk(*_, alloc: std.mem.Allocator, path: []const u8): (*AuthenticatorBuilder)! {
        if (old := _.disk_path) unsafe { alloc.free(old); }
        _.disk_path = unsafe { alloc.dupe(u8, path) }?;
        _.storage_kind = .Disk;
        return _;
    }

    fn withDeviceFlowDelegate(*_, alloc: std.mem.Allocator, delegate: DeviceFlowDelegate): *AuthenticatorBuilder {
        if (_.auth_flow.kind == .DeviceFlow) {
            _.auth_flow.device.flow_delegate.deinit(alloc);
            _.auth_flow.device.flow_delegate = delegate;
        }
        return _;
    }

    fn withInstalledFlowDelegate(*_, alloc: std.mem.Allocator, delegate: InstalledFlowDelegate): *AuthenticatorBuilder {
        if (_.auth_flow.kind == .InstalledFlow) {
            _.auth_flow.installed.flow_delegate.deinit(alloc);
            _.auth_flow.installed.flow_delegate = delegate;
        }
        return _;
    }

    fn forceAccountSelection(*_, force: bool): *AuthenticatorBuilder {
        if (_.auth_flow.kind == .InstalledFlow) _.auth_flow.installed.force_account_selection = force;
        return _;
    }

    fn requestIdToken(*_): *AuthenticatorBuilder {
        if (_.auth_flow.kind == .ServiceAccountImpersonationFlow) _.auth_flow.impersonation.setRequestIdToken();
        return _;
    }

    fn build(*_, alloc: std.mem.Allocator): Authenticator! {
        let storage = TokenStorage.initMemory();
        if (_.storage_kind == .Disk) {
            if (p := _.disk_path) storage = TokenStorage.initDisk(alloc, p)?;
        }
        _.built = true;
        return Authenticator{ http_client: _.http_client, storage: storage, auth_flow: _.auth_flow };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.disk_path) { unsafe { alloc.free(p); } _.disk_path = null; }
        if (!_.built) { _.http_client.deinit(alloc); _.auth_flow.deinit(alloc); }
    }
}

pub struct InstalledFlowAuthenticator {
    static fn builder(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod): AuthenticatorBuilder {
        return InstalledFlowAuthenticator.withClient(app_secret, method, HttpClient.initDefault());
    }
    static fn withClient(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod, client: HttpClient): AuthenticatorBuilder {
        return AuthenticatorBuilder.init(AuthFlow.fromInstalled(InstalledFlow.init(app_secret, method)), client);
    }
}

pub struct DeviceFlowAuthenticator {
    static fn builder(alloc: std.mem.Allocator, app_secret: ApplicationSecret): AuthenticatorBuilder! {
        return DeviceFlowAuthenticator.withClient(alloc, app_secret, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, app_secret: ApplicationSecret, client: HttpClient): AuthenticatorBuilder! {
        return AuthenticatorBuilder.init(AuthFlow.fromDevice(DeviceFlow.init(alloc, app_secret)?), client);
    }
}

pub struct ServiceAccountAuthenticator {
    static fn builder(alloc: std.mem.Allocator, key: ServiceAccountKey): AuthenticatorBuilder! {
        return ServiceAccountAuthenticator.withClient(alloc, key, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, key: ServiceAccountKey, client: HttpClient): AuthenticatorBuilder! {
        let opts = ServiceAccountFlowOpts.fromKey(key);
        defer opts.deinit(alloc);
        return AuthenticatorBuilder.init(AuthFlow.fromServiceAccount(ServiceAccountFlow.init(alloc, *opts)?), client);
    }
    static fn withClientAndSubject(alloc: std.mem.Allocator, key: ServiceAccountKey, subject: []const u8, client: HttpClient): AuthenticatorBuilder! {
        let opts = ServiceAccountFlowOpts.fromKey(key);
        defer opts.deinit(alloc);
        opts.setSubject(alloc, subject)?;
        return AuthenticatorBuilder.init(AuthFlow.fromServiceAccount(ServiceAccountFlow.init(alloc, *opts)?), client);
    }
}

pub struct ServiceAccountImpersonationAuthenticator {
    static fn builder(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, email: []const u8): AuthenticatorBuilder! {
        return ServiceAccountImpersonationAuthenticator.withClient(alloc, secret, email, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, email: []const u8, client: HttpClient): AuthenticatorBuilder! {
        return AuthenticatorBuilder.init(AuthFlow.fromImpersonation(ServiceAccountImpersonationFlow.init(alloc, secret, email)?), client);
    }
}

pub struct ApplicationDefaultCredentialsAuthenticator {
    static fn fromEnvironment(alloc: std.mem.Allocator): AdcDiscoveryResult! { return discoverAdcFromEnvironment(alloc); }
    static fn builder(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts): AuthenticatorBuilder! {
        return ApplicationDefaultCredentialsAuthenticator.withClient(alloc, opts, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts, client: HttpClient): AuthenticatorBuilder! {
        return AuthenticatorBuilder.init(AuthFlow.fromAdc(ApplicationDefaultCredentialsFlow.init(alloc, opts)?), client);
    }
}

pub struct AuthorizedUserAuthenticator {
    static fn builder(alloc: std.mem.Allocator, secret: AuthorizedUserSecret): AuthenticatorBuilder! {
        return AuthorizedUserAuthenticator.withClient(alloc, secret, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, client: HttpClient): AuthenticatorBuilder! {
        return AuthenticatorBuilder.init(AuthFlow.fromAuthorizedUser(AuthorizedUserFlow.init(alloc, secret)?), client);
    }
}

pub struct ExternalAccountAuthenticator {
    static fn builder(secret: ExternalAccountSecret): AuthenticatorBuilder {
        return ExternalAccountAuthenticator.withClient(secret, HttpClient.initDefault());
    }
    static fn withClient(secret: ExternalAccountSecret, client: HttpClient): AuthenticatorBuilder {
        return AuthenticatorBuilder.init(AuthFlow.fromExternalAccount(ExternalAccountFlow.init(secret)), client);
    }
}

pub struct AccessTokenAuthenticator {
    static fn builder(alloc: std.mem.Allocator, access_token: []const u8): AuthenticatorBuilder! {
        return AccessTokenAuthenticator.withClient(alloc, access_token, HttpClient.initDefault());
    }
    static fn withClient(alloc: std.mem.Allocator, access_token: []const u8, client: HttpClient): AuthenticatorBuilder! {
        return AuthenticatorBuilder.init(AuthFlow.fromAccessToken(AccessTokenFlow.init(alloc, access_token)?), client);
    }
}
