# CP 语言文档总导航门户 (`doc/INDEX_zh.md`)

> **语言版本**：[English Portal](./INDEX.md) | 中文版
> **覆盖范围**：AI Agent 平台权威 4 件套文档、**207 / 207** 内置标准库手册（`doc/lib/*.md` + 5 份补充参考 = **212** 份顶层手册）、质量门禁与开发者工具脚本索引。

---

## 一、 AI Agent 平台权威 4 件套文档

面向 CP **40 个纯 CP、零 FFI `@cap/*` AI Agent 平台生态包**（**155,995 行代码**、**35 套 E2E 套件**、`std.heap.DebugAllocator(.{})` 下 **0 bytes leaked**、单租户 Zstd 休眠冷态 **1,420 B**）的生产验收级权威文档：

| 文档（中文版） | 英文版（English） | 核心内容与适用场景 |
| :--- | :--- | :--- |
| [`AGENT_PLATFORM_ARCHITECTURE_zh.md`](./AGENT_PLATFORM_ARCHITECTURE_zh.md) | [`AGENT_PLATFORM_ARCHITECTURE.md`](./AGENT_PLATFORM_ARCHITECTURE.md) | 40 包全景分层架构、零 FFI 确定性 RAII 契约、多租户隔离与 BEAM 休眠拓扑 |
| [`AGENT_PLATFORM_BENCHMARK_zh.md`](./AGENT_PLATFORM_BENCHMARK_zh.md) | [`AGENT_PLATFORM_BENCHMARK.md`](./AGENT_PLATFORM_BENCHMARK.md) | 性能与极限低内存基准测试报告（3/3 PASS、0 泄漏、1,420 B 休眠冷态与容量规划） |
| [`AGENT_PLATFORM_QUICKSTART_zh.md`](./AGENT_PLATFORM_QUICKSTART_zh.md) | [`AGENT_PLATFORM_QUICKSTART.md`](./AGENT_PLATFORM_QUICKSTART.md) | 5 分钟开发者快速上手指南（7 大实战范例，覆盖 Capdux/CapClaw/CapCode/CapSurf） |
| [`CAPDUX_AGENT_INTEGRATION_zh.md`](./CAPDUX_AGENT_INTEGRATION_zh.md) | [`CAPDUX_AGENT_INTEGRATION.md`](./CAPDUX_AGENT_INTEGRATION.md) | Capdux、CapClaw、CapCode 与 CapSurf/CapRead 生态接入、迁移作战手册与上线前 CI 门禁 |

### 核心语言规范、基准测试与协议文档

| 文档 | 说明 |
| :--- | :--- |
| [`../README.md`](../README.md) | 仓库总览、一键安装、核心 CLI 命令与 HTTP/WS/SQLite 性能基准 |
| [`../cp_ref.md`](../cp_ref.md) | CP 语言官方全量权威设计规范手册 |
| [`../cp_agent_ref.md`](../cp_agent_ref.md) | AI 智能体精简语法契约与 Top-29 避坑禁手清单 |
| [`../cp_agent_lib_ref.md`](../cp_agent_lib_ref.md) | AI 智能体标准库与 `@cap/*` 生态极简速查手册 |
| [`../cp_lib_ref.md`](../cp_lib_ref.md) | 内置标准库与官方生态包全量契约索引 |
| [`../packages/README.md`](../packages/README.md) | 官方 `@cap/*` 原生与纯 CP 生态包总目录 |
| [`BENCHMARK_AND_REGRESSION.md`](./BENCHMARK_AND_REGRESSION.md) | 编译器与运行时性能基准与回归方法论 |
| [`FRONTEND_DAG_BUNDLE_PROTOCOL.md`](./FRONTEND_DAG_BUNDLE_PROTOCOL.md) | 前端 DAG 打包协议规范 |
| [`rfc/ai_native_simd_and_borrow.md`](./rfc/ai_native_simd_and_borrow.md) | RFC：AI 原生 SIMD 内建原语与借用检查语义 |

---

## 二、 内置标准库分类索引（`doc/lib/*.md` — 207 / 207 全覆盖）

按 7 大工程领域清晰分组，100% 覆盖 `lib/*` 全部 **207 / 207** 个非私有内置标准库模块（零遗漏、零死链）：

| 工程领域 | 模块数 | 快速跳转 |
| :--- | :---: | :--- |
| **1. 语言核心、并发与容器** | 42 | [跳转](#1-语言核心并发与容器) |
| **2. 网络与 Web 协议** | 36 | [跳转](#2-网络与-web-协议) |
| **3. 密码学、认证与安全** | 11 | [跳转](#3-密码学认证与安全) |
| **4. AI 与 Agent 智能体** | 17 | [跳转](#4-ai-与-agent-智能体) |
| **5. 存储、数据库与配置序列化** | 43 | [跳转](#5-存储数据库与配置序列化) |
| **6. 媒体、音视频与图形** | 11 | [跳转](#6-媒体音视频与图形) |
| **7. 系统、运维、编译与工具链** | 47 | [跳转](#7-系统运维编译与工具链) |
| **内置标准库总计（`lib/*`）** | **207** | + [5 份补充参考手册](#补充标准库参考手册) |

### 1. 语言核心、并发与容器

*零 GC 内存分配器、智能指针、SIMD 向量加速、并发同步原语、标准容器、文本/时间基座与高速非加密哈希。*（共 **42** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:aio` | [`doc/lib/aio.md`](./lib/aio.md) | POSIX 异步 I/O 环形队列与父进程退出看门狗 |
| `cap:ascii` | [`doc/lib/ascii.md`](./lib/ascii.md) | 零堆 ASCII 校验、大小写转换与字节扫描 |
| `cap:bigint` | [`doc/lib/bigint.md`](./lib/bigint.md) | 任意精度大整数与 Web3/EVM 256 位定宽整数 |
| `cap:bin` | [`doc/lib/bin.md`](./lib/bin.md) | 零堆二进制切片扫描、大小端读写与常量时间比较 |
| `cap:bytes` | [`doc/lib/bytes.md`](./lib/bytes.md) | 零分配 SI/IEC 字节大小双向解析与格式化 |
| `cap:col` | [`doc/lib/col.md`](./lib/col.md) | 缓存友好零 GC 核心容器（向量、映射、集合与队列） |
| `cap:collections` | [`doc/lib/collections.md`](./lib/collections.md) | 工业级基础数据结构集合标准库 |
| `cap:crdt` | [`doc/lib/crdt.md`](./lib/crdt.md) | 分布式无冲突复制数据类型（CRDT）与向量时钟 |
| `cap:cron` | [`doc/lib/cron.md`](./lib/cron.md) | 5/6 字段 Cron 表达式解析与 UTC 触发时间计算 |
| `cap:ds` | [`doc/lib/ds.md`](./lib/ds.md) | 通用数据结构、空间索引、字符串匹配与概率草图 |
| `cap:encoding` | [`doc/lib/encoding.md`](./lib/encoding.md) | 高性能 Base64、Hex、UTF-8/16 与文本编码套件 |
| `cap:errno` | [`doc/lib/errno.md`](./lib/errno.md) | 跨平台操作系统错误码映射（Linux/macOS/Windows） |
| `cap:event` | [`doc/lib/event.md`](./lib/event.md) | 统一事件总线与高性能四阶段异步事件循环 |
| `cap:fmt` | [`doc/lib/fmt.md`](./lib/fmt.md) | 零堆缓冲格式化写入器与严格整数解析基座 |
| `cap:fsm` | [`doc/lib/fsm.md`](./lib/fsm.md) | 确定性有限状态机、熔断器与 DAG 调度引擎 |
| `cap:glob` | [`doc/lib/glob.md`](./lib/glob.md) | 高性能 Unix Glob 通配符匹配与目录扫描引擎 |
| `cap:hash` | [`doc/lib/hash.md`](./lib/hash.md) | 30–50 GB/s SIMD 极速非加密散列矩阵 |
| `cap:highway` | [`doc/lib/highway.md`](./lib/highway.md) | 纯 CP SIMD 向量化字节扫描与子串检索 |
| `cap:io` | [`doc/lib/io.md`](./lib/io.md) | 统一流式 I/O 契约与非阻塞管道/文件流 |
| `cap:leb128` | [`doc/lib/leb128.md`](./lib/leb128.md) | 零堆 ULEB128 / SLEB128 变长整数编解码器 |
| `cap:math` | [`doc/lib/math.md`](./lib/math.md) | 线性代数、密集矩阵、数值优化与滤波算法 |
| `cap:mem` | [`doc/lib/mem.md`](./lib/mem.md) | 区域内存分配器、配额守卫、共享张量与写时复制 |
| `cap:meta` | [`doc/lib/meta.md`](./lib/meta.md) | 编译期类型内省（Type Traits）与无分支位操作 |
| `cap:ptr` | [`doc/lib/ptr.md`](./lib/ptr.md) | 零 GC 智能指针、原子引用计数与 64 位打标指针 |
| `cap:rate` | [`doc/lib/rate.md`](./lib/rate.md) | 零分配工业级限流套件（令牌桶/滑动窗口） |
| `cap:safety` | [`doc/lib/safety.md`](./lib/safety.md) | 线程归属校验、竞态检测、ASAN 与硬件特性守卫 |
| `cap:science` | [`doc/lib/science.md`](./lib/science.md) | 科学计算、生物信息学、计算化学与 3D 网格 |
| `cap:simd` | [`doc/lib/simd.md`](./lib/simd.md) | 16/32 字节 Highway 级 SIMD 向量加速与扫描 |
| `cap:sort` | [`doc/lib/sort.md`](./lib/sort.md) | 自适应 PDQSort、稳定块排序与二分检索 |
| `cap:string` | [`doc/lib/string.md`](./lib/string.md) | 工业级字符串引擎、WTF-8 与可变缓冲 |
| `cap:sync` | [`doc/lib/sync.md`](./lib/sync.md) | 用户态快速锁、无锁 MPMC 队列与多线程池 |
| `cap:textdecode` | [`doc/lib/textdecode.md`](./lib/textdecode.md) | 零堆分配 WHATWG 流式文本解码器 |
| `cap:textstream` | [`doc/lib/textstream.md`](./lib/textstream.md) | 零堆分配 WHATWG 流式 UTF-8 编码器 |
| `cap:threading` | [`doc/lib/threading.md`](./lib/threading.md) | 纯 CP 原子操作与 Futex 底层同步原语 |
| `cap:time` | [`doc/lib/time.md`](./lib/time.md) | 单调/墙钟、RFC 3339/ISO 8601 与退避调度 |
| `cap:tz` | [`doc/lib/tz.md`](./lib/tz.md) | 零依赖 IANA TZif 时区与夏令时转换引擎 |
| `cap:ulid` | [`doc/lib/ulid.md`](./lib/ulid.md) | 工业级 ULID 编解码与单调生成器 |
| `cap:unicode` | [`doc/lib/unicode.md`](./lib/unicode.md) | Unicode / UTF-8 / UTF-16、字素簇与终端显示宽度 |
| `cap:utf8` | [`doc/lib/utf8.md`](./lib/utf8.md) | 严格 RFC 3629 UTF-8 校验与码点编解码基座 |
| `cap:uuid` | [`doc/lib/uuid.md`](./lib/uuid.md) | RFC 9562 UUID v4/v5/v7 分布式唯一标识符引擎 |
| `cap:wyhash` | [`doc/lib/wyhash.md`](./lib/wyhash.md) | 高速 Wyhash 非加密散列标准库 |
| `cap:xxhash` | [`doc/lib/xxhash.md`](./lib/xxhash.md) | 工业级 xxHash / XXH3 与流式分块哈希 |

### 2. 网络与 Web 协议

*全栈 HTTP/1.1/2/3、WebSocket、WebRTC、DNS、Radix 路由、CSS/HTML 引擎、浏览器自动化（CDP/BiDi）、RPC 与分布式共识。*（共 **36** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:autolink` | [`doc/lib/autolink.md`](./lib/autolink.md) | GFM 宽松自动链接（URL / WWW / Email）扫描器 |
| `cap:bencode` | [`doc/lib/bencode.md`](./lib/bencode.md) | BEP-3 Bencode 编解码与规范化哈希引擎 |
| `cap:bidi` | [`doc/lib/bidi.md`](./lib/bidi.md) | W3C WebDriver BiDi 协议栈与浏览器自动化 |
| `cap:bloburl` | [`doc/lib/bloburl.md`](./lib/bloburl.md) | 零堆 W3C Blob Object URL 解析与注册表 |
| `cap:byterange` | [`doc/lib/byterange.md`](./lib/byterange.md) | 零堆 HTTP Range 与 Content-Range 解析格式化 |
| `cap:cdp` | [`doc/lib/cdp.md`](./lib/cdp.md) | Chrome DevTools Protocol（CDP）浏览器自动化内核 |
| `cap:cluster` | [`doc/lib/cluster.md`](./lib/cluster.md) | 分布式一致性哈希分片、SWIM 成员表与选主 |
| `cap:css` | [`doc/lib/css.md`](./lib/css.md) | 工业级 CSS 词法、选择器、嵌套展平与压缩引擎 |
| `cap:cssmodules` | [`doc/lib/cssmodules.md`](./lib/cssmodules.md) | 零分配 CSS Modules 局部类名哈希与 `composes` 解析 |
| `cap:dns` | [`doc/lib/dns.md`](./lib/dns.md) | DNS 线协议编解码、DoH 与解析配置套件 |
| `cap:email` | [`doc/lib/email.md`](./lib/email.md) | RFC 5322/2045 MIME 邮件构建与 SMTP 协议引擎 |
| `cap:etag` | [`doc/lib/etag.md`](./lib/etag.md) | RFC 9110 HTTP ETag 与条件请求求值库 |
| `cap:gossip` | [`doc/lib/gossip.md`](./lib/gossip.md) | Sans-IO SWIM 分布式集群发现与健康探测 |
| `cap:graphql` | [`doc/lib/graphql.md`](./lib/graphql.md) | GraphQL 词法、AST 解析、复杂度护栏与格式化 |
| `cap:h2stream` | [`doc/lib/h2stream.md`](./lib/h2stream.md) | 零堆 HTTP/2 流状态机与流控窗口库 |
| `cap:hpack` | [`doc/lib/hpack.md`](./lib/hpack.md) | RFC 7541 HTTP/2 HPACK 头部压缩编解码器 |
| `cap:html` | [`doc/lib/html.md`](./lib/html.md) | HTML5 解析、白名单清洗、流式改写与语义提取 |
| `cap:http` | [`doc/lib/http.md`](./lib/http.md) | 全栈工业级 HTTP/1.1 · HTTP/2 · HTTP/3 协议子系统 |
| `cap:iot` | [`doc/lib/iot.md`](./lib/iot.md) | 工业自动化、嵌入式固件、设备发现与链路遥测 |
| `cap:keyframes` | [`doc/lib/keyframes.md`](./lib/keyframes.md) | 零分配 CSS `@keyframes` 解析、压缩与时间轴采样 |
| `cap:mail` | [`doc/lib/mail.md`](./lib/mail.md) | 邮件地址、RFC 2047 编码词与 Quoted-Printable 工具 |
| `cap:mdns` | [`doc/lib/mdns.md`](./lib/mdns.md) | RFC 6762 mDNS 与 DNS-SD 局域网服务发现 |
| `cap:mediaquery` | [`doc/lib/mediaquery.md`](./lib/mediaquery.md) | 零分配 CSS Media Queries Level 4 解析与求值 |
| `cap:mime` | [`doc/lib/mime.md`](./lib/mime.md) | MIME 媒体类型、HTTP 内容协商与扩展名数据库 |
| `cap:mqtt` | [`doc/lib/mqtt.md`](./lib/mqtt.md) | 纯 CP 工业级 MQTT v3.1.1 / v5.0 协议库 |
| `cap:net` | [`doc/lib/net.md`](./lib/net.md) | TCP/UDP 套接字、CIDR/SSRF 防护、代理隧道与连接池 |
| `cap:qpack` | [`doc/lib/qpack.md`](./lib/qpack.md) | 零堆 HTTP/3 QPACK 静态表与字段编解码 |
| `cap:raft` | [`doc/lib/raft.md`](./lib/raft.md) | Sans-IO Raft 分布式共识状态机与日志复制 |
| `cap:router` | [`doc/lib/router.md`](./lib/router.md) | 高性能泛型 Radix-Tree 与文件系统路由引擎 |
| `cap:rpc` | [`doc/lib/rpc.md`](./lib/rpc.md) | JSON-RPC 2.0 与流式 LSP/MCP 帧编解码引擎 |
| `cap:rtc` | [`doc/lib/rtc.md`](./lib/rtc.md) | 纯 CP 零堆 Sans-IO WebRTC 核心协议栈 |
| `cap:slugify` | [`doc/lib/slugify.md`](./lib/slugify.md) | URL 安全 Slug 生成器与 Unicode Latin 音译 |
| `cap:sri` | [`doc/lib/sri.md`](./lib/sri.md) | W3C Subresource Integrity（SRI）解析与流式校验 |
| `cap:url` | [`doc/lib/url.md`](./lib/url.md) | WHATWG URL 解析、查询参数与百分号编码 |
| `cap:web` | [`doc/lib/web.md`](./lib/web.md) | 统一 Web/API 框架、OpenAPI 3.1 与协议套件 |
| `cap:ws` | [`doc/lib/ws.md`](./lib/ws.md) | RFC 6455 / 7692 WebSocket 协议栈、SIMD 掩码与广播 |

### 3. 密码学、认证与安全

*现代密码学、AEAD、非对称签名、PKI/X.509、JWT、PASETO、OAuth2/OIDC、WebAuthn/FIDO2、OpenSSH 与 CEL 策略求值。*（共 **11** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:auth` | [`doc/lib/auth.md`](./lib/auth.md) | 认证、授权、访问控制与 PKI/X.509 证书套件 |
| `cap:cel` | [`doc/lib/cel.md`](./lib/cel.md) | Common Expression Language（CEL）安全策略求值引擎 |
| `cap:cose` | [`doc/lib/cose.md`](./lib/cose.md) | RFC 9052 / 9053 COSE 签名与加密对象标准库 |
| `cap:crypto` | [`doc/lib/crypto.md`](./lib/crypto.md) | 全栈现代密码学、AEAD、非对称签名、KDF 与 PEM |
| `cap:csrf` | [`doc/lib/csrf.md`](./lib/csrf.md) | CSRF 令牌签发与防护标准库 |
| `cap:jwt` | [`doc/lib/jwt.md`](./lib/jwt.md) | 零分配 RFC 7519 JWT 声明解析与校验 |
| `cap:oauth2` | [`doc/lib/oauth2.md`](./lib/oauth2.md) | OAuth 2.0 / PKCE / Token 吊销与 OIDC 协议引擎 |
| `cap:paseto` | [`doc/lib/paseto.md`](./lib/paseto.md) | PASETO v4 安全认证令牌标准库 |
| `cap:security` | [`doc/lib/security.md`](./lib/security.md) | 应用安全：TOTP/HOTP、鉴权与安全防护套件 |
| `cap:ssh` | [`doc/lib/ssh.md`](./lib/ssh.md) | OpenSSH 公钥解析与 `authorized_keys` 策略引擎 |
| `cap:webauthn` | [`doc/lib/webauthn.md`](./lib/webauthn.md) | FIDO2 / WebAuthn Level 3 服务端验证标准库 |

### 4. AI 与 Agent 智能体

*原生 AI Agent 运行时、A2A 与 MCP 协议、分层长期记忆、Transformer 注意力与 KV-Cache、BPE 分词、GGUF/ONNX/Safetensors、张量、量化与向量 RAG 检索。*（共 **17** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:a2a` | [`doc/lib/a2a.md`](./lib/a2a.md) | Agent-to-Agent（A2A）多智能体协作协议标准库 |
| `cap:agent` | [`doc/lib/agent.md`](./lib/agent.md) | AI Agent 双模核心运行时标准库 |
| `cap:agentmem` | [`doc/lib/agentmem.md`](./lib/agentmem.md) | 分层长期记忆（情景/语义）引擎 |
| `cap:attention` | [`doc/lib/attention.md`](./lib/attention.md) | Transformer 注意力算子、KV-Cache 与 Token 采样器 |
| `cap:bpe` | [`doc/lib/bpe.md`](./lib/bpe.md) | Byte-Pair Encoding（BPE）LLM 分词器与 Token 预算 |
| `cap:gguf` | [`doc/lib/gguf.md`](./lib/gguf.md) | GGUF 量化大模型文件格式解析与元数据读取 |
| `cap:graph` | [`doc/lib/graph.md`](./lib/graph.md) | 图论算法、DAG 拓扑与 GraphRAG 实体子图 |
| `cap:harness` | [`doc/lib/harness.md`](./lib/harness.md) | 轻量级纯 CP 通用智能体编排标准库 |
| `cap:mcp` | [`doc/lib/mcp.md`](./lib/mcp.md) | Model Context Protocol（MCP 2025-03-26）标准库 |
| `cap:ml` | [`doc/lib/ml.md`](./lib/ml.md) | 经典机器学习、聚类与决策搜索套件 |
| `cap:onnx` | [`doc/lib/onnx.md`](./lib/onnx.md) | ONNX 计算图与权重模型二进制解析/构建 |
| `cap:prompt` | [`doc/lib/prompt.md`](./lib/prompt.md) | LLM 上下文窗口管理、裁剪与结构化输出提取 |
| `cap:quant` | [`doc/lib/quant.md`](./lib/quant.md) | AI Embedding 向量量化标准库 |
| `cap:safetensors` | [`doc/lib/safetensors.md`](./lib/safetensors.md) | Safetensors 模型权重格式与 BF16/FP16 转换 |
| `cap:tensor` | [`doc/lib/tensor.md`](./lib/tensor.md) | 工业级多维张量与 SIMD AI 算子库 |
| `cap:text` | [`doc/lib/text.md`](./lib/text.md) | AI RAG 文档分块、模糊匹配与 Token 预算引擎 |
| `cap:vector` | [`doc/lib/vector.md`](./lib/vector.md) | 本地 8-lane SIMD 向量检索与混合 RAG 搜索引擎 |

### 5. 存储、数据库与配置序列化

*内置 SQLite、PostgreSQL/MySQL/Redis 线协议、S3、内容寻址存储、LRU/布隆缓存、JSON/YAML/TOML/XML/CBOR/Cap'n Proto/Parquet、压缩与归档。*（共 **43** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:base64` | [`doc/lib/base64.md`](./lib/base64.md) | 纯 CP 高速 Base64 / Base64URL 编解码库 |
| `cap:blob` | [`doc/lib/blob.md`](./lib/blob.md) | Web 标准 `Blob` / `File` 二进制对象抽象 |
| `cap:cache` | [`doc/lib/cache.md`](./lib/cache.md) | O(1) LRU+TTL 内存缓存与布隆过滤器 |
| `cap:capnp` | [`doc/lib/capnp.md`](./lib/capnp.md) | Cap'n Proto 零拷贝二进制编解码库 |
| `cap:cas` | [`doc/lib/cas.md`](./lib/cas.md) | 内容寻址存储（CAS）与 SQLite WAL 去重内核 |
| `cap:cbor` | [`doc/lib/cbor.md`](./lib/cbor.md) | RFC 8949 CBOR 与 MessagePack 二进制编解码 |
| `cap:codec` | [`doc/lib/codec.md`](./lib/codec.md) | 多进制与强校验编码套件（Base58Check 等） |
| `cap:conf` | [`doc/lib/conf.md`](./lib/conf.md) | 统一配置交换引擎（YAML/TOML/INI/JSON5） |
| `cap:csv` | [`doc/lib/csv.md`](./lib/csv.md) | RFC 4180 CSV/TSV 流式解析、写入与表格查询 |
| `cap:db` | [`doc/lib/db.md`](./lib/db.md) | 统一数据库存储引擎、事务并发与索引标准库 |
| `cap:deflate` | [`doc/lib/deflate.md`](./lib/deflate.md) | 纯 CP RFC 1951 DEFLATE / GZIP / ZLIB 编解码 |
| `cap:doc` | [`doc/lib/doc.md`](./lib/doc.md) | 统一文档、日程、联系人、订阅与流式表格 |
| `cap:dotenv` | [`doc/lib/dotenv.md`](./lib/dotenv.md) | 零分配 `.env` 环境变量解析与级联加载器 |
| `cap:finance` | [`doc/lib/finance.md`](./lib/finance.md) | 金融外汇、复式记账、计费与商业规则套件 |
| `cap:frontmatter` | [`doc/lib/frontmatter.md`](./lib/frontmatter.md) | 零分配 Markdown YAML/TOML Frontmatter 提取器 |
| `cap:geo` | [`doc/lib/geo.md`](./lib/geo.md) | 地理空间测地线计算与内存半径检索 |
| `cap:geohash` | [`doc/lib/geohash.md`](./lib/geohash.md) | Geohash 空间网格编码与邻域距离计算 |
| `cap:ini` | [`doc/lib/ini.md`](./lib/ini.md) | 无损保留注释的 INI / Systemd / Gitconfig 解析 |
| `cap:interchange` | [`doc/lib/interchange.md`](./lib/interchange.md) | 统一结构化数据交换格式引擎 |
| `cap:jmespath` | [`doc/lib/jmespath.md`](./lib/jmespath.md) | JMESPath JSON 查询与投影转换标准库 |
| `cap:jq` | [`doc/lib/jq.md`](./lib/jq.md) | 纯 CP `jq` JSON 结构化查询与管道转换引擎 |
| `cap:json` | [`doc/lib/json.md`](./lib/json.md) | 零拷贝流式 JSON、Pointer/Patch 与 NDJSON |
| `cap:json5` | [`doc/lib/json5.md`](./lib/json5.md) | 零分配 JSON5 1.0 词法校验与标准 JSON 转换 |
| `cap:jsonc` | [`doc/lib/jsonc.md`](./lib/jsonc.md) | 零分配 JSONC 注释与尾逗号剥离器 |
| `cap:jsonpath` | [`doc/lib/jsonpath.md`](./lib/jsonpath.md) | RFC 9535 JSONPath 查询标准库 |
| `cap:libarchive` | [`doc/lib/libarchive.md`](./lib/libarchive.md) | 统一归档格式探测与 Ar / CPIO / Tar 读写 |
| `cap:lzw` | [`doc/lib/lzw.md`](./lib/lzw.md) | 零分配 LZW 编解码器（GIF LSB / TIFF MSB） |
| `cap:markdown` | [`doc/lib/markdown.md`](./lib/markdown.md) | CommonMark 0.31.2 / GFM 解析与安全 HTML 渲染 |
| `cap:md` | [`doc/lib/md.md`](./lib/md.md) | 工业级 MD4C Markdown 解析与 HTML/ANSI 渲染 |
| `cap:mysql` | [`doc/lib/mysql.md`](./lib/mysql.md) | MySQL 协议与 Wire 编解码标准库 |
| `cap:pack` | [`doc/lib/pack.md`](./lib/pack.md) | 全栈压缩（Zstd/Gzip/Zlib/Deflate）与归档校验 |
| `cap:parquet` | [`doc/lib/parquet.md`](./lib/parquet.md) | Apache Parquet 列式存储与 Thrift/RLE 编解码 |
| `cap:pg` | [`doc/lib/pg.md`](./lib/pg.md) | 纯 CP PostgreSQL v3 全栈协议与类型工具 |
| `cap:pgwire` | [`doc/lib/pgwire.md`](./lib/pgwire.md) | PostgreSQL v3.0 线协议消息编解码标准库 |
| `cap:redis` | [`doc/lib/redis.md`](./lib/redis.md) | Redis / Valkey RESP2 & RESP3 协议与流水线引擎 |
| `cap:s3` | [`doc/lib/s3.md`](./lib/s3.md) | AWS S3 / R2 / MinIO 云存储客户端与 SigV4 签名 |
| `cap:sql` | [`doc/lib/sql.md`](./lib/sql.md) | 统一多方言 SQL 协议引擎与内置 SQLite 3.54.1 |
| `cap:tlv` | [`doc/lib/tlv.md`](./lib/tlv.md) | ASN.1 BER/DER TLV 二进制编解码标准库 |
| `cap:toml` | [`doc/lib/toml.md`](./lib/toml.md) | TOML v1.0.0 配置解析、冲突检测与序列化 |
| `cap:xml` | [`doc/lib/xml.md`](./lib/xml.md) | XML 1.0 DOM 解析、实体解码与路径查询 |
| `cap:yaml` | [`doc/lib/yaml.md`](./lib/yaml.md) | YAML 1.2 解析、锚点防环与 JSON 互转 |
| `cap:zlib` | [`doc/lib/zlib.md`](./lib/zlib.md) | RFC 1950 Zlib 流式压缩与 Adler-32 校验 |
| `cap:zon` | [`doc/lib/zon.md`](./lib/zon.md) | 零依赖 ZON 配置格式解析、校验与格式化 |

### 6. 媒体、音视频与图形

*纯 CP 图像编解码（PNG/BMP/GIF/ThumbHash）、EXIF 元数据、色彩科学、2D/3D 图形原语、SPIR-V 着色器与 WAV/音视频容器。*（共 **11** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:bmp` | [`doc/lib/bmp.md`](./lib/bmp.md) | BMP 位图编解码器 |
| `cap:color` | [`doc/lib/color.md`](./lib/color.md) | 色彩科学、OKLab 感知插值、WCAG 2.1 与终端配色 |
| `cap:exif` | [`doc/lib/exif.md`](./lib/exif.md) | JPEG / TIFF EXIF 方向与元数据读取器 |
| `cap:gfx` | [`doc/lib/gfx.md`](./lib/gfx.md) | 图形渲染、字体排版、计算几何与游戏基础套件 |
| `cap:gif` | [`doc/lib/gif.md`](./lib/gif.md) | GIF87a / GIF89a 动图编解码器 |
| `cap:image` | [`doc/lib/image.md`](./lib/image.md) | 全栈原生图像编解码与处理管线 |
| `cap:media` | [`doc/lib/media.md`](./lib/media.md) | 音视频容器、字幕与音频元数据套件 |
| `cap:png` | [`doc/lib/png.md`](./lib/png.md) | 纯原生 PNG 图像编解码引擎 |
| `cap:spirv` | [`doc/lib/spirv.md`](./lib/spirv.md) | 零堆 Vulkan / WebGPU SPIR-V 着色器解析器 |
| `cap:thumbhash` | [`doc/lib/thumbhash.md`](./lib/thumbhash.md) | ThumbHash 超紧凑图片占位符编解码器 |
| `cap:wav` | [`doc/lib/wav.md`](./lib/wav.md) | RIFF/WAVE PCM 音频容器、混音与重采样 |

### 7. 系统、运维、编译与工具链

*POSIX 系统调用、跨平台路径、FFI/N-API、二进制格式（ELF/COFF/Mach-O/DWARF/PDB/Wasm）、打包解析、可观测性、基准测试、Shell 与 CLI/TUI。*（共 **47** 个模块）

| 模块 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `cap:analytics` | [`doc/lib/analytics.md`](./lib/analytics.md) | 运行时遥测收集与脱敏批处理标准库 |
| `cap:ansi` | [`doc/lib/ansi.md`](./lib/ansi.md) | 统一 ANSI 终端样式、SGR、超链接与剥离 |
| `cap:bench` | [`doc/lib/bench.md`](./lib/bench.md) | 纳秒级微基准测试、分位数统计、精确 Welch t-test、ABBA 调度与 Bootstrap CI |
| `cap:conc` | [`doc/lib/conc.md`](./lib/conc.md) | 结构化并发作用域、分片并行与零 `sleep` 确定性虚拟时钟仿真 |
| `cap:verify` | [`doc/lib/verify.md`](./lib/verify.md) | BFS 状态空间模型检测、Wing-Gong 线性一致性、差异测试与可达性追踪 |
| `cap:binfmt` | [`doc/lib/binfmt.md`](./lib/binfmt.md) | 二进制容器、可执行格式与线协议序列化 |
| `cap:bundler` | [`doc/lib/bundler.md`](./lib/bundler.md) | 静态模块打包、跨平台目标与依赖图引擎 |
| `cap:catalog` | [`doc/lib/catalog.md`](./lib/catalog.md) | 零分配 Monorepo 依赖目录协议与解析 |
| `cap:clap` | [`doc/lib/clap.md`](./lib/clap.md) | 编译期强类型与零分配流式命令行参数解析 |
| `cap:cli` | [`doc/lib/cli.md`](./lib/cli.md) | 命令行解析、终端探测、Spinner 与多边框表格 |
| `cap:coff` | [`doc/lib/coff.md`](./lib/coff.md) | 零堆 Windows PE/COFF 二进制头与节表解析 |
| `cap:compiler` | [`doc/lib/compiler.md`](./lib/compiler.md) | 语言前端、词法解析、DSL、着色器、IDL 与虚拟机 |
| `cap:devops` | [`doc/lib/devops.md`](./lib/devops.md) | DevOps、软件包、磁盘镜像、文件系统与发布运维 |
| `cap:diff` | [`doc/lib/diff.md`](./lib/diff.md) | Myers 行词级差异分析、补丁与三方合并 |
| `cap:docker` | [`doc/lib/docker.md`](./lib/docker.md) | OCI / Docker 镜像引用与 Dockerfile 指令解析 |
| `cap:dwarf` | [`doc/lib/dwarf.md`](./lib/dwarf.md) | DWARF v4/v5 调试信息解析标准库 |
| `cap:editorconfig` | [`doc/lib/editorconfig.md`](./lib/editorconfig.md) | 零堆 `.editorconfig` 解析与文件属性计算 |
| `cap:elf` | [`doc/lib/elf.md`](./lib/elf.md) | 可执行格式嗅探与 ELF64 / Mach-O / PE 解析 |
| `cap:ffi` | [`doc/lib/ffi.md`](./lib/ffi.md) | 跨平台动态库加载（dlopen）与 C-ABI 布局计算 |
| `cap:git` | [`doc/lib/git.md`](./lib/git.md) | 零依赖 Git 对象编解码、`.gitignore` 与 `.git` 内省 |
| `cap:histogram` | [`doc/lib/histogram.md`](./lib/histogram.md) | 高动态范围延迟直方图（HDR）与分位统计 |
| `cap:js` | [`doc/lib/js.md`](./lib/js.md) | JavaScript 词法标识符与运算符元信息 |
| `cap:logfmt` | [`doc/lib/logfmt.md`](./lib/logfmt.md) | 结构化 `logfmt` 日志解析与原子编码器 |
| `cap:logger` | [`doc/lib/logger.md`](./lib/logger.md) | 结构化日志、脱敏与分布式可观测性引擎 |
| `cap:macho` | [`doc/lib/macho.md`](./lib/macho.md) | 零堆 macOS/iOS Mach-O 32/64 与通用二进制解析 |
| `cap:metrics` | [`doc/lib/metrics.md`](./lib/metrics.md) | Prometheus / OpenMetrics 指标与直方图引擎 |
| `cap:napi` | [`doc/lib/napi.md`](./lib/napi.md) | 纯 CP Node-API v9 C-ABI 布局与离线运行时模拟 |
| `cap:obs` | [`doc/lib/obs.md`](./lib/obs.md) | 可观测性、SIEM 日志、诊断报告与 eBPF BTF |
| `cap:otlp` | [`doc/lib/otlp.md`](./lib/otlp.md) | OpenTelemetry OTLP 遥测协议标准库 |
| `cap:patch` | [`doc/lib/patch.md`](./lib/patch.md) | Unified Diff 解析、模糊补丁应用与彩色渲染 |
| `cap:path` | [`doc/lib/path.md`](./lib/path.md) | 跨平台路径解析、`PATH` 迭代与缓冲区池 |
| `cap:paths` | [`doc/lib/paths.md`](./lib/paths.md) | 跨平台路径规范化与安全边界校验 |
| `cap:pdb` | [`doc/lib/pdb.md`](./lib/pdb.md) | 零堆 Windows PDB MSF 7.0 调试符号解析 |
| `cap:perf` | [`doc/lib/perf.md`](./lib/perf.md) | 性能剖析、作用域计时与 Trace Event 导出 |
| `cap:pkg` | [`doc/lib/pkg.md`](./lib/pkg.md) | CP 工业级包管理核心标准库 |
| `cap:platform` | [`doc/lib/platform.md`](./lib/platform.md) | 跨平台操作系统探测、内核版本与能力检测 |
| `cap:progress` | [`doc/lib/progress.md`](./lib/progress.md) | 无闪烁分层终端实时进度条与节点树 |
| `cap:resolver` | [`doc/lib/resolver.md`](./lib/resolver.md) | 模块解析引擎、路径别名与目录缓存 |
| `cap:semver` | [`doc/lib/semver.md`](./lib/semver.md) | Semver 2.0.0 语义化版本解析与区间查询 |
| `cap:shell` | [`doc/lib/shell.md`](./lib/shell.md) | 嵌入式跨平台 Shell 词法/AST 与管道执行器 |
| `cap:sourcemap` | [`doc/lib/sourcemap.md`](./lib/sourcemap.md) | SourceMap v3 源码映射与位置反查子系统 |
| `cap:sys` | [`doc/lib/sys.md`](./lib/sys.md) | 跨平台系统调用、文件句柄、元数据与进程控制 |
| `cap:syslog` | [`doc/lib/syslog.md`](./lib/syslog.md) | RFC 5424 & RFC 3164 Syslog 解析与格式化 |
| `cap:task` | [`doc/lib/task.md`](./lib/task.md) | CP 原生多线程构建与任务编排引擎 |
| `cap:test_runner` | [`doc/lib/test_runner.md`](./lib/test_runner.md) | 生产级测试套件编排与调试树输出 |
| `cap:tui` | [`doc/lib/tui.md`](./lib/tui.md) | 终端用户界面（TUI）布局、输入与差分渲染 |
| `cap:wasm` | [`doc/lib/wasm.md`](./lib/wasm.md) | WebAssembly 1.0 二进制模块解析与构造引擎 |
| `cap:watcher` | [`doc/lib/watcher.md`](./lib/watcher.md) | 跨平台文件系统监控、过滤与事件防抖引擎 |
| `cap:which` | [`doc/lib/which.md`](./lib/which.md) | 跨平台可执行二进制查找与权限校验 |

### 补充标准库参考手册

| 参考项 | 参考手册 | 职责简介 |
| :--- | :--- | :--- |
| `_cap` | [`doc/lib/_cap.md`](./lib/_cap.md) | 根 `cap` 命名空间惰性挂载容器（`import cap from "cap"`） |
| `test` | [`doc/lib/test.md`](./lib/test.md) | Bun/Jest 风格内置测试框架与断言 SDK（`cap:test`） |
| `taffy` | [`doc/lib/taffy.md`](./lib/taffy.md) | 纯 CP CSS Flexbox / Grid 布局引擎参考手册（`taffy`） |
| `parley` | [`doc/lib/parley.md`](./lib/parley.md) | 纯 CP 富文本排版与字形整形引擎参考手册（`parley`） |
| `CATALOG` | [`doc/lib/CATALOG.md`](./lib/CATALOG.md) | 自动生成的全量 `cap:*` 领域总览目录（含溯源标注） |

---

## 三、 质量门禁与开发者工具脚本索引

位于 [`scripts/`](../scripts/) 下的只读 CI 质量门禁、文档自动生成脚本与原子编译部署工具：

| 脚本 | 运行方式 | 核心职责 |
| :--- | :--- | :--- |
| [`scripts/verify_ecosystem_integrity.py`](../scripts/verify_ecosystem_integrity.py) | `python3 scripts/verify_ecosystem_integrity.py` | 极速（<1s）只读全仓完整性门禁：校验 207/207 标准库文档覆盖、40 个纯 CP Agent 包、`packages/registry.json` 健康度及 `cpc/src` 与 `cpc_dev/src` 双轨零漂移 |
| [`scripts/verify_negative_compiler_tests.py`](../scripts/verify_negative_compiler_tests.py) | `python3 scripts/verify_negative_compiler_tests.py` | 并发负向编译回归门禁：校验全部负向用例返回非零退出码、零编译器 panic/崩溃，并审计 AI-First `error[E####]` 诊断质量 |
| [`scripts/gen_agent_lib_ref.py`](../scripts/gen_agent_lib_ref.py) | `python3 scripts/gen_agent_lib_ref.py` | 从 `cp_lib_ref.md` 与包注册表自动压缩生成面向智能体的极简速查手册 [`cp_agent_lib_ref.md`](../cp_agent_lib_ref.md)（体积缩减 ~88%） |
| [`scripts/sync_cpc.sh`](../scripts/sync_cpc.sh) | `bash scripts/sync_cpc.sh [release]` | `cpc` 编译器原子构建与同步脚本（默认 `debug` 1–2 秒增量构建；传 `release` 发布优化版） |
