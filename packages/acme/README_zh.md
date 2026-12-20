# `acme` — 纯血 CP 零 FFI RFC 8555 ACME v2 自动证书签发与续签库

[English](README.md)

面向 **CapTun**、**CapGate**、**Capdux**、**CapGit** 全生态复用的生产级、纯 CP、零 FFI **RFC 8555 ACME v2** 自动 HTTPS/TLS 证书签发与无损热续签库。

## 核心能力

- **RFC 7515 / RFC 7638 ES256 JWS 与 JWK 指纹**（`src/jws.cp`）：
  - 标准字典序 P-256 JWK、SHA-256 JWK Thumbprint、Flattened JWS 签名（支持 `newAccount` `jwk` 模式、后续 `kid` 模式与 RFC 8555 §6.3 POST-as-GET）；
  - HTTP-01 `keyAuthorization` 与 DNS-01 TXT 记录值（`base64url(SHA-256(keyAuth))`）。
- **RFC 2986 PKCS#10 多域名 SAN CSR 与 PKCS#8 私钥 PEM**（`src/csr.cp`）：
  - 纯 CP ASN.1 DER 编码器，原生支持 ECDSA P-256 多域名与通配符（`*.example.com`）`subjectAltName` 扩展及标准 PEM 导出（可直接供 OpenSSL / BoringSSL / CapGate / CapTun 加载）。
- **HTTP-01 与 DNS-01 挑战响应器**（`src/challenge.cp`）：
  - 防路径穿越的 `Http01ChallengeStore`（直接接入 80 端口 `/.well-known/acme-challenge/<token>`，带 TTL 过期清理）；
  - 通配符感知的 `formatDns01RecordName`（自动剥离 `*.` 生成 `_acme-challenge.<domain>`）。
- **完整 RFC 8555 订单状态机与 30 天热续签调度器**（`src/renewal.cp`）：
  - 内置 Let's Encrypt 正式/测试环境与 ZeroSSL 目录常量、`Replay-Nonce` 池化复用与 `badNonce` 自动重试、多域名一键签发 `issueCertificate` 以及带上限指数退避的 `evaluateRenewal`；
  - 可插拔 `AcmeTransport`，支持 100% 离线确定性单测与线上真实 HTTPS 执行。

## 快速示例

```cp
import {
    LETS_ENCRYPT_PROD_DIRECTORY,
    AcmeClient,
    RenewalPolicy,
    AcmeChallengeType,
} from "acme";
import { EcdsaP256KeyPair } from "cap:crypto";
```
