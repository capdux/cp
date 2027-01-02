# CP 标准库：全栈压缩、归档与校验和子系统开发与使用手册 (`cap:pack`)

> 参考来源：`/data/dev/bun/docs/runtime/archive.mdx`, `/data/dev/bun/src/{zlib,zstd,brotli,libarchive}/` | 吸收日期：2026-11-22

## 一、 架构总览与设计哲学

`cap:pack`（在包管理器中同时兼容映射为 `cap:compress`）是 CP 语言官方内置的**工业级无损数据压缩、流式解压、零拷贝归档（Tar / PKZIP）与完整性校验和（CRC32 / Adler32）**全栈标准库。模块完整吸收自 Bun（`/data/dev/bun/src/zlib/`、`/data/dev/bun/src/zstd/`、`/data/dev/bun/src/brotli/`、`/data/dev/bun/src/libarchive/`），并针对 CP 强类型、确定性内存安全与零动态链接依赖进行了深度重构。

```text
┌────────────────────────────────────────────────────────────────────────────────────────┐
│                              CP 业务与运行时层 (Application)                            │
├───────────────────────────┬─────────────────────────────┬──────────────────────────────┤
│   多算法无损压缩引擎       │     零拷贝归档容器引擎       │     完整性校验和与协商引擎    │
│  • Gzip / Zlib / Deflate  │  • POSIX.1-1988 USTAR Tar   │  • IEEE 802.3 CRC-32         │
│  • Zstandard (RFC 8478)   │    TarHeader / TarReader    │  • RFC 1950 Adler-32         │
│  • Brotli (RFC 7932)      │  • PKZIP Local / Central    │  • CompressionFormat 协商    │
│  • RleCodec 游程编码      │    ZipEocd / ZipReader      │  • CompressBoundEstimator    │
├───────────────────────────┴─────────────────────────────┴──────────────────────────────┤
│             流式分块管道与帧描述符零拷贝视图 (GzipStream / ZstdFrameHeader / BrotliHeader)│
├────────────────────────────────────────────────────────────────────────────────────────┤
│     底层静态内联引擎 (vendor/zlib libz.a + _codecs.cp / _archive.cp + Zig std.compress)│
└────────────────────────────────────────────────────────────────────────────────────────┘
```

### 核心设计准则

1. **零动态库依赖（Zero `.so` / `.dylib` Dependency）**：
   - Zlib / Gzip / Deflate 由 `vendor/zlib` 高性能静态库（`libz.a`）直接内联入产物二进制，不依赖宿主操作系统的 `libz.so.1`。
   - 压缩上界计算（`CompressBoundEstimator`）、帧头解析（`GzipHeader`、`ZstdFrameHeader`、`BrotliHeader`）、归档解析（`TarReader`、`ZipReader`）与校验和（`Crc32`、`Adler32`）均为 100% 纯 CP 原生算术实现，零外部 FFI 开销。
2. **零拷贝归档遍历（Zero-Copy Archive Views）**：
   - `TarReader` 与 `ZipReader` 直接在内存切片上通过游标推进并返回零拷贝视图（`TarEntryView`、`ZipEntryView`），不触发任何堆分配或二次内存拷贝。
3. **HTTP 内容编码原生协同**：
   - `CompressionFormat.fromAcceptEncoding()` 原生支持按 `zstd > br > gzip > deflate` 优先级自动协商最优 HTTP `Accept-Encoding` 算法。

---

## 二、 模块文件拓扑与来源映射

| 模块文件 | 核心职责 | 上游吸收来源 |
| :--- | :--- | :--- |
| `lib/pack/index.cp` | `cap:pack` / `cap:compress` 统一导出门面 | `/data/dev/bun/src/zlib/` & `/data/dev/bun/src/libarchive/` |
| `lib/pack/gzip.cp` | 纯 CP RFC 1951 Deflate/Inflate + RFC 1950 Zlib + RFC 1952 Gzip 引擎（对标 `Frommi/miniz_oxide` 加固：零 C/FFI 依赖、`inflateRawWithLimit`/`inflateRawInto`/`inflateWithLimit`/`gunzipWithLimit`/`parseGzipHeader`/`parseZlibHeader`、完整 FEXTRA/FNAME/FCOMMENT/FHCRC 与串联多成员 Gzip、16-lane SIMD） | `/data/dev/bun/src/zlib/zlib.cp` & `Frommi/miniz_oxide` (MIT/Apache-2.0/Zlib) |
| `lib/pack/zstd.cp` | RFC 8478 Zstandard 帧头解析（`ZstdFrameHeader`）、压缩上界与编解码接口 | `/data/dev/bun/src/zstd/zstd.cp` |
| `lib/pack/brotli.cp` | RFC 7932 Brotli 完整纯 CP 编解码引擎（对标 `dropbox/rust-brotli` 加固：`brotliDecompress` / `brotliDecompressInto` / `brotliDecompressWithLimits` / `brotliCompress` / `brotliCompressInto` + 16-lane SIMD LZ77/块搬运） | `/data/dev/bun/src/brotli/brotli.cp` & `dropbox/rust-brotli` (BSD-3-Clause/MIT) |
| `lib/pack/_brotliDict.cp` | RFC 7932 122KB 静态字典、4 模式字面量上下文查表与 121 种词变换表（内部模块） | RFC 7932 Appendix A / §7.1 / §8 |
| `lib/pack/tar.cp` | POSIX.1-1988 USTAR / GNU Tar 512B 块编解码（`TarHeader`）与零拷贝读取器（`TarReader`，对标 `alexcrichton/tar-rs` 加固：unsigned/signed 双校验和兼容、GNU Base-256 >8GB 与负值编码、16-lane SIMD 全零块检测与校验和累加） | `/data/dev/bun/src/libarchive/libarchive.cp` & `alexcrichton/tar-rs` (MIT/Apache-2.0) |
| `lib/pack/tarPax.cp` | POSIX.1-2001 PAX (`'x'` / `'g'`) & GNU (`'L'` / `'K'`) 安全归档读写器（`PaxTarWriter` / `PaxTarReader`、`cap:simd` 加速 `validateArchivePath` 与硬链接越界拦截） | `cp/lib/pack/tarPax.cp` & `alexcrichton/tar-rs` (MIT/Apache-2.0) |
| `lib/pack/zip.cp` | 工业级 PKZIP (APPNOTE 6.3.x) 归档解析、安全校验与解压引擎（对标 `zip-rs/zip2` MIT 加固：16-lane SIMD 反向 EOCD 定位支持最长 65535B 注释、ZIP64 Extra Field `0x0001` 与 EOCD/Locator、ZipSlip 路径穿越防线 `isSafeZipEntryPath`/`sanitizeZipEntryPath`、CD/LFH 一致性校验 + Data Descriptor `bit 3`、`extractEntryWithLimit` 上限与 CRC32 校验） | `/data/dev/bun/src/libarchive/` & `zip-rs/zip2` (MIT) |
| `lib/pack/zipWriter.cp` | PKWARE APPNOTE 6.3.10 内存/流式 ZIP 归档写入器（`ZipWriter` / `ZipCompressionMethod`） | `cp/lib/pack/zipWriter.cp` (PKWARE APPNOTE 6.3.10) |
| `lib/pack/magic.cp` | 归档与压缩容器魔数嗅探器（`ArchiveSniffer` / `ArchiveMagicFormat`）与 MIME / 扩展名映射 | `cp/lib/pack/magic.cp` (Format Sniffer) |
| `lib/pack/checksum.cp` | IEEE 802.3 `Crc32` 与 RFC 1950 `Adler32` 流式增量及单次校验器 | `/data/dev/bun/src/zlib/` & IEEE 802.3 / RFC 1950 specs |
| `lib/pack/_codecs.cp` | Zlib / Zstd / Brotli C-FFI 声明、状态枚举与 `CompressBoundEstimator` | `/data/dev/bun/src/zlib/zlib.cp`, `brotli.cp`, `zstd.cp` |
| `lib/pack/_archive.cp` | Libarchive C-FFI 类型、格式常量与状态码绑定 | `/data/dev/bun/src/libarchive/` |
| `lib/pack/native.cp` | 基于 Zig `std.compress` 的原生纯静态解压桥接器 | `/data/dev/bun/src/zlib/` & Zig `std.compress` |

---

## 三、 六大核心组件详解与代码示例

### 1. Zlib / Gzip / Deflate 压缩与流式管道

> 📘 **专项深度文档**：关于 Zlib / Gzip 状态机内部细节、`windowBits` 驱动机制与扩容策略，请同时参阅同目录下的专项手册 [`docs/pack/zlib.md`](./zlib.md)。

支持 **RFC 1952 (Gzip)**、**RFC 1950 (Zlib)** 与 **RFC 1951 (Raw Deflate)** 三种标准容器格式，已重构为 **100% 纯 CP 零 C/FFI 依赖引擎**（对标 `Frommi/miniz_oxide` MIT/Apache-2.0/Zlib 加固）：

- **安全边界与上限防护**：Stored 块 `LEN ^ NLEN == 0xFFFF` 校验、Fixed/Dynamic Huffman 过度订阅（`OverSubscribedHuffman`）与不完整码表（`IncompleteHuffman`）拦截、32KB 滑动窗口越界距离拒绝、RFC 1950 Zlib `CM==8 / CINFO<=7 / mod-31 / FDICT` 与 Adler-32 校验、RFC 1952 Gzip 完整 `FEXTRA`/`FNAME`/`FCOMMENT`/`FHCRC`、串联多成员 Gzip 流及 CRC32/ISIZE 精确校验；
- **新增带上限与零堆 API**：`GzipError`（含 `OutOfMemory`）、`GzipHeaderInfo`、`ZlibHeaderInfo`、`GzipHeader.parseFull`、`parseGzipHeader`、`parseZlibHeader`、`inflateRawWithLimit`、`inflateRawInto`、`inflateWithLimit`、`gunzipWithLimit`、`DEFAULT_MAX_OUTPUT_SIZE`、`GZIP_FRESERVED`；
- **零泄漏 Allocator 注入 + Strict-RAII 解压 API（返回 `cap:col` `OwnedBytes`，自动 `~init()` 零泄漏）**：
  - `inflateAlloc(alloc: std.mem.Allocator, src: []const u8): OwnedBytes ! GzipError`
  - `inflateAllocWithLimit(alloc: std.mem.Allocator, src: []const u8, max_out: usize): OwnedBytes ! GzipError`
  - `gunzipAlloc(alloc: std.mem.Allocator, src: []const u8): OwnedBytes ! GzipError`
  - `gunzipAllocWithLimit(alloc: std.mem.Allocator, src: []const u8, max_out: usize): OwnedBytes ! GzipError`（全程使用注入分配器，多成员 Gzip 原地直解无临时缓冲，在 `DebugAllocator`/`testing.allocator` 下保证 0B 泄漏）；
- **16-lane `@Vector(16, u8)` SIMD 加速内核**：`inflateCopyStoredSimd`（Stored 块搬运）、`inflateCopyMatchSimd`（`dist == 1` `@splat` RLE + `dist >= 16` 16-lane 块拷贝）与 `deflateMatchLenSimd`（Deflate 匹配长度扩展），与标量参考保持 0 字节差异；
- **100% 向后兼容 API**：单发极速 API（`gzip` / `gunzip` / `deflate` / `inflate` / `deflateRaw` / `inflateRaw`）与分块流式管道（`GzipStream` / `GunzipStream` / `DeflateStream` / `InflateStream`）：

```typescript
import {
    gzip,
    gunzip,
    deflate,
    inflate,
    deflateRaw,
    inflateRaw,
    GzipHeader,
    GzipStream,
    GunzipStream,
} from "cap:pack";

pub fn demoZlibAndGzip() {
    const raw = "High-performance CP Gzip & Zlib compression engine.";

    // 1. 单发 Gzip 压缩与解压 (RFC 1952)
    const gz_bytes = gzip(raw, 6);
    if (hdr := GzipHeader.parse(gz_bytes)) {
        @print("Gzip OS flag: {d}, mtime: {d}\n", hdr.os, hdr.mtime);
    }
    const restored_gz = gunzip(gz_bytes).?;

    // 2. 单发 Zlib Deflate (RFC 1950) 与 Raw Deflate (RFC 1951)
    const zlib_bytes = deflate(raw, 6);
    const restored_zlib = inflate(zlib_bytes).?;

    const raw_deflate = deflateRaw(raw, 6);
    const restored_raw = inflateRaw(raw_deflate).?;

    // 3. 分块流式 Gzip 压缩与解压管道
    let comp = GzipStream.create(6).?;
    const c1 = comp.write("Chunk #1: Streaming payload ");
    const c2 = comp.write("Chunk #2: Final payload.");
    const c_end = comp.finish();

    let decomp = GunzipStream.create().?;
    const d1 = decomp.write(c1);
    const d2 = decomp.write(c2);
    const d3 = decomp.write(c_end);
    const d_end = decomp.finish();
}
```

---

### 2. Zstandard (`Zstd` / `ZstdFrameHeader` — RFC 8478)

`lib/pack/zstd.cp` 提供 RFC 8478 标准帧头解析器 `ZstdFrameHeader`（支持魔数校验、Skippable 可跳过帧识别、单段模式 `single_segment`、滑动窗口大小 `window_size`、字典 ID `dictionary_id`、校验和标志 `content_checksum` 以及 1/2/4/8 字节可变长原始尺寸 `content_size` 提取）与 `Zstd` 门面：

```typescript
import {
    Zstd,
    ZstdFrameHeader,
    ZSTD_MAGIC,
    ZSTD_DEFAULT_CLEVEL,
} from "cap:pack";

pub fn demoZstd() {
    // 1. 压缩上界预估（纯算术，零 C 依赖）
    const max_len = Zstd.bound(4096);
    const ffi_bound = Zstd.compressBound(4096);
    @print("4KB 数据 Zstd 压缩缓冲区上界: {d} 字节\n", max_len);

    // 2. 构造或接收 RFC 8478 Zstandard 帧头并执行零拷贝元数据解析
    // 帧结构: Magic(28 B5 2F FD) + FHD(0x64: SingleSegment=1, Checksum=1, FCS_Flag=1 -> 2字节FCS) + FCS(0x0100 -> 256+256=512)
    let frame: [7]u8 = [0x28, 0xB5, 0x2F, 0xFD, 0x64, 0x00, 0x01];

    if (ZstdFrameHeader.isZstdHeader(frame[0..7])) {
        if (hdr := ZstdFrameHeader.parse(frame[0..7])) {
            @print("Zstd 帧头长度: {d}, 原始解压后尺寸: {d}\n", hdr.header_size, hdr.content_size);
        }
    }

    // 3. 快速提取解压后体积（用于预分配内存）
    const decomp_size = Zstd.findDecompressedSize(frame[0..7]);
}
```

---

### 3. Brotli (`brotliDecompress` / `brotliDecompressInto` / `Brotli` / `BrotliHeader` — RFC 7932)

`lib/pack/brotli.cp`（配合内部字典表 `lib/pack/_brotliDict.cp`）提供 **100% 纯 CP、零外部依赖的完整 RFC 7932 Brotli 解压引擎**，支持 `WBITS`（10..24）、多 Meta-Block、Metadata 跳过块、未压缩直通块、Simple/Complex Canonical Huffman 前缀码、4 模式精确字面量上下文查表（LSB6/MSB6/UTF8/Signed）、Context Map（RLE + 逆 MTF）、4-entry 距离环形缓存与短码、重叠 LZ77 后向复制，以及完整 122KB RFC 7932 静态字典与 121 种词变换，适用于 HTTP `Content-Encoding: br`（`q=0..11`）响应解压：

- `brotliDecompress(allocator: std.mem.Allocator, compressed: []const u8): []u8 ! BrotliError`（默认安全上限：16MiB 窗口 / 64MiB 输出；16-lane SIMD LZ77/块拷贝加速）
- `brotliDecompressWithLimits(allocator: std.mem.Allocator, compressed: []const u8, max_window_bytes: usize, max_output_bytes: usize): []u8 ! BrotliError`
- `brotliDecompressInto(compressed: []const u8, out: *[]u8): usize ! BrotliError`（直接写入外部缓冲区，零输出堆分配，缓冲区不足时返回 `BrotliError.OutputBufferTooSmall`）
- `brotliCompress(allocator: std.mem.Allocator, input: []const u8): []u8 ! BrotliError` / `brotliCompressInto(input: []const u8, out: *[]u8): usize ! BrotliError`（纯 CP RFC 7932 无损编码器）
- `Brotli.decompress` / `Brotli.decompressWithLimits` / `Brotli.decompressInto` / `Brotli.compress` / `Brotli.compressInto`（面向对象门面别名）

```typescript
import {
    Brotli,
    BrotliMode,
    BrotliHeader,
    BrotliEncoderOptions,
    BrotliDecoderOptions,
    brotliDecompress,
    brotliDecompressInto,
    BROTLI_DEFAULT_QUALITY,
    BROTLI_DEFAULT_WINDOW,
} from "cap:pack";

pub fn demoBrotli(alloc: std.mem.Allocator, br_body: []const u8) {
    // 1. 完整 RFC 7932 解压（分配器版本，适配 HTTP Content-Encoding: br）
    if (plain := brotliDecompress(alloc, br_body) catch null) {
        defer alloc.free(plain);
        @print("Brotli 解压成功: {d} 字节\n", plain.len);
    }

    // 2. 零输出堆分配解压至外部切片
    let out_buf: [4096]u8 = [0; 4096];
    let out_slice: []u8 = out_buf[0..];
    if (n := brotliDecompressInto(br_body, &out_slice) catch null) {
        @print("Brotli 写入外部切片: {d} 字节\n", n);
    }

    // 3. 预估 Brotli 压缩输出缓冲区上界与帧头解析
    const bound_len = Brotli.bound(8192);
    const ok_q = Brotli.isValidQuality(BROTLI_DEFAULT_QUALITY);
    const ok_w = Brotli.isValidWindowBits(BROTLI_DEFAULT_WINDOW, false);
    if (bhdr := BrotliHeader.parse(br_body)) {
        @print("Brotli 窗口位数 WBITS = {d}, is_last = {}\n", bhdr.window_bits, bhdr.is_last);
    }
}
```

---

### 4. POSIX.1-1988 USTAR Tar 归档引擎 (`TarHeader` / `TarReader` / `TarEntryView`)

`lib/pack/tar.cp` 提供符合 POSIX.1-1988 USTAR 规范的 512 字节块编解码器 `TarHeader` 与内存零拷贝归档迭代器 `TarReader`：

- 自动计算与验证 8 字节八进制 ASCII 头部校验和（将偏移 `148..156` 视为 ASCII 空格 `' '`），并同时兼容标准无符号与历史有符号校验和（`TarHeader.verifyChecksum` / `computeSignedChecksum`）；
- 支持标准八进制与 **GNU Base-256 二进制扩展编码**（`TarHeader.parseNumeric` / `parseSignedNumeric`），支持 >8GB 文件尺寸与负时间戳；
- **16-lane SIMD 加速**：`TarHeader.isZeroBlockSimd`（`@Vector(16, u8)` `@reduce(.Or, acc)`）、`TarHeader.computeChecksumSimd`（`@Vector(16, u16)` `@reduce(.Add, v16)`）、`TarHeader.copyPayloadSimd` 以及 `cap:simd` 预扫 `validateArchivePath`；
- **`PaxTarReader` 全格式支持**：兼容 PAX 局部扩展头（`'x'`）、PAX 全局扩展头（`'g'`：`path` / `linkpath` / `size` / `mtime` / `uid` / `gid`）、GNU LongName (`'L'`) / LongLink (`'K'`)，并在严格模式下拦截 TarSlip、硬链接越界与 NUL 字节；
- **回归测试套件**：`cap/test/testPackTarRustRefSuite.cp`（覆盖 `alexcrichton/tar-rs` 样本、USTAR/PAX/Global PAX/GNU LongName/Base-256/signed checksum、TarSlip 全变体、16-lane SIMD 0 差异对拍及 1,300 组 PRNG Fuzz）。

```typescript
import {
    TarHeader,
    TarReader,
    TarTypeFlag,
    TAR_BLOCK_SIZE,
} from "cap:pack";

pub fn demoTarArchive() {
    // 分配 3 个 512 字节块：1 个文件头块 + 1 个数据块 + 1 个全零结束块
    let archive: [1536]u8 = [0; 1536];
    const content = "package = \"cap:pack\"\nversion = \"1.0.0\"\n";

    // 1. 编码 512 字节 USTAR 头部
    const encoded_ok = TarHeader.encodeHeader(
        archive[0..512],
        "cap.toml",
        content.len as u64,
        0o644,
        1700000000,
        TarTypeFlag.Regular as u8,
    );

    // 2. 写入文件内容至第 2 个块 (512..512+content.len)
    @memcpy(archive[512 .. 512 + content.len], content);

    // 3. 使用 TarReader 零拷贝遍历归档条目
    let reader = TarReader.init(archive[0..1536]);
    while (entry := reader.next()) {
        @print("Tar 条目: {s}, 大小: {d}, 常规文件: {}\n",
            entry.name, entry.size, entry.isRegularFile());
        // entry.data 是直接指向 archive 内部切片的零拷贝视图
    }
}
```

---

### 5. PKZIP 归档与零拷贝读取器 (`ZipLocalHeader` / `ZipCentralHeader` / `ZipEocd` / `ZipReader`)

`lib/pack/zip.cp` 实现了完整的 PKZIP 二进制规范结构：

- **`ZipLocalHeader`** (`0x04034b50`, 30 字节)：支持单步编码带 CRC-32 校验的完整本地文件条目（`encodeEntry`）与解析；
- **`ZipCentralHeader`** (`0x02014b50`, 46 字节)：中央目录文件头编解码，记录条目属性与本地头部偏移 `local_header_offset`；
- **`ZipEocd`** (`0x06054b50`, 22 字节)：中央目录结束记录，支持 `findInBuffer()` 从缓冲区末尾向后扫描定位 EOCD；
- **`ZipReader` & `ZipEntryView`**：零拷贝顺序遍历 ZIP 条目并内置 `entry.verifyCrc()` 完整性校验；
- **`ZipArchive` / `ZipCdIter` / `ZipCdEntry`（对标 `zip-rs/zip2` MIT 加固）**：
  - **反向 EOCD 定位**（`findEocdOffsetSimd` / `findEocdOffsetScalar`）：16-lane `@Vector(16, u8)` 加速反向扫描，支持最长 `65535B` 归档注释，严格无溢出校验 `cd_offset + cd_size <= eocd_offset`，拦截多卷（`UnsupportedMultiDisk`）与伪造条目数；
  - **ZIP64 完整支持**（`parseZip64ExtraField` / `Zip64Fields`）：支持 `0xFFFF` / `0xFFFFFFFF` 占位符从 Extra Field `0x0001` 与 ZIP64 EOCD/Locator 提取 64-bit 尺寸与偏移；
  - **安全防护三板斧**：
    1. **路径遍历防护**（`isSafeZipEntryPath` / `sanitizeZipEntryPath` + `cap:simd` `Simd.indexOfAny4` 预扫）：拦截 `..`、绝对路径 `/` / `\`、Windows 盘符 `:` 与 NUL 字节；
    2. **CD/LFH 一致性校验**：核验方法、文件名与非 Data Descriptor (`bit 3`) 条目的 CRC32 与尺寸，拦截加密条目（`EncryptedEntry`）；
    3. **解压上限与 CRC32 校验**（`extractEntry` / `extractEntryWithLimit`）：Stored 路径使用 16-lane SIMD `copyStoredSimd` 搬运，Deflate 路径调用 `inflateRawWithLimit`，统一校验 IEEE CRC32。
- **回归测试套件**：`cap/test/testPackZipRustRefSuite.cp`（覆盖 Python `zipfile` 与 `zip-rs/zip2` 真实归档、ZIP64、ZipSlip 全变体、HeaderMismatch、CRC32 单比特篡改、输出上限、16-lane SIMD 0 差异对拍及 1,300 组 PRNG Fuzz）。

```typescript
import {
    ZipLocalHeader,
    ZipCentralHeader,
    ZipEocd,
    ZipReader,
    Crc32,
    ZIP_METHOD_STORE,
} from "cap:pack";

pub fn demoZipArchive() {
    let zip_buf: [512]u8 = [0; 512];
    const file_name = "hello.txt";
    const payload = "Hello PKZIP Zero-Copy Archive!";

    // 1. 编码 Local File Entry (30 字节头 + 文件名 + 数据载荷)
    const entry_len = ZipLocalHeader.encodeEntry(zip_buf[0..256], file_name, payload);

    // 2. 编码 Central Directory Header (46 字节 + 文件名)
    const cd_offset = entry_len;
    const chdr = ZipCentralHeader{
        compression_method: ZIP_METHOD_STORE,
        crc32: Crc32.checksum(payload),
        compressed_size: payload.len as u32,
        uncompressed_size: payload.len as u32,
        name_len: file_name.len as u16,
        local_header_offset: 0,
    };
    const cd_hdr_len = chdr.write(zip_buf[cd_offset .. cd_offset + 46]);
    @memcpy(zip_buf[cd_offset + 46 .. cd_offset + 46 + file_name.len], file_name);
    const cd_total_len = cd_hdr_len + file_name.len;

    // 3. 编码 22 字节 End of Central Directory (EOCD)
    const eocd_offset = cd_offset + cd_total_len;
    const eocd = ZipEocd{
        entries_on_disk: 1,
        total_entries: 1,
        central_dir_size: cd_total_len as u32,
        central_dir_offset: cd_offset as u32,
    };
    const eocd_len = eocd.write(zip_buf[eocd_offset .. eocd_offset + 22]);
    const total_zip_len = eocd_offset + eocd_len;

    // 4. 从二进制流尾部反向查找 EOCD
    if (found_eocd := ZipEocd.findInBuffer(zip_buf[0..total_zip_len])) {
        @print("ZIP 归档总条目数: {d}, 中央目录偏移: {d}\n",
            found_eocd.total_entries, found_eocd.central_dir_offset);
    }

    // 5. 使用 ZipReader 零拷贝读取条目并校验 CRC32
    let reader = ZipReader.init(zip_buf[0..total_zip_len]);
    if (entry := reader.next()) {
        @print("读取文件: {s}, 内容: {s}, CRC校验通过: {}\n",
            entry.name, entry.data, entry.verifyCrc());
    }
}
```

---

### 6. 校验和引擎 (`Crc32` / `Adler32`)

`lib/pack/checksum.cp` 提供两种工业标准校验和算法的**单发极速计算**与**流式分块增量更新**：

- **`Crc32`**：IEEE 802.3 标准多项式 `0xEDB88320`（用于 Gzip 帧尾、PKZIP 条目校验、以太网帧校验）。标准向量 `"123456789"` 输出 `0xCBF43926`。
- **`Adler32`**：RFC 1950 Zlib 标准模数 `65521`（用于 Zlib Deflate 帧尾校验）。标准向量 `"Wikipedia"` 输出 `0x11E60398`。

```typescript
import { Crc32, Adler32 } from "cap:pack";

pub fn demoChecksums() {
    // 1. 单次计算
    const crc_val = Crc32.checksum("123456789");       // 0xCBF43926
    const adler_val = Adler32.checksum("Wikipedia");   // 0x11E60398

    // 2. 流式增量更新与重置复用
    let crc_stream = Crc32.init();
    crc_stream.update("1234");
    crc_stream.update("56789");
    const crc_final = crc_stream.final();              // 0xCBF43926
    crc_stream.reset();

    let adler_stream = Adler32.init();
    adler_stream.update("Wiki");
    adler_stream.update("pedia");
    const adler_final = adler_stream.final();          // 0x11E60398
}
```

---

### 7. 工业级 ZIP 写入器 (`ZipWriter` / `ZipWriteEntry` / `ZipCompressionMethod`)

`lib/pack/zipWriter.cp` 实现了符合 PKWARE APPNOTE 6.3.10 的完整内存 ZIP 构造器，并与 `ZipReader` 无缝互通：

- 支持 `Stored`（0）与 `Deflate`（8，基于 `deflateRaw` / `vendor/zlib`）两种压缩方式；
- 自动计算 IEEE CRC-32、设置 UTF-8 文件名标志位（bit 11 = `0x0800`）、生成 Local File Header（`0x04034b50`）、Central Directory（`0x02014b50`）与 EOCD（`0x06054b50`）；
- 支持目录条目（`addDirectory`）与归档注释（`setComment`），提供 `ZipWriter.decompressAndVerify()` 对读回的 `ZipEntryView` 自动解压并核验 CRC-32。

```typescript
import { ZipWriter, ZipReader } from "cap:pack";

pub fn demoZipWriter() {
    let zw = ZipWriter.init();
    * = zw.addDirectory("docs");
    * = zw.addStored("docs/readme.txt", "Stored payload");
    * = zw.addDeflate("src/data.txt", "Compressed payload...", 6);
    const zip_bytes = zw.finish();

    let zr = ZipReader.init(zip_bytes);
    while (entry := zr.next()) {
        const plain = ZipWriter.decompressAndVerify(entry).?;
        @print("ZIP 条目: {s}, 原始大小: {d}\n", entry.name, plain.len);
    }
}
```

---

### 8. POSIX.1-2001 PAX 安全 Tar 归档引擎 (`PaxTarWriter` / `PaxTarReader` / `validateArchivePath`)

`lib/pack/tarPax.cp` 在 USTAR 基础上完整支持 **POSIX.1-2001 PAX 扩展头（`typeflag = 'x'`）** 与路径安全校验：

- 自动突破 USTAR 100 字节路径限制与 8GiB 文件体积上限，支持超长路径（>150 字节）、超长符号链接目标（>100 字节）及 POSIX 权限位保留；
- 内置 `validateArchivePath(path)`：严格拦截空路径、空字节（`\0`）、绝对路径（`/`、`\` 或驱动器前缀 `C:`）以及 `..` 路径穿越段；
- `PaxTarReader` 默认开启 `strict_paths = true`，读取时自动拦截恶意构造的穿越路径。

```typescript
import { PaxTarWriter, PaxTarReader, validateArchivePath } from "cap:pack";

pub fn demoPaxTar() {
    const safe = validateArchivePath("pkg/src/main.cp"); // true
    const unsafe = validateArchivePath("../etc/passwd"); // false

    let tw = PaxTarWriter.init();
    * = tw.addDirectory("pkg/src", 0o755, 1700000000);
    * = tw.addFile("very/long/.../exceeding_100_bytes_path.cp", "content", 0o644, 1700000000);
    const tar_bytes = tw.finish();

    let tr = PaxTarReader.init(tar_bytes);
    while (entry := tr.next()) {
        @print("PAX Tar 条目: {s}, 权限: {o}\n", entry.name, entry.mode);
    }
}
```

---

### 9. 归档与压缩格式魔数嗅探器 (`ArchiveSniffer` / `ArchiveMagicFormat`)

`lib/pack/magic.cp` 提供零分配魔数探测与元数据映射（枚举命名为 `ArchiveMagicFormat`，避免与 `_archive.cp` 中 libarchive 常量 `ArchiveFormat` 在单文件内联模式下重名冲突）：

- 支持识别：`Gzip`（`1F 8B`）、`Zlib`（RFC 1950 CMF/FLG mod-31 校验）、`Zstd`（`28 B5 2F FD` 及 Skippable 帧）、`Zip`（`50 4B 03 04`/`05 06`/`07 08`）、`Tar`（257 偏移 `"ustar"`）、`Xz`（`FD 37 7A 58 5A 00`）、`Bz2`（`BZh`）、`Lz4`（`04 22 4D 18`）、`BrotliHint` 及 `Unknown`；
- 提供 `ArchiveSniffer.mimeType(fmt)` 与 `ArchiveSniffer.extension(fmt)` 标准映射。

```typescript
import { ArchiveSniffer, ArchiveMagicFormat, gzip } from "cap:pack";

pub fn demoSniffer() {
    const gz = gzip("hello", 6);
    const fmt = ArchiveSniffer.detect(gz); // ArchiveMagicFormat.Gzip
    const mime = ArchiveSniffer.mimeType(fmt); // "application/gzip"
    const ext = ArchiveSniffer.extension(fmt); // ".gz"
}
```

---

## 四、 核心参数与常量速查矩阵

| 类别 | 符号 / 常量 | 取值 / 签名 | 说明 |
| :--- | :--- | :--- | :--- |
| **Zlib 窗口模式** | `WINDOW_BITS_RAW` | `-15` | RFC 1951 裸 Deflate 流（无头尾） |
| **Zlib 窗口模式** | `WINDOW_BITS_ZLIB` | `15` | RFC 1950 标准 Zlib 封装（2 字节头 + Adler32 尾） |
| **Zlib 窗口模式** | `WINDOW_BITS_GZIP` | `31` | RFC 1952 标准 Gzip 封装（10 字节头 + CRC32/ISIZE 尾） |
| **Zlib 窗口模式** | `WINDOW_BITS_AUTO` | `47` | 解压端自动探测 Gzip 或 Zlib 格式 |
| **Zstd 参数** | `ZSTD_MAGIC` | `0xFD2FB528` | RFC 8478 标准帧魔数（小端序 `28 B5 2F FD`） |
| **Zstd 参数** | `ZSTD_DEFAULT_CLEVEL` | `3` (范围 `1..22`) | Zstandard 默认压缩级别 |
| **Brotli 参数** | `BrotliMode` | `Generic(0)`, `Text(1)`, `Font(2)` | RFC 7932 编码器上下文优化模式 |
| **Brotli 参数** | `BROTLI_DEFAULT_QUALITY`| `11` (范围 `0..11`) | Brotli 默认最高压缩质量 |
| **Brotli 参数** | `BROTLI_DEFAULT_WINDOW` | `22` (范围 `10..24` / `30`) | Brotli 默认滑动窗口位数 (4MB) |
| **Tar 常量** | `TAR_BLOCK_SIZE` | `512` | POSIX USTAR 标准扇区块字节数 |
| **PKZIP 签名** | `ZIP_LOCAL_HEADER_SIG` | `0x04034b50` | 30 字节 Local File Header 魔数签名 |
| **PKZIP 签名** | `ZIP_CENTRAL_DIR_SIG` | `0x02014b50` | 46 字节 Central Directory Header 魔数签名 |
| **PKZIP 签名** | `ZIP_EOCD_SIG` | `0x06054b50` | 22 字节 End of Central Directory 魔数签名 |

---

## 五、 与 Bun / Node.js 生态全面对照表

| 能力维度 | Node.js (`node:zlib` / 生态包) | Bun (`bun` / 内置 Zig 模块) | CP 标准库 (`cap:pack`) |
| :--- | :--- | :--- | :--- |
| **Gzip 单发编解码** | `zlib.gzipSync` / `gunzipSync` | `Bun.gzipSync` / `gunzipSync` | `gzip(src, level)` / `gunzip(src)` |
| **Zlib 单发编解码** | `zlib.deflateSync` / `inflateSync` | `Bun.deflateSync` / `inflateSync` | `deflate(src, level)` / `inflate(src)` |
| **裸 Deflate 编解码** | `zlib.deflateRawSync` / `inflateRawSync` | `Bun.deflateRawSync` / `inflateRawSync` | `deflateRaw(src)` / `inflateRaw(src)` |
| **流式分块压缩/解压** | `zlib.createGzip()` / `createGunzip()` | `ZlibCompressorArrayList` / `NewZlibReader` | `GzipStream.create()` / `GunzipStream.create()` |
| **Zstd 帧解析与边界** | `zlib.zstdCompressSync` (Node 22+) | `src/zstd/zstd.cp` (`ZSTD_*`) | `Zstd.bound()` / `ZstdFrameHeader.parse()` |
| **Brotli 解压与帧解析** | `zlib.brotliDecompressSync` | `src/brotli/brotli.cp` | `brotliDecompress(alloc, src)` / `brotliDecompressInto(src, &out)` / `Brotli.bound()` / `BrotliHeader` |
| **Tar 归档解析与构建** | 需第三方 `npm:tar` | `Bun.Archive` (`src/libarchive/`) | `TarHeader.encodeHeader()` / `TarReader` (零拷贝) |
| **ZIP 归档解析与构建** | 需第三方 `npm:adm-zip` / `yauzl` | `src/libarchive/` | `ZipLocalHeader` / `ZipEocd.findInBuffer()` / `ZipReader` |
| **CRC32 / Adler32** | `zlib.crc32(data)` | `Bun.hash.crc32` / `adler32` | `Crc32.checksum()` / `Adler32.checksum()` + 增量流 |

---

## 六、 上游 Bun 行为契约与安全防御注意事项

1. **归档解包路径穿越防线（Zip-Slip / Tar-Slip 防护）**：
   - 参考 `/data/dev/bun/docs/runtime/archive.mdx` 与 `lib/pack/tarPax.cp`：在解压外部 Tar / ZIP 归档至磁盘前，必须通过 `validateArchivePath(entry.name)` 校验每一条路径，严格拦截绝对路径（`/` 开头或 Windows 盘符）以及含 `..` 的父目录逃逸路径。
2. **纯内存只读遍历（无落盘解析）**：
   - 对标 `Bun.Archive.files()` 语义，使用 `TarReader` / `PaxTarReader` / `ZipReader` 可直接在内存切片上零拷贝遍历条目并读取内容，无需先解压到临时目录，适合包校验、代码审计与无状态 Serverless 场景。
3. **长路径与 PAX 扩展头**：
   - 标准 USTAR `TarHeader` 文件名上限为 100 字节（加 prefix 为 255 字节）；归档路径超过 100 字节或包含非 ASCII 文件名时，应优先使用 `PaxTarWriter` / `PaxTarReader` 自动生成并解析 PAX `path` 扩展记录。
4. **魔数嗅探优先于文件扩展名**：
   - 处理网络下载包或 HTTP 响应流时，优先使用 `ArchiveSniffer.detect(bytes)` 依据魔数（`Gzip` / `Zstd` / `Zip` / `Tar` / `Xz`）判定真实封装格式，避免错误扩展名导致解压失败。

---

## 七、 收敛集成的纯 CP 压缩算法与归档容器套件

以下纯 CP 零外部依赖压缩/归档模块已统一聚合导出至 `cap:pack`（`lib/pack/index.cp`），零符号冲突：

| 分类 | 文件路径 | 算法 / 格式 | 说明 |
| :--- | :--- | :--- | :--- |
| 压缩算法 | `lib/pack/bzip2.cp` | bzip2 Container | 零堆分配 bzip2 容器头与位流解析器 |
| 压缩算法 | `lib/pack/lz4.cp` | LZ4 Frame v1.6.1 / Block + xxHash32 + 16-lane SIMD | 对标 `PSeitz/lz4_flex`（MIT）：零堆/字典 Block 编解码、Linked/Independent/ContentSize/BlockChecksum/Skippable Frame 与 16-lane SIMD 匹配拷贝/扩展 |
| 压缩算法 | `lib/pack/snappy.cp` | Google Snappy Block + Framing (`sNaPpY`) + Masked CRC32C + 16-lane SIMD | 对标 `BurntSushi/rust-snappy`（BSD-3-Clause）：零堆 `compressInto`/`decompressInto`、完整 Framing 块与 Masked CRC32C、16-lane SIMD 匹配拷贝/扩展（导出别名 `snappyCompress`） |
| 压缩算法 | `lib/pack/rle.cp` | PackBits / PCX / TGA / Zero-RLE | 零堆分配多标准游程编码套件 |
| 压缩算法 | `lib/pack/xz.cp` | XZ / LZMA2 Container | 零堆分配 XZ 流头/块头/索引/CRC 校验解析器 |
| 压缩算法 | `lib/pack/lzss.cp` | LZSS 滑动窗口 | 零堆分配 LZSS 编解码器 |
| 压缩算法 | `lib/pack/lzo.cp` | LZO1X | 零堆分配 LZO1X 压缩/解压器 |
| 压缩算法 | `lib/pack/bwt.cp` | BWT & MTF | 零堆分配 Burrows-Wheeler 变换与 Move-To-Front 前端 |
| 归档容器 | `lib/pack/rar.cp` | RAR4 & RAR5 | 零堆分配 RAR4/RAR5 Vint、CRC32 与块/文件头解析器 |
| 归档容器 | `lib/pack/ar.cp` | Unix `ar` / `.deb` | 零堆分配 Unix 静态库与 `.deb` 归档解析器 |
| 归档容器 | `lib/pack/cpio.cp` | CPIO `newc` / `crc` / `odc` | 零堆分配 Unix CPIO 归档解析器 |
| 归档容器 | `lib/pack/cab.cp` | Microsoft Cabinet (`.cab`) | 零堆分配 CAB 归档头、文件夹与文件条目解析器 |
| 只读镜像 | `lib/pack/squashfs.cp` | Linux SquashFS v4.0 | 零堆分配 SquashFS v4.0 超级块与元数据解析器 |
| 内容定义分块与去重 | `lib/pack/cdcChunker.cp` | FastCDC (Gear Hash) | 零堆分配双掩码归一化 FastCDC 分块器与开放寻址去重索引（`FastCdcChunker` / `CdcDedupTable`） |
| 倒排表与时序整数压缩 | `lib/pack/deltaVarint.cp` | ZigZag / ULEB128 / Delta / DoD | 零堆分配 ZigZag Varint、单调 DocID Delta 与 Gorilla 风格时序 Delta-of-Delta 编解码器 |
| 参考归档（不导出） | `lib/pack/{zstd,brotli,tar,zip}_.cp` | Zstd / Brotli / Tar / ZIP（仅参考） | 与 `lib/pack/` 权威实现功能重叠，保留供对比分析，不在 `cap:pack` 重复导出 |

### FastCDC 内容定义分块与去重 QuickStart 示例 (`cdcChunker.cp`)

```cp
import {
    FastCdcConfig,
    CdcChunkSpan,
    FastCdcChunker,
    CdcDedupSlot,
    CdcDedupTable,
} from "cap:pack";

pub fn demoFastCdcDedup(dataset: []const u8) {
    const cfg = FastCdcConfig.init(256, 1024, 4096) ?? return;
    let chunker = FastCdcChunker.init(cfg) ?? return;

    let spans: [128]CdcChunkSpan = [CdcChunkSpan{}; 128];
    const count = chunker.chunkAll(dataset, spans[0..]);

    let slots: [256]CdcDedupSlot = [CdcDedupSlot{}; 256];
    let dedup = CdcDedupTable.init(slots[0..]) ?? return;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        * = dedup.observe(spans[i]);
    }
    * = dedup.dedupRatio(); // [0.0, 1.0] 字节去重率
}
```

### ZigZag Varint / Delta / Delta-of-Delta 倒排表与时序压缩 QuickStart 示例 (`deltaVarint.cp`)

面向倒排索引 DocID 列表（Lucene / BM25）、时序数据库时间戳（Gorilla / Prometheus）、列式存储（Parquet / Arrow）与 WAL 的 100% 零动态堆分配整数序列编解码内核：

- **导出符号**：`VARINT_MAX_U64_BYTES` (`10`)、`VarintDecodeResult`、`SignedVarintDecodeResult`、`DeltaBlockStats`、`zigzagEncodeI64`/`zigzagDecodeU64`、`encodeUvarint64`/`decodeUvarint64`（严格拦截截断、超 10 字节与第 10 字节 `> 0x01` 溢出）、`encodeSvarint64`/`decodeSvarint64`、`encodeDeltaU64`/`decodeDeltaU64`（拒绝非单调序列）、`encodeDeltaOfDeltaI64`/`decodeDeltaOfDeltaI64`、`computeDeltaCompressionStats`。

```cp
import {
    encodeDeltaU64,
    decodeDeltaU64,
    encodeDeltaOfDeltaI64,
    decodeDeltaOfDeltaI64,
    computeDeltaCompressionStats,
} from "cap:pack";

pub fn demoDeltaVarintCompression() {
    // 1. 单调递增 DocID 倒排表 Delta + ULEB128 压缩
    const doc_ids: [5]u64 = [100, 103, 105, 112, 120];
    let enc_buf: [64]u8 = [0; 64];
    let enc_s: []u8 = enc_buf[0..];
    if (n_bytes := encodeDeltaU64(doc_ids[0..], enc_s)) {
        let out_ids: [5]u64 = [0; 5];
        let out_s: []u64 = out_ids[0..];
        * = decodeDeltaU64(enc_buf[0..n_bytes], out_s);
        * = computeDeltaCompressionStats(doc_ids.len, n_bytes);
    }

    // 2. 固定周期带微抖动时序时间戳 Delta-of-Delta + ZigZag 压缩
    const ts: [5]i64 = [1700000000000, 1700000001000, 1700000002001, 1700000002999, 1700000004000];
    if (n_ts := encodeDeltaOfDeltaI64(ts[0..], enc_s)) {
        let out_ts: [5]i64 = [0; 5];
        let out_ts_s: []i64 = out_ts[0..];
        * = decodeDeltaOfDeltaI64(enc_buf[0..n_ts], out_ts_s);
    }
}
```

---

### Frame-of-Reference (FOR) 与 Sorted Delta-FOR 紧致位打包 QuickStart 示例 (`forBitpack.cp`)

面向列式存储、倒排索引 DocID 块与向量 ID 列表的 100% 零动态堆分配位打包编解码内核（原生 `@clz` 计算最小位宽）：

- **导出符号**：`FOR_BLOCK_HEADER_LEN` (`14`)、`FOR_MAX_BIT_WIDTH` (`32`)、`ForBlockMode`、`ForPackStatus`、`ForBlockHeader`（`payloadBytes`, `totalEncodedBytes`）、`ForPackResult`、`ForDecodeResult`、`ForSingleResult`、`bitWidthU32`、`packedByteLen`、`blockMayContain`、`decodeForBlockHeader`、`packBitsU32`、`unpackBitsU32`、`unpackSingleU32`（O(1) 单点随机访问）、`encodeForBlockU32`、`decodeForBlockU32`、`encodeDeltaForBlockU32`、`decodeDeltaForBlockU32`。

```cp
import {
    ForPackStatus,
    decodeForBlockHeader,
    blockMayContain,
    encodeDeltaForBlockU32,
    decodeDeltaForBlockU32,
} from "cap:pack";

pub fn demoForBitpack() {
    const doc_ids: [8]u32 = [10000, 10002, 10005, 10006, 10010, 10011, 10015, 10018];
    let buf: [64]u8 = [0; 64];
    let buf_s: []u8 = buf[0..];

    const enc = encodeDeltaForBlockU32(doc_ids[0..], *buf_s);
    if (enc.status != ForPackStatus.ok) return;

    // O(1) 跳表头范围剪枝：不解包即可判定目标 DocID 是否可能落在该块
    const hdr = decodeForBlockHeader(buf[0..enc.bytes_written]).header;
    if (blockMayContain(hdr, 10010)) {
        let out: [8]u32 = [0; 8];
        let out_s: []u32 = out[0..];
        * = decodeDeltaForBlockU32(buf[0..enc.bytes_written], *out_s);
    }
}
```

### Apache Parquet / Arrow 风格零分配 Hybrid RLE + Bit-Packed 编解码器 (`rleHybrid.cp`)

面向列式存储字典索引（`RLE_DICTIONARY`）与 Definition/Repetition Levels 的 100% 纯 CP 零动态堆分配混合游程 + 位打包编解码器（原生 `@clz` 计算最小位宽）：

- **格式规范**：
  - RLE 段：ULEB128 `header = (run_len << 1) | 0` + `ceil(bit_width / 8)` 字节小端重复值（连续重复 `>= 8` 次自动启用）；
  - Bit-Packed 段：ULEB128 `header = (num_groups << 1) | 1` + `num_groups * bit_width` 字节（每组 8 个值 LSB-first 紧致打包）。
- **导出符号**：`HYBRID_RLE_MAX_BIT_WIDTH` (`32`)、`HYBRID_RLE_MIN_RUN_LEN` (`8`)、`HYBRID_RLE_GROUP_SIZE` (`8`)、`HYBRID_RLE_MAX_BITPACK_GROUPS` (`63`)、`hybridBitWidthU32`、`hybridMinBitWidthSlice`、`hybridValueByteWidth`、`hybridMaxEncodedSize`、`HybridRleStatus`、`HybridRleEncodeResult`、`HybridRleDecodeResult`、`encodeHybridRleU32`、`decodeHybridRleU32`、`HybridRleDecoder`（`init`, `nextBatch`, `remaining`, `isDone`, `bytesConsumed`, `status`）。

```cp
import {
    HybridRleStatus,
    hybridMinBitWidthSlice,
    encodeHybridRleU32,
    decodeHybridRleU32,
} from "cap:pack";

pub fn demoHybridRle() {
    const src: [16]u32 = [3, 3, 3, 3, 3, 3, 3, 3, 0, 1, 2, 3, 4, 5, 6, 7];
    const bw: u8 = hybridMinBitWidthSlice(src[0..]); // 3 bits via @clz

    let enc_buf: [64]u8 = [0; 64];
    let enc_s: []u8 = enc_buf[0..];
    const enc = encodeHybridRleU32(src[0..], bw, *enc_s);
    if (enc.status != HybridRleStatus.ok) return;

    let out: [16]u32 = [0; 16];
    let out_s: []u32 = out[0..];
    * = decodeHybridRleU32(enc_buf[0..enc.bytes_written], bw, 16, *out_s);
}
```

---

---

## 纯 CP RFC 8878 Zstandard 解压引擎（零 C 依赖，`zstdDecode.cp`）

面向 HTTP `Content-Encoding: zstd` 与现代包管理分发的 100% 纯 CP、零 C/FFI 依赖 RFC 8878 Zstandard 解压引擎（与 `gzip` / `deflate` / `brotli` 组成四大现代压缩全栈）：

- **帧头解析与多帧流**：`zstdInspectFrame(src): ZstdFrameInfo ! ZstdDecodeError` 支持标准帧 (`0xFD2FB528`)、可跳过帧 Skippable Frame (`0x184D2A50..0x184D2A5F`) 与拼接多帧流，解析 `Single_Segment`、`Content_Checksum`、`Dictionary_ID`、`Window_Descriptor` 及 1/2/4/8B `Frame_Content_Size`。
- **完整块与熵解码**：支持 `Raw_Block`、`RLE_Block`、`Compressed_Block`；Literals 支持 Raw / RLE / Compressed (1-Stream & 4-Stream Canonical Huffman + FSE 权重压缩/直接 4-bit 权重) / Treeless；Sequences 支持 RFC 8878 §3.1.1.3.2.2 官方预设 FSE 表、RLE、FSE_Compressed、Repeat_Mode 与 `Repeat_Offset_1/2/3`（含 `LL==0` 规则）。
- **xxHash64 内容校验**：内置 `xxhash64Zstd(data): u64`（seed=0），当帧头启用 `Content_Checksum_Flag` 时严格校验帧尾低 32 位校验和。
- **双模式 API**：
  - 零堆外部工作区接口：`zstdDecompressInto(src, *dst, *ws): usize ! ZstdDecodeError` 与字典解压接口 `zstdDecompressWithDictInto(src, dict, *dst, *ws): usize ! ZstdDecodeError`（`ZstdWorkspace.init(lit_buf)`，支持 Raw Content Dictionary 与 Formatted Dictionary `ZSTD_DICT_MAGIC = 0xEC30A437` 含 `Dict_ID`/预置 Huffman & FSE 表/`Repeat_Offset_1/2/3`/字典历史前缀，对标 `KillingSpark/zstd-rs` 加固 `Block_Maximum_Size = min(window_size, 128 KiB)`、零序列尾随字节、4-Stream 子流边界与 `Content_Size` 严格校验）
  - 便捷分配器封装：`zstdDecompress(alloc, src, max_out_bytes): []u8 ! ZstdDecodeError`、`zstdDecompressWithDict(alloc, src, dict, max_out_bytes): []u8 ! ZstdDecodeError` 与 `zstdParseFormattedDict(dict): ZstdParsedDict ! ZstdDecodeError`
  - 关键常量：`ZSTD_DEC_MAGIC` (`0xFD2FB528`)、`ZSTD_DICT_MAGIC` (`0xEC30A437`)、`ZSTD_DEC_SKIP_MAGIC_LO`..`ZSTD_DEC_SKIP_MAGIC_HI`、`ZSTD_MAX_BLOCK_BYTES` (`131072`)、`ZSTD_MAX_WINDOW_BYTES` (`134217728`)

## 纯 CP RFC 8878 Zstandard 压缩引擎（可配档位与共享字典，`zstd.cp`）

`lib/pack/zstd.cp` 提供 100% 纯 CP、零 C 依赖的 RFC 8878 帧压缩接口（错误集 `ZstdEncodeError`，常量 `ZSTD_MIN_CLEVEL = 1` / `ZSTD_DEFAULT_CLEVEL = 3` / `ZSTD_MAX_CLEVEL = 22`、`ZSTD_SKIPPABLE_MAGIC_MIN`..`ZSTD_SKIPPABLE_MAGIC_MAX`）：

- `zstdCompress(allocator, input, write_checksum): []u8 ! ZstdEncodeError` — 默认 Level 3 + 可选 XXH64 内容校验和；
- `zstdCompressWithLevel(alloc, src, level, write_checksum): []u8 ! ZstdEncodeError` — 支持 `1..=6` 可配压缩档位（Level 1 极速单探针哈希、Level 3 平衡默认、Level 6 深哈希链 + Lazy Match + Huffman）；
- `zstdCompressWithDict(alloc, src, dict, level, write_checksum): []u8 ! ZstdEncodeError` — 同时支持 Raw Content 字典与 Formatted Dictionary (`0xEC30A437`) 共享字典压缩，自动写入 `Dict_ID` 并复用字典历史窗口与 `Repeat_Offset_1/2/3`。

## 收敛子模块深度文档

- [ar.md](pack/ar.md)
- [brotli.md](pack/brotli.md)
- [bwt.md](pack/bwt.md)
- [bzip2.md](pack/bzip2.md)
- [cab.md](pack/cab.md)
- [cpio.md](pack/cpio.md)
- [lz4.md](pack/lz4.md)
- [lzo.md](pack/lzo.md)
- [lzss.md](pack/lzss.md)
- [pack_native.md](pack/pack_native.md)
- [rar.md](pack/rar.md)
- [rle.md](pack/rle.md)
- [snappy.md](pack/snappy.md)
- [squashfs.md](pack/squashfs.md)
- [tar.md](pack/tar.md)
- [xz.md](pack/xz.md)
- [zip.md](pack/zip.md)
- [zstd.md](pack/zstd.md)
