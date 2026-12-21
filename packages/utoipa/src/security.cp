// Implements OpenAPI Security Requirement and Security Scheme Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/security.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Extensions, Deprecated, JsonWriter, optStrEql, optExtensionsEql } from "./extensions.cp";

// ============================================================================
// SecurityRequirement
// ============================================================================

/// Single scheme-to-scopes entry inside a `SecurityRequirement`.
pub struct SecurityRequirementEntry {
    pub name: []const u8 = "",
    pub scopes: std.ArrayListUnmanaged([]const u8) = .empty,
}

/// OpenAPI Security Requirement Object holding required security scheme names and scopes.
pub struct SecurityRequirement {
    pub entries: std.ArrayListUnmanaged(SecurityRequirementEntry) = .empty,

    /// Construct an empty `SecurityRequirement` (makes security optional when added to a list).
    pub static fn defaultValue(): SecurityRequirement {
        return SecurityRequirement {};
    }

    /// Construct a new `SecurityRequirement` with a scheme name and required scopes.
    pub static fn new(alloc: std.mem.Allocator, name: []const u8, scopes: []const []const u8): !SecurityRequirement {
        let req = SecurityRequirement {};
        try req.insert(alloc, name, scopes);
        return req;
    }

    /// Release all internal memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].scopes.deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    /// Insert or replace a scheme requirement in place.
    pub fn insert(*_, alloc: std.mem.Allocator, name: []const u8, scopes: []const []const u8): !void {
        let list = ManagedVec<[]const u8>.init(alloc);
        for (s of scopes) {
            try list.push(s);
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.entries.items[i].scopes.deinit(alloc);
                _.entries.items[i].scopes = list;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, SecurityRequirementEntry {
            name: name,
            scopes: list,
        });
    }

    /// Chainable method to add another security scheme requirement.
    pub fn add(alloc: std.mem.Allocator, name: []const u8, scopes: []const []const u8): !SecurityRequirement {
        let next = SecurityRequirement { entries: _.entries };
        try next.insert(alloc, name, scopes);
        return next;
    }

    /// Look up scopes for a scheme name.
    pub fn getScopes(name: []const u8): ([]const []const u8)? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.name, name)) return entry.scopes.items;
        }
        return null;
    }

    /// Equality comparison against another `SecurityRequirement`.
    pub fn eql(other: SecurityRequirement): bool {
        if (_.entries.items.len != other.entries.items.len) return false;
        for (entry of _.entries.items) {
            const other_scopes = other.getScopes(entry.name) ?? return false;
            if (entry.scopes.items.len != other_scopes.len) return false;
            let i: usize = 0;
            while (i < entry.scopes.items.len) {
                if (!std.mem.eql(u8, entry.scopes.items[i], other_scopes[i])) return false;
                i += 1;
            }
        }
        return true;
    }

    /// Write this `SecurityRequirement` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        for (entry of _.entries.items) {
            try w.writeFieldKey(&first, entry.name);
            try w.writeStringSlice(entry.scopes.items);
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

// ============================================================================
// Scopes
// ============================================================================

/// Single scope key-description entry inside OAuth2 `Scopes`.
pub struct ScopeEntry {
    pub scope: []const u8 = "",
    pub description: []const u8 = "",
}

/// OAuth2 flow scopes map defining required permissions and their descriptions.
pub struct Scopes {
    pub entries: std.ArrayListUnmanaged(ScopeEntry) = .empty,

    /// Construct an empty `Scopes` map.
    pub static fn new(): Scopes {
        return Scopes {};
    }

    /// Construct `Scopes` containing a single scope and description.
    pub static fn one(alloc: std.mem.Allocator, scope: []const u8, description: []const u8): !Scopes {
        let s = Scopes.new();
        try s.insert(alloc, scope, description);
        return s;
    }

    /// Construct `Scopes` from a slice of `ScopeEntry`.
    pub static fn fromSlice(alloc: std.mem.Allocator, items_slice: []const ScopeEntry): !Scopes {
        let s = Scopes.new();
        for (item of items_slice) {
            try s.insert(alloc, item.scope, item.description);
        }
        return s;
    }

    /// Release internal memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Insert or update a scope entry.
    pub fn insert(*_, alloc: std.mem.Allocator, scope: []const u8, description: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].scope, scope)) {
                _.entries.items[i].description = description;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, ScopeEntry {
            scope: scope,
            description: description,
        });
    }

    /// Look up description for a scope name.
    pub fn get(scope: []const u8): ([]const u8)? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.scope, scope)) return entry.description;
        }
        return null;
    }

    /// Equality comparison against another `Scopes`.
    pub fn eql(other: Scopes): bool {
        if (_.entries.items.len != other.entries.items.len) return false;
        for (entry of _.entries.items) {
            const desc = other.get(entry.scope) ?? return false;
            if (!std.mem.eql(u8, entry.description, desc)) return false;
        }
        return true;
    }

    /// Write `"scopes": { ... }` field into an enclosing flow JSON object.
    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        try w.writeFieldKey(first, "scopes");
        try w.beginObject();
        let sf = true;
        for (entry of _.entries.items) {
            try w.writeFieldKey(&sf, entry.scope);
            try w.writeString(entry.description);
        }
        try w.endObject(!sf);
    }
}

// ============================================================================
// OAuth2 Flow Types (Implicit, AuthorizationCode, DeviceAuthorization, Password, ClientCredentials)
// ============================================================================

/// Implicit OAuth2 flow configuration.
pub struct Implicit {
    pub authorization_url: []const u8 = "",
    pub refresh_url: ([]const u8)? = null,
    pub scopes: Scopes = .{},
    pub extensions: Extensions? = null,

    /// Construct a new `Implicit` flow with authorization URL and scopes.
    pub static fn new(authorization_url: []const u8, scopes: Scopes): Implicit {
        return Implicit {
            authorization_url: authorization_url,
            refresh_url: null,
            scopes: scopes,
            extensions: null,
        };
    }

    /// Construct a new `Implicit` flow with authorization URL, scopes, and refresh URL.
    pub static fn withRefreshUrl(authorization_url: []const u8, scopes: Scopes, refresh_url: []const u8): Implicit {
        return Implicit {
            authorization_url: authorization_url,
            refresh_url: refresh_url,
            scopes: scopes,
            extensions: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scopes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: Implicit): bool {
        return std.mem.eql(u8, _.authorization_url, other.authorization_url) and
            optStrEql(_.refresh_url, other.refresh_url) and
            _.scopes.eql(other.scopes) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "authorizationUrl");
        try w.writeString(_.authorization_url);
        try w.writeOptStringField(&first, "refreshUrl", _.refresh_url);
        try _.scopes.writeFlattenedJson(w, &first);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Authorization Code OAuth2 flow configuration.
pub struct AuthorizationCode {
    pub authorization_url: []const u8 = "",
    pub token_url: []const u8 = "",
    pub refresh_url: ([]const u8)? = null,
    pub scopes: Scopes = .{},
    pub extensions: Extensions? = null,

    /// Construct a new `AuthorizationCode` flow.
    pub static fn new(authorization_url: []const u8, token_url: []const u8, scopes: Scopes): AuthorizationCode {
        return AuthorizationCode {
            authorization_url: authorization_url,
            token_url: token_url,
            refresh_url: null,
            scopes: scopes,
            extensions: null,
        };
    }

    /// Construct a new `AuthorizationCode` flow with refresh URL.
    pub static fn withRefreshUrl(authorization_url: []const u8, token_url: []const u8, scopes: Scopes, refresh_url: []const u8): AuthorizationCode {
        return AuthorizationCode {
            authorization_url: authorization_url,
            token_url: token_url,
            refresh_url: refresh_url,
            scopes: scopes,
            extensions: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scopes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: AuthorizationCode): bool {
        return std.mem.eql(u8, _.authorization_url, other.authorization_url) and
            std.mem.eql(u8, _.token_url, other.token_url) and
            optStrEql(_.refresh_url, other.refresh_url) and
            _.scopes.eql(other.scopes) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "authorizationUrl");
        try w.writeString(_.authorization_url);
        try w.writeFieldKey(&first, "tokenUrl");
        try w.writeString(_.token_url);
        try w.writeOptStringField(&first, "refreshUrl", _.refresh_url);
        try _.scopes.writeFlattenedJson(w, &first);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Device Authorization OAuth2 flow configuration (OpenAPI 3.2).
pub struct DeviceAuthorization {
    pub device_authorization_url: []const u8 = "",
    pub token_url: []const u8 = "",
    pub refresh_url: ([]const u8)? = null,
    pub scopes: Scopes = .{},
    pub extensions: Extensions? = null,

    /// Construct a new `DeviceAuthorization` flow.
    pub static fn new(device_authorization_url: []const u8, token_url: []const u8, scopes: Scopes): DeviceAuthorization {
        return DeviceAuthorization {
            device_authorization_url: device_authorization_url,
            token_url: token_url,
            refresh_url: null,
            scopes: scopes,
            extensions: null,
        };
    }

    /// Construct a new `DeviceAuthorization` flow with refresh URL.
    pub static fn withRefreshUrl(device_authorization_url: []const u8, token_url: []const u8, scopes: Scopes, refresh_url: []const u8): DeviceAuthorization {
        return DeviceAuthorization {
            device_authorization_url: device_authorization_url,
            token_url: token_url,
            refresh_url: refresh_url,
            scopes: scopes,
            extensions: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scopes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: DeviceAuthorization): bool {
        return std.mem.eql(u8, _.device_authorization_url, other.device_authorization_url) and
            std.mem.eql(u8, _.token_url, other.token_url) and
            optStrEql(_.refresh_url, other.refresh_url) and
            _.scopes.eql(other.scopes) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "deviceAuthorizationUrl");
        try w.writeString(_.device_authorization_url);
        try w.writeFieldKey(&first, "tokenUrl");
        try w.writeString(_.token_url);
        try w.writeOptStringField(&first, "refreshUrl", _.refresh_url);
        try _.scopes.writeFlattenedJson(w, &first);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Password OAuth2 flow configuration.
pub struct Password {
    pub token_url: []const u8 = "",
    pub refresh_url: ([]const u8)? = null,
    pub scopes: Scopes = .{},
    pub extensions: Extensions? = null,

    /// Construct a new `Password` flow.
    pub static fn new(token_url: []const u8, scopes: Scopes): Password {
        return Password {
            token_url: token_url,
            refresh_url: null,
            scopes: scopes,
            extensions: null,
        };
    }

    /// Construct a new `Password` flow with refresh URL.
    pub static fn withRefreshUrl(token_url: []const u8, scopes: Scopes, refresh_url: []const u8): Password {
        return Password {
            token_url: token_url,
            refresh_url: refresh_url,
            scopes: scopes,
            extensions: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scopes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: Password): bool {
        return std.mem.eql(u8, _.token_url, other.token_url) and
            optStrEql(_.refresh_url, other.refresh_url) and
            _.scopes.eql(other.scopes) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "tokenUrl");
        try w.writeString(_.token_url);
        try w.writeOptStringField(&first, "refreshUrl", _.refresh_url);
        try _.scopes.writeFlattenedJson(w, &first);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Client Credentials OAuth2 flow configuration.
pub struct ClientCredentials {
    pub token_url: []const u8 = "",
    pub refresh_url: ([]const u8)? = null,
    pub scopes: Scopes = .{},
    pub extensions: Extensions? = null,

    /// Construct a new `ClientCredentials` flow.
    pub static fn new(token_url: []const u8, scopes: Scopes): ClientCredentials {
        return ClientCredentials {
            token_url: token_url,
            refresh_url: null,
            scopes: scopes,
            extensions: null,
        };
    }

    /// Construct a new `ClientCredentials` flow with refresh URL.
    pub static fn withRefreshUrl(token_url: []const u8, scopes: Scopes, refresh_url: []const u8): ClientCredentials {
        return ClientCredentials {
            token_url: token_url,
            refresh_url: refresh_url,
            scopes: scopes,
            extensions: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scopes.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: ClientCredentials): bool {
        return std.mem.eql(u8, _.token_url, other.token_url) and
            optStrEql(_.refresh_url, other.refresh_url) and
            _.scopes.eql(other.scopes) and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "tokenUrl");
        try w.writeString(_.token_url);
        try w.writeOptStringField(&first, "refreshUrl", _.refresh_url);
        try _.scopes.writeFlattenedJson(w, &first);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }
}

/// Discriminant for `Flow` variants.
pub enum FlowKind {
    Implicit,
    Password,
    ClientCredentials,
    AuthorizationCode,
    DeviceAuthorization,
}

/// OAuth2 flow configuration object.
pub struct Flow {
    pub kind: FlowKind = FlowKind.Implicit,
    pub implicit: Implicit = .{},
    pub password: Password = .{},
    pub client_credentials: ClientCredentials = .{},
    pub authorization_code: AuthorizationCode = .{},
    pub device_authorization: DeviceAuthorization = .{},

    pub static fn fromImplicit(v: Implicit): Flow {
        return Flow { kind: FlowKind.Implicit, implicit: v };
    }

    pub static fn fromPassword(v: Password): Flow {
        return Flow { kind: FlowKind.Password, password: v };
    }

    pub static fn fromClientCredentials(v: ClientCredentials): Flow {
        return Flow { kind: FlowKind.ClientCredentials, client_credentials: v };
    }

    pub static fn fromAuthorizationCode(v: AuthorizationCode): Flow {
        return Flow { kind: FlowKind.AuthorizationCode, authorization_code: v };
    }

    pub static fn fromDeviceAuthorization(v: DeviceAuthorization): Flow {
        return Flow { kind: FlowKind.DeviceAuthorization, device_authorization: v };
    }

    /// Return the OpenAPI JSON map key name for this flow type.
    pub fn getTypeAsStr(): []const u8 {
        return switch (_.kind) {
            .Implicit => "implicit",
            .Password => "password",
            .ClientCredentials => "clientCredentials",
            .AuthorizationCode => "authorizationCode",
            .DeviceAuthorization => "deviceAuthorization",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Implicit => _.implicit.deinit(alloc),
            .Password => _.password.deinit(alloc),
            .ClientCredentials => _.client_credentials.deinit(alloc),
            .AuthorizationCode => _.authorization_code.deinit(alloc),
            .DeviceAuthorization => _.device_authorization.deinit(alloc),
        }
    }

    pub fn eql(other: Flow): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Implicit => _.implicit.eql(other.implicit),
            .Password => _.password.eql(other.password),
            .ClientCredentials => _.client_credentials.eql(other.client_credentials),
            .AuthorizationCode => _.authorization_code.eql(other.authorization_code),
            .DeviceAuthorization => _.device_authorization.eql(other.device_authorization),
        };
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Implicit => try _.implicit.writeJson(w),
            .Password => try _.password.writeJson(w),
            .ClientCredentials => try _.client_credentials.writeJson(w),
            .AuthorizationCode => try _.authorization_code.writeJson(w),
            .DeviceAuthorization => try _.device_authorization.writeJson(w),
        }
    }
}

// ============================================================================
// OAuth2
// ============================================================================

/// Named flow entry in `OAuth2.flows`.
pub struct FlowEntry {
    pub key: []const u8 = "",
    pub flow: Flow = .{},
}

/// OAuth2 configuration for `SecurityScheme`.
pub struct OAuth2 {
    pub flows: std.ArrayListUnmanaged(FlowEntry) = .empty,
    pub oauth2_metadata_url: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub extensions: Extensions? = null,

    /// Construct a new `OAuth2` security scheme from a slice of `Flow` values.
    pub static fn new(alloc: std.mem.Allocator, flows_slice: []const Flow): !OAuth2 {
        let out = OAuth2 {};
        for (f of flows_slice) {
            try out.addFlow(alloc, f);
        }
        return out;
    }

    /// Construct a new `OAuth2` security scheme with description.
    pub static fn withDescription(alloc: std.mem.Allocator, flows_slice: []const Flow, description: []const u8): !OAuth2 {
        let out = try OAuth2.new(alloc, flows_slice);
        out.description = description;
        return out;
    }

    /// Add or replace a flow by its type key.
    pub fn addFlow(*_, alloc: std.mem.Allocator, flow: Flow): !void {
        const key = flow.getTypeAsStr();
        let i: usize = 0;
        while (i < _.flows.items.len) {
            if (std.mem.eql(u8, _.flows.items[i].key, key)) {
                _.flows.items[i].flow = flow;
                return;
            }
            i += 1;
        }
        try _.flows.append(alloc, FlowEntry { key: key, flow: flow });
    }

    /// Set OAuth2 authorization server metadata URL.
    pub fn withMetadataUrl(url_val: []const u8): OAuth2 {
        let next = OAuth2 { flows: _.flows, oauth2_metadata_url: _.oauth2_metadata_url, description: _.description, deprecated: _.deprecated, extensions: _.extensions };
        next.oauth2_metadata_url = url_val;
        return next;
    }

    /// Set deprecated status.
    pub fn withDeprecated(dep: Deprecated?): OAuth2 {
        let next = OAuth2 { flows: _.flows, oauth2_metadata_url: _.oauth2_metadata_url, description: _.description, deprecated: _.deprecated, extensions: _.extensions };
        next.deprecated = dep;
        return next;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.flows.items.len) {
            _.flows.items[i].flow.deinit(alloc);
            i += 1;
        }
        _.flows.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn getFlow(key: []const u8): Flow? {
        for (entry of _.flows.items) {
            if (std.mem.eql(u8, entry.key, key)) return entry.flow;
        }
        return null;
    }

    pub fn eql(other: OAuth2): bool {
        if (_.flows.items.len != other.flows.items.len) return false;
        for (entry of _.flows.items) {
            const other_flow = other.getFlow(entry.key) ?? return false;
            if (!entry.flow.eql(other_flow)) return false;
        }
        return optStrEql(_.oauth2_metadata_url, other.oauth2_metadata_url) and
            optStrEql(_.description, other.description) and
            _.deprecated == other.deprecated and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        try w.writeFieldKey(first, "flows");
        try w.beginObject();
        let ff = true;
        for (entry of _.flows.items) {
            try w.writeFieldKey(&ff, entry.key);
            try entry.flow.writeJson(w);
        }
        try w.endObject(!ff);
        try w.writeOptStringField(first, "oauth2MetadataUrl", _.oauth2_metadata_url);
        try w.writeOptStringField(first, "description", _.description);
        if (dep := _.deprecated) {
            try w.writeFieldKey(first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, first);
    }
}

// ============================================================================
// OpenIdConnect, Http, ApiKey, MutualTls, SecurityScheme
// ============================================================================

/// OpenID Connect `SecurityScheme`.
pub struct OpenIdConnect {
    pub open_id_connect_url: []const u8 = "",
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub extensions: Extensions? = null,

    pub static fn new(open_id_connect_url: []const u8): OpenIdConnect {
        return OpenIdConnect { open_id_connect_url: open_id_connect_url };
    }

    pub static fn withDescription(open_id_connect_url: []const u8, description: []const u8): OpenIdConnect {
        return OpenIdConnect {
            open_id_connect_url: open_id_connect_url,
            description: description,
        };
    }

    pub fn withDeprecated(dep: Deprecated?): OpenIdConnect {
        let next = OpenIdConnect { open_id_connect_url: _.open_id_connect_url, description: _.description, deprecated: _.deprecated, extensions: _.extensions };
        next.deprecated = dep;
        return next;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: OpenIdConnect): bool {
        return std.mem.eql(u8, _.open_id_connect_url, other.open_id_connect_url) and
            optStrEql(_.description, other.description) and
            _.deprecated == other.deprecated and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        try w.writeFieldKey(first, "openIdConnectUrl");
        try w.writeString(_.open_id_connect_url);
        try w.writeOptStringField(first, "description", _.description);
        if (dep := _.deprecated) {
            try w.writeFieldKey(first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, first);
    }
}

/// HTTP authorization schemes per RFC 7235 / IANA registry.
pub enum HttpAuthScheme {
    Basic,
    Bearer,
    Digest,
    Hoba,
    Mutual,
    Negotiate,
    OAuth,
    ScramSha1,
    ScramSha256,
    Vapid,

    pub static fn defaultValue(): HttpAuthScheme {
        return HttpAuthScheme.Basic;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Basic => "basic",
            .Bearer => "bearer",
            .Digest => "digest",
            .Hoba => "hoba",
            .Mutual => "mutual",
            .Negotiate => "negotiate",
            .OAuth => "oauth",
            .ScramSha1 => "scram-sha-1",
            .ScramSha256 => "scram-sha-256",
            .Vapid => "vapid",
        };
    }
}

/// HTTP authentication `SecurityScheme`.
pub struct Http {
    pub scheme: HttpAuthScheme = HttpAuthScheme.Basic,
    pub bearer_format: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub extensions: Extensions? = null,

    pub static fn new(scheme: HttpAuthScheme): Http {
        return Http { scheme: scheme };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: Http): bool {
        return _.scheme == other.scheme and
            optStrEql(_.bearer_format, other.bearer_format) and
            optStrEql(_.description, other.description) and
            _.deprecated == other.deprecated and
            optExtensionsEql(_.extensions, other.extensions);
    }

    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        try w.writeFieldKey(first, "scheme");
        try w.writeString(_.scheme.asStr());
        try w.writeOptStringField(first, "bearerFormat", _.bearer_format);
        try w.writeOptStringField(first, "description", _.description);
        if (dep := _.deprecated) {
            try w.writeFieldKey(first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, first);
    }
}

/// Builder for `Http` security scheme.
pub struct HttpBuilder {
    pub inner: Http = .{},

    pub static fn new(): HttpBuilder {
        return HttpBuilder {};
    }

    pub fn scheme(s: HttpAuthScheme): HttpBuilder {
        let next = HttpBuilder { inner: _.inner };
        next.inner.scheme = s;
        return next;
    }

    /// Set informative bearer format (only applied when `scheme == HttpAuthScheme.Bearer`).
    pub fn bearerFormat(fmt_val: []const u8): HttpBuilder {
        let next = HttpBuilder { inner: _.inner };
        if (next.inner.scheme == HttpAuthScheme.Bearer) {
            next.inner.bearer_format = fmt_val;
        }
        return next;
    }

    pub fn description(desc: ([]const u8)?): HttpBuilder {
        let next = HttpBuilder { inner: _.inner };
        next.inner.description = desc;
        return next;
    }

    pub fn deprecated(dep: Deprecated?): HttpBuilder {
        let next = HttpBuilder { inner: _.inner };
        next.inner.deprecated = dep;
        return next;
    }

    pub fn extensions(ext: Extensions?): HttpBuilder {
        let next = HttpBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Http {
        return _.inner;
    }
}

/// Location of an `ApiKey` security scheme.
pub enum ApiKeyLocation {
    Header,
    Query,
    Cookie,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Header => "header",
            .Query => "query",
            .Cookie => "cookie",
        };
    }
}

/// Value object for `ApiKey`.
pub struct ApiKeyValue {
    pub name: []const u8 = "",
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub extensions: Extensions? = null,

    pub static fn new(name: []const u8): ApiKeyValue {
        return ApiKeyValue { name: name };
    }

    pub static fn withDescription(name: []const u8, description: []const u8): ApiKeyValue {
        return ApiKeyValue { name: name, description: description };
    }

    pub fn withDeprecated(dep: Deprecated?): ApiKeyValue {
        let next = ApiKeyValue { name: _.name, description: _.description, deprecated: _.deprecated, extensions: _.extensions };
        next.deprecated = dep;
        return next;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: ApiKeyValue): bool {
        return std.mem.eql(u8, _.name, other.name) and
            optStrEql(_.description, other.description) and
            _.deprecated == other.deprecated and
            optExtensionsEql(_.extensions, other.extensions);
    }
}

/// API key authentication `SecurityScheme`.
pub struct ApiKey {
    pub location: ApiKeyLocation = ApiKeyLocation.Header,
    pub value: ApiKeyValue = .{},

    pub static fn header(v: ApiKeyValue): ApiKey {
        return ApiKey { location: ApiKeyLocation.Header, value: v };
    }

    pub static fn query(v: ApiKeyValue): ApiKey {
        return ApiKey { location: ApiKeyLocation.Query, value: v };
    }

    pub static fn cookie(v: ApiKeyValue): ApiKey {
        return ApiKey { location: ApiKeyLocation.Cookie, value: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }

    pub fn eql(other: ApiKey): bool {
        return _.location == other.location and _.value.eql(other.value);
    }

    pub fn writeFlattenedJson(w: *JsonWriter, first: *bool): !void {
        try w.writeFieldKey(first, "in");
        try w.writeString(_.location.asStr());
        try w.writeFieldKey(first, "name");
        try w.writeString(_.value.name);
        try w.writeOptStringField(first, "description", _.value.description);
        if (dep := _.value.deprecated) {
            try w.writeFieldKey(first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (ext := _.value.extensions) try ext.writeFlattenedJson(w, first);
    }
}

/// Mutual TLS authentication configuration (OpenAPI 3.1+).
pub struct MutualTls {
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub extensions: Extensions? = null,

    pub static fn new(description: ([]const u8)?): MutualTls {
        return MutualTls { description: description };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn eql(other: MutualTls): bool {
        return optStrEql(_.description, other.description) and
            _.deprecated == other.deprecated and
            optExtensionsEql(_.extensions, other.extensions);
    }
}

/// Discriminant for `SecurityScheme` variants.
pub enum SecuritySchemeKind {
    OAuth2,
    ApiKey,
    Http,
    OpenIdConnect,
    MutualTls,
}

/// OpenAPI Security Scheme Object for path operations and components.
pub struct SecurityScheme {
    pub kind: SecuritySchemeKind = SecuritySchemeKind.Http,
    pub oauth2: OAuth2 = .{},
    pub api_key: ApiKey = .{},
    pub http: Http = .{},
    pub open_id_connect: OpenIdConnect = .{},
    pub mutual_tls: MutualTls = .{},

    pub static fn fromOAuth2(v: OAuth2): SecurityScheme {
        return SecurityScheme { kind: SecuritySchemeKind.OAuth2, oauth2: v };
    }

    pub static fn fromApiKey(v: ApiKey): SecurityScheme {
        return SecurityScheme { kind: SecuritySchemeKind.ApiKey, api_key: v };
    }

    pub static fn fromHttp(v: Http): SecurityScheme {
        return SecurityScheme { kind: SecuritySchemeKind.Http, http: v };
    }

    pub static fn fromOpenIdConnect(v: OpenIdConnect): SecurityScheme {
        return SecurityScheme { kind: SecuritySchemeKind.OpenIdConnect, open_id_connect: v };
    }

    pub static fn fromMutualTls(v: MutualTls): SecurityScheme {
        return SecurityScheme { kind: SecuritySchemeKind.MutualTls, mutual_tls: v };
    }

    /// Return the OpenAPI `"type"` tag string for this security scheme.
    pub fn typeTag(): []const u8 {
        return switch (_.kind) {
            .OAuth2 => "oauth2",
            .ApiKey => "apiKey",
            .Http => "http",
            .OpenIdConnect => "openIdConnect",
            .MutualTls => "mutualTLS",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .OAuth2 => _.oauth2.deinit(alloc),
            .ApiKey => _.api_key.deinit(alloc),
            .Http => _.http.deinit(alloc),
            .OpenIdConnect => _.open_id_connect.deinit(alloc),
            .MutualTls => _.mutual_tls.deinit(alloc),
        }
    }

    pub fn eql(other: SecurityScheme): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .OAuth2 => _.oauth2.eql(other.oauth2),
            .ApiKey => _.api_key.eql(other.api_key),
            .Http => _.http.eql(other.http),
            .OpenIdConnect => _.open_id_connect.eql(other.open_id_connect),
            .MutualTls => _.mutual_tls.eql(other.mutual_tls),
        };
    }

    /// Write this `SecurityScheme` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "type");
        try w.writeString(_.typeTag());
        switch (_.kind) {
            .OAuth2 => try _.oauth2.writeFlattenedJson(w, &first),
            .ApiKey => try _.api_key.writeFlattenedJson(w, &first),
            .Http => try _.http.writeFlattenedJson(w, &first),
            .OpenIdConnect => try _.open_id_connect.writeFlattenedJson(w, &first),
            .MutualTls => {
                try w.writeOptStringField(&first, "description", _.mutual_tls.description);
                if (dep := _.mutual_tls.deprecated) {
                    try w.writeFieldKey(&first, "deprecated");
                    try w.writeBool(dep.asBool());
                }
                if (ext := _.mutual_tls.extensions) {
                    try ext.writeFlattenedJson(w, &first);
                }
            },
        }
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}
