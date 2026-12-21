// ============================================================================
// packages/acme/src/renewal.cp — RFC 8555 ACME Client Orchestrator & Scheduler
// Pluggable transport interface, Replay-Nonce pooling with automatic badNonce
// retry, full RFC 8555 order/authorization/finalize/cert-download state machine,
// and 30-day renewal evaluator with capped exponential backoff.
// ============================================================================

const std = @import("std");
import { EcdsaP256KeyPair } from "cap:crypto";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    AcmeError,
    AcmeOrderStatus,
    AcmeAuthzStatus,
    AcmeChallengeType,
    AcmeDirectory,
    AcmeChallengeSpec,
    AcmeOrderResponse,
    CertBundle,
    RenewalPolicy,
    parseDirectoryJson,
    parseOrderResponseJson,
    extractChallengeFromAuthzJson,
    extractAuthzStatusFromJson,
    isBadNonceErrorJson,
} from "./types.cp";
import { Http01ChallengeStore } from "./challenge.cp";
import {
    JwsError,
    base64UrlEncodeAlloc,
    computeKeyAuthorization,
    computeDns01TxtValue,
    signFlattenedJwsWithJwk,
    signFlattenedJwsWithKid,
} from "./jws.cp";
import {
    CsrError,
    isValidAcmeDomain,
    buildP256CsrDer,
    buildP256PrivateKeyPem,
} from "./csr.cp";

const ACME_JOSE_CONTENT_TYPE: []const u8 = "application/jose+json";
const MAX_NONCE_POOL_SIZE: usize = 16;
const MAX_POLL_ATTEMPTS: u32 = 30;
const HTTP01_CHALLENGE_TTL_SECS: u64 = 3600;
const DEFAULT_CERT_VALIDITY_SECS: u64 = 90 * 86400;
const MAX_ORDER_DOMAINS: usize = 100;

// ----------------------------------------------------------------------------
// Pluggable HTTP Transport Interface (Offline Testing + Live HTTPS Execution)
// ----------------------------------------------------------------------------

pub struct AcmeHttpResponse {
    pub status_code: u16 = 0;
    pub replay_nonce: []u8 = [];
    pub location: []u8 = [];
    pub body: []u8 = [];

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.replay_nonce.len > 0) alloc.free(_.replay_nonce);
            if (_.location.len > 0) alloc.free(_.location);
            if (_.body.len > 0) alloc.free(_.body);
        }
        _.replay_nonce = [];
        _.location = [];
        _.body = [];
    }
}

pub type AcmeHeadFn = fn(ctx: usize, alloc: std.mem.Allocator, url: []const u8): AcmeHttpResponse ! AcmeError;
pub type AcmeGetFn = fn(ctx: usize, alloc: std.mem.Allocator, url: []const u8): AcmeHttpResponse ! AcmeError;
pub type AcmePostFn = fn(
    ctx: usize,
    alloc: std.mem.Allocator,
    url: []const u8,
    body: []const u8,
    content_type: []const u8,
): AcmeHttpResponse ! AcmeError;

pub struct AcmeTransport {
    pub ctx: usize = 0;
    pub head_fn: AcmeHeadFn;
    pub get_fn: AcmeGetFn;
    pub post_fn: AcmePostFn;
}

// ----------------------------------------------------------------------------
// Internal Helpers
// ----------------------------------------------------------------------------

fn mapJwsError(err_val: JwsError): AcmeError {
    return switch (err_val) {
        JwsError.OutOfMemory => AcmeError.OutOfMemory,
        JwsError.InvalidKey => AcmeError.InvalidResponse,
        JwsError.InvalidInput => AcmeError.InvalidResponse,
        JwsError.EncodingFailed => AcmeError.InvalidResponse,
    };
}

fn mapCsrError(err_val: CsrError): AcmeError {
    return switch (err_val) {
        CsrError.OutOfMemory => AcmeError.OutOfMemory,
        CsrError.InvalidDomain => AcmeError.InvalidDomain,
        CsrError.EmptyDomains => AcmeError.InvalidDomain,
        CsrError.TooManyDomains => AcmeError.TooManyDomains,
        CsrError.SigningFailed => AcmeError.InvalidResponse,
    };
}

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): void ! AcmeError {
    out.appendByte('"') catch return AcmeError.OutOfMemory;
    for (c of s) {
        if (c == '"') {
            out.appendSlice("\\\"") catch return AcmeError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return AcmeError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return AcmeError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return AcmeError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return AcmeError.OutOfMemory;
        } else {
            out.appendByte(c) catch return AcmeError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return AcmeError.OutOfMemory;
}

fn buildNewAccountPayloadAlloc(alloc: std.mem.Allocator, contact_email: []const u8): []u8 ! AcmeError {
    let out = OwnedBytes.init(alloc);

    if (contact_email.len == 0) {
        out.appendSlice("{\"termsOfServiceAgreed\":true}") catch return AcmeError.OutOfMemory;
    } else {
        out.appendSlice("{\"termsOfServiceAgreed\":true,\"contact\":[") catch return AcmeError.OutOfMemory;
        let mailto = OwnedBytes.init(alloc);
        if (!std.mem.startsWith(u8, contact_email, "mailto:")) {
            mailto.appendSlice("mailto:") catch return AcmeError.OutOfMemory;
        }
        mailto.appendSlice(contact_email) catch return AcmeError.OutOfMemory;
        appendJsonEscaped(&out, mailto.asSlice())?;
        out.appendSlice("]}") catch return AcmeError.OutOfMemory;
    }

    return out.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

fn buildNewOrderPayloadAlloc(alloc: std.mem.Allocator, domains: []const []const u8): []u8 ! AcmeError {
    let out = OwnedBytes.init(alloc);

    out.appendSlice("{\"identifiers\":[") catch return AcmeError.OutOfMemory;
    let i: usize = 0;
    while (i < domains.len) {
        if (i > 0) {
            out.appendByte(',') catch return AcmeError.OutOfMemory;
        }
        out.appendSlice("{\"type\":\"dns\",\"value\":") catch return AcmeError.OutOfMemory;
        appendJsonEscaped(&out, domains[i])?;
        out.appendByte('}') catch return AcmeError.OutOfMemory;
        i += 1;
    }
    out.appendSlice("]}") catch return AcmeError.OutOfMemory;

    return out.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

fn buildFinalizePayloadAlloc(alloc: std.mem.Allocator, csr_b64: []const u8): []u8 ! AcmeError {
    let out = OwnedBytes.init(alloc);

    out.appendSlice("{\"csr\":") catch return AcmeError.OutOfMemory;
    appendJsonEscaped(&out, csr_b64)?;
    out.appendByte('}') catch return AcmeError.OutOfMemory;

    return out.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): []u8 ! AcmeError {
    let ob = OwnedBytes.fromSlice(alloc, s) catch return AcmeError.OutOfMemory;
    return ob.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, b: []u8) {
    if (b.len > 0) {
        unsafe { alloc.free(b); }
    }
}

// ----------------------------------------------------------------------------
// RFC 8555 ACME Client State Machine
// ----------------------------------------------------------------------------

pub struct AcmeClient {
    pub alloc: std.mem.Allocator;
    pub directory_url: []u8;
    pub directory: AcmeDirectory?;
    pub account_key: EcdsaP256KeyPair;
    pub account_kid: []u8;
    pub nonce_pool: ManagedVec<[]u8>;
    pub policy: RenewalPolicy;
    pub http01_store: Http01ChallengeStore;

    pub static fn init(
        alloc: std.mem.Allocator,
        directory_url: []const u8,
        account_key: EcdsaP256KeyPair,
        policy: RenewalPolicy,
    ): AcmeClient ! AcmeError {
        const dup_url = dupeBytes(alloc, directory_url)?;
        return AcmeClient{
            alloc: alloc,
            directory_url: dup_url,
            directory: null,
            account_key: account_key,
            account_kid: [],
            nonce_pool: ManagedVec<[]u8>.init(alloc),
            policy: policy,
            http01_store: Http01ChallengeStore.init(alloc),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.alloc, _.directory_url);
        _.directory_url = [];
        if (_.directory != null) {
            let dir = _.directory.?;
            dir.deinit(_.alloc);
            _.directory = null;
        }
        freeBytes(_.alloc, _.account_kid);
        _.account_kid = [];
        for (n of _.nonce_pool.items) {
            freeBytes(_.alloc, n);
        }
        _.nonce_pool.deinit();
        _.http01_store.deinit();
    }

    fn stashNonce(*_, nonce: []const u8) {
        if (nonce.len == 0 || _.nonce_pool.items.len >= MAX_NONCE_POOL_SIZE) {
            return;
        }
        const dup = dupeBytes(_.alloc, nonce) catch return;
        _.nonce_pool.push(dup) catch {
            freeBytes(_.alloc, dup);
        };
    }

    pub fn fetchDirectory(*_, transport: AcmeTransport): void ! AcmeError {
        let resp = transport.get_fn(transport.ctx, _.alloc, _.directory_url)?;
        defer resp.deinit(_.alloc);

        if (resp.status_code < 200 || resp.status_code >= 300) {
            return AcmeError.TransportFailed;
        }
        _.stashNonce(resp.replay_nonce);

        const parsed = parseDirectoryJson(_.alloc, resp.body)?;
        if (_.directory != null) {
            let old_dir = _.directory.?;
            old_dir.deinit(_.alloc);
        }
        _.directory = parsed;
    }

    pub fn popOrFetchNonce(*_, transport: AcmeTransport): []u8 ! AcmeError {
        if (_.nonce_pool.items.len > 0) {
            if (cached := _.nonce_pool.pop()) {
                return cached;
            }
        }
        if (_.directory == null) {
            _.fetchDirectory(transport)?;
        }
        const dir = _.directory ?? return AcmeError.InvalidResponse;
        let resp = transport.head_fn(transport.ctx, _.alloc, dir.new_nonce)?;
        defer resp.deinit(_.alloc);

        if (resp.status_code < 200 || resp.status_code >= 300) {
            return AcmeError.TransportFailed;
        }
        if (resp.replay_nonce.len == 0) {
            return AcmeError.MissingNonce;
        }
        return dupeBytes(_.alloc, resp.replay_nonce);
    }

    /// Signs and POSTs an RFC 7515 Flattened JWS request to `url`.
    /// Automatically pools fresh `Replay-Nonce` headers and retries `badNonce`
    /// responses up to `_.policy.bad_nonce_max_retries` times.
    pub fn postSignedJws(
        *_,
        transport: AcmeTransport,
        url: []const u8,
        payload_json: []const u8,
        use_jwk: bool,
    ): AcmeHttpResponse ! AcmeError {
        let attempt: u32 = 0;
        while (true) {
            const nonce = _.popOrFetchNonce(transport)?;
            defer freeBytes(_.alloc, nonce);

            let jws_body: []u8 = [];
            if (use_jwk) {
                jws_body = signFlattenedJwsWithJwk(
                    _.alloc,
                    _.account_key,
                    url,
                    nonce,
                    payload_json,
                ) catch |e| return mapJwsError(e);
            } else {
                if (_.account_kid.len == 0) {
                    return AcmeError.InvalidResponse;
                }
                jws_body = signFlattenedJwsWithKid(
                    _.alloc,
                    _.account_key,
                    _.account_kid,
                    url,
                    nonce,
                    payload_json,
                ) catch |e| return mapJwsError(e);
            }
            defer freeBytes(_.alloc, jws_body);

            let resp = transport.post_fn(
                transport.ctx,
                _.alloc,
                url,
                jws_body,
                ACME_JOSE_CONTENT_TYPE,
            )?;
            _.stashNonce(resp.replay_nonce);

            if (resp.status_code == 400 && isBadNonceErrorJson(resp.body)) {
                resp.deinit(_.alloc);
                if (attempt < _.policy.bad_nonce_max_retries) {
                    attempt += 1;
                    continue;
                }
                return AcmeError.BadNonceExhausted;
            }
            return resp;
        }
    }

    /// Registers (or retrieves) an ACME account using the client's P-256 account key,
    /// storing the returned `Location` header as `_.account_kid`.
    pub fn registerAccount(*_, transport: AcmeTransport, contact_email: []const u8): []const u8 ! AcmeError {
        if (_.directory == null) {
            _.fetchDirectory(transport)?;
        }
        const dir = _.directory ?? return AcmeError.InvalidResponse;

        const payload = buildNewAccountPayloadAlloc(_.alloc, contact_email)?;
        defer freeBytes(_.alloc, payload);

        let resp = _.postSignedJws(transport, dir.new_account, payload, true)?;
        defer resp.deinit(_.alloc);

        if (resp.status_code != 200 && resp.status_code != 201) {
            return AcmeError.InvalidResponse;
        }
        if (resp.location.len == 0) {
            return AcmeError.InvalidResponse;
        }

        const new_kid = dupeBytes(_.alloc, resp.location)?;
        freeBytes(_.alloc, _.account_kid);
        _.account_kid = new_kid;
        return _.account_kid;
    }

    /// Executes the full RFC 8555 certificate issuance state machine:
    /// `newOrder` -> fetch authorizations -> register & trigger challenge ->
    /// poll authorization until valid -> generate PKCS#10 SAN CSR ->
    /// `finalize` -> poll order -> download PEM certificate chain -> return `CertBundle`.
    pub fn issueCertificate(
        *_,
        transport: AcmeTransport,
        domains: []const []const u8,
        cert_key: EcdsaP256KeyPair,
        challenge_kind: AcmeChallengeType,
        now_unix: u64,
    ): CertBundle ! AcmeError {
        if (domains.len == 0) return AcmeError.InvalidDomain;
        if (domains.len > MAX_ORDER_DOMAINS) return AcmeError.TooManyDomains;
        for (d of domains) {
            if (!isValidAcmeDomain(d)) return AcmeError.InvalidDomain;
        }

        if (_.directory == null) {
            _.fetchDirectory(transport)?;
        }
        const dir = _.directory ?? return AcmeError.InvalidResponse;
        if (_.account_kid.len == 0) {
            return AcmeError.InvalidResponse;
        }

        // 1. Submit newOrder
        const order_payload = buildNewOrderPayloadAlloc(_.alloc, domains)?;
        defer freeBytes(_.alloc, order_payload);

        let order_http = _.postSignedJws(transport, dir.new_order, order_payload, false)?;
        defer order_http.deinit(_.alloc);

        if (order_http.status_code != 201 && order_http.status_code != 200) {
            return AcmeError.OrderInvalid;
        }

        let order = parseOrderResponseJson(_.alloc, order_http.body, order_http.location)?;
        defer order.deinit(_.alloc);

        if (order.status == AcmeOrderStatus.Invalid) {
            return AcmeError.OrderInvalid;
        }

        // 2. Process each authorization URL
        for (authz_url of order.authz_urls) {
            let authz_http = _.postSignedJws(transport, authz_url, "", false)?;
            defer authz_http.deinit(_.alloc);

            if (authz_http.status_code < 200 || authz_http.status_code >= 300) {
                return AcmeError.ChallengeFailed;
            }

            const initial_status = extractAuthzStatusFromJson(_.alloc, authz_http.body)?;
            if (initial_status == AcmeAuthzStatus.Valid) {
                continue;
            }
            if (initial_status != AcmeAuthzStatus.Pending) {
                return AcmeError.ChallengeFailed;
            }

            let spec = extractChallengeFromAuthzJson(_.alloc, authz_http.body, challenge_kind)?;
            defer spec.deinit(_.alloc);

            const key_auth = computeKeyAuthorization(_.alloc, spec.token, _.account_key) catch |e| return mapJwsError(e);
            defer freeBytes(_.alloc, key_auth);

            // Register challenge material for HTTP-01 (and compute DNS-01 digest validation)
            const registered_http01 = (challenge_kind == AcmeChallengeType.Http01);
            if (registered_http01) {
                _.http01_store.put(spec.token, key_auth, now_unix + HTTP01_CHALLENGE_TTL_SECS)?;
            } else if (challenge_kind == AcmeChallengeType.Dns01) {
                const txt_digest = computeDns01TxtValue(_.alloc, spec.token, _.account_key) catch |e| return mapJwsError(e);
                freeBytes(_.alloc, txt_digest);
            }
            defer {
                if (registered_http01) {
                    _.http01_store.remove(spec.token);
                }
            }

            // Trigger challenge validation with empty JSON object `{}`
            let trig_http = _.postSignedJws(transport, spec.url, "{}", false)?;
            defer trig_http.deinit(_.alloc);

            if (trig_http.status_code < 200 || trig_http.status_code >= 300) {
                return AcmeError.ChallengeFailed;
            }

            // Poll authorization via POST-as-GET until valid or terminal failure
            let validated = false;
            let poll_idx: u32 = 0;
            while (poll_idx < MAX_POLL_ATTEMPTS) {
                let poll_http = _.postSignedJws(transport, authz_url, "", false)?;
                defer poll_http.deinit(_.alloc);

                if (poll_http.status_code < 200 || poll_http.status_code >= 300) {
                    return AcmeError.ChallengeFailed;
                }
                const st = extractAuthzStatusFromJson(_.alloc, poll_http.body)?;
                if (st == AcmeAuthzStatus.Valid) {
                    validated = true;
                    break;
                }
                if (st != AcmeAuthzStatus.Pending) {
                    return AcmeError.ChallengeFailed;
                }
                poll_idx += 1;
            }
            if (!validated) {
                return AcmeError.Timeout;
            }
        }

        // 3. Generate PKCS#10 SAN CSR & POST finalize
        if (order.finalize_url.len == 0) {
            return AcmeError.InvalidResponse;
        }
        const csr_der = buildP256CsrDer(_.alloc, cert_key, domains) catch |e| return mapCsrError(e);
        defer freeBytes(_.alloc, csr_der);

        const csr_b64 = base64UrlEncodeAlloc(_.alloc, csr_der) catch |e| return mapJwsError(e);
        defer freeBytes(_.alloc, csr_b64);

        const finalize_payload = buildFinalizePayloadAlloc(_.alloc, csr_b64)?;
        defer freeBytes(_.alloc, finalize_payload);

        let fin_http = _.postSignedJws(transport, order.finalize_url, finalize_payload, false)?;
        defer fin_http.deinit(_.alloc);

        if (fin_http.status_code < 200 || fin_http.status_code >= 300) {
            return AcmeError.OrderInvalid;
        }

        let fin_order = parseOrderResponseJson(_.alloc, fin_http.body, order.order_url)?;
        defer fin_order.deinit(_.alloc);

        if (fin_order.status == AcmeOrderStatus.Invalid) {
            return AcmeError.OrderInvalid;
        }

        // Poll order URL if certificate is still processing
        let cert_url: []u8 = [];
        defer freeBytes(_.alloc, cert_url);

        if (fin_order.status == AcmeOrderStatus.Valid && fin_order.certificate_url.len > 0) {
            cert_url = dupeBytes(_.alloc, fin_order.certificate_url)?;
        } else {
            if (order.order_url.len == 0) {
                return AcmeError.InvalidResponse;
            }
            let ord_poll: u32 = 0;
            while (ord_poll < MAX_POLL_ATTEMPTS) {
                let ord_http = _.postSignedJws(transport, order.order_url, "", false)?;
                defer ord_http.deinit(_.alloc);

                if (ord_http.status_code < 200 || ord_http.status_code >= 300) {
                    return AcmeError.OrderInvalid;
                }
                let polled = parseOrderResponseJson(_.alloc, ord_http.body, order.order_url)?;
                defer polled.deinit(_.alloc);

                if (polled.status == AcmeOrderStatus.Invalid) {
                    return AcmeError.OrderInvalid;
                }
                if (polled.status == AcmeOrderStatus.Valid && polled.certificate_url.len > 0) {
                    cert_url = dupeBytes(_.alloc, polled.certificate_url)?;
                    break;
                }
                ord_poll += 1;
            }
            if (cert_url.len == 0) {
                return AcmeError.Timeout;
            }
        }

        // 4. Download PEM certificate chain via POST-as-GET
        let cert_http = _.postSignedJws(transport, cert_url, "", false)?;
        defer cert_http.deinit(_.alloc);

        if (cert_http.status_code < 200 || cert_http.status_code >= 300) {
            return AcmeError.TransportFailed;
        }
        if (std.mem.indexOf(u8, cert_http.body, "-----BEGIN CERTIFICATE-----") == null) {
            return AcmeError.PemParseFailed;
        }

        // 5. Assemble owned CertBundle (PEM cert chain + PKCS#8 PEM private key)
        let bundle = CertBundle{
            issued_at_unix: now_unix,
            not_after_unix: now_unix + DEFAULT_CERT_VALIDITY_SECS,
        };
        errdefer bundle.deinit(_.alloc);

        bundle.domain = dupeBytes(_.alloc, domains[0])?;
        bundle.cert_pem = dupeBytes(_.alloc, cert_http.body)?;
        bundle.key_pem = buildP256PrivateKeyPem(_.alloc, cert_key) catch |e| return mapCsrError(e);
        return bundle;
    }
}

// ----------------------------------------------------------------------------
// Hot-Swap Renewal Scheduler Evaluator
// ----------------------------------------------------------------------------

pub struct RenewalDecision {
    pub should_renew: bool = false;
    pub remaining_secs: u64 = 0;
    pub next_retry_backoff_ms: u64 = 0;
}

/// Evaluates whether a certificate bundle is inside its renewal window (default 30 days)
/// and computes the capped exponential retry backoff for consecutive renewal failures.
pub fn evaluateRenewal(
    bundle: CertBundle,
    policy: RenewalPolicy,
    now_unix: u64,
    consecutive_failures: u32,
): RenewalDecision {
    const remaining: u64 = if (bundle.not_after_unix > now_unix)
        (bundle.not_after_unix - now_unix)
    else
        0;
    const should_renew = bundle.isDueForRenewal(now_unix, policy.renew_before_secs);

    let backoff: u64 = 0;
    if (consecutive_failures > 0) {
        let step: u32 = consecutive_failures - 1;
        if (step > 30) {
            step = 30;
        }
        let cur: u64 = policy.initial_backoff_ms;
        let cap: u64 = policy.max_backoff_ms;
        if (cap > 0 && cur > cap) {
            cur = cap;
        }
        let k: u32 = 0;
        while (k < step) {
            if (cap > 0 && cur >= cap) {
                cur = cap;
                break;
            }
            if (cur > (std.math.maxInt(u64) / 2)) {
                cur = if (cap > 0) cap else std.math.maxInt(u64);
                break;
            }
            cur = cur * 2;
            if (cap > 0 && cur > cap) {
                cur = cap;
                break;
            }
            k += 1;
        }
        backoff = cur;
    }

    return RenewalDecision{
        should_renew: should_renew,
        remaining_secs: remaining,
        next_retry_backoff_ms: backoff,
    };
}
