#!/usr/bin/env python3
"""
Generate dual-track CP installable package reference manuals:
  1. `cp_pkg_ref.md`       — Complete human-readable package reference manual
  2. `cp_agent_pkg_ref.md` — Compact, low-Token AI-Agent quick lookup manual (< 45KB)

Data sources:
  - `packages/registry.json` (1,265+ ecosystem mappings)
  - `packages/*/cap.json` & `packages/@*/*/cap.json` (all local installable packages)
  - `packages/*/src/index.d.cp` (or fallback to exported declarations in `src/index.cp`)
"""

import json
import os
import re
from collections import defaultdict
from datetime import date

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PKG_ROOT = os.path.join(ROOT, "packages")
REG_PATH = os.path.join(PKG_ROOT, "registry.json")
HUMAN_OUT = os.path.join(ROOT, "cp_pkg_ref.md")
AGENT_OUT = os.path.join(ROOT, "cp_agent_pkg_ref.md")

MAX_AGENT_BYTES = 44800  # Strictly < 45KB (46,080 bytes)

CATEGORIES = [
    (
        "Browser & Automation",
        "浏览器自动化 / CDP / DOM / 爬虫",
        [
            "playwright", "puppeteer", "cdp", "webdriver", "selenium", "chromium",
            "webkit", "browser", "cheerio", "jsdom", "htmlparser", "css-select",
            "css-what", "domutils", "domhandler", "parse5", "scrape", "crawler",
            "robots-parser", "sitemap", "useragent", "ua-parser",
        ],
    ),
    (
        "AI, LLM, MCP & Agent",
        "AI / LLM / MCP / Token / 向量与智能体",
        [
            "mcp", "llm", "openai", "anthropic", "tiktoken", "tokenizer", "bpe",
            "prompt", "embed", "vector", "cosine", "hnsw", "faiss", "agent",
            "onnx", "gguf", "llama", "tensor", "ndarray", "matrix", "kmeans",
            "ml-", "ai-", "rag", "chunker", "modelcontext",
        ],
    ),
    (
        "Crypto, Hashing & Security",
        "密码学 / 哈希 / JWT / 签名 / 安全编码",
        [
            "sha", "md5", "md4", "hmac", "hkdf", "pbkdf", "blake", "keccak",
            "chacha", "aes", "rc4", "des", "rsa", "ed25519", "x25519", "ecdsa",
            "secp", "jwt", "jws", "jwe", "jose", "totp", "hotp", "otp", "argon",
            "scrypt", "bcrypt", "crc", "adler", "xxhash", "twox", "siphash",
            "murmur", "fnv", "seahash", "ahash", "rustc-hash", "ripemd", "whirlpool",
            "zeroize", "subtle", "sodium", "mbedtls", "pem", "der", "x509", "oid",
            "pkcs", "uuid", "ulid", "nanoid", "cuid", "ksuid", "snowflake", "xid",
            "rand", "fastrand", "getrandom", "password", "csrf", "xss", "sanitize",
            "escape-html", "he", "crypto", "cipher", "digest", "hkdf", "salsa",
            "poly1305", "ghash", "gcm", "ctr", "cbc", "spdx", "secret",
        ],
    ),
    (
        "Web, HTTP, URL & Network",
        "Web / HTTP / URL / DNS / 网络协议与云服务",
        [
            "http", "url", "uri", "cookie", "cors", "etag", "fresh", "vary",
            "forwarded", "accept", "negotiator", "content-", "media-typer", "mime",
            "range-parser", "parseurl", "proxy", "ws", "websocket", "sse", "eventsource",
            "grpc", "dns", "ipaddr", "ip-", "cidr", "netmask", "subnet", "mac-",
            "tcp", "udp", "tls", "ssl", "socket", "fetch", "axios", "got", "curl",
            "router", "route", "path-to-regexp", "body-parser", "multipart", "form-",
            "qs", "querystring", "rate-limit", "helmet", "session", "oauth", "openid",
            "basic-auth", "bearer", "s3", "aws", "amqp", "mqtt", "stomp", "smtp",
            "imap", "ftp", "ssh", "webrtc", "srtp", "rtp", "sdp", "stun", "turn",
            "whois", "tld", "psl", "domain", "host", "port", "send", "serve-static",
            "compression", "vhost", "finalhandler", "on-finished", "destroy", "statuses",
            "type-is", "raw-body", "methods", "merge-descriptors", "utils-merge",
            "encodeurl", "escape-html", "atproto", "federation", "webhook", "graphql",
            "@web/",
        ],
    ),
    (
        "JSON, YAML, XML, TOML & Parsers",
        "JSON / YAML / XML / TOML / CSV / 语法解析",
        [
            "json", "yaml", "yml", "toml", "xml", "csv", "tsv", "ini", "dotenv",
            "env", "markdown", "marked", "cmark", "commonmark", "rss", "atom",
            "acorn", "esprima", "babylon", "ast", "parser", "lexer", "peg", "nom",
            "regex", "regexp", "glob", "minimatch", "picomatch", "micromatch",
            "anymatch", "multimatch", "braces", "fill-range", "to-regex", "semver",
            "template", "mustache", "handlebars", "ejs", "liquid", "pug", "eta",
            "nunjucks", "sexp", "bencode", "vcard", "ical", "ics", "hcl", "kdl",
            "ron", "sexpr", "plist", "properties", "conf", "config", "hjson",
            "json5", "jsonc", "jmespath", "jsonpath", "jq", "xpath", "css",
            "postcss", "sass", "less", "front-matter", "gray-matter", "bibtex",
            "srt", "vtt", "lrc", "addressparser", "mailparser", "mime-parse",
        ],
    ),
    (
        "Compression, Archive & Binary Encoding",
        "压缩 / 归档 / 二进制编解码",
        [
            "flate", "zlib", "gzip", "deflate", "brotli", "zstd", "lz4", "lzma",
            "lz77", "lzss", "snappy", "tar", "zip", "unzip", "bzip", "xz", "lzw",
            "rle", "cbor", "msgpack", "rmp", "bson", "protobuf", "prost", "bincode",
            "postcard", "flatbuffers", "flexbuffers", "asn1", "base64", "base32",
            "base58", "bs58", "base85", "ascii85", "base91", "base16", "hex",
            "punycode", "percent-encoding", "utf8", "utf16", "encoding", "iconv",
            "chardet", "bytes", "varint", "leb128", "byteorder", "endian", "bitvec",
            "bitstream", "bitflags", "bytemuck", "zerocopy", "binrw", "nom", "vlq",
            "leb", "zigzag", "huffman", "zopfli", "miniz", "cab", "ar-", "cpio",
        ],
    ),
    (
        "CLI, Terminal, TUI & Logging",
        "命令行 / 终端样式 / TUI / 日志",
        [
            "cli", "arg", "argparse", "clap", "yargs", "commander", "minimist",
            "mri", "sade", "cac", "meow", "getopts", "lexopt", "pico-args",
            "picocolors", "chalk", "kleur", "colorette", "ansi", "anstyle", "color",
            "ora", "spinner", "progress", "indicatif", "table", "cli-table", "boxen",
            "figlet", "prompt", "inquirer", "enquirer", "prompts", "readline", "tty",
            "terminal", "term", "crossterm", "ratatui", "tui", "log", "logger",
            "pino", "winston", "bunyan", "tracing", "debug", "env_logger", "pretty",
            "diff", "patch", "archy", "treeify", "strip-ansi", "wrap-ansi",
            "string-width", "wcwidth", "unicode-width", "slice-ansi", "supports-color",
            "is-unicode-supported", "figures", "log-symbols", "listr", "shell-quote",
            "shescape", "which", "cross-spawn", "execa", "open", "clipboard",
        ],
    ),
    (
        "Date, Time & Scheduling",
        "日期时间 / 时区 / 定时与 Cron 调度",
        [
            "date", "time", "chrono", "dayjs", "moment", "luxon", "ms", "humantime",
            "pretty-ms", "duration", "interval", "cron", "schedule", "timezone",
            "tz", "iana", "timer", "sleep", "debounce", "throttle", "clock",
            "stopwatch", "calendar", "rrule", "iso8601", "rfc3339", "strftime",
            "jiff", "timeago", "fecha", "tinydate",
        ],
    ),
    (
        "Async, Concurrency & Data Structures",
        "异步调度 / 并发原语 / 缓存与数据结构",
        [
            "async", "await", "promise", "future", "queue", "deque", "heap",
            "priority", "lru", "lfu", "cache", "ttl", "bloom", "cuckoo", "trie",
            "radix", "aho-corasick", "graph", "petgraph", "astar", "dijkstra",
            "btree", "skiplist", "bitset", "roaring", "ringbuf", "ring-buffer",
            "channel", "mpsc", "broadcast", "mutex", "rwlock", "semaphore", "barrier",
            "pool", "worker", "retry", "backoff", "circuit", "batch", "stream",
            "iter", "itertools", "smallvec", "arrayvec", "tinyvec", "indexmap",
            "dashmap", "linked", "slab", "arena", "bumpalo", "slotmap", "p-limit",
            "p-queue", "p-retry", "p-map", "p-all", "p-timeout", "fastq", "neo-async",
            "emitter", "eventemitter", "mitt", "nanoevents", "pubsub", "signal",
            "fsm", "statemachine", "xstate", "dag", "toposort", "union-find",
            "disjoint", "interval-tree", "segment-tree", "fenwick", "quadtree",
            "rtree", "kdtree", "suffix", "rope", "gap-buffer", "crdt", "merkle",
        ],
    ),
    (
        "Database, Storage & Media",
        "数据库 / 文件存储 / 音视频与图像处理",
        [
            "sql", "sqlite", "postgres", "pg-", "mysql", "mariadb", "redis", "valkey",
            "duckdb", "mongo", "level", "rocks", "lmdb", "sled", "redb", "kv", "db",
            "orm", "knex", "prisma", "drizzle", "migrate", "fs-", "graceful-fs",
            "mkdirp", "rimraf", "walk", "walkdir", "klaw", "fast-glob", "globby",
            "chokidar", "watch", "notify", "temp", "tmp", "tempfile", "memmap",
            "mmap", "lockfile", "proper-lockfile", "write-file-atomic", "tar-",
            "image", "png", "jpeg", "jpg", "webp", "avif", "gif", "bmp", "tiff",
            "ico", "svg", "pdf", "audio", "flac", "mp3", "ogg", "opus", "wav",
            "vorbis", "dr_libs", "video", "vpx", "dav1d", "h264", "yuv", "font",
            "freetype", "harfbuzz", "ttf", "woff", "canvas", "skia", "qr", "qrcode",
            "barcode", "exif", "icc", "sharp", "jimp", "lodepng", "stb", "expat",
        ],
    ),
    (
        "Testing, Validation & Diagnostics",
        "测试 / 断言 / Schema 校验 / 诊断与错误处理",
        [
            "test", "assert", "expect", "chai", "jest", "mocha", "vitest", "tap",
            "ava", "uvu", "mock", "sinon", "fake", "faker", "chance", "fuzz",
            "bench", "criterion", "quickcheck", "proptest", "arbitrary", "snapshot",
            "coverage", "validate", "validator", "schema", "ajv", "zod", "joi",
            "yup", "superstruct", "valibot", "typebox", "email", "phone", "iban",
            "credit", "luhn", "is-", "check-", "lint", "fmt", "error", "anyhow",
            "thiserror", "eyre", "miette", "backtrace", "stacktrace", "sourcemap",
            "source-map", "diagnostic", "inspector", "assert_", "pretty_assertions",
            "similar", "insta", "rstest",
        ],
    ),
]

FALLBACK_CATEGORY = ("Text, Math & General Utilities", "文本处理 / 数学计算 / 通用工具")


def clean_text(s: str) -> str:
    if not s:
        return ""
    s = re.sub(r"\s+", " ", s).strip()
    s = s.replace("|", "\\|")
    return s


def extract_symbols_from_file(path: str, limit: int = 8):
    if not os.path.isfile(path):
        return []
    try:
        with open(path, "r", encoding="utf-8", errors="ignore") as f:
            text = f.read(128 * 1024)
    except OSError:
        return []

    syms = []
    seen = set()
    # Match pub fn / pub async fn / pub struct / pub class / pub enum / pub trait / pub const / pub type / export ...
    pattern = re.compile(
        r"^\s*(?:export\s+)?(?:declare\s+)?(?:pub\s+)?(?:async\s+)?"
        r"(?:fn|function|struct|class|enum|trait|interface|type|const|let)\s+([A-Za-z_][A-Za-z0-9_]*)",
        re.MULTILINE,
    )
    for m in pattern.finditer(text):
        name = m.group(1)
        if name.startswith("_") or name in seen or len(name) > 36:
            continue
        seen.add(name)
        syms.append(name)
        if len(syms) >= limit:
            break
    return syms


def extract_package_symbols(pkg_dir: str, limit: int = 8):
    for rel in ("src/index.d.cp", "index.d.cp", "src/index.cp", "index.cp"):
        p = os.path.join(pkg_dir, rel)
        syms = extract_symbols_from_file(p, limit=limit)
        if syms:
            return syms
    return []


def categorize_package(name: str, desc: str, aliases, keywords) -> str:
    hay_name = " ".join([name.lower()] + [a.lower() for a in aliases])
    hay_all = hay_name + " " + desc.lower() + " " + " ".join(k.lower() for k in keywords)

    # First pass: match against package name & aliases (high precision)
    for cat_en, _, kw_list in CATEGORIES:
        for kw in kw_list:
            if kw in hay_name:
                return cat_en

    # Second pass: match against description & keywords
    for cat_en, _, kw_list in CATEGORIES:
        for kw in kw_list:
            if len(kw) >= 4 and kw in hay_all:
                return cat_en

    return FALLBACK_CATEGORY[0]


def short_desc(desc: str, max_len: int) -> str:
    d = clean_text(desc)
    # Strip boilerplate prefixes like "CP port of ..." / "Pure CP implementation of ..."
    d = re.sub(r"^(?:Pure\s+)?CP\s+(?:port|implementation|library|package|binding|bindings)\s+(?:of|for)\s+", "", d, flags=re.IGNORECASE)
    d = re.sub(r"\s*\(compatible with[^)]*\)", "", d, flags=re.IGNORECASE)
    d = re.sub(r"\s*for CP(?:\s+language)?\.?$", "", d, flags=re.IGNORECASE)
    d = d.strip(" .;-")
    if len(d) > max_len:
        d = d[: max_len - 1].rstrip(" ,;:-/(") + "…"
    return d


def collect_packages():
    # 1. Load registry.json
    reg_entries = []
    stdlib_count = 0
    if os.path.isfile(REG_PATH):
        with open(REG_PATH, "r", encoding="utf-8") as f:
            reg_data = json.load(f)
            reg_entries = reg_data.get("entries", [])

    # Map cp_target -> merged registry metadata
    reg_map = {}
    for e in reg_entries:
        kind = e.get("kind", "package")
        if kind == "stdlib":
            stdlib_count += 1
            continue
        target = e.get("cp_target", "").strip()
        if not target or target.startswith("cap:"):
            continue
        rec = reg_map.setdefault(
            target,
            {
                "name": target,
                "sources": [],
                "aliases": set(),
                "license": e.get("license", ""),
                "source_repo": e.get("source_repo", ""),
                "description": e.get("description", ""),
                "keywords": set(),
                "symbols": [],
                "local_dir": None,
            },
        )
        src_reg = e.get("source_registry", "")
        src_name = e.get("source_name", "")
        if src_reg and src_name:
            tag = f"{src_reg}:{src_name}"
            if tag not in rec["sources"]:
                rec["sources"].append(tag)
        for a in e.get("aliases", []):
            if a and a != target:
                rec["aliases"].add(a)
        if not rec["license"] and e.get("license"):
            rec["license"] = e["license"]
        if not rec["source_repo"] and e.get("source_repo"):
            rec["source_repo"] = e["source_repo"]

    # 2. Scan all local packages/*/cap.json and packages/@*/*/cap.json
    local_count = 0
    for entry in sorted(os.listdir(PKG_ROOT)):
        full = os.path.join(PKG_ROOT, entry)
        if not os.path.isdir(full):
            continue
        if entry.startswith("@"):
            for sub in sorted(os.listdir(full)):
                sub_full = os.path.join(full, sub)
                mf_path = os.path.join(sub_full, "cap.json")
                if not os.path.isdir(sub_full) or not os.path.isfile(mf_path):
                    continue
                local_count += 1
                pkg_key = f"{entry}/{sub}"
                merge_local_package(reg_map, pkg_key, sub_full, mf_path)
        else:
            mf_path = os.path.join(full, "cap.json")
            if not os.path.isfile(mf_path):
                continue
            local_count += 1
            merge_local_package(reg_map, entry, full, mf_path)

    # Convert sets to sorted lists & classify
    packages = []
    for name in sorted(reg_map.keys()):
        rec = reg_map[name]
        aliases = sorted(rec["aliases"])
        keywords = sorted(rec["keywords"])
        cat = categorize_package(name, rec["description"], aliases, keywords)
        rec["aliases"] = aliases
        rec["keywords"] = keywords
        rec["category"] = cat
        packages.append(rec)

    return packages, len(reg_entries), stdlib_count, local_count


def merge_local_package(reg_map, default_key: str, pkg_dir: str, mf_path: str):
    try:
        with open(mf_path, "r", encoding="utf-8") as f:
            mf = json.load(f)
    except Exception:
        mf = {}

    # Prefer existing registry key if matches bare or scoped name
    mf_name = mf.get("name", "").strip() or default_key
    key = default_key
    if default_key in reg_map:
        key = default_key
    elif mf_name in reg_map:
        key = mf_name
    elif default_key.startswith("@cap/") and default_key[5:] in reg_map:
        key = default_key[5:]

    rec = reg_map.setdefault(
        key,
        {
            "name": key,
            "sources": [],
            "aliases": set(),
            "license": "",
            "source_repo": "",
            "description": "",
            "keywords": set(),
            "symbols": [],
            "local_dir": None,
        },
    )
    rec["local_dir"] = pkg_dir
    if mf.get("description"):
        rec["description"] = mf["description"]
    if mf.get("license") and not rec["license"]:
        rec["license"] = mf["license"]
    if isinstance(mf.get("keywords"), list):
        for kw in mf["keywords"]:
            if isinstance(kw, str) and kw.strip():
                rec["keywords"].add(kw.strip())
    src = mf.get("source")
    if isinstance(src, dict):
        sr = src.get("registry", "")
        sn = src.get("name", "")
        if sr and sn:
            tag = f"{sr}:{sn}"
            if tag not in rec["sources"]:
                rec["sources"].append(tag)
        if src.get("repo") and not rec["source_repo"]:
            rec["source_repo"] = src["repo"]
    if not rec["symbols"]:
        rec["symbols"] = extract_package_symbols(pkg_dir, limit=6)


def generate_human_manual(packages, total_reg_entries, stdlib_count, local_count) -> str:
    by_cat = defaultdict(list)
    for p in packages:
        by_cat[p["category"]].append(p)

    cat_order = [(en, zh) for en, zh, _ in CATEGORIES] + [FALLBACK_CATEGORY]
    today = date.today().isoformat()

    lines = [
        "# CP 可安装包完整参考手册 (`cp_pkg_ref.md`)",
        "",
        f"> 更新日期：{today} | 收录可安装包：**{len(packages)}** 个（本地 `packages/` 实装：**{local_count}** 个，含 `registry.json` 总映射 **{total_reg_entries}** 条，其中内置 `cap:*` 标准库映射 {stdlib_count} 条请查阅 `cp_lib_ref.md` / `cp_agent_lib_ref.md`）",
        ">",
        "> 本文档由 `python3 scripts/gen_pkg_ref.py` 自动生成，面向人类程序员提供完整分类检索；AI Agent 请直接阅读极简版 `cp_agent_pkg_ref.md`（< 45KB 单次可读）。",
        "",
        "## 一、检索、查看 API 与安装指南",
        "",
        "```bash",
        "# 1. 双源检索（优先查本机 packages/registry.json，无命中或加 --online 自动同步在线源）",
        "cap search playwright",
        "cap search browser automation",
        "cap search jwt --json           # 供工具链 / AI Agent 程序化解析",
        "cap search http --online        # 强制联网刷新并缓存至 ~/.cap/cache/registry.json",
        "",
        "# 2. 查看包元信息与精确导出 API 签名（零猜测直接调用）",
        "cap info playwright             # 元信息 + 前 40 行 API 签名",
        "cap info playwright --api       # 完整导出 API 签名（读取 src/index.d.cp 或 index.cp）",
        "cap brief playwright            # 查看 README_AGENT.md + 类型声明",
        "",
        "# 3. 一键安装与使用",
        "cap add playwright              # 写入 cap.json 并安装到 cap_modules/",
        "# 代码中直接导入：import { chromium } from \"playwright\";",
        "",
        "# 4. 从 TypeScript / Rust 项目自动迁移依赖映射",
        "cap from -ts ./my-ts-project",
        "cap from -rs ./my-rs-project",
        "```",
        "",
        "## 二、功能域目录",
        "",
    ]

    for idx, (cat_en, cat_zh) in enumerate(cat_order, 1):
        cnt = len(by_cat[cat_en])
        anchor = re.sub(r"[^a-z0-9]+", "-", cat_en.lower()).strip("-")
        lines.append(f"{idx}. [{cat_en}（{cat_zh}）](#{idx}-{anchor}) — **{cnt}** 个包")

    lines.append("")

    for idx, (cat_en, cat_zh) in enumerate(cat_order, 1):
        items = by_cat[cat_en]
        lines.append(f"## {idx}. {cat_en}")
        lines.append("")
        lines.append(f"> {cat_zh}（共 {len(items)} 个包）")
        lines.append("")
        lines.append("| 包名 (`cap add`) | 来源生态 | 别名 | 简介 | 核心导出符号 |")
        lines.append("| :--- | :--- | :--- | :--- | :--- |")
        for p in items:
            name = p["name"]
            sources = ", ".join(p["sources"][:2]) if p["sources"] else "cp-native"
            aliases = ", ".join(f"`{a}`" for a in p["aliases"][:4]) if p["aliases"] else "-"
            desc = short_desc(p["description"], 90) if p["description"] else "-"
            syms = ", ".join(f"`{s}`" for s in p["symbols"][:5]) if p["symbols"] else "-"
            lines.append(f"| `{name}` | {sources} | {aliases} | {desc} | {syms} |")
        lines.append("")

    return "\n".join(lines)


def build_agent_manual(packages, total_reg_entries, local_count, desc_limit: int, include_desc: bool) -> str:
    by_cat = defaultdict(list)
    for p in packages:
        by_cat[p["category"]].append(p)

    cat_order = [(en, zh) for en, zh, _ in CATEGORIES] + [FALLBACK_CATEGORY]
    today = date.today().isoformat()

    lines = [
        "# CP 可安装包极简速查手册 (`cp_agent_pkg_ref.md`)",
        "",
        f"> 更新：{today} | 收录 **{len(packages)}** 个可安装包（本地 `{local_count}` 个，`registry.json` 总映射 `{total_reg_entries}` 条）| 内置 `cap:*` 标准库请查 `cp_agent_lib_ref.md`。",
        "",
        "## 铁律：造轮子前 3 步必检",
        "",
        "1. **`cap search <关键词>`**（或 `--json`）：先查本机/在线注册表，严禁手写已有轮子！",
        "2. **`cap info <pkg> --api`**：查看精确版本、导入路径与完整导出 API 签名（零猜测调用）。",
        "3. **`cap add <pkg>`**：一键写入 `cap.json` 并安装到 `cap_modules/`，然后 `import { ... } from \"<pkg>\";`。",
        "",
    ]

    for idx, (cat_en, cat_zh) in enumerate(cat_order, 1):
        items = by_cat[cat_en]
        lines.append(f"## {idx}. {cat_en} ({cat_zh}, {len(items)})")
        if include_desc:
            for p in items:
                d = short_desc(p["description"], desc_limit) if p["description"] else ""
                if not d and p["aliases"]:
                    d = "aliases: " + ",".join(p["aliases"][:2])
                if d:
                    lines.append(f"- `{p['name']}`: {d}")
                else:
                    lines.append(f"- `{p['name']}`")
        else:
            # Ultra-compact inline grouping when desc_limit == 0
            chunks = [f"`{p['name']}`" for p in items]
            lines.append(", ".join(chunks))
        lines.append("")

    return "\n".join(lines)


def generate_agent_manual(packages, total_reg_entries, local_count) -> str:
    # Auto-tune description length so the file is strictly < 45KB while preserving 100% of package names
    for desc_limit in (36, 28, 22, 16, 12):
        txt = build_agent_manual(packages, total_reg_entries, local_count, desc_limit=desc_limit, include_desc=True)
        if len(txt.encode("utf-8")) <= MAX_AGENT_BYTES:
            return txt
    # Fallback: compact inline names if package count grows huge
    return build_agent_manual(packages, total_reg_entries, local_count, desc_limit=0, include_desc=False)


def main():
    packages, total_reg_entries, stdlib_count, local_count = collect_packages()

    human_md = generate_human_manual(packages, total_reg_entries, stdlib_count, local_count)
    with open(HUMAN_OUT, "w", encoding="utf-8") as f:
        f.write(human_md)

    agent_md = generate_agent_manual(packages, total_reg_entries, local_count)
    with open(AGENT_OUT, "w", encoding="utf-8") as f:
        f.write(agent_md)

    human_bytes = len(human_md.encode("utf-8"))
    agent_bytes = len(agent_md.encode("utf-8"))
    print(f"Generated {HUMAN_OUT}: {human_bytes:,} bytes ({human_bytes / 1024:.1f} KB)")
    print(f"Generated {AGENT_OUT}: {agent_bytes:,} bytes ({agent_bytes / 1024:.1f} KB)")
    print(f"Total installable packages: {len(packages)} (local cap.json: {local_count}, registry.json entries: {total_reg_entries}, stdlib: {stdlib_count})")
    assert agent_bytes < 45 * 1024, f"cp_agent_pkg_ref.md exceeds 45KB: {agent_bytes} bytes"


if __name__ == "__main__":
    main()
