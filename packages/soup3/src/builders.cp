// packages/soup3/src/builders.cp — libsoup3 Fluent Builders (SessionBuilder, ServerBuilder, MessageBuilder, CacheBuilder, etc.)

const std = @import("std");
import {
    CacheType,
    CookieJarAcceptPolicy,
    HTTPVersion,
    LoggerLogLevel,
    MessageFlags,
    MessagePriority,
    SameSitePolicy,
    WebsocketConnectionType,
    SoupErr,
} from "./enums_flags.cp";
import { Uri } from "./uri_functions.cp";
import { Cookie, CookieJar } from "./cookie.cp";
import { Auth, AuthDomain } from "./auth.cp";
import { HSTSPolicy, HSTSEnforcer, Cache, Logger } from "./hsts_cache_logger.cp";
import { SoupMessage } from "./message.cp";
import { Session, Server, SessionFeatureKind } from "./session_server.cp";
import { WebsocketConnection } from "./websocket.cp";

pub struct SessionBuilder {
    pub user_agent: []const u8;
    pub accept_language: []const u8;
    pub accept_language_auto: bool;
    pub timeout_secs: u32;
    pub idle_timeout_secs: u32;
    pub max_conns: u32;
    pub max_conns_per_host: u32;
    pub features_mask: u32;
    pub cookie_accept_policy: CookieJarAcceptPolicy;
    pub logger_level: LoggerLogLevel;
    pub logger_max_body: i32;
    pub cache_type: CacheType;
    pub cache_max_size: u64;

    pub static fn init(): SessionBuilder {
        return SessionBuilder {
            user_agent: "libsoup3-cp/0.9.0",
            accept_language: "en-US,en;q=0.9",
            accept_language_auto: false,
            timeout_secs: 60,
            idle_timeout_secs: 60,
            max_conns: 10,
            max_conns_per_host: 2,
            features_mask: 0x1F,
            cookie_accept_policy: CookieJarAcceptPolicy.Always,
            logger_level: LoggerLogLevel.None,
            logger_max_body: -1,
            cache_type: CacheType.SingleUser,
            cache_max_size: 1024 * 1024,
        };
    }

    pub fn userAgent(*_, ua: []const u8): *SessionBuilder {
        _.user_agent = ua;
        return _;
    }

    pub fn acceptLanguage(*_, lang: []const u8): *SessionBuilder {
        _.accept_language = lang;
        return _;
    }

    pub fn acceptLanguageAuto(*_, enabled: bool): *SessionBuilder {
        _.accept_language_auto = enabled;
        return _;
    }

    pub fn timeout(*_, secs: u32): *SessionBuilder {
        _.timeout_secs = secs;
        return _;
    }

    pub fn idleTimeout(*_, secs: u32): *SessionBuilder {
        _.idle_timeout_secs = secs;
        return _;
    }

    pub fn maxConns(*_, n: u32): *SessionBuilder {
        _.max_conns = n;
        return _;
    }

    pub fn maxConnsPerHost(*_, n: u32): *SessionBuilder {
        _.max_conns_per_host = n;
        return _;
    }

    pub fn enableFeature(*_, kind: SessionFeatureKind): *SessionBuilder {
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(@intFromEnum(kind)));
        _.features_mask = _.features_mask | bit;
        return _;
    }

    pub fn disableFeature(*_, kind: SessionFeatureKind): *SessionBuilder {
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(@intFromEnum(kind)));
        _.features_mask = _.features_mask & (~bit);
        return _;
    }

    pub fn cookieAcceptPolicy(*_, policy: CookieJarAcceptPolicy): *SessionBuilder {
        _.cookie_accept_policy = policy;
        return _;
    }

    pub fn logger(*_, level: LoggerLogLevel, max_body: i32): *SessionBuilder {
        _.logger_level = level;
        _.logger_max_body = max_body;
        return _;
    }

    pub fn cache(*_, cache_type: CacheType, max_size: u64): *SessionBuilder {
        _.cache_type = cache_type;
        _.cache_max_size = max_size;
        return _;
    }

    pub fn build(): Session {
        let s = Session.init();
        s.user_agent = _.user_agent;
        s.accept_language = _.accept_language;
        s.timeout_secs = _.timeout_secs;
        s.idle_timeout_secs = _.idle_timeout_secs;
        s.max_conns = _.max_conns;
        s.max_conns_per_host = _.max_conns_per_host;
        s.features_mask = _.features_mask;
        s.cookie_jar.setAcceptPolicy(_.cookie_accept_policy);
        s.logger = Logger.init(_.logger_level, _.logger_max_body);
        s.cache = Cache.init(_.cache_type, _.cache_max_size);
        return s;
    }
}

pub struct ServerBuilder {
    pub server_header: []const u8;
    pub https_enabled: bool;
    pub raw_paths: bool;

    pub static fn init(): ServerBuilder {
        return ServerBuilder {
            server_header: "libsoup3-cp/0.9.0",
            https_enabled: false,
            raw_paths: false,
        };
    }

    pub fn serverHeader(*_, hdr: []const u8): *ServerBuilder {
        _.server_header = hdr;
        return _;
    }

    pub fn https(*_, enabled: bool): *ServerBuilder {
        _.https_enabled = enabled;
        return _;
    }

    pub fn rawPaths(*_, raw: bool): *ServerBuilder {
        _.raw_paths = raw;
        return _;
    }

    pub fn build(): Server {
        let srv = Server.init();
        srv.server_header = _.server_header;
        srv.https_enabled = _.https_enabled;
        srv.raw_paths = _.raw_paths;
        return srv;
    }
}

pub struct MessageBuilder {
    pub cfg_method: []const u8;
    pub cfg_uri_str: []const u8;
    pub cfg_http_version: HTTPVersion;
    pub cfg_priority: MessagePriority;
    pub cfg_flags: MessageFlags;
    pub cfg_content_type: []const u8;
    pub cfg_body: []const u8;
    pub cfg_is_top_level: bool;

    pub static fn init(method: []const u8, uri_str: []const u8): MessageBuilder {
        return MessageBuilder {
            cfg_method: method,
            cfg_uri_str: uri_str,
            cfg_http_version: HTTPVersion.Http11,
            cfg_priority: MessagePriority.Normal,
            cfg_flags: MessageFlags.empty(),
            cfg_content_type: "",
            cfg_body: "",
            cfg_is_top_level: false,
        };
    }

    pub fn httpVersion(*_, v: HTTPVersion): *MessageBuilder {
        _.cfg_http_version = v;
        return _;
    }

    pub fn priority(*_, p: MessagePriority): *MessageBuilder {
        _.cfg_priority = p;
        return _;
    }

    pub fn flags(*_, f: MessageFlags): *MessageBuilder {
        _.cfg_flags = f;
        return _;
    }

    pub fn bodyBytes(*_, content_type: []const u8, data: []const u8): *MessageBuilder {
        _.cfg_content_type = content_type;
        _.cfg_body = data;
        return _;
    }

    pub fn topLevelNavigation(*_, enabled: bool): *MessageBuilder {
        _.cfg_is_top_level = enabled;
        return _;
    }

    pub fn build(allocator: std.mem.Allocator): !SoupMessage {
        let msg = try SoupMessage.init(allocator, _.cfg_method, _.cfg_uri_str);
        msg.http_version = _.cfg_http_version;
        msg.priority = _.cfg_priority;
        msg.flags = _.cfg_flags;
        msg.is_top_level_navigation = _.cfg_is_top_level;
        if (_.cfg_body.len > 0 || _.cfg_content_type.len > 0) {
            try msg.setRequestBodyBytes(_.cfg_content_type, _.cfg_body);
        }
        return msg;
    }
}

pub struct CookieBuilder {
    pub cfg_name: []const u8;
    pub cfg_value: []const u8;
    pub cfg_domain: []const u8;
    pub cfg_path: []const u8;
    pub cfg_max_age: i32;
    pub cfg_secure: bool;
    pub cfg_http_only: bool;
    pub cfg_same_site: SameSitePolicy;

    pub static fn init(name: []const u8, value: []const u8): CookieBuilder {
        return CookieBuilder {
            cfg_name: name,
            cfg_value: value,
            cfg_domain: "",
            cfg_path: "/",
            cfg_max_age: -1,
            cfg_secure: false,
            cfg_http_only: false,
            cfg_same_site: SameSitePolicy.Lax,
        };
    }

    pub fn domain(*_, d: []const u8): *CookieBuilder { _.cfg_domain = d; return _; }
    pub fn path(*_, p: []const u8): *CookieBuilder { _.cfg_path = p; return _; }
    pub fn maxAge(*_, secs: i32): *CookieBuilder { _.cfg_max_age = secs; return _; }
    pub fn secure(*_, s: bool): *CookieBuilder { _.cfg_secure = s; return _; }
    pub fn httpOnly(*_, h: bool): *CookieBuilder { _.cfg_http_only = h; return _; }
    pub fn sameSite(*_, p: SameSitePolicy): *CookieBuilder { _.cfg_same_site = p; return _; }

    pub fn build(): Cookie {
        let c = Cookie.init(_.cfg_name, _.cfg_value, _.cfg_domain, _.cfg_path, _.cfg_max_age);
        c.secure = _.cfg_secure;
        c.http_only = _.cfg_http_only;
        c.same_site = _.cfg_same_site;
        return c;
    }
}

pub struct CacheBuilder {
    pub cfg_cache_type: CacheType;
    pub cfg_max_size: u64;

    pub static fn init(): CacheBuilder {
        return CacheBuilder {
            cfg_cache_type: CacheType.SingleUser,
            cfg_max_size: 4 * 1024 * 1024,
        };
    }

    pub fn cacheType(*_, ct: CacheType): *CacheBuilder { _.cfg_cache_type = ct; return _; }
    pub fn maxSize(*_, sz: u64): *CacheBuilder { _.cfg_max_size = sz; return _; }
    pub fn build(): Cache { return Cache.init(_.cfg_cache_type, _.cfg_max_size); }
}

pub struct LoggerBuilder {
    pub cfg_level: LoggerLogLevel;
    pub cfg_max_body_size: i32;

    pub static fn init(): LoggerBuilder {
        return LoggerBuilder {
            cfg_level: LoggerLogLevel.Headers,
            cfg_max_body_size: -1,
        };
    }

    pub fn level(*_, lvl: LoggerLogLevel): *LoggerBuilder { _.cfg_level = lvl; return _; }
    pub fn maxBodySize(*_, sz: i32): *LoggerBuilder { _.cfg_max_body_size = sz; return _; }
    pub fn build(): Logger { return Logger.init(_.cfg_level, _.cfg_max_body_size); }
}

pub struct CookieJarBuilder {
    pub cfg_accept_policy: CookieJarAcceptPolicy;
    pub cfg_read_only: bool;
    pub cfg_persistent: bool;

    pub static fn init(): CookieJarBuilder {
        return CookieJarBuilder {
            cfg_accept_policy: CookieJarAcceptPolicy.Always,
            cfg_read_only: false,
            cfg_persistent: false,
        };
    }

    pub fn acceptPolicy(*_, p: CookieJarAcceptPolicy): *CookieJarBuilder { _.cfg_accept_policy = p; return _; }
    pub fn readOnly(*_, ro: bool): *CookieJarBuilder { _.cfg_read_only = ro; return _; }
    pub fn persistent(*_, p: bool): *CookieJarBuilder { _.cfg_persistent = p; return _; }

    pub fn build(): CookieJar {
        let jar = if (_.cfg_persistent) CookieJar.initText(_.cfg_read_only) else CookieJar.init();
        jar.setAcceptPolicy(_.cfg_accept_policy);
        return jar;
    }
}

pub struct HSTSEnforcerBuilder {
    pub cfg_persistent: bool;

    pub static fn init(): HSTSEnforcerBuilder {
        return HSTSEnforcerBuilder { cfg_persistent: false };
    }

    pub fn persistent(*_, p: bool): *HSTSEnforcerBuilder { _.cfg_persistent = p; return _; }
    pub fn build(): HSTSEnforcer {
        return if (_.cfg_persistent) HSTSEnforcer.initDb() else HSTSEnforcer.init();
    }
}

pub struct AuthDomainBuilder {
    pub cfg_realm: []const u8;
    pub cfg_user: []const u8;
    pub cfg_pass: []const u8;
    pub cfg_use_digest: bool;

    pub static fn init(realm: []const u8): AuthDomainBuilder {
        return AuthDomainBuilder {
            cfg_realm: realm,
            cfg_user: "",
            cfg_pass: "",
            cfg_use_digest: false,
        };
    }

    pub fn credentials(*_, user: []const u8, pass: []const u8): *AuthDomainBuilder {
        _.cfg_user = user;
        _.cfg_pass = pass;
        return _;
    }

    pub fn digest(*_, enabled: bool): *AuthDomainBuilder {
        _.cfg_use_digest = enabled;
        return _;
    }

    pub fn build(): AuthDomain {
        if (_.cfg_use_digest) {
            return AuthDomain.digest(_.cfg_realm, _.cfg_user, _.cfg_pass);
        }
        return AuthDomain.basic(_.cfg_realm, _.cfg_user, _.cfg_pass);
    }
}

pub struct WebsocketConnectionBuilder {
    pub cfg_uri: Uri;
    pub cfg_conn_type: WebsocketConnectionType;
    pub cfg_origin: []const u8;
    pub cfg_protocol: []const u8;
    pub cfg_max_payload: u64;
    pub cfg_keepalive: u32;

    pub static fn init(uri: Uri, conn_type: WebsocketConnectionType): WebsocketConnectionBuilder {
        return WebsocketConnectionBuilder {
            cfg_uri: uri,
            cfg_conn_type: conn_type,
            cfg_origin: "",
            cfg_protocol: "",
            cfg_max_payload: 128 * 1024,
            cfg_keepalive: 0,
        };
    }

    pub fn origin(*_, o: []const u8): *WebsocketConnectionBuilder { _.cfg_origin = o; return _; }
    pub fn protocol(*_, p: []const u8): *WebsocketConnectionBuilder { _.cfg_protocol = p; return _; }
    pub fn maxIncomingPayloadSize(*_, sz: u64): *WebsocketConnectionBuilder { _.cfg_max_payload = sz; return _; }
    pub fn keepaliveInterval(*_, secs: u32): *WebsocketConnectionBuilder { _.cfg_keepalive = secs; return _; }

    pub fn build(): WebsocketConnection {
        let conn = WebsocketConnection.init(_.cfg_uri, _.cfg_conn_type, _.cfg_origin, _.cfg_protocol);
        conn.setMaxIncomingPayloadSize(_.cfg_max_payload);
        conn.setKeepaliveInterval(_.cfg_keepalive);
        return conn;
    }
}
