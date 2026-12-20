# `acme` — Pure-CP Zero-FFI RFC 8555 ACME v2 Automated Certificate Library

[中文文档](README_zh.md)

A production-grade, pure-CP, zero-FFI **RFC 8555 ACME v2** client and renewal orchestration library shared across **CapTun**, **CapGate**, **Capdux**, and **CapGit**.

## Features

- **RFC 7515 / RFC 7638 ES256 JWS & JWK Thumbprint** (`src/jws.cp`):
  - Canonical P-256 JWK serialization, SHA-256 JWK Thumbprint, Flattened JWS signing (`jwk` for `newAccount`, `kid` for orders/challenges/finalize, and RFC 8555 §6.3 POST-as-GET).
  - HTTP-01 key authorization (`<token>.<thumbprint>`) and DNS-01 TXT digest (`base64url(SHA-256(keyAuth))`).
- **RFC 2986 PKCS#10 SAN CSR & RFC 5958 PKCS#8 PEM** (`src/csr.cp`):
  - Zero-FFI ASN.1 DER encoder for ECDSA P-256 CSRs with multi-domain & wildcard `subjectAltName` (`dNSName`) extensions, plus PEM encoding for both CSRs and P-256 private keys.
- **HTTP-01 & DNS-01 Challenge Responder** (`src/challenge.cp`):
  - Path-traversal-safe `Http01ChallengeStore` for `/.well-known/acme-challenge/<token>` port-80 responders with TTL expiration and cleanup.
  - Wildcard-aware `formatDns01RecordName` (`*.example.com` -> `_acme-challenge.example.com`).
- **Full RFC 8555 Order & Hot-Swap Renewal State Machine** (`src/renewal.cp`):
  - Directory discovery (Let's Encrypt Prod/Staging, ZeroSSL presets), Replay-Nonce pooling with automatic `badNonce` retry, account registration, multi-domain order issuance, and 30-day renewal scheduling with capped exponential backoff.
  - Pluggable `AcmeTransport` for 100% deterministic offline testing and live HTTPS execution.

## Quick Example

```cp
import {
    LETS_ENCRYPT_PROD_DIRECTORY,
    AcmeClient,
    RenewalPolicy,
    AcmeChallengeType,
} from "acme";
import { EcdsaP256KeyPair } from "cap:crypto";
```
