# CP Documentation Portal (`doc/INDEX.md`)

> **Language**: English | [中文版 (Chinese Portal)](./INDEX_zh.md)
> **Scope**: Authoritative 4-Piece AI Agent Platform Documentation, **207/207** Built-in Standard Library Manuals (`doc/lib/*.md` + 5 supplementary references = **212** top-level guides), Quality Gates & Developer Tooling Scripts.

---

## 1. AI Agent Platform — Authoritative 4-Piece Documentation Suite

Production-verified guides for CP's **40 Pure-CP, Zero-FFI `@cap/*` AI Agent Platform packages** (**155,995 LOC**, **35 E2E suites**, **0 bytes leaked** under `std.heap.DebugAllocator(.{})`, **1,420 B** per hibernated tenant):

| Document (English) | Chinese (中文版) | Focus & Key Contents |
| :--- | :--- | :--- |
| [`AGENT_PLATFORM_ARCHITECTURE.md`](./AGENT_PLATFORM_ARCHITECTURE.md) | [`AGENT_PLATFORM_ARCHITECTURE_zh.md`](./AGENT_PLATFORM_ARCHITECTURE_zh.md) | Full 40-package layered architecture, zero-FFI RAII contracts, multi-tenant isolation & BEAM hibernation topology |
| [`AGENT_PLATFORM_BENCHMARK.md`](./AGENT_PLATFORM_BENCHMARK.md) | [`AGENT_PLATFORM_BENCHMARK_zh.md`](./AGENT_PLATFORM_BENCHMARK_zh.md) | Performance & ultra-low-memory benchmark report (3/3 PASS, 0 bytes leaked, 1,420 B Zstd cold state, capacity planning) |
| [`AGENT_PLATFORM_QUICKSTART.md`](./AGENT_PLATFORM_QUICKSTART.md) | [`AGENT_PLATFORM_QUICKSTART_zh.md`](./AGENT_PLATFORM_QUICKSTART_zh.md) | 5-minute developer quickstart with 7 runnable examples across local & cloud Capdux/CapClaw/CapCode/CapSurf agents |
| [`CAPDUX_AGENT_INTEGRATION.md`](./CAPDUX_AGENT_INTEGRATION.md) | [`CAPDUX_AGENT_INTEGRATION_zh.md`](./CAPDUX_AGENT_INTEGRATION_zh.md) | Downstream integration & migration playbook for Capdux, CapClaw, CapCode & CapSurf/CapRead + pre-release CI gates |

### Additional Architecture, Benchmark & Protocol Docs

| Document | Description |
| :--- | :--- |
| [`../README.md`](../README.md) | Repository overview, quick install, CLI commands & HTTP/WS/SQLite benchmarks |
| [`../cp_ref.md`](../cp_ref.md) | Authoritative full CP language specification |
| [`../cp_agent_ref.md`](../cp_agent_ref.md) | Compact AI-agent grammar contract & Top-29 pitfall checklist |
| [`../cp_agent_lib_ref.md`](../cp_agent_lib_ref.md) | Compact AI-agent standard & `@cap/*` ecosystem quick reference |
| [`../cp_lib_ref.md`](../cp_lib_ref.md) | Full standard library & official package contract index |
| [`../packages/README.md`](../packages/README.md) | Official `@cap/*` native & pure-CP package catalog |
| [`BENCHMARK_AND_REGRESSION.md`](./BENCHMARK_AND_REGRESSION.md) | Compiler & runtime benchmark and regression methodology |
| [`FRONTEND_DAG_BUNDLE_PROTOCOL.md`](./FRONTEND_DAG_BUNDLE_PROTOCOL.md) | Frontend DAG bundle protocol specification |
| [`rfc/ai_native_simd_and_borrow.md`](./rfc/ai_native_simd_and_borrow.md) | RFC: AI-native SIMD intrinsics & borrow-checker semantics |

---

## 2. Built-in Standard Library Index (`doc/lib/*.md` — 207 / 207 Modules)

Every non-private built-in module under `lib/*` (**207 / 207**, zero omissions, zero dead links) grouped into 7 engineering domains:

| Domain | Modules | Quick Jump |
| :--- | :---: | :--- |
| **1. Core Language, Runtime, Concurrency & Containers** | 42 | [Jump](#1-core-language-runtime-concurrency-containers) |
| **2. Networking, Web, HTTP & Protocols** | 36 | [Jump](#2-networking-web-http-protocols) |
| **3. Cryptography, Auth & Security** | 11 | [Jump](#3-cryptography-auth-security) |
| **4. AI, LLM, Agents & Knowledge** | 17 | [Jump](#4-ai-llm-agents-knowledge) |
| **5. Storage, Databases, Serialization & Config** | 43 | [Jump](#5-storage-databases-serialization-config) |
| **6. Media, Audio, Video & Graphics** | 11 | [Jump](#6-media-audio-video-graphics) |
| **7. OS, DevOps, Compilers, Testing & CLI/TUI** | 47 | [Jump](#7-os-devops-compilers-testing-clitui) |
| **Total Built-in Modules (`lib/*`)** | **207** | + [5 Supplementary `doc/lib/*.md` Guides](#supplementary-standard-library-references) |

### 1. Core Language, Runtime, Concurrency & Containers

*Zero-GC memory allocators, smart pointers, SIMD, synchronization primitives, containers, text/time foundations, and fast non-crypto hashes.* (**42 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:aio` | [`doc/lib/aio.md`](./lib/aio.md) | POSIX async I/O ring queue & parent-death watchdog |
| `cap:ascii` | [`doc/lib/ascii.md`](./lib/ascii.md) | Zero-allocation ASCII validation, casing & byte scanning |
| `cap:bigint` | [`doc/lib/bigint.md`](./lib/bigint.md) | Arbitrary-precision BigInt & Web3/EVM 256-bit integers |
| `cap:bin` | [`doc/lib/bin.md`](./lib/bin.md) | Zero-heap binary slice scanning, endian I/O & constant-time compare |
| `cap:bytes` | [`doc/lib/bytes.md`](./lib/bytes.md) | Zero-alloc SI/IEC byte-size parsing & formatting |
| `cap:col` | [`doc/lib/col.md`](./lib/col.md) | Cache-friendly zero-GC containers (`CpVec`, maps, sets, queues) |
| `cap:collections` | [`doc/lib/collections.md`](./lib/collections.md) | Industrial-grade fundamental data structure collection |
| `cap:crdt` | [`doc/lib/crdt.md`](./lib/crdt.md) | Conflict-free Replicated Data Types (CvRDT) & vector clocks |
| `cap:cron` | [`doc/lib/cron.md`](./lib/cron.md) | 5/6-field Cron expression parser & UTC schedule calculator |
| `cap:ds` | [`doc/lib/ds.md`](./lib/ds.md) | General data structures, spatial indexes & probabilistic sketches |
| `cap:encoding` | [`doc/lib/encoding.md`](./lib/encoding.md) | High-performance Base64, Hex, UTF-8/16 & binary text codecs |
| `cap:errno` | [`doc/lib/errno.md`](./lib/errno.md) | Cross-platform OS errno mapping (Linux/macOS/Windows) |
| `cap:event` | [`doc/lib/event.md`](./lib/event.md) | Unified EventBus/EventEmitter & 4-phase async EventLoop |
| `cap:fmt` | [`doc/lib/fmt.md`](./lib/fmt.md) | Zero-heap buffered formatting writer & strict integer parser |
| `cap:fsm` | [`doc/lib/fsm.md`](./lib/fsm.md) | Deterministic finite state machine, circuit breaker & DAG engine |
| `cap:glob` | [`doc/lib/glob.md`](./lib/glob.md) | High-speed Unix glob wildcard matcher & directory scanner |
| `cap:hash` | [`doc/lib/hash.md`](./lib/hash.md) | 30–50 GB/s SIMD non-cryptographic hash matrix |
| `cap:highway` | [`doc/lib/highway.md`](./lib/highway.md) | Pure-CP SIMD vectorized byte scanning & substring search |
| `cap:io` | [`doc/lib/io.md`](./lib/io.md) | Unified streaming I/O traits (`Reader`/`Writer`/`Closer`) & sinks |
| `cap:leb128` | [`doc/lib/leb128.md`](./lib/leb128.md) | Zero-heap ULEB128 / SLEB128 variable-length integer codec |
| `cap:math` | [`doc/lib/math.md`](./lib/math.md) | 2D/3D/4D linear algebra, dense matrices, optimization & filters |
| `cap:mem` | [`doc/lib/mem.md`](./lib/mem.md) | Arena/Bump allocators, quota guards, `SharedTensor` & CoW |
| `cap:meta` | [`doc/lib/meta.md`](./lib/meta.md) | Comptime type traits introspection & branchless bit operations |
| `cap:ptr` | [`doc/lib/ptr.md`](./lib/ptr.md) | Zero-GC smart pointers, atomic refcounts & tagged pointers |
| `cap:rate` | [`doc/lib/rate.md`](./lib/rate.md) | Zero-alloc industrial rate limiting (token bucket / sliding window) |
| `cap:safety` | [`doc/lib/safety.md`](./lib/safety.md) | Thread-ownership checks, race detection, ASAN & CPUID guards |
| `cap:science` | [`doc/lib/science.md`](./lib/science.md) | Scientific computing, bioinformatics, chemistry & 3D meshes |
| `cap:simd` | [`doc/lib/simd.md`](./lib/simd.md) | 16/32-byte Highway-grade SIMD vector intrinsics & byte scan |
| `cap:sort` | [`doc/lib/sort.md`](./lib/sort.md) | Adaptive PDQSort, stable BlockSort, HeapSort & binary search |
| `cap:string` | [`doc/lib/string.md`](./lib/string.md) | Bun-aligned string engine, `ZigString`, WTF-8 & mutable buffers |
| `cap:sync` | [`doc/lib/sync.md`](./lib/sync.md) | Futex locks, RwLock, lock-free MPMC queues & thread pools |
| `cap:textdecode` | [`doc/lib/textdecode.md`](./lib/textdecode.md) | Zero-heap WHATWG streaming `TextDecoder` |
| `cap:textstream` | [`doc/lib/textstream.md`](./lib/textstream.md) | Zero-heap WHATWG streaming `TextEncoderStream` |
| `cap:threading` | [`doc/lib/threading.md`](./lib/threading.md) | Pure-CP Futex & atomic concurrency primitives |
| `cap:time` | [`doc/lib/time.md`](./lib/time.md) | Monotonic/wall clocks, RFC 3339/ISO 8601 & backoff scheduling |
| `cap:tz` | [`doc/lib/tz.md`](./lib/tz.md) | Zero-dependency IANA TZif timezone & DST conversion engine |
| `cap:ulid` | [`doc/lib/ulid.md`](./lib/ulid.md) | Lexicographically sortable ULID codec & monotonic generator |
| `cap:unicode` | [`doc/lib/unicode.md`](./lib/unicode.md) | Unicode / UTF-8 / UTF-16, grapheme clusters & display width |
| `cap:utf8` | [`doc/lib/utf8.md`](./lib/utf8.md) | Strict RFC 3629 UTF-8 validator & codepoint boundary codec |
| `cap:uuid` | [`doc/lib/uuid.md`](./lib/uuid.md) | RFC 9562 UUID v4/v5/v7 distributed unique identifier engine |
| `cap:wyhash` | [`doc/lib/wyhash.md`](./lib/wyhash.md) | High-speed Wyhash non-cryptographic hash function |
| `cap:xxhash` | [`doc/lib/xxhash.md`](./lib/xxhash.md) | Industrial xxHash / XXH3 & streaming chunked hashing |

### 2. Networking, Web, HTTP & Protocols

*Full-stack HTTP/1.1/2/3, WebSocket, WebRTC, DNS, Radix routing, CSS/HTML engines, browser automation (CDP/BiDi), RPC, and distributed consensus.* (**36 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:autolink` | [`doc/lib/autolink.md`](./lib/autolink.md) | GFM permissive autolink (URL / WWW / Email) scanner |
| `cap:bencode` | [`doc/lib/bencode.md`](./lib/bencode.md) | BEP-3 Bencode codec & canonical torrent info-hash engine |
| `cap:bidi` | [`doc/lib/bidi.md`](./lib/bidi.md) | W3C WebDriver BiDi protocol stack & browser automation |
| `cap:bloburl` | [`doc/lib/bloburl.md`](./lib/bloburl.md) | Zero-heap W3C Blob Object URL parser & registry |
| `cap:byterange` | [`doc/lib/byterange.md`](./lib/byterange.md) | Zero-heap HTTP `Range` & `Content-Range` parser/formatter |
| `cap:cdp` | [`doc/lib/cdp.md`](./lib/cdp.md) | Chrome DevTools Protocol (CDP) browser automation core |
| `cap:cluster` | [`doc/lib/cluster.md`](./lib/cluster.md) | Consistent hash ring, SWIM membership & split-brain election |
| `cap:css` | [`doc/lib/css.md`](./lib/css.md) | LightningCSS-grade tokenizer, selectors, nesting & minifier |
| `cap:cssmodules` | [`doc/lib/cssmodules.md`](./lib/cssmodules.md) | Zero-alloc CSS Modules local class hashing & `composes` |
| `cap:dns` | [`doc/lib/dns.md`](./lib/dns.md) | RFC 1035/8484 DNS wire codec, DoH & resolver config |
| `cap:email` | [`doc/lib/email.md`](./lib/email.md) | RFC 5322/2045/2047 MIME email builder & SMTP engine |
| `cap:etag` | [`doc/lib/etag.md`](./lib/etag.md) | RFC 9110 HTTP ETag & conditional request evaluator |
| `cap:gossip` | [`doc/lib/gossip.md`](./lib/gossip.md) | Sans-IO SWIM cluster discovery & node health probing |
| `cap:graphql` | [`doc/lib/graphql.md`](./lib/graphql.md) | GraphQL lexer, AST parser, complexity guard & formatter |
| `cap:h2stream` | [`doc/lib/h2stream.md`](./lib/h2stream.md) | Zero-heap HTTP/2 stream state machine & flow-control window |
| `cap:hpack` | [`doc/lib/hpack.md`](./lib/hpack.md) | RFC 7541 HTTP/2 HPACK header compression codec |
| `cap:html` | [`doc/lib/html.md`](./lib/html.md) | HTML5 parser, sanitizer, `HtmlRewriter` & semantic extractor |
| `cap:http` | [`doc/lib/http.md`](./lib/http.md) | Full-stack HTTP/1.1, HTTP/2 & HTTP/3 protocol subsystem |
| `cap:iot` | [`doc/lib/iot.md`](./lib/iot.md) | Industrial automation, firmware, device discovery & telemetry |
| `cap:keyframes` | [`doc/lib/keyframes.md`](./lib/keyframes.md) | Zero-alloc CSS `@keyframes` parser, minifier & sampler |
| `cap:mail` | [`doc/lib/mail.md`](./lib/mail.md) | Email address, RFC 2047 encoded-word & Quoted-Printable tools |
| `cap:mdns` | [`doc/lib/mdns.md`](./lib/mdns.md) | RFC 6762 mDNS & RFC 6763 DNS-SD LAN service discovery |
| `cap:mediaquery` | [`doc/lib/mediaquery.md`](./lib/mediaquery.md) | Zero-alloc CSS Media Queries Level 4 parser & evaluator |
| `cap:mime` | [`doc/lib/mime.md`](./lib/mime.md) | RFC 6838 MediaType, HTTP `Accept` negotiation & extension DB |
| `cap:mqtt` | [`doc/lib/mqtt.md`](./lib/mqtt.md) | Pure-CP industrial MQTT v3.1.1 / v5.0 protocol codec |
| `cap:net` | [`doc/lib/net.md`](./lib/net.md) | TCP/UDP sockets, CIDR/SSRF guard, proxy tunnels & pools |
| `cap:qpack` | [`doc/lib/qpack.md`](./lib/qpack.md) | Zero-heap HTTP/3 QPACK static table & field section codec |
| `cap:raft` | [`doc/lib/raft.md`](./lib/raft.md) | Sans-IO Raft distributed consensus & log replication engine |
| `cap:router` | [`doc/lib/router.md`](./lib/router.md) | Generic Radix-Tree & Next.js/Bun-style FileSystemRouter |
| `cap:rpc` | [`doc/lib/rpc.md`](./lib/rpc.md) | JSON-RPC 2.0 & streaming LSP/MCP message framing engine |
| `cap:rtc` | [`doc/lib/rtc.md`](./lib/rtc.md) | Pure-CP zero-heap Sans-IO WebRTC core protocol stack |
| `cap:slugify` | [`doc/lib/slugify.md`](./lib/slugify.md) | URL-safe slug generator & Unicode Latin transliterator |
| `cap:sri` | [`doc/lib/sri.md`](./lib/sri.md) | W3C Subresource Integrity (SRI) parser & streaming verifier |
| `cap:url` | [`doc/lib/url.md`](./lib/url.md) | WHATWG URL parser, query params & percent-encoding engine |
| `cap:web` | [`doc/lib/web.md`](./lib/web.md) | Unified Web/API framework, OpenAPI 3.1 & HTTP framing suite |
| `cap:ws` | [`doc/lib/ws.md`](./lib/ws.md) | RFC 6455 / RFC 7692 WebSocket framing, SIMD mask & pub/sub |

### 3. Cryptography, Auth & Security

*Modern cryptography, AEAD, asymmetric signatures, PKI/X.509, JWT, PASETO, OAuth2/OIDC, WebAuthn/FIDO2, OpenSSH, and CEL policy evaluation.* (**11 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:auth` | [`doc/lib/auth.md`](./lib/auth.md) | Authentication, RBAC/ABAC authorization & PKI/X.509 certs |
| `cap:cel` | [`doc/lib/cel.md`](./lib/cel.md) | Common Expression Language (CEL) safe policy evaluator |
| `cap:cose` | [`doc/lib/cose.md`](./lib/cose.md) | RFC 9052 / 9053 COSE signed/encrypted binary objects |
| `cap:crypto` | [`doc/lib/crypto.md`](./lib/crypto.md) | Full-stack hashes, AEAD, Ed25519/ECDH, KDF & PEM/ASN.1 |
| `cap:csrf` | [`doc/lib/csrf.md`](./lib/csrf.md) | Stateless & double-submit CSRF token protection |
| `cap:jwt` | [`doc/lib/jwt.md`](./lib/jwt.md) | Zero-allocation RFC 7519 JWT claims parser & verifier |
| `cap:oauth2` | [`doc/lib/oauth2.md`](./lib/oauth2.md) | OAuth 2.0 (RFC 6749), PKCE (RFC 7636) & OIDC engine |
| `cap:paseto` | [`doc/lib/paseto.md`](./lib/paseto.md) | PASETO v4 local/public authenticated security tokens |
| `cap:security` | [`doc/lib/security.md`](./lib/security.md) | Application security: TOTP/HOTP, password policy & guards |
| `cap:ssh` | [`doc/lib/ssh.md`](./lib/ssh.md) | OpenSSH public-key parser & `authorized_keys` policy engine |
| `cap:webauthn` | [`doc/lib/webauthn.md`](./lib/webauthn.md) | FIDO2 / WebAuthn Level 3 server-side attestation & assertion |

### 4. AI, LLM, Agents & Knowledge

*Native AI agent runtime, A2A & MCP protocols, tiered long-term memory, Transformer attention/KV-cache, BPE tokenization, GGUF/ONNX/Safetensors, tensors, quantization, RAG & vector search.* (**17 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:a2a` | [`doc/lib/a2a.md`](./lib/a2a.md) | Agent-to-Agent (A2A) multi-agent collaboration protocol |
| `cap:agent` | [`doc/lib/agent.md`](./lib/agent.md) | AI Agent core dual-mode runtime (local & multi-tenant) |
| `cap:agentmem` | [`doc/lib/agentmem.md`](./lib/agentmem.md) | Tiered long-term episodic/semantic agent memory engine |
| `cap:attention` | [`doc/lib/attention.md`](./lib/attention.md) | Transformer attention kernels, KV-Cache & token sampler |
| `cap:bpe` | [`doc/lib/bpe.md`](./lib/bpe.md) | Byte-Pair Encoding (BPE) LLM tokenizer & token budgeting |
| `cap:gguf` | [`doc/lib/gguf.md`](./lib/gguf.md) | GGUF quantized LLM model format parser & metadata reader |
| `cap:graph` | [`doc/lib/graph.md`](./lib/graph.md) | Graph algorithms, DAGs, A*/Dijkstra & GraphRAG subgraphs |
| `cap:harness` | [`doc/lib/harness.md`](./lib/harness.md) | Lightweight pure-CP general agent orchestration harness |
| `cap:mcp` | [`doc/lib/mcp.md`](./lib/mcp.md) | Model Context Protocol (MCP 2025-03-26) client/server SDK |
| `cap:ml` | [`doc/lib/ml.md`](./lib/ml.md) | Classical machine learning, clustering & decision search |
| `cap:onnx` | [`doc/lib/onnx.md`](./lib/onnx.md) | ONNX computation graph & weight model binary codec |
| `cap:prompt` | [`doc/lib/prompt.md`](./lib/prompt.md) | LLM context window budgeting, trimming & structured output |
| `cap:quant` | [`doc/lib/quant.md`](./lib/quant.md) | AI embedding vector quantization (SQ8/PQ/binary) |
| `cap:safetensors` | [`doc/lib/safetensors.md`](./lib/safetensors.md) | Safetensors weight format & BF16/FP16 tensor conversion |
| `cap:tensor` | [`doc/lib/tensor.md`](./lib/tensor.md) | Multi-dimensional dense tensors & SIMD AI operator kernels |
| `cap:text` | [`doc/lib/text.md`](./lib/text.md) | AI RAG document chunking, fuzzy match & token budgeting |
| `cap:vector` | [`doc/lib/vector.md`](./lib/vector.md) | Local 8-lane SIMD vector index & hybrid BM25+vector RAG |

### 5. Storage, Databases, Serialization & Config

*Embedded SQLite, PostgreSQL/MySQL/Redis wire protocols, S3, CAS, LRU/Bloom caches, JSON/YAML/TOML/XML/CBOR/Cap'n Proto/Parquet, compression & archives.* (**43 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:base64` | [`doc/lib/base64.md`](./lib/base64.md) | Pure-CP Base64 / Base64URL fast encoder & decoder |
| `cap:blob` | [`doc/lib/blob.md`](./lib/blob.md) | Web-standard `Blob`, `File` & `BlobStore` binary storage |
| `cap:cache` | [`doc/lib/cache.md`](./lib/cache.md) | O(1) LRU+TTL in-memory cache & Bloom filter structures |
| `cap:capnp` | [`doc/lib/capnp.md`](./lib/capnp.md) | Cap'n Proto zero-copy binary serialization codec |
| `cap:cas` | [`doc/lib/cas.md`](./lib/cas.md) | Content-Addressable Storage & SQLite WAL dedup kernel |
| `cap:cbor` | [`doc/lib/cbor.md`](./lib/cbor.md) | RFC 8949 deterministic CBOR & MessagePack binary codec |
| `cap:codec` | [`doc/lib/codec.md`](./lib/codec.md) | Multi-base & checksum encoding suite (Base58Check, Bech32) |
| `cap:conf` | [`doc/lib/conf.md`](./lib/conf.md) | Unified config interchange (YAML/TOML/INI/JSON5 & `ConfGetter`) |
| `cap:csv` | [`doc/lib/csv.md`](./lib/csv.md) | RFC 4180 streaming CSV/TSV parser, writer & table query |
| `cap:db` | [`doc/lib/db.md`](./lib/db.md) | Unified storage engine, transactions, MVCC & B-tree indexes |
| `cap:deflate` | [`doc/lib/deflate.md`](./lib/deflate.md) | Pure-CP RFC 1951 DEFLATE / GZIP / ZLIB codec |
| `cap:doc` | [`doc/lib/doc.md`](./lib/doc.md) | Unified documents, iCal/vCard, RSS/Atom & streaming sheets |
| `cap:dotenv` | [`doc/lib/dotenv.md`](./lib/dotenv.md) | Zero-alloc `.env` parser with interpolation & cascading |
| `cap:finance` | [`doc/lib/finance.md`](./lib/finance.md) | Multi-currency FX, double-entry ledger & billing rules |
| `cap:frontmatter` | [`doc/lib/frontmatter.md`](./lib/frontmatter.md) | Zero-alloc Markdown YAML/TOML frontmatter extractor |
| `cap:geo` | [`doc/lib/geo.md`](./lib/geo.md) | Geodesic calculations, bounding boxes & radius search |
| `cap:geohash` | [`doc/lib/geohash.md`](./lib/geohash.md) | Geohash spatial grid codec & 8-neighbor proximity lookup |
| `cap:ini` | [`doc/lib/ini.md`](./lib/ini.md) | Lossless comment-preserving INI / Systemd / Gitconfig parser |
| `cap:interchange` | [`doc/lib/interchange.md`](./lib/interchange.md) | Unified structured data interchange format engine |
| `cap:jmespath` | [`doc/lib/jmespath.md`](./lib/jmespath.md) | JMESPath JSON query & projection transformation engine |
| `cap:jq` | [`doc/lib/jq.md`](./lib/jq.md) | Pure-CP structured JSON query & pipeline transformation |
| `cap:json` | [`doc/lib/json.md`](./lib/json.md) | Zero-copy streaming JSON, JSON Pointer/Patch & NDJSON |
| `cap:json5` | [`doc/lib/json5.md`](./lib/json5.md) | Zero-alloc JSON5 1.0 lexer, validator & JSON normalizer |
| `cap:jsonc` | [`doc/lib/jsonc.md`](./lib/jsonc.md) | Zero-alloc JSONC comment & trailing-comma stripper |
| `cap:jsonpath` | [`doc/lib/jsonpath.md`](./lib/jsonpath.md) | RFC 9535 JSONPath query evaluator |
| `cap:libarchive` | [`doc/lib/libarchive.md`](./lib/libarchive.md) | Unified archive sniffing & Ar / CPIO / USTAR Tar I/O |
| `cap:lzw` | [`doc/lib/lzw.md`](./lib/lzw.md) | Zero-alloc LZW codec (GIF LSB & TIFF/PDF MSB) |
| `cap:markdown` | [`doc/lib/markdown.md`](./lib/markdown.md) | CommonMark 0.31.2 / GFM parser & safe HTML renderer |
| `cap:md` | [`doc/lib/md.md`](./lib/md.md) | Industrial MD4C-grade Markdown to HTML & ANSI renderer |
| `cap:mysql` | [`doc/lib/mysql.md`](./lib/mysql.md) | MySQL wire protocol & packet codec |
| `cap:pack` | [`doc/lib/pack.md`](./lib/pack.md) | Full-stack compression (Zstd/Gzip/Zlib/Deflate) & archives |
| `cap:parquet` | [`doc/lib/parquet.md`](./lib/parquet.md) | Apache Parquet columnar format & Thrift/RLE codec |
| `cap:pg` | [`doc/lib/pg.md`](./lib/pg.md) | Pure-CP PostgreSQL v3 full-stack wire protocol & types |
| `cap:pgwire` | [`doc/lib/pgwire.md`](./lib/pgwire.md) | PostgreSQL v3.0 wire protocol message encoder/decoder |
| `cap:redis` | [`doc/lib/redis.md`](./lib/redis.md) | Redis / Valkey RESP2 & RESP3 pipelined protocol engine |
| `cap:s3` | [`doc/lib/s3.md`](./lib/s3.md) | AWS S3 / R2 / MinIO object storage client & SigV4 signer |
| `cap:sql` | [`doc/lib/sql.md`](./lib/sql.md) | Multi-dialect SQL protocol engine & embedded SQLite 3.54.1 |
| `cap:tlv` | [`doc/lib/tlv.md`](./lib/tlv.md) | ASN.1 BER/DER Tag-Length-Value (TLV) binary codec |
| `cap:toml` | [`doc/lib/toml.md`](./lib/toml.md) | TOML v1.0.0 parser, conflict checks & serializer |
| `cap:xml` | [`doc/lib/xml.md`](./lib/xml.md) | XML 1.0 DOM parser, entity decoding & path queries |
| `cap:yaml` | [`doc/lib/yaml.md`](./lib/yaml.md) | YAML 1.2 parser, anchor cycle checks & JSON interop |
| `cap:zlib` | [`doc/lib/zlib.md`](./lib/zlib.md) | RFC 1950 Zlib stream compression & Adler-32 checksums |
| `cap:zon` | [`doc/lib/zon.md`](./lib/zon.md) | Zero-dependency ZON (Zig Object Notation) parser & formatter |

### 6. Media, Audio, Video & Graphics

*Pure-CP image codecs (PNG/BMP/GIF/ThumbHash), EXIF metadata, color science, 2D/3D graphics primitives, SPIR-V shaders, and WAV/media containers.* (**11 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:bmp` | [`doc/lib/bmp.md`](./lib/bmp.md) | BMP bitmap image encoder & decoder |
| `cap:color` | [`doc/lib/color.md`](./lib/color.md) | Color science, OKLab interpolation, WCAG 2.1 & ANSI colors |
| `cap:exif` | [`doc/lib/exif.md`](./lib/exif.md) | JPEG / TIFF EXIF orientation & metadata reader |
| `cap:gfx` | [`doc/lib/gfx.md`](./lib/gfx.md) | Graphics rendering, typography, computational geometry & 2D/3D |
| `cap:gif` | [`doc/lib/gif.md`](./lib/gif.md) | GIF87a / GIF89a animated image codec |
| `cap:image` | [`doc/lib/image.md`](./lib/image.md) | Unified native image codecs & processing pipeline |
| `cap:media` | [`doc/lib/media.md`](./lib/media.md) | Audio/video containers, subtitles & media metadata suite |
| `cap:png` | [`doc/lib/png.md`](./lib/png.md) | Pure-CP PNG image encoder & decoder engine |
| `cap:spirv` | [`doc/lib/spirv.md`](./lib/spirv.md) | Zero-heap Vulkan / WebGPU SPIR-V shader binary parser |
| `cap:thumbhash` | [`doc/lib/thumbhash.md`](./lib/thumbhash.md) | ThumbHash ultra-compact image placeholder codec |
| `cap:wav` | [`doc/lib/wav.md`](./lib/wav.md) | RIFF/WAVE PCM audio container, mixing & resampling |

### 7. OS, DevOps, Compilers, Testing & CLI/TUI

*POSIX syscalls, cross-platform paths, FFI/N-API, binary formats (ELF/COFF/Mach-O/DWARF/PDB/Wasm), bundler/resolver, observability, benchmarking, testing, Shell, CLI & TUI.* (**47 modules**)

| Module | Manual | Summary |
| :--- | :--- | :--- |
| `cap:analytics` | [`doc/lib/analytics.md`](./lib/analytics.md) | Runtime telemetry collection & sanitized batching |
| `cap:ansi` | [`doc/lib/ansi.md`](./lib/ansi.md) | Unified ANSI terminal styling, SGR, hyperlinks & stripping |
| `cap:bench` | [`doc/lib/bench.md`](./lib/bench.md) | Nanosecond microbenchmarks, percentiles, Welch t-test, ABBA & Bootstrap CI |
| `cap:conc` | [`doc/lib/conc.md`](./lib/conc.md) | Structured concurrency scopes, parallel chunk workers & deterministic SimClock |
| `cap:verify` | [`doc/lib/verify.md`](./lib/verify.md) | BFS model checker, Wing-Gong linearizability, differential & reachability verification |
| `cap:binfmt` | [`doc/lib/binfmt.md`](./lib/binfmt.md) | Binary containers, executable formats & wire serialization |
| `cap:bundler` | [`doc/lib/bundler.md`](./lib/bundler.md) | Static module bundling, cross-targets & dependency graphs |
| `cap:catalog` | [`doc/lib/catalog.md`](./lib/catalog.md) | Zero-alloc monorepo dependency catalog protocol & parser |
| `cap:clap` | [`doc/lib/clap.md`](./lib/clap.md) | Comptime strongly-typed & streaming CLI argument parser |
| `cap:cli` | [`doc/lib/cli.md`](./lib/cli.md) | CLI options, POSIX TTY probe, spinners & bordered tables |
| `cap:coff` | [`doc/lib/coff.md`](./lib/coff.md) | Zero-heap Windows PE/COFF binary header & section parser |
| `cap:compiler` | [`doc/lib/compiler.md`](./lib/compiler.md) | Language frontends, lexers, DSLs, shaders, IDLs & VMs |
| `cap:devops` | [`doc/lib/devops.md`](./lib/devops.md) | DevOps, packages, disk images, filesystems & release ops |
| `cap:diff` | [`doc/lib/diff.md`](./lib/diff.md) | Myers line/word diff analysis, patches & 3-way merge |
| `cap:docker` | [`doc/lib/docker.md`](./lib/docker.md) | OCI / Docker image reference & Dockerfile instruction parser |
| `cap:dwarf` | [`doc/lib/dwarf.md`](./lib/dwarf.md) | DWARF v4/v5 debug information binary parser |
| `cap:editorconfig` | [`doc/lib/editorconfig.md`](./lib/editorconfig.md) | Zero-heap `.editorconfig` parser & file property resolver |
| `cap:elf` | [`doc/lib/elf.md`](./lib/elf.md) | Cross-platform executable sniffing & ELF64/Mach-O/PE parser |
| `cap:ffi` | [`doc/lib/ffi.md`](./lib/ffi.md) | POSIX dynamic library loading (`dlopen`) & C-ABI layout |
| `cap:git` | [`doc/lib/git.md`](./lib/git.md) | Zero-dep Git object codec, `.gitignore` & `.git` inspector |
| `cap:histogram` | [`doc/lib/histogram.md`](./lib/histogram.md) | High Dynamic Range (HDR) latency histogram & rate stats |
| `cap:js` | [`doc/lib/js.md`](./lib/js.md) | JavaScript lexical identifier & operator metadata tables |
| `cap:logfmt` | [`doc/lib/logfmt.md`](./lib/logfmt.md) | Structured `logfmt` log parser & atomic encoder |
| `cap:logger` | [`doc/lib/logger.md`](./lib/logger.md) | Structured JSON/Logfmt/redacted logging & diagnostics |
| `cap:macho` | [`doc/lib/macho.md`](./lib/macho.md) | Zero-heap macOS/iOS Mach-O 32/64 & Fat binary parser |
| `cap:metrics` | [`doc/lib/metrics.md`](./lib/metrics.md) | Prometheus / OpenMetrics counters, gauges & histograms |
| `cap:napi` | [`doc/lib/napi.md`](./lib/napi.md) | Pure-CP Node-API v9 C-ABI layout & offline runtime mock |
| `cap:obs` | [`doc/lib/obs.md`](./lib/obs.md) | Observability, SIEM logs, diagnostic reports & eBPF BTF |
| `cap:otlp` | [`doc/lib/otlp.md`](./lib/otlp.md) | OpenTelemetry OTLP traces, metrics & logs wire codec |
| `cap:patch` | [`doc/lib/patch.md`](./lib/patch.md) | Unified Diff parser, fuzzy patch applier & colored diffs |
| `cap:path` | [`doc/lib/path.md`](./lib/path.md) | Cross-platform path manipulation, `PATH` iter & buffer pool |
| `cap:paths` | [`doc/lib/paths.md`](./lib/paths.md) | Cross-platform path normalization & sandbox boundary guards |
| `cap:pdb` | [`doc/lib/pdb.md`](./lib/pdb.md) | Zero-heap Windows PDB MSF 7.0 debug symbol parser |
| `cap:perf` | [`doc/lib/perf.md`](./lib/perf.md) | Scoped profiling, timing & Chrome Trace Event export |
| `cap:pkg` | [`doc/lib/pkg.md`](./lib/pkg.md) | CP package manager core (`cap.json`, lockfile & semver) |
| `cap:platform` | [`doc/lib/platform.md`](./lib/platform.md) | OS detection, kernel version & hardware capability probing |
| `cap:progress` | [`doc/lib/progress.md`](./lib/progress.md) | Flicker-free hierarchical terminal progress bars & RAII |
| `cap:resolver` | [`doc/lib/resolver.md`](./lib/resolver.md) | Module resolution, tsconfig paths, symlinks & dir cache |
| `cap:semver` | [`doc/lib/semver.md`](./lib/semver.md) | Semver 2.0.0 version parser, ranges & precedence engine |
| `cap:shell` | [`doc/lib/shell.md`](./lib/shell.md) | Embedded cross-platform Shell lexer/AST & pipeline runner |
| `cap:sourcemap` | [`doc/lib/sourcemap.md`](./lib/sourcemap.md) | SourceMap v3 VLQ codec & reverse position lookup |
| `cap:sys` | [`doc/lib/sys.md`](./lib/sys.md) | POSIX/Linux syscalls, file descriptors, metadata & processes |
| `cap:syslog` | [`doc/lib/syslog.md`](./lib/syslog.md) | RFC 5424 & RFC 3164 Syslog parser & formatter |
| `cap:task` | [`doc/lib/task.md`](./lib/task.md) | CP-native multithreaded build & DAG task orchestrator |
| `cap:test_runner` | [`doc/lib/test_runner.md`](./lib/test_runner.md) | Production test suite orchestration & debug tree writer |
| `cap:tui` | [`doc/lib/tui.md`](./lib/tui.md) | Terminal UI layout, ANSI input parser & minimal diff render |
| `cap:wasm` | [`doc/lib/wasm.md`](./lib/wasm.md) | WebAssembly 1.0 binary module parser, validator & builder |
| `cap:watcher` | [`doc/lib/watcher.md`](./lib/watcher.md) | Cross-platform filesystem watcher with glob filter & debounce |
| `cap:which` | [`doc/lib/which.md`](./lib/which.md) | Cross-platform `PATH`/`PATHEXT` executable lookup |

### Supplementary Standard Library References

| Reference | Manual | Summary |
| :--- | :--- | :--- |
| `_cap` | [`doc/lib/_cap.md`](./lib/_cap.md) | Root `cap` lazy-mount namespace container (`import cap from "cap"`) |
| `test` | [`doc/lib/test.md`](./lib/test.md) | Bun/Jest-style built-in test framework & assertion SDK (`cap:test`) |
| `taffy` | [`doc/lib/taffy.md`](./lib/taffy.md) | Pure-CP CSS Flexbox & Grid layout engine reference (`taffy`) |
| `parley` | [`doc/lib/parley.md`](./lib/parley.md) | Pure-CP rich text layout & shaping engine reference (`parley`) |
| `CATALOG` | [`doc/lib/CATALOG.md`](./lib/CATALOG.md) | Auto-generated domain catalog of all `cap:*` modules with provenance |

---

## 3. Quality Gates & Developer Tooling Scripts

Read-only CI verification gates, documentation generators, and atomic compiler build scripts under [`scripts/`](../scripts/):

| Script | Usage | Purpose |
| :--- | :--- | :--- |
| [`scripts/verify_ecosystem_integrity.py`](../scripts/verify_ecosystem_integrity.py) | `python3 scripts/verify_ecosystem_integrity.py` | Fast (<1s) read-only repository CI gate verifying 207/207 stdlib doc coverage, 40 pure-CP agent packages, `packages/registry.json` health & `cpc/src` vs `cpc_dev/src` parity |
| [`scripts/verify_negative_compiler_tests.py`](../scripts/verify_negative_compiler_tests.py) | `python3 scripts/verify_negative_compiler_tests.py` | Concurrent negative compile-time regression gate enforcing non-zero exit codes, zero compiler panics/crashes, and AI-First `error[E####]` diagnostic quality |
| [`scripts/gen_agent_lib_ref.py`](../scripts/gen_agent_lib_ref.py) | `python3 scripts/gen_agent_lib_ref.py` | Regenerates the compact AI-agent standard & ecosystem quick-reference [`cp_agent_lib_ref.md`](../cp_agent_lib_ref.md) (~88% smaller than `cp_lib_ref.md`) |
| [`scripts/sync_cpc.sh`](../scripts/sync_cpc.sh) | `bash scripts/sync_cpc.sh [release]` | Atomic `cpc` compiler build & install script (default `debug` for 1–2s iteration; `release` for optimized production builds) |
