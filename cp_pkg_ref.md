# CP 可安装包完整参考手册 (`cp_pkg_ref.md`)

> 更新日期：2026-12-03 | 收录可安装包：**916** 个（本地 `packages/` 实装：**916** 个，含 `registry.json` 总映射 **1275** 条，其中内置 `cap:*` 标准库映射 226 条请查阅 `cp_lib_ref.md` / `cp_agent_lib_ref.md`）
>
> 本文档由 `python3 scripts/gen_pkg_ref.py` 自动生成，面向人类程序员提供完整分类检索；AI Agent 请直接阅读极简版 `cp_agent_pkg_ref.md`（< 45KB 单次可读）。

## 一、检索、查看 API 与安装指南

```bash
# 1. 双源检索（优先查本机 packages/registry.json，无命中或加 --online 自动同步在线源）
cap search playwright
cap search browser automation
cap search jwt --json           # 供工具链 / AI Agent 程序化解析
cap search http --online        # 强制联网刷新并缓存至 ~/.cap/cache/registry.json

# 2. 查看包元信息与精确导出 API 签名（零猜测直接调用）
cap info playwright             # 元信息 + 前 40 行 API 签名
cap info playwright --api       # 完整导出 API 签名（读取 src/index.d.cp 或 index.cp）
cap brief playwright            # 查看 README_AGENT.md + 类型声明

# 3. 一键安装与使用
cap add playwright              # 写入 cap.json 并安装到 cap_modules/
# 代码中直接导入：import { chromium } from "playwright";

# 4. 从 TypeScript / Rust 项目自动迁移依赖映射
cap from -ts ./my-ts-project
cap from -rs ./my-rs-project
```

## 二、功能域目录

1. [Browser & Automation（浏览器自动化 / CDP / DOM / 爬虫）](#1-browser-automation) — **12** 个包
2. [AI, LLM, MCP & Agent（AI / LLM / MCP / Token / 向量与智能体）](#2-ai-llm-mcp-agent) — **32** 个包
3. [Crypto, Hashing & Security（密码学 / 哈希 / JWT / 签名 / 安全编码）](#3-crypto-hashing-security) — **170** 个包
4. [Web, HTTP, URL & Network（Web / HTTP / URL / DNS / 网络协议与云服务）](#4-web-http-url-network) — **178** 个包
5. [JSON, YAML, XML, TOML & Parsers（JSON / YAML / XML / TOML / CSV / 语法解析）](#5-json-yaml-xml-toml-parsers) — **151** 个包
6. [Compression, Archive & Binary Encoding（压缩 / 归档 / 二进制编解码）](#6-compression-archive-binary-encoding) — **61** 个包
7. [CLI, Terminal, TUI & Logging（命令行 / 终端样式 / TUI / 日志）](#7-cli-terminal-tui-logging) — **72** 个包
8. [Date, Time & Scheduling（日期时间 / 时区 / 定时与 Cron 调度）](#8-date-time-scheduling) — **27** 个包
9. [Async, Concurrency & Data Structures（异步调度 / 并发原语 / 缓存与数据结构）](#9-async-concurrency-data-structures) — **95** 个包
10. [Database, Storage & Media（数据库 / 文件存储 / 音视频与图像处理）](#10-database-storage-media) — **44** 个包
11. [Testing, Validation & Diagnostics（测试 / 断言 / Schema 校验 / 诊断与错误处理）](#11-testing-validation-diagnostics) — **37** 个包
12. [Text, Math & General Utilities（文本处理 / 数学计算 / 通用工具）](#12-text-math-general-utilities) — **37** 个包

## 1. Browser & Automation

> 浏览器自动化 / CDP / DOM / 爬虫（共 12 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `browserslist` | npm:browserslist | `browserslist-query` | Zero-heap Browserslist query clause parser and browser version matcher | `BrowserOp`, `BrowserClause`, `blqStartsWithWord`, `blqParseU32`, `blqIsDeadBrowser` |
| `css-select` | npm:css-select | - | Zero-heap CSS selector parser, W3C Selectors Level 4 specificity calculator, and compound… | `csssIsCombinator`, `csssIsIdentStart`, `csssIsIdentChar`, `csssEqMaybeCi`, `csssSkipIdent` |
| `css-what` | npm:css-what, npm:postcss-selector-parser | - | Zero-allocation CSS selector tokenizer, parser, and serializer (Cheerio / css-select core… | `CssTokenKind`, `AttrAction`, `CssSelectorToken`, `CwhWriter`, `writeByte` |
| `parse5` | npm:parse5 | `cheerio`, `htmlparser2` | Zero-heap WHATWG HTML5 streaming tokenizer, attribute extractor, and text stripper (clean… | `HtmlToken`, `HtmlAttr`, `p5IsWs`, `p5IsTagNameChar`, `p5Trim` |
| `playwright` | npm:playwright | `playwright-chromium`, `playwright-core` | Playwright browser automation and end-to-end testing library for CP (playwright / playwri… | `RouteAction`, `NameValue`, `ResourceTiming`, `RequestSizes`, `RequestFailure` |
| `puppeteer` | npm:puppeteer, npm:puppeteer-core | `puppeteer-core` | High-level browser automation API for CP over the Chrome DevTools Protocol (cap:cdp) | `WaitUntil`, `DialogType`, `ResourceType`, `TargetType`, `InterceptResolutionAction` |
| `robots-parser` | npm:robots-parser | - | Zero-allocation RFC 9309 robots.txt parser and URL allow/disallow evaluator | `isSpaceOrTab`, `trimSpaces`, `startsWithIgnoreCase`, `stripBom`, `cleanLine` |
| `sfv` | crates.io:sfv, npm:ua-client-hints | `sec-ch-ua`, `sec-ch-ua-parser` | Zero-allocation W3C User-Agent Client Hints (Sec-CH-UA*) RFC 8941 structured header parse… | `BrandVersion`, `uahToLower`, `uahIsOws`, `uahTrimOws`, `uahEqIgnoreCase` |
| `sitemap` | npm:sitemap | `sitemap.js` | Zero-heap Sitemaps.org 0.9 XML sitemap & sitemapindex generator and validator in pure CP… | `SitemapUrl`, `freqName`, `isValidPriorityTenths`, `SitemapWriter`, `init` |
| `ua-parser-js` | npm:ua-parser-js | `bowser`, `isbot`, `uaparser`, `woothee` | Zero-allocation User-Agent parser with Browser/OS/Device/Engine detection, Search & AI Bo… | `DeviceKind`, `BrowserKind`, `OsKind`, `UserAgent`, `findSubstrCI` |
| `webdriver-bidi` | crates.io:moli-protocol-webdriver-bidi | `@cap/webdriver-bidi` | Pure CP W3C WebDriver BiDi protocol layer: message frames, strict JSON codec, 7 core doma… | - |
| `webdriver-classic` | crates.io:moli-protocol-webdriver-classic | `@cap/webdriver-classic` | W3C WebDriver Classic protocol engine (REST router, Capabilities negotiation, Actions mul… | - |

## 2. AI, LLM, MCP & Agent

> AI / LLM / MCP / Token / 向量与智能体（共 32 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/llama` | c++:llama.cpp | - | llama.cpp (b12676) local LLM inference engine for CP via official prebuilt dynamic library | `cp_llama_backend_init`, `cp_llama_backend_free`, `cp_llama_max_devices`, `cp_llama_supports_mmap`, `cp_llama_supports_mlock` |
| `@cap/onnx` | c++:onnxruntime | - | ONNX Runtime (v1.32.0) high-performance ML inference engine for CP via official prebuilt… | `cp_ort_version`, `cp_ort_create_env`, `cp_ort_release_env`, `cp_ort_create_session_options`, `cp_ort_set_intra_op_threads` |
| `@cap/rnnoise` | c:rnnoise | - | Xiph RNNoise recurrent neural network speech denoising and VAD for CP voice AI agents | `rnnoise_get_size`, `rnnoise_get_frame_size`, `rnnoise_create`, `rnnoise_destroy`, `rnnoise_process_frame` |
| `@cap/usearch` | c++:usearch | - | USearch (v2.26.6) high-performance HNSW vector search engine for CP AI Agents | `UsearchInitOptions`, `usearch_version`, `usearch_init`, `usearch_free`, `usearch_reserve` |
| `@web/mcp` | cp-native | - | Official Model Context Protocol (MCP) Streamable HTTP JSON-RPC 2.0 server plugin for cap… | `McpConfig`, `McpToolEntry`, `mcpBytesEql`, `mcpWriteByte`, `mcpWriteRaw` |
| `average` | crates.io:average | `simple-statistics`, `statrs`, `welford` | Zero-allocation Welford streaming statistics, Chan parallel merge, OLS linear regression… | `sqrtF64`, `RunningStats`, `init`, `push`, `merge` |
| `fast-socks5` | crates.io:fast-socks5, npm:socks | `socks`, `socks-proxy-agent` | Zero-allocation RFC 1928 SOCKS5 and RFC 1929 username/password authentication frame encod… | `Socks5Request`, `encodeGreeting`, `selectMethod`, `encodeUserPassAuth`, `encodeConnectDomain` |
| `gl-mat3` | npm:gl-mat3, crates.io:cgmath | `gl-mat2`, `mat2`, `mat3`, `quat` | Zero-allocation 3x3 row-major matrix and 2D affine transform library with built-in pure-C… | `Mat3`, `Vec2D`, `m3Abs`, `m3WrapPi`, `m3Sin` |
| `gl-mat4` | npm:gl-mat4, crates.io:nalgebra-glm | `mat4` | Zero-allocation 4x4 3D graphics transformation matrix library (translation, scale, rotati… | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `gl-matrix` | npm:gl-matrix | `mat3`, `quat`, `vec3` | Zero-allocation 3D vector and spatial geometry library | `sqrtF64`, `absF64`, `minF64`, `maxF64`, `Vec3` |
| `half` | crates.io:half, npm:@petamoriken/float16 | `bfloat16`, `f16`, `float16` | - | `f32ToBits`, `bitsToF32`, `F16`, `fromBits`, `fromLeBytes` |
| `he` | npm:he | `escape-html`, `html-entities`, `html-escape` | Zero-allocation HTML5 named entity & numeric character reference UTF-8 encoder/decoder an… | `pushByte`, `writeUtf8`, `pushHexEntity`, `needsHtmlEscape`, `escapeHtml` |
| `html-encoding-sniffer` | npm:html-encoding-sniffer | - | Zero-allocation WHATWG HTML 13.2.3.2 byte stream encoding sniffer and label normalizer (n… | `SniffOptions`, `hesToLower`, `hesEqIgnoreCase`, `hesIsAsciiWs`, `hesTrimAsciiWs` |
| `html-escape` | crates.io:html-escape, npm:html-entities | `askama_escape` | Zero-heap HTML entity escaper and unescaper (named entities + decimal/hex numeric charact… | `appendStr`, `needsEscape`, `escapeHtml`, `encodeUtf8`, `decodeNamedEntity` |
| `html2md` | crates.io:moli-html2md | `@cap/html2md`, `html-to-markdown`, `turndown` | High-quality HTML/DOM to LLM-friendly Markdown converter with visibility filtering, GFM t… | - |
| `https-proxy-agent` | npm:https-proxy-agent | `agent-base`, `http-proxy-agent` | Zero-heap HTTP/HTTPS proxy URL parser and RFC 9110 CONNECT tunnel request builder (covers… | `ProxyEndpoint`, `hpaParsePort`, `parseProxyUrl`, `hpaWriteBase64`, `buildConnectRequest` |
| `istanbul-lib-coverage` | npm:istanbul-lib-coverage | `istanbul-lib-report`, `istanbul-reports` | Zero-heap code coverage metrics, summary aggregation, and LCOV codec | `CoverageMetric`, `pct`, `merge`, `CoverageSummary`, `isAboveThreshold` |
| `js-tokens` | npm:js-tokens | - | Zero-allocation tiny JavaScript/TypeScript lexer tokenizer (clean-room MIT implementation… | `JsTokenKind`, `JsToken`, `text`, `jstIsIdentStart`, `jstIsIdentPart` |
| `jsonrepair` | npm:jsonrepair | `dirty-json`, `json-repair`, `llm_json` | Zero-allocation malformed & LLM-generated JSON repair engine (jsonrepair / dirty-json / R… | `isIdentStart`, `isIdentChar`, `appendByte`, `stripMarkdownFence`, `skipWsAndComments` |
| `matrixmultiply` | crates.io:matrixmultiply | - | Zero-heap general dense matrix multiplication (sgemm / dgemm / matmulF64) with arbitrary… | `mmulMin`, `sgemm`, `dgemm`, `matmulF64` |
| `mint` | crates.io:mint | - | Zero-heap Math Interoperability Standard Types: Point2/3, Vector2/3/4, Quaternion, RowMat… | `Point2`, `new`, `fromSlice`, `toArray`, `Point3` |
| `moving-averages` | npm:moving-averages, crates.io:simple_moving_average | `ema`, `sma`, `ta`, `wma` | Zero-heap Exponential Moving Average (EMA), Simple Moving Average (SMA), and Weighted Mov… | `maNan`, `Ema`, `new`, `fromPeriod`, `update` |
| `nalgebra` | crates.io:nalgebra | - | Zero-heap 2D/3D/4D linear algebra: Mat2/Mat3/Mat4 multiply, determinant, inverse, affine… | `naSqrt`, `vec2Add`, `vec2Sub`, `vec2Scale`, `vec2Norm` |
| `ndarray` | crates.io:ndarray | - | Zero-heap fixed-capacity 2D/N-D numerical array with stride indexing, matmul, transpose… | `Array2D`, `zeros`, `filled`, `eye`, `fromSlice` |
| `nibble_vec` | crates.io:nibble_vec | `nibble-vec` | Zero-heap 4-bit nibble vector for radix trees and prefix compression | `nvecMaxNibbles`, `nvecGetRaw`, `NibbleVec`, `new`, `fromBytes` |
| `pathfinding` | crates.io:pathfinding | `bellman-ford`, `dijkstra` | Zero-allocation weighted shortest-path engine with Dijkstra, Bellman-Ford negative-cycle… | `ShortestPaths`, `isReachable`, `distanceTo`, `reconstructPath`, `emptyShortestPaths` |
| `simplify-js` | npm:simplify-js | `douglas-peucker` | Zero-heap Ramer-Douglas-Peucker 2D polyline simplification for GPS tracks and vector grap… | `SIMPLIFY_MAX_STACK_PTS`, `Pt2`, `Point2D`, `Point3D`, `getSqDist` |
| `smawk` | crates.io:smawk | - | Zero-heap SMAWK / monotone matrix row-minima algorithm and total monotonicity checker in… | `rowMinima`, `colMinima`, `isMonge`, `isTotallyMonotone`, `reduce` |
| `toml_edit` | crates.io:toml_edit, crates.io:toml_parser | `toml-edit` | Zero-allocation TOML v1.0 document parser, typed query/mutation engine, and canonical for… | `tmeStripComment`, `tmeParseInt`, `tmeWriteByte`, `tmeWriteQuotedStr`, `tmeWriteEntry` |
| `toml_writer` | crates.io:toml_writer, crates.io:toml_write | `toml-stringify` | Zero-heap TOML 1.0 serializer and formatter (bare/quoted keys, escaped strings, tables, a… | `isBareKey`, `TomlWriter`, `init`, `asSlice`, `putByte` |
| `victor` | npm:victor, crates.io:euclid | `vec2` | Zero-allocation 2D vector math and planar geometry library with built-in pure-CP sqrt/sin… | `Vec2`, `v2Abs`, `v2Sqrt`, `v2WrapPi`, `v2Sin` |
| `xml-name-validator` | npm:xml-name-validator, npm:xmlchars | `xmlchars` | Zero-allocation W3C XML 1.0 (5th Ed.) & Namespaces in XML 1.0 Char, Name, NCName, and QNa… | `XnvDecoded`, `xnvDecodeUtf8`, `xnvValidateName`, `isXmlChar`, `isNameStartChar` |

## 3. Crypto, Hashing & Security

> 密码学 / 哈希 / JWT / 签名 / 安全编码（共 170 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/mbedtls` | c:mbedtls | - | ARM Mbed TLS 3.6.2 core cryptography suite (SHA-256/512, AES-GCM, ChaCha20-Poly1305, Base… | `cp_mbedtls_version`, `cp_mbedtls_sha256`, `cp_mbedtls_aes_gcm_roundtrip_test`, `versionInto`, `sha256` |
| `@cap/sodium` | c:libsodium | - | libsodium 1.0.20 modern cryptography suite (Ed25519, XChaCha20-Poly1305 AEAD, BLAKE2b, CS… | `sodium_init`, `sodium_version_string`, `randombytes_buf`, `crypto_sign_ed25519_keypair`, `crypto_sign_ed25519_detached` |
| `@cap/xxhash` | crates.io:xxhash-rust, c:xxHash | - | xxHash 0.8.3 extremely fast non-cryptographic hash algorithm (XXH32/XXH64/XXH3) | `XXH_versionNumber`, `XXH32`, `XXH64`, `XXH3_64bits`, `versionNumber` |
| `@paralleldrive/cuid2` | npm:@paralleldrive/cuid2 | - | Zero-heap collision-resistant, URL-safe, lowercase CUID2 ID generator and validator (clea… | `c2Mix`, `c2Base36Char`, `c2LetterChar`, `isCuid2`, `isCuid2WithBounds` |
| `@sapphire/snowflake` | npm:@sapphire/snowflake, crates.io:sonyflake | `snowflaked` | Zero-heap 64-bit Twitter/Discord Snowflake distributed ID generator, decomposer, clock-ro… | `SnowflakeParts`, `SnowflakeGenerator`, `compose`, `decompose`, `initGenerator` |
| `@sindresorhus/fnv1a` | npm:@sindresorhus/fnv1a, crates.io:const-fnv1a-hash | `fnv-plus`, `fnv1a`, `fnv1a-const` | Zero-heap FNV-1 and FNV-1a 32-bit and 64-bit streaming non-cryptographic hash functions | `fnv64OffsetBasis`, `fnv64Prime`, `mulWrap32`, `mulFnv64Prime`, `fnv1a32Update` |
| `@web/cache` | cp-native | - | Official zero-heap response caching and Stripe-style Idempotency-Key plugin for cap:web | `CacheConfig`, `CacheEntry`, `matches`, `bodySlice`, `ctSlice` |
| `@web/jwt` | npm:jsonwebtoken, npm:jose | `jwa` | Official zero-heap HS256 JWT authentication plugin for cap:web (pure-CP SHA-256, HMAC-SHA… | `rotr32`, `sha256Compress`, `Sha256Hasher`, `init`, `update` |
| `accept-header` | crates.io:accept-header | - | Zero-heap RFC 7231 HTTP Accept header parser and media-type negotiator with quality-facto… | `acphFindSlash`, `acphIsStar`, `acphMediaSpecificity`, `acphMatchesRange`, `acphEmptyEntry` |
| `adler2` | crates.io:adler2 | `adler`, `adler-32`, `adler32` | Zero-heap RFC 1950 Adler-32 checksum with streaming, rolling window update, and combine i… | `ADLER32_MOD`, `ADLER32_NMAX`, `Adler32`, `init`, `new` |
| `aes` | crates.io:aes | - | Zero-allocation pure CP FIPS-197 AES-128, AES-192, and AES-256 block cipher (RustCrypto a… | `aesXtime`, `aesMul`, `aesSubBytes`, `aesInvSubBytes`, `aesShiftRows` |
| `aes-gcm` | crates.io:aes-gcm | - | Zero-allocation NIST SP 800-38D AES-128-GCM and AES-256-GCM AEAD authenticated encryption… | `agcmZeroBlock`, `agcmMakeCounterBlock`, `agcmCtEq16`, `agcmComputeTag`, `Aes128Gcm` |
| `ahash` | crates.io:ahash | - | Zero-allocation randomized high-speed non-cryptographic hasher with 4-key RandomState, fo… | `makeU64`, `addWrap64`, `mulWrap64`, `pow2_64`, `rotl64` |
| `ajv` | npm:ajv, crates.io:schemars | `jsonschema`, `zod` | Zero-heap JSON Schema Draft-07 / 2020-12 validation engine for CP (clean-room MIT impleme… | `ajvIsSpace`, `ajvTrimBounds`, `ajvParseNumber`, `ajvDecodeJsonString`, `ajvScanValue` |
| `base16ct` | crates.io:base16ct | `ct-hex` | Pure CP zero-allocation constant-time (table-free) Base16 / Hex encoder and strict decode… | `HexDecodeResult`, `b16InRange`, `b16EncodeNibbleLower`, `b16EncodeNibbleUpper`, `b16DecodeNibble` |
| `blake2` | crates.io:blake2 | - | Zero-allocation RFC 7693 BLAKE2s-256 streaming cryptographic hash & keyed MAC (Rust blake… | `bl2sAdd2`, `bl2sAdd3`, `bl2sRotr16`, `bl2sRotr12`, `bl2sRotr8` |
| `block-buffer` | crates.io:block-buffer, crates.io:crypto-common | `block-padding`, `digest-block` | Zero-allocation fixed-size block streaming buffers (64/128-byte) and cryptographic paddin… | `bbWriteBe64`, `bbWriteLe64`, `BlockBuffer64`, `new`, `remaining` |
| `block-padding` | crates.io:block-padding | `cipher` | Zero-allocation PKCS#7 (constant-time padding-oracle-resistant unpad), ISO 7816-4, ANSI X… | `bpCopyBytes`, `pkcs7Pad`, `pkcs7UnpadCt`, `iso7816Pad`, `iso7816Unpad` |
| `bn.js` | npm:bn.js, crates.io:primitive-types | `bignumber.js`, `u256`, `uint` | Zero-allocation 256-bit unsigned big integer arithmetic (4x u64 limbs) | `Add64Res`, `Sub64Res`, `Mul64Res`, `addWithCarry64`, `subWithBorrow64` |
| `borsh` | crates.io:borsh | `borsh-derive` | Zero-allocation canonical little-endian Borsh binary serializer and deserializer | `i32ToBits`, `bitsToI32`, `i64ToBits`, `bitsToI64`, `BytesSpan` |
| `bwt` | crates.io:bwt | `burrows-wheeler`, `mtf` | Zero-allocation Burrows-Wheeler Transform (BWT) and Move-To-Front (MTF) reversible compre… | `BwtResult`, `cmpRotations`, `bwtForward`, `bwtInverse`, `mtfEncode` |
| `cache-control-parser` | npm:cache-control-parser | - | Zero-allocation RFC 9111 HTTP Cache-Control parser, formatter, and shared/private TTL cal… | `unquote`, `parseNonNegI64`, `writeStrChecked`, `writeU64Checked`, `appendDirectiveFlag` |
| `cbc` | crates.io:cbc | - | Zero-allocation pure CP AES-128-CBC and AES-256-CBC block cipher mode with PKCS#7 padding… | `cbcmReadBlock`, `cbcmWriteBlock`, `cbcmXorBlock`, `cbcmValidatePkcs7`, `aes128CbcEncryptBlocks` |
| `chacha20` | crates.io:chacha20 | - | Zero-allocation RFC 8439 ChaCha20 stream cipher (Rust chacha20 crate parity) | `cc20Add32`, `cc20Rotl16`, `cc20Rotl12`, `cc20Rotl8`, `cc20Rotl7` |
| `chacha20poly1305` | crates.io:chacha20poly1305 | - | Pure CP zero-allocation RFC 8439 ChaCha20-Poly1305 and XChaCha20-Poly1305 AEAD cipher (re… | `cp20Add32`, `cp20Rotl32`, `cp20ReadU32Le`, `cp20WriteU32Le`, `cp20WriteU64Le` |
| `change-case` | npm:change-case | `camelcase`, `convert_case`, `heck`, `idna` | Zero-heap full-featured case conversion library covering all 12 change-case v5 styles (ca… | `ccaseIsUpper`, `ccaseIsLower`, `ccaseIsDigit`, `ccaseIsAlnum`, `ccaseToUpper` |
| `clf-parser` | npm:clf-parser | `apache-log`, `nginx-log` | Zero-allocation Apache/Nginx Common Log Format (CLF) and Combined Log Format parser and f… | `ClfRecord`, `invalidClf`, `isClfSpace`, `isLineEnd`, `parseClf` |
| `codespan-reporting` | crates.io:codespan-reporting | - | Zero-heap Rustc-style multi-line source code diagnostic renderer with line numbers, gutte… | `DiagSeverity`, `LineCol`, `Diagnostic`, `csrDigitWidth`, `severityLabel` |
| `commander` | npm:commander | `cac`, `clap`, `minimist`, `yargs` | Zero-allocation CLI command framework (npm commander v12 parity) composing yargs-parser a… | `cmdAppendByte`, `cmdIsFlagSep`, `cmdTrim`, `cmdEmptyItem`, `cmdMakeItem` |
| `const-oid` | crates.io:const-oid | `asn1-oid`, `oid` | Pure CP zero-allocation ITU-T X.690 ASN.1 Object Identifier (OID) parser, encoder, and co… | `coidZeroArcs`, `coidZeroDer`, `coidEncodeBase128U64`, `coidEncodeArcsToDer`, `coidWriteU32Dec` |
| `content-security-policy-builder` | npm:content-security-policy-builder | `csp`, `helmet-csp` | Zero-allocation W3C Content-Security-Policy 3 header builder and parser | `isValidDirectiveName`, `isValidSourceValue`, `CspBuilder`, `init`, `addDirective` |
| `crc16` | crates.io:crc16 | `crc-16`, `modbus-crc` | Zero-heap industrial CRC-16 checksums (CCITT-FALSE, XMODEM, MODBUS, KERMIT, ARC/IBM, USB)… | `reflectU16`, `crc16BuildTable`, `Crc16Hasher`, `initCustom`, `initCcittFalse` |
| `crc32c` | crates.io:crc32c | - | Zero-heap pure-CP CRC-32C (Castagnoli) checksum with streaming append, GF(2) combine, and… | `c32cByteStep`, `c32cGf2MatrixTimes`, `c32cGf2MatrixSquare`, `crc32cAppend`, `crc32c` |
| `crc32fast` | crates.io:crc32fast | - | Zero-heap IEEE 802.3 CRC-32 streaming Hasher with GF(2) combine, reset, and one-shot hash… | `crcByteStep`, `crcBuildTables`, `crcGf2MatrixTimes`, `crcGf2MatrixSquare`, `combineCrc32` |
| `crc64fast` | crates.io:crc64fast | `crc-64`, `crc64` | Zero-allocation 64-bit CRC checksum engine supporting ECMA-182, CRC-64/XZ, and CRC-64/GO… | `makeU64`, `buildSlice4Table`, `updateReflectedSlice4`, `updateNormalSlice4`, `Crc64Hasher` |
| `crc8` | crates.io:crc8 | `crc-8` | Zero-allocation CRC-8 checksum library (SMBus, Maxim 1-Wire, SAE-J1850, AUTOSAR, CDMA2000… | `reflect8`, `Crc8Hasher`, `initCustom`, `initSmbus`, `initMaxim` |
| `cronstrue` | npm:cronstrue | `cron-descriptor`, `cron-to-text` | Zero-allocation Cron expression to human-readable English & Chinese natural language tran… | `Locale`, `CronDescOptions`, `english`, `chinese`, `FieldItem` |
| `crypto-bigint` | crates.io:crypto-bigint, crates.io:num-bigint-dig | - | Zero-allocation constant-time fixed-width 256-bit unsigned integer (U256) arithmetic and… | `cbiMask64`, `cbiAllOnes64`, `cbiCtMask`, `cbiReadBeU64`, `cbiReadLeU64` |
| `ctr` | crates.io:ctr | - | Zero-allocation NIST SP 800-38A AES-CTR stream cipher modes (Ctr128BE / Ctr128LE) with O… | `ctrZeroBlock`, `ctrAddBe128`, `ctrAddLe128`, `Aes128Ctr128Be`, `new` |
| `curve25519-dalek` | crates.io:curve25519-dalek, crates.io:x25519-dalek | - | Zero-allocation constant-time RFC 7748 X25519 elliptic curve Diffie-Hellman and GF(2^255… | `c25Carry`, `c25Sel`, `FieldElement`, `fromBytes`, `toBytes` |
| `d3-shape` | npm:d3-shape | - | Pure CP SVG shape and pie chart path generator (line, step, arc, pie) | `Point2D`, `PieSlice`, `d3shWriteByte`, `d3shWriteStr`, `d3shWriteU64` |
| `der` | crates.io:der, crates.io:der-parser | `asn1-der`, `pkcs8`, `spki` | Zero-allocation ITU-T X.690 ASN.1 DER encoder and strict decoder reusing const-oid for OI… | `derEmptySlice`, `derMinBytesUsize`, `DerHeader`, `DerTlvResult`, `DerSliceResult` |
| `deranged` | crates.io:deranged | `ranged-int` | Zero-heap ranged bounded integers with checked, saturating, and clamped arithmetic matchi… | `RangedI64`, `new`, `newSaturating`, `get`, `min` |
| `destroy` | npm:destroy | - | Zero-heap safe idempotent stream and file-descriptor destroyer with lifecycle completion… | `DestroyableStream`, `generic`, `readFile`, `zlib`, `isDestroyed` |
| `did-resolver` | npm:did-resolver, crates.io:ssi-dids | `did-jwt`, `did-url` | Zero-heap W3C DID Core 1.0 Decentralized Identifier & DID URL parser, strict character va… | `DidUrl`, `isValidMethod`, `isValidMethodId`, `parseDid`, `appendSlice` |
| `doctrine` | npm:doctrine | - | Zero-allocation JSDoc comment parser extracting description and @param/@returns/@type/@de… | `JsDocTag`, `docIsSpace`, `docStripLinePrefix`, `docTagHasName`, `docParseTagLine` |
| `ecdsa` | crates.io:ecdsa | `signature` | Pure CP zero-allocation ECDSA signature codec (RFC 3279 ASN.1 DER <-> fixed r\|\|s for P… | `ecsigZero48`, `ecsigIsAllZero`, `ecsigP256Order`, `ecsigP256HalfOrder`, `ecsigCmpBe32` |
| `ecdsa-sig-formatter` | npm:ecdsa-sig-formatter | - | Zero-allocation ASN.1 DER <-> JOSE IEEE P1363 (r \|\| s) ECDSA signature converter for ES… | `EcdsaAlg`, `paramBytes`, `esfParseDerInt`, `esfTrimLeadingZeros`, `derToJose` |
| `ed25519` | crates.io:ed25519, crates.io:ed25519-dalek | - | Zero-heap RFC 8032 Ed25519 signature & key containers, canonical scalar S < L validation… | `ed25Zero32`, `ed25Zero64`, `ed25GroupOrderL`, `ed25SpkiPrefix`, `ed25Pkcs8Prefix` |
| `envsubst` | npm:dotenv-expand, crates.io:envsubst | `envsub`, `shellexpand` | Zero-allocation POSIX / Docker / K8s environment variable template expansion engine (dote… | `isVarStart`, `isVarCont`, `EnvMap`, `init`, `set` |
| `escape-html` | npm:escape-html, npm:entities | `decode-html` | - | `needsHtmlEscape`, `escapedHtmlLen`, `escapeHtml`, `unescapeHtml` |
| `fastrand` | crates.io:fastrand | `wyrand` | Zero-allocation WyRand 64-bit PRNG with unbiased range sampling, 53-bit unit floats, Fish… | `addWrap64`, `mulWide64Xor`, `i64ToOrderedU64`, `orderedU64ToI64`, `Rng` |
| `file-entry-cache` | npm:file-entry-cache | `flat-cache` | Zero-heap incremental build and lint file metadata cache in pure CP (covers flat-cache) | `FileCacheEntry`, `fecStrEq`, `fecEmptyEntry`, `fecPathExists`, `FileEntryCache` |
| `filenamify` | npm:filenamify | - | Zero-allocation cross-platform safe filename sanitizer (npm filenamify v6 parity) | `fnmIsInvalidChar`, `fnmHasInvalidChar`, `fnmToLowerAscii`, `fnmEq3IgnoreCase`, `fnmMatchAt` |
| `fletcher` | crates.io:fletcher | `fletcher16`, `fletcher32` | Zero-heap Fletcher-16, Fletcher-32, and Fletcher-64 position-sensitive checksums in pure… | `Fletcher16`, `new`, `init`, `withInitialValues`, `update` |
| `fnv` | crates.io:fnv | `fnv1a` | Zero-allocation FNV-1a 32/64-bit and Rust rustc-hash FxHash 64-bit streaming non-cryptogr… | `mulWrap32`, `mulWrap64`, `rotl64By5`, `Fnv32Hasher`, `init` |
| `foldhash` | crates.io:foldhash | - | Zero-allocation 64x64->128-bit folded-multiply non-cryptographic hasher with Fast and Qua… | `makeU64`, `addWrap64`, `foldedMultiply`, `byteShift64`, `initFoldSeed` |
| `futoin-hkdf` | npm:futoin-hkdf | `hkdf` | Pure CP zero-allocation RFC 5869 HKDF-SHA256 key derivation function (RustCrypto hkdf par… | `hkdfStreamingHmac`, `hkdfExtract`, `hkdfExpand`, `hkdfDerive` |
| `handlebars` | npm:handlebars | `handlebars-rust`, `minijinja`, `mustache`, `tera` | Zero-allocation Handlebars template engine (npm handlebars v4 parity) composing escape-ht… | `HbsEntry`, `HbsContext`, `new`, `setStr`, `setBool` |
| `heck` | crates.io:heck | `convert_case` | Zero-allocation Rust heck-compatible case conversion engine (PascalCase, camelCase, snake… | `HckRune`, `hckDecodeUtf8`, `hckClassify`, `hckToLowerCp`, `hckToUpperCp` |
| `helmet` | npm:helmet | `content-security-policy-builder`, `csp-header` | Zero-heap HTTP security response headers policy generator (CSP, HSTS, COOP, CORP, X-Frame… | `HelmetOptions`, `defaultStrict`, `minimal`, `hlmWriteByte`, `hlmWriteStr` |
| `hex` | crates.io:hex | `const-hex`, `hex-encode` | Zero-allocation hexadecimal encoder/decoder, fixed-width integer hex formatter, and canon… | `appendByte`, `encodeHex`, `encodeHexUpper`, `isValidHex`, `decodeHex` |
| `hex-rgb` | npm:hex-rgb, npm:colord | `colord`, `rgb-hex`, `tinycolor2` | Zero-allocation CSS hex color (#RGB, #RGBA, #RRGGBB, #RRGGBBAA) parser, formatter, Porter… | `Rgba`, `parseHexColor`, `formatHex6`, `formatHex8`, `packRgba32` |
| `hexdump-nodejs` | npm:hexdump-nodejs, crates.io:pretty-hex | `buffer-hexdump`, `hexplay` | Zero-allocation canonical hexdump -C 16-byte-per-line binary debugger, spaced hex encoder… | `buildPrintableLut`, `formatLine`, `formatDump`, `encodeHexSpaced`, `firstDiffOffset` |
| `hkdf` | crates.io:hkdf | - | Zero-heap RFC 5869 HKDF-SHA256 key derivation function (extract, expand, one-shot) (crate… | `HKDF_HASH_LEN`, `HKDF_MAX_OKM_LEN`, `HKDF_SHA256_HASH_LEN`, `HKDF_SHA256_MAX_OKM_LEN`, `HKDF_SHA384_HASH_LEN` |
| `hmac` | crates.io:hmac | - | Zero-heap RFC 2104 streaming HMAC-SHA256 MAC with constant-time verify and hex output (cr… | `HMAC_SHA256_LEN`, `HMAC_BLOCK_SIZE`, `HMAC_SHA512_LEN`, `HMAC_SHA512_BLOCK_SIZE`, `ctEqualBytes` |
| `http-cache` | crates.io:moli-http-cache | `@cap/http-cache` | RFC 9111 HTTP caching engine for CP with disk sharded persistence, in-memory store, Vary… | - |
| `http-digest-client` | npm:http-digest-client, crates.io:digest_auth | `digest-fetch` | Zero-allocation RFC 7616 / RFC 2617 HTTP Digest Authentication challenge & authorization… | `DigestChallenge`, `DigestResponse`, `digIsSpace`, `trimSlice`, `stripDigestPrefix` |
| `http-range-header` | crates.io:http-range-header | - | - | `RangePosition`, `SyntacticByteRange`, `ValidatedByteRange`, `byteLen`, `hrhIsSpace` |
| `http-status-codes` | npm:http-status-codes | - | Zero-allocation RFC 9110, WebDAV, and Cloudflare HTTP status code constants, bidirectiona… | `StatusClass`, `reasonPhrase`, `isSep`, `eqNormalizedPhrase`, `codeFromPhrase` |
| `immer` | npm:immer | `immer-patches` | Zero-heap structured state patches (Immer / RFC 6902) and RFC 6901 JSON Pointer codec wit… | `PatchOp`, `StatePatch`, `StateEntry`, `immpStrEq`, `immpWriteByte` |
| `jsbarcode` | npm:jsbarcode | `barcoders`, `bwip-js`, `ean13` | Zero-allocation 1D barcode encoder & SVG renderer (JsBarcode / barcoders parity: EAN-13… | `Barcode`, `empty`, `pushBit`, `pushBits`, `pushWidths` |
| `json-schema-traverse` | npm:json-schema-traverse | - | Zero-allocation JSON Schema traversal engine with RFC 6901 JSON Pointer generation | `SchemaNodeKind`, `SchemaVisitEvent`, `pointer`, `schemaSlice`, `JstvSpan` |
| `jwt-decode` | npm:jwt-decode, crates.io:jsonwebtoken | `jws` | Zero-allocation RFC 7519 JWT segment splitter, Base64URL decoder, exp/nbf leeway validato… | `JwtParts`, `invalidParts`, `b64UrlVal`, `splitToken`, `decodeBase64Url` |
| `kafkajs` | npm:kafkajs, crates.io:rdkafka | `rskafka` | Zero-allocation Apache Kafka / Redpanda topic validator, official Murmur2 DefaultPartitio… | `TopicPartition`, `isTopicChar`, `isValidTopicName`, `hasMetricCollisionRisk`, `murmur2` |
| `kalman-filters` | crates.io:kalman-filters | `kalman`, `kfilter` | Zero-allocation 1D scalar and 2D constant-velocity Kalman filters with Joseph-form covari… | `Kalman1D`, `init`, `predict`, `update`, `step` |
| `ksuid` | npm:ksuid, crates.io:svix-ksuid | `ksuid-rs`, `svix-ksuid` | Zero-heap Segment KSUID (20-byte K-Sortable Unique IDentifier) 27-character Base62 encode… | `Ksuid`, `b62Char`, `b62Val`, `fromParts`, `timestampSecs` |
| `lerp` | npm:lerp, npm:eases | `clamp`, `easing`, `easing-functions`, `remap` | Zero-heap interpolation, range remapping, angle conversion, and easing curves in pure CP | `absF64`, `minF64`, `maxF64`, `clamp`, `clamp01` |
| `lodash` | npm:lodash, npm:dot-prop | `lodash-es`, `underscore` | Zero-allocation dot-path parser and deep JSON path reader (dot-prop / lodash.get / dlv pa… | `PathSegment`, `ParsedDotPath`, `get`, `emptySegment`, `invalidPath` |
| `lru-cache` | npm:lru-cache, crates.io:lru | `hashlink`, `lru`, `quick-lru` | Zero-allocation O(1) LRU cache with intrusive doubly-linked list, open-addressing FNV-1a… | `fnv1a64`, `copyBytes`, `LruConfig`, `LruStats`, `hitRate` |
| `md-5` | crates.io:md-5 | `md5` | Zero-allocation RFC 1321 MD5 cryptographic hash streaming implementation (Rust md-5/md5 c… | `md5Add32`, `md5Add4`, `md5Rotl32`, `md5ShiftAt`, `md5ConstAt` |
| `merge-descriptors` | npm:merge-descriptors, npm:defu | `defaults`, `extend-shallow` | Zero-allocation property descriptor table and safe descriptor merge engine for CP (clean… | `mgdStrEq`, `PropDescriptor`, `data`, `readonly`, `mgdEmptyDesc` |
| `micromark-util-sanitize-uri` | npm:micromark-util-sanitize-uri | `micromark-util-encode` | Zero-allocation safe URI sanitizer and RFC 3986 percent-encoder blocking unsafe schemes | `surIsSafeUriByte`, `isSafeUri`, `sanitizeUri` |
| `miniz_oxide` | crates.io:miniz_oxide | `fflate`, `flate2`, `pako` | Single-file lossless compression & ZIP archive creation/extraction engine (miniz 3.0.2) | `cp_miniz_version`, `cp_miniz_zip_create_single`, `cp_miniz_zip_extract_entry`, `cp_miniz_free`, `tdefl_compress_mem_to_heap` |
| `morse-decoder` | npm:morse-decoder, crates.io:morse | `morse` | Zero-heap ITU-R M.1677 International Morse Code encoder and decoder supporting A-Z, 0-9… | `encodeChar`, `decodeSymbol`, `encodeText`, `decodeText` |
| `morton-encoding` | crates.io:morton-encoding | `hilbert`, `zorder` | Zero-allocation 2D/3D Z-Order (Morton) bit-interleaving codec and 2D Hilbert space-fillin… | `Point2D`, `Point3D`, `splitBy1`, `compactBy1`, `encode2D` |
| `murmur3` | crates.io:murmur3, npm:imurmurhash | `fastmurmur3`, `murmurhash3js` | Zero-heap MurmurHash3 (32-bit x86 & 128-bit x64) deterministic non-cryptographic hash fun… | `rotl32`, `rotl64`, `fmix32`, `fmix64`, `murmur3_32` |
| `mustache` | npm:mustache | - | Zero-heap Mustache v1.4 logic-less template engine for CP with XSS-safe HTML escaping via… | `mstCopyBytes`, `mstAppendSlice`, `mstAppendByte`, `mstFindSubstr2`, `mstFindSubstr3` |
| `nanoid` | npm:nanoid | - | Zero-heap, URL-safe, bitmask-unbiased unique ID generator with custom alphabet and determ… | `nidStepState`, `nidBitmask`, `nidContainsByte`, `nanoidFromBytes`, `customAlphabetFromBytes` |
| `nohash-hasher` | crates.io:nohash-hasher | - | Zero-overhead identity integer hasher and Fibonacci/SplitMix64 integer key mixers for has… | `INT_TABLE_CAP`, `IntHasher`, `writeU8`, `writeU16`, `writeU32` |
| `nth-check` | npm:nth-check | - | Zero-allocation CSS :nth-child(An+B) microsyntax parser and index matcher | `NthRule`, `matches`, `parseNth`, `nthCheck` |
| `num-conv` | crates.io:num-conv | `checked-cast` | Zero-heap lossless widening, explicit truncating, checked, and saturating integer convers… | `CheckedU8`, `CheckedU16`, `CheckedU32`, `CheckedI8`, `CheckedI16` |
| `oid-registry` | crates.io:oid-registry | - | Zero-allocation static X.509/PKCS/TLS/NIST/RFC OID registry with DER OID encoder and deco… | `OidEntry`, `oidrEntryAt`, `oidrStrEq`, `oidEntryCount`, `lookupOid` |
| `on-finished` | npm:on-finished | - | Zero-heap HTTP message/stream completion tracker with once-only finish/error/close lifecy… | `ListenerSlot`, `StreamLifecycle`, `new`, `isFinished`, `isReadableFinished` |
| `oorandom` | crates.io:oorandom | - | Zero-heap deterministic PCG32 (XSH RR 64/32) and dual-stream PCG64 PRNG in pure CP (model… | `oorStep`, `oorOutput`, `oorAdvanceState`, `Rand32`, `newInc` |
| `ordered-float` | crates.io:ordered-float | - | Zero-heap IEEE-754 total ordering, canonical hashing, and NaN-safe min/max/clamp for f64… | `isNanF64`, `isInfiniteF64`, `isFiniteF64`, `cmpOrderedF64`, `eqOrderedF64` |
| `ordered-multimap` | crates.io:ordered-multimap | - | Zero-heap insertion-ordered multimap supporting multiple values per key | `ommEmptyStrings`, `ommStrEq`, `OrderedMultiMap`, `new`, `append` |
| `parse-link-header` | npm:parse-link-header | `http-link-header`, `parse_link_header` | Zero-allocation RFC 8288 HTTP Link header parser and builder with GitHub/REST pagination… | `LinkEntry`, `empty`, `relMatches`, `LinkHeader`, `entryAt` |
| `password-hash` | crates.io:password-hash | - | Zero-allocation pure CP PHC string format parser, serializer, and constant-time comparato… | `PhcParam`, `PhcHash`, `phchEmptyHash`, `phchIsLowerAlnumHyphen`, `phchIsParamValueChar` |
| `pathe` | npm:pathe, npm:path-is-absolute | - | Zero-allocation universal POSIX-normalized path utilities preserving Windows drive letter… | `pthIsSep`, `pthIsAlpha`, `pthIsSchemeChar`, `pthHasDrivePrefix`, `pthProtocolPrefixLen` |
| `pbkdf2` | crates.io:pbkdf2 | - | Pure CP zero-allocation RFC 2898 / RFC 8018 PBKDF2-HMAC-SHA256 password-based key derivat… | `Pbkdf2Pads`, `pbkdf2InitPads`, `pbkdf2HmacSaltBlock`, `pbkdf2Hmac32`, `pbkdf2HmacSha256` |
| `pcg-random` | npm:pcg-random | `pcg32` | Zero-heap Melissa O'Neill PCG-XSH-RR 32-bit deterministic PRNG with stream separation, un… | `pcgMult`, `defaultStream`, `add64`, `mul64`, `rotr32` |
| `pem` | crates.io:pem, crates.io:rustls-pemfile | `pem-jwk`, `pem-rs`, `pemfile`, `rfc7468` | Zero-heap RFC 7468 PEM armor multi-block parser, validator, and 64-column wrapped encoder… | `PemBlock`, `PemBundle`, `isValidLabel`, `parsePemFrom`, `parsePem` |
| `pem-rfc7468` | crates.io:pem-rfc7468 | - | Zero-allocation RFC 7468 PEM encoder and strict decoder reusing base64ct for constant-tim… | `PemLabel`, `empty`, `isEmpty`, `PemSlice`, `isOk` |
| `phf_generator` | crates.io:phf_generator | `phf`, `phf_shared` | Zero-allocation CHD Displace-Hash-Compress perfect hash table builder and O(1) lookup | `add64`, `mul64`, `mix64`, `PhfHashes`, `PhfBuildResult` |
| `pkcs1` | crates.io:pkcs1 | - | Zero-allocation RFC 8017 PKCS#1 RSAPublicKey and RSAPrivateKey DER/PEM codec reusing der… | `pk1WriteBigUint`, `pk1ReadBigUint`, `RsaPublicKey`, `empty`, `new` |
| `pkcs8` | crates.io:pkcs8 | - | Zero-allocation RFC 5958 PKCS#8 PrivateKeyInfo / OneAsymmetricKey & RFC 8410 Ed25519 DER… | `Pk8LenDecode`, `pk8ZeroPrivBuf`, `pk8ZeroPubBuf`, `pk8DerLenSize`, `pk8WriteDerLen` |
| `poly1305` | crates.io:poly1305 | - | Pure CP zero-allocation RFC 8439 Poly1305 one-time authenticator (Donna 26-bit limbs + co… | `p1305ReadU32Le`, `p1305WriteU32Le`, `Poly1305`, `init`, `processBlock` |
| `priority-queue` | crates.io:priority-queue | `heap-js`, `indexed-heap` | Zero-allocation Indexed Binary Min-Heap with O(log N) dynamic changePriority and arbitrar… | `PqItem`, `IndexedMinHeap`, `init`, `len`, `isEmpty` |
| `prom-client` | npm:prom-client | `openmetrics`, `prometheus` | Zero-heap Prometheus / OpenMetrics text exposition format serializer with strict metric/l… | `Label`, `isValidMetricName`, `isValidLabelName`, `PromWriter`, `init` |
| `properties-reader` | npm:properties-reader | `java-properties` | Zero-heap Java / Spring Boot / i18n .properties parser and formatter with =/:/space separ… | `PropEntry`, `isLineWs`, `EscDecodeResult`, `decodeEscapeInto`, `Properties` |
| `proxy-protocol-js` | npm:proxy-protocol-js, crates.io:ppp | `findhit-proxywrap`, `proxy-header` | Zero-heap HAProxy PROXY Protocol v1 (ASCII) and v2 (binary) parser and encoder for L4 cli… | `ProxyV1Header`, `ProxyV2Header`, `isV1Prefix`, `isV2Signature`, `parsePortStrict` |
| `pure-rand` | npm:pure-rand | - | Zero-allocation pure functional immutable PRNG (Xoroshiro128Plus, SplitMix64 seeding, jum… | `prRotl64`, `prSplitMix64Step`, `Xoroshiro128Plus`, `fromSeed`, `fromState` |
| `rand_chacha` | crates.io:rand_chacha, crates.io:ppv-lite86 | `chacha-simd`, `chacha20-rng` | Zero-allocation RFC 8439 ChaCha8 / ChaCha12 / ChaCha20 block function and CSPRNG | `crAdd32`, `crRotl32`, `crReadLe32`, `crWriteLe32`, `crQuarterRound` |
| `rand_distr` | crates.io:rand_distr | - | Zero-heap probability distribution samplers (Uniform, Normal Box-Muller, Exponential, Ber… | `rdstAbs`, `rdstSqrt`, `rdstLn`, `rdstCos`, `rdstOpen01` |
| `rand_hc` | crates.io:rand_hc | `rand-hc` | Zero-allocation HC-128 eSTREAM cryptographic stream cipher PRNG (Hongjun Wu specification… | `rhcRotr32`, `rhcRotl32`, `rhcF1`, `rhcF2`, `rhcG1` |
| `rand_pcg` | crates.io:rand_pcg | `oorandom`, `pcg32` | Zero-heap PCG32 (XSH-RR) pseudorandom number generator with independent streams and O(log… | `wrapAdd64`, `wrapMul64`, `U128Pair`, `mul64Full`, `wrapMul128` |
| `rand_xorshift` | crates.io:rand_xorshift, npm:xorshift | `xorshift`, `xorshift128` | Pure CP zero-allocation Marsaglia Xorshift PRNG family: XorShift128 (rand_xorshift parity… | `xsU64FromHalves`, `xsAddWrap64`, `xsMulWrap64`, `xsSplitMixNext`, `xsReadU32Le` |
| `rand_xoshiro` | crates.io:rand_xoshiro | `xoshiro256` | Zero-allocation Blackman & Vigna xoshiro256** PRNG with SplitMix64 seeding, unbiased next… | `Xoshiro256`, `makeU64`, `rotl7`, `rotl45`, `splitmix64Next` |
| `rfc6979` | crates.io:rfc6979 | `hmac-drbg` | Pure CP zero-allocation RFC 6979 deterministic ECDSA nonce generator (HMAC-SHA256 DRBG, R… | `rfcCopy32`, `rfcCmpBe32`, `rfcIsNonZero32`, `rfcOrderValid32`, `rfcSubBe32` |
| `ripemd` | crates.io:ripemd | `ripemd160` | Zero-heap pure-CP RIPEMD-160 160-bit cryptographic hash function (crates.io ripemd equiva… | `rmdAdd`, `rmdAdd3`, `rmdAdd4`, `rmdRol`, `rmdNot` |
| `rot13-cipher` | npm:rot13-cipher, crates.io:rot13 | `caesar-shift` | Zero-heap ROT13, ROT47, arbitrary Caesar shift, and Atbash alphabet substitution utilities | `shiftLetter`, `rot13`, `rot13InPlace`, `rot47`, `caesar` |
| `rustc-hash` | crates.io:rustc-hash | `fxhash` | Zero-heap pure-CP fast non-cryptographic FxHasher (64-bit & 32-bit, crates.io rustc-hash… | `fxhMul64`, `fxhMul32`, `fxhRotl64By5`, `fxhRotl32By5`, `fxhAddWord64` |
| `rustls-pemfile` | crates.io:rustls-pemfile | - | Zero-allocation streaming TLS PEM bundle reader for X.509 certificates, PKCS#8/PKCS#1/SEC… | `rpfStrEq`, `isPrivateKeyKind`, `classifyPemLabel`, `PemItem`, `makeEof` |
| `salsa20` | crates.io:salsa20 | - | Zero-heap Salsa20/20 stream cipher (256-bit key, 64-bit nonce) verified against official… | `s20Rotl`, `s20LoadLe32`, `s20StoreLe32`, `salsa20Block`, `salsa20Apply` |
| `schema-utils` | npm:schema-utils | - | Zero-heap configuration option schema validator in pure CP | `SchemaType`, `schemaTypeName`, `FieldConstraint`, `ValidationResult`, `SchemaProperty` |
| `seahash` | crates.io:seahash | - | Zero-heap pure-CP 4-lane parallel SeaHash 64-bit fast non-cryptographic hash function (cr… | `seaU64`, `seaMul64`, `seahashDiffuse`, `SeaHasher`, `new` |
| `sec1` | crates.io:sec1 | - | Pure CP zero-allocation SEC1 v2.0 elliptic curve point encoding & RFC 5915 ECPrivateKey D… | `Sec1LenDecode`, `sec1ZeroPointBuf`, `sec1ZeroPrivBuf`, `sec1DerLenSize`, `sec1WriteDerLen` |
| `server-timing` | npm:server-timing | `server-timing-header` | Zero-allocation W3C Server-Timing HTTP response header parser and formatter in pure CP | `TimingMetric`, `ParsedFloat`, `parseFloatSimple`, `parseSingleMetric`, `parseHeader` |
| `sha1` | crates.io:sha1, crates.io:sha1_smol | - | Zero-allocation FIPS 180-4 SHA-1 cryptographic hash streaming implementation (Rust sha1 c… | `sha1Add32`, `sha1Add5`, `sha1Rotl1`, `sha1Rotl5`, `sha1Rotl30` |
| `sha2` | crates.io:sha2 | - | Zero-heap FIPS 180-4 SHA-256 & SHA-224 streaming hashers with hex output (crates.io sha2… | `sh2HexDigit`, `sh2EncodeHex`, `Sha256`, `new`, `update` |
| `sharded-slab` | crates.io:sharded-slab | - | Zero-allocation O(1) generational slab allocator and ABA-safe handle pool (Rust slab + ge… | `SlabKey`, `equals`, `nextGeneration`, `SlabI64`, `init` |
| `shebang-command` | npm:shebang-command | `shebang-cmd` | Zero-allocation shebang executable command extractor reusing shebang-regex | `ShebangCmd`, `Parts`, `skipSpaces`, `scanTokenEnd`, `trimRight` |
| `shebang-regex` | npm:shebang-regex | `shebang` | Zero-allocation shebang (#!) line matcher and stripper | `ShebangMatch`, `hasShebang`, `matchShebang`, `stripShebang` |
| `shell-escape` | npm:shell-escape, crates.io:shell-escape | - | Zero-allocation POSIX sh and Windows CommandLineToArgvW argument escaper, command joiner… | `isSafePosixByte`, `isSafePosixWord`, `escapePosix`, `needsWindowsQuotes`, `escapeWindows` |
| `shell-quote` | npm:shell-quote | - | Zero-heap POSIX shell argument quoting and command-line tokenization in pure CP (modeled… | `isSafeBareChar`, `needsQuoting`, `quoteArg`, `quoteArgs`, `ParsedArgSpan` |
| `shellexpand` | crates.io:shellexpand | - | Zero-allocation shell-like tilde (~) and environment variable ($VAR, ${VAR}, ${VAR:-defau… | `EnvEntry`, `sexpIsVarStart`, `sexpIsVarChar`, `sexpStrEq`, `sexpLookup` |
| `shlex` | npm:shell-quote, crates.io:shlex | `shell-words`, `shlex-rs` | Zero-allocation POSIX shell quoting, command-line lexical splitting & injection guard (sh… | `ShlexError`, `SplitResult`, `empty`, `tokenAt`, `isSafeUnquotedChar` |
| `short-uuid` | npm:short-uuid | `short-uuid-rs`, `uuid-translator` | Zero-allocation 128-bit UUID to 22-char Flickr Base58 / Base62 / Cookie Base90 lossless s… | `parseHexNibble`, `hexNibbleLower`, `uuidToBytes`, `bytesToUuid`, `validateAlphabet` |
| `sieve-cache` | crates.io:sieve-cache | `quick_cache` | Zero-allocation NSDI'24 SIEVE cache eviction engine with static doubly-linked pool and op… | `SieveNode`, `emptyNode`, `mulWrap64`, `hashSlot`, `SieveCache` |
| `simd-adler32` | crates.io:simd-adler32, crates.io:crc-catalog | `adler32`, `crc` | Zero-allocation IEEE CRC-32, Castagnoli CRC-32C, Adler-32, and O(log N) CRC-32 combine en… | `buildCrcTable`, `Crc32Hasher`, `init`, `update`, `finalize` |
| `siphash` | npm:siphash | `siphash24` | Zero-allocation SipHash-2-4 and SipHash-1-3 keyed 64-bit HashDoS-resistant PRF | `shU64`, `shAdd64`, `shRotl64`, `shReadLe64`, `SipState` |
| `siphasher` | crates.io:siphasher | - | Zero-allocation SipHash-2-4 and SipHash-1-3 keyed streaming PRF/hashers (HashDoS-resistan… | `addWrap64`, `rotl64`, `SipState`, `sipRound`, `loadLe64` |
| `sketches-ddsketch` | crates.io:sketches-ddsketch | - | Zero-heap DDSketch relative-accuracy quantile sketch for low-memory latency statistics | `ddskZeroBuckets`, `ddskClampAlpha`, `ddskAddKeyCount`, `DDSketch`, `new` |
| `snowflake` | crates.io:snowflake | - | Zero-heap 64-bit Snowflake distributed ID generator, decoder, and comparator (Twitter/Dis… | `SnowflakeParts`, `encodeSnowflake`, `compose`, `decodeSnowflake`, `decompose` |
| `spdx` | crates.io:spdx | - | Zero-allocation SPDX 2.3 license expression parser, validator, and compatibility evaluator | `LicenseCategory`, `LicenseInfo`, `SpdxResult`, `getLicense`, `isIdChar` |
| `spdx-expression-parse` | npm:spdx-expression-parse, npm:spdx-license-ids | `spdx-exceptions` | Zero-allocation SPDX license expression recursive-descent AST parser and evaluator | `SpdxAstNode`, `SpdxAst`, `SpdxpState`, `spdxpEmptyNode`, `spdxpEmptyAst` |
| `statuses` | npm:statuses | `http-status`, `http-status-codes`, `http-status-rs` | Zero-heap RFC 9110 / IANA HTTP status code lookup, reason phrases, reverse lookup, and ca… | `message`, `codeFromMessage`, `isValid`, `isInformational`, `isSuccess` |
| `string_decoder` | npm:string_decoder | `string-decoder` | Zero-allocation streaming multi-byte UTF-8/UTF-16/Latin1/Base64 string decoder preserving… | `DecoderEncoding`, `sdecUtf8ExpectedLen`, `sdecPushReplacement`, `sdecPushCodePointUtf8`, `StringDecoder` |
| `subtle` | crates.io:subtle, npm:tsscmp | `constant-time`, `ct-equal`, `timing-safe-equal` | Zero-allocation branchless constant-time cryptographic primitives (Choice, ctEq, ctLt, ct… | `Choice`, `fromU8`, `toBool`, `not`, `and` |
| `tdigest` | crates.io:tdigest | `t-digest` | Zero-allocation Merging T-Digest streaming quantile (P50/P95/P99/P99.9) and CDF estimator… | `Centroid`, `emptyCentroid`, `TDigest`, `init`, `count` |
| `tiny-keccak` | crates.io:tiny-keccak | `sha3` | Zero-allocation Keccak-f[1600] sponge with SHA3-256 (FIPS 202) and Keccak-256 (Ethereum)… | `kckU64`, `kckRotl64`, `kckReadLe64`, `kckWriteLe64`, `kckHexDigit` |
| `toidentifier` | npm:toidentifier | - | Convert a string of words to a PascalCase/camelCase identifier (clean-room CP implementat… | `toIdentifierLen`, `toIdentifier`, `toIdentifierChecked`, `toSafeIdentifier`, `toCamelIdentifier` |
| `totp-rs` | crates.io:totp-rs, npm:otpauth | `otplib`, `speakeasy` | Zero-allocation Google Authenticator otpauth:// TOTP/HOTP Key URI parser, Base32 secret v… | `OtpAuthUri`, `otpIsUnreserved`, `otpParseStrictU64`, `otpWriteRaw`, `otpWritePctEncoded` |
| `twox-hash` | crates.io:twox-hash | - | Zero-heap pure-CP XXHash32 and XXHash64 fast non-cryptographic streaming hashers (crates.… | `xxhU64`, `xxhAdd32`, `xxhSub32`, `xxhMul32`, `xxhRol32` |
| `type-check` | npm:type-check | - | Zero-allocation runtime type expression parser and validator supporting primitives, union… | `DynValueKind`, `DynValue`, `of`, `arrayOf`, `tckMatchAtom` |
| `ulid` | crates.io:ulid, npm:ulid | `ulid-npm`, `ulid-rs`, `ulidx` | Zero-allocation ULID (48-bit Unix ms timestamp + 80-bit entropy, Crockford Base32) encode… | `Ulid`, `ulEncodeChar`, `ulDecodeChar`, `fromParts`, `timestampMs` |
| `unicode-properties` | crates.io:unicode-properties | `unicode-xid` | Zero-allocation Unicode character properties, UAX #31 identifier validation (XID_Start/XI… | `decodeUtf8Strict`, `isXidStart`, `isXidContinue`, `isUnicodeWhitespace`, `isEmojiPresentation` |
| `unicode-segmentation` | crates.io:unicode-segmentation | `grapheme-splitter`, `graphemer` | Zero-allocation UAX #29 Unicode extended grapheme cluster and word boundary segmentation… | `GraphemeSpan`, `byteLen`, `UsegRune`, `usegDecodeUtf8`, `usegIsExtend` |
| `unicode-xid` | crates.io:unicode-xid | - | Zero-allocation UAX #31 Unicode Identifier (XID_Start / XID_Continue) classification and… | `UxidRune`, `uxidDecodeUtf8Strict`, `uxidIsExtraStart`, `uxidBsearchStart`, `uxidBsearchCont` |
| `universal-hash` | crates.io:universal-hash | `ghash`, `polyval` | Zero-allocation NIST SP 800-38D GF(2^128) universal hash (GHASH for AES-GCM) in pure CP | `bitToMask64`, `readBeU64`, `writeBeU64`, `Block128`, `zero` |
| `untrusted` | crates.io:untrusted, crates.io:byteorder | `endian-codec`, `safe-reader` | Zero-heap big-endian/little-endian binary codecs & bounds-checked untrusted ByteReader/By… | `readU16Be`, `readU16Le`, `readU32Be`, `readU32Le`, `readU64Be` |
| `uuidv7` | npm:uuidv7, crates.io:uuid7 | `uuid-v4`, `uuid-v7` | Zero-allocation RFC 9562 UUIDv7 constructor, 36-byte formatter, parser, timestamp extract… | `UuidV7`, `fromParts`, `timestampMs`, `version`, `isRfcVariant` |
| `wasm-encoder` | crates.io:wasm-encoder | - | Zero-allocation WebAssembly 1.0 binary module encoder with LEB128 and standard section bu… | `ValType`, `ExportKind`, `wencValTypeByte`, `wencExportKindByte`, `wencLow7Signed` |
| `wcag-contrast` | npm:wcag-contrast | `color-contrast-checker`, `contrast`, `get-contrast` | Zero-allocation W3C WCAG 2.1/2.2 color contrast ratio calculator, AA/AAA compliance grade… | `Rgb`, `WcagLevel`, `hexNibble`, `nibbleToHexLower`, `parseHex` |
| `widest-line` | npm:widest-line | - | Zero-allocation widest visual terminal line width calculator (npm widest-line parity) com… | `wlTrimCr`, `wlLineWidthWithTab`, `countLines`, `widestLine`, `widestLineWithOptions` |
| `wyhash` | crates.io:wyhash | `wyrand` | Zero-allocation Wang Yi wyhash v4 64-bit hash and WyRng PRNG with overflow-free 128-bit m… | `Mul128`, `makeU64`, `mul128`, `wymum`, `read4` |
| `x509-cert` | crates.io:x509-cert | `x509-parser` | Pure CP zero-allocation RFC 5280 X.509 v1/v2/v3 certificate DER & PEM codec (reuses der… | `x509Zero20`, `x509Zero64`, `x509Zero8`, `x509Zero128`, `x509BytesEq` |
| `zeroize` | crates.io:zeroize | - | Zero-heap secure secret memory wiping and ZeroizingBuf32/ZeroizingBuf64 key containers (c… | `zeroizeBytes`, `zeroizeU32`, `zeroizeU64`, `isAllZeroBytes`, `ZeroizingKey32` |
| `zod-to-json-schema` | npm:zod-to-json-schema | - | Zero-heap JSON Schema (Draft-07 / 2020-12) builder and serializer for structured AI tool… | `SchemaType`, `SchemaProp`, `schemaTypeName`, `prop`, `stringProp` |

## 4. Web, HTTP, URL & Network

> Web / HTTP / URL / DNS / 网络协议与云服务（共 178 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@atproto/syntax` | npm:@atproto/syntax, crates.io:atrium-api | `at-uri` | Zero-allocation AT Protocol / Bluesky at:// URI, NSID, and Record Key (rkey) validator, p… | `AtUri`, `invalidAtUri`, `isLowerAlpha`, `isAlpha`, `isDigit` |
| `@aws-sdk/util-arn-parser` | npm:@aws-sdk/util-arn-parser, crates.io:aws-arn | `arn-parser` | Zero-heap AWS ARN (Amazon Resource Name) parser, formatter, partition validator, resource… | `Arn`, `bytesEq`, `isValidPartition`, `parseArn`, `appendSlice` |
| `@cap/curl` | c:curl | - | libcurl (v8.23.0) multiprotocol network transfer library (HTTP/FTP/Proxy/Multipart) for C… | `cp_curl_version`, `cp_curl_global_init`, `cp_curl_global_cleanup`, `cp_curl_http_get`, `cp_curl_free` |
| `@cap/libsrtp` | c:libsrtp | - | Cisco libsrtp2 2.6.0 SRTP/SRTCP encrypted media transport native C binding | `cp_srtp_init`, `cp_srtp_shutdown`, `cp_srtp_version`, `cp_srtp_create_aes128_sha1`, `cp_srtp_protect` |
| `@cap/picohttp` | c:picohttpparser | - | - | `phr_header`, `phr_chunked_decoder`, `phr_parse_request`, `phr_parse_response`, `phr_decode_chunked` |
| `@cap/usrsctp` | c:usrsctp | - | Portable userland SCTP stack (usrsctp 0.9.5.0) for WebRTC DataChannel in CP | `cp_usrsctp_init`, `cp_usrsctp_finish`, `cp_usrsctp_socket_create`, `cp_usrsctp_socket_close`, `cp_usrsctp_socket_create_and_close` |
| `@web/a2a` | cp-native | - | Official Google Agent-to-Agent (A2A) protocol Agent Card & JSON-RPC 2.0 task plugin for c… | `A2aConfig`, `A2aTaskState`, `A2aTaskEntry`, `a2aBytesEql`, `a2aWriteByte` |
| `@web/audit` | cp-native | - | Official enterprise compliance write-operation audit log plugin with 32-slot ring buffer… | `AuditConfig`, `AuditRecord`, `AudRingSlot`, `audAsciiLower`, `audAsciiEqlIgnoreCase` |
| `@web/basic-auth` | cp-native | - | Official HTTP Basic Auth (RFC 7617) and X-API-Key constant-time authentication plugin for… | `BasicAuthConfig`, `baConstTimeEql`, `baDecodeVal`, `basicAuthDecodeBase64`, `baStartsWithIgnoreCase` |
| `@web/circuit-breaker` | cp-native | - | Official Envoy / Tower three-state circuit breaker (Closed / Open / HalfOpen) plugin for… | `CircuitState`, `CircuitBreakerConfig`, `cbNowSec`, `cbState`, `cbFailureCount` |
| `@web/compress` | npm:compression | - | Official HTTP response compression plugin for cap:web with pure-CP zero-heap RFC 1952 Gzi… | `CompressConfig`, `EncodingKind`, `cmpAsciiLower`, `cmpEqlIgnoreCase`, `cmpTrimSpaces` |
| `@web/cors` | cp-native | - | Official CORS middleware plugin for cap:web (preflight OPTIONS, origin allowlist, credent… | `CorsConfig`, `corsHasCtlOrCrlf`, `corsBytesEql`, `isOriginAllowed`, `applyCorsHeaders` |
| `@web/cron` | cp-native | - | Official zero-heap 5-field Cron scheduler plugin for cap:web (bitmap matcher, pause/resum… | `CronTime`, `CronExpr`, `CronConfig`, `CronJob`, `nameSlice` |
| `@web/db` | npm:pg | `better-sqlite3`, `mysql2` | Official unified database context and request-scoped automatic transaction plugin for cap… | `DbDialect`, `DbPluginConfig`, `DbTxStats`, `dbDefaultTxAction`, `dbRunTxAction` |
| `@web/env` | cp-native | - | Official startup environment schema validation & App state injection plugin for cap:web… | `EnvKind`, `EnvVarSpec`, `EnvKV`, `EnvValidationResult`, `envStrEql` |
| `@web/flags` | cp-native | - | Official deterministic FNV-1a Feature Flags & percentage rollout plugin for cap:web | `FlagsConfig`, `FeatureFlag`, `flgStrEql`, `flgInList`, `flagBucket` |
| `@web/graphql` | cp-native | - | Official GraphQL endpoint, depth-limit guard & GraphiQL Playground plugin for cap:web | `GraphQLConfig`, `GqlResolverEntry`, `gqlBytesEql`, `gqlWriteByte`, `gqlWriteRaw` |
| `@web/html` | cp-native | - | Official HTML SSR, zero-heap XSS escaping, and HTMX helpers plugin for cap:web | `HtmlConfig`, `htmAsciiLower`, `htmAsciiEqlIgnoreCase`, `htmWriteByte`, `htmWriteRaw` |
| `@web/i18n` | cp-native | - | Official Accept-Language / query / cookie locale negotiation & zero-heap translation plug… | `I18nConfig`, `I18nEntry`, `i18nAsciiLower`, `i18nEqlIgnoreCase`, `i18nStrEql` |
| `@web/logger` | cp-native | - | Official production observability plugin for cap:web (X-Request-Id, W3C traceparent, JSON… | `LoggerConfig`, `MetricsSnapshot`, `logWriteByte`, `logWriteRaw`, `logHexDigitLower` |
| `@web/multipart` | npm:form-data, npm:formdata-polyfill | `busboy`, `multer` | Official multipart/form-data parser and payload guard plugin for cap:web | `MultipartConfig`, `MultipartPart`, `MultipartForm`, `mpAsciiLower`, `mpStartsWithIgnoreCase` |
| `@web/oauth2` | cp-native | - | Official OAuth 2.0 + RFC 7636 PKCE authorization plugin for cap:web | `OAuth2Config`, `OaStateSlot`, `oaBytesEql`, `oaWriteByte`, `oaWriteRaw` |
| `@web/pressure` | cp-native | - | Official overload protection, body limit (413), load shedding (503), and K8s /healthz /re… | `PressureConfig`, `pressureSetReady`, `pressureSetInflightForTest`, `pressureShedCount`, `pressureResetStats` |
| `@web/proxy` | cp-native | - | Official zero-heap HTTP reverse proxy plugin for cap:web (prefix stripping, traversal gua… | `ProxyConfig`, `ProxyRequestPlan`, `targetPathSlice`, `hostHeaderSlice`, `pxAsciiLower` |
| `@web/ratelimit` | cp-native | - | Official zero-heap fixed-slot sliding-window rate limiter plugin for cap:web | `RateLimitConfig`, `RateLimitDecision`, `RateLimitSlot`, `matchesKey`, `setKey` |
| `@web/rbac` | cp-native | - | Official declarative Role-Based Access Control (RBAC) with wildcard permissions & route g… | `RbacConfig`, `RbacGrant`, `RbacPathRule`, `rbacStrEql`, `rbacStartsWith` |
| `@web/redis` | npm:ioredis | `redis` | Official thin Redis lifecycle, distributed namespace key builder, and zero-heap RESP2/3 c… | `RedisPluginConfig`, `rdsDefaultPing`, `rdsIsSafeKeySegment`, `rdsWriteByte`, `rdsWriteRaw` |
| `@web/s3` | cp-native | - | Official S3 object key sanitizer and pure-CP AWS SigV4 presigned URL endpoint plugin for… | `S3PluginConfig`, `s3wRotr32`, `s3wSha256Compress`, `S3wSha256Hasher`, `init` |
| `@web/security` | cp-native | - | Official Helmet security headers (HSTS/CSP/X-Frame-Options/Referrer-Policy) and Double-Su… | `SecurityConfig`, `constantTimeEql`, `isSafeHttpMethod`, `securityOnRequest`, `createSecurityPlugin` |
| `@web/sensible` | cp-native | - | Official RFC 9457 Problem Details & standard HTTP error helpers plugin for cap:web (inspi… | `SensibleConfig`, `sensWriteRaw`, `sensWriteEscaped`, `sensWriteU16`, `problemResponse` |
| `@web/session` | cp-native | - | Official zero-heap tamper-proof cookie session plugin for cap:web (pure-CP keyed MAC + fi… | `SessionConfig`, `SessionSlot`, `idSlice`, `valSlice`, `matchesId` |
| `@web/sse` | cp-native | - | Official Server-Sent Events (SSE) plugin with Last-Event-ID replay buffer & AI streaming… | `SseConfig`, `SseMessage`, `sseWriteRaw`, `sseWriteU64`, `sseParseU64` |
| `@web/static` | cp-native | - | Official zero-GC static file serving plugin for cap:web (path traversal guard, extension… | `StaticConfig`, `stAsciiLower`, `stAsciiEqlIgnoreCase`, `stTrimAsciiSpaces`, `stHexVal` |
| `@web/swagger` | cp-native | - | Official OpenAPI 3.1.0 & interactive Scalar/Swagger UI documentation plugin for cap:web | `SwaggerConfig`, `swAsciiLower`, `swAsciiEqlIgnoreCase`, `swWriteByte`, `swWriteRaw` |
| `@web/trpc` | cp-native | - | Official type-safe tRPC-style query & mutation RPC router plugin for cap:web | `TrpcConfig`, `TrpcProcKind`, `TrpcProcEntry`, `trpcBytesEql`, `trpcWriteRaw` |
| `@web/webhook` | cp-native | - | Official Stripe / GitHub / Standard Webhooks HMAC-SHA256 verification and replay protecti… | `WebhookConfig`, `WhEventSlot`, `whRotr32`, `whSha256Compress`, `WhSha256Hasher` |
| `accept-language-parser` | npm:accept-language-parser, crates.io:accept-language | `accept-language` | Zero-heap RFC 9110 / BCP-47 Accept-Language quality weight parser and language negotiatio… | `LangRange`, `isWs`, `isValidTag`, `parseQuality`, `parseAcceptLanguage` |
| `accepts` | npm:accepts | `negotiator` | Zero-allocation RFC 9110 HTTP content negotiation engine for Accept, Accept-Encoding, and… | `AcceptHeaders`, `Accepts`, `typeIndex`, `types`, `encodingIndex` |
| `addressparser` | npm:addressparser | `email-addresses`, `rfc5322-address` | Zero-allocation RFC 5322 email address and recipient list parser and formatter | `MailAddress`, `AddressList`, `get`, `invalidMail`, `stripEdgeComments` |
| `amazon-s3-uri` | npm:amazon-s3-uri, crates.io:aws-sdk-s3 | `s3-uri` | Zero-heap AWS S3 / R2 / MinIO URI parser (s3://, virtual-hosted-style, path-style) and bu… | `S3Uri`, `indexOfByte`, `isValidBucketName`, `stripQueryAndFrag`, `parseS3Uri` |
| `amqplib` | npm:amqplib, crates.io:lapin | `amq-protocol-uri`, `amqp-uri` | Zero-allocation AMQP 0-9-1 / RabbitMQ URI parser (amqp/amqps, IPv6, %2F vhost, heartbeat)… | `AmqpConfig`, `invalidAmqp`, `amqpIsSpace`, `parseU16Strict`, `parseAmqpUrl` |
| `anstyle-parse` | crates.io:anstyle-parse, crates.io:anstream | `strip-ansi-escapes`, `vte-ansi` | - | `AnsiToken`, `SgrParams`, `nextToken`, `tokenizeAnsi`, `parseCsiParams` |
| `approx` | crates.io:approx | - | Zero-heap IEEE-754 floating-point approximate equality: abs_diff_eq, relative_eq, and ulp… | `apxAbsF64`, `apxAbsF32`, `apxIsNanF64`, `apxIsNanF32`, `apxIsInfF64` |
| `base64url` | npm:base64url | `base64-url` | Zero-heap RFC 4648 Section 5 Base64URL (no-padding) encoder, decoder, and standard Base64… | `encodeBase64Url`, `encode`, `encodePadded`, `decodeBase64Url`, `decode` |
| `basic-auth` | npm:basic-auth, crates.io:http-auth-basic | - | Zero-heap RFC 7617 HTTP Basic Authentication parser, encoder, constant-time verifier, and… | `BasicCredentials`, `isWs`, `b64EncChar`, `b64DecVal`, `b64Encode` |
| `bigdecimal` | crates.io:bigdecimal, npm:bignumber.js | - | Zero-heap exact base-10 financial arithmetic library with 18-digit precision, rounding, p… | `bdecIsSpace`, `bdecIsDigit`, `bdecAbsU64`, `bdecSignedFromU64`, `bdecPow10U64` |
| `bimap` | crates.io:bimap | `bijection` | Zero-heap bidirectional 1-to-1 map (left <-> right) in pure CP, modeled after Rust bimap | `BiPair`, `BiMap`, `init`, `len`, `isEmpty` |
| `binary-extensions` | npm:binary-extensions | `bin-ext` | - | `cmpLowerToAscii`, `extensionCategory`, `isBinaryExtension`, `isBinaryPath` |
| `bowser` | npm:bowser | - | Zero-allocation User-Agent parser for browser, OS, engine, and platform detection (npm bo… | `PlatformType`, `ParsedUA`, `BwsPair`, `bwsIsVersionChar`, `bwsFindSubstrCI` |
| `busboy` | npm:busboy, crates.io:multer | `dicer`, `multer` | Zero-heap RFC 7578 multipart/form-data boundary extractor, part iterator, and Content-Dis… | `MultipartPart`, `isWs`, `isBchar`, `isValidBoundary`, `extractBoundary` |
| `cidr-tools` | npm:cidr-tools | `ip-cidr` | Zero-allocation IPv4 CIDR parser, formatter, overlap/containment checker, merge, and excl… | `Cidr4`, `invalidCidr`, `pow2_64`, `prefixMask`, `parseIpv4` |
| `compressible` | npm:compressible | - | Zero-allocation HTTP Content-Type compressibility checker | `cmprIsSpace`, `cmprToLower`, `cmprEqlIgnoreCase`, `cmprHasPrefixIgnoreCase`, `cmprHasSuffixIgnoreCase` |
| `content-disposition` | npm:content-disposition | - | Zero-allocation RFC 6266 / RFC 5987 HTTP Content-Disposition header parser, formatter, fi… | `cdspIsOws`, `cdspIsTokenChar`, `cdspSkipOws`, `cdspHasNonAscii`, `cdspWriteByte` |
| `content-type` | npm:content-type | `media-typer`, `mime-parse` | Zero-heap RFC 7231 HTTP Content-Type header parser and formatter with quoted-string unesc… | `ctypIsOws`, `ctypIsTokenChar`, `ctypIsValidToken`, `ctypIsQuotedAllowed`, `ctypWriteByte` |
| `cookie` | crates.io:cookie, npm:cookie-es | `cookie-jar` | Zero-allocation Rust-style CookieBuilder, percent-encoded Set-Cookie helpers, and removal… | `EncodedCookieMeta`, `ckcDefaultCookie`, `CookieBuilder`, `new`, `domain` |
| `cookie-parser` | npm:cookie-parser | - | Zero-heap HTTP Cookie header parser with HMAC-SHA256 signed cookie verification (s:), key… | `CookieEntry`, `cprStartsWith2`, `isSignedCookie`, `isJsonCookie`, `stripJsonCookiePrefix` |
| `cookie-signature` | npm:cookie-signature | `cookie-parser` | Zero-heap RFC 6265 Cookie parser, Set-Cookie header formatter, and built-in HMAC-SHA256 c… | `CookieSlice`, `CookieOptions`, `add32`, `rotr32`, `sha256K` |
| `cors` | npm:cors | - | Zero-heap Fetch/W3C CORS origin evaluator and preflight/actual response header builder (c… | `CorsOptions`, `permissive`, `restrictive`, `addOrigin`, `CorsDecision` |
| `cssesc` | npm:cssesc, npm:css.escape | - | Zero-allocation CSSOM-compliant CSS identifier and string escaper in pure CP | `CssQuoteStyle`, `CssEscOptions`, `CescWriter`, `writeByte`, `writeHexEscape` |
| `data-uri-to-buffer` | npm:data-uri-to-buffer, npm:data-urls | `data-url`, `datauri`, `parse-data-url` | Zero-allocation RFC 2397 Data URI parser, Base64/percent decoder, and encoder | `DataUri`, `invalid`, `appendByte`, `appendStr`, `isUnreservedUriByte` |
| `decamelize-keys` | npm:decamelize-keys | `snakecase-keys` | Zero-heap object key decamelizer with custom separator, exclude list, and fixed key buffe… | `DecamelizeKeysResult`, `empty`, `len`, `get`, `pushRaw` |
| `dns-packet` | npm:dns-packet | - | Zero-heap RFC 1035 DNS binary packet encoder/decoder with 12-byte header, domain label en… | `DnsHeader`, `NameDecodeResult`, `putBeU16`, `getBeU16`, `encodeHeader` |
| `dompurify` | npm:dompurify | - | Zero-allocation HTML sanitizer stripping blocked tags, event attributes, and unsafe URI s… | `SanitizeHtmlOptions`, `defaultSanitizeOptions`, `dmpIsNameChar`, `dmpHasPrefixCI`, `dmpWriteByte` |
| `encodeurl` | npm:encodeurl | - | Zero-heap idempotent URL encoder that percent-encodes unsafe characters without double-en… | `needsUrlEncode`, `encodedUrlLen`, `encodeUrl`, `encodeUrlChecked`, `encodeUrlNormalized` |
| `etag` | npm:etag | `etag-rs` | Zero-allocation RFC 9110 HTTP ETag generator, parser, and If-None-Match / If-Match evalua… | `EntityTag`, `etgIsSpace`, `etgIsEtagChar`, `etgStrEq`, `parseEtag` |
| `eventsource-parser` | npm:eventsource-parser, npm:eventsource | `eventsource-stream`, `sse-parser` | Zero-allocation W3C Server-Sent Events (text/event-stream) incremental streaming parser | `sseBytesEq`, `SseParser`, `init`, `processLine`, `pushByte` |
| `express-bearer-token` | npm:express-bearer-token | `bearer-token` | Zero-allocation RFC 6750 HTTP Bearer token extractor, JWT structure precheck, constant-ti… | `isAuthSpace`, `isB64TokenCore`, `isValidTokenChars`, `extractBearer`, `formatBearer` |
| `express-rate-limit` | cp-native | - | Zero-heap fixed-window HTTP rate limiter with IETF draft-7 RateLimit header formatting | `RateLimitHit`, `RateLimitSlot`, `erlEmptySlot`, `erlHashKey`, `erlSlotMatches` |
| `fast-uri` | npm:fast-uri, npm:uri-js | `uri-js` | Zero-allocation RFC 3986 URI parser, serializer, relative resolver, and equivalence compa… | `UriComponents`, `invalid`, `empty`, `furiIsSchemeChar`, `furiPush` |
| `finalhandler` | npm:finalhandler | - | Zero-heap HTTP final response & error handler with XSS-safe HTML formatting and security… | `FinalEnv`, `ResponseHeader`, `FinalError`, `FinalHandlerOptions`, `default` |
| `float-cmp` | crates.io:float-cmp | - | Zero-heap IEEE-754 floating-point approximate equality and ordering with dual epsilon/ULP… | `fcmpIsNanF64`, `fcmpIsNanF32`, `fcmpIsInfF64`, `fcmpIsInfF32`, `f64ToOrderedI64` |
| `forwarded` | npm:forwarded, crates.io:forwarded-header-value | `forwarded-for`, `proxy-addr` | Zero-allocation RFC 7239 Forwarded & X-Forwarded-For proxy chain parser with anti-spoofin… | `ForwardedHop`, `empty`, `ForwardedChain`, `hopAt`, `clientIp` |
| `fresh` | npm:fresh | - | Zero-allocation RFC 9110 HTTP conditional request freshness testing (ETag, If-None-Match… | `RequestHeaders`, `ResponseHeaders`, `TrimRange`, `trimRange`, `hasNoCache` |
| `geo-uri` | npm:geo-uri | `geo-url` | Zero-allocation RFC 5870 geo: URI parser, coordinate validator, and formatter | `GeoUri`, `guParseF64`, `guWriteRaw`, `guWriteU64`, `guWriteF64` |
| `git-url-parse` | crates.io:git-url-parse | - | Zero-allocation Git repository URL parser and normalizer (SCP SSH, HTTPS, SSH+port, hoste… | `GitProtocol`, `GitHostKind`, `ParsedGitUrl`, `invalid`, `startsWithIgnoreCase` |
| `governor` | crates.io:governor, npm:express-rate-limit | `rate-limiter-flexible` | Zero-allocation IETF HTTP RateLimit headers (RateLimit-Policy / RateLimit / X-RateLimit-*… | `RateLimitPolicy`, `RateLimitState`, `rhToLower`, `rhIsOws`, `rhTrimOws` |
| `graphql` | npm:graphql | - | Zero-heap GraphQL Spec lexer, recursive-descent document parser/validator, and query mini… | `GqlToken`, `GqlParseResult`, `gqlIsNameStart`, `gqlIsNameContinue`, `gqlIsWordTok` |
| `h2` | crates.io:h2 | `hpack` | Zero-allocation RFC 7541 HTTP/2 HPACK static table (61 entries), N-bit prefixed integer c… | `StaticEntry`, `IntDecodeResult`, `hpackEqBytes`, `hpackEntry`, `staticTableGet` |
| `h3o` | crates.io:h3o | - | Zero-heap Uber H3 64-bit hexagonal hierarchical spatial index cell parser, constructor, h… | `h3AllLow63`, `h3DigitShift`, `h3IsPentagonBaseCell`, `h3HexDigitVal`, `h3HexChar` |
| `hosted-git-info` | npm:hosted-git-info | - | Zero-heap parser & URL formatter for GitHub, GitLab, and Bitbucket shorthands, SSH, and H… | `HostedGitInfo`, `invalid`, `formatHttps`, `formatSsh`, `formatBrowse` |
| `hostile` | npm:hostile | `etc-hosts`, `hostsfile` | Zero-allocation POSIX/Windows /etc/hosts parser, case-insensitive forward/family/reverse… | `HostEntry`, `empty`, `HostsTable`, `entryAt`, `isBlank` |
| `hot-shots` | npm:hot-shots | `cadence`, `node-statsd`, `statsd` | Zero-heap StatsD and DogStatsD UDP metric packet encoder/decoder supporting Counter, Timi… | `StatsdMetric`, `isValidMetricName`, `isValidTags`, `appendByte`, `appendSlice` |
| `http` | crates.io:http | `httparse`, `hyper`, `reqwest` | Zero-allocation HTTP Method, StatusCode, Version, and HeaderName core types (crates.io ht… | `htpStrEq`, `htpIsTchar`, `parseMethod`, `methodAsStr`, `isSafeMethod` |
| `http-content-range` | crates.io:http-content-range | - | Zero-allocation RFC 9110 HTTP Content-Range header parser and formatter (clean-room MIT i… | `ContentRangeKind`, `ContentRange`, `isValid`, `rangeLen`, `hcrParseU64` |
| `http-errors` | npm:http-errors | `problem-details`, `rfc9457` | Zero-allocation HTTP 4xx/5xx error constructors and RFC 9457 application/problem+json ser… | `HttpError`, `withInstance`, `withExpose`, `withCode`, `statusTitle` |
| `httpdate` | crates.io:httpdate, npm:http-date | `http-date`, `retry-after` | Zero-allocation RFC 9110 Section 5.6.7 HTTP-date parser (IMF-fixdate, RFC 850, asctime) a… | `HttpDateTime`, `invalidDateTime`, `isOws`, `isLeapYear`, `daysInMonth` |
| `humanize-url` | npm:humanize-url | - | Zero-allocation URL humanizer stripping protocol, www., and trailing slash (npm humanize… | `isProtocolRelative`, `extractScheme`, `stripProtocol`, `stripWww`, `stripTrailingSlash` |
| `idempotency-key` | npm:idempotency-key | `express-idempotency` | Zero-allocation IETF Idempotency-Key HTTP header parser, validator, RFC 8941 formatter, a… | `idempIsOws`, `idempTrimOws`, `idempIsVisibleAscii`, `idempIsHex`, `isValidKey` |
| `ident_case` | crates.io:ident_case, npm:lodash.camelcase | `case-conv` | Zero-heap case conversion engine supporting camelCase, PascalCase, snake_case, kebab-case… | `RenameRule`, `toLowerCase`, `toUpperCase`, `toCamelCase`, `toPascalCase` |
| `idna` | crates.io:idna, npm:tr46 | `idna_adapter` | Zero-allocation UTS #46 Internationalized Domain Names (IDNA domainToAscii / domainToUnic… | `idnaIsLdhLower`, `idnaIsLdhAnyCase`, `isPunycodeLabel`, `idnaMapDomain`, `idnaValidateAsciiLabelLower` |
| `ipaddr.js` | npm:ip-address, npm:ipaddr.js | - | Zero-allocation IPv4 & IPv6 parser, RFC 5952 formatter, CIDR matcher, IPv4-mapped IPv6 co… | `ipaHexVal`, `ipaMask32`, `ipaMask16`, `ipaWriteU8Dec`, `ipaWriteU16Hex` |
| `ipnet` | crates.io:ipnet, npm:ip-range-check | `ipnetwork` | Zero-heap pure-CP IPv4/CIDR subnet calculation engine (parse, format, masks, containment… | `ipnParseIpv4Range`, `ipnParsePrefixRange`, `ipnWriteU8Dec`, `ipnNetmask`, `parseIpv4` |
| `iri-string` | crates.io:iri-string | `fluent-uri` | Zero-allocation RFC 3986 / RFC 3987 URI/IRI parser, dot-segment remover, and relative ref… | `IriParts`, `invalidIri`, `isAsciiAlpha`, `isSchemeChar`, `parseIri` |
| `is-unicode-supported` | npm:is-unicode-supported | - | Zero-allocation pure-logic terminal Unicode support detector (npm is-unicode-supported v2… | `EnvInfo`, `posix`, `posixWithTerm`, `linuxConsole`, `windows` |
| `istextorbinary` | npm:istextorbinary, crates.io:content_inspector | `isbinaryfile` | Zero-allocation WHATWG MIME Sniffing Standard binary/text detector and HTML/XML/JSON/SVG… | `msToLower`, `msIsSpace`, `msIsTagTerminator`, `msStartsWithIgnoreCase`, `msMatchTag` |
| `kebabcase-keys` | npm:kebabcase-keys | - | Zero-heap object key converter to kebab-case with exclude list, batch conversion, and nes… | `kebabcaseString`, `isKebabCase`, `kebabcaseKeys`, `kebabcaseKeysAll`, `kebabcaseEntries` |
| `lz-string` | npm:lz-string | - | Zero-heap LZW byte/string compression with Base64 and URI-safe encoding for CP (clean-roo… | `lzsHash`, `lzsClearTable`, `lzsFind`, `lzsInsert`, `compressBytes` |
| `macaddr` | crates.io:macaddr | - | Zero-heap pure-CP IEEE 802 MAC-48/EUI-48 (MacAddr6) and EUI-64 (MacAddr8) hardware addres… | `macParseHexByte`, `MacAddr6`, `new`, `fromArray`, `nil` |
| `magnet-url` | crates.io:magnet-url | `magnet-uri` | Zero-heap BitTorrent Magnet URI (BEP-9 / BEP-53 btih & btmh) parser, tracker extractor, a… | `MagnetLink`, `startsWithIgnoreCase`, `isHexStr`, `isBase32Str`, `parsePositiveI64` |
| `mailto-link` | npm:mailto-link, crates.io:mailto | `geo-uri`, `mailto` | Zero-allocation RFC 6068 mailto: URI parser, recipient counter, email checker, and percen… | `MailtoUri`, `invalidMailto`, `mailtoIsSpace`, `trimSlice`, `parseMailto` |
| `map-obj` | npm:map-obj | - | Zero-heap fixed-pool object key-value map/filter/transform utility with skip sentinel and… | `ObjEntry`, `MapObjResult`, `empty`, `push`, `get` |
| `matchit` | crates.io:matchit | `axum-router`, `radix-router` | Zero-allocation URL router with static, named (:id / {id}), and catch-all (*rest / {*rest… | `RouteParam`, `RouteMatch`, `param`, `emptyParam`, `noMatch` |
| `mathjs` | npm:mathjs | `expr-eval` | Zero-allocation mathematical expression parser & evaluator (npm mathjs parity) composing… | `mjStrEq`, `mjCopyBuf`, `mjIsSpace`, `mjIsDigit`, `mjIsIdentStart` |
| `media-typer` | npm:media-typer | `mediatype`, `mime-type` | Zero-heap RFC 6838 HTTP media type parser, validator, and formatter (clean-room port of n… | `MediaType`, `validate`, `isValid`, `hasSuffix`, `formatTo` |
| `mediatype` | crates.io:mediatype | - | Zero-allocation RFC 9110 / RFC 6838 HTTP Media Type (MIME) parser, structured suffix extr… | `MediaType`, `mtToLower`, `mtIsOws`, `mtTrimOws`, `mtEqIgnoreCase` |
| `methods` | npm:methods | - | HTTP methods supported by RFC 9110 / WebDAV with safe/idempotent/cacheable predicates (cl… | `HTTP_METHOD_COUNT`, `METHODS`, `METHODS_UPPER`, `hmCmpLower`, `findMethodIndex` |
| `mime-types` | npm:mrmime, npm:mime-types | - | Zero-heap MIME type, file extension, charset, Content-Type, and compressibility resolver… | `MimeParts`, `mtypIsTokenChar`, `mtypEndsWithIgnoreCase`, `mtypIsValidToken`, `mtypExtractExt` |
| `mime_guess` | crates.io:mime_guess | `mime-guess` | Zero-allocation file path and extension MIME type guesser for CP (clean-room MIT, inspire… | `mgsStartsWith`, `mgsHasPathSep`, `mgsIsCompressibleMime`, `extractExt`, `getExtForMime` |
| `mongodb-connection-string-url` | npm:mongodb-connection-string-url, crates.io:mongodb | `mongodb` | Zero-allocation MongoDB connection string (mongodb:// & mongodb+srv://) parser, option ex… | `MongoHost`, `MongoUri`, `muStartsWithIgnoreCase`, `muParsePort`, `muWrite` |
| `morgan` | npm:morgan | - | Zero-heap HTTP access log template formatter supporting Morgan tiny/dev/short/common/comb… | `mrgIsTokenChar`, `mrgWriteByte`, `mrgWriteOrDash`, `mrgWriteResponseTime`, `HttpLogEvent` |
| `mqttbytes` | crates.io:mqttbytes | `mqtt-packet`, `rumqttc` | Zero-heap OASIS MQTT v3.1.1 binary control packet encoder/decoder with 1..4-byte Remainin… | `MqttHeader`, `MqttPublish`, `makeHeaderStatus`, `makePublishStatus`, `encodeRemainingLen` |
| `multer` | npm:multer | - | Zero-heap pure CP multipart/form-data boundary extractor and upload policy validator (cle… | `MulterLimits`, `defaults`, `UploadedFile`, `extractMultipartBoundary`, `MulterValidator` |
| `multimap` | crates.io:multimap | `multi-map` | Zero-allocation insertion-ordered one-to-many string multimap (capacity 128) for HTTP hea… | `strEq`, `MultiEntry`, `MultiMapStr`, `init`, `totalValues` |
| `multipart` | crates.io:multipart | `multer-rs` | Zero-heap RFC 7578 multipart/form-data streaming reader, writer, and boundary extractor b… | `MultipartPart`, `mpartIsSpace`, `mpartMatchAt`, `mpartIsBoundaryAt`, `mpartFindFirstBoundary` |
| `negotiator` | npm:negotiator | `accept-language`, `accepts` | Zero-heap RFC 7231 HTTP content negotiation for Accept, Accept-Encoding, Accept-Language… | `QualitySpec`, `negIsWs`, `negTrim`, `parseQValue`, `parseWeightedList` |
| `normalize-url` | npm:normalize-url | - | Zero-allocation URL normalization utility (npm normalize-url parity) composing prepend-ht… | `NormalizeUrlOptions`, `NurlSegment`, `defaultNormalizeUrlOptions`, `nurlWriteByte`, `nurlWriteLower` |
| `num-traits` | crates.io:num-traits | - | Zero-heap overflow-safe numeric operations and bit manipulation primitives: checked/satur… | `ntrtAbsI64ToU64`, `checkedAddI64`, `checkedSubI64`, `checkedMulI64`, `checkedAddU64` |
| `object-inspect` | npm:object-inspect, npm:loupe | - | Zero-heap debug value inspector and string/bytes/number pretty-formatter with escape and… | `InspectOptions`, `defaultInspectOptions`, `inspectString`, `inspectBool`, `inspectInt` |
| `p-try` | npm:p-try | - | Zero-heap structured sync/async execution outcome wrapper preventing escaping errors, wit… | `TryOutcome`, `okInt`, `okStr`, `err`, `isOk` |
| `packageurl-js` | npm:packageurl-js, crates.io:packageurl | `purl` | Zero-allocation Package URL (PURL) parser, validator, qualifier lookup, and canonical ser… | `Purl`, `invalidPurl`, `purlIsSpace`, `isValidType`, `trimSlashes` |
| `parseurl` | npm:parseurl | - | Zero-allocation high-speed HTTP request URL pathname/query zero-copy splitter and path sa… | `purlIsAlpha`, `purlIsSchemeChar`, `purlHexVal`, `purlFindOriginEnd`, `ParsedRequestUrl` |
| `path-to-regexp` | npm:path-to-regexp | `radix3`, `url-pattern` | Zero-heap Express/Router URL path template matching, parameter extraction, and reverse ro… | `ptrStrEq`, `ptrSegEq`, `ptrTrimSlashes`, `ptrFindSegEnd`, `ptrSkipSlashes` |
| `percent-encoding` | crates.io:percent-encoding | `form_urlencoded` | Pure CP zero-allocation WHATWG URL Standard percent-encoding and decoding (Rust percent-e… | `peBitMask`, `peHexUpper`, `peHexVal`, `AsciiSet`, `empty` |
| `pg-connection-string` | npm:pg-connection-string, crates.io:tokio-postgres | `postgres`, `postgres-uri` | Zero-heap PostgreSQL connection string parser and URI builder supporting both postgresql… | `PgConfig`, `makeInvalid`, `isWs`, `parsePortStrict`, `isValidSslMode` |
| `prepend-http` | npm:prepend-http | - | Zero-allocation utility to prepend https:// or http:// to humanized URLs (npm prepend-htt… | `phtIsSchemeChar`, `isProtocolRelative`, `hasScheme`, `prependHttp` |
| `proxy-addr` | npm:proxy-addr | - | Pure CP zero-allocation reverse-proxy client IP resolver and trusted proxy chain validato… | `IpSpan`, `PaIpv4`, `PaIpv6Info`, `paTrimBounds`, `paStripV4Mapped` |
| `proxy-from-env` | npm:proxy-from-env | - | Zero-allocation HTTP_PROXY / HTTPS_PROXY / ALL_PROXY / NO_PROXY URL routing and wildcard… | `ProxyEnv`, `empty`, `pfeEndsWithIgnoreCase`, `PfeParsedUrl`, `pfeParseUrl` |
| `qs` | npm:qs | `query-string`, `serde_qs` | Zero-allocation query string parser and serializer with nested brackets, dot notation, ar… | `QsParseOptions`, `QsPathSegment`, `QsEntry`, `isUnreserved`, `needsDecode` |
| `querystring` | npm:querystring | - | Zero-allocation URL query string parser, stringifier & parameter extractor (Node.js query… | `QueryEntry`, `qstFindByte`, `qstNeedsDecode`, `qstHasSlashBefore`, `escapeQuery` |
| `querystringify` | npm:querystringify, crates.io:urlencoding | `percent-encode`, `url-search-params` | Zero-allocation WHATWG application/x-www-form-urlencoded parser, serializer, and percent… | `isFormSafe`, `encodedSize`, `percentEncode`, `decodedSize`, `percentDecode` |
| `quinn-proto` | crates.io:quinn-proto, crates.io:quinn | `quic-varint`, `quinn-udp` | Pure CP zero-allocation RFC 9000 QUIC variable-length integer codec and Long Header parse… | `QuicVarint`, `QuicLongHeader`, `encodedLen`, `encodeVarint`, `decodeVarint` |
| `range-parser` | npm:range-parser | - | Zero-heap RFC 7233 HTTP Range header parser with suffix ranges and interval combining (cl… | `ByteRange`, `RangeResult`, `parseRange`, `rangeByteLength` |
| `raw-body` | npm:raw-body | - | Zero-allocation HTTP request body byte-limit enforcer, Content-Length verifier, streaming… | `rwbIsCont`, `rwbUnitMultiplier`, `isValidUtf8`, `parseByteLimit`, `RawBodyOptions` |
| `relative-path` | crates.io:relative-path | - | Portable platform-independent relative path manipulation, normalization, joining, and res… | `rpIsSep`, `RelPath`, `empty`, `fromStr`, `len` |
| `remove-markdown` | npm:remove-markdown | `markdown-to-txt`, `strip-markdown` | Zero-allocation Markdown to plain-text stripper and excerpt generator (remove-markdown… | `StripOptions`, `defaults`, `isAsciiPunct`, `pushByte`, `pushTextByte` |
| `requires-port` | npm:requires-port | - | Zero-heap checker determining whether a port number is non-default for a given URL protoc… | `rptNormalizeProtocol`, `defaultPortForProtocol`, `requiresPort` |
| `resolve-pkg-maps` | npm:resolve-pkg-maps | - | Zero-heap package.json exports subpath wildcard and condition resolver | `ExportRule`, `rpmEq`, `rpmFindStar`, `rpmHasParentTraversal`, `rpmConditionRank` |
| `rustls-pki-types` | crates.io:rustls-pki-types | - | Zero-allocation TLS/PKI core types (DnsName, ServerName, UnixTime, PEM object detection &… | `pkiIsDnsChar`, `pkiEqIgnoreCase`, `pkiClassifyPemLabel`, `pkiParseIpv4Slice`, `pkiParseIpv6Slice` |
| `rustls-webpki` | crates.io:rustls-webpki | `webpki` | Pure CP zero-allocation WebPKI X.509 certificate verification engine (RFC 6125 DNS hostna… | `X509TimeResult`, `fail`, `wpkiAsciiLower`, `wpkiIsAsciiAlphaNum`, `wpkiIsValidDnsLabelBytes` |
| `send` | npm:send | - | Zero-heap pure CP static file transfer planner with traversal protection, dotfiles policy… | `sndStrEq`, `sndIsWs`, `sndTrimWs`, `sndHasMaliciousPath`, `sndContainsDotfile` |
| `serde_qs` | crates.io:serde_qs | - | Zero-allocation nested bracket query string parser & serializer (crates.io serde_qs v0.13… | `QsPair`, `QsPath`, `sqsKeyEncodeSet`, `parseKeyPath`, `parseQs` |
| `serve-static` | npm:serve-static | - | Zero-heap HTTP static file request resolver, dotfile policy evaluator, Cache-Control buil… | `ServeStaticOptions`, `defaultOpts`, `StaticResolution`, `sstPush`, `sstIsGetOrHead` |
| `set-cookie-parser` | npm:set-cookie-parser | - | Zero-allocation RFC 6265 Set-Cookie HTTP header parser and splitter | `ParsedCookie`, `scpStripQuotes`, `parseSetCookie`, `splitCookiesCount`, `splitCookiesGet` |
| `snakecase-keys` | npm:snakecase-keys | - | Zero-heap object key converter to snake_case with exclude list and fixed key buffer pool… | `SnakecaseKeysResult`, `empty`, `len`, `get`, `pushRaw` |
| `spiffe` | crates.io:spiffe | - | Zero-allocation CNCF SPIFFE ID (spiffe://<trust-domain>/<path>) parser, strict security v… | `SpiffeId`, `sidEqBytes`, `sidIsTrustDomainChar`, `sidIsPathSegmentChar`, `isValidTrustDomain` |
| `sprintf-js` | npm:sprintf-js | - | Zero-allocation C-style sprintf formatting engine supporting %s/%d/%i/%u/%x/%X/%o/%b/%f/%… | `FmtArgKind`, `FmtArg`, `int`, `uint`, `float` |
| `ssh-key` | crates.io:ssh-key, npm:sshpk | `openssh-keys`, `ssh2-streams` | Zero-heap OpenSSH public key (ssh-ed25519, ssh-rsa, ecdsa-sha2-*, sk-ssh-*) authorized_ke… | `SshPublicKey`, `isHspace`, `identifyAlgorithm`, `isValidBase64`, `parsePublicKey` |
| `standardwebhooks` | npm:standardwebhooks, crates.io:standardwebhooks | `svix` | Zero-allocation Stripe, GitHub (X-Hub-Signature-256), and Standard Webhooks signature par… | `StripeSig`, `parseNonNegI64`, `parseStripeHeader`, `parseGitHubSig256`, `parseStandardWebhookSig` |
| `statrs` | crates.io:statrs | - | Zero-heap descriptive statistics, probability distributions (Normal, Exponential, Poisson… | `LinearFit`, `statAbs`, `statSqrt`, `statExp`, `statGcdU64` |
| `stemmer` | npm:stemmer, crates.io:rust-stemmers | `porter-stemmer`, `stem` | Zero-allocation Martin Porter (1980) English Stemmer (Steps 1a-5b) in pure CP | `isConsonant`, `measurePrefix`, `measure`, `containsVowel`, `endsDoubleConsonant` |
| `stomp` | crates.io:stomp | `@stomp/stompjs`, `stompjs` | Zero-allocation STOMP 1.2 messaging protocol frame encoder, decoder, and header escaper i… | `StompHeader`, `StompFrame`, `empty`, `escapeHeader`, `unescapeHeader` |
| `strip-ansi` | npm:strip-ansi, crates.io:strip-ansi-escapes | `ansi-regex`, `strip-ansi-escapes`, `visible-length` | Zero-heap ECMA-48 / ANSI terminal escape sequence stripper (CSI, OSC, 2-byte ESC) and vis… | `strippedLen`, `stripAnsi`, `visibleAsciiCount` |
| `strip-bom` | npm:strip-bom, npm:strip-bom-buf | `bom-strip`, `strip-bom-buf` | Pure CP zero-allocation UTF-8/UTF-16/UTF-32 BOM detection, zero-copy stripping and idempo… | `BomInfo`, `detectBom`, `hasUtf8Bom`, `stripUtf8Bom`, `stripAnyBomOffset` |
| `strip-final-newline` | npm:strip-final-newline | `trim-newline` | Zero-copy final LF/CRLF newline stripper and normalizer matching npm strip-final-newline… | `stripFinalNewline`, `stripAllTrailingNewlines`, `hasFinalNewline`, `hasFinalCrlf`, `ensureFinalNewline` |
| `strip-indent` | npm:strip-indent, npm:min-indent | `min-indent` | Zero-allocation leading whitespace stripper (npm strip-indent + min-indent parity) | `siIsIndentChar`, `siCopyRange`, `minIndent`, `stripIndentBy`, `stripIndent` |
| `strip-json-comments` | npm:strip-json-comments | `comment-json` | Zero-allocation JSONC comment and trailing-comma stripper with line/column-preserving whi… | `StripOptions`, `isTrailingComma`, `stripComments`, `stripJsonc`, `stripCompact` |
| `strum` | crates.io:strum | - | Zero-heap enum variant string registry, case-insensitive parser, discriminant lookup, and… | `EnumVariant`, `stmStrEq`, `EnumRegistry`, `new`, `variantCount` |
| `supports-color` | npm:supports-color | `colorette` | Zero-allocation terminal color capability detection (supports-color v9 parity) powered by… | `ColorSupport`, `TerminalEnv`, `empty`, `tty`, `scContainsIgnoreCase` |
| `taffy` | crates.io:taffy | `@cap/taffy`, `moli-layout`, `yoga-layout` | Pure CP CSS layout engine supporting Block, Flexbox, and CSS Grid algorithms (absorbed fr… | - |
| `textwrap` | npm:wrap-ansi, crates.io:textwrap | `strip-indent`, `word-wrap` | Zero-allocation text wrapping, ANSI-aware display width, CJK wide-char breaking, indent/d… | `WrapOptions`, `defaults`, `withWidth`, `DecodedChar`, `WrapCursor` |
| `tonic` | crates.io:tonic, npm:@grpc/grpc-js | `grpc`, `grpc-codec` | Zero-allocation gRPC over HTTP/2 length-prefixed frame codec, 17 status codes, and grpc-t… | `GrpcFrameHeader`, `statusName`, `isRetryableStatus`, `encodeFrame`, `decodeHeader` |
| `tough-cookie` | npm:tough-cookie, crates.io:cookie_store | `cookiejar` | Zero-heap RFC 6265 HTTP Cookie, Set-Cookie parser, serializer, and domain/path matching j… | `Cookie`, `parseSetCookie`, `serializeSetCookie`, `getCookieHeaderValue`, `domainMatches` |
| `tower-http` | crates.io:tower-http | `tower-cors` | Zero-heap CORS origin matcher, wildcard subdomain check, and preflight method/header vali… | `findSchemeSep`, `isValidOrigin`, `matchOrigin`, `matchOriginList`, `isMethodAllowed` |
| `trough` | npm:trough | `unified`, `zwitch` | Zero-heap middleware pipeline engine and tag router in pure CP (covers unified & zwitch) | `StageOutcome`, `TagRoute`, `trghStrEq`, `trghIdentity`, `stageOk` |
| `type-is` | npm:type-is | `media-typer` | Zero-heap HTTP Content-Type matcher supporting shorthands, wildcards (text/*), and struct… | `RequestHeaders`, `normalizeTypePattern`, `normalize`, `extractEssence`, `isValidContentType` |
| `unicase` | crates.io:unicase | `case-insensitive` | Zero-heap Unicode & ASCII case-insensitive comparison, ordering, matching, and hashing (c… | `ucDecodeUtf8`, `ucEncodeUtf8`, `foldAsciiByte`, `foldCodepoint`, `caseFold` |
| `unique-names-generator` | npm:unique-names-generator | `human-id`, `names`, `petname` | Zero-allocation deterministic human-readable name generator for containers, sandboxes & s… | `splitmix64Next`, `adjectiveAt`, `adverbAt`, `nounAt`, `appendStr` |
| `url` | crates.io:url | `whatwg-url` | Pure CP zero-allocation WHATWG URL Standard parser, normalizer, and relative URL resolver… | `wuIsSchemeChar`, `wuAppendBytes`, `wuAppendByte`, `wuAppendPort`, `wuIsSpecialScheme` |
| `url-join` | npm:url-join | `join-url`, `urljoin` | Zero-allocation smart URL joiner, slash/dot-segment path normalizer, query merger, and tr… | `pushByte`, `isSchemeChar`, `schemePrefixLen`, `PartSplit`, `splitPart` |
| `url-template` | npm:url-template | `uri-templates`, `uritemplate` | Zero-allocation RFC 6570 URI Template (Levels 1-4) expander and validator | `TemplateVar`, `utIsAlpha`, `utIsDigit`, `utIsHex`, `utHexUpper` |
| `urlencoding` | crates.io:urlencoding | - | Zero-heap RFC 3986 percent-encoding and decoding in pure CP (modeled after Rust urlencodi… | `urlencHexUpper`, `urlencHexVal`, `isUnreserved`, `encodedLen`, `encodeBinary` |
| `urlpattern` | npm:urlpattern-polyfill | `@cap/urlpattern` | Zero-allocation WHATWG URLPattern standard implementation | `URLPattern`, `fromInitOpts`, `fromInit`, `fromStringOpts`, `fromString` |
| `uuencode` | npm:uuencode, crates.io:uuencode | - | Zero-heap POSIX/Unix uuencode and uudecode codec supporting 45-byte lines, backtick/space… | `uuEncChar`, `uuDecVal`, `encodeLine`, `decodeLine`, `encode` |
| `vary` | npm:vary | - | Zero-heap RFC 9110 HTTP Vary header manipulation, deduplication, case-insensitive lookup… | `isWs`, `isTchar`, `isValidFieldName`, `isWildcard`, `hasField` |
| `whatwg-mimetype` | npm:whatwg-mimetype | - | Zero-allocation WHATWG MIME Sniffing Standard MIMEType parser, parameter map, essence, an… | `MimeParam`, `wmimeIsHttpWs`, `wmimeIsTokenChar`, `wmimeEndsWithIgnoreCase`, `wmimePushLower` |
| `wildmatch` | crates.io:wildmatch | - | Zero-heap linear-time wildcard (*, ?, custom wildcards & case-insensitive) pattern matche… | `wmByteEq`, `wmMatchCore`, `WildMatch`, `new`, `newWithWildcards` |
| `wkt` | crates.io:wkt | - | Zero-heap GIS Well-Known Text (WKT) parser, formatter, and bounding-box calculator for PO… | `Coord2D`, `WktGeometry`, `WktBbox`, `wktZeroCoord`, `wktEmptyGeom` |
| `ws` | npm:ws | `tokio-tungstenite`, `tungstenite` | Zero-heap RFC 6455 WebSocket binary frame header encoder/decoder, XOR masking, and close… | `FrameHeader`, `isControlOpcode`, `isValidOpcode`, `applyMask`, `decodeHeader` |

## 5. JSON, YAML, XML, TOML & Parsers

> JSON / YAML / XML / TOML / CSV / 语法解析（共 151 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/cmark` | c:cmark | - | CommonMark 0.31.1 official C reference Markdown to HTML/XML/LaTeX renderer | `cmark_markdown_to_html`, `cmark_version`, `cmark_version_string`, `free`, `versionString` |
| `@cap/miniaudio` | c:miniaudio | - | Cross-platform audio playback, capture, decoding (WAV/FLAC/MP3) and PCM resampling (minia… | `cp_ma_version_string`, `cp_ma_decoder_from_memory`, `cp_ma_free`, `cp_ma_resampler_create`, `cp_ma_resampler_process` |
| `@cap/yyjson` | c:yyjson | - | High performance JSON library (yyjson v0.10.0) native C binding | `cp_yyjson_read`, `cp_yyjson_doc_free`, `cp_yyjson_doc_get_root`, `cp_yyjson_doc_get_read_size`, `cp_yyjson_doc_get_val_count` |
| `acorn` | npm:acorn | `esprima` | Zero-allocation ES2024 JavaScript lexer and ES Module import/export scanner (npm acorn v8… | `JsToken`, `JsModuleSummary`, `acnIsBinDigit`, `acnIsOctDigit`, `acnIsIdentStart` |
| `ansi-regex` | npm:ansi-regex | - | Zero-heap ANSI escape sequence matcher & locator reusing anstyle-parse, matching npm ansi… | `AnsiSpan`, `testAnsi`, `findFirstAnsi`, `findAllAnsi`, `countAnsiSequences` |
| `anymatch` | npm:anymatch | `match-any` | - | `startsWithDirPrefix`, `globMatchAt`, `matchPattern`, `anymatchIndex`, `anymatch` |
| `astar` | crates.io:astar | `a-star` | Zero-heap 2D grid A* shortest pathfinding engine with 4-way Manhattan & 8-way Octile diag… | `GridPos`, `AStarResult`, `absDiffUsize`, `heuristic`, `GridMap` |
| `balanced-match` | npm:balanced-match | - | Zero-allocation nested balanced delimiter matcher (npm balanced-match v3 parity) in pure… | `BalancedResult`, `bmMakeRange`, `bmEmptyResult`, `balancedRange`, `balanced` |
| `bcp-47` | npm:bcp-47 | `bcp-47-match`, `unic-langid` | Zero-allocation RFC 5646 / BCP-47 language tag parser, canonicalizer, and fallback locale… | `Bcp47Tag`, `invalid`, `SubtagSpan`, `eqSubtagNormalized`, `isAllAlpha` |
| `bendy` | crates.io:bendy | `bencode`, `serde_bencode` | BitTorrent BEP-3 deterministic binary Bencode streaming encoder, zero-copy decoder, valid… | `BencodeIntResult`, `BencodeBytesResult`, `BencodeWriter`, `init`, `writeByte` |
| `bloom-filters` | npm:bloom-filters, crates.io:bloomfilter | `bloomfilter`, `fastbloom` | - | `fnv1a64`, `djb2Mix64`, `popcount`, `fillRatio`, `optimalNumHashes` |
| `braces` | npm:braces | `brace-expansion` | Zero-allocation Bash/Glob brace expansion and sequence range generator (braces + fill-ran… | `BraceResult`, `itemAt`, `BrExpander`, `brInitExpander`, `brToResult` |
| `camelcase-keys` | npm:camelcase-keys | `decamelize-keys` | - | `ckIsSpace`, `ckWriteByte`, `ckWriteSlice`, `ckConvertJsonKeys`, `convertJsonKeysToCamel` |
| `cast` | crates.io:cast | - | Zero-allocation checked primitive numeric casts preventing silent overflow, underflow, an… | `CastError`, `u8FromI64`, `u8FromU64`, `u16FromI64`, `u32FromI64` |
| `cexpr` | crates.io:cexpr | `c-expr` | Zero-allocation C constant expression parser and evaluator (full C operator precedence, h… | `EvalResult`, `Parser`, `skipWs`, `peek`, `peek2` |
| `chrome-trace-event` | npm:chrome-trace-event | - | Zero-heap Chrome DevTools / Perfetto Trace Event JSON serializer | `TracePhase`, `TraceEvent`, `phaseCode`, `ctevWriteByte`, `ctevWriteStr` |
| `cjs-module-lexer` | npm:cjs-module-lexer | - | Zero-allocation CommonJS static named export and re-export lexer (npm cjs-module-lexer pa… | `CjsParseResult`, `CjslLexer`, `CjslStrRes`, `cjslIsWs`, `cjslIsIdentStart` |
| `color-name` | npm:color-name | `color-convert`, `color-string`, `css-color-names` | Zero-allocation 148 W3C CSS Color 4 named colors lookup and exact RGB/HSL/HSV/HEX color s… | `RgbColor`, `ColorEntry`, `cnToLower`, `cnCmpIgnoreCase`, `colorAt` |
| `combine` | crates.io:combine | - | Zero-copy streaming parser combinators with line/column cursor tracking and backtracking… | `CharPred`, `CursorMark`, `ParseCursor`, `new`, `remaining` |
| `conventional-commits-parser` | npm:conventional-commits-parser | `commitlint`, `git-conventional` | Zero-allocation Conventional Commits 1.0.0 parser, formatter, and Semver bump recommender | `SemverBump`, `CommitFooter`, `empty`, `ParsedCommit`, `invalid` |
| `cosmiconfig` | npm:cosmiconfig | - | Zero-heap pure CP configuration file search planner, candidate path builder, and loader d… | `cosmiEndsWithIgnoreCase`, `cosmiBasename`, `cosmiTrimTrailingSlash`, `ExplorerOptions`, `defaults` |
| `cron` | crates.io:cron | - | Zero-allocation 5-field POSIX Cron bitmask parser and next UTC trigger timestamp calculat… | `bit64`, `bit32`, `bit16`, `bit8`, `parseUint` |
| `cron-parser` | npm:cron-parser | - | Zero-heap 5-field standard Cron expression parser, bitmask scheduler, and time matcher (c… | `crnParseUint`, `crnDaysInMonth`, `crnParseField`, `CronSchedule`, `invalid` |
| `cssparser` | crates.io:cssparser | - | Zero-heap CSS Syntax Level 3 tokenizer and lexer in pure CP | `CssTokKind`, `CssToken`, `csspIsIdentStart`, `csspIsIdentChar`, `csspStartsIdent` |
| `cssstyle` | npm:cssstyle, npm:style-to-object | `inline-style-parser` | Zero-allocation CSS inline style declaration parser, query, mutator, and serializer (npm… | `CssProp`, `cstSkipSpaceAndComments`, `cstStripTrailingComments`, `CstParsedValue`, `cstExtractImportant` |
| `csv-core` | crates.io:csv-core | - | Zero-allocation streaming RFC 4180 CSV reader/writer state machine (Rust csv-core v0.2 pa… | `CsvReadResult`, `csvcNeedsQuote`, `CsvReader`, `new`, `withDelimiter` |
| `csv-parse` | npm:csv-parse | `csv-stringify`, `papaparse` | Zero-heap RFC 4180 CSV/TSV record parser and serializer with quoted fields, escaped quote… | `CsvFieldSpan`, `CsvParseResult`, `parseRecord`, `formatField`, `formatFieldSafe` |
| `didyoumean` | npm:didyoumean | `didyoumean2`, `fastest-levenshtein`, `leven` | Zero-allocation spell-suggestion & edit-distance engine (didyoumean / fastest-levenshtein… | `min3`, `levenshtein`, `damerauLevenshtein`, `similarity`, `Suggestion` |
| `diff-sequences` | npm:diff-sequences, crates.io:lcs-diff | `fast-diff`, `lcs`, `similar-lcs` | Zero-heap Longest Common Subsequence (LCS) length, diff insert/delete stats, LCS similari… | `SubstringMatch`, `DiffStats`, `lcsLength`, `diffStats`, `lcsSimilarity` |
| `dom-serializer` | npm:dom-serializer | `domelementtype`, `w3c-xmlserializer` | Zero-heap HTML/XML DOM node serializer (covers domelementtype and w3c-xmlserializer) | `DomNodeKind`, `DomAttr`, `SerializeOptions`, `dsrlWriteByte`, `dsrlWriteAttrValue` |
| `dotenv-expand` | npm:dotenv-expand | - | Zero-heap .env parser and POSIX variable expansion engine (${VAR}, ${VAR:-default}, $VAR… | `EnvEntry`, `EnvMap`, `new`, `len`, `set` |
| `ejs` | npm:ejs | `eta`, `hbs`, `liquidjs`, `nunjucks` | Zero-heap EJS template engine supporting <%= escaped %>, <%- raw %>, <%# comments %>, <%… | `EjsEntry`, `EjsContext`, `new`, `setStr`, `setBool` |
| `emoji-regex` | npm:emoji-regex | - | Zero-allocation Unicode RGI Emoji UTF-8 scanner and extractor (npm emoji-regex parity) in… | `EmojiSpan`, `EmjDecoded`, `emjDecodeUtf8`, `emjIsRegionalIndicator`, `emjIsSkinTone` |
| `env-paths` | npm:env-paths | - | Zero-allocation cross-platform application directory resolver (Linux XDG, macOS Library… | `EnvPlatform`, `EnvPathsInput`, `new`, `linux`, `macos` |
| `env_filter` | crates.io:env_filter | `env-filter` | Zero-allocation RUST_LOG-style hierarchical log filter parser and longest-prefix module m… | `LogLevel`, `FilterDirective`, `efltLevelRank`, `parseLogLevel`, `efltMatchesTarget` |
| `error-stack-parser` | npm:error-stack-parser | `clean-stack`, `stacktrace-parser` | Zero-allocation multi-language stack trace parser & cleaner supporting V8/Node/Bun, Spide… | `StackFrame`, `empty`, `ParsedStack`, `frameAt`, `isInternalLocation` |
| `es-module-lexer` | npm:es-module-lexer | - | Zero-allocation ES module static/dynamic import and export lexer | `ImportKind`, `ImportSpecifier`, `specifier`, `ExportSpecifier`, `name` |
| `escape-string-regexp` | npm:escape-string-regexp | `escape-regexp`, `lodash.escaperegexp` | Escape RegExp special characters in a string (clean-room CP implementation of npm escape… | `esrIsSpecial`, `isRegexpMeta`, `hasRegexpMeta`, `needsRegexEscape`, `escapedRegexpLen` |
| `esquery` | npm:esquery | - | Zero-allocation ESTree AST CSS-like selector parser and matcher (npm esquery parity) | `SelectorKind`, `AttrOp`, `AstNodeInfo`, `SelectorNode`, `ParsedSelector` |
| `expr-eval` | npm:expr-eval | `evalexpr`, `filtrex`, `jexl`, `meval` | Zero-allocation recursive-descent expression evaluation engine with variables, ternary/lo… | `ExprError`, `EvalResult`, `success`, `fail`, `EnvEntry` |
| `fast-deep-equal` | npm:fast-deep-equal, npm:deep-is | `deep-equal`, `dequal` | - | `ValueSpan`, `DecChar`, `isWs`, `skipWs`, `matchLit` |
| `fast-fifo` | npm:fast-fifo | - | Zero-heap O(1) ring-buffer FIFO queue for i64 and string items | `FifoI64`, `len`, `isEmpty`, `isFull`, `push` |
| `fast-glob` | npm:fast-glob, npm:tinyglobby | - | Zero-heap pure CP fast-glob pattern set, dynamic pattern detector, and path escaper (clea… | `fglToLower`, `fglIsGlobMeta`, `fglNormalizeRelPath`, `fglPathDepth`, `fglHasDotSegment` |
| `fast-json-stable-stringify` | npm:fast-json-stable-stringify, npm:json-stable-stringify-without-jsonify | `canonicalize`, `json-stable-stringify`, `serde_jcs` | Zero-allocation RFC 8785 JSON Canonicalization Scheme (JCS) deterministic serializer & se… | `JcsResult`, `fail`, `ObjEntry`, `StepRes`, `SkipRes` |
| `fast-redact` | npm:fast-redact | `maskdata`, `redact-pii`, `secrecy` | Zero-allocation PII & secret redaction/masking engine (fast-redact / maskdata / secrecy p… | `RedactOptions`, `defaultAll`, `strict`, `isTokenChar`, `isEmailLocalChar` |
| `fastbloom` | crates.io:fastbloom | `bloom-filters`, `bloomfilter` | Zero-allocation Kirsch-Mitzenmacher double-hashing Bloom filters BloomFilter1024/BloomFil… | `makeU64`, `addWrap64`, `mulWrap64`, `splitMix64`, `HashPair` |
| `fastest-levenshtein` | npm:fastest-levenshtein, crates.io:levenshtein | `edit-distance`, `fast-levenshtein` | Zero-heap Levenshtein edit distance, OSA Damerau-Levenshtein transposition distance, norm… | `absDiff`, `min3`, `distance`, `damerauDistance`, `similarity` |
| `fastq` | npm:fastq | - | Zero-allocation fast in-memory fixed-concurrency work queue with push, unshift, pause, re… | `FastQueue`, `new`, `length`, `running`, `idle` |
| `file-type` | npm:file-type, crates.io:infer | `mmmagic`, `tree_magic_mini` | Zero-allocation binary file magic bytes signature sniffer (25+ image, archive, document… | `FileType`, `mbMatch`, `mbEqAt`, `detect`, `isImage` |
| `fill-range` | npm:fill-range | - | Zero-heap numeric, alphabetic, stepped, and zero-padded range expansion engine (npm fill… | `isAsciiAlpha`, `absStepU64`, `absDiffI64`, `countRange`, `expandNumbers` |
| `flat` | npm:flat | `dot-prop`, `flatten-json` | Zero-allocation JSON flattening (a.b.0.c), dot-prop path lookup & flat-to-JSON reconstruc… | `FlatResult`, `empty`, `pushEntry`, `keyAt`, `valAt` |
| `flatted` | npm:flatted | - | Zero-allocation circular-reference-safe flattened JSON serializer and parser with fixed 6… | `FlatNodeKind`, `FlatNode`, `FlatEdge`, `fltEmptyNode`, `fltEmptyEdge` |
| `geo` | crates.io:geo | `geolib`, `haversine` | Zero-allocation spherical geometry engine: Haversine distance, initial bearing, destinati… | `Coord`, `Bounds`, `toRad`, `toDeg`, `normalizeLon` |
| `geojson` | crates.io:geojson | - | Zero-heap RFC 7946 GeoJSON geometry & feature parser, formatter, and WKT interop built on… | `GeoJsonGeometry`, `fromWkt`, `toWkt`, `GeoJsonFeature`, `init` |
| `github-slugger` | npm:github-slugger | `markdown-toc`, `md-toc` | Zero-allocation Markdown heading outline extractor, GitHub-compatible anchor slugger & au… | `Heading`, `TocResult`, `empty`, `slugAt`, `levelAt` |
| `glob-match` | crates.io:glob-match | `globset` | Zero-allocation, anti-backtracking path glob and brace alternation matching engine | `GlobSpan`, `gbmFindClassClose`, `gbmMatchCharClass`, `gbmMatchCore`, `gbmFindBracePair` |
| `glob-parent` | npm:glob-parent | - | Zero-allocation glob static parent directory extractor, glob detector, and escaper (glob… | `GlobSplit`, `findMatchingBracket`, `findMatchingBrace`, `findFirstGlobPos`, `stripLeadingNegation` |
| `glob-to-regexp` | npm:glob-to-regexp | `glob-to-regex` | Zero-allocation POSIX/glob wildcard to ECMAScript/PCRE regular expression converter with… | `GlobOptions`, `pushByte`, `pushSlice`, `isEscapeMeta`, `globToRegex` |
| `globset` | crates.io:globset | - | Zero-allocation multi-glob set matcher and override engine (Rust globset v0.4 parity) com… | `GlobSetOptions`, `defaults`, `gsToLower`, `gsByteEq`, `gsHasPrefix` |
| `haversine` | npm:haversine, crates.io:haversine | `geo-distance`, `geolib` | Zero-allocation WGS-84 spherical Haversine great-circle distance, initial bearing, midpoi… | `LatLon`, `hgAbs`, `hgClamp`, `hgSqrt`, `hgWrapPi` |
| `highlight.js` | npm:highlight.js | `prismjs`, `shiki` | Zero-allocation multi-language lexer and syntax highlighter for Code, JSON, and SQL with… | `Token`, `isIdentStart`, `isIdentCont`, `sliceEq`, `sliceEqIgnoreCase` |
| `home` | crates.io:home, npm:untildify | `directories`, `dirs-sys`, `homedir-polyfill`, `tildify` | - | `isSlash`, `writeByte`, `trimTrailingSlashes`, `resolveHomeDir`, `expandTilde` |
| `ical-generator` | npm:ical-generator | `icalendar`, `ics`, `node-ical` | Zero-allocation RFC 5545 iCalendar (.ics) VCALENDAR/VEVENT generator and parser in pure CP | `IcalEvent`, `ParsedEvent`, `pushSlice`, `pushEscapedText`, `pushPropRaw` |
| `icu_locid` | crates.io:icu_locid | `icu_locale_core` | Zero-allocation BCP-47 / UTS #35 Unicode Language Identifier parser, canonicalizer, and l… | `locIsSep`, `locIsDigitByte`, `locEmptyVariants`, `locLangEqStr`, `locRegionEqStr` |
| `icu_normalizer` | crates.io:icu_normalizer | `icu_properties`, `unicode-normalization` | Zero-allocation UAX #15 Unicode NFC / NFD / NFKC / NFKD normalization, canonical combinin… | `InormUtf8Dec`, `inormDecodeUtf8`, `inormUtf8Len`, `inormEncodeUtf8`, `canonicalCombiningClass` |
| `ignore` | npm:ignore | `gitignore-parser`, `ignore-rs` | Zero-heap .gitignore specification rule engine (clean-room CP implementation of npm ignor… | `IgnoreRule`, `igTrimRightSpaces`, `igHasInnerSlash`, `igRuleMatches`, `igMatchSingle` |
| `ini` | npm:rc, npm:ini | - | Zero-heap INI / .gitconfig / .npmrc / .editorconfig parser and writer with sections, comm… | `IniEntry`, `isWs`, `IniDoc`, `parse`, `len` |
| `is-extglob` | npm:is-extglob | `extglob` | Zero-allocation Bash/Micromatch extglob pattern detector (@(...), !(...), *(...), +(...)… | `ExtglobKind`, `ExtglobSpan`, `isExtglobPrefix`, `extglobKindFromByte`, `extglobPrefixByte` |
| `is-glob` | npm:is-glob | `glob-detect` | Zero-allocation glob pattern detector reusing is-extglob | `hasClosedBracket`, `hasClosedBrace`, `hasUnescapedWildcard`, `isGlob`, `isGlobDefault` |
| `js-yaml` | npm:js-yaml, crates.io:serde_yaml | `serde_yaml`, `serde_yml`, `yaml` | YAML 1.1 parser and emitter (libyaml 0.2.5) native C binding | `cp_yaml_parse_events`, `cp_yaml_parser_free`, `cp_yaml_next_event`, `cp_yaml_event_type`, `cp_yaml_event_scalar` |
| `jsesc` | npm:jsesc | - | Zero-allocation JavaScript & JSON string escaper with ES6 code point, script-context, and… | `JsescOptions`, `default`, `jsonDefault`, `JescDecoded`, `jescHexChar` |
| `jsonpath-rust` | crates.io:jsonpath-rust | - | Zero-heap RFC 9535 JSONPath expression parser and canonical serializer in pure CP | `JpSegKind`, `JpSegment`, `jprIsWs`, `jprIsDigit`, `jprIsIdentStart` |
| `jsonpointer` | npm:jsonpointer | `fast-json-patch`, `json-pointer`, `jsonptr` | Zero-allocation RFC 6901 JSON Pointer validator, escaper, segment navigator, array index… | `isValid`, `escapeToken`, `unescapeToken`, `countSegments`, `hasSegment` |
| `jsonrpc-core` | crates.io:jsonrpc-core, npm:json-rpc-2.0 | `jayson`, `jsonrpsee` | Zero-heap JSON-RPC 2.0 request/notification/result/error encoder, envelope validator, bat… | `isServerError`, `errorMessage`, `isWs`, `appendByte`, `appendSlice` |
| `keep-a-changelog` | npm:keep-a-changelog | `changelog-parser`, `parse-changelog` | Zero-allocation Keep a Changelog 1.1.0 parser, release lookup, section counter, and heade… | `ChangeKind`, `ReleaseInfo`, `empty`, `ParsedChangelog`, `releaseAt` |
| `language-tags` | npm:language-tags, npm:language-subtag-registry | - | Zero-heap BCP 47 / RFC 5646 language tag parser, canonical formatter, and RFC 4647 range… | `Bcp47Tag`, `ltgIsAlpha`, `ltgIsDigit`, `ltgIsAlnum`, `ltgIsSep` |
| `ldapjs` | npm:ldapjs, crates.io:ldap3 | `ldap-dn` | Zero-heap RFC 4514 LDAP Distinguished Name parser, value escaper/unescaper, validator, an… | `RdnAttr`, `isWs`, `isValidAttrType`, `isEscapedAt`, `hasValidEscapes` |
| `levn` | npm:levn | - | Zero-heap Light Value Notation (levn) scalar, list, and object parser | `LevnKind`, `LevnValue`, `LevnPair`, `lvnMakeInvalid`, `lvnTryParseNumber` |
| `lexical-parse-float` | crates.io:lexical-parse-float | `lexical-parse-integer`, `lexical-util` | Zero-allocation pure CP strict floating-point and radix integer string parser (rust-lexic… | `ParseFloatResult`, `ParseIntResult`, `lexpToLower`, `lexpEqIgnoreCase`, `lexpDecodeDigit` |
| `lexical-write-float` | crates.io:lexical-write-float, crates.io:dtoa-short | `lexical-write-integer` | Zero-allocation pure CP integer and floating-point formatter (rust-lexical lexical-write… | `lexwCopyStr`, `lexwWritePaddedU64`, `lexwWriteSpecialFloat`, `writeUintRadix`, `writeIntRadix` |
| `lilconfig` | npm:lilconfig | - | Zero-heap pure CP lightweight configuration explorer with JSON/JS defaults and custom loa… | `lilEndsWithIgnoreCase`, `lilBasename`, `lilIsNoExt`, `LilconfigOptions`, `defaults` |
| `litrs` | crates.io:litrs | - | Zero-allocation Rust literal lexer, validator, and string unescaper (Rust litrs parity) | `LiteralKind`, `ParsedLiteral`, `ltrInvalid`, `ltrStrEq`, `ltrIsIdentStart` |
| `lunr` | npm:lunr | `flexsearch`, `minisearch` | Zero-allocation in-memory inverted index and BM25 full-text search engine with prefix mat… | `SearchHit`, `DocMeta`, `TermEntry`, `Posting`, `fnv1aLower` |
| `markdown-table` | npm:markdown-table | - | Zero-heap GFM Markdown table renderer with automatic column width calculation and alignme… | `TableAlign`, `mdtbWriteByte`, `mdtbWriteStr`, `mdtbWriteRepeat`, `mdtbGetAlign` |
| `marked` | npm:marked | `markdown-it`, `remark` | Zero-heap CommonMark/GFM Markdown to HTML compiler and plain-text stripper in pure CP wit… | `MarkedOptions`, `defaultMarkedOptions`, `mkdWriteByte`, `mkdWriteStr`, `mkdWriteEscaped` |
| `metaphone` | npm:metaphone | `double-metaphone` | Zero-allocation Lawrence Philips Metaphone English phonetic encoding algorithm in pure CP | `isVowel`, `metaphone`, `soundsLike` |
| `micromatch` | npm:micromatch | - | Zero-allocation glob matching suite (npm micromatch v4 parity) with brace range expansion… | `mmHasBrace`, `mmCountLeadingNeg`, `mmMatchPositiveExpanded`, `mmWriteWrapped`, `mmContainsSinglePositive` |
| `minimatch` | npm:minimatch | `micromatch` | Minimal matching utility converting glob expressions (clean-room CP implementation of npm… | `MinimatchOptions`, `defaults`, `miniToPico`, `isCommentPattern`, `isNegatedPattern` |
| `minipass` | npm:minipass | - | Zero-allocation fixed-capacity ring-buffer byte stream with synchronous backpressure and… | `mpassMin`, `MinipassStream`, `new`, `bufferedBytes`, `freeSpace` |
| `module-details-from-path` | npm:module-details-from-path | - | Zero-heap node_modules and cap_modules path parser extracting package name, basedir, and… | `ModuleDetails`, `mdfpIsSep`, `mdfpMatchDir`, `mdfpSkipSeps`, `mdfpFindSep` |
| `mri` | npm:mri, crates.io:lexopt | `pico-args`, `yargs-parser` | Zero-allocation POSIX/GNU CLI argument parser (--flag, --key=val, --key val, -abc short c… | `ParsedArg`, `strEq`, `parseArgs`, `hasFlag`, `getOption` |
| `ndjson` | npm:ndjson | - | Zero-heap NDJSON / JSON Lines streaming incremental line splitter, scanner, and writer wi… | `NdjsonLine`, `isBlankSlice`, `nextLine`, `countLines`, `NdjsonSplitter` |
| `nom` | crates.io:nom | `nom-parser` | Zero-allocation streaming parser combinator primitives (tag, tagNoCase, take, takeUntil… | `ParseRes`, `IntRes`, `UintRes`, `nomFail`, `nomOk` |
| `num-rational` | crates.io:num-rational | - | Zero-allocation exact rational number (Ratio64) arithmetic library with canonical reducti… | `nratAbsU64`, `nratReduce`, `Ratio64`, `new`, `fromInt` |
| `object-hash` | npm:object-hash | - | Zero-allocation deterministic order-independent structured object hasher using FNV-1a 64… | `HashField`, `ohshFnvOffset`, `ohshFnvPrime`, `ohshFeedByte`, `ohshFeedBytes` |
| `opfs` | crates.io:moli-opfs | `@cap/opfs` | Pure-CP WHATWG Origin Private File System (OPFS) with origin sandboxing, path traversal d… | - |
| `parse-json` | npm:parse-json, npm:json-parse-even-better-errors | - | Zero-allocation RFC 8259 JSON diagnostic validator with line/column locations and codeFra… | `JsonDiagKind`, `JsonDiagResult`, `PjsParser`, `PjsLoc`, `PjsLineSpan` |
| `parse-svg-path` | npm:parse-svg-path | `svg-path-parser`, `svgtypes` | Zero-allocation SVG path `d` attribute parser, bounding box calculator, and canonical for… | `PathCmd`, `empty`, `ParsedPath`, `invalid`, `cmdAt` |
| `path-clean` | crates.io:path-clean | - | Zero-heap lexical POSIX path cleaner following Go filepath.Clean / Rust path-clean semant… | `pclByteAt`, `pclCleanTwo`, `cleanPath`, `cleanJoin`, `isClean` |
| `path-key` | npm:path-key | `env-path-key` | Zero-heap cross-platform PATH environment variable key lookup and PATH list splitting mat… | `PathSpan`, `EnvPair`, `PathKeyOptions`, `isWindowsPlatform`, `isPathKeyName` |
| `pep440_rs` | crates.io:pep440_rs | `pep440-rs` | Zero-heap PEP 440 Python version parser, total-order comparator, and specifier matcher in… | `PreKind`, `Pep440Version`, `pepInvalid`, `pepIsDigit`, `pepIsSpace` |
| `picomatch` | npm:picomatch | - | Zero-allocation glob matcher & static base scanner (npm picomatch v4 parity) with globsta… | `PicoOptions`, `defaults`, `pmCharEq`, `pmBasenameSlice`, `pmIsLeadingDot` |
| `pkg-dir` | npm:pkg-dir | - | Zero-heap Node.js/CP package root directory finder locating nearest ancestor package.json… | `pkdPush`, `packageDirectoryInList`, `capPackageDirectoryInList`, `packageDirectoryBounded` |
| `pkg-types` | npm:pkg-types | - | Zero-heap package.json and cap.json manifest parser and package name validator | `PkgManifest`, `PkgNameParts`, `pkgtIsSpace`, `pkgtSkipSpace`, `pkgtStrEq` |
| `plist` | crates.io:plist | - | Zero-allocation Apple XML Property List (.plist) dictionary parser and serializer in pure… | `PlistValKind`, `PlistValue`, `plstInvalid`, `plstEq`, `plstStartsAt` |
| `postcss` | npm:postcss | `css-tree`, `lightningcss` | Zero-heap CSS AST parser, query/mutation engine, and serializer for CP (clean-room MIT im… | `pcCopyTrimmed`, `pcAppendSlice`, `pcAppendByte`, `pcIsDeclAtRule`, `PostCssDecl` |
| `postcss-value-parser` | npm:postcss-value-parser | `css-unit-converter`, `parse-css-dimension` | Zero-allocation CSS dimension, length, angle, time, and resolution parser and unit conver… | `CssUnitKind`, `CssDimension`, `CssContext`, `defaultCtx`, `invalidDim` |
| `prettier` | npm:prettier | - | Zero-heap JSON and CSS pretty-printer formatter (clean-room CP implementation inspired by… | `FormatOptions`, `defaults`, `pfIsSpace`, `pfPushByte`, `pfPushIndent` |
| `publicsuffix` | crates.io:publicsuffix, npm:tldts-core | - | Zero-heap pure-CP Public Suffix List (PSL) parser for eTLD and registrable domain extract… | `pslToLower`, `pslIsLabelChar`, `pslBufEqLowerStr`, `pslCountPatternLabels`, `pslMatchSuffixPattern` |
| `read-pkg` | npm:read-pkg | - | Zero-allocation package.json / cap.json parser and normalizer for CP, reusing normalize-p… | `ReadPkgResult`, `rpkgIsSpace`, `rpkgStrEq`, `rpkgStartsWithAt`, `rpkgIsValueBoundary` |
| `read-pkg-up` | npm:read-pkg-up | - | Zero-allocation upward package.json finder, parser, and normalizer for CP, reusing find-u… | `PkgFileEntry`, `ReadPkgUpOptions`, `PkgQuickMeta`, `ReadPkgUpResult`, `parentDir` |
| `reading-time` | npm:reading-time | `text-statistics`, `word-count` | Zero-allocation bilingual EN/CJK document statistics, reading-time estimator, and LLM tok… | `TextStats`, `empty`, `DecodedChar`, `decodeUtf8`, `isCjkChar` |
| `regex` | crates.io:regex | `regex-automata`, `regex-syntax` | PCRE2 10.44 Perl-compatible regular expression engine with SLJIT native JIT acceleration | `cp_pcre2_compile`, `cp_pcre2_match`, `cp_pcre2_free`, `cp_pcre2_is_jit`, `cp_pcre2_version` |
| `regex-escape` | crates.io:regex-escape | - | Zero-heap regular expression literal escaper, character-class escaper, unescaper, and met… | `isMetaChar`, `isEscapeTarget`, `needsEscape`, `escapedLen`, `escapeRegex` |
| `regex-lite` | crates.io:regex-lite | - | Zero-allocation linear-time Thompson NFA regex engine (Rust regex-lite v0.1 parity) compo… | `RegexMatch`, `len`, `RlInst`, `RlClass`, `RlCompileCtx` |
| `regex-syntax` | crates.io:regex-syntax | - | Zero-allocation regular expression syntax validator, metacharacter escaper, and literal p… | `RegexSyntaxInfo`, `isOk`, `RsxStep`, `isMetaCharacter`, `escapeRegex` |
| `rehype` | npm:rehype | `hast` | Zero-allocation HAST (Hypertext Abstract Syntax Tree) builder & HTML5 serializer (npm reh… | `rhWriteByte`, `isVoidElement`, `HastAttr`, `HastNode`, `rhMakeNode` |
| `resolv-conf` | crates.io:resolv-conf | - | Zero-heap POSIX /etc/resolv.conf DNS resolver configuration parser | `ResolvConfig`, `defaultResolvConfig`, `parseResolvConf` |
| `resp` | crates.io:resp | `redis-parser`, `resp2` | Zero-heap Redis RESP2 wire protocol streaming frame parser and command encoder | `RespFrame`, `makeFrame`, `IntResult`, `parseI64`, `findCrlf` |
| `rle-decode-fast` | crates.io:rle-decode-fast | `packbits`, `rle` | Zero-allocation Apple/TIFF PackBits byte run-length compression and Prometheus/Gorilla-st… | `encodePackBits`, `decodePackBits`, `encodeDeltaI64`, `decodeDeltaI64`, `encodeDeltaOfDeltaI64` |
| `romans` | npm:romans, crates.io:roman | `roman-numerals` | Zero-allocation strict Roman numeral (1..3999) bidirectional parser, validator, and forma… | `MIN_ROMAN`, `MAX_ROMAN`, `MAX_ROMAN_LEN`, `romanCharValue`, `romanLen` |
| `ron` | crates.io:ron | - | Zero-heap Rusty Object Notation (RON) lexer and top-level field extractor in pure CP | `RonTokenKind`, `RonToken`, `ronpIsWs`, `ronpIsDigit`, `ronpIsHexDigit` |
| `rs_merkle` | crates.io:rs_merkle | `merkle`, `merkletreejs` | Zero-allocation RFC 6962 domain-separated SHA-256 Merkle tree and inclusion proof verifie… | `Hash32`, `equals`, `toHex`, `hexLower`, `zeroHash` |
| `rss` | crates.io:rss | `feed-rs`, `rss-parser` | Zero-allocation RSS 2.0 XML feed generator and CDATA-aware tag extractor in pure CP | `RssChannel`, `RssItem`, `pushSlice`, `pushXmlEscaped`, `pushTag` |
| `s2` | crates.io:s2 | - | Zero-heap Google S2 spherical geometry: 64-bit S2CellId face/level/parent/child/contains… | `LatLng`, `fromDegrees`, `isValid`, `latRad`, `lngRad` |
| `saxes` | npm:saxes, npm:sax | - | Zero-allocation streaming SAX XML 1.0 event parser with tag stack validation and entity d… | `XmlEventKind`, `XmlAttr`, `XmlEvent`, `saxEmptyAttrs`, `saxMakeEvent` |
| `sct` | crates.io:sct | - | Zero-allocation RFC 6962 Certificate Transparency Signed Certificate Timestamp (SCT) pars… | `SctVersion`, `HashAlgorithm`, `SignatureAlgorithm`, `SignedCertificateTimestamp`, `sctInvalid` |
| `semver` | npm:semver, crates.io:semver-range | `node-semver`, `semver-parser`, `semver-rs` | Unified zero-heap SemVer 2.0.0 parser, comparator, npm range evaluator, and Rust Cargo Ve… | `svrIsIdentChar`, `svrIsWildcardStr`, `svrParseU32Strict`, `svrIsAllDigits`, `svrValidatePre` |
| `semver-diff` | npm:semver-diff | - | Zero-allocation SemVer upgrade diff classifier (major, minor, patch, pre*, build) and bre… | `DIFF_NONE`, `DIFF_MAJOR`, `DIFF_MINOR`, `DIFF_PATCH`, `DIFF_PREMAJOR` |
| `simple-statistics` | npm:simple-statistics | `stats`, `welford` | Zero-heap Welford online statistics, Chan parallel merge, descriptive slice stats, covari… | `absF64`, `sqrtF64`, `OnlineStats`, `new`, `push` |
| `skiplist` | crates.io:skiplist | `crossbeam-skiplist` | Zero-allocation static-pool deterministic skip list (O(log N) ordered map, lowerBound, ra… | `SkipEntry`, `none`, `SkipNode`, `emptyNode`, `SkipList` |
| `space-separated-tokens` | npm:space-separated-tokens | `comma-separated-tokens` | Zero-allocation HTML/SVG space-separated and comma-separated token list parser and serial… | `parseSpaceTokens`, `parse`, `countTokens`, `tokenAt`, `hasSpaceToken` |
| `ssri` | npm:ssri | `subresource-integrity` | Zero-allocation W3C Subresource Integrity (SRI) parser, validator, constant-time matcher… | `SriAlgo`, `SriHash`, `SriIntegrity`, `get`, `isEmpty` |
| `stack-utils` | npm:stack-utils | - | Zero-heap V8 stack trace line parser extracting function name, file path, line, column, a… | `StackFrame`, `stkuInvalid`, `stkuParseLoc`, `parseStackLine` |
| `strnum` | npm:strnum | - | Zero-heap configurable string-to-number parser for CP (clean-room MIT implementation of n… | `StrNumOptions`, `StrNumResult`, `snumInvalid`, `snumIsSpace`, `snumHexDigit` |
| `subtitle` | npm:subtitle | `srt-parser-2`, `webvtt-parser` | Zero-heap SRT & WebVTT subtitle parser, timecode formatter, cue time-shifter, and SRT<->V… | `SubtitleFormat`, `Cue`, `CueList`, `parseUint`, `parseTimestampMs` |
| `terser` | npm:terser | `uglify-js` | Zero-allocation lexer-safe JS/TS/CSS code minifier (npm terser parity) preserving strings… | `MinifyOptions`, `defaults`, `MinifyStats`, `tmIsSpace`, `tmIsWord` |
| `timeago.js` | npm:timeago.js | `chrono-humanize`, `javascript-time-ago`, `timeago` | Zero-allocation deterministic relative time formatter (EN/ZH, Long/Short/Compact) | `TimeagoLocale`, `TimeagoStyle`, `TimeUnit`, `ScaledDelta`, `absU64` |
| `tinytemplate` | crates.io:tinytemplate | `handlebars-rs`, `tera` | Zero-allocation Mustache/Handlebars-compatible template engine with default HTML XSS esca… | `VarEntry`, `ListMeta`, `ListItemEntry`, `BlockKind`, `BlockFrame` |
| `to-regex-range` | npm:to-regex-range | `regex-range` | Zero-allocation numeric range to compact regex pattern compiler and numeric range matcher | `TrrBufWriter`, `bwPush`, `countDigits`, `absI64ToU64`, `trrWriteU64` |
| `topological-sort` | crates.io:topological-sort | `toposort` | Zero-allocation deterministic Kahn topological sort, cycle detection, and parallel DAG le… | `TopoResult`, `empty`, `clampNodes`, `TopoGraph`, `init` |
| `tsconfig-paths` | npm:tsconfig-paths | - | Zero-allocation TypeScript tsconfig.json baseUrl + paths alias wildcard matcher and path… | `PathRule`, `empty`, `PatternMatch`, `none`, `CandidateList` |
| `unflatten` | npm:unflatten | `flat` | Zero-allocation nested JSON flatten & unflatten library (npm flat/unflatten parity) with… | `FlatOptions`, `defaults`, `FlatEntry`, `ufStrEq`, `ufCopyBuf` |
| `unicode-width` | crates.io:unicode-width, npm:eastasianwidth | `char-width`, `east-asian-width`, `fullwidth`, `wcwidth` | Zero-allocation Unicode 15.1 East Asian Width & terminal display column width calculator… | `uwNextCodepoint`, `uwIsZeroWidth`, `uwIsWide`, `uwIsAmbiguous`, `charWidth` |
| `urn-lib` | npm:urn-lib, crates.io:urn | `urn-parser` | Zero-allocation RFC 8141 Uniform Resource Name (URN) parser, equivalence comparator, and… | `Urn`, `invalidUrn`, `urnIsSpace`, `isValidNid`, `parseUrn` |
| `vcard` | crates.io:vcard | `vcards-js`, `vcf` | Zero-allocation RFC 6350 vCard 4.0 (.vcf) contact generator and parser | `isSpaceOrTab`, `VCardData`, `ParsedVCard`, `writeRaw`, `writeEscaped` |
| `version-compare` | crates.io:version-compare | - | - | `VersionCmp`, `VcSeg`, `VcParsed`, `vcIsSep`, `vcTagRank` |
| `vte` | crates.io:vte | - | Zero-allocation ANSI/VT100 terminal escape sequence state machine parser (Paul Williams m… | `VteActionKind`, `VteState`, `VteEvent`, `vtepZeroParams`, `vtepZeroOsc` |
| `winnow` | crates.io:winnow | `winnow-parser` | Zero-allocation byte-level zero-copy parser combinators (winnow / nom parity) with rollba… | `Cursor`, `new`, `remaining`, `isEmpty`, `peek` |
| `yargs-parser` | npm:yargs-parser | - | Zero-allocation CLI argument parser (npm yargs-parser parity) with long/short flags, --no… | `ParsedItem`, `ParsedEntry`, `ypIsNegativeNumber`, `ypFormatInt`, `ypIsFlagToken` |
| `yn` | npm:yn | - | Zero-allocation parser for yes/no boolean strings (y/yes/true/1/on/n/no/false/0/off) with… | `yn`, `ynLenient`, `ynDefault` |

## 6. Compression, Archive & Binary Encoding

> 压缩 / 归档 / 二进制编解码（共 61 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/lz4` | c:lz4 | - | Extremely fast lossless compression (LZ4 & LZ4-HC) native C binding | `LZ4_versionNumber`, `LZ4_compressBound`, `LZ4_compress_default`, `LZ4_compress_fast`, `LZ4_compress_HC` |
| `@cap/snappy` | c++:snappy | - | Google Snappy 1.2.1 fast compression/decompression library (Kafka/Parquet/LevelDB/RocksDB) | `snappy_compress`, `snappy_uncompress`, `snappy_max_compressed_length`, `snappy_uncompressed_length`, `snappy_validate_compressed_buffer` |
| `@cap/utf8proc` | c:utf8proc | - | Clean Unicode 16.0 normalization (NFC/NFD/NFKC/NFKD), case-folding & charwidth library | `utf8proc_version`, `utf8proc_unicode_version`, `utf8proc_charwidth`, `utf8proc_tolower`, `utf8proc_toupper` |
| `@jridgewell/sourcemap-codec` | npm:@jridgewell/sourcemap-codec, crates.io:vlq | `source-map-js`, `vlq` | Zero-heap Source Map v3 Base64 VLQ (Variable-Length Quantity) signed integer sequence enc… | `DecodeResult`, `b64Char`, `b64Val`, `encodeOne`, `decodeOne` |
| `ascii85` | npm:ascii85, crates.io:ascii85 | - | Zero-allocation Adobe Ascii85 (PostScript / PDF base-85 with 'z' zero compression and <~.… | `buildA85DecLut`, `a85IsSpace`, `maxEncodedLen`, `encode`, `decode` |
| `atoi` | crates.io:atoi | `atoi_simd` | Zero-heap overflow-checked integer parsing directly from byte slices (base 10, 16, 2..36)… | `ParseU64Result`, `ParseI64Result`, `digitVal`, `fromRadixU64`, `fromRadix10U64` |
| `base64ct` | crates.io:base64ct, npm:base64-arraybuffer | `base64-ct`, `ct-base64` | Pure CP zero-allocation constant-time (table-free) Base64 encoder and strict canonical de… | `DecodeResult`, `b64ctInRange`, `b64ctEq`, `b64ctEncode6Std`, `b64ctEncode6Url` |
| `bincode` | crates.io:bincode | `bincode-v2` | Zero-allocation bincode v2 compact binary serializer & zero-copy decoder (LE varint, ZigZ… | `OptStrResult`, `zigzagEncode`, `zigzagDecode`, `BincodeEncoder`, `init` |
| `bitflags` | crates.io:bitflags, npm:bitfield | `enumflags2` | Zero-heap 64-bit bitflags set algebra (contains, intersects, insert, remove, toggle, diff… | `Flags64`, `empty`, `fromBits`, `fromBitIndex`, `isEmpty` |
| `bitstream-io` | crates.io:bitstream-io | `bitstream` | Zero-allocation MSB-first & LSB-first BitReader and BitWriter supporting 0..64-bit reads… | `BitReadResult`, `BitReader`, `initMsb`, `initLsb`, `bitPosition` |
| `bitvec` | crates.io:bitvec | - | Zero-heap arbitrary-length bit vector with popcount, find-first-one, bitwise ops and shif… | `bvPopcountU64`, `BitVec512`, `new`, `withLen`, `len` |
| `bl` | npm:bl | - | Zero-heap segmented BufferList for streaming byte reads, big/little-endian integers, inde… | `blReadU16BE`, `blReadU16LE`, `blReadU32BE`, `blReadU32LE`, `BufferList` |
| `bs58` | crates.io:bs58 | - | Zero-allocation Base58 encoder/decoder supporting Bitcoin, Ripple, and Flickr alphabets w… | `Base58Alphabet`, `alphabetChars`, `charIndex`, `isValidBase58`, `encodeBase58With` |
| `bytemuck` | crates.io:bytemuck | - | Zero-heap safe POD byte reinterpretation, LE/BE integer/float byte casting, and alignment… | `CastSliceResult`, `isOk`, `checkCastLayout`, `isAligned`, `fillZeroed` |
| `bytes` | npm:bytes, crates.io:bytes | `bytes-rs`, `bytesize`, `humansize`, `pretty-bytes` | Unified zero-heap byte size parser/formatter (IEC KiB/MiB/GiB & SI KB/MB/GB) and zero-cop… | `bytUnitMultiplier`, `bytU64Len`, `parseBytes`, `parse`, `formatBytes` |
| `bytesize` | crates.io:bytesize | - | - | `bszWriteByte`, `bszUnitMultiplier`, `bszFormatScaled`, `formatSi`, `formatIec` |
| `calver` | npm:calver | `calendar-version` | Zero-allocation Calendar Versioning (CalVer) parser, validator, comparator, bumper, and f… | `CalverFormat`, `Calver`, `invalid`, `cmpIgnoreCase`, `isLeapYear` |
| `camino` | crates.io:camino | `safe-path`, `utf8-path` | Zero-heap strictly validated UTF-8 path engine Utf8PathBuf (crates.io camino equivalent) | `CamSpan`, `CamCompStep`, `camTrimTrailingSlashes`, `camSliceEq`, `camIsDot` |
| `chardet` | npm:chardet | - | Zero-allocation character encoding detector (BOM, UTF-8, UTF-16/32, ASCII, Shift-JIS, GBK… | `DetectedCharset`, `CharsetMatch`, `charsetName`, `chdScoreShiftJis`, `chdScoreGbk` |
| `ciborium-ll` | crates.io:ciborium-ll | - | Zero-heap RFC 8949 low-level streaming CBOR encoder and decoder primitives in pure CP | `CborHeaderKind`, `CborHeader`, `invalid`, `cblMaxI64AsU64`, `cblReadBe16` |
| `crockford-base32` | npm:crockford-base32 | `base32-encode` | Zero-allocation Douglas Crockford Base32 encoder/decoder for 64-bit integers (with option… | `bcBuildDecode32Lut`, `bcBuildDecode37Lut`, `bcEncodeDigit32`, `bcEncodeCheck37`, `bcDecodeDigit32` |
| `data-encoding` | crates.io:data-encoding | `base32`, `crockford-base32` | Zero-allocation strict RFC 4648 Base16/Hex, Base32, and Base64/Base64URL codec with canon… | `DecodeResult`, `success`, `fail`, `dencHexDigit`, `dencHexVal` |
| `enumflags2` | crates.io:enumflags2 | - | Zero-allocation 64-bit type-safe enum bitflags set with valid-mask protection | `ef2Popcount64`, `ef2Ctz64`, `BitFlags64`, `empty`, `all` |
| `flate2` | crates.io:flate2 | - | Zero-heap RFC 1952 Gzip & RFC 1950 Zlib stored-deflate framing codec with strict CRC-32/I… | `GzipHeader`, `fl2EmptyGzipHeader`, `fl2StoredEncodedLen`, `fl2EncodeStoredBlocks`, `fl2DecodeStoredBlocks` |
| `geohash` | crates.io:geohash | `ngeohash` | Zero-allocation Base32 Geohash encoder, bounding-box decoder, and 8-direction neighbor fi… | `GeoPoint`, `GeoBBox`, `invalidBBox`, `base32Index`, `isValid` |
| `google-protobuf` | npm:google-protobuf, crates.io:prost | `prost-types`, `proto-wire`, `protobuf`, `protobuf-wire` | Zero-allocation Protocol Buffers Wire Format encoder/decoder reusing unsigned-varint (ULE… | `FieldTag`, `BytesField`, `Sint64Decode`, `isValidWireType`, `encodeTag` |
| `hi-base32` | npm:hi-base32 | `thirty-two` | Zero-allocation RFC 4648 Section 6/7 standard Base32 (A-Z2-7) and Base32hex (0-9A-V) enco… | `decodeStdChar`, `decodeHexChar`, `encodedLen`, `encodeWithAlphabet`, `decodeWithMode` |
| `huffman-compress` | crates.io:huffman-compress | `huffman` | Zero-allocation RFC 1951 Canonical Huffman prefix encoder & decoder with 256-symbol alpha… | `HuffmanCodec`, `empty`, `fromCodeLengths`, `fromFrequencies`, `codeLength` |
| `iconv-lite` | npm:iconv-lite, npm:whatwg-encoding | - | Zero-allocation character encoding converter supporting UTF-8, ASCII, Latin1, Windows-125… | `Charset`, `IcvUtf8Step`, `icvStrEq`, `parseCharset`, `encodingExists` |
| `ieee754` | npm:ieee754 | - | Zero-allocation IEEE-754 32-bit and 64-bit floating-point binary encoder/decoder (little… | `readF32Le`, `readF32Be`, `writeF32Le`, `writeF32Be`, `readF64Le` |
| `leb128` | crates.io:leb128, npm:leb | `wasm-leb128` | Zero-heap ULEB128 (unsigned) and SLEB128 (signed) variable-length integer encoder/decoder… | `UlebResult`, `SlebResult`, `encodeUnsigned`, `decodeUnsigned`, `encodeSigned` |
| `lz4_flex` | crates.io:lz4_flex | `lz4`, `lz4-block` | Zero-allocation LZ4 Raw Block lossless compressor & decompressor with fixed 4096-entry ha… | `maxCompressedLen`, `hash4`, `match4`, `writeExtLen`, `compressBlock` |
| `ngeohash` | npm:ngeohash | `geohash` | Zero-allocation Geohash Base32 spatial coordinate encoder, decoder, and bounding box libr… | `GeoBounds`, `GeoPoint`, `ghEncodeChar`, `ghDecodeChar`, `isValidGeohash` |
| `normpath` | crates.io:normpath | - | - | `npIsAsciiAlpha`, `npToUpper`, `npIsWinSep`, `npWriteByte`, `npWriteSlice` |
| `numeral` | npm:numeral, npm:filesize | `millify`, `num-format`, `number-to-words`, `pretty-bytes` | Zero-allocation human-readable number formatting (grouped thousands, EN/ZH compact suffix… | `appendByte`, `absU64`, `formatGrouped`, `writeCompactScaled`, `formatCompactEn` |
| `pad` | npm:pad, crates.io:pad | `left-pad`, `pad-left` | Zero-allocation UTF-8 codepoint-aware string padding (padStart, padEnd, padCenter) and re… | `countChars`, `copyBytes`, `fillByte`, `padStart`, `padEnd` |
| `polyline` | crates.io:polyline | `@mapbox/polyline` | Zero-heap Google Encoded Polyline (precision 5/6) GPS coordinate encoder and decoder | `LatLng`, `precisionScale`, `roundToI64`, `encodeSigned`, `decodeSigned` |
| `postcard` | crates.io:postcard | - | Zero-heap compact binary wire protocol codecs (Varint, ZigZag, and COBS framing) | `VarintU64Res`, `VarintI64Res`, `pcrdU64Max`, `encodeVarintU64`, `decodeVarintU64` |
| `pretty-bytes` | npm:pretty-bytes | `filesize` | Pure CP zero-allocation human-readable byte and bit size formatter supporting SI/IEC, bit… | `PrettyBytesOpts`, `defaults`, `pbUnitStr`, `pbAppendStr`, `pbAppendByte` |
| `punycode` | npm:punycode, crates.io:punycode | `idna`, `uts46` | Zero-allocation RFC 3492 Punycode / IDNA (xn--...) encoder and decoder for internationali… | `pcToLower`, `pcIsXnPrefix`, `isAsciiOnly`, `pcAdapt`, `pcEncodeDigit` |
| `rend` | crates.io:rend | - | Zero-allocation endian-aware primitive types (U16/U32/I32/U64/I64 Be/Le) and bounds-check… | `rndPackU16Be`, `rndPackU16Le`, `rndUnpackU16Be`, `rndUnpackU16Le`, `rndPackU32Be` |
| `ringbuf` | crates.io:ringbuf | `arraydeque`, `circular-buffer` | Zero-heap O(1) circular ring buffers (RingBufU8 & RingBufI64) with slice batching and ove… | `RingBufU8`, `new`, `len`, `capacity`, `freeLen` |
| `scroll` | crates.io:scroll | `endian-type` | Zero-allocation endian-aware offset-advancing binary reader/writer cursors (PreadCursor &… | `Endian`, `PreadCursor`, `new`, `remaining`, `readU8` |
| `simdutf8` | crates.io:simdutf8 | - | Zero-heap strict RFC 3629 UTF-8 validator with ASCII fast-path, basic/compat validation… | `Utf8Error`, `Utf8CompatResult`, `sutfIsCont`, `isAscii`, `validateUtf8Compat` |
| `smart-buffer` | npm:smart-buffer | - | Zero-heap cursor-based binary reader/writer buffer with big/little-endian integer and str… | `sbufMin`, `sbufW16BE`, `sbufW16LE`, `sbufW32BE`, `sbufW32LE` |
| `snap` | crates.io:snap | `snappy`, `snappy-block` | Zero-allocation Google Snappy Raw Block lossless compressor & decompressor with varint32… | `maxCompressedLen`, `VarintRes`, `decodeVarint32`, `encodeVarint32`, `uncompressedLen` |
| `tar` | crates.io:tar | - | Zero-heap POSIX USTAR 512-byte tar archive header codec and streaming cursor (crates.io t… | `TarHeader`, `TarEntrySpan`, `tarEmptyHeader`, `tarWriteOctal`, `tarParseOctal` |
| `target-lexicon` | crates.io:target-lexicon | `target-triple` | Zero-heap LLVM/Rust/Zig target triple parser and platform metadata resolver (arch, vendor… | `ArchKind`, `OsKind`, `EnvKind`, `TargetTriple`, `parseArch` |
| `unsigned-varint` | crates.io:unsigned-varint | `integer-encoding`, `leb128`, `varint` | Zero-allocation 3-in-1 variable-length integer codec (ULEB128, SLEB128, Protobuf ZigZag… | `U64Decode`, `fail`, `I64Decode`, `i64ToBits`, `bitsToI64` |
| `utf-8` | crates.io:utf-8, crates.io:encode_unicode | - | Zero-copy incremental streaming UTF-8 decoder and RFC 3629 validator with Unicode Maximal… | `Utf8DecodeStatus`, `Utf8ChunkResult`, `u8dExpectedLen`, `u8dIsValidSecond`, `u8dIsValidCont` |
| `utf16` | npm:utf16, crates.io:widestring | `ucs2` | Zero-heap UTF-8 <-> UTF-16 / UTF-16LE codec with full surrogate pair support, lone-surrog… | `detectBom`, `decodeUtf8Next`, `encodeUtf8Scalar`, `countUtf16Units`, `utf8ToUtf16` |
| `utf16_iter` | crates.io:utf16_iter | `utf16-iter` | Zero-allocation bidirectional UTF-16 code point iterator, Latin-1 to UTF-16 expander, and… | `u16iIsHighSurrogate`, `u16iIsLowSurrogate`, `u16iCombineSurrogates`, `u16iEncodeUtf8`, `Utf16Chars` |
| `utf8parse` | crates.io:utf8parse, crates.io:utf8_iter | - | Zero-allocation RFC 3629 strict UTF-8 validator, WHATWG lossy repair (U+FFFD), ASCII fast… | `Utf8Error`, `Utf8CheckResult`, `StepResult`, `isCont`, `checkSeqAt` |
| `weezl` | crates.io:weezl | `lzw` | Zero-allocation GIF/TIFF/PDF LZW dictionary lossless compressor & decompressor with 9..12… | `hashPair`, `encode`, `decode` |
| `words-count` | crates.io:words-count, npm:word-count | - | Zero-allocation multilingual (Latin + CJK) word/character/line counter and reading-time e… | `TextCounts`, `isCjkCodepoint`, `wcIsLatinWordChar`, `wcNextCodepoint`, `analyze` |
| `z85` | crates.io:z85 | `ascii85`, `base85` | Zero-allocation Base85 multi-standard encoder/decoder supporting ZeroMQ Z85 (RFC 32) and… | `encodeZ85`, `decodeZ85`, `encodeAscii85`, `decodeAscii85` |
| `zbase32` | npm:zbase32, crates.io:zbase32 | - | Zero-allocation Zooko human-oriented z-base-32 encoder, decoder, and validator in pure CP | `decodeChar`, `encodedLen`, `encode`, `decode`, `isValidZBase32` |
| `zerocopy` | crates.io:zerocopy | - | Zero-heap zero-copy prefix/suffix byte slice cursor readers & writers with layout validat… | `ByteCursor`, `new`, `remaining`, `reset`, `seek` |
| `zigzag` | crates.io:zigzag | `integer-encoding` | Zero-allocation 32-bit/64-bit ZigZag bijection and ZigZag-Varint streaming codec (Protobu… | `VarintResult`, `encodeI8`, `decodeU8`, `decodeI8`, `encodeI16` |
| `zip` | crates.io:zip | - | Zero-heap PKZIP Stored archive writer, local header & EOCD parser, and CRC-32 verifier (c… | `ZipLocalHeader`, `ZipEocd`, `zipEmptyLocalHeader`, `zipEmptyEocd`, `zipCopyStr` |
| `zstd` | crates.io:zstd | `zstd-safe`, `zstd-sys` | - | `ZSTD_CCtx`, `ZSTD_DCtx`, `ZSTD_versionNumber`, `ZSTD_versionString`, `ZSTD_compressBound` |

## 7. CLI, Terminal, TUI & Logging

> 命令行 / 终端样式 / TUI / 日志（共 72 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/openblas` | c:OpenBLAS | - | OpenBLAS (v0.3.29) high-performance BLAS matrix computation (SGEMM/DGEMM/SDOT/DDOT) for C… | `cblas_sgemm`, `cblas_dgemm`, `cblas_sdot`, `cblas_ddot`, `openblas_get_config` |
| `@cap/opencv` | c++:opencv | - | OpenCV (v4.10.0) core + imgproc computer vision library for CP via prebuilt dynamic libra… | `cp_cv_version`, `cp_cv_gaussian_blur_u8`, `cp_cv_canny_u8`, `cp_cv_resize_u8`, `version` |
| `@opentelemetry/core` | npm:@opentelemetry/core | `opentelemetry-baggage` | Zero-allocation W3C Baggage (OpenTelemetry) HTTP header parser, percent-codec, and serial… | `BaggageMember`, `isSpace`, `isTchar`, `isValidKey`, `trimSlice` |
| `aho-corasick` | crates.io:aho-corasick | - | Zero-allocation Aho-Corasick multi-pattern O(N + Z) automaton with LCRS trie, BFS failure… | `AcMatch`, `noMatch`, `AhoCorasick`, `init`, `findChild` |
| `ansi-align` | npm:ansi-align | - | Zero-allocation ANSI-aware multiline text alignment (npm ansi-align parity) composing str… | `AlignMode`, `AlignOptions`, `default`, `ansiVisibleWidth`, `ansiMaxLineWidth` |
| `ansi-escapes` | npm:ansi-escapes, npm:sisteransi | `restore-cursor` | Zero-allocation ANSI/VT100 terminal cursor control, line/screen erasing, OSC-8 hyperlinks… | `pushByte`, `pushStr`, `pushUsize`, `cursorTo`, `cursorToXY` |
| `ansi-styles` | npm:ansi-styles | - | ANSI escape codes for styling strings in the terminal (clean-room CP implementation of np… | `StylePair`, `asPushStr`, `asPushU8`, `wrapStyle`, `formatAnsi256` |
| `anstyle` | crates.io:anstyle, crates.io:console | `anes`, `anstyle-style`, `term-style` | - | `Color`, `none`, `ansi`, `ansi256`, `rgb` |
| `archy` | npm:archy | `asciitree`, `ptree`, `treeify` | Zero-allocation Unicode & ASCII dependency/directory tree renderer (archy / treeify / Rus… | `TreeStyle`, `TreeNode`, `TreeBuilder`, `init`, `addChild` |
| `argparse` | npm:argparse | - | Zero-allocation Python-style CLI argument parser supporting short/long flags, counts, bun… | `ArgAction`, `ArgDef`, `ArgSlot`, `argpStrEq`, `argpStripDashes` |
| `badge-maker` | npm:badge-maker | `gh-badges`, `shields-badge` | Zero-heap Shields.io-style SVG status badge generator (flat, flat-square, plastic) with X… | `BadgeStyle`, `BadgeOptions`, `defaultBadge`, `resolveBadgeColor`, `estimateTextWidth` |
| `boxen` | npm:boxen | `box-drawing`, `cli-boxes` | Zero-allocation CLI terminal box renderer with 6 Unicode/ASCII border styles, embedded ti… | `BorderStyle`, `TextAlign`, `BoxOptions`, `defaults`, `BorderChars` |
| `boyer-moore-magiclen` | crates.io:boyer-moore-magiclen | `bmh`, `boyer-moore` | Zero-heap Boyer-Moore-Horspool sublinear substring search with reusable 256-byte bad-char… | `BmhPattern`, `compilePattern`, `findWithCompiled`, `findFirst`, `findLast` |
| `bvh` | crates.io:bvh | `aabb`, `parry` | Zero-allocation static 3D AABB Bounding Volume Hierarchy (BVH) with overlap queries and s… | `minF64`, `maxF64`, `Aabb`, `merge`, `overlaps` |
| `cargo-platform` | crates.io:cargo-platform | `cfg-expr` | Zero-allocation LLVM/Rust target triple parser and Cargo cfg(...) expression evaluator | `TargetTriple`, `TargetEnv`, `CfgEvalResult`, `invalidTriple`, `parseTargetTriple` |
| `chalk` | npm:chalk | `ansi-colors`, `colorette`, `kleur`, `picocolors` | Zero-allocation terminal string styling library (npm chalk v5 parity) with automatic colo… | `chkCopyPlain`, `chkWrapOpenClose`, `chkApplyPair`, `Chalk`, `new` |
| `cli-spinners` | npm:cli-spinners | `indicatif`, `log-symbols`, `ora` | Zero-allocation terminal spinner frame presets and Unicode/ASCII status symbols (cli-spin… | `SpinnerKind`, `SymbolKind`, `intervalMs`, `frameCount`, `frameAt` |
| `cli-table3` | npm:cli-table3 | `comfy-table`, `prettytable`, `table`, `tabled` | Zero-dependency CLI table renderer with 5 border styles (Unicode/Rounded/Ascii/Markdown/C… | `BorderStyle`, `Align`, `BorderChars`, `getBorderChars`, `DecodedChar` |
| `cli-truncate` | npm:cli-truncate, crates.io:unicode-truncate | `slice-ansi` | Zero-allocation ANSI-aware CLI string truncator (end/start/middle, CJK double-width, spac… | `TruncatePosition`, `TruncateOptions`, `defaults`, `ctWriteBytes`, `ctSkipAnsi` |
| `cli-width` | npm:cli-width, crates.io:terminal_size | - | Zero-allocation terminal column width resolver with TTY, COLUMNS env, default, and min/ma… | `CliWidthOptions`, `TtyStreamInfo`, `CliWidthConfig`, `defaultCliWidth`, `clampCliWidth` |
| `cliui` | npm:cliui | - | Zero-allocation multi-column CLI layout engine with ANSI-aware wrapping, alignment, and p… | `Align`, `alignToU8`, `Column`, `plain`, `sized` |
| `color-convert` | npm:color-convert | `culori`, `palette` | Zero-allocation color space conversions (RGB, HSV, HWB, HSL, CMYK, ANSI256, ANSI16, Hex… | `Rgb`, `Hsv`, `Hwb`, `Hsl`, `Cmyk` |
| `color-parse` | npm:color-parse, crates.io:csscolorparser | `color-convert` | Zero-allocation CSS Color Level 4 functional color parser (rgb/rgba/hsl/hsla with comma a… | `CssRgba`, `CssHsla`, `ccAbsF64`, `ccClampF64`, `ccClampU8` |
| `color_quant` | crates.io:color_quant | `color-quant` | Zero-allocation pure CP 256-color palette quantizer and nearest-color mapper (image-rs co… | `Rgb8`, `ColorPalette`, `nearestIndex`, `clqtEmptyPalette`, `clqtBucketIndex` |
| `colorette` | npm:colorette | - | Zero-heap pure CP terminal ANSI color formatter with nested close-code recovery (clean-ro… | `clrFormatPair`, `isColorSupported`, `ColoretteOptions`, `enabled`, `disabled` |
| `d3-interpolate` | npm:d3-interpolate | - | Zero-allocation numeric, integer, RGB/HSL color, gamma-corrected, and uniform B-spline in… | `RgbColor`, `HslColor`, `d3iClampU8`, `d3iClamp01`, `interpolateNumber` |
| `debug` | npm:debug | `debug-js` | Zero-allocation namespace debug log filter, glob exclusion engine, deterministic ANSI col… | `isSep`, `globMatch`, `appendByte`, `appendStr`, `appendU64` |
| `debugid` | crates.io:debugid | - | Zero-heap Sentry/Breakpad/PDB DebugId (128-bit UUID + appendix age) parser and formatter | `DebugId`, `isNil`, `parseDebugId`, `formatBreakpad`, `formatCanonical` |
| `diff` | npm:diff, npm:fast-diff | `diffy`, `jsdiff`, `similar` | Zero-allocation Myers O(ND) line & character diff engine with FNV-1a hash pre-filtering… | `DiffOp`, `DiffEdit`, `DiffStats`, `similarity`, `LineDiffResult` |
| `dlv-list` | crates.io:dlv-list | - | Zero-heap Vec-backed doubly linked list with stable u32 handles and O(1) slot reuse | `dlvlZeroI64`, `dlvlNoneU32`, `dlvlFalseBool`, `dlvlAllocSlot`, `DlvListI64` |
| `enquirer` | npm:enquirer | - | Zero-heap pure CP interactive CLI prompt state machines for Confirm, Select, and MultiSel… | `ConfirmPrompt`, `new`, `parseAnswer`, `render`, `SelectChoice` |
| `esutils` | npm:esutils | - | Zero-allocation ECMAScript keyword, reserved word, identifier, whitespace, and line termi… | `isDecimalDigit`, `isHexDigit`, `isOctalDigit`, `isWhiteSpace`, `isLineTerminator` |
| `execa` | npm:execa | - | Zero-heap subprocess command builder, POSIX/Windows argument escaper, preferLocal PATH re… | `ExecaOptions`, `defaults`, `ExecaResult`, `success`, `failure` |
| `figures` | npm:figures | - | Zero-allocation Unicode terminal symbols with automatic ASCII/Windows fallbacks composing… | `FigureKind`, `figStartsAt`, `figWriteStr`, `figureFor`, `figureForEnv` |
| `fixed` | crates.io:fixed | `fixed-point` | Zero-allocation signed 64-bit Q32.32 deterministic fixed-point arithmetic engine with ove… | `absU64`, `divShift32U64`, `Fixed32`, `fromInt`, `fromRaw` |
| `getopts` | crates.io:getopts | - | Zero-allocation POSIX/GNU command-line option parser (short flags, clustered flags, --opt… | `HasArg`, `Occur`, `OptDef`, `empty`, `OptVal` |
| `hashbrown` | crates.io:hashbrown | `swisstable` | Zero-heap SwissTable-style control-byte hash map and hash set (clean-room CP implementati… | `HbGetResult`, `HbInsertResult`, `hbHashU64`, `hbH2`, `HashMapU64` |
| `humansize` | crates.io:humansize | - | Zero-heap human-readable byte size formatter (Decimal, Binary, Windows) in pure CP (model… | `BaseUnit`, `FormatSizeOptions`, `hszWriteSlice`, `hszWriteU64`, `hszWriteFixedFrac` |
| `hyperloglog` | crates.io:hyperloglog | `hll`, `hyperloglogplus` | Zero-allocation 256-byte HyperLogLog cardinality estimator with LinearCounting small-rang… | `hashBytes64`, `hashU64`, `clz56`, `HyperLogLog256`, `init` |
| `indicatif` | crates.io:indicatif | - | - | `ProgressState`, `indWriteByte`, `indWriteStr`, `indWriteU64`, `percent` |
| `jest-diff` | npm:jest-diff | - | Zero-heap pure CP Jest-style unified diff engine with ANSI coloring (clean-room MIT imple… | `JdfLine`, `jdfSplitLines`, `jdfWriteBytes`, `jdfWriteStr`, `jdfWriteByte` |
| `kleur` | npm:kleur | - | Zero-allocation composable chainable ANSI terminal style builder with nested close/reset… | `KleurChain`, `new`, `on`, `off`, `depthCount` |
| `listr2` | npm:listr2 | - | Zero-heap CLI task list state machine with pending/running/completed/skipped/failed lifec… | `ListrOptions`, `defaults`, `TaskNode`, `lstrPush`, `ListrRunner` |
| `litemap` | crates.io:litemap | `flat-map` | Zero-allocation compact sorted flat-array map with O(log N) binary search and determinist… | `SearchResult`, `StrEntry`, `StrInsertResult`, `U64Entry`, `U64InsertResult` |
| `logfmt` | npm:logfmt | - | Zero-allocation logfmt structured key=value log parser and writer (Heroku/Grafana Loki/Ku… | `LogfmtField`, `LogfmtRecord`, `parse`, `len`, `has` |
| `ms` | npm:ms | `humantime`, `pretty-ms` | Zero-heap millisecond conversion utility (clean-room CP implementation of npm ms) | `MsParseResult`, `msUnitMultiplier`, `parseMs`, `msRoundDiv`, `msFormatUnit` |
| `nopt` | npm:nopt | `arg`, `jackspeak` | Zero-allocation CLI option parser with shorthands, --no-flag negation, and -- terminator… | `NoptFlag`, `NoptShorthand`, `nptStrEq`, `nptHasPrefix`, `nptIndexOfByte` |
| `npm-package-arg` | npm:npm-package-arg | - | Zero-heap npm package name validator and package specifier (@scope/name@version) parser a… | `PackageSpec`, `isValidSegment`, `isValidPackageName`, `parsePackageSpec`, `appendSlice` |
| `opentelemetry` | crates.io:opentelemetry | `@opentelemetry/core`, `traceparent`, `tracestate` | Zero-heap W3C Trace Context (traceparent & tracestate) distributed tracing header parser… | `TraceParent`, `isSampled`, `format`, `parseHexByteLower`, `invalidTraceParent` |
| `ora` | npm:ora | - | Zero-heap CLI terminal spinner animation and status line renderer (clean-room port of ora… | `oraWriteSlice`, `oraFrameCount`, `oraFrameAt`, `oraRenderStatus`, `Spinner` |
| `palette` | crates.io:palette, npm:tinycolor2 | `colors-transform`, `hsl-to-rgb` | Zero-allocation RGB / HSL / HSV / CMYK color space conversions, hue rotation, lighten/dar… | `Rgb`, `Hsl`, `Hsv`, `Cmyk`, `chAbs` |
| `pathdiff` | crates.io:pathdiff | - | Zero-heap relative path difference calculator computing path relative to a base directory… | `PATHDIFF_MAX_SEGS`, `hasSameRoot`, `normalizePath`, `diffPaths`, `diffUtf8Paths` |
| `picocolors` | npm:picocolors, npm:tinyrainbow | - | Zero-allocation ultra-fast terminal ANSI color & style formatter with nested close-code r… | `picoMatchAt`, `picoFormatPair`, `detectColorSupport`, `ColorConfig`, `enabled` |
| `pid` | crates.io:pid | `pid-controller` | Zero-allocation industrial PID feedback controller with term limits, anti-windup, and der… | `PidOutput`, `clampRange`, `clampSymmetric`, `PidController`, `init` |
| `pino` | npm:pino | `morgan`, `winston` | Zero-heap structured NDJSON logger with numeric levels (10..60), safe JSON escaping, and… | `PinoField`, `pinoPush`, `pinoPushJsonStr`, `pinoPushU64`, `pinoPushI64` |
| `pluralize` | npm:pluralize | `cruet`, `inflection`, `pluralizer` | Zero-allocation English pluralization, singularization, irregular/uncountable dictionary… | `isVowelLower`, `detectCaseStyle`, `copySlice`, `writeWithCase`, `writeStemAndSuffix` |
| `pretty-format` | npm:pretty-format | - | Zero-heap pure CP structured value pretty-printer with indentation, compact mode, and max… | `pfmtWriteByte`, `pfmtWriteSpaces`, `pfmtWriteF64`, `pfmtWriteStringLiteral`, `PrettyOptions` |
| `pretty-ms` | npm:pretty-ms | `humanize-duration` | Zero-allocation millisecond decomposer and human-readable duration formatter composing pa… | `PrettyMsOptions`, `defaults`, `prettyAbsI64`, `pushByte`, `pushStr` |
| `progress` | npm:progress | - | Zero-heap terminal progress bar renderer supporting :bar, :percent, :current, :total, :et… | `ProgressBar`, `ratio`, `percent`, `isComplete`, `tick` |
| `quoted-printable` | npm:quoted-printable, crates.io:quoted_printable | `libqp` | Zero-allocation RFC 2045 Section 6.7 MIME Quoted-Printable encoder and decoder with 76-co… | `isDirectPrintable`, `encode`, `decode` |
| `radsort` | crates.io:radsort | `radix-sort`, `voracious_radix_sort` | Zero-allocation O(N) 8-bit LSD radix sort for u32, i32, u64, i64, and IEEE-754 f64 with p… | `i32ToSortable`, `i64ToSortable`, `f64ToSortable`, `sortU32`, `sortI32` |
| `rangemap` | crates.io:rangemap | `merge-ranges`, `range-set` | Zero-allocation sorted disjoint half-open interval set [start, end) with automatic coales… | `Range`, `RangeSet`, `init`, `len`, `isEmpty` |
| `slice-ansi` | npm:slice-ansi | `cli-truncate` | Zero-allocation ANSI-preserving terminal column slicer and truncator with CJK double-widt… | `SaUtf8Char`, `SaStyleState`, `empty`, `reset`, `hasAttr` |
| `sparkly` | npm:sparkly | `asciichart`, `sparklines` | Zero-heap Unicode sparkline (▁▂▃▄▅▆▇█), horizontal bar chart, and summary statistics rend… | `SeriesStats`, `SparkOptions`, `SparkResult`, `asSlice`, `defaultOptions` |
| `sqids` | npm:sqids | `harsh`, `hashids`, `sqids-rs` | Zero-allocation YouTube-style reversible short ID generator (Sqids specification) with de… | `SqidsError`, `SqidsOptions`, `hasDigit`, `isBlockedId`, `shuffleAlphabet` |
| `string-width` | npm:string-width | `unicode-width` | Zero-allocation visual terminal column width calculator (npm string-width v7 parity) comp… | `StringWidthOptions`, `defaults`, `SwDecoded`, `swDecodeUtf8`, `swIsRegionalIndicator` |
| `syslog` | crates.io:syslog | `glossy`, `rfc5424` | Zero-heap RFC 5424 Syslog message parser and formatter with PRI facility/severity codec… | `SyslogMessage`, `encodePri`, `decodeFacility`, `decodeSeverity`, `TokenSpan` |
| `termtree` | crates.io:termtree | - | Zero-allocation CLI tree structure renderer with Unicode/ASCII glyph palettes and fixed-c… | `GlyphPalette`, `unicode`, `ascii`, `TermTreeNode`, `ttrAppendBytes` |
| `which` | npm:which | `which-rs` | Zero-heap PATH executable candidate resolver for POSIX and Windows (clean-room CP impleme… | `whEqIgnoreCase`, `isExplicitPath`, `countPathDirs`, `pathDirAt`, `hasPathExt` |
| `wrap-ansi` | npm:wrap-ansi | - | Zero-allocation ANSI-preserving word/hard wrapper and visible-column slicer with CJK doub… | `Utf8Step`, `decodeUtf8At`, `codepointWidth`, `scanAnsiCsi`, `isResetSgr` |
| `y18n` | npm:y18n | - | Zero-allocation internationalization (i18n) catalog and printf-style formatter (y18n pari… | `Y18nEntry`, `y18WriteByte`, `formatPrintf`, `Y18nCatalog`, `new` |
| `yargs` | npm:yargs | - | Zero-allocation CLI application framework (npm yargs v17 parity) composing yargs-parser… | `ygStrEq`, `ygAppendBytes`, `ygAppendByte`, `ygCopyBuf`, `ygInsertEntry` |

## 8. Date, Time & Scheduling

> 日期时间 / 时区 / 定时与 Cron 调度（共 27 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/speexdsp` | c:speexdsp | - | Xiph SpeexDSP 1.2.1 real-time acoustic echo cancellation (AEC), noise suppression, AGC, a… | `speex_echo_state_init`, `speex_echo_state_destroy`, `speex_echo_cancellation`, `speex_echo_state_reset`, `speex_echo_ctl` |
| `@cap/treesitter` | c:tree-sitter | - | Tree-sitter incremental parsing library (v0.25.10) native C runtime | `TSNode`, `ts_parser_new`, `ts_parser_delete`, `ts_parser_set_language`, `ts_parser_parse_string` |
| `clean-stack` | npm:clean-stack | - | Zero-allocation stack trace cleaner removing internal runtime frames and normalizing base… | `CleanStackOptions`, `defaults`, `csContains`, `csStartsWith`, `csAppend` |
| `constant_time_eq` | crates.io:constant_time_eq, crates.io:ctutils | `ct-eq` | Zero-allocation constant-time cryptographic comparison, branchless selection/swap, and se… | `Choice`, `fromU8`, `fromBool`, `toBool`, `ctNot` |
| `count-min-sketch` | crates.io:count-min-sketch | `cms` | Zero-allocation Count-Min Sketch streaming frequency estimator and heavy-hitter detector… | `makeU64`, `addWrap64`, `mulWrap64`, `splitMix64`, `rowSeed` |
| `d3-time` | npm:d3-time | - | Zero-allocation UTC calendar time interval arithmetic (second, minute, hour, day, week, m… | `D3TmYmd`, `d3tmIsLeapYear`, `d3tmDaysInMonth`, `d3tmCivilFromDays`, `d3tmDaysFromCivil` |
| `d3-time-format` | npm:d3-time-format | - | Zero-heap UTC strftime/strptime date formatter and parser for CP (clean-room ISC implemen… | `D3tfDateTime`, `d3tfIsLeapYear`, `d3tfDaysInMonth`, `d3tfDayOfYear`, `d3tfFromUnixMs` |
| `find-up` | npm:find-up | - | Zero-heap upward ancestor directory file/directory search walker with stopAt boundary and… | `fupStrEq`, `fupTrimTrailingSlash`, `fupPush`, `joinDirAndName`, `FindUpOptions` |
| `humantime` | crates.io:humantime | `humantime-serde` | Zero-heap human-readable duration parser/formatter and RFC 3339 timestamp codec (clean-ro… | `DurationParseResult`, `htIsSpace`, `htIsDigit`, `htIsAlpha`, `htEq` |
| `iban_validate` | crates.io:iban_validate | `iban`, `ibantools` | Zero-heap ISO 13616 IBAN validator, ISO 7064 Mod-97-10 checksum engine, check-digit gener… | `countryLength`, `electronicFormat`, `friendlyFormat`, `mod97`, `isValid` |
| `iso8601` | crates.io:iso8601 | - | Zero-heap ISO-8601 calendar/week/ordinal date, time, timezone offset, datetime, and durat… | `IsoDate`, `IsoTime`, `IsoDateTime`, `IsoDuration`, `isoIsDigit` |
| `iso8601-duration` | npm:iso8601-duration | - | Zero-allocation ISO 8601 duration parser, canonical formatter, and millisecond converter… | `IsoDuration`, `invalidDuration`, `parseIsoDuration`, `pushByte`, `pushU32` |
| `locate-path` | npm:locate-path | - | Zero-allocation path locator over candidate lists with entry-type, symlink, and ordering… | `LocateOptions`, `defaults`, `FsEntry`, `lcpStrEq`, `lcpTrimTrailingSlash` |
| `lodash.debounce` | npm:lodash.debounce | `debounce`, `lodash.throttle`, `throttle` | Zero-allocation deterministic clock-driven Debouncer and Throttler state machines with le… | `elapsedSince`, `Debouncer`, `init`, `trigger`, `poll` |
| `onetime` | npm:onetime | `once` | Ensure an initialization or action runs only once with call-count tracking (clean-room CP… | `OnceCallResult`, `OnceGuard`, `new`, `newStrict`, `isCalled` |
| `p-timeout` | npm:p-timeout | - | Zero-allocation deadline tracker and timeout state machine guard (npm p-timeout v6 equiva… | `ptoMaxU64`, `ptoSaturatingAdd`, `TimeoutOptions`, `withMs`, `TimeoutGuard` |
| `parse-ms` | npm:parse-ms | `to-milliseconds` | - | `MS_PER_SECOND`, `MS_PER_MINUTE`, `MS_PER_HOUR`, `MS_PER_DAY`, `ParsedMs` |
| `parse_duration` | crates.io:parse_duration | `duration-str` | Zero-heap human-readable duration parser and formatter supporting compound expressions, f… | `pdurCheckedAddU64`, `pdurCheckedMulU64`, `pdurMatchUnit`, `pdurAppendPart`, `ParsedDuration` |
| `postgres-date` | npm:postgres-date | - | Zero-allocation PostgreSQL TIMESTAMP / TIMESTAMPTZ / DATE / infinity parser with microsec… | `PgDateKind`, `PgDateTime`, `isValid`, `pgdParseDigits`, `pgdIsLeap` |
| `postgres-interval` | npm:postgres-interval | - | Zero-allocation PostgreSQL INTERVAL parser and ISO-8601 / PostgreSQL bidirectional format… | `PgInterval`, `PgivWriter`, `writeByte`, `putStr`, `putU64` |
| `rfc3339` | crates.io:rfc3339 | `humantime-rfc3339` | Zero-heap strict RFC 3339 timestamp parser, Unix epoch converter, and UTC formatter (reus… | `Rfc3339Timestamp`, `rfcIsDigit`, `daysFromCivil`, `civilFromDays`, `isValidRfc3339` |
| `rrule` | npm:rrule | `iso8601-duration`, `rrule-rs` | Zero-allocation RFC 5545 iCalendar RRULE parser, validator & formatter (npm rrule v2 pari… | `RRule`, `rrlInvalid`, `rrlParsePosU32`, `rrlParseFreq`, `rrlParseDayCode` |
| `strftime` | npm:strftime | `dateformat` | Zero-heap POSIX strftime & ISO-8601 date/time formatter for Unix timestamps and broken-do… | `DateTime`, `isLeapYear`, `daysInMonth`, `dayOfYear`, `fromUnixSeconds` |
| `tzfile` | crates.io:tzfile | `iana-time-zone` | Zero-heap RFC 8536 TZif binary header parser, POSIX TZ string parser, and UTC offset tran… | `TzifHeader`, `PosixTz`, `TzTransition`, `tzReadU32Be`, `isTzifMagic` |
| `validate-npm-package-license` | npm:validate-npm-package-license | - | Zero-allocation npm package license field validator supporting SPDX, UNLICENSED, SEE LICE… | `LicenseValidation`, `vnlContainsWhitespace`, `vnlIsLegacyLicense`, `validateLicense`, `isValidNewLicense` |
| `validate-npm-package-name` | npm:validate-npm-package-name | - | Zero-heap npm/cap package name validator with scoped @org/pkg rules, reserved names, and… | `PackageNameValidation`, `vnpStrEq`, `vnpEqIgnoreCase`, `vnpIsUrlSafeChar`, `vnpIsSpecialWarnChar` |
| `web-streams` | crates.io:moli-streams | `@cap/web-streams`, `web-streams-polyfill` | WHATWG Streams Standard implementation in pure CP (ReadableStream, WritableStream, Transf… | - |

## 9. Async, Concurrency & Data Structures

> 异步调度 / 并发原语 / 缓存与数据结构（共 95 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `abbrev` | npm:abbrev | - | Zero-heap unique unambiguous prefix abbreviation generator and resolver for CP (clean-roo… | `AbbrevEntry`, `abvStrEq`, `abvStrLt`, `abvHasPrefix`, `abvLcp` |
| `arrayvec` | crates.io:arrayvec | `smallvec`, `tinyvec` | Zero-allocation stack-backed fixed-capacity containers: ArrayString64, ArrayString256, Ar… | `ArrayString64`, `init`, `fromStr`, `len`, `capacity` |
| `ascii` | crates.io:ascii, npm:lowercase-keys | - | Zero-heap ASCII validation, case conversion, case-insensitive comparison, and byte classi… | `isAsciiAlpha`, `isAsciiDigit`, `isAsciiAlphanumeric`, `isAsciiHexDigit`, `isAsciiOctDigit` |
| `async-retry` | npm:async-retry | - | Zero-allocation industrial retry & backoff engine (Fixed/Linear/Exponential/Fibonacci + A… | `BackoffStrategy`, `JitterMode`, `FailureKind`, `StopReason`, `RetryPolicy` |
| `b-spline` | npm:b-spline, crates.io:bspline | `catmull-rom`, `splines` | - | `BSPLINE_MAX_DEGREE`, `BSPLINE_MAX_KNOTS`, `Pt2`, `Pt3`, `hermite1D` |
| `backoff` | crates.io:backoff | `backo2`, `exponential-backoff` | Zero-allocation deterministic retry backoff engine with Exponential, Linear, and AWS Full… | `JitterKind`, `BackoffPolicy`, `defaultPolicy`, `makeU64`, `addWrap64` |
| `base36` | npm:base36, crates.io:radix_fmt | - | Zero-heap Base36 and arbitrary radix 2..36 unsigned 64-bit integer encoder, overflow-safe… | `ParseU64Result`, `digitChar`, `digitVal`, `encodeRadix`, `decodeRadix` |
| `base62` | crates.io:base62 | `radix62` | Zero-heap URL-safe Base62 (0-9A-Za-z) u64 and arbitrary byte-slice encoder/decoder in pur… | `DecodeU64Result`, `charToVal`, `isValidBase62`, `encodeU64`, `encodeU64Padded` |
| `bumpalo` | crates.io:bumpalo | `typed-arena` | Zero-allocation alignment-aware bump arena allocator (BumpArena, BumpSlice) with checkpoi… | `bmpIsValidAlign`, `bmpAlignUp`, `bmpHandleValid`, `BumpSlice`, `empty` |
| `bytecount` | crates.io:bytecount | - | Zero-heap fast byte frequency counting, SWAR 4-byte parallel counter, and UTF-8 char/line… | `bcSumVec`, `count`, `countFast`, `numChars`, `countLines` |
| `cesu8` | crates.io:cesu8 | - | Zero-heap CESU-8 and Java Modified UTF-8 (MUTF-8) to/from standard UTF-8 transcoder | `toCesu8`, `fromCesu8`, `isValidCesu8AsciiOrBmp` |
| `class-variance-authority` | npm:class-variance-authority | - | Zero-heap CSS variant class composer for CP (clean-room Apache-2.0 implementation of npm… | `VariantRule`, `VariantSelection`, `CompoundRule`, `pair`, `triple` |
| `clsx` | npm:clsx | `classnames` | Zero-heap conditional CSS class name builder with whitespace normalization, deduplication… | `CondClass`, `ClassBuilder`, `init`, `reset`, `has` |
| `cobs` | crates.io:cobs | `corncobs` | Zero-allocation Consistent Overhead Byte Stuffing (COBS), custom-sentinel COBS/XOR, frame… | `max_encoded_len`, `encode`, `decode`, `encode_with_sentinel`, `decode_with_sentinel` |
| `commondir` | npm:commondir | - | Zero-heap computation of the deepest common parent directory across a list of file paths | `COMMONDIR_MAX_PATH`, `normalizePosixPath`, `resolvePosixPath`, `commonDirTwo`, `commonDir` |
| `crossbeam-queue` | crates.io:crossbeam-queue, npm:denque | `array-queue`, `concurrent-queue`, `ringbufferjs` | - | `RingQueueU64`, `new`, `len`, `isEmpty`, `isFull` |
| `cuckoofilter` | crates.io:cuckoofilter | `cuckoo-filter` | Zero-allocation CoNEXT'14 Cuckoo Filter (256x4 16-bit fingerprint slots) with O(1) insert… | `mulWrap64`, `avalanche64`, `hashBytes`, `fingerprintFromHash`, `altBucket` |
| `damerau-levenshtein` | npm:damerau-levenshtein | - | Zero-heap Damerau-Levenshtein (Optimal String Alignment) edit distance and similarity rat… | `DL_MAX_OSA_LEN`, `DL_MAX_TRUE_LEN`, `DamLevResult`, `damerauLevenshteinStepsBytes`, `damerauLevenshteinSteps` |
| `dedent` | npm:dedent | `outdent` | Zero-heap common leading indentation detector and dedent engine for multiline strings | `isHorizSpace`, `minIndent`, `stripIndent`, `indentLines` |
| `depd` | npm:depd | `deprecate` | Zero-heap deprecation notice formatter and deduplicated warning tracker matching npm depd… | `MAX_SEEN_HASHES`, `DepdOptions`, `defaults`, `depdHashKey`, `copySlice` |
| `disjoint-sets` | crates.io:disjoint-sets | `dsu`, `union-find` | Zero-heap Disjoint Set Union (Union-Find) with path halving and union by size/rank for pu… | `DisjointSet`, `init`, `len`, `componentCount`, `find` |
| `dom-accessibility-api` | npm:dom-accessibility-api | `dom-accessibility-name` | Zero-heap W3C Accessible Name and Description computation (AccName) in pure CP | `A11yNodeInput`, `A11yNodeEx`, `ComputeNameOptions`, `NameResult`, `defaultComputeOptions` |
| `dunce` | crates.io:dunce | `unc-simplify` | - | `MAX_LEGACY_PATH`, `isIllegalWinChar`, `isWindowsReservedName`, `isSafeLegacyComponent`, `hasWindowsVerbatimPrefix` |
| `ee-first` | npm:ee-first | - | Zero-heap pure CP multi-emitter first-event race listener with automatic cleanup (clean-r… | `eefStrEq`, `EventWatch`, `FirstResult`, `empty`, `FirstRace` |
| `escalade` | npm:escalade | `find-up`, `pkg-dir` | Zero-heap ancestor directory path walker (clean-room CP implementation of npm escalade) | `AncestorWalker`, `new`, `isDone`, `next`, `remainingDepth` |
| `fenwick` | crates.io:fenwick | `binary-indexed-tree` | Zero-allocation Binary Indexed Tree (Fenwick Tree) with O(log N) prefix/range sums and bi… | `lowbit`, `FenwickTree`, `init`, `fromSlice`, `len` |
| `fft.js` | npm:fft.js, crates.io:microfft | `fft`, `fft-js` | Zero-allocation in-place iterative Cooley-Tukey Radix-2 FFT, IFFT, and magnitude spectrum | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `fixedbitset` | crates.io:fixedbitset | `bit-set`, `bit-vec` | Zero-allocation fixed-size bitsets BitSet256/BitSet1024 with SWAR popcount, fast scanning… | `allOnes64`, `bitMask64`, `popcount64`, `ctz64`, `BitSet256` |
| `fraction.js` | npm:fraction.js, crates.io:fraction | `ratio`, `rational` | - | `Rational`, `absToU64`, `divTrunc64`, `gcd64`, `zero` |
| `glam` | crates.io:glam | `cgmath`, `nalgebra` | Zero-heap 3D math library with Vec3, unit Quat, and column-major Mat4 (Rust glam parity… | `absF64`, `sqrtF64`, `sinF64`, `cosF64`, `Vec3` |
| `id-arena` | crates.io:id-arena | - | Zero-allocation typed handle arena allocator with arena_id cross-arena misuse protection… | `ArenaId`, `idaIsValid`, `IdArenaI64`, `new`, `alloc` |
| `indent-string` | npm:indent-string | `indent` | Zero-heap multi-line string indenter matching npm indent-string (180M+/wk) in pure CP | `writeRepeat`, `isLineBlank`, `indentStringWith`, `indentString` |
| `indexmap` | crates.io:indexmap | `linked-hash-map` | Pure CP zero-allocation insertion-order-preserving hash map (Rust indexmap v2 parity, reu… | `imHashU64`, `imHashStr`, `IndexMapEntry`, `InsertResult`, `GetValResult` |
| `itertools` | crates.io:itertools | `lodash` | Pure CP zero-allocation iterator combinators and sequence algorithms (Rust itertools pari… | `MinMaxResult`, `PartitionResult`, `CartesianPair`, `itCopyBytes`, `minmax` |
| `itoa` | crates.io:itoa | `ryu` | Fast zero-heap two-digits-per-step integer-to-ASCII formatter (clean-room CP implementati… | `formatU64`, `formatI64`, `formatU32`, `formatI32`, `formatUsize` |
| `kalmanjs` | npm:kalmanjs | `kalman-filter` | Zero-allocation 1D scalar Kalman filter for sensor denoising, smoothing, and linear state… | `Kalman1D`, `new`, `withModel`, `filter`, `filterOnly` |
| `kiddo` | crates.io:kiddo | `kd-tree`, `kdtree` | Zero-allocation static 2D KD-Tree spatial index with exact nearest-neighbor and radius ra… | `KdPoint2D`, `NearestResult`, `KdNode`, `BuildTask`, `SearchFrame` |
| `lru-slab` | crates.io:lru-slab | `slab-lru` | Zero-heap pre-allocated O(1) intrusive LRU slab cache matching crates.io #415 lru-slab (3… | `GetResult`, `EvictResult`, `SlabEntry`, `LruSlab`, `new` |
| `make-dir` | npm:make-dir | - | Zero-heap recursive directory creation planner with invalid-char validation, prefix chain… | `MakeDirOptions`, `defaults`, `isValidDirPath`, `mkdStrEq`, `mkdExists` |
| `mitt` | npm:mitt | - | Zero-allocation tiny functional event emitter with wildcard '*' support in pure CP (npm m… | `MittListener`, `empty`, `MittDispatch`, `mitStrEq`, `mitIsWildcard` |
| `mysql2` | npm:mysql2, crates.io:mysql | `mysql`, `mysql_async` | Zero-heap MySQL / MariaDB / TiDB connection string parser (mysql:// URI & Go-style user:p… | `MysqlConfig`, `eqBytes`, `startsWith`, `parsePort`, `indexOf` |
| `natord` | crates.io:natord | `alphanumeric-sort` | Zero-heap arbitrary-precision human natural sort comparator, case-insensitive comparator… | `compareImpl`, `compareNatural`, `compareNaturalIgnoreCase`, `isSortedNatural`, `sortNatural` |
| `netstring` | crates.io:netstring | `scgi-netstring` | Zero-heap D. J. Bernstein Netstring (len:payload,) framing encoder and streaming decoder… | `NetstringFrame`, `isOk`, `isIncomplete`, `isInvalid`, `payload` |
| `node-pid-controller` | npm:node-pid-controller, crates.io:pid_control | `pid`, `pid-controller` | Zero-heap industrial PID controller with anti-windup clamping and derivative filtering in… | `PidConfig`, `PidTerms`, `PidController`, `setTunings`, `setDt` |
| `noise` | crates.io:noise | `perlin`, `simplex-noise` | Zero-heap 2D/3D Improved Perlin Noise, Value Noise, and Fractal Brownian Motion (fBm) in… | `floorInt`, `fade`, `lerp`, `grad2`, `grad3` |
| `npm-run-path` | npm:npm-run-path | - | Zero-heap PATH builder that prepends ancestor node_modules/.bin (and cap_modules/.bin) di… | `RunPathOptions`, `defaults`, `forCap`, `nrpPushBytes`, `nrpPushChar` |
| `num-iter` | crates.io:num-iter | - | Zero-heap stepped numeric range iterators for signed and unsigned 64-bit integers with ov… | `nitrAbsI64`, `nitrCheckedAddI64`, `nitrDiffU64`, `nitrAdvanceSigned`, `RangeStep` |
| `number_prefix` | crates.io:number_prefix | `number-prefix` | Zero-heap SI decimal (k/M/G/T/P/E) and IEC binary (Ki/Mi/Gi/Ti/Pi/Ei) numeric prefix form… | `PrefixKind`, `PrefixedNumber`, `decimalPrefix`, `binaryPrefix`, `npfWriteStr` |
| `optionator` | npm:optionator | - | Zero-heap CLI option specification and auto-aligned --help documentation generator in pur… | `OptionSpec`, `optnLeftColLen`, `formatOptionRow`, `generateHelp`, `findOptionSpec` |
| `p-all` | npm:p-all | - | Zero-allocation bounded-concurrency batch task planner (npm p-all v5 parity) powered by p… | `pallFindSlot`, `PAllPlanner`, `new`, `addTask`, `dispatchNext` |
| `p-limit` | npm:p-limit | - | Zero-allocation concurrency limiter and FIFO task slot scheduler (p-limit parity) powered… | `SubmitResult`, `CompleteResult`, `plClampConcurrency`, `PLimit`, `new` |
| `p-locate` | npm:p-locate | - | Zero-allocation bounded-concurrency ordered/unordered locator planner (npm p-locate v7 eq… | `PLocateOptions`, `defaults`, `LocateCandidate`, `plocEmptyCandidate`, `PLocatePlanner` |
| `p-map` | npm:p-map | - | Zero-heap bounded-concurrency batch planner, chunk partitioner, and token-bucket rate lim… | `BatchSlice`, `PMapOptions`, `defaultPMapOptions`, `PMapSkip`, `pMapSkip` |
| `p-queue` | npm:p-queue | - | Zero-heap priority task queue with concurrency limit, pause/resume, and active/pending tr… | `QueueTask`, `QueueOptions`, `default`, `TaskQueue`, `new` |
| `p-retry` | npm:p-retry | `async-retry`, `backoff`, `backon` | Zero-heap exponential backoff & retry policy state machine with min/max caps, jitter, and… | `RetryPolicy`, `exponential`, `constant`, `rbkClampDelay`, `rbkMix64` |
| `p-settle` | npm:p-settle | - | Zero-allocation bounded-concurrency Promise.allSettled task planner (npm p-settle v5 pari… | `SettleStatus`, `SettledEntry`, `psetFindSlot`, `PSettlePlanner`, `new` |
| `parry2d` | crates.io:parry2d | `aabb2d` | Zero-allocation 2D axis-aligned bounding box (AABB) collision detection, union, intersect… | `minF64`, `maxF64`, `Pt2`, `new`, `Aabb2` |
| `parry3d` | crates.io:parry3d, npm:aabb-3d | `aabb-2d`, `aabb3d`, `box-intersect` | Zero-allocation 3D Axis-Aligned Bounding Box (AABB) collision detection, union/intersecti… | `Pt3`, `abAbs`, `abMin`, `abMax`, `Aabb3` |
| `path-exists` | npm:path-exists | - | Zero-heap path/file/directory existence checker with symlink awareness and batch filterin… | `pathExistsInEntries`, `fileExistsInEntries`, `dirExistsInEntries`, `realPathExistsInEntries`, `countExistingPaths` |
| `path-slash` | crates.io:path-slash | - | - | `pshIsAsciiAlpha`, `pshIsSep`, `pshWriteByte`, `pshValidUtf8Len`, `pshIsAbs` |
| `perlin-noise` | npm:perlin-noise | `simplex-noise` | - | `floorF64`, `permAt`, `lerpF64`, `grad1D`, `grad2D` |
| `petgraph` | crates.io:petgraph | `graphlib` | Zero-allocation directed/undirected graph and classic graph algorithms (BFS, iterative DF… | `pgcSatAdd`, `DiGraph`, `new`, `nodeCount`, `edgeCount` |
| `point-in-polygon` | npm:point-in-polygon, crates.io:geo-types | `polygon`, `robust-point-in-polygon` | - | `Pt2`, `absF64`, `sqrtF64`, `signedArea`, `area` |
| `predicates` | crates.io:predicates, crates.io:predicates-core | - | Zero-heap composable boolean predicates (IntPredicate, StrPredicate, FloatPredicate) for… | `prdEqIgnoreCase`, `prdIsFinite`, `IntPredKind`, `IntPredOp`, `empty` |
| `property-information` | npm:property-information | - | Zero-allocation HTML/SVG attribute and DOM property name mapping table | `PropInfo`, `pinfMake`, `pinfNotFound`, `pinfMatchPair`, `findHtmlProp` |
| `quadtree_rs` | crates.io:quadtree_rs, npm:d3-quadtree | `quadtree`, `quadtree-js` | Zero-allocation pooled 2D QuadTree spatial index supporting point insertion, automatic su… | `Rect2`, `new`, `contains`, `intersects`, `QuadItem` |
| `quaternion` | npm:quaternion | `gl-quat` | - | `Quat`, `Point3`, `absF64`, `sqrtF64`, `wrapAngle` |
| `quick-lru` | npm:quick-lru | - | Zero-heap two-generation QuickLRU cache (QuickLruI64) with O(1) rotation eviction (clean… | `QlruSlot`, `qlruStrEq`, `QuickLruI64`, `new`, `maxSize` |
| `radix_trie` | crates.io:radix_trie | `qp-trie`, `trie-search` | Zero-allocation LCRS static-pool byte prefix tree (Trie) with exact lookup, deletion, pre… | `TrieNode`, `empty`, `LongestMatch`, `none`, `Trie` |
| `resolve-from` | npm:resolve-from | - | Zero-heap Node.js/CP module specifier resolver from a base directory with relative, scope… | `rfExists`, `isRelativeSpecifier`, `isScopedSpecifier`, `rfProbeBase`, `rfResolveRelativeBase` |
| `retry-after` | crates.io:retry-after | - | Zero-heap RFC 9110 HTTP Retry-After header parser and formatter (delay-seconds & HTTP-dat… | `RetryAfter`, `parseUint`, `parseMonth`, `isLeapYear`, `daysInMonth` |
| `roaring` | crates.io:roaring | - | Zero-allocation Roaring Bitmap with 16-bit high-key containers, binary search, rank, and… | `highKey`, `lowVal`, `combineKeyVal`, `BinSearch`, `RoaringContainer` |
| `rust_decimal` | crates.io:rust_decimal | `bigdecimal` | - | `absToU64`, `clampScale`, `pow10F64`, `ParseDecResult`, `Decimal` |
| `rustfft` | crates.io:rustfft | `fft`, `microfft` | Zero-allocation in-place radix-2 Cooley-Tukey FFT, IFFT, magnitude spectrum, and Hann/Ham… | `Complex`, `sqrtF64`, `sinF64`, `cosF64`, `isPowerOfTwo` |
| `segment-tree` | crates.io:segment-tree | `rmq` | Zero-allocation iterative 2*N Segment Tree with O(log N) rangeSum, rangeMin, rangeMax, an… | `RangeStats`, `minI64`, `maxI64`, `SegmentTree`, `init` |
| `slab` | crates.io:slab | `generational-arena`, `slotmap` | Zero-heap pre-allocated O(1) slab allocator with intrusive free-list (clean-room port of… | `SlabEntryI64`, `SlabI64`, `new`, `len`, `capacity` |
| `slotmap` | crates.io:slotmap | - | Zero-allocation generational-index slot map (SlotKey, SlotMapI64, SecondaryMapI64) with O… | `slmIsOccupiedVersion`, `slmAllocVersion`, `slmFreeVersion`, `SlotKey`, `nullKey` |
| `smallvec` | crates.io:smallvec | `tinyvec` | Zero-heap inline stack vector with push/pop/insert/remove/swapRemove/dedup (clean-room CP… | `SmallPopU64`, `SmallVecU64`, `new`, `len`, `capacity` |
| `smol_str` | crates.io:smol_str, crates.io:compact_str | `smol-str` | Zero-heap pure-CP O(1)-clone small string optimization (24-byte inline SSO + read-only sl… | `smolGetByte`, `smolMinUsize`, `SmolStr`, `empty`, `new` |
| `splines` | crates.io:splines | `cubic-spline`, `kurbo` | Zero-heap Natural Cubic Spline (Thomas O(N)), Catmull-Rom spline, quadratic/cubic Bezier… | `Vec2`, `CubicSpline`, `build`, `isValid`, `knotCount` |
| `split2` | npm:split2 | - | Zero-allocation streaming line splitter across arbitrary chunk boundaries (LF & CRLF) in… | `sp2Min`, `sp2CopyBytes`, `LineSplitter`, `new`, `withMaxLen` |
| `stringprep` | crates.io:stringprep | `saslprep` | Zero-heap RFC 3454 / RFC 4013 SASLprep & Nameprep string preparation for SCRAM-SHA-256, P… | `PrepResult`, `DecCp`, `decodeUtf8`, `encodeUtf8`, `isMappedToNothing` |
| `structured-clone` | crates.io:moli-structured-clone | `@cap/structured-clone` | Pure-CP WHATWG Structured Clone binary serializer/deserializer with reference graph, type… | - |
| `stylis` | npm:stylis | - | Zero-heap CSS minifier and nested selector preprocessor in pure CP | `stylIsWs`, `stylPushByte`, `stylIsStripAfter`, `stylIsStripBefore`, `minifyCss` |
| `suffix` | crates.io:suffix | `divsufsort`, `suffix-array` | Zero-heap static Suffix Array + Kasai O(N) LCP array with O(M log N) binary search, occur… | `LrsResult`, `compareSuffixes`, `SuffixArray`, `build`, `len` |
| `thin-vec` | crates.io:thin-vec | - | Zero-heap compact ThinVec<i64> with push/pop/insert/remove/swapRemove/dedup/truncate and… | `ThinVecI64`, `new`, `fromSlice`, `len`, `capacity` |
| `tinyvec` | crates.io:tinyvec | - | Zero-heap 100%-safe inline stack vector (TinyVecI64 & TinyVecU32) with insert, swapRemove… | `TinyVecI64`, `new`, `len`, `capacity`, `isEmpty` |
| `title-case` | npm:title-case, crates.io:titlecase | `titlecase` | Zero-allocation AP/Chicago style English title-case, sentence-case, and capitalization en… | `isUpper`, `isLower`, `isSmallWord`, `isWordChar`, `isAllCapsAcronym` |
| `ucd-trie` | crates.io:ucd-trie | `unicode-trie` | Pure CP zero-allocation compressed two-level bitmap Trie for O(1) Unicode codepoint membe… | `utPopcount64`, `utAllOnes64`, `UcdTrie`, `new`, `init` |
| `ufo` | npm:ufo | - | Zero-heap URL protocol detection, slash normalization, and safe URL joining utilities | `ufoIsAlpha`, `ufoIsSchemeChar`, `ufoProtocolEnd`, `ufoCopyBytes`, `hasProtocol` |
| `unist-util-visit` | npm:unist-util-visit | `unist-util-is`, `unist-util-visit-parents` | Zero-heap unist AST tree pre-order/post-order visitor and node matcher (covers unist-util… | `UnistNode`, `uuvStrEq`, `UnistTree`, `addNode`, `isNode` |
| `wordwrap` | npm:wordwrap | - | Zero-heap column-width text word wrapper with indentation, soft/hard modes, and newline p… | `wwrpIsInlineWs`, `wwrpPushByte`, `wwrpPushSpaces`, `wwrpPushSlice`, `WwrpEmitRes` |
| `yallist` | npm:yallist | - | Zero-allocation O(1) doubly linked list backed by a fixed 64-slot freelist pool (npm yall… | `yalValidHandle`, `YallistU64`, `new`, `len`, `capacity` |
| `yocto-queue` | npm:yocto-queue | - | Tiny O(1) FIFO queue data structure (clean-room zero-heap CP implementation of npm yocto… | `PopU64Result`, `PopI64Result`, `YoctoQueueU64`, `new`, `size` |
| `zerotrie` | crates.io:zerotrie, npm:trie-prefix-tree | `prefix-trie`, `trie-search` | Zero-allocation compact left-child right-sibling prefix trie (ZeroTrie) for fast static/p… | `TrieNode`, `empty`, `PrefixMatch`, `findChild`, `ZeroTrie` |

## 10. Database, Storage & Media

> 数据库 / 文件存储 / 音视频与图像处理（共 44 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/dav1d` | c:dav1d | - | VideoLAN dav1d (v1.5.4) high-performance royalty-free AV1 video decoder for CP via prebui… | `cp_dav1d_version`, `cp_dav1d_version_api`, `cp_dav1d_open`, `cp_dav1d_flush`, `cp_dav1d_close` |
| `@cap/dr_libs` | c:dr_libs | - | Single-header zero-dependency WAV, MP3, and FLAC audio decoders/encoders (dr_libs) | `cp_drwav_encode_pcm16_mem`, `cp_drwav_decode_pcm16_mem`, `cp_drflac_decode_pcm16_mem`, `cp_dr_free`, `WavBytes` |
| `@cap/duckdb` | c++:duckdb | - | DuckDB (v1.2.1) in-process analytical SQL OLAP database for CP via prebuilt dynamic libra… | `duckdb_open`, `duckdb_close`, `duckdb_connect`, `duckdb_disconnect`, `duckdb_query` |
| `@cap/expat` | c:libexpat | - | Stream-oriented XML 1.0 SAX parser (libexpat 2.6.4) native C binding | `cp_expat_version`, `cp_expat_count_elements`, `versionString`, `countElements` |
| `@cap/flac` | c:flac | - | Xiph libFLAC 1.4.3 lossless audio encoder and decoder engine | `cp_flac_version`, `cp_flac_vendor`, `cp_flac_encode_pcm16_test`, `version`, `vendor` |
| `@cap/freetype` | c:freetype | - | FreeType 2.13.3 industrial-standard TrueType/SFNT font rasterization engine | `cp_ft_init`, `cp_ft_done`, `cp_ft_version`, `cp_ft_new_memory_face`, `cp_ft_done_face` |
| `@cap/harfbuzz` | c++:harfbuzz | - | HarfBuzz (v15.2.0) industrial-standard OpenType text shaping engine (CJK/Arabic/Latin/Ind… | `cp_hb_version_string`, `cp_hb_buffer_create`, `cp_hb_buffer_destroy`, `cp_hb_buffer_reset`, `cp_hb_buffer_add_utf8` |
| `@cap/libavif` | c:libavif | - | AOMediaCodec libavif (v1.2.1) AVIF/HEIF image container & pixel format library | `cp_avif_version`, `cp_avif_pixel_format_to_string`, `cp_avif_image_create`, `cp_avif_image_destroy`, `cp_avif_image_width` |
| `@cap/libvpx` | c:libvpx | - | Google libvpx 1.15.0 royalty-free VP8/VP9 video codec for CP via prebuilt dynamic library | `cp_vpx_version_str`, `cp_vpx_vp8_enc_cfg_default`, `cp_vpx_vp9_dec_open_close`, `Vp8DefaultSize`, `versionStr` |
| `@cap/libyuv` | c++:libyuv | - | Google libyuv high-performance YUV/RGB pixel conversion, scaling, and rotation | `I420ToARGB`, `ARGBToI420`, `ARGBScale`, `I420Rotate`, `absI32` |
| `@cap/lmdb` | c:lmdb | - | Lightning Memory-Mapped Database (LMDB 0.9.33) zero-copy KV engine | `MDB_val`, `mdb_version`, `mdb_strerror`, `mdb_env_create`, `mdb_env_set_mapsize` |
| `@cap/ogg` | c:ogg | - | Xiph libogg 1.3.5 bitstream container framing and page muxing engine | `cp_ogg_stream_init`, `cp_ogg_stream_packetin`, `cp_ogg_stream_pageout`, `cp_ogg_stream_flush`, `cp_ogg_stream_clear` |
| `@cap/opus` | c:opus | - | Xiph libopus 1.5.2 low-latency audio codec for voice AI agents and WebRTC in CP | `opus_get_version_string`, `opus_encoder_create`, `opus_encoder_destroy`, `opus_encode`, `opus_decoder_create` |
| `@cap/pdfium` | c++:pdfium | - | Google PDFium PDF rendering & text extraction engine (prebuilt dynamic library) | `FPDF_InitLibrary`, `FPDF_DestroyLibrary`, `FPDF_LoadMemDocument`, `FPDF_CloseDocument`, `FPDF_GetPageCount` |
| `@cap/sdl3` | c:SDL | - | SDL3 (v3.2.8) cross-platform window, audio, input & GPU abstraction for CP via prebuilt d… | `cp_sdl_version`, `cp_sdl_revision`, `cp_sdl_cpu_count`, `cp_sdl_system_ram`, `cp_sdl_init_headless` |
| `@cap/stb` | c:stb | - | Single-header image decoding (PNG/JPG/BMP/TGA/GIF), PNG encoding and SIMD image resizing… | `cp_stbi_load_from_memory`, `cp_stbi_image_free`, `cp_stbi_write_png_to_mem`, `cp_stbiw_free`, `cp_stbir_resize_rgba8` |
| `@cap/vorbis` | c:vorbis | - | Xiph libvorbis 1.3.7 royalty-free audio codec (self-contained with libogg) | `cp_vorbis_version_string`, `cp_vorbis_encoder_test_init`, `versionString`, `encoderTestInit` |
| `ajv-formats` | npm:ajv-formats | - | Zero-allocation JSON Schema Draft 2019-09/2020-12 string format validators: date, time, d… | `ajvfIsDigit`, `ajvfIsAlpha`, `ajvfIsAlphaNum`, `ajvfIsHex`, `ajvfParse2Digits` |
| `character-entities` | npm:character-entities | `character-entities-html4`, `character-entities-legacy`, `character-reference-invalid`, `decode-named-character-reference` | Zero-allocation HTML5 named and numeric character reference decoder and encoder (covers d… | `mapInvalidCharRef`, `decodeNamedEntity`, `decodeNumericEntity`, `decodeEntities`, `encodeEntities` |
| `chokidar` | npm:chokidar | - | Zero-heap pure CP file watcher state machine, snapshot differ, debounce engine, and glob… | `chkStrEq`, `WatchEvent`, `ChokidarOptions`, `defaults`, `TrackedEntry` |
| `d3-format` | npm:d3-format | - | Zero-heap D3/Python-style number format specifier parser and formatter for CP (clean-room… | `FormatSpec`, `d3fIsAlign`, `d3fIsType`, `parseFormatSpec`, `d3fPow10F64` |
| `d3-path` | npm:d3-path | - | Zero-allocation Canvas-to-SVG path string serializer (moveTo, lineTo, quadraticCurveTo, b… | `d3pPushStr`, `d3pPushU64`, `d3pPushNum`, `SvgPath`, `new` |
| `detect-newline` | npm:detect-newline | `normalize-newline` | Zero-allocation dominant newline detector and cross-platform LF/CRLF normalizer | `NewlineStats`, `analyzeNewlines`, `detectNewline`, `detectNewlineGraceful`, `normalizeToLf` |
| `estree-walker` | npm:estree-walker, npm:acorn-walk | `estraverse` | Zero-allocation index-pooled ESTree AST arena and non-recursive DFS walker with skip, rem… | `EstreeNodeKind`, `WalkPhase`, `WalkEvent`, `EstreeNode`, `EstwFrame` |
| `formidable` | npm:formidable | - | Zero-heap pure CP multipart/form-data parser for fields and file uploads (clean-room MIT… | `frmIsOws`, `frmIsTokenChar`, `frmTrimOws`, `frmSkipOws`, `frmIsBoundaryTerminator` |
| `indexeddb` | crates.io:moli-indexeddb | `@cap/indexeddb`, `fake-indexeddb` | Pure-CP W3C IndexedDB 3.0 storage engine backed by cap:sqlite with versionchange upgrades… | - |
| `isbn` | crates.io:isbn | `isbn-utils`, `isbn3` | Zero-allocation ISO 2108 ISBN-10, ISBN-13, ISSN, and EAN-13 validator and converter | `isbnToUpper`, `isbnIsDigit`, `stripHyphens`, `isbnNormalizeExact`, `computeIsbn13CheckDigit` |
| `kdbush` | npm:kdbush | `kd-tree-javascript` | Pure CP zero-allocation static 2D K-D Tree with balanced median-split build, hyperplane-p… | `KdPt`, `KdNode`, `NearestResult`, `KdBuildFrame`, `KdSearchFrame` |
| `normalize-line-endings` | crates.io:normalize-line-endings | - | Zero-heap line ending detector and normalizer (CRLF/CR <-> LF) | `LineEnding`, `lineEndingStr`, `detectLineEnding`, `countLineBreaks`, `countLines` |
| `normalize-package-data` | npm:normalize-package-data | - | Zero-allocation package metadata normalizer and validator for CP, reusing validate-npm-pa… | `PackageMetadata`, `NormalizedPackageResult`, `npdIsOwnerRepoShorthand`, `npdWriteHostedUrl`, `expandRepoShorthand` |
| `normalize-path` | npm:normalize-path | `unixify` | - | `npIsSlash`, `npIsAsciiAlpha`, `hasBackslash`, `isUncPath`, `normalizePath` |
| `oci-distribution` | crates.io:oci-distribution, npm:docker-image-parse | `docker-reference`, `parse-docker-image` | Zero-allocation OCI / Docker image reference parser, validator, and normalizer | `ImageRef`, `drIsLower`, `drIsUpper`, `drIsDigit`, `drIsLowerHex` |
| `plotters-svg` | crates.io:plotters-svg, crates.io:plotters | `plotters-backend` | Zero-heap pure CP SVG vector graphics drawing backend (plotters-svg parity) | `SvgColor`, `rgb`, `black`, `white`, `red` |
| `redis` | crates.io:redis | - | Zero-allocation Redis / Valkey / Sentinel connection URL parser (redis://, rediss://, uni… | `RedisConfig`, `ruStartsWithIgnoreCase`, `ruParseStrictU16`, `ruWrite`, `ruWriteU16` |
| `rimraf` | npm:rimraf | - | Zero-allocation recursive deletion safety guard, root-path validator, and bottom-up delet… | `RimrafOptions`, `defaults`, `RimrafPlan`, `rmfIsAsciiAlpha`, `rmfIsSep` |
| `slugify` | npm:slugify | - | Zero-allocation URL slug generator with UTF-8 Latin-1 / Latin Extended-A diacritic foldin… | `slToLower`, `slIsAsciiAlnum`, `slFoldLatin`, `slugifyWithSep`, `slugify` |
| `sql-formatter` | npm:sql-formatter | `sql-format`, `sqlformat` | Zero-allocation SQL pretty-printer, keyword uppercasing normalizer, and minifier (sql-for… | `Token`, `SqlFormatOptions`, `defaults`, `isSqlIdentStart`, `isWordCont` |
| `sqlstring` | npm:sqlstring, npm:pg-format | `pg-format` | Zero-allocation ANSI SQL / PostgreSQL / MySQL string literal, identifier, and LIKE patter… | `escapeQuoted`, `escapeStringAnsi`, `escapeIdentifierAnsi`, `escapeIdentifierMysql`, `escapeLike` |
| `unicode-bidi` | crates.io:unicode-bidi, npm:bidi-js | `uax9` | Zero-allocation Unicode Bidirectional Algorithm (UAX #9) classifier, base direction resol… | `BidiRun`, `Utf8Step`, `decodeUtf8At`, `bidiClass`, `baseDirection` |
| `unicode-ident` | crates.io:unicode-ident | - | - | `Utf8Codepoint`, `uidInRange`, `decodeUtf8At`, `uidIsXidStartNonAscii`, `uidIsXidContinueExtra` |
| `unicode-linebreak` | crates.io:unicode-linebreak | - | Zero-allocation pure CP UAX #14 Unicode line break opportunity detector (unicode-linebrea… | `BreakKind`, `LineBreak`, `UlbrDecoded`, `ulbrDecodeUtf8`, `ulbrClassify` |
| `unicode-script` | crates.io:unicode-script | - | Zero-heap UAX #24 Unicode Script property classifier and dominant script detector in pure… | `Script`, `uscScriptIndex`, `uscIndexToScript`, `scriptOf`, `scriptName` |
| `webpack-sources` | npm:webpack-sources | - | Zero-heap source concatenation and range replacement engine | `SourceEdit`, `wsrcWriteStr`, `wsrcEmptyEdit`, `ReplaceSource`, `init` |
| `webpki-roots` | crates.io:webpki-roots | - | Zero-allocation Mozilla NSS / WebPKI root CA trust anchor catalog and dynamic trust store… | `wrStrEq`, `wrBytesEqStr`, `wrIsDigit`, `wrParseCertNotAfterYear`, `TrustAnchorInfo` |

## 11. Testing, Validation & Diagnostics

> 测试 / 断言 / Schema 校验 / 诊断与错误处理（共 37 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@faker-js/faker` | npm:@faker-js/faker | `chance`, `fake`, `fake-rs`, `faker` | Zero-allocation deterministic fake data generator (xoshiro256** PRNG, person/network/text… | `splitmixStep`, `rotl7`, `rotl45`, `appendByte`, `appendBytes` |
| `convert-source-map` | npm:convert-source-map | - | Zero-allocation inline sourceMappingURL comment extractor, Base64 decoder/encoder, and co… | `SourceMapCommentKind`, `SourceMapComment`, `csmStartsWith`, `csmPush`, `csmB64Val` |
| `credit-card-type` | npm:credit-card-type | `card-validator`, `luhn-card` | Zero-allocation payment card BIN network detector, Luhn validator, formatter, and PCI-DSS… | `CardNetwork`, `CardInfo`, `ExtractResult`, `extractDigits`, `prefixNum` |
| `email_address` | crates.io:email_address | `email-address` | Zero-heap RFC 5321/5322 email address parser and validator | `EmailAddress`, `emIsAtext`, `emIsLabelChar`, `emTrim`, `emValidLocal` |
| `error-ex` | npm:error-ex, npm:serialize-error | `make-error`, `makeerror` | Zero-heap structured error and context formatter with template interpolation | `ErrorField`, `StructuredError`, `erexWriteByte`, `erexWriteStr`, `erexWriteI32` |
| `extract-stack` | npm:extract-stack | - | Zero-allocation Error.stack frame extractor (npm extract-stack v2 parity) | `exsIsHspace`, `exsIsFrameLine`, `exsFindFirstFrameOffset`, `exsTrimLine`, `extractStack` |
| `hamming` | crates.io:hamming | `hamming-weight`, `simhash` | Zero-allocation Hamming distance, byte popcount weight, 64-bit Charikar SimHash, and Hamm… | `Hamming74Decoded`, `popcountU32`, `popcountU8`, `popcountU64`, `hammingU64` |
| `is-binary-path` | npm:is-binary-path | `binary-path` | Zero-allocation check if a file path has a known binary file extension (covers binary-ext… | `BinaryCategory`, `extractExtension`, `classifyBinaryExtension`, `classifyBinaryPath`, `isBinaryExtension` |
| `is-fullwidth-code-point` | npm:get-east-asian-width, npm:is-fullwidth-code-point | - | Zero-allocation UAX #11 Unicode fullwidth code point checker (clean-room MIT implementati… | `isFullwidthCodePoint`, `isZeroWidthCodePoint`, `codePointWidth`, `countFullwidthChars`, `hasFullwidthChar` |
| `is-number` | npm:is-number | `is-numeric` | Zero-heap strict numeric string validator (integers, decimals, scientific, hex) matching… | `isNumber`, `isIntegerStr`, `isFiniteF64` |
| `is-path-inside` | npm:is-path-inside | - | Zero-allocation path traversal guard checking whether child_path is strictly inside paren… | `ipiIsSep`, `ipiNormalize`, `isPathInside`, `isPathInsideOrEqual` |
| `is-plain-obj` | npm:is-plain-obj | - | Zero-heap plain object metadata checker, JSON object literal validator, and prototype-pol… | `ValueMeta`, `plain`, `nullProto`, `ipoIsSpace`, `ipoSliceEq` |
| `is-potential-custom-element-name` | npm:is-potential-custom-element-name | - | Zero-allocation WHATWG HTML Custom Elements PotentialCustomElementName validator (clean-r… | `RESERVED_CUSTOM_ELEMENT_NAMES_COUNT`, `PcenError`, `PcenValidationResult`, `isValidCustomElementStart`, `isPcenChar` |
| `jaro-winkler` | npm:jaro-winkler, crates.io:jaro-winkler | - | Zero-allocation Jaro and Jaro-Winkler string similarity metrics and best-match finder in… | `jaro`, `jaroWinklerWithScale`, `jaroWinkler`, `bestMatchIndex` |
| `jest-docblock` | npm:jest-docblock | - | Zero-heap top-of-file docblock pragma extractor, parser, and formatter | `DocPragma`, `ParsedDocblock`, `jdblIsWs`, `jdblIsLineWs`, `jdblStrEq` |
| `kind-of` | npm:kind-of | `is-plain-object`, `is-primitive`, `isobject` | Fast zero-heap value & JSON/literal type classifier (clean-room CP implementation of npm… | `koIsSpace`, `koIsDigit`, `koEq`, `koStartsWith`, `koIsNumber` |
| `kmp` | crates.io:kmp | `knuth-morris-pratt` | Zero-allocation O(N+M) Knuth-Morris-Pratt (KMP) substring search and LPS failure function… | `computeLps`, `findFirst`, `findAll`, `countMatches`, `contains` |
| `libphonenumber-js` | npm:libphonenumber-js | `awesome-phonenumber`, `google-libphonenumber`, `phonenumber` | Zero-allocation international phone number parser, validator, and formatter (E.164, Inter… | `CountryMeta`, `findCountryIndexByIso2`, `findCountryIndexByCode`, `countryCodeDigitLen`, `pushByte` |
| `line-column` | npm:line-column, crates.io:line-index | `lines-and-columns` | Zero-allocation byte offset <-> 1-based (line, col) locator, zero-copy line extractor, an… | `LineCol`, `offsetToLineCol`, `lineColToOffset`, `getLine`, `countLines` |
| `luhn` | crates.io:luhn | `damm`, `verhoeff` | Zero-heap ISO/IEC 7812 Luhn Mod-10, Damm, and Verhoeff check digit algorithms in pure CP | `luhnValidate`, `luhnCheckDigit`, `dammCheckDigit`, `dammValidate`, `verhoeffCheckDigit` |
| `monotone-chain-convex-hull` | npm:monotone-chain-convex-hull | `convex-hull`, `hull.js` | - | `Pt2`, `absF64`, `sqrtF64`, `ptLess`, `ptEqual` |
| `natural-compare` | npm:natural-compare | `alphanumeric-sort`, `natord`, `natsort` | Zero-allocation natural / alphanumeric string comparison and in-place sorting (natural-co… | `compareRawBytes`, `naturalCompareImpl`, `naturalCompare`, `naturalCompareIgnoreCase`, `naturalLess` |
| `phonenumber` | crates.io:phonenumber | - | Zero-heap RFC 3966 tel: URI parser, E.164 international phone number normalizer/validator… | `TelUri`, `isVisualSep`, `isWs`, `isValidE164`, `normalizeE164` |
| `powerfmt` | crates.io:powerfmt, npm:format-number | `commas`, `smart-fmt` | - | `IntFmtSpec`, `defaultSpec`, `digitByte`, `writeByte`, `writeRepeat` |
| `serialize-javascript` | npm:serialize-javascript | - | Zero-heap XSS-safe JSON/JavaScript literal serializer escaping HTML script breakouts and… | `sjsWriteStr`, `sjsHex`, `escapeUnsafeJson`, `serializeString`, `hasUnsafeScriptChars` |
| `shortid` | npm:shortid | - | URL-friendly non-sequential short unique ID generator and validator (clean-room CP implem… | `sidU64`, `sidCharIndex`, `ShortIdGenerator`, `new`, `workerId` |
| `similar` | crates.io:similar | - | Zero-allocation line-level LCS diff, unified diff formatter, and similarity ratio engine… | `DiffOp`, `DiffStats`, `SmdLine`, `smdSplitLines`, `smdLineEq` |
| `soundex-code` | npm:soundex-code, crates.io:rphonetic | `rphonetic`, `soundex` | Zero-heap American Soundex phonetic algorithm encoder and phonetic match engine | `DEFAULT_SOUNDEX_LEN`, `soundexCharCode`, `soundex`, `soundexCode`, `soundexPadded` |
| `string-similarity` | npm:string-similarity | `dice-coefficient` | Zero-allocation Sorensen-Dice bigram string similarity coefficient and best-match finder | `dcToLower`, `dcIsSpace`, `dcNormalize`, `dcEval`, `diceCoefficient` |
| `strsim` | crates.io:strsim | `jaro-winkler`, `string-similarity` | Zero-heap string similarity & edit-distance metrics: Hamming, Levenshtein, OSA Damerau-Le… | `ssmMin3`, `hamming`, `levenshtein`, `osaDistance`, `normalizedLevenshteinBps` |
| `tapable` | npm:tapable | - | Zero-allocation plugin hook engine (SyncHook, SyncBailHook, SyncWaterfallHook, SyncLoopHo… | `TapEntry`, `tapEmptyEntry`, `tapStrEq`, `tapInsertSorted`, `tapInsertBefore` |
| `test-exclude` | npm:test-exclude | - | Zero-heap test and coverage file path glob filter engine | `ExcludeConfig`, `texcHasPrefix`, `texcHasSuffix`, `texcContainsSegment`, `texcMatchAt` |
| `tinybench` | npm:tinybench, crates.io:criterion | - | Zero-heap micro-benchmark statistics engine (mean, ops/sec, min/max, p50/p75/p95/p99, std… | `BenchStats`, `tbnSqrt`, `tbnSortAsc`, `tbnPercentile`, `computeStats` |
| `validator` | npm:validator | - | Zero-allocation schema & format validation engine (Zod / validator.js / Rust validator pa… | `ValidationError`, `parseUintDec`, `isAlphanumeric`, `isNumeric`, `isHex` |
| `vfile-message` | npm:vfile-message, npm:unist-util-stringify-position | `unist-util-position`, `vfile` | Zero-allocation structured lint/AST diagnostic message with unist Point/Position formatti… | `Point`, `Position`, `Severity`, `VFileMessage`, `isFatal` |
| `zod` | npm:zod | `ajv`, `joi`, `valibot`, `validator` | Zero-heap type-safe schema validation framework for CP (clean-room MIT implementation of… | `zdIsEmailLocalChar`, `zdIsDomainLabelChar`, `zdParseNumber`, `zdDecodeJsonString`, `zdCountJsonArrayItems` |
| `zod-validation-error` | npm:zod-validation-error | - | Zero-heap human-readable validation error aggregator and formatter (npm zod-validation-er… | `ValidationIssue`, `FormatErrorOptions`, `MessageBuilderOptions`, `ValidationError`, `message` |

## 12. Text, Math & General Utilities

> 文本处理 / 数学计算 / 通用工具（共 37 个包）

| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |
| :--- | :--- | :--- | :--- | :--- |
| `@cap/whisper` | c++:whisper.cpp | - | whisper.cpp (v1.9.6) local speech-to-text (ASR) engine for CP via prebuilt dynamic library | `cp_whisper_version`, `cp_whisper_print_system_info`, `cp_whisper_lang_max_id`, `cp_whisper_lang_id`, `cp_whisper_lang_str` |
| `bech32` | crates.io:bech32 | `bech32m` | Zero-allocation BIP-173 Bech32 and BIP-350 Bech32m encoder, decoder, 8-to-5 bit converter… | `Bech32Variant`, `Bech32Decoded`, `invalid`, `charsetIndex`, `polymodStep` |
| `bezier-easing` | npm:bezier-easing, crates.io:kurbo | `bezier`, `bezier-js`, `cubic-bezier` | Zero-allocation quadratic/cubic Bezier curves, de Casteljau splitting, arc length, and CS… | `sqrtF64`, `absF64`, `lerpPt2`, `distPt2`, `Pt2` |
| `bit_field` | crates.io:bit_field | `bit-field` | Zero-allocation bit and bit-range manipulation utilities for u64, u32, and byte slices in… | `bitLengthU8`, `bitLengthU16`, `bitLengthU32`, `bitLengthU64`, `bitLengthUsize` |
| `bstr` | crates.io:bstr | `byte-string` | Zero-allocation byte string utilities (Rust bstr v1 parity) powered by memchr SWAR search… | `SliceRange`, `len`, `isEmpty`, `bsIsContByte`, `bsUtf8ValidLen` |
| `ccount` | npm:ccount | `longest-streak` | Zero-allocation character/substring occurrence counter and longest consecutive streak fin… | `ccountByte`, `ccount`, `longestStreakByte`, `longestStreak` |
| `complex.js` | npm:complex.js | `complex` | Zero-allocation complex number arithmetic, polar form, exponential, integer powers, and p… | `absF64`, `sqrtF64`, `reduceAngle`, `sinF64`, `cosF64` |
| `convert_case` | crates.io:convert_case | `inflector` | Zero-allocation 14-style string case converter (crates.io convert_case v0.6 parity) compo… | `ccvReplaceUnderscoreWithSpace`, `ccvStripUnderscores`, `toFlatCase`, `toUpperFlatCase`, `toLowerWords` |
| `d3-array` | npm:d3-array | - | Zero-allocation array statistics, R-7 quantiles, median, variance, deviation, bisection s… | `ExtentF64`, `d3aIsNan`, `sumF64`, `meanF64`, `extentF64` |
| `d3-ease` | npm:d3-ease | - | Zero-allocation D3 easing functions (linear, quad, cubic, poly, sin, exp, circle, bounce… | `deasTpmt`, `deasClampAmp`, `easeLinear`, `easeQuadIn`, `easeQuadOut` |
| `d3-scale` | npm:d3-scale | - | Zero-allocation D3 quantitative scales (LinearScale, PowScale, SqrtScale, LogScale, Quant… | `d3scClamp01`, `d3scLerp`, `d3scSignedPow`, `d3scTickIncrement`, `LinearScale` |
| `decamelize` | npm:decamelize | - | Convert a camelized string into a lowercased one with a custom separator (clean-room CP i… | `DecamelizeOptions`, `defaults`, `decamelizedLen`, `decamelizeWithOptions`, `decamelizeOpts` |
| `decimal.js` | npm:decimal.js | `big.js`, `bigdecimal`, `bignumber.js`, `rust_decimal` | Zero-allocation 128-bit exact decimal & financial arithmetic engine (decimal.js / bignumb… | `RoundingMode`, `pow10`, `absI128`, `divRoundI128`, `Decimal` |
| `ezing` | crates.io:ezing | `cubic-bezier`, `eases`, `keyframe` | Zero-allocation Robert Penner animation easing functions and CSS cubic-bezier solver (Rus… | `clamp01`, `absF64`, `sqrtF64`, `sinF64`, `cosF64` |
| `has-flag` | npm:has-flag | - | Check if CLI argv contains a specific flag (clean-room CP implementation of npm has-flag) | `hfEq`, `hfStartsWith`, `hfMatchesFlag`, `hfComputePrefixLen`, `findFlagIndex` |
| `hashring` | crates.io:hashring | `consistent-hashing` | Zero-allocation consistent hash ring with virtual nodes, O(log V) binary search routing… | `RingPoint`, `ReplicaList`, `empty`, `nodeAt`, `mulWrap64` |
| `hdrhistogram` | crates.io:hdrhistogram | - | - | `hdr_histogram`, `hdr_init`, `hdr_close`, `hdr_reset`, `hdr_get_memory_size` |
| `humanize-string` | npm:humanize-string | - | Zero-allocation camelCase/snake_case/kebab-case to humanized sentence converter (npm huma… | `HumanizeOptions`, `humanizeString`, `humanizeStringWithOptions`, `titleizeString`, `humanizeLength` |
| `indoc` | crates.io:indoc | `dedent`, `unindent` | Zero-allocation multiline string dedent, indent, stripMargin, and newline normalization e… | `isHws`, `isLineBlank`, `appendByte`, `stripOuterSingleBlankLines`, `trimBlankLines` |
| `libm` | crates.io:libm | `micromath` | Pure CP zero-allocation IEEE 754 f64 math library (libm parity) | `lmNan`, `lmInf`, `lmScalePow2`, `fabs`, `trunc` |
| `magic-string` | npm:magic-string | - | Zero-allocation original-offset source string editor (npm magic-string parity) in pure CP | `MstrChunk`, `MstrInsert`, `mstrWriteStr`, `mstrWriteLeftInserts`, `mstrWriteRightInserts` |
| `memchr` | crates.io:memchr | - | Pure CP zero-allocation SWAR-accelerated byte and substring search engine (Rust memchr v2… | `mcBytesEq`, `memchr`, `memchr2`, `memchr3`, `memrchr` |
| `memmem` | crates.io:memmem | `kmp`, `memchr-memmem` | Zero-allocation byte-substring search engine with precompiled BMH + KMP Finder, rfind, an… | `Finder`, `init`, `needleLen`, `findKmpFrom`, `findFrom` |
| `num-complex` | crates.io:num-complex | `complex-js` | Zero-allocation Complex64 arithmetic, Smith overflow-safe division, polar coordinates, Eu… | `fabs`, `Complex64`, `new`, `zero`, `one` |
| `num-integer` | crates.io:num-integer | - | Zero-allocation integer number theory, overflow-safe GCD/LCM/extended-GCD, floor/ceil div… | `ExtGcdResult`, `nintAbsU64`, `nintDivTruncRem`, `gcdU64`, `lcmU64` |
| `path-parse` | npm:path-parse | - | Zero-allocation POSIX and Win32 path.parse() splitter into { root, dir, base, ext, name }… | `ParsedPath`, `pprIsWinSep`, `pprIsAlpha`, `PprNameExt`, `pprSplitBaseExt` |
| `potential_utf` | crates.io:potential_utf | `potential-utf` | Zero-allocation potentially-ill-formed UTF-8, UTF-16, and Unicode scalar value wrappers… | `putfIsCont`, `putfValidSeqLen`, `putfMaximalSubpart`, `putfEncodeScalar`, `putfWriteReplacement` |
| `redent` | npm:redent, crates.io:indenter | - | Zero-allocation strip-and-reindent multiline string utility (npm redent parity) composing… | `redentWithIndent`, `redent` |
| `reed-solomon-erasure` | crates.io:reed-solomon-erasure | `erasure-coding`, `reed-solomon` | Zero-allocation GF(2^8) Cauchy Reed-Solomon erasure coding and FEC reconstruction engine | `gfMul`, `gfPow`, `gfInv`, `RsCodec`, `init` |
| `ryu` | crates.io:ryu | `dtoa` | Pure CP zero-allocation fast float-to-string formatter (Rust ryu v1 parity, reuses itoa) | `RyuDecimal`, `ryuPow10U64`, `ryuScalePow10`, `ryuStripTrailingZeros`, `ryuRoundSig` |
| `slash` | npm:slash | `to-posix-path` | Zero-allocation Windows backslash <-> POSIX forward-slash path normalizer preserving exte… | `isExtendedLengthPath`, `slash`, `toBackslash`, `countSeparators` |
| `spki` | crates.io:spki | - | Pure CP zero-allocation RFC 5280 SubjectPublicKeyInfo (SPKI) & AlgorithmIdentifier DER/PE… | `SpkiLenDecode`, `spkiZeroKeyBytes`, `spkiDerLenSize`, `spkiWriteDerLen`, `spkiReadDerLen` |
| `tinystr` | crates.io:tinystr | `tiny-ascii-str` | Zero-allocation stack-inline fixed-capacity ASCII strings (TinyAsciiStr4, TinyAsciiStr8… | `tsIsLower`, `tsIsUpper`, `tsValidateBytes`, `tsValidatePacked`, `tsSliceLen` |
| `titleize` | npm:titleize | `upper-case-first` | Zero-allocation string title-case formatter (npm titleize v3 parity) | `titIsWordChar`, `upperCaseFirst`, `titleize` |
| `trim-newlines` | npm:trim-newlines | - | Zero-allocation trimming of leading and trailing CR/LF newlines from strings (clean-room… | `tnlIsNewline`, `trimNewlinesStart`, `trimNewlinesEnd`, `trimNewlines`, `countLeadingNewlines` |
| `vec_map` | crates.io:vec_map | `vec-map` | Zero-allocation O(1) direct-indexed sparse integer-key map (0..127) with 128-bit presence… | `vmapMask`, `vmapHasBit`, `VecMapI64`, `new`, `len` |
| `xorf` | crates.io:xorf | `xor-filter`, `xor8` | Zero-allocation Xor8 static fingerprint filter (Graf & Lemire ACM JEA 2020 / Rust xorf pa… | `makeU64`, `hashKey64`, `Slots3`, `deriveSlots`, `Xor8Filter` |
