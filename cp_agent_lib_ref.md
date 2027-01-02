# CP 智能体标准库与生态极简速查手册 (`cp_agent_lib_ref.md`)

> **更新日期**：2027-01-03 | **自动生成**：`python3 scripts/gen_agent_lib_ref.py`
> **覆盖规模**：内置标准库 **221 通道**（`cap:*`）+ 官方 Web 插件 **34 包**（`@web/*`）+ 官方多租户 AI Agent 平台套件 **43 包**（`@agent/*`）+ 官方纯 CP/原生包 **2235 包**（`@cap/*`）+ 上游映射 **2612 条**（npm 1358 / crates.io 1188）。
> **AGY 查库铁律（极省 Token）**：
> 1. **写代码前先查本文件**：优先用内置 `cap:*`（零安装），其次 `@agent/<name>`（AI Agent 平台）或 `@cap/<name>`，**严禁重复造轮子**；
> 2. **查精确签名不读全量源码**：内置库看 `doc/lib/<mod>.md` 或 `lib/<mod>/index.cp`；`@agent/*` / `@cap/*` 直接读 **`packages/@agent/<name>/src/index.cp`** 或 **`packages/@cap/<name>/src/index.d.cp`**；
> 3. **按 npm / crates.io 原库名查映射**：`rg -n "<orig>" packages/@cap/registry.json`（改名包下方已标 `←原名`）；
> 4. **日常禁止读取 370KB 的 `cp_lib_ref.md` 或万行 `cp_ref.md`**；仅新增库时追加 `cp_lib_ref.md` 并跑 `python3 scripts/gen_agent_lib_ref.py` 刷新本文件。

---

## 一、 根容器与内建全局符号（免安装）

- **惰性根容器**：`import cap from "cap";` — 编译期按需挂载 `cap.<ns>`（未引用 0 开销）。
- **免 import 内置全局**：`RegExp`（`/pat/flags`）、`JSON`（`JSON.stringify` / `JSON.parse<T>`）、并发原语 `@spawn`/`@receive`/`@reply`/`@send`/`@sender`/`@self`。

## 二、 内置标准库速查矩阵 (`cap:*`)

| 通道 | 核心入口符号 | 职责 |
| :--- | :--- | :--- |
| `cap:sort` | `Sort`, `asc`, `desc` 等 | 工业级 PDQSort 自适应快速排序、稳定块排序、原… |
| `cap:hash` | `Hash`, `wyhash`, `xxhash3` 等 | 30~50 GB/s SIMD 极速散列、Wyhash… |
| `cap:ascii` | `isAscii`, `eqIgnoreCase`, `trim` 等 | 零堆 ASCII 校验/分类/大小写/裁剪与字节查找… |
| `cap:bin` | `bytesEq`, `ctEqual`, `findByte` 等 | 零堆 16B 展开二进制扫描、常量时间比较与大小端读写… |
| `cap:fmt` | `BufWriter` 等 | 零堆缓冲格式化写入器与严格整数解析 L0 基座 |
| `cap:utf8` | `isValidUtf8`, `decodeCodepoint`, `encodeCodepoint` 等 | 严格 RFC 3629 UTF-8 校验与码点编解码… |
| `cap:bytes` | `BytesError`, `KIB..PIB`, `KB..PB` 等 | 零分配纯整数 SI/IEC 字节大小双向解析与格式化（… |
| `cap:time/human` | `MsError`, `parseMs`, `parseDurationNs` 等 | 零分配 128-bit 定点人类可读时长解析与格式化（… |
| `cap:col`（兼容 `cap:collections`） | `Vec<T>`, `CpVec<T>`, `SliceList<T>` 等 | 完备标准容器（含 `CpVec<T>` 堆增长向量、`… |
| `cap:event`（兼容 `cap:events` / `cap:event_loop`） | `EventBus`, `EventEmitter`, `Event` 等 | 工业级统一事件发布/订阅总线、高性能四阶段事件循环、N… |
| `cap:conf`（兼容 `cap:dotenv` / `cap:ini`） | `DotEnv`, `Ini`, `IniParser` 等 | 统一配置与结构化文本主包：YAML 1.2/TOML… |
| `cap:pack`（兼容 `cap:compress`） | `gzip`, `gunzip`, `deflate` 等 | 流式/全量压缩（Gzip/Zlib/Deflate/Z… |
| `cap:redis` | `RESPType`, `RESPFrame`, `asDouble` 等 | Redis / Valkey RESP2 & RESP… |
| `cap:cli` | `CliArgs`, `CliOption`, `SliceIterator` 等 | 命令行参数（含 17 项 `cap` 全命令声明式参数… |
| `cap:patch` | `UnifiedDiff`, `UnifiedHunkHeader`, `HunkRange` 等 | Unified Diff 解析、Myers 行级差异… |
| `cap:bench` | `HwTimer`, `Stopwatch`, `BenchStats` 等 | 纳秒级微基准测试、分位数统计、Welch t-test… |
| `cap:elf` | `ExeFormat`, `Elf64HeaderInfo`, `ElfInspector` 等 | ELF64 / Mach-O / PE 可执行文件头解… |
| `cap:md` | `Markdown`, `toHtmlEngine`, `toAnsi` 等 | 工业级 MD4C CommonMark / GFM 解… |
| `cap:html` | `CssSelector`, `HtmlRewriter`, `HtmlEscape` 等 | HTML5 实体编解码、白名单内容清洗、CSS 选择器… |
| `cap:css` | `CssTokenizer`, `CssColor`, `CssLength` 等 | 工业级 CSS + LightningCSS 编译器/… |
| `cap:image`（兼容 `cap:png` / `cap:img`） | `Png`, `PngImage`, `PngError` 等 | 工业级全景图像/图形统一主包：PNG/BMP/GIF/… |
| `cap:ffi` | `DynLib`, `FFIType`, `FFISignature` 等 | 跨平台动态库加载（dlopen）、C-ABI 布局计算… |
| `cap:sql` | `SqlType`, `SqlDialect`, `SqlStatement` 等 | 工业级 PostgreSQL v3（全栈端到端零堆线协… |
| `cap:sqlite` | `Database`, `open`, `openMemory` 等 | 内置自包含官方 Public Domain SQLit… |
| `cap:coff` | `CoffError`, `Machine`, `Subsystem` 等 | 零堆分配 Windows PE/COFF 二进制头、节… |
| `cap:macho` | `MachoError`, `MachoKind`, `FatArchInfo` 等 | 零堆分配 macOS/iOS Mach-O 32/64… |
| `cap:pdb` | `PdbError`, `MSF_MAGIC`, `StreamType` 等 | 零堆分配 Windows PDB MSF 7.0 调试… |
| `cap:spirv` | `SpirvError`, `SPIRV_MAGIC`, `OP_*` 等 | 零堆分配 Vulkan/WebGPU SPIR-V 着… |
| `cap:tz` | `TimeZone`, `parse`, `loadFile` 等 | 零依赖解析系统 IANA TZif 时区库（`/usr… |
| `cap:leb128` | `encodeU64`, `decodeU64`, `encodeI64` 等 | 零堆分配无符号/有符号 LEB128 变长整数编解码与… |
| `cap:progress` | `ProgressBar`, `ProgressNode`, `start` 等 | 无闪烁分层终端实时进度条与 RAII 生命周期管理（4… |
| `cap:zon` | `ZonDocument`, `parse`, `get` 等 | 零依赖 ZON 轻量配置格式解析、校验与格式化引擎（4… |
| `cap:rtc` | `RtpHeader`, `parseRtpHeader`, `writeRtpHeader` 等 | 参考 Rust `str0m`（MIT/Apache-… |
| `cap:shell`（兼容 `cap:sh`） | `Lexer`, `Parser`, `Shell` 等 | 工业级跨平台 Shell 引擎（直迁 Bun `she… |
| `cap:io` | `Reader`, `Writer`, `Closer` 等 | 统一流契约、零堆 `ArrayBufferSink`（… |
| `cap:sync` | `Mutex`, `RwLock`, `Atomic` 等 | 锁、单线程排他所有权校验锁、无锁队列、共享智能指针、并… |
| `cap:mem` | `Arena`, `SharedTensor`, `Cow` 等 | 区域内存分配、8B 紧凑可重定位外部偏移切片与零堆字节… |
| `cap:string` | `ZigString`, `WTF8`, `Wtf8` 等 | Bun 对齐全套字符串/Unicode/UTF-8/1… |
| `cap:simd` | `Simd`, `indexOfByte`, `indexOfChar` 等 | 16/32 字节 Highway 级 SIMD 硬件向… |
| `cap:json` | `JsonParser`, `JsonValue`, `JsonBufferPool` 等 | 零拷贝流式 JSON、零反射 JSON Schema… |
| 内置 `RegExp` / `JSON`（无需 `import`） | `RegExp`, `JSON`, `JSON.stringify` 等 | 内联 16 字节 SIMD + `[2048]u8`… |
| `cap:http` | `Method`, `HTTPStatus`, `HeaderBuilder` 等 | 工业级 HTTP/1.1、零堆 RFC 7231 `D… |
| `cap:ws` | `Opcode`, `CloseCode`, `FrameHeader` 等 | RFC 6455 / RFC 7692 WebSock… |
| `cap:router` | `Router<T>`, `RadixNode<T>`, `ParamMap` 等 | 极速零堆静态哈希 + Radix-Tree 路由匹配… |
| `cap:net` | `SocketAddress`, `UdpSocket`, `TcpStream` 等 | TCP/UDP 套接字、IPv4/IPv6 CIDR… |
| `cap:dns` | `DnsHeader`, `DnsRecordType`, `DnsWireCodec` 等 | RFC 1035/2782/3493/3596/848… |
| `cap:s3` | `S3Acl`, `S3StorageClass`, `S3Credentials` 等 | 完备 AWS S3/R2/Spaces/B2/MinI… |
| `cap:sourcemap` | `VLQ`, `Zigzag`, `Varint` 等 | Base64 VLQ/Varint 编解码、高精度映射… |
| `cap:clap` | `parseArgs`, `parseParam`, `parseEx` 等 | 工业级命令行参数解析引擎 |
| `cap:sys` | `Maybe<T>`, `SysError`, `SyscallTag` 等 | Bun 对齐全套 POSIX/Linux 系统调用、异… |
| `cap:blob` | `Blob`, `File`, `BlobStore` 等 | Web 标准 `Blob`/`File` 二进制对象抽… |
| `cap:path` | `path`, `Path`, `PosixPath` 等 | 跨平台路径计算、规范化、环境变量 PATH 迭代与零分… |
| `cap:url` | `URL`, `normalizePath`, `resolve` 等 | WHATWG 标准 URL 相对解析/规范化、查询参数… |
| `cap:ptr` | `Shared<T>`, `AtomicShared<T>`, `Weak<T>` 等 | 工业级智能指针、写时复制包装器、侵入式引用计数与 64… |
| `cap:glob` | `Glob`, `match`, `hasMagic` 等 | 极速 Unix Glob 通配符匹配（递归 `**`… |
| `cap:semver` | `Version`, `hash()`, `PartialVersion` 等 | Semver 2.0.0 规范预发布点分权重梯级、高级… |
| `cap:dotenv` | `EnvParser`, `EnvMap`, `DotenvLoader` 等 | 工业级 `.env` 解析器，支持引号转义、`${VA… |
| `cap:which` | `which`, `whichAll`, `isExecutable` 等 | 跨平台 `PATH`/`PATHEXT` 可执行程序定… |
| `cap:encoding` | `Base64`, `Base64Encoder`, `Base64Decoder` 等 | 高性能 Base64、十六进制、UTF-8/16/16… |
| `cap:crypto` | `sha256`, `sha512`, `Blake3` 等 | 全栈现代密码学（非对称签名/ECDH/KDF/AEAD… |
| `cap:safety` | `thread_id`, `ThreadLock`, `CriticalSection` 等 | 生产级线程安全、竞态检测、ASAN 毒化、CPUID… |
| `cap:security` | `CSRF`, `generate`, `verify` 等 | CSRF 签名、RFC 4226/6238 HOTP/… |
| `cap:errno` | `SystemErrno`, `fromCode`, `toCode` 等 | 跨平台系统错误码映射、Linux/macOS/Free… |
| `cap:logger` | `LogLevel`, `Loc`, `Range` 等 | 诊断日志、结构化 JSON/Logfmt/脱敏日志、W… |
| `cap:napi` | `Napi`, `NapiError`, `NapiStatus` 等 | 纯 CP Node-API v9 C-ABI 布局与原… |
| `cap:bigint` | `BigInt`, `BigInt256` | 任意精度大整数与 EVM/Web3 256 位定宽大数… |
| `cap:bundler` | `BundleTarget`, `OutputFormat`, `ChunkKind` 等 | 静态打包、跨平台目标、输出格式/Windows PE… |
| `cap:resolver` | `DataURL`, `PackageJson`, `TsConfigJson` 等 | 工业级模块解析、目录缓存/软链穿透、零堆元数据 64-… |
| `cap:test` | `test`, `expect_eq`, `describe` 等 | Bun/Jest 风格零开销原生测试框架：`descr… |
| `cap:test_runner` | `TestOrder`, `Prng64`, `TestRunner` 等 | 生产级测试套件编排、零堆调试树 `DebugTreeW… |
| `cap:time` | `TimeUnit`, `Duration`, `WallClock` 等 | 单调/墙钟、RFC 3339/ISO 8601、44… |
| `cap:csv` | `CsvOptions`, `.tsv()`, `CsvRow` 等 | RFC 4180 CSV/TSV 增量流式解析与写入… |
| `cap:uuid` | `Uuid`, `v4`, `v5` 等 | RFC 9562 UUID v4/v5/v7、ULID… |
| `cap:math` | `Vec2`, `Vec3`, `Vec4` 等 | 2D/3D/4D 线性代数、无上限外部切片密集矩阵 S… |
| `cap:rpc` | `JsonRpcId`, `JsonRpcRequest`, `JsonRpcResponse` 等 | JSON-RPC 2.0 编解码、LSP/MCP 增量… |
| `cap:fsm` | `StateMachine`, `addTransition`, `trigger` 等 | 确定性有限状态机、三态熔断器与 AI Agent 并行… |
| `cap:cache` | `LruCache<V>`, `CacheStats`, `BloomFilter` 等 | 高性能 O(1) LRU+TTL 内存缓存、布隆过滤器… |
| `cap:vector` | `VectorIndex`, `upsert`, `remove` 等 | 本地 8-lane SIMD（`@dot`/`@l2s… |
| `cap:text` | `TextChunker`, `splitRecursive`, `splitMarkdown` 等 | AI RAG 文档分块与 Markdown 面包屑分块… |
| `cap:xml` | `XmlParser`, `XmlDocument`, `XmlNode` 等 | XML 1.0 DOM 解析、5 大与数字实体解码、路… |
| `cap:metrics` | `Counter`, `Gauge`, `MetricLabel` 等 | Prometheus / OpenMetrics 指标… |
| `cap:cbor` | `BinValue`, `BinDocument`, `BinError` 等 | RFC 8949 CBOR 与 MessagePack… |
| `cap:cluster` | `ConsistentHashRing`, `MemberState`, `MembershipTable` 等 | 分布式集群一致性哈希分片、SWIM 成员表与防脑裂选主… |
| `cap:geo` | `LatLng`, `BBox`, `Geo` 等 | 地理空间测地线计算、Geohash 8 邻域与内存半径… |
| `cap:graph` | `Graph`, `kHopSubgraph`, `GraphAlgo` 等 | 图论经典算法、GraphRAG 实体子图、零堆 A*/… |
| `cap:crdt` | `VectorClock`, `CausalOrder`, `GCounter` 等 | 分布式无冲突复制数据类型 CRDT 与多 Agent… |
| `cap:color` | `Rgba`, `Hsl`, `Hsv` 等 | 色彩科学、OKLab 感知插值、WCAG 2.1 无障… |
| `cap:email` | `EmailAddress`, `QuotedPrintable`, `EmailBuilder` 等 | RFC 5322/2045/2047 邮件构建解析与… |
| `cap:git` | `GitOid`, `GitObject`, `GitTreeCodec` 等 | 零依赖 Git 对象编解码、`.gitignore`… |
| `cap:tui` | `KeyCode`, `KeyModifiers`, `InputParser` 等 | 终端 UI 布局、ANSI 键盘输入解析与零闪烁最小差… |
| `cap:wasm` | `Leb128`, `WasmValType`, `WasmExternKind` 等 | WebAssembly 1.0 二进制模块解析、规范校… |
| `cap:graphql` | `GqlError`, `GqlTokenKind`, `GqlLexer` 等 | 纯 CP GraphQL 词法、AST 解析、查询复杂… |
| `cap:prompt` | `PromptError`, `PromptRole`, `TrimStrategy` 等 | AI Agent 上下文窗口与多段优先级 Token… |
| `cap:codec` | `CodecError`, `Base58`, `encodeCheck` 等 | 纯 CP 多进制与强校验编码套件（Base58Chec… |
| `cap:yaml` | `YamlError`, `YamlKind`, `YamlDoc` 等 | ` `>`/锚点别名防环/Tab 与重复键拦截）, `… |
| `cap:toml` | `TomlError`, `TomlKind`, `TomlDoc` 等 | TOML v1.0.0 完整配置解析、冲突检测、序列化… |
| `cap:diff` | `DiffError`, `DiffOpKind`, `DiffEdit` 等 | Myers 行词级差异分析、Unified Diff… |
| `cap:cas` | `CasStore`, `open`, `close` 等 | Fossil 风格 SQLite WAL + 纯 CP… |
| `cap:ini` | `IniError`, `IniOptions`, `IniLineKind` 等 | 无损保留注释与顺序的 INI/Systemd/Gitc… |
| `cap:jsonpath` | `JsonPathError`, `PathMatch`, `JsonPath` 等 | RFC 9535 JSONPath 编译器、递归下降… |
| `cap:mime` | `MimeError`, `MimeParam`, `MediaType` 等 | RFC 6838 MediaType 解析、30 种二… |
| `cap:agentmem` | `AgentMemError`, `MemoryTier`, `RecallWeights` 等 | AI Agent 分层长期记忆、Token 预算工作记… |
| `cap:raft` | `RaftError`, `RaftRole`, `Follower` 等 | 确定性无网络耦合 Raft 共识核心状态机（选举、复制… |
| `cap:bpe` | `BpeError`, `MergePair`, `BpeTokenizer` 等 | Byte-Level BPE Tokenizer 训练… |
| `cap:bencode` | `BencodeError`, `BencodeKind`, `BencodeValue` 等 | BitTorrent BEP-3 Bencode 严格… |
| `cap:ssh` | `SshError`, `SshKeyType`, `SshPublicKey` 等 | OpenSSH 公钥 Wire 格式解析、`SHA25… |
| `cap:tlv` | `TlvError`, `FrameHeaderKind`, `crc32c` 等 | 二进制 TLV 编解码、黏包/半包流式分帧与 Cast… |
| `cap:paseto` | `PasetoError`, `PasetoPurpose`, `PasetoParsed` 等 | PASETO v4.local & v4.public… |
| `cap:mqtt` | `MqttError`, `MqttPacketType`, `MqttQos` 等 | MQTT 3.1.1 二进制 Wire 报文编解码与增… |
| `cap:syslog` | `SyslogError`, `Facility`, `Severity` 等 | RFC 5424 & RFC 3164 结构化 Sys… |
| `cap:hpack` | `HpackError`, `HeaderField`, `IndexingMode` 等 | RFC 7541 HTTP/2 HPACK 头部压缩编… |
| `cap:geohash` | `GeohashError`, `LatLon`, `BoundingBox` 等 | 零分配 Geohash 空间网格编码、8 邻域拓扑、6… |
| `cap:crdt` | `CrdtErr`, `CausalOrder`, `VectorClock` 等 | 分布式无冲突复制数据类型（State-Based Cv… |
| `cap:cron` | `CronError`, `UtcDateTime`, `CronSchedule` 等 | 纯 CP 5/6 字段 Cron 表达式解析与下次触发… |
| `cap:fsm` | `FsmError`, `TransitionRecord`, `GuardFn` 等 | 确定性有限状态机 DFA、Guard 守卫、拓扑分析与… |
| `cap:cbor` | `CborError`, `CborMapEntry`, `CborTag` 等 | RFC 8949 CBOR 确定性编码与 WebAut… |
| `cap:deflate` | `DeflateError`, `crc32`, `adler32` 等 | 纯 CP RFC 1951 DEFLATE、RFC 1… |
| `cap:png` | `PngError`, `ColorType`, `PngImage` 等 | 纯 CP PNG 图像无损编解码与 Paeth 滤波引… |
| `cap:wav` | `WavError`, `SampleFormat`, `WavAudio` 等 | 纯 CP RIFF/WAVE PCM 音频容器编解码… |
| `cap:bmp` | `BmpError`, `BmpPixelFormat`, `BmpImage` 等 | 纯 CP BMP 位图图像容器编解码与行对齐引擎（支持… |
| `cap:lzw` | `LzwError`, `LzwBitOrder`, `LsbFirst` 等 | 可变位宽 LZW 字典无损压缩与解压引擎（支持 `ca… |
| `cap:gif` | `GifError`, `GifColor`, `DisposalMethod` 等 | 纯 CP GIF87a/GIF89a 静图与多帧动画编… |
| `cap:highway` | `indexOfByte`, `lastIndexOfByte`, `indexOfAnyByte` 等 | 纯 CP `@Vector(32, u8)`/`@Ve… |
| `cap:interchange` | `InterchangeFormat`, `InterchangeError`, `InterchangeKind` 等 | 纯 CP JSON/JSONC/JSON5/TOML/… |
| `cap:unicode` | `UnicodeError`, `isValidUtf8`, `countCodepoints` 等 | 纯 CP RFC 3629 UTF-8/UTF-16… |
| `cap:histogram` | `HistogramError`, `HdrHistogram`, `merge` 等 | 纯 CP HDR 高动态范围延迟直方图、分位统计、EW… |
| `cap:aio` | `ParentDeathWatchdog`, `AioOpKind`, `AioState` 等 | Linux `PR_SET_PDEATHSIG` 父进… |
| `cap:meta` | `isPowerOfTwo`, `nextPowerOfTwo`, `alignUp` 等 | 编译期反射特征探测（适配 Zig 0.17 `@typ… |
| `cap:platform` | `OsKind`, `ArchKind`, `Endianness` 等 | 宿主操作系统、Linux `uname` 真实内核版本… |
| `cap:pkg`（`cap.pkg`/`cap.install`） | `SemverString`, `StringBuf`, `DependencyVersion` 等 | 工业级包管理全栈引擎（直迁 Bun `install/… |
| `cap:oauth2` | `OAuth2Error`, `PkceMethod`, `PkcePair` 等 | 纯 CP RFC 6749/7636 OAuth 2.… |
| `cap:ulid` | `UlidError`, `Ulid`, `fromParts` 等 | 纯 CP Crockford Base32 128-b… |
| `cap:watcher` | `WatchAction`, `WatchEvent`, `WatchFilter` 等 | 纯 CP Linux inotify 文件监控、事件防… |
| `cap:paths` | `PathError`, `PathStyle`, `ParsedPath` 等 | 纯 CP POSIX/Windows 双风格路径解析… |
| `cap:perf` | `PerfClock`, `PerfTimer`, `PerfPhase` 等 | 纯 CP 高分辨率作用域计时、P95/P99 热点聚合… |
| `cap:collections` | `CollectionError`, `BitSet`, `BoundedDeque` 等 | 纯 CP 高性能 BitSet、无堆 BoundedD… |
| `cap:csrf` | `CsrfError`, `CsrfConfig`, `CsrfProtector` 等 | 纯 CP HMAC-SHA256 CSRF 令牌、抗… |
| `cap:wyhash` | `WyhashStateless`, `WyhashStream`, `Wyhash` 等 | 纯 CP Wyhash v4 高速 64-bit 非加… |
| `cap:analytics` | `AnalyticsError`, `DropPolicy`, `PropKind` 等 | 纯 CP 有界环形缓冲遥测收集、背压策略、敏感字段自动… |
| `cap:threading` | `ResetEvent`, `WaitGroup`, `CountDownLatch` 等 | 纯 CP Futex 驱动零堆并发同步原语与泛型互斥保… |
| `cap:base64` | `Base64Variant`, `Base64Error`, `encodedLen` 等 | 纯 CP RFC 4648 Base64/Base64… |
| `cap:libarchive` | `ArchiveFormat`, `ArchiveError`, `ArchiveEntryKind` 等 | 纯 CP 归档魔数探测、Unix Ar、SVR4 CP… |
| `cap:zlib` | `ZlibFormat`, `ZlibLevel`, `ZlibOptions` 等 | 纯 CP RFC 1950 Zlib、RFC 1952… |
| `cap:cose` | `CoseError`, `CoseAlgorithm`, `CoseKeyType` 等 | 纯 CP RFC 9052/9053 COSE_Sig… |
| `cap:webauthn` | `WebAuthnError`, `AuthFlags`, `AttestedCredData` 等 | 纯 CP FIDO2/WebAuthn Passkey… |
| `cap:parquet` | `ParquetError`, `ParquetType`, `ParquetCompression` 等 | 纯 CP Apache Parquet 列式容器读写… |
| `cap:mcp` | `McpError`, `McpCapabilities`, `McpToolDef` 等 | 纯 CP Model Context Protocol… |
| `cap:a2a` | `A2aError`, `TaskState`, `MessageRole` 等 | 纯 CP Agent-to-Agent (A2A) 多… |
| `cap:gossip` | `MemberState`, `MemberInfo`, `GossipUpdate` 等 | 纯 CP Sans-IO SWIM 分布式集群成员发现… |
| `cap:pgwire` | `PgError`, `PgTxStatus`, `PgAuthKind` 等 | 纯 CP PostgreSQL v3.0 Wire P… |
| `cap:quant` | `QuantError`, `ScalarQuantParams`, `Int8Quantized` 等 | 纯 CP AI Embedding 向量量化（Scal… |
| `cap:safetensors` | `SafetensorsError`, `Dtype`, `dtypeSize` 等 | 纯 CP HuggingFace Safetensor… |
| `cap:gguf` | `GGUF_MAGIC`, `GgufError`, `GgufValueType` 等 | 纯 CP GGUF v2/v3 llama.cpp 本… |
| `cap:tensor` | `TensorError`, `Tensor`, `add` 等 | 纯 CP Strided 多维张量视图、广播代数、矩阵… |
| `cap:attention` | `AttnError`, `scaledDotProductAttention`, `groupedQueryAttention` 等 | 纯 CP Transformer SDPA/GQA、无… |
| `cap:onnx` | `OnnxError`, `PbWireReader`, `PbWireWriter` 等 | 纯 CP ONNX ModelProto/GraphP… |
| `cap:dwarf` | `DwarfError`, `DwTag`, `DwAt` 等 | 纯 CP DWARF v4/v5 `.debug_li… |
| `cap:cel` | `CelError`, `CelMapEntry`, `CelValue` 等 | 纯 CP Common Expression Lang… |
| `cap:jq` | `JqError`, `JqTag`, `JqObjEntry` 等 | 纯 CP `jq` JSON 结构化查询、多结果流展开… |
| `cap:otlp` | `OtlpError`, `TraceParent`, `BaggageEntry` 等 | 纯 CP OpenTelemetry OTLP (Tr… |
| `cap:jmespath` | `JmesError`, `JmesValue`, `parseJson` 等 | 纯 CP JMESPath JSON 查询、切片/通配… |
| `cap:capnp` | `CapnpError`, `PointerKind`, `ElementSize` 等 | 纯 CP CapnProto 零拷贝分段消息帧、Str… |
| `cap:xxhash` | `Xxh128`, `xxh32`, `xxh64` 等 | 纯 CP 零堆 xxHash (XXH32/XXH64… |
| `cap:exif` | Transform, Orientation, parseTiff, readJpeg | 纯 CP 零依赖 JPEG APP1/Exif 与大小… |
| `cap:autolink` | AutolinkKind, AutolinkSpan, ScanUrlResult, isListBullet, isListItemMark, isInSet | 纯 CP 零依赖 GFM 宽松 URL/WWW/Ema… |
| `cap:sri` | MAX_DIGEST_LEN, MAX_SRI_ENTRIES, SriError, IntegrityTag, Integrity, IntegrityLis | 零堆分配 W3C SRI §3.3.3 (sha1/s… |
| `cap:thumbhash` | MAX_LEN, ThumbhashError, DecodedImage, encode, decode, approxAspectRatio, averag | Evan Wallace ThumbHash 21–2… |
| `cap:etag` | EntityTag, ParsedETag, ETagListIter, PreconditionResult, isValidEtagChar, isVali | RFC 9110 §8.8.3/§13.1/§13.2… |
| `cap:editorconfig` | matchSectionPattern, IndentStyle, EndOfLine, Charset, EditorConfigProps, resolve | .editorconfig 零分配解析器、花括号/通配… |
| `cap:logfmt` | LogfmtField, LogfmtIter, LogfmtEncoder, getLogfmtValue, getLogfmtInt, getLogfmtB | 结构化 logfmt（key=value）零分配流式解… |
| `cap:slugify` | SlugOptions, deunicodeChar, deunicode, slugifyWithOptions, slugifyWithSep, slugi | 零分配 URL 安全 Slug 生成器与 Latin-… |
| `cap:frontmatter` | FrontmatterKind, FrontmatterSplit, splitFrontmatter, getFrontmatterField | Markdown 文档 YAML (---) / TO… |
| `cap:jsonc` | `JsoncOptions`, `stripJsoncWithOptions`, `stripJsoncWithSpaces` 等 | JSONC 零分配注释/尾逗号剥离器、原地等宽空格替换… |
| `cap:ansi` | `Osc8Link`, `formatOsc8`, `parseOsc8` 等 | ANSI 终端控制序列统一主包（OSC 8 超链接、S… |
| `cap:docker` | `DockerImageRef`, `DockerfileIter` | Docker 镜像引用与 Dockerfile 解析统… |
| `cap:mail` | `Mailbox`, `decodeRfc2047`, `decodeQuotedPrintable` | RFC 5322 邮件地址、RFC 2047 编码字与… |
| `cap:pkg` | `NpmPackageName`, `NpmrcIter`, `PkgExports` 等 | 包管理/NPM 名称/npmrc/exports/ma… |
| `cap:jwt` | `JwtClaims`, `parseJwtClaims` | JWT 声明解析统一主包（同步收敛 `cap:ssh`… |
| `cap:rate` | `Quota`, `RateDecision`, `GcraLimiter` 等 | 工业级 GCRA(`Quota`/`checkAt`/… |
| `cap:pg` | `PgAuth`, `PgCopySasl`, `PgExtendedQuery` 等 | PostgreSQL 线协议全套认证、SASL/COP… |
| `cap:mysql` | `AuthError`, `CapsCapabilities`, `ControlError` 等 | MySQL 线协议全套认证、能力位、握手、预处理语句生… |
| `cap:markdown` | `LineAnalysis`, `MarkdownLink`, `RefDef` | Markdown 行分析、链接与引用定义统一主包（同步… |
| `cap:js` | `JsIdent`, `JsOp`, `UseDirectiveBoundering` 等 | JS 标识符、运算符、外部切片零堆解构绑定 AST 与… |
| `cap:json5` | `Json5TokenKind`, `Json5Token`, `Json5Iter` 等 | 零分配 JSON5 1.0 词法扫描、语法校验与标准… |
| `cap:qpack` | QPACK_NO_INDEX, QpackHeader, QpackClassKind, QpackClass, IntDecodeResult, classi | 吸收自 Bun uws_sys/quic/Header… |
| `cap:h2stream` | H2_MAX_WINDOW_SIZE, H2_DEFAULT_INITIAL_WINDOW, H2_RST_STREAM_FRAME_LEN, H2_WINDO | 吸收自 Bun http/h2_client/Stre… |
| `cap:textstream` | UTF8_REPLACEMENT, isLeadSurrogate, isTrailSurrogate, combineSurrogatePair, encod | 吸收自 Bun runtime/webcore/Tex… |
| `cap:mediaquery` | MediaType, Qualifier, MediaComparison, ColorScheme, ReducedMotion, Orientation,  | 吸收自 Bun css/media_query.cp… |
| `cap:cssmodules` | CssModuleConfig, PatternKind, PatternSegment, Pattern, isValidCssIdent, extractF | 吸收自 Bun css/css_modules.cp… |
| `cap:textdecode` | TextEncoding, DecodeResult, sniffBom, TextDecoder | 吸收自 Bun runtime/webcore/Tex… |
| `cap:bloburl` | BLOB_PREFIX, UUID_STR_LEN, BLOB_URL_MIN_LEN, BlobUuid, ParsedBlobUrl, BlobUrlEnt | 吸收自 Bun runtime/webcore/Obj… |
| `cap:catalog` | CatalogRef, isCatalogProtocol, isValidCatalogName, parseCatalogRef, formatCatalo | 吸收自 Bun install/lockfile/Ca… |
| `cap:byterange` | ByteRange, RangeStatus, RangeResult, RawRangeKind, RawRange, MultiRangeResult, P | 吸收自 Bun runtime/server/Rang… |
| `cap:keyframes` | VendorPrefix, KeyframesNameKind, KeyframesName, SelectorKind, KeyframeSelector,  | 吸收自 Bun css/rules/keyframes… |
| `cap:agent` | `LlmProviderKind`, `LlmRequestConfig`, `LlmDeltaCallback` 等 | 纯 CP 零分配单 Agent 认知与流式执行内核（3… |
| `cap:doc` | `PdfDocument`, `PdfPage`, `PageSize` 等 | 统一文档/办公/出版/日程/联系人/订阅与零堆 RFC… |
| `cap:ml` | `svm.cp`, `knn.cp`, `dtree.cp`, `logreg.cp`, `naivebayes.cp`, `lasso.cp`, `isoto | 统一经典机器学习、聚类、图排序、统计优化、稠密矩阵、语… |
| `cap:media` | `AudioError`, `WavAudio`, `WavFloatAudio` 等 | 统一音视频、容器、字幕、音色库（DLS/SF2）、芯片… |
| `cap:ds` | `MatchKind`, `AhoCorasickOptions`, `AcError` 等 | 统一通用数据结构、空间索引、O(1) SparseSe… |
| `cap:binfmt` | `validateMachoStrict`, `validateCoffStrict`, `validatePcapStrict` 等 | 统一二进制/可执行/列存/序列化/科学数据/剖析文件格… |
| `cap:auth` | `PemBundleIter`, `encodePemStrict`, `decodePemInto` 等 | 统一认证、授权、RBAC/Rego 策略引擎、企业认证… |
| `cap:db` | `serializePortable`, `deserializePortable`, `select` 等 | 统一存储引擎、无上限外部切片全栈 LSM-Tree（C… |
| `cap:web` | `App`, `Request`, `RequestArena` 等 | 统一 Web/API/RPC/HTTP/WS 原生多核… |
| `cap:compiler` | `verifySatModel`, `PrefilterKind`, `Prefilter` 等 | 统一语言前端、表达式/SAT 求解、Anti-ReDo… |
| `cap:devops` | `deb.cp`, `rpm.cp`, `apk.cp`, `dmg.cp`, `iso.cp`, `udf.cp`, `vdi.cp`, `vhd.cp`,  | 统一软件包分发、磁盘镜像、闪存/只读文件系统、引导、灰… |
| `cap:gfx` | `TtcHeader`, `TtfHheaMetrics`, `TtfHorizontalMetrics` 等 | 统一图形渲染、字体排版、GPU 纹理、计算几何/碰撞… |
| `cap:iot` | `can.cp`, `modbus.cp`, `dnp3.cp`, `s7.cp`, `knx.cp`, `ihex.cp`, `srec.cp`, `uf2. | 统一工业自动化、车联网、微控制器固件、零配置设备发现与… |
| `cap:science` | `fasta.cp`, `fastq.cp`, `sam.cp`, `vcf.cp`, `gff.cp`, `bed.cp`, `pdb.cp`, `cif.c | 统一生物信息/基因组学、计算化学/晶体结构、生物医学信… |
| `cap:finance` | `billing.cp`, `money.cp`, `rates.cp`, `ledger.cp`, `formula.cp`, `sheet.cp`, `au | 统一金融计费、多币种外汇、复式记账总账、电子表格公式… |
| `cap:obs` | `LatencyBucketHistogram`, `OtlpSpanRecord`, `OtlpSpanBatch` 等 | 统一可观测性指标、SIEM 与访问日志、CI/静态分析… |
| `cap:cdp` | `CdpError`, `CdpMessageKind`, `CdpRequest` 等 | 零拷贝原生 Chrome DevTools Proto… |
| `cap:mdns` | `MDNS_PORT`, `MdnsError`, `MdnsRecordType` 等 | 纯 CP RFC 6762 mDNS & RFC 67… |
| `cap:harness` | `HarnessError`, `fnv1a64`, `HarnessPhase` 等 | 轻量级纯 CP 通用智能体编排标准库（L1 编排层）：… |
| `cap:bidi` | `BidiError`, `BidiMessageType`, `BidiMessage` 等 | W3C WebDriver BiDi 跨浏览器协议栈与… |
| `cap:task` | `VinylFile`, `TaskFn`, `TaskKind` 等 | CP 原生多线程构建与任务编排引擎：整合 Vinyl… |
| `cap:parallel` | `Task`, `spawn`, `spawn.cpu` 等 | 双轨并发派生（轻量协程池 `spawn` + OS 物… |
| `cap:actor` | `yield`, `receive`, `sleep` 等 | 原生 Actor 信箱运行时辅助 API，与编译器内建… |
| `cap:beam` | `SystemAction`, `PID`, `Message` 等 | BEAM / Nest 分布式调度桥接协议、进程标识… |
| `cap:worker` | `PID` | Worker 并发单元句柄与跨线程 `PID` 标识桥接 |
| `cap:conc` | `CancelToken`, `CancelSource`, `TaskScope` 等 | 100% Pure Safe CP Strict-RA… |
| `cap:verify` | `ProofKind`, `FailureKind`, `StopReason` 等 | 100% Pure Safe CP Strict-RA… |

## 三、 官方 Web 插件生态 (`@web/*`)

共 **34 个**（位于 `packages/@web/*`，`cap add @web/<name>`）：`官方插件包` · ``@web/cors`` · ``@web/security`` · ``@web/jwt`` · ``@web/ratelimit`` · ``@web/logger`` · ``@web/static`` · ``@web/swagger`` · ``@web/multipart`` · ``@web/compress`` · ``@web/cache`` · ``@web/sensible`` · ``@web/pressure`` · ``@web/basic-auth`` · ``@web/sse`` · ``@web/session`` · ``@web/proxy`` · ``@web/cron`` · ``@web/env`` · ``@web/i18n`` · ``@web/oauth2`` · ``@web/graphql`` · ``@web/mcp`` · ``@web/redis`` · ``@web/db`` · ``@web/s3`` · ``@web/rbac`` · ``@web/flags`` · ``@web/webhook`` · ``@web/circuit-breaker`` · ``@web/audit`` · ``@web/html`` · ``@web/trpc`` · ``@web/a2a``

## 四、 官方多租户 AI Agent 平台套件 (`@agent/*`)

共 **43 个**（纯 CP 零 FFI，位于 `packages/@agent/*`，`import { ... } from "@agent/<name>"`，精确导出查 `cap brief @agent/<name>`）：`@agent/a2ui` · `@agent/acp` · `@agent/approval` · `@agent/artifactVault` · `@agent/audit` · `@agent/billing` · `@agent/browser` · `@agent/channel` · `@agent/codeSession` · `@agent/codeWorkspace` · `@agent/contextRouter` · `@agent/cron` · `@agent/docChunker` · `@agent/egressRelay` · `@agent/eval` · `@agent/eventBus` · `@agent/flags` · `@agent/gateway` · `@agent/guardrail` · `@agent/handoff` · `@agent/harness` · `@agent/mcp` · `@agent/memoryGraph` · `@agent/memorySync` · `@agent/modelRouter` · `@agent/oauthVault` · `@agent/promptRegistry` · `@agent/quota` · `@agent/rag` · `@agent/rateShield` · `@agent/rbac` · `@agent/reach` · `@agent/replay` · `@agent/saga` · `@agent/scheduler` · `@agent/schemaGuard` · `@agent/sdk` · `@agent/secrets` · `@agent/skillSandbox` · `@agent/telemetry` · `@agent/toolCache` · `@agent/usageLedger` · `@agent/webhook`

## 五、 生态包分类索引（裸包名 + 原生 C/C++ `@cap/*`，共 2235 包）

> 导入方式：纯 CP 生态包使用原裸包名 `import { ... } from "<name>";`（精确导出查 `cap brief <name>` 或 `packages/<name>/src/index.d.cp`；原生 C/C++ 包使用 `@cap/<name>`；映射注册表见 `packages/registry.json`）。

### 密码学 / 哈希 / 安全 (227)
@cap/cappage-builder, @cap/json-schema, @paralleldrive/cuid2, @sapphire/snowflake, @sindresorhus/fnv1a, accept-header, adler-32, adler2, aes, aes-gcm, aes-gcm-siv, archery, are-we-there-yet, argon2, assert-matches, base64ct, base64id, base64url, bcrypt-pbkdf, bitcoin-hashes, blake2, blake2b-simd, blake3-wasm, borrow-or-share, brorand, bs58, buildcheck, cache-control-parser, cacheable, cacheable-lookup, cacheable-request, cached, chacha20, chacha20poly1305, cheerio-select, chevrotain, chrome-launcher, commander, const-oid, content-security-policy-builder, crc-fast, crc16, crc32c, crc32fast, crc64fast, crc8, crockford-base32, crypto-bigint, crypto-random-string, d3-random, d3-shape, dary-heap, dataloader, der, deranged, derive-getters, derive-new, derive-utils, derive-where, dom-helpers, ecdsa, ecdsa-sig-formatter, ed25519, escape-html, fast-chemail, faster-hex, fastrand, file-entry-cache, find-cache-dir, fletcher, fnv, form-data-encoder, futoin-hkdf, fuzzy-matcher, gix-shallow, graphemer, gzip-header, hashery, he, header-case, headers-polyfill, heck, helmet, help-me, hex, hex-conservative, hex-literal, hex-rgb, hexdump-nodejs, hexf-parse, hi-base32, hkdf, hmac, hmac-drbg, hmac-sha256, html-void-elements, http-digest-client, http-range-header, hyphenate-style-name, inherent, input-otp, iron-webcrypto, js-base64, json-schema-traverse, jwks-rsa, jwt-decode, ksuid, loader-runner, lru-cache, map-cache, matcher, md5, metrics-exporter-prometheus, metro-cache, metro-cache-key, micromark-util-sanitize-uri, minimalistic-crypto-utils, miniz_oxide, morse-decoder, murmur3, mustache, named-placeholders, nanoid, nanorand, nohash-hasher, nth-check, num-order, oid-registry, on-finished, oorandom, ordered-float, ordered-multimap, parse-link-header, password-hash, pathe, pbkdf2, pcg-random, pem, pem-rfc7468, potpack, primal-check, prometheus-client, properties-reader, prosemirror-schema-list, protocol-buffers-schema, pure-rand, query-selector-shadow-dom, quickcheck, rand-isaac, rand-jitter, rand-os, rand_chacha, rand_distr, rand_hc, rand_pcg, rand_xorshift, rand_xoshiro, randexp, randombytes, rdrand, read-cache, renderkid, ripemd, ripemd160, rot13-cipher, rpassword, rustc-hash, rustls-pemfile, sanitize-filename, sanitize-html, scheduled-thread-pool, schema-utils, scrypt, sea-query-binder, seahash, selderee, sha.js, sha1, sha1-checked, sha2, sha256, shallow-clone, shallowequal, sharded-slab, shared-child, shebang-command, shebang-regex, shell-escape, shell-quote, shellexpand, short-uuid, sieve-cache, simd-adler32, simd-helpers, siphash, siphasher, sketches-ddsketch, snowflake, spdx, spdx-correct, spdx-expression-parse, stdin-discarder, string_decoder, structured-headers, subtle, tdigest, text-hex, tiny-keccak, toidentifier, totp-rs, ts-interface-checker, twox-hash, type-check, ulid, uncrypto, unicode-xid, universal-hash, universal-user-agent, uuid-simd, uuidv7, v8-compile-cache-lib, void-elements, wasm-encoder, xmlbuilder2, zbase32, zeroize, zod-to-json-schema

### 压缩 / 归档 / 编解码 (78)
adm-zip, asn1, asn1.js, asn1js, astar, astral-tokio-tar, base-x, base16ct, base36, base62, bincode, bitstream-io, bitvec, brotli, bson, bytemuck, bytes, bytesize, bytestring, chardet, data-encoding, deflate, deflate64, encodeurl, encoding, encoding-rs-io, encoding-sniffer, extract-zip, flate2, google-protobuf, gzip-size, hash-base, html-encoding-sniffer, iconv-lite, layout-base, leb128, libflate, libflate-lz77, lz4_flex, morton-encoding, mqttbytes, msgpackr, msgpackr-extract, multibase, parley, percent-encoding, pnet-base, postcard, pretty-bytes, protobuf-parse, protobuf-support, punycode, quick-protobuf, rle-decode-fast, rstar, ruzstd, serde-cbor, simdutf8, tar, target-lexicon, truncate-utf8-bytes, unbzip2-stream, unicode-id-start, unsigned-varint, unzipper, urlencoding, utf16, utf16_iter, utf8-byte-length, utf8-ranges, utf8-width, utf8-zero, utf8parse, xdg-basedir, zerocopy, zip, zstd, zune-inflate

### 网络 / HTTP / URL / DNS / 协议 (213)
@aws-sdk/util-arn-parser, @cap/agent-sse, @cap/ai-media, @cap/browser-use, @cap/http-wire, @cap/oxipng, @cap/proxyline, @cap/pty-ws, @cap/sqlparser, accept-language-parser, accepts, amazon-s3-uri, amqplib, annotate-snippets, assert, assert-cmd, assert-plus, async-graphql, async-graphql-parser, async-graphql-value, atomic-polyfill, atomically, attohttpc, attr-accept, aws-sign2, aws4, aws4fetch, bare-url, basic-ftp, better-scoped-tls, bimap, bowser, browserslist, busboy, cidr, cidr-tools, clipboard-win, content-disposition, content-type, cookie, cookie-factory, cookie-parser, cookie-signature, cors, crossws, cssesc, data-uri-to-buffer, data-url, decode-uri-component, dns-lookup, dns-packet, dompurify, elliptic, etag, fast-content-type-parse, fast-decode-uri-component, fast-querystring, fast-uri, faye-websocket, file-uri-to-path, filedescriptor, finalhandler, formidable, forwarded, forwarded-parse, fresh, fs-minipass, futures-rustls, geo-uri, get-uri, git-url-parse, gix-url, gpu-descriptor, gpu-descriptor-types, graphql, graphql-client, graphql-introspection-query, graphql-parser, graphql-tag, graphql-ws, hastscript, hosted-git-info, html-url-attributes, http, http-content-range, http-deceiver, http-errors, http-parser-js, http-serde, http-signature, http-status-codes, http-types, http2-wrapper, httpdate, httpmock, https-proxy-agent, humanize-url, io-uring, ip-regex, ipaddr.js, ipconfig, ipnet, is-accessor-descriptor, is-data-descriptor, is-descriptor, is-url, is-windows, is-wsl, js-cookie, jsc-safe-url, line-clipping, local-ip-address, macaddr, magnet-url, matrixmultiply, mdurl, media-typer, mediatype, merge-descriptors, mime-types, mime_guess, minipass, minipass-collect, minipass-fetch, minipass-flush, minipass-pipeline, minipass-sized, mongodb-connection-string-url, more-asserts, multer, multimap, multipart, mysql2, negotiator, normalize-url, nullthrows, pac-proxy-agent, packageurl-js, parseurl, pg-connection-string, prepend-http, presser, proxy-addr, proxy-agent, proxy-from-env, proxy-protocol-js, publicsuffix, qs, querystring, querystringify, range-parser, raw-body, redis, redis-errors, redis-parser, registry-url, relateurl, robots-parser, rss, rustls-pki-types, rustls-webpki, send, send-wrapper, serde_qs, serialize-javascript, serialize-to-javascript, serve-static, set-cookie-parser, similar-asserts, sitemap, skiplist, sql-formatter, sqlformat, sqlstring, sse-stream, ssh-key, standardwebhooks, statuses, strict-uri-encode, strip-ansi, strip-bom, strip-bom-string, strip-final-newline, strip-indent, strip-json-comments, strip-literal, tiny-http, tls-codec, tough-cookie, tower-http, triple-beam, trust-dns-proto, trust-dns-resolver, typetag, ua-parser-js, uds-windows, unicode-script, uriparse, url, url-join, url-parse, url-template, urlpattern, utoipa, utoipa-gen, vary, vscode-uri, web-atoms, webbrowser, websocket-driver, websocket-extensions, whatwg-mimetype, ws

### 路径 / 文件系统 / Glob / 包管理 (116)
@cap/mcp-client, @cap/oxc-resolver, anymatch, bcp-47, braces, camino, chokidar, common-ancestor-path, d3-delaunay, d3-path, delaunator, delegate, delegates, deltae, did-resolver, dunce, env-paths, execa, expand-template, fast-glob, fill-range, find-up, find-up-simple, fs-monkey, fs-set-times, gix-glob, gix-ignore, gix-path, gix-pathspec, gix-tempfile, glob-match, glob-parent, glob-to-regex.js, glob-to-regexp, global-directory, global-dirs, global-modules, global-prefix, globrex, globset, globwalk, ignore, ignore-walk, is-binary-path, is-extglob, is-glob, is-installed-globally, is-path-inside, is-unc-path, jsonpath-plus, jsonpath-rust, locate-path, make-dir, micromatch, minimatch, mkdirp-classic, module-details-from-path, normalize-package-data, normalize-path, normpath, npm-normalize-package-bin, npm-package-arg, npm-run-path, os-paths, os-tmpdir, pac-resolver, parse-svg-path, path-case, path-clean, path-exists, path-is-inside, path-key, path-parse, path-root, path-root-regex, path-slash, path-to-regexp, pathdiff, pathfinding, picomatch, pkg-dir, pkg-types, pkg-up, procfs-core, prosemirror-model, read-pkg, read-pkg-up, relative-path, resolve-from, resolve-pkg-maps, resolve.exports, rimraf, semver, semver-diff, serde-ignored, shlex, svg-pathdata, temp-dir, tempdir, tempy, tiny-skia-path, tinytemplate, tmpl, to-regex-range, tsconfig-paths, typed-path, unc-path-regex, upath, validate-npm-package-license, validate-npm-package-name, walk-up-path, which, wildmatch, xdg-home, xdg-portable, xpath

### CLI / 终端 / ANSI / 日志 (109)
abstract-logging, aho-corasick, ansi-align, ansi-escapes, ansi-html-community, ansi-regex, ansi-styles, argparse, block-padding, boxen, bs-logger, cargo-platform, cargo-toml, chalk, citty, cli-spinners, cli-table3, cli-truncate, cli-width, color-convert, color-eyre, color-name, color-parse, color-spantrace, color-support, color_quant, colorette, colorjs.io, colors, console-api, console-control-strings, console-error-panic-hook, console-log, console-subscriber, css-color-keywords, debug, debugid, dedent, detect-indent, dialoguer, ecolor, enquirer, fast-json-stable-stringify, figures, getopts, gix-hashtable, has-ansi, humansize, hyperloglog, indent-string, indicatif, is-arguments, is-ci, is-executable, is-unicode-supported, keep-a-changelog, kleur, lighthouse-logger, listr2, lodash.isarguments, lodash.truncate, logfmt, logform, loglevel, markdown-table, minimist-options, mri, ora, pad, picocolors, pino, pino-pretty, portable-pty, pretty-env-logger, pretty-error, pretty-format, pretty-ms, progress, prosemirror-tables, quoted-printable, simple-logger, slice-ansi, slog, stable-hash, stable-hash-x, string-argv, string-width, supports-color, syslog, tabled, terminal-link, terminfo, termios, termtree, test-log, text-table, textwrap, topological-sort, unstorage, wezterm-bidi, wezterm-blob-leases, wezterm-color-types, wezterm-dynamic, wezterm-input-types, winston-transport, wrap-ansi, yargs, yargs-parser, yoctocolors-cjs

### 字符串 / 文本 / 正则 / 命名转换 (213)
@cap/html5ever, @cap/icu-segmenter, @cap/icu-segmenter-data, @cap/lightningcss, @cap/minify-html, @cap/patch, @cap/purgecss, @cap/xml5ever, ajv-formats, arcstr, askama_escape, astral-regex, astring, atoi, bare-stream, bstr, bytecount, camel-case, camelcase-css, camelcase-keys, camelize, caseless, change-case, cjs-module-lexer, clean-css, concat-stream, const-str, constant-case, convert_case, cronstrue, css-declaration-sorter, css-in-js-utils, css-line-break, css-select, css-what, csso, cssom, cssparser, cssstyle, d3-format, d3-time-format, damerau-levenshtein, decamelize, decamelize-keys, destr, destroy, diff, diff-sequences, difference, dispatch, dot-case, duplexer, duplexer2, ejs, emoji-regex, es-module-lexer, escape-goat, escape-string-regexp, escape8259, estree-walker, eventsource-stream, extsprintf, fast-json-stringify, fastest-levenshtein, fastrlp, filename-reserved-regex, finl-unicode, format, formatly, fstream, github-slugger, gix-diff, handlebars, has-unicode, hstr, html-escape, html-minifier-terser, html-parse-stringify, html-tags, html-to-text, html2canvas, htmlescape, humanize-string, icss-utils, icu_normalizer, ident_case, imara-diff, inflections, inlinable-string, intl-messageformat, iri-string, is-fullwidth-code-point, is-regexp, isstream, itoa, jaro-winkler, jest-diff, js-levenshtein, json-stringify-safe, kebabcase-keys, kstring, lazy-regex, lexical, lexical-parse-float, lexical-write-float, lodash.difference, lodash.snakecase, lower-case, lz-string, magic-string, markdown-extensions, memchr, metaphone, muggle-string, netstring, no-case, node-html-parser, nom, nom-locate, normalize-line-endings, normalize-range, num-format, oci-distribution, param-case, parse5-htmlparser2-tree-adapter, parse5-parser-stream, pascal-case, pluralize, postcss, postcss-value-parser, pprof-format, property-information, pulldown-cmark-escape, regex, regex-escape, regex-lite, regex-recursion, regex-syntax, registry-auth-token, remove-markdown, repeat-string, retain-mut, ryu, ryu-js, safe-regex, safe-regex2, segment-tree, sentence-case, serde-regex, serde-tokenstream, serde-xml-rs, simplecss, slugify, smartstring, smol_str, snake-case, snakecase-keys, split-on-first, split2, sprintf-js, str-stack, stream-buffers, stream-events, stream-json, stream-shift, streaming-iterator, streamsearch, strength-reduce, strftime, strict-event-emitter, strict-num, string-enum, string-interner, string-similarity, stringify-object, stringprep, strnum, strsim, strtok3, structmeta, strum, supports-unicode, swap-case, systeminformation, test-case, test-case-core, text-segmentation, tinystr, title-case, trim-newlines, uncased, unicase, unicode-bidi, unicode-bidi-mirroring, unicode-bom, unicode-ccc, unicode-general-category, unicode-id, unicode-ident, unicode-linebreak, unicode-normalization-alignments, unicode-properties, unicode-segmentation, unicode-vo, unicode-width, unique-slug, unique-string, unist-util-position-from-estree, upper-case, winnow, xml, xml-name-validator, xmlwriter

### 集合 / 数据结构 / 对象工具 / 数学 (147)
@cap/deep-research, approx, array-back, array-init, array-timsort, arrayvec, async-object-pool, balanced-match, bech32, bigdecimal, bitflags, bloom-filters, bumpalo, clean-stack, clone-deep, clone-response, clru, complex.js, core-maths, cranelift-bitset, crossbeam-queue, cuckoofilter, d3-array, decimal.js, deepmerge-ts, dependency-graph, emath, enum-iterator, enum-map, enumflags2, error-stack-parser, extract-stack, fast-deep-equal, fast-float2, fastbloom, fft.js, filter-obj, fixed, fixed-hash, fixedbitset, float-cmp, float-next-after, float-ord, flru, geo, geohash, geojson, get-value, gix-commitgraph, gix-object, gl-mat3, gl-mat4, gl-matrix, glam, h3, h3o, half, haversine, id-arena, indexmap, iovec, is-plain-obj, is-typedarray, kqueue, lodash, lodash.clonedeep, lodash.debounce, lodash.defaults, lodash.flatten, lodash.get, lodash.groupby, lodash.isequal, lodash.isfunction, lodash.isnil, lodash.isundefined, lodash.memoize, lodash.mergewith, lodash.sortby, lodash.union, lodash.uniq, lru-memoizer, lru-slab, map-obj, match-token, matchit, mathjs, maybe-rayon, mint, nalgebra, ndarray, ngeohash, nibble_vec, num-complex, num-conv, num-integer, num-iter, num-modular, num-rational, num-traits, object-hash, object-inspect, object-is, object-treeify, p-queue, p-settle, petgraph, pixelmatch, polyline, postgres-interval, priority-queue, quadtree_rs, quaternion, queue, quick-lru, radix-ui, radix_trie, ramda, rayon-cond, ringbuf, roaring, rust_decimal, rustfft, s2, serde-big-array, set-value, slab, slotmap, smallvec, stack-trace, stack-utils, stackblur-canvas, stackframe, statrs, thin-vec, throttleit, tinyqueue, tinyvec, toposort, tray-icon, typedarray, typedarray-to-buffer, ucd-trie, uint8array-extras, vec_map, wkt, yocto-queue, zerotrie

### 异步 / 并发 / 限流 / 事件 / 重试 (79)
@cap/async-worker, @cap/lsp-client, @jridgewell/sourcemap-codec, ar-archive-writer, archy, async-attributes, async-fs, async-lock, async-mutex, async-nats, async-net, async-retry, async-sema, async-tungstenite, asynchronous-codec, backoff, block, block-buffer, cap-primitives, cap-std, chrome-trace-event, code-block-writer, component-emitter, convert-source-map, d3-force, d3-hierarchy, dasp-sample, earcut, ee-first, embed-resource, eventemitter2, eventsource-parser, express-rate-limit, fd-lock, fsevents, fslock, generate-function, generic-pool, gix-lock, gix-worktree-state, governor, is-retry-allowed, jest-docblock, jsbarcode, limiter, local-channel, lsp-types, maybe-async, metro-source-map, miow, mitt, node-gyp-build-optional-packages, p-all, p-cancelable, p-defer, p-event, p-finally, p-limit, p-locate, p-map, p-retry, p-timeout, p-try, parse-srcset, perfect-debounce, promise, promise-retry, proper-lockfile, rc9, retry-after, retry-policies, run-async, sourcemap, space-separated-tokens, tree-dump, tree-sitter-language, vte-generate-state-changes, webpack-sources, yup-oauth2

### 配置 / 序列化 / Schema / 校验 / 时间 (115)
@cap/parquet, @cap/wasmtime, ajv, ajv-draft-04, basic-toml, chrono-tz-build, chumsky, class-validator, configstore, constant_time_eq, convert-hrtime, core-affinity, cosmiconfig, cranelift-frontend, cron, cron-parser, cross-env, csv-core, csv-parse, d3-time, date-fns-jalali, disjoint-sets, dotenv, dotenv-expand, emojis-list, enumset, env-home, env_filter, envsubst, fast-csv, fd-package-json, flow-enums-runtime, fontconfig-parser, getenv, gix-config, gix-config-value, gix-date, gix-validate, googleapis-common, humanize-ms, humantime, iban_validate, ini, is-absolute, is-bun-module, is-docker, is-generator-fn, is-module, is-nan, is-network-error, is-node-process, is-number, is-potential-custom-element-name, is-property, is-reference, is-relative, is-what, iso8601, iso8601-duration, jiff-tzdb, jiff-tzdb-platform, js-yaml, jsdoc-type-pratt-parser, json-parse-better-errors, json5, jsonify, jsonparse, jsonpointer, jsonrepair, jsonrpc-core, khronos-api, khronos-egl, lilconfig, load-json-file, load-tsconfig, maybe-uninit, metro-config, metro-minify-terser, metro-runtime, minijinja, moment-timezone, ms, msw, ndjson, one-time, onetime, parse-json, parse-ms, parse_duration, peg-runtime, platforms, postgres-date, proto3-json-serializer, reading-time, resolv-conf, rettime, rfc3339, ron, superjson, sval-json, time-span, timeago.js, toml_edit, toml_writer, tsconfck, type-is, type-map, tzfile, unenv, validator, yaml-ast-parser, yaml-rust2, yup, zod, zod-validation-error

### 原生 C/C++ 高性能引擎绑定 (42)
@cap/cmark, @cap/curl, @cap/dav1d, @cap/dr_libs, @cap/duckdb, @cap/expat, @cap/ffmpeg, @cap/flac, @cap/freetype, @cap/harfbuzz, @cap/libavif, @cap/libsrtp, @cap/libvpx, @cap/libyuv, @cap/llama, @cap/lmdb, @cap/lz4, @cap/mbedtls, @cap/miniaudio, @cap/ogg, @cap/onnx, @cap/openblas, @cap/opencv, @cap/opus, @cap/pdfium, @cap/picohttp, @cap/quickjs, @cap/rnnoise, @cap/sdl3, @cap/snappy, @cap/sodium, @cap/speexdsp, @cap/stb, @cap/treesitter, @cap/usearch, @cap/usrsctp, @cap/utf8proc, @cap/vorbis, @cap/wamr, @cap/whisper, @cap/xxhash, @cap/yyjson

### 其他通用工具包 (896)
@atproto/syntax, @cap/acp, @cap/agent-eval, @cap/agent-memory, @cap/agent-trace, @cap/bimcraft, @cap/biome, @cap/blst, @cap/bom-rfq, @cap/codemode-engine, @cap/datafusion, @cap/diesel, @cap/edge-tts, @cap/host-io, @cap/icu-locale, @cap/icu-locale-data, @cap/kicad, @cap/less, @cap/llm-router, @cap/machine-link, @cap/mdx, @cap/motion, @cap/opentui, @cap/oxfmt, @cap/oxlint, @cap/pano360, @cap/plugin-sdk, @cap/prompt-kit, @cap/repomap, @cap/resvg, @cap/rolldown, @cap/rspack, @cap/rustybuzz, @cap/rvt, @cap/sandbox-policy, @cap/sass, @cap/sculta, @cap/sea-query, @cap/session-tree, @cap/swc, @cap/symphonia, @cap/syntect, @cap/tailwind, @cap/telegram, @cap/tiktoken-lite, @cap/tool-exec, @cap/ui, @cap/ui-host, @cap/usvg, @cap/util-core, @cap/vcs-snapshot, @cap/web-push, @faker-js/faker, @opentelemetry/core, ab-glyph, ab-glyph-rasterizer, abab, abbrev, acme, acorn, actix-router, address, addressparser, agentkeepalive, aggregate-error, ahash, ai, aliasable, aligned, alloca, alloy-primitives, alloy-rlp, ambient-authority, anser, anstyle, anstyle-parse, append-field, aproba, arboard, ark-bn254, ark-ec, ark-poly, arr-union, as-raw-xcb-connection, as-slice, ascii, ascii-canvas, ascii-utils, ascii85, askama, askama-parser, ast-node, at-least-node, auto-bind, av-scenechange, av1-grain, average, avif-serialize, avvio, az, b-spline, badge-maker, bare-os, basic-auth, batch, bb8, beef, before-after-hook, bendy, bezier-easing, binary, binary-extensions, bindings, birpc, bit_field, bitcoin-io, bitfield, bitmaps, bl, blowfish, bn.js, bollard, bollard-buildkit-proto, bollard-stubs, bon, boolean, borsh, boxcar, boyer-moore-magiclen, bplist-parser, buffer-indexof-polyfill, buffers, built, builtin-modules, bvh, bwt, by-address, byte-slice-cast, byte-tools, byte-unit, c12, cadence, call-me-maybe, calver, caniuse-api, cassowary, cast, cbc, ccount, cesu8, cexpr, cfb, character-entities, charenc, chromium-bidi, chunked-transfer, ciborium-ll, class-transformer, class-variance-authority, classcat, clf-parser, cliui, clsx, cluster-key-slot, cmdk, cobs, codepage, codespan-reporting, collapse-white-space, collect-v8-coverage, collection-literals, combine, comment-parser, common-tags, commondir, compare-versions, compiler-builtins, compressible, concurrently, connect, const-fn, conventional-commits-parser, copy-anything, core-detect, core2, count-min-sketch, countme, cpu-features, cpubits, cranelift-bforest, cranelift-control, cranelift-entity, cranelift-isle, cranelift-native, create-hash, create-require, credit-card-type, crelt, crypt, ctr, cty, cursor-icon, curve25519-dalek, cxx, cxx-build, cxxbridge-cmd, cxxbridge-flags, cytoscape, cytoscape-cose-bilkent, cytoscape-fcose, d, d3, d3-axis, d3-chord, d3-contour, d3-dsv, d3-ease, d3-fetch, d3-interpolate, d3-polygon, d3-scale, dashdash, defer-to-connect, define-property, degenerator, depd, deprecation, des, des.js, detect-newline, detect-node, devalue, dezalgo, didyoumean, directories-next, dissimilar, dlib, dlopen2, dlv, dlv-list, docker-credential, doctrine, dom-accessibility-api, dom-converter, dom-query, dom-serializer, domexception, dpi, drizzle-kit, dset, dtor, duct, ecc-jsbn, ego-tree, email_address, embla-carousel, emojilib, ena, enabled, endi, engine.io, engine.io-client, engine.io-parser, enumn, epaint, err-code, errno, errno-dragonfly, error-chain, error-code, error-ex, es6-error, esaxx-rs, escalade, esquery, esutils, ethnum, exit, exit-x, expect-test, expr-eval, express-bearer-token, exr, external-editor, ezing, failure, fake-simd, fast-copy, fast-fifo, fast-redact, fast-socks5, fastq, fault, fax, fd-slicer, fecha, fenwick, fern, field-offset, figment, file-selector, file-type, filelist, filenamify, find-my-way, find-root, findshlibs, flagset, flat, flatted, flow-parser, fn.name, foldhash, font-types, fontdb, fontkit, for-in, formdata-node, fraction.js, from-variant, fs4, fst, functional-red-black-tree, futf, generator, get-own-enumerable-property-symbols, get-port-please, getset, giget, github-from-package, gix, gix-actor, gix-attributes, gix-bitmap, gix-chunk, gix-command, gix-credentials, gix-discover, gix-features, gix-filter, gix-fs, gix-hash, gix-index, gix-negotiate, gix-odb, gix-pack, gix-packetline, gix-prompt, gix-protocol, gix-quote, gix-ref, gix-refspec, gix-revision, gix-revwalk, gix-sec, gix-submodule, gix-trace, gix-transport, gix-traverse, gix-utils, gix-worktree, goblin, google-gax, gpu-allocator, h2, hachure-fill, hamming, handle-thing, has, has-flag, has-value, has-values, hash.js, hashbrown, hashring, hast-util-parse-selector, hdrhistogram, hickory-net, highlight.js, home, hookable, hostile, hot-shots, hpack.js, huffman-compress, hyperdyperid, hyperlocal, ical-generator, ico, icu_locid, idb, idempotency-key, idna, ieee754, if-addrs, if-chain, im, image-size, imagesize, imgref, immer, impl-codec, impl-more, impl-serde, impl-trait-for-tuples, include-dir, index-to-position, indoc, inferno, instability, interpolate-name, interpolator, interpret, invariant, io-close, io-extras, isbn, istanbul-lib-coverage, istextorbinary, iterare, itertools, jake, jju, joycon, jpeg-js, js-beautify, js-tokens, jsbn, jsep, jsesc, jspdf, jsprim, kafkajs, kalman-filters, kalmanjs, kasuari, katex, kdbush, keyboard-types, keyring, khroma, kiddo, kind-of, kmp, konst, kuler, kysely, lab, lalrpop, language-tags, launch-editor, ldapjs, leac, lebe, lerp, levn, libm, libphonenumber-js, libsecp256k1, libsecp256k1-core, libsecp256k1-gen-ecmult, libsecp256k1-gen-genmult, libtest-mimic, light-my-request, line-column, linebreak, link-cplusplus, linked-hash-set, linkify-it, linkifyjs, linkme, litemap, litrs, local-pkg, local-waker, loom, loop9, lopdf, lowlight, luhn, lunr, lzma-rs, lzma-rust2, mac, mac-address, macro-rules-attribute, mailto-link, malloc-buf, marked, marky, maxminddb, maybe-owned, md-5, memfd, memfs, memmap, memmem, merlin, methods, metro, metro-file-map, metro-symbolicate, metro-transform-plugins, metro-transform-worker, micromap, miette, mimalloc, mlly, mnemonist, mockito, monostate, monotone-chain-convex-hull, moo, morgan, motion, moving-averages, muda, multiaddr, multihash, multiversion-no-op, munge, naga, nan, napi-build-utils, natord, natural-compare, nb, needle, neli, net2, netlink-packet-core, netlink-packet-route, netlink-proto, netmask, nice-try, nkeys, no-std-compat, no-std-io2, no-std-net, node-abi, node-abort-controller, node-emoji, node-gyp, node-pid-controller, nodemailer, nodrop, noise, nonempty, nonzero-ext, nopt, npm, nuid, number_prefix, numeral, numpy, nypm, oauth4webapi, ob1, obuf, ofetch, ohash, oneshot, onig, oniguruma-parser, oniguruma-to-es, open, openapi3-ts, opener, openid-client, opentelemetry, opentelemetry-api, optionator, os-info, ouroboros, outvariant, owned-ttf-parser, p521, page-size, palette, papergrid, parity-scale-codec, parry2d, parry3d, parse-display, parse-passwd, parse-zoneinfo, parse5, parseley, pear, peg, pep440_rs, performance-now, perlin-noise, phf_generator, phonenumber, pid, pidtree, pkcs1, pkcs5, pkcs8, playwright, plist, plotters-svg, png-js, point-in-polygon, points-on-curve, pollster, poly1305, polycool, postgres, postgres-protocol, postgres-types, potential_utf, powerfmt, pprof, prebuild-install, predicates, prettier, procfs, prodash, profiling-procmacros, prom-client, prosemirror-changeset, prosemirror-commands, prosemirror-dropcursor, prosemirror-gapcursor, prosemirror-state, prosemirror-transform, prosemirror-view, proto-list, prr, psl, psl-types, pulp, pumpify, puppeteer, pvtsutils, pvutils, qified, qoi, quansync, quickselect, quinn-proto, quote-use, r2d2, radsort, raf, rancor, rangemap, rapidhash, rav1e, ravif, read-fonts, reborrow, recharts-scale, rechoir, recursive, redent, reed-solomon-erasure, referencing, regalloc2, regress, rehype, remeda, remove-accents, remove-trailing-separator, rend, requires-port, resp, responselike, rfc6979, rfd, rlp, rmcp, rmpv, roarr, robust, robust-predicates, rocksdb, romans, rope-sequence, rou3, roughjs, rrule, rs_merkle, rtoolbox, rust-embed, rust-embed-utils, rw, safemem, safetensors, salsa20, saxes, scraper, scratch, scroll, sct, sea-bae, sealed, sec1, seccompiler, select-hose, selfsigned, sentry, serde-aux, serde-fmt, serde-nanos, serde-plain, serde-test, serdect, seroval, seroval-plugins, server-only, server-timing, sfv, shortid, signatory, simba, simd-cesu8, similar, simple-concat, simple-get, simple-plist, simple-statistics, simple-swizzle, simplify-js, sized-chunks, skrifa, slash, smart-buffer, smart-default, smawk, snap, snow, socket.io, socket.io-adapter, socket.io-parser, soketto, sort-keys, soundex-code, soup3, sparkly, sparse-bitfield, spiffe, spinning-top, spirv, spki, splines, spm-precompiled, sqids, srvx, ssf, ssri, standard-as-callback, standback, stemmer, stomp, stubborn-fs, stubs, style-mod, stylehacks, stylis, subtitle, suffix, supertest, supports-hyperlinks, sval, sval-buffer, sval-dynamic, sval-fmt, sval-ref, sval-serde, svg-parser, svgo, svgtypes, swr, symbol-observable, symbolic-common, symbolic-demangle, symlink, sys-info, sys-locale, system-deps, tabbable, taffy, take-mut, tapable, terser, test-exclude, testcontainers, testcontainers-modules, thingies, thousands, thread-id, throat, through2, thunky, tikv-jemalloc-ctl, tiny-skia, tiny-warning, tinybench, titleize, to-buffer, to-fast-properties, token-types, tokenizers, tonic, touch, transpose, traverse, trough, trybuild, ts-morph, tunnel, tweetnacl, twoway, type, typed-query-selector, typify, uc.micro, ufo, uid, uluru, uname, unflatten, unic-char-property, unic-char-range, unic-common, unic-langid, unic-ucd-ident, unic-ucd-version, unique-filename, unique-names-generator, unist-util-remove-position, unist-util-visit, unit-prefix, unreachable, untrusted, unty, urn-lib, use-isomorphic-layout-effect, utf-8, utf-types, util, utila, uuencode, v-frame, value-bag-serde1, value-bag-sval2, vcard, vergen, verror, version-compare, vfile-location, vfile-message, victor, virtue, vscode-languageserver, vscode-languageserver-protocol, vscode-languageserver-textdocument, vte, vtparse, w3c-keyname, warning, wasmprinter, wast, wat, wbuf, wcag-contrast, web-namespaces, webdriver, webpki-roots, webview2-com, weezl, wide-align, widest-line, wildcard, window-vibrancy, winsafe, words-count, wordwrap, wyhash, x509-cert, xcursor, xkeysym, xorf, y18n, y4m, yallist, yamux, yn, yoga-layout, youch, youch-core, z85, zigzag
