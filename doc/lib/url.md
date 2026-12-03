# CP 标准库：WHATWG URL 解析、查询参数与百分号编码手册 (`cap:url`)

> 参考来源：`/data/dev/bun/src/url/url.cp`, `/data/dev/bun/docs/guides/util/file-url-to-path.mdx`, `/data/dev/bun/docs/guides/util/path-to-file-url.mdx` | 吸收日期：2026-11-22

## 一、 架构总览与设计准则

`cap:url` 是 CP 语言官方内置的工业级 URL 解析与 URI 编解码标准库，全量对标并吸收自 Bun 原生 URL 运行时实现（`/data/dev/bun/src/url/url.cp`）。

```text
┌────────────────────────────────────────────────────────────────────────┐
│                        CP 用户层应用 (Application)                      │
├───────────────────────────────────┬────────────────────────────────────┤
│     WHATWG URL 解析引擎 (URL)     │   查询参数容器 (URLSearchParams)   │
│  protocol / scheme / username     │  双轨存储: 64 项栈内联 + 动态堆扩容 │
│  password / host / hostname / port│  get / getAll / set / append       │
│  pathname / search / hash / origin│  delete / sort / getDecoded        │
├───────────────────────────────────┼────────────────────────────────────┤
│   零分配查询分词器 (Scanner)       │  RFC 3986 百分号编解码 (Percent)   │
│  流式单遍状态机产出 ScanResult     │  encodeComponentToBuf / decodeToBuf│
└───────────────────────────────────┴────────────────────────────────────┘
```

### 1. 模块文件拓扑与谱系来源

`lib/url/` 下所有源文件第 1 行均严格标记上游 Bun 源码来源：

| 文件路径 | 上游谱系注释 | 核心职责 |
| :--- | :--- | :--- |
| `lib/url/url.cp` | `// Source: /data/dev/bun/src/url/url.cp` | WHATWG 规范 `URL`（别名 `Url`）结构体、组件拆解、特殊协议识别与路径归一化 |
| `lib/url/url_.cp` | `// Source: /data/dev/bun/src/url/url.cp` | 底层字符串切片搜索、IPv4/IPv6 地址判定、Localhost 识别与端口号安全解析原语 |
| `lib/url/searchParams.cp` | `// Source: /data/dev/bun/src/url/url.cp` | `URLSearchParams`（别名 `SearchParams` / `Query`）双轨查询参数表与 `Scanner` 零分配分词器 |
| `lib/url/query.cp` | `// Source: /data/dev/bun/src/url/url.cp` | 查询参数子模块聚合重导出入口 |
| `lib/url/percent.cp` | `// Source: /data/dev/bun/src/url/url.cp` | `PercentEncoding`（别名 `Percent`）RFC 3986 URI 组件百分号编解码器 |
| `lib/url/index.cp` | `// Source: /data/dev/bun/src/url/url.cp` | `cap:url` 标准库对外统一导出入口 |

---

## 二、 WHATWG URL 解析器内存布局与组件拆解

### 1. 零拷贝切片视图内存布局

`URL` 解析器采用**原位切片引用（In-situ Slice Referencing）**设计：输入字符串 `href` 中的各个组件均直接以零拷贝切片（`string` / `[]const u8`）指向原输入缓冲区的对应偏移区间，无需为每个字段单独分配堆内存：

```text
https://admin:s3cr3t@api.example.com:8443/v2/models/chat?stream=true&temp=0.7#response
└──┬──┘ └─┬─┘ └──┬─┘ └──────┬──────┘ └┬─┘└──────┬──────┘└─────────┬─────────┘└───┬───┘
protocol  │   password   hostname    port    pathname          search           hash
("https:")│          └─────────┬────────┘
       username              host ("api.example.com:8443")
scheme: "https"      origin: "https://api.example.com:8443"
```

### 2. URL 核心字段与方法说明

- **组件字段**：
  - `href`: 原始完整 URL 字符串
  - `protocol`: 带冒号的协议名（如 `"https:"`、`"http:"`、`"file:"`、`"s3:"`）
  - `scheme`: 不带冒号的纯协议方案名（如 `"https"`、`"http"`）
  - `username` / `password`: 认证凭据（无凭据时为 `""`）
  - `host`: 主机名与显式端口（如 `"api.example.com:8443"` 或 `"[::1]:9090"`）
  - `hostname`: 纯主机名（IPv6 保留方括号，如 `"[::1]"`）
  - `port`: 显式端口字符串（未指定时为 `""`）
  - `pathname` / `path`: 路径部分（默认 `"/"`）
  - `search`: 带前导 `?` 的查询字符串（如 `"?stream=true&temp=0.7"`）
  - `hash`: 带前导 `#` 的片段标识符（如 `"#response"`）
  - `origin`: 规范化源（如 `"https://api.example.com:8443"`，`file://` 协议为 `"null"`）
  - `searchParams`: 自动解析的 `URLSearchParams` 实例
- **辅助判定与提取方法**：
  - `getPort(): u16?`：解析显式端口为 `u16`（无显式端口或非法时返回 `null`）
  - `getPortAuto(): u16`：返回显式端口，若未指定则自动回退至协议默认端口（HTTPS -> `443`，HTTP -> `80`）
  - `isHTTP()` / `isHTTPS()` / `hasHTTPLikeProtocol()` / `isFile()` / `isS3()` / `isBlob()` / `isUnix()`
  - `isIPAddress()` / `isLocalhost()`
  - `hostWithPath()`：返回不含尾随斜杠的 `host + pathname`
  - `s3Path()`：针对 `s3://bucket/key?query#hash` 提取纯 `"bucket/key"`
  - `URL.joinNormalize(out, prefix, dirname, basename, extname)`：栈上零分配归一化拼接 URL 路径

---

## 三、 `URLSearchParams` (`SearchParams` / `Query`) 查询参数操作

`URLSearchParams` 采用**双轨混合存储架构**：
1. **栈内联快路径**：内部预置 `entries: [64]QueryParam` 静态数组。对于参数数量 `<= 64` 的绝大多数 HTTP 请求，即使传入 `null` 分配器也能完成完整的 `parse`、`get`、`getAll`、`set`、`append`、`delete`、`sort` 与 `toString` 操作，实现 **100% 零堆分配**。
2. **动态扩容路径**：当参数超过 64 项且提供了 `Allocator` 时，自动平滑迁移至堆内存切片并按 2 倍几何级数扩容。

---

## 四、 `PercentEncoding` (`Percent`) RFC 3986 编码规范

严格遵循 **RFC 3986 Section 2.3** URI 组件百分号编码规范：
- **未保留字符集（Unreserved Characters）**：`ALPHA` (`A-Z`, `a-z`)、`DIGIT` (`0-9`)、`'-'`、`'.'`、`'@'` 之外的 `'_'`、`'~'` 原样保留；
- **保留与特殊字符**：全部编码为大写 `%XX` 十六进制序列（例如空格 `' '` -> `"%20"`，`'/'` -> `"%2F"`，`'@'` -> `"%40"`）；
- **表单兼容解码（`plus_as_space`）**：`decodeToBuf(input, true, out)` 或 `decodeQuery(input, out)` 支持将 `application/x-www-form-urlencoded` 中的 `'+'` 自动还原为空格 `' '`。

---

## 五、 完整代码示例

```typescript
import {
    URL,
    Url,
    URLSearchParams,
    SearchParams,
    Scanner,
    PercentEncoding,
    Percent,
} from "cap:url";
const std = @import("std");

pub fn demoUrlAndQuery(): !void {
    const alloc = std.heap.page_allocator;

    // =========================================================================
    // 1. 解析完整 WHATWG URL
    // =========================================================================
    let u = URL.parse(
        "https://agent:token99@cluster.internal:8443/v1/tasks/run?env=prod&tag=ai&tag=gpu#logs",
        alloc
    )?;
    defer u.deinit();

    // 组件提取
    // u.protocol   => "https:"
    // u.scheme     => "https"
    // u.username   => "agent"
    // u.password   => "token99"
    // u.host       => "cluster.internal:8443"
    // u.hostname   => "cluster.internal"
    // u.port       => "8443"
    // u.getPort()  => 8443
    // u.pathname   => "/v1/tasks/run"
    // u.search     => "?env=prod&tag=ai&tag=gpu"
    // u.hash       => "#logs"
    // u.origin     => "https://cluster.internal:8443"

    // =========================================================================
    // 2. 操作 URLSearchParams / SearchParams
    // =========================================================================
    // 读取单值与同名多值
    const env_val = u.searchParams.get("env"); // "prod"
    let tags: [4]string = undefined;
    const tag_count = u.searchParams.getAll("tag", tags[0..4]); // 2 ("ai", "gpu")

    // 独立解析与修改查询参数
    let sp = SearchParams.parse("?z=last&a=first&m=mid", null);
    sp.set("a", "updated");
    sp.append("b", "second");
    sp.delete("m");
    sp.sort(); // 按键名原地字典序排序

    let qs_buf: [128]u8 = undefined;
    const serialized = sp.toString(&qs_buf);
    // serialized => "a=updated&b=second&z=last"

    // =========================================================================
    // 3. RFC 3986 百分号编解码 (PercentEncoding / Percent)
    // =========================================================================
    let enc_buf: [128]u8 = undefined;
    const enc_len = Percent.encodeComponentToBuf("user@domain.com/path?q=1 2", &enc_buf);
    // enc_buf[0..enc_len] => "user%40domain.com%2Fpath%3Fq%3D1%202"

    let dec_buf: [128]u8 = undefined;
    const dec_len = Percent.decodeToBuf("hello+world%21", true, &dec_buf);
    // dec_buf[0..dec_len] => "hello world!"
}
```

---

## 六、 与 Web 标准 `URL` / Bun API 对照表

| 功能特性 | Web 标准 (`URL` / `URLSearchParams`) | Bun (`bun/src/url/url.cp`) | CP 标准库 (`cap:url`) |
| :--- | :--- | :--- | :--- |
| **解析 URL** | `new URL(input)` | `URL.parse(input)` | `URL.parse(input, alloc)` / `URL.parseSlice(input)` / `URL.parseWithBase(input, base, alloc, buf)` |
| **相对路径与点段归并** | `new URL(rel, base)` | `URL.resolve` / `normalizePath` | `URL.resolve(base, rel, out)` / `URL.normalizePath(path, out)` / `url.format(out)` / `url.formatOrigin(out)` |
| **协议提取** | `url.protocol` (`"https:"`) | `url.protocol` / `url.displayProtocol()` | `url.protocol` (`"https:"`) / `url.scheme` (`"https"`) / `url.displayProtocol()` |
| **认证信息** | `url.username` / `url.password` | `url.username` / `url.password` | `url.username` / `url.password` |
| **主机与端口** | `url.host` / `url.hostname` / `url.port` | `url.host` / `url.hostname` / `url.port` | `url.host` / `url.hostname` / `url.port` |
| **数值端口推导** | `Number(url.port) \|\| defaultPort` | `url.getPort()` / `url.getPortAuto()` | `url.getPort()` (`u16?`) / `url.getPortAuto()` (`u16`) |
| **路径、查询与锚点** | `url.pathname` / `url.search` / `url.hash` | `url.pathname` / `url.search` / `url.hash` | `url.pathname` / `url.search` / `url.hash` |
| **S3 路径提取** | *需手动截取* | `url.s3Path()` | `url.s3Path()` |
| **查询参数解析与操作** | `new URLSearchParams(str)` | `QueryStringMap.init(alloc, str)` | `URLSearchParams.parse(str, alloc)` / `setUnique` / `hasValue` / `deleteValue` / `clear` / `toEncodedString` |
| **零分配流式扫描** | *不支持* | `Scanner.init(str)` -> `scanner.next()` | `Scanner.init(str)` -> `scanner.next()` |
| **查询参数排序** | `params.sort()` | *不支持原地排序* | `params.sort()` |
| **URI 组件编码** | `encodeURIComponent(str)` | `PercentEncoding.encode` | `PercentEncoding.encodeComponentToBuf(str, out)` / `PercentEncoding.encodeComponent(str, alloc)` |
| **URI 组件解码** | `decodeURIComponent(str)` | `PercentEncoding.decode(Writer, writer, str)` | `PercentEncoding.decodeToBuf(str, plus_as_space, out)` / `PercentEncoding.decodeAlloc(str, plus_as_space, alloc)` |

---

## 七、 上游 Bun 行为契约与边界注意事项

1. **特殊协议（Special Schemes）与默认端口省略**：
   - 对标 WHATWG URL 标准与 Bun `src/url/url.cp`，`http` (80)、`https` (443)、`ws` (80)、`wss` (443)、`ftp` (21) 为特殊协议；当 URL 未显式声明端口时 `url.port` 为空切片，`url.getPortAuto()` 自动推导对应默认端口，非特殊协议默认端口返回 `0`。
2. **零拷贝视图生命周期与原位切片**：
   - `URL.parseSlice(input)` 返回的 `protocol`、`hostname`、`pathname`、`search`、`hash` 等字段均为指向原始 `input` 缓冲区的零拷贝子切片，调用方须确保 `input` 在 `URL` 使用期间保持有效；需要跨作用域持久化时应使用 `URL.parse(input, alloc)`。
3. **IPv6 字面量与 Localhost 判定边界**：
   - IPv6 主机名保留方括号（如 `[::1]`），端口解析严格校验 `0..65535` 范围并拒绝前导垃圾字符或溢出；`file://` URL（如 `file:///path/to/file.txt`）的主机部分为空字符串且路径以 `/` 起始，配合 `cap:path` 可安全完成路径规范化。
4. **`URLSearchParams` 编码差异（`+` 与 `%20`）**：
   - `application/x-www-form-urlencoded` 场景（查询串）中 `+` 解码为空格（`PercentEncoding.decodeToBuf(str, true, out)`），而通用 URI 路径组件（RFC 3986）中 `+` 保持字面量（`plus_as_space = false`），空格编码为 `%20`。
5. **高吞吐零分配查询扫描**：
   - 在高频 HTTP 路由与网关场景下，优先使用 `Scanner.init(query_str)` 流式迭代提取键值对，避免构造完整 `URLSearchParams` 容器带来的临时内存开销。

---

## 八、 Wave 32 工业级安全加固与 `cap:simd` 加速（对标 `servo/rust-url` MIT/Apache-2.0）

`lib/url/url.cp` 与 `lib/url/percent.cp` 已对照 `servo/rust-url`（MIT/Apache-2.0）及 WHATWG URL Standard 完成工业级安全边界加固与 `cap:simd` 16/32-lane 向量化加速，同时保持 100% 向后兼容。

### 1. 新增零堆严格校验与归一化 API

| 符号 | 所在文件 | 说明 |
| :--- | :--- | :--- |
| `URL_MAX_LEN` (`65536`) / `URL_MAX_HOST_LEN` (`255`) | `lib/url/url.cp` | URL 64 KiB 与主机名 255 字节硬上限防护 |
| `isValidUrlStrict(input)` / `URL.isValidStrict(input)` | `lib/url/url.cp` | 零堆严格 WHATWG URL 校验：拒绝控制字符/空白、非法 scheme、超限端口、未闭合/畸形 IPv6、非法主机字符与畸形 `%XX` |
| `isValidHostStrict(host)` / `isValidIPv4Strict(host)` / `isValidIPv6Strict(host)` | `lib/url/url.cp` | 完整移植 `rust-url` IPv6 状态机（含 `::` 压缩与嵌入 IPv4）、严格点分四段 IPv4（拒绝前导零）与 WHATWG Forbidden Host Code Points 防护 |
| `isValidPortStrict(port)` / `normalizeDefaultPort(scheme, port)` / `getDefaultPortForScheme(scheme)` / `isSpecialScheme(scheme)` | `lib/url/url.cp` | 端口 `0..65535` 溢出拒绝与 Special Scheme 默认端口归一化（`http:80`, `https:443`, `ws:80`, `wss:443`, `ftp:21`） |
| `normalizeUrlPath(path, is_special, out)` / `URL.normalizeUrlPath` | `lib/url/url.cp` | 零堆路径规范化：完整处理 `.`、`..`、`%2e`、`%2e%2e` 等目录穿越混淆，并在 Special Scheme 下执行 `\` -> `/` 归一化 |
| `percentDecodeStrict(input, out)` / `PercentEncoding.decodeStrict` / `isValidPercentEncoding(input)` | `lib/url/percent.cp` | 严格百分号校验与解码：拒绝截断 `%`/`%2`、非法十六进制 `%ZZ`/`%2G` 与输出缓冲不足 |
| `simdFindUrlDelimiter(input)` / `simdFindPathDelimiter(input, is_special)` / `PercentEncoding.findNextPercent(input)` | `lib/url/url.cp`, `lib/url/percent.cp` | `cap:simd` 16/32-lane 向量化分隔符（`'/'`, `'?'`, `'#'`, `':'`）与 `'%'` 快扫热路径 |

### 2. 安全边界与 SIMD 验证

- **回归与 Fuzz 套件**：`cap/test/testUrlRustRefSuite.cp` 覆盖基础解析、IPv6/IPv4/域名/端口严格边界、点段与 `%2e%2e` 目录穿越归一化、特殊协议反斜杠归一化、严格百分号解码、`cap:simd` 与标量 0 差异对拍，以及 1,500 组确定性 PRNG 畸形输入 Fuzz（0 panic / 0 OOB / 0 死循环）。

---

## 16-Lane SIMD URI 快速解码与 Query 查找 (`cap:url/fastDecode` — `lib/url/fastDecode.cp`)

基于 `@Vector(16, u8)` 的零堆分配 URI 百分号快速解码引擎（同时在 `cap:web` 中向后兼容 re-export）：

- `fastDecodeUriComponent(input, out_buf): usize?`：16 字节块快路径跳过纯 ASCII 段，严格校验 `%XX` 十六进制转义（保留 `+` 原样）；
- `fastDecodeFormComponent(input, out_buf): usize?`：`application/x-www-form-urlencoded` 语义（`+` 解码为空格）；
- `fastDecodeUriComponentOpts(input, out_buf, plus_as_space): usize?`
- `parseQueryPair(segment): QueryPair`、`findQueryParamDecoded(query, target_key, out_buf): usize?`（支持编码后的 Key 与 Value 零堆查找解码）。

---

## 九、 RFC 2397 Data URL 增强解析与容错编解码 (`lib/url/dataUrl.cp`)

`lib/url/dataUrl.cp` 提供零堆分配、16-lane `@Vector(16, u8)` SIMD 加速的 `data:` URL 解析、MIME 参数提取与容错编解码能力，并在 `cap:url` 统一导出。

### 1. 数据结构与公开 API

| 符号 | 签名 | 说明 |
| :--- | :--- | :--- |
| `DataUrlParam` | `struct { pub name: []const u8, pub value: []const u8 }` | 单个 `name=value` MIME 参数键值视图（自动剥离首尾空白与可选双引号） |
| `DataUrl` | `struct { pub mime_type: []const u8, pub data: []const u8, pub is_base64: bool }` | 解析后的 `data:[<mediatype>][;base64],<data>` 零拷贝切片视图 |
| `DataUrl.parse` / `parseDataUrl` | `(url: []const u8): DataUrl?` | 按 WHATWG Fetch / RFC 2397 解析 `data:` URL，大小写无关识别尾随 `;base64` 标记 |
| `DataUrl.effectiveMimeType` | `(): []const u8` | 返回有效 MIME 字符串；缺省时回退 `"text/plain;charset=US-ASCII"` |
| `DataUrl.essence` | `(): []const u8` | 返回纯 `type/subtype`（去除 `;` 后的参数），缺省或以 `;` 开头时返回 `"text/plain"` |
| `DataUrl.getParam` | `(name: []const u8): ([]const u8)?` | ASCII 大小写无关按名提取 MIME 参数（自动去引号；媒体类型省略时 `"charset"` 返回 `"US-ASCII"`） |
| `DataUrl.charset` | `(): ([]const u8)?` | `getParam("charset")` 快捷方法 |
| `DataUrl.params` | `(out: []DataUrlParam): usize` | 批量提取全部 `key=value` 参数至外部切片并返回写入条数 |
| `DataUrl.decodePayload` | `(out: []u8): ([]const u8)?` | 自动执行百分号解码及可选 Base64 解码（含 `%` 混合转义的 Base64 载荷先解转义再解 Base64） |
| `percentDecode` | `(input: []const u8, out: []u8): ([]const u8)?` | 16-lane SIMD 快路径容错百分号解码（遇到非法或截断的 `%` 序列原样保留） |
| `base64Decode` / `base64Encode` | `(src: []const u8, out: []u8): ([]const u8)?` | 容错 Base64 解码（自动跳过 ASCII 空白并校验填充位置）与标准 Base64 编码 |
| `encodeBase64DataUrl` | `(mime_type, payload, out): ([]const u8)?` | 编码为 `data:<mime>;base64,<b64>` |
| `encodePercentDataUrl` | `(mime_type, text, out): ([]const u8)?` | 16-lane SIMD 加速编码为百分号转义 `data:<mime>,<escaped>` |
| `encodeShortestDataUrl` | `(mime_type, payload, out): ([]const u8)?` | 自动对比百分号与 Base64 编码长度并输出更短形式 |

### 2. CP 使用示例

```cp
import { DataUrl, DataUrlParam, parseDataUrl, encodeShortestDataUrl } from "cap:url";

pub fn demoDataUrl() {
    if (d := parseDataUrl("data:text/html;charset=\"utf-8\";version=1;base64,PGgxPkhpPC9oMT4=")) {
        const essence = d.essence();       // "text/html"
        const cs = d.charset();            // "utf-8"
        let plist: [4]DataUrlParam = undefined;
        const n = d.params(plist[0..]);    // 2: charset=utf-8, version=1
        let raw_buf: [64]u8 = undefined;
        const body = d.decodePayload(raw_buf[0..]); // "<h1>Hi</h1>"
        _ = essence; _ = cs; _ = n; _ = body;
    }

    let out_buf: [128]u8 = undefined;
    const short_url = encodeShortestDataUrl("text/plain", "hello world", out_buf[0..]);
    _ = short_url;
}
```

---

## 十、 Public Suffix List (PSL)、eTLD+1 与 SameSite 边界引擎 (`lib/url/site.cp`)

`lib/url/site.cp` 提供纯 CP 零堆分配的 Public Suffix List (PSL) 查询、可注册域名（eTLD+1）提取、Schemeful Site 序列化与跨站/同站（SameSite）安全边界判定引擎。

### 1. 内置规则表与优先级

- **`MULTI_SUFFIXES: [390][]const u8`**：按字典序排列的 390 条多级公共后缀（涵盖 ICANN 国家级二级/三级后缀如 `co.uk`、`com.cn`、`nsw.edu.au`，以及主流私有托管后缀如 `github.io`、`vercel.app`、`pages.dev`、`workers.dev`、`s3.amazonaws.com` 等）。
- **`WILDCARD_SUFFIXES: [26][]const u8`**：26 条通配符规则（`*.x`，如 `ck`、`kawasaki.jp`、`compute.amazonaws.com`）。
- **`EXCEPTION_RULES: [8][]const u8`**：8 条例外规则（`!x`，如 `www.ck`、`city.yokohama.jp`），遵循 PSL 规范具有最高匹配优先级。
- 全部规则均采用 ASCII 大小写无关二分查找，无堆内存分配。

### 2. 公开函数签名

| 函数签名 | 说明 |
| :--- | :--- |
| `isMultiSuffix(suffix: []const u8): bool` | 查询是否为内置 390 条多级公共后缀之一 |
| `isWildcardSuffix(suffix: []const u8): bool` | 查询是否为内置 26 条通配后缀基域之一 |
| `isExceptionRule(domain: []const u8): bool` | 查询是否命中内置 8 条 `!` 例外规则 |
| `isIpHost(host: []const u8): bool` | 判断主机名是否为 IPv4 或 IPv6 字面量 |
| `publicSuffixLength(labels: []const []const u8): usize` | 计算域名标签数组对应的公共后缀标签数（综合例外/多级/通配规则） |
| `isPublicSuffix(domain: []const u8): bool` | 判断域名本身是否即为公共后缀（IP 字面量与例外域名返回 `false`） |
| `publicSuffix(host: []const u8): ([]const u8)?` | 提取主机的公共后缀切片（如 `"www.bbc.co.uk"` -> `"co.uk"`） |
| `registrableDomain(host: []const u8): ([]const u8)?` | 提取可注册域名 eTLD+1（如 `"a.user.github.io"` -> `"user.github.io"`，`"sub.www.ck"` -> `"www.ck"`；IP/单标签/裸后缀返回 `null`） |
| `siteKey(host: []const u8): []const u8` | 返回站点键：可用时返回 eTLD+1，否则回退 `host` 本身（兼容 IP 与 `localhost`） |
| `sameSiteHosts(host_a: []const u8, host_b: []const u8): bool` | 基于 eTLD+1 比较两个主机名是否同站（大小写无关） |
| `schemefulSite(url_str: []const u8, out_buf: []u8): ([]const u8)?` | 计算并序列化 Schemeful Site（如 `"https://example.com"`；自动将 `ws:`/`wss:` 归一化为 `http:`/`https:` 并解包最多 4 层 `blob:`；不透明源返回 `null`） |
| `sameSite(url_a: []const u8, url_b: []const u8, schemeful: bool): bool` | 按现代浏览器 SameSite 语义比较两个 URL |
| `isSameSite(url_a: []const u8, url_b: []const u8): bool` | 默认 Schemeful SameSite 判定（协议 + eTLD+1 均须匹配） |
| `isSameSiteSchemeless(url_a: []const u8, url_b: []const u8): bool` | 忽略 `http`/`https` 协议差异的同站判定 |
| `isCrossSite(url_a: []const u8, url_b: []const u8): bool` | 跨站边界判定（`!isSameSite(url_a, url_b)`） |

### 3. CP 使用示例

```cp
import {
    registrableDomain,
    publicSuffix,
    schemefulSite,
    isSameSite,
    isCrossSite,
} from "cap:url";

pub fn demoSiteAndPsl() {
    const etld1 = registrableDomain("api.shop.bbc.co.uk"); // "bbc.co.uk"
    const suf = publicSuffix("sub.www.ck");                // "ck" (命中 !www.ck 例外规则)

    let site_buf: [64]u8 = undefined;
    const site = schemefulSite("wss://cdn.app.example.com:8443/live", site_buf[0..]);
    // site => "https://example.com"

    const same = isSameSite("https://a.example.com/1", "https://b.example.com/2"); // true
    const cross = isCrossSite("https://a.github.io/", "https://b.github.io/");     // true (github.io 为公共后缀)
    _ = etld1; _ = suf; _ = site; _ = same; _ = cross;
}
```

---

## 十一、 WHATWG `URLPattern` 路由匹配引擎 (`lib/url/pattern.cp` / `cap:url/pattern`)

`lib/url/pattern.cp`（同时通过 `cap:url` 与 `cap:url/pattern` 导出）提供纯 CP 零堆分配的 [WHATWG URLPattern Standard](https://urlpattern.spec.whatwg.org/) 实现，支持针对 `protocol` / `username` / `password` / `hostname` / `port` / `pathname` / `search` / `hash` 八大 URL 组件的模式编译、匹配测试与命名分组提取。

### 1. 支持的模式语法

- 命名捕获组：`:id`、`:category`
- 通配符与量词：`*`、可选 `?`、重复 `+` / `*`
- 显式分组：`{:sub.}?example.com`
- 正则分组：`(\d+)`、`:id(\d+)`、分支选择及 `ignoreCase` 选项
- 基准 URL（`baseURL`）继承与默认端口归一化

### 2. 核心类型与方法

| 符号 / 方法 | 说明 |
| :--- | :--- |
| `URLPattern` | 编译后的多组件 URL 模式结构体（含 `protocol`..`hash` 与 `ignore_case` 字段） |
| `URLPattern.fromString(pattern, base_url): URLPattern?` | 从构造字符串（及可选 `base_url`）编译 `URLPattern` |
| `URLPattern.fromStringOpts(pattern, base_url, opts): URLPattern?` | 带 `URLPatternOptions`（如 `ignore_case`）的构造字符串编译 |
| `URLPattern.fromInit(init): URLPattern?` | 从 `URLPatternInit` 字典编译 `URLPattern` |
| `URLPattern.fromInitOpts(init, opts): URLPattern?` | 从 `URLPatternInit` 与 `URLPatternOptions` 编译 `URLPattern` |
| `pat.testUrl(input, base_url): bool` / `pat.test(...)` / `pat.matches(...)` | 测试给定 URL 字符串是否匹配模式 |
| `pat.exec(input, base_url): URLPatternResult?` | 执行匹配并返回各组件捕获结果（`res.pathname.get("id")` 等） |
| `pat.execInit(init)` / `pat.testInit(init)` | 直接对 `URLPatternInit` 字典执行匹配或测试 |
| `pat.hasRegExpGroups(): bool` | 判断是否包含正则捕获组 |
| `URLPatternInit` / `URLPatternOptions` / `URLPatternResult` / `URLPatternComponentResult` / `URLPatternGroup` | 配置与匹配结果数据结构（`MAX_GROUPS` 静态容量上限，零堆分配） |
| `parseAbsoluteUrl` / `parseUrlComponents` / `parseConstructorString` | 底层 URL 组件与构造字符串解析辅助函数 |

### 3. CP 使用示例

```cp
import { URLPattern, URLPatternInit } from "cap:url/pattern";
// 也可直接从 "cap:url" 导入: import { URLPattern } from "cap:url";

pub fn demoUrlPattern() {
    const pat = URLPattern.fromString("https://*.example.com/books/:category/:id?page=:page#sec", null).?;
    if (pat.testUrl("https://api.example.com/books/sci-fi/42?page=3#sec", null)) {
        const res = pat.exec("https://docs.example.com/books/rust/99?page=7#sec", null).?;
        const cat = res.pathname.get("category"); // "rust"
        const id = res.pathname.get("id");        // "99"
        _ = cat; _ = id;
    }

    const opt_pat = URLPattern.fromInit(URLPatternInit{ pathname: "/users/:id?" }).?;
    _ = opt_pat.testUrl("https://example.com/users/42", null); // true
}
```
