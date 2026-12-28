# CP 智能体权威语法契约规范手册 (cp_agent_ref.md)

> **文档性质**：CP 语言面向 AI 智能体（AGY）的唯一最高权威语法与语义契约。  
> **设计责任**：CP 架构团队权威制定并全权负责，为主/子智能体与下游协同智能体编写 CP 代码的唯一规范准绳。  
> **核心原则**：100% 纯正 CP 语法、零遗漏完整契约与权威代码范式，坚决杜绝 Zig / Rust / TypeScript / Python 语法幻觉渗漏。  
> **权威对照**：面向人类开发者的详尽 RFC 演化与技术白皮书全量记载于 `cp_ref.md`。

---

## 一、 模块系统、工程清单与工具链 (`import` / `cap` / `cpc`)

### 1. 唯一合法导入语法 (`import`)
```typescript
// 1. CP 模块具名导入与相对路径导入
import { Router, Route } from "./router";
import { HttpClient } from "../http/client.cp";

// 2. 命名空间全量导入 (import * as)
import * as math from "./utils/math";

// 3. 官方标准库协议导入（cap:* 统一协议通道，共 34 个已实装标准库模块）
import { Mutex, RwLock, Atomic, Shared, Channel } from "cap:sync";
import { Vec, VecDeque, BinaryHeap, BTreeMap, HashMap, HashSet } from "cap:collections";
import { sha256, Aes256Gcm, randomBytes } from "cap:crypto";
import { EventLoop, Timer, TimerHeap } from "cap:event_loop";
import { Reader, Writer, BufferedReader, copyStream, print } from "cap:io";
import { spawn, join } from "cap:parallel";
import { send, reply, receive, self_pid, sender, yield, sleep } from "cap:actor";
import { PID } from "cap:beam"; // 注：@spawn/@receive/@reply/@send/@sender/@self 为内建原语，无需 import
import { test, expect_eq } from "cap:test";

// 4. 第三方包导入（自动触发三层向上攀升查找引擎）
import { Matrix } from "tensor-math";

// 5. 默认导入、混合导入与别名导入
import App from "./app.cp";
import App, { start } from "./app.cp";
import { query_user as getUser } from "./db";
```
- **绝对禁手**：严禁 `require(...)` 与 CommonJS 动态加载；严禁 `use xxx;`；严禁在函数、类或局部代码块内部写 `import` / `export`。

### 2. 直接透明引入 Zig 模块与 `@import` 语法
> **工程规范**：直接引入 `.zig` 源代码是 CP 迁移 Bun 资产的核心过渡桥梁（在未完成全量 CP 重写时使用）：
```typescript
// 姿态 1：ES6 模块语法直接引入未迁移的 Zig 模块
import DirInfo from "../resolver/dir_info.zig";
import Fs from "../resolver/fs.zig";

// 2. 原生 Zig 标准库 `std` 已由编译器默认内置，无需手写 const std = @import("std"); 即可直接调用 std.*！
// 其他外部 Zig 模块支持 @import 直接导入：
const bun = @import("bun");

// 前柔后刚两级类型模型：
// 1. 前端 (cpc)：赋予透明穿透 Type::Any，不因未展开 Zig 宏而中断
// 2. 后端 (Zig AOT)：调用 Zig 编译器进行全量强类型检查与单态化

// 标准工程姿态：深层别名透传与边界类型收束
pub type LocalFD = bun.FD;
pub type LocalDirInfo = DirInfo;
let max_conn: u32 = bun.getMaxConnections() as u32;
```
- **防腐层命名规范**：以 `_` 开头的文件（如 `_boringssl.zig`、`_usockets.cp`）专用于私有底层绑定；普通 `.cp` 文件包装为纯 Safe 的面向对象 API 对外导出。

### 3. 模块级导出与 `pub` 推荐规范
> **架构契约**：在模块顶层（`struct` 与 `class` 之外），**`pub` 等价于 `export`，官方推荐统一使用简洁现代的 `pub`**：
```typescript
// 1. 推荐统一使用 pub 声明顶层导出
pub const MAX_BUFFER_SIZE: usize = 65536;
pub let global_status: i32 = 0;
pub fn add(a: i32, b: i32): i32 { return a + b; }
pub @c struct Point { x: i32 = 0; y: i32 = 0; }
pub class Engine { ... }
pub static class MathUtils { ... }
pub enum State { Idle, Running }
pub err Error { OutOfMemory, Timeout }
pub trait Reader { fn read(*_, buf: []u8): usize!; }
pub type SocketFD = i32;
pub class AgentCore { ... }
export { AgentCore as default }; // 当前默认导出规范（暂不支持 pub default class 前缀简写）

// 2. export 向下兼容保留，并用于聚合重导出（index.cp 单一真理出口规范）
export { Reader, Writer, Closer } from "./traits.cp";
export { BufferReader, BufferWriter as BufWriter } from "./buffer.cp"; // 支持重导出别名 `Orig as Alias`
export { add as sum, PI as TAU };
export * from "./sub_module.cp";
```
- **架构铁律**：复合多文件库统一使用 `lib/<name>/index.cp` 作为唯一对外出口，根目录下严禁创建多余同名门面文件（如严禁创建 `lib/io.cp`）。

### 4. `cap.json` 极简工程清单、Workspace 与工具链 CLI (`cap` & `cpc`)
```json
{
  "name": "nexus-agent",
  "ver": "1.0.0",
  "main": "src/main.cp",
  "license": "MIT",
  "opt": "fast",
  "registry": "https://registry.capdux.dev",
  "workspaces": ["packages/*", "packages/@cap/*"],
  "dep": {
    "@cap/picohttp": "workspace:*",
    "tensor-math": "^0.2.1"
  },
  "dev": {
    "@cap/hdrhistogram": "workspace:*"
  },
  "sys": {
    "c": {},
    "pthread": {},
    "z": { "linux": "libz.so.1", "mac": "libz.dylib", "win": "zlib1.dll" },
    "ssl": { "path": "lib", "prebuilt": "prebuilt" },
    "optlib": { "optional": true },
    "picohttp": {
      "path": "c",
      "src": ["picohttpparser.c"],
      "include": ["."],
      "flag": ["-D_GNU_SOURCE"],
      "opt": "fast",
      "prebuilt": "prebuilt"
    },
    "cppmath": {
      "path": "cpp",
      "src": ["math.cpp"],
      "include": ["."],
      "opt": "fast"
    }
  },
  "lib": {
    "legacy_closed_static": "^1.0.0"
  }
}
```

> **`cap.json` 3.0 四大一级依赖终极规范（全 3 字母零下划线：`dep`/`dev`/`sys`/`lib`；动态优先、一份源码双产物、配置大于约定；100% 兼容旧 `bin`）**：
> 1. **核心顶层字段**：`name`、`ver`（兼容 `version`）、`main`、`license`、`opt`（`"debug"`/`"safe"`/`"fast"`/`"small"`）、`workspaces`（兼容 `ws`，对标 pnpm/Bun）、`build.single`（可选，全局单文件静态开关）；
> 2. **四大一级依赖键（配置大于约定）**：
>    - **`dep`**（CP 运行时依赖）：兼容读取 `dep`/`deps`/`dependencies`；`cap add <pkg>` 写入 `dep`；若被 `import` 的包携带原生二进制（`sys` 含 `src` 或随包动态库），**默认优先动态链接**；
>    - **`dev`**（开发/测试依赖）：兼容读取 `dev`/`dev_dependencies`/`devDependencies`；`cap add <pkg> -d` 写入 `dev`；`--production`/`--prod` 跳过；
>    - **`sys`**（**动态原生库 — 默认首选**，兼容 `sys_dependencies`）：同时支持 **OS 系统动态库**（Linux 优先复用系统自带如 `libzstd.so.1`/`libssl.so.3`，缺失且非 `optional` 编译期 Fail-Fast）与 **自带 C/C++ 源码/随包动态库**（写一份 `path`/`src`/`include`/`flag`/`prebuilt`）：
>      - **编译期内容哈希缓存**：以 `<pkg>_<name>` 防重名命名 + FNV-1a 内容哈希缓存至 `~/.cap/cache/shlib/`，源码/头文件/参数未变时 **0ms 跳过重编**；
>      - **便携产物装配与相对 RPATH**：Linux/macOS 自动装配至与 `bin/` 同级的 `lib/`（带重名防覆盖守卫与增量跳过拷贝）并注入 `$ORIGIN/../lib` / `@executable_path/../lib`；Windows 自动导出全符号（`--export-all-symbols` + `--out-implib`）并将 `.dll` 落位 `.exe` 同级目录，搬迁任意目录开箱即跑；
>      - **一份源码自动双产物**：`cap rebuild [--write-prebuilt]` 自动同时产出静态（`.a`/`.lib`）与动态（`.so`/`.dylib`/`.dll`）双产物，供下游按需静态或动态引用；
>    - **`lib`**（**强制静态原生库 — 配置大于约定**，100% 兼容旧键 `bin`/`bin_dependencies`）：**只要显式配在 `lib`（或旧 `bin`）下，编译期即强制静态链接**（仅推荐在无源码、无动态库、仅有 `.a`/`.lib`，或用户明确要求静态打包进主程序时使用）；
>    - **链接模式优先级**：① CLI `--single`（或 `build.single: true`）全局全静态单文件 → ② 显式配置在 `"lib"`（或 `"link": "static"`）强制静态 → ③ `"sys"` 或仅 `import` 含原生二进制的包默认动态链接（无源码且仅有 `.a` 时自动回退静态）。
> 3. **Workspace 协议**：根 `cap.json` 含 `workspaces`（支持 `packages/*`、`packages/@cap/*` 等 glob）时，`cap install` 自动展开子包、将 `workspace:*` 软链入根 `cap_modules/` 并写入根 `cap.lock`；支持 `--filter <pkg>` 过滤 `rebuild` / `pm ls`；
> 4. **按需链接（On-Demand Link Tree-Shaking）**：`cap build`/`run`/`test` 仅扫描转译后 `.zig` 顶部的 `// @cap-used-pkg: <pkg>`（无注释时回退扫描 `@import` / `.cp` 的 `import` 路径），**绝不盲目链接未引用的 `cap_modules/` 包**，仅递归收集实际使用包的 `dep`、`bin`（`.a` + `-I` + C++ 自动 `-lc++`）与 `sys`（`-L`/`-l`/`-Wl,-rpath`）传给 `zig build-exe`；
> 5. **`lib` 路径精准映射**：`lib/cap.json` 的 `path` 支持目录（自动识别 `index.cp`/`main.cp`/同名 `.cp`）或具体文件；
> 6. **`.tar.zst` + `.tgz` 魔数双格式兼容与 `cap publish`**：`cap` 原生静态链接 Zstd 与 libdeflate（零外部 `tar`/`zstd`/`gzip` CLI 依赖）：
>    - **CP 原生分包（`cap pack`）**：将纯 CP/C 源码主包（`<pkg>-<ver>.tar.zst`）与各平台预编译二进制包（`<pkg>-<ver>-<os>-<arch>.tar.zst`）分离打包并产出 `pack-manifest.json`（含 `sha256-...` 校验和）；加 `--npm`/`--tgz` 可直接产出带 `package/` 前缀与自动合成 `package.json` 的标准 Gzip `.tgz`；
>    - **官方 npm / Verdaccio 直发（`cap publish`）**：自动由 `cap.json` 合成最小 `package.json`，生成标准 Gzip `.tgz` 与 SHA-1 `shasum` / `sha512-...` SRI，按 `CAP_TOKEN` > `NPM_TOKEN` > `~/.npmrc` 解析鉴权 Token，通过 `PUT /<encoded_pkg>`（含 base64 `_attachments`）直发 `registry.npmjs.org` 或自建 Verdaccio（支持 `--registry`/`--access`/`--tag`/`--otp`/`--dry-run`）；
>    - **魔数自动解压与验签（`cap install` / `cap add`）**：下载后先强制验签（兼容 `sha256-<hex>`、`sha256-<b64>`、`sha512-<b64>` SRI 与 SHA-1 `shasum`），再按首字节魔数自动分发（`28 B5 2F FD` → Zstd；`1F 8B` → Gzip 并自动剥离 npm 的 `package/` 顶层前缀），严守路径防穿越校验并解压至 `~/.cap/cache/pkgs/` 软链入 `cap_modules/`（缺失当前平台二进制包时自动回退 Zig 本地编译 `c/` 源码）。
| 工具指令 | 核心用途与行为 |
| :--- | :--- |
| `cpc brief [-n 8] [--zig <path>] [--require-backup] [--keep-zig] <file.cp ...>` | **⭐ 推荐首选：内置原生多文件省 Token 联合校验器**（自动探测 Zig 优先级：`--zig` > `$ZIG_BIN` > `./vendor/zig/zig` > `../vendor/zig/zig` > `/data/dev/cp/vendor/zig/zig` > `zig`）：直接复用内部诊断引擎按 `code` 统计去重前 `N` 条根因 + `--lib` 代码生成 + `zig ast-check` + 4 项纯净度静态门禁（`zig{}`/`var`/`tuple.@N`/`anyopaque`，`--require-backup` 校验 `_.zig` 与膨胀比 `<=1.2`） |
| `cap <file>` / `cap run [-w <spec>] [-p\|--profile <name>] <file>` | Debug 模式直接构建并运行（多级自动探测 `cpc`/`zig` + 按需链接已引用包 + 运行期自动注入随包 `sys` 动态库；`-w`/`--workers` 指定 Worker 线程规格，`-p`/`--profile` 选择 `cap.json` profile） |
| `cap lint [--dead\|--deadcode] [path...]` | 运行语法、借用与 4 门禁静态检查；`--dead`/`--deadcode` 静态扫描未引用导出符号与孤立文件 |
| `cap from <-ts\|-rs> <src_dir> [-o <out_dir>] [--verify]` | 一键将 TypeScript / Rust 工程迁移为 CP（三层依赖解析：`cap:*` 内置 → `@cap/*` 官方 → 递归产出可发布 `cap_modules/<pkg>`；TS `Promise.all`/`Promise.race` 自动映射为 `joinAll`/`race`；`--verify` 自动串联 `cpc check --fix` 自愈闭环） |
| `cap init [app\|agent\|lib\|web] [dir]` / `add [-d] [-g]` | 初始化脚手架工程（含 `web` 百万 QPS `cap:web` 生产模板）；`add`/`remove`/`update` 管理 `dep`/`dev` |
| `cap install [--production\|--prod] [--frozen-lockfile] [--rebuild] [--target=<os-arch>]` | 展开 `workspaces`、解析 `workspace:*`/`file:`/注册表依赖并预编译 `bin` C/C++ 静态库写入 `cap.lock`（`--production`/`--prod` 跳过 `dev`） |
| `cap rebuild [pkg] [--filter <pkg>] [--target=<os-arch\|all>] [--write-prebuilt]` | 遍历包内全部 `bin` 条目重编或全平台交叉编译（支持 C/C++），可选回写随包 `prebuilt/` |
| `cap pack [--npm] [--target=<os-arch\|all>] [--out=<dir>]` | 打包主包 `<pkg>-<ver>.tar.zst` + 分平台二进制包与 `pack-manifest.json`（`--npm` 产出 npm 兼容 `.tgz` + 合成 `package.json`） |
| `cap publish [--registry=<url>] [--access=public\|restricted] [--tag=<tag>] [--otp=<code>] [--dry-run]` | 将 `cap.json` 合成 `package.json` 打包为标准 Gzip `.tgz`，读取 `CAP_TOKEN`/`NPM_TOKEN`/`~/.npmrc` 直发 npm / Verdaccio |
| `cap pm ls [--filter <pkg>]` / `cap why <pkg>` / `cap cache <dir\|ls\|clean>` | 查看 `cap_modules/` 已安装包（含 `bin` 列表）、依赖溯源与 `~/.cap/cache` 缓存管理 |
| `cap build [-d\|-r] [-m] [-i\|--no-inc] [-f] [-o <out>] [-w <spec>] [-p\|--profile <name>] [dir]` | 构建原生可执行产物（默认 Debug + 模块化 `-m` + **常驻 Zig 0.17 `-fincremental` 原地增量守护进程 `cap __zigd`**，二次热编仅 30–250ms；`-r`/`--release` 为 ReleaseFast，`-f`/`--force` 或 `--no-inc`/`CAP_NO_INC=1` 强制冷编，`-w` 覆盖 Worker 规格，`-p`/`--profile` 继承并覆写 `cap.json` 的 `profiles.<name>`） |
| `cap build [--exe\|--lib\|--shared\|--cap\|-t <exe\|lib\|shared\|cap>] [-o <out>]` | 指定产物类型：默认 `--exe`（可执行文件）、`--lib`/`--static`（静态库 `.a`）、`--shared`/`--dylib`（动态库 `.so`）、`--cap`/`--capdux`（Capdux 可加载包 `.cap`，自动合成 `refAllDecls` 导出全部 `pub export fn`）；亦支持按 `-o *.a\|*.so\|*.cap` 后缀自动推导（旧 `-n`/`--nest`/`-b`/`-B` 已移除） |
| `cap test [--filter\|-k <pat>] [--affected] [--base <ref>] [dir]` / `bench` / `clean` | 运行测试（支持 `--filter`/`-k` 按名过滤、`--affected [--base <ref>]` 结合 `cpc affected` 精确只跑受变更可达影响的测试文件与 `cap demangle` 崩溃堆栈反解提示）、`bench` 基准测试、`clean` 清理 `.cap/` 与 `bin/` |
| `cap map <dir> [--docs] [--sig <pat>] [--json]` / `cap show <sym> [--callers] [--docs] [--expanded]` | AI-First 实时符号图谱与全仓调用者查询（透传至 `cpc map` / `cpc show`），零 `rg` 精准获取模块公开接口、文档注释与调用点 |
| `cpc [compile] <file.cp> -o <out.zig> [--lib] [--nest]` | 编译为 Zig 源码（`--lib` 省略 main；`--nest`/`-n` 开启 `@is_nest` 模式，整文件错误一次性输出） |
| `cpc check [--json] [--caps <csv>] [--deny-ffi] [--deny-unsafe] [--no-manifest-caps] <file.cp>` | 极速整文件静态语法、借用与**包级编译期能力/FFI 边界检查**（自动读取 `cap.json` 的 `caps`/`allow_ffi`/`allow_unsafe`，违规报三段式 `E0240`/`E0241`/`E0242`；自动折叠连锁错误 `cascade_of`） |
| `cpc map <path> [--docs] [--sig <pat>] [--json]` / `cpc show <sym> [--callers] [--docs] [--expanded]` / `cpc affected --changed <f> --tests <t>` | AI-First 符号索引图谱、全仓调用者追踪与反向导入图受影响测试过滤引擎 |
| `cpc check --brief [--json] [--max N] <file.cp>` | **AI 省 Token 聚合去重摘要模式（`-b`）**：按错误码 `code` 归并，每类仅输出一次 `help`/`suggestion` 及 `lines: [...]` 行号数组 |
| `cpc check --fix <file.cp>` / `cpc fix <file.cp>` | **机械错误一键自动修复**：自动就地修复 `E0101`..`E0104`, `E0115`(`?T`->`T?`), `E0116`(补`:`), `E0118`(`\|v\|`->`:=`/`of`), `E0119`..`E0123`, `E0126`(`if (let v = e)`->`if (v := e)`), `E0131`(`dec`保留字重命名), `E0132`(`[]T?`->`([]T)?`), `E0204`(就近`const`->`let`) |
| `python3 scripts/cpc_brief.py [-n 8] [--zig <path>] [--require-backup] [--keep-zig] <file.cp ...>` | `cpc brief` 的 Python 脚本包装版（同款 Zig 自动探测优先级与 4 项静态门禁；日常推荐直接使用内置 `cpc brief`） |
| `cpc emit-types` / `demangle` / `lsp` / `mcp` | 生成 `.d.cp` 类型契约 / 反解崩溃堆栈（亦可用 `cap demangle`）/ 启动 LSP / 启动标准 MCP stdio 工具链服务（暴露 `cpc_check`/`cpc_brief`/`cpc_emit_types`/`cpc_search_stdlib`） |

---

## 二、 变量绑定、可变性与所有权/借用检查体系 (Bindings, Ownership & Borrowing)

### 1. 变量声明矩阵
CP 彻底废除 `let mut`、`var` 与 `threadlocal var`，全面拥抱清晰确定的可变性语义：
- **`let`**：可变变量声明。局部变量写 `let x = ...;`，模块顶层可变变量写 `pub let g_state = ...;`。允许重新赋值与就地修改内部字段；
- **`const`**：常量与深度不可变声明。阻止一切重新赋值与内部属性修改；
- **`@tls let`（或兼容写法 `threadlocal let`）**：线程局部存储变量声明（严禁 `threadlocal var`）；
- **🚨 绝对禁止 `var` 与 `let mut`**：声明可变变量 100% 直接写 `let`。

### 2. 三态统一法则、显式 `move` / `own` 与唯一析构 `~init()` (Unified 3-Mode & Idempotent RAII)
直接赋值、解构赋值、函数参数、方法接收者与循环迭代全面遵循统一三态法则：
- **无修饰 = 只读（零析构责任）**：POD 值类型（基础类型、无析构 `struct`）执行物理值拷贝；RAII 资源（`class` 或含 `~init()` 的 `struct`）自动作为**只读借用**（原变量保持有效，新绑定绝不触发析构）；
- **`*` = 安全可变借用（零析构责任）**：如 `const m = *a;`、`const h = *_.handlers;`、`v: *T`、`*_`。**`*T` 是安全可变借用，绝非裸指针**；
- **`move` = 显式所有权转移**：如 `const b = move a;`、`const h = move _.handlers;`、`move v: T`。转移后原变量即刻失效并移交析构责任；新鲜右值（`new Class(...)`、工厂返回值、结构体字面量）天然拥有所有权无需写 `move`；
- **`own` = 跨线程独占所有权**：与 `Shared<T>` 对偶，专用于跨线程独占传递与容器成员持有，在最终所有者离开作用域时同样自动触发确定性析构；
- **唯一析构函数 `~init() { ... }`（彻底与业务方法 `release` 解耦，双重幂等）**：
  - **构造与析构对称**：`init(...)` 为 `class` 构造函数；**`~init() { ... }` 是 `struct` / `class` 唯一合法析构函数**（无参数、无返回值、隐式独占可变接收者 `_`）。
  - **`release` 不再是析构函数**：无论带不带参数（`release()` / `release(*_)` / `release(*_, slot)`），`release` 均按普通方法处理，**永不触发自动析构**，彻底消除与业务方法名冲突。
  - **显式提前析构两种方式（均具双重幂等保障，绝不 Double-Free）**：
    - **`drop(x)`（或 `drop(move x)`）**：编译器内置提前释放原语，立即触发一次 `~init()` **同时在编译期消耗 `x` 所有权**（后续再访问 `x` 直接编译报错防 Use-After-Drop，离开作用域跳过 `defer`）；
    - **`x.~init()`**：直接调用特殊析构函数（受作用域 `__x_moved` + 非 C-ABI 实例 `__cp_dropped` 双重幂等保护，多次调用或离开作用域均不会 Double-Free，但不在编译期作废标识符 `x`）。
  - **零误伤铁律**：裸指针（`*T!` / `*const T!` / `**T!`）、安全借用（`*T` / `&T`）、字段读取（`const h = _.handlers;`）及任何名为 `release` 的业务方法**绝不注入自动析构**。

### 3. 借用检查器、容器整体 vs 成员局部精细分离借用与循环迭代锁死
- **读写互斥原则**：同一生命周期内允许多个只读借用，或仅允许**唯一一个**可变借用（`*T`），读写严格互斥；基础类型可变借用通过 `p.* = val` 就地修改；
- **容器整体借用 vs 成员局部借用 (Disjoint Member Borrowing)**：避免按容器一刀切实施借用检查！指向同一 `struct`/`class` 不同成员的局部可变借用（如 `*data.q_len` 与 `*data.active_timer`，或 `const { *left: dl, *right: dr } = box;`）允许安全并行持有；容器整体可变借用（`*data` / `const { left, right } = *box;`）与任意子成员借用互斥；
- **普通结构成员无生命周期约束**：普通 `struct` / `class` 的非 Copy 成员必须持有所有权（`move` / `own` / `Shared<T>`，或在 `unsafe` FFI 边界使用裸指针 `*T!`）；需要暂存栈借用字段时必须声明为 **`ref struct`**；
- **🚨 循环迭代锁死铁律 (`Loop-Borrow Lock`)**：在 `for (item of container)` 遍历受检容器（`Vec`/`Array`/`Map`/`Set`/`Dict`）期间，容器处于迭代锁定态，**严禁在循环体内调用 `push`/`pop`/`set`/`delete`/`clear` 或索引修改容器结构及重赋值容器本身**（编译器静态报错拦截）。

```typescript
class InternalLoopData { q_len: i32; active_timer: i32; }

fn process_loop(data: *InternalLoopData) {
    let q = *data.q_len;
    let t = *data.active_timer; // 多字段分离借用：合法并行持有
    q.* = 42;
    t.* = 100;
}
```

### 4. 栈绑定视图与参数名直观生命周期绑定 (`ref struct` & `: &param`)
- **`ref struct`**：声明栈绑定只读视图结构体，生命周期严格锁定当前栈帧，**物理上严禁跨越 `spawn` / `await` 异步边界逃逸**；
- **参数名直观生命周期绑定（彻底废除 Rust `<'a>`）**：当多参数函数返回借用且只关联特定入参时，直接使用参数名标注绑定：
  - 单参数绑定：`fn selectFirst(x: Tensor, y: Tensor): &x Tensor { return &x; }` / 可变：`: *x Tensor`
  - 联合参数绑定：`fn pick(x: Tensor, y: Tensor, cond: bool): &(x | y) Tensor` / 可变：`: *(x | y) Tensor`
  - 接收者实例绑定：`fn getSlice(_): &_ []u8` / 可变：`: *_ []u8`
  - 可空与错误联合包裹借用：支持 `(&T)?`、`&(T!E)` 等组合标注
  - 亦支持显式生命周期注解 `*(a)T`、`&(a)T`；大多数场景由编译器非词法生命周期（NLL）全自动推导。

---

## 三、 静态强类型系统、四层转换法则与 C-ABI 指针 (Types & Pointers)

### 1. 标量类型系统与任意位宽整型
- **标准标量**：`i8`, `u8`, `i16`, `u16`, `i32`, `u32`, `i64`, `u64`, `i128`, `u128`, `isize`, `usize`, `f32`, `f64`, `bool` (`true` / `false`), `void`；
- **任意位宽原生整型**：支持 `u1`~`u128` 与 `i1`~`i128`（如 `u1`、`u2`、`u4`、`u7`），用于硬件寄存器、位域 `@packed struct` 及紧缩枚举底层标签；
- **函数风格标量构造转换（推荐）**：
  ```typescript
  let fd_num: i32 = i32(raw_fd);
  let len: usize = usize(byte_count);
  let val_u32: u32 = u32(val_i32);
  let is_ok: bool = bool(code); // 非零转 true，0 转 false
  ```

### 2. 类型转换四层黄金法则 (Golden Rules of Type Conversion)
> **核心架构契约**：CP 彻底废除 Zig 繁琐强转 Builtins（`@ptrCast`, `@alignCast`, `@intCast`, `@truncate`），确立清晰四层流转转换体系：

1. **第一层：无损自然流转（Implicit Coercion —— 禁止强加 `as` 噪音）**
   - 字面量自动适配：`let a: u64 = 100;`（绝不写 `100 as u64`）；
   - 数值无损拓宽：`u8 -> u16 -> u32 -> u64 -> usize`、`i8 -> i16 -> i32 -> i64`、`i32 -> f64`、`f32 -> f64` 自动隐式流转；
   - 安全包装与权限收紧：`T -> T?`、返回值自动包装进 `T!E`、`*T -> &T`、子类转基类、`*Concrete -> &dyn Trait`；
   - 字节视图隐式流转：只读上下文中 `[]u8`、`[u8; N]`、`cstring` 自动零拷贝流转为 `string`。
2. **第二层：有损截断与重解释（强制显式 `as`）**
   - 高位截断与符号变更：`let small = big as u8;`、`let unsigned = signed_i32 as u32;`、`let int_pi = 3.14 as i32;`；
   - 枚举与数值双向互转：`kind as i32`（底层 `@intFromEnum`）、`raw_int as SocketKind`（底层 `@enumFromInt`）；
   - 动态类型投影：`raw_msg as string`。
3. **第三层：底层裸指针、地址与物理位重解释（强制 `unsafe { ... }`）**
   - 指针与地址强转：`ptr as *TargetType!`（编译器自动织入 `@ptrCast(@alignCast(...))`）；`ptr as usize`（等价 `@intFromPtr`）、`addr as *i32!`（等价 `@ptrFromInt`）；
   - **`@bitCast` 与 `as` 严格界分**：`as` 用于数值截断、符号变更与指针/地址转换；**`@bitCast(expr)`**（或 `@as(T, @bitCast(expr))`）专用于**零转换物理位模式重解释**（如 Tagged Pointer 指针高低位打标、`f32 <-> u32` IEEE-754 位模式互转、`@Vector` 位掩码转换），不改变底层二进制位。
4. **第四层：高阶语义解析与转换（🚨 严禁对字符串用 `as`！走标准库方法）**
   - **❌ 绝对禁手**：`let n = "123" as i32;`；
   - **✅ 正确规范**：`let port: i32 = i32.parse(env_str)?;`、`let text: string = port.toString();`、`let s = string.from(val);`。

### 3. 定长数组、重复初始化、哨兵切片与双轨对象模型
```typescript
// 1. 定长数组类型（[N]T 与 [T; N] 两种写法完全等价互通）
let buf1: [128]u8 = undefined;           // 栈上未初始化缓冲区，零堆开销
let buf2: [u8; 4] = [1, 2, 3, 4];

// 2. 数组编译期重复初始化语法 [val; count]
let zeros: [u8; 256] = [0; 256];
let masks = [0xFF; 64];

// 3. 动态切片与区间截取
let slice: []u8 = buf1[0..len];
let tail: []u8 = slice[offset..];
let head: []u8 = slice[..end];

// 4. 带零结尾哨兵的切片截取语法 (:0) 与 cstring.ptr
let c_sub: [:0]const u8 = c_str_slice[start..end :0];
let raw_c_ptr: cstr = c_str_slice.ptr;

// 5. 裸指针切片化与切片写入（必须置于 unsafe 块内）
unsafe {
    let view: []u8 = raw_ptr[0..len];
    raw_ptr[0..data.len] = data;
}

// 6. 双轨对象模型：静态匿名结构体 vs 动态哈希字典
const static_cfg = { host: "127.0.0.1", port: 8080 }; // 静态零开销结构体
let dyn_dict = #{ "key": "value", "env": "prod" };    // 动态堆哈希字典 Map
```

### 4. 编译期自动推导占位符 (`auto`) 与内省原语
- **`auto`**：仅用于函数形参触发编译期单态化推导：`pub fn print(v: auto)`、`pub fn wrapper(@comptime cb: auto)`；🚨 严禁用于局部变量或结构体字段（`anytype` 仅作历史兼容）。
- **核心内省与散列指令**：`@sizeOf(T)`, `@bitSizeOf(T)`, `@alignOf(T)`, `@typeOf(expr)`, `@typeName(T)`, `@typeInfo(T)`（判断 `.pointer`, `.@"struct"`, `.@"enum"`, `.@"union"` 等）, `@fieldsOf(T)`, `@field(obj, name)`, `@hasDecl(T, name)`, `@hasField(T, name)`, `@as(T, expr)`, `@bitCast(expr)`, `@byteSwap(v)`, `@hash(v1, v2, ...)`, `@compileError(msg)`, `@compileLog(...)`。
- **SIMD 向量与硬件位计数原语**：
  - **内建定长向量类型**：`u8x16`, `u8x32`, `u8x64`, `i16x8`, `i16x16`, `i32x4`, `i32x8`, `u32x4`, `u32x8`, `f32x4`, `f32x8`, `f32x16`, `f64x2`, `f64x4`（映射为 `@Vector(N, T)`，原生支持标量广播 `@splat` 与向量算术 `+`, `-`, `*`, `/`）。
  - **硬件指令内置**：`@Vector(N, T)`, `@splat(v)`, `@clz(v)`, `@ctz(v)`, `@popCount(v)`, `@reduce(op, vec)`, `@select(T, pred, a, b)`（广泛用于字符串/Unicode SIMD 高速扫描）。

### 5. 一等公民 C 字符串体系：`cstr` vs `cstring` vs `string`
| 字符串类型 | 底层物理映射 | 是否带长度 | 安全级别 | 典型应用场景 |
| :--- | :--- | :---: | :---: | :--- |
| **`string`** | `[]const u8` (切片) | ✅ 带长度 | Safe | CP 原生不可变字符串切片 |
| **`cstring`** | `[:0]const u8` / `[:0]u8` | ✅ 带长度 `.len` | Safe | 附带 `\0` 哨兵胖切片，支持 `s[a..b :0]` 与 `.ptr` |
| **`cstr`** | `[*:0]const u8` / `[*:0]u8` | ❌ 无长度 (薄指针) | Safe/Borrow | C 原生 0 结尾薄指针，高效系统 FFI 传参 |
| **`cstr?`** | `?[*:0]const u8` / `?[*:0]u8` | ❌ 无长度 (可空) | Safe/Borrow | 可空 C 字符串指针（如 `getenv` 返回值或可选 FFI 入参） |

- **多态字符串转换 `string.from(val)`**：统一将 `cstr`、`enum`、`bool`、数值及实现 `toString()`（兼容 `to_string()`）的对象零摩擦转换为 `string`。

### 6. 纯正纯后缀修饰符体系 (STRICT POSTFIX NOTATION)
> **最高设计铁律**：彻底废除前置 `?T` 与 `!T`，确立“类型主体居首、修饰状态纯后缀向右展开”：

| 类型标注 | 语义说明 | 映射底层 | 典型示例 |
| :--- | :--- | :--- | :--- |
| `T?` | **可选类型**（可能为 null） | `?T` | `let name: string? = null;` |
| `T!` | **全局推导错误联合**（等价于 `T ! AnyErr`） | `anyerror!T` | `fn read(): usize! { ... }` |
| `T ! ErrorSet` | **具名错误联合** | `ErrorSet!T` | `fn open(): File ! FileErr { ... }` |
| `T ! Err` | **业务动态错误** | `CpResult(T, Err)` | `fn query(): User ! Err { ... }` |
| `T?!` | **可空且可能报错**（全局推导错误集） | `!?T` | `fn find(): User?! { ... }` |
| `T?!E` / `(T?)!E` | **可空且具名错误联合**（`?` 在 `T` 后、`!E` 前） | `E!?T` | `fn find(): User?!DbErr { ... }`；切片写 `(([]u8)?)!E` |
| `(T!E)?` | **外层可选的错误联合**（少用，先判空再判错） | `?E!T` | `fn peek(): (i32!MyErr)? { ... }` |
| `!` / `?!` | **无返回值仅可能报错**（严禁前置 `: !void`，**推荐极简省略 `void` 写 `fn foo()! {}`**，亦支持 `fn foo(): ! {}` / `fn foo(): void! {}`） | `!void` | `pub fn registerActorRuntime()! {}` |

> **三态 `T?!E` 调用侧解包**：先传播错误再判空（`const opt = find()?; if (u := opt) { ... }`），或错误兜底为 `null`（`if (u := find() catch null) { ... }`）；禁止直接写 `if (u := find()?)`。

### 7. 全面 C-ABI 与系统级指针矩阵 (Global Symbol Matrix)
| 语法标注 | 核心语义与底层映射 | 安全级别 | 典型场景 |
| :--- | :--- | :--- | :--- |
| `&T` | **只读安全借用** | 安全 | 函数形参只读视图，零拷贝 |
| `*T` | **安全可变借用** | 安全 | 独占写权限借用，就地修改字段 |
| `move T` / `own T` | **所有权转移** | 安全 | 独占所有权移交，调用方原变量失效 |
| `*T!` / `*T?!` | **单对象强类型裸指针** | unsafe | 解引用 `ptr.*`；**🚨 严禁下标算术 `p[i]`** |
| `*(*T?!)` | **二级可空句柄出参指针**（`*?*T`） | unsafe/FFI | C 库句柄初始化出参（如 `sqlite3_open`） |
| `*!` / `*!?` | **通用弱类型裸指针**（`*anyopaque` / `?*anyopaque`） | unsafe | 对应 C `void*`，**推荐省略 `any`** |
| `[*]T!` / `[*]T?!` | **未定长多项裸指针**（`[*]T` / `?[*]T`） | unsafe | 连续内存缓冲与下标偏移 `p[i]`、切片 `p[0..n]` |
| `[*:0]T!` / `[*:0]T?!` | **0 结尾哨兵裸指针**（`[*:0]T`） | unsafe | C 字符串底层缓冲区操作 |
| `[*]([*:0]u8!)?!` | **字符串指针数组** | unsafe | 命令行 `argv` 指针数组 |
| `[*:null]([*:0]u8?!)?!` | **null 结尾可选字符串指针数组** | unsafe | `posix_spawn` 环境表 `envp` |
| `[*c]T` / `[*c]T?` | **C-ABI 兼容宽松指针（⚠️ 仅限 FFI 边界）** | unsafe/FFI | 对接传统 C 头文件签名，**纯 CP 业务严禁使用** |
| `[]T` / `[]const T` | **动态切片** | 安全 | 可变/只读切片视图 |
| `[N]T` / `[T; N]` | **栈分配定长数组** | 安全 | 固定长度本地缓存 |

### 8. 类型别名与原生运算符矩阵
```typescript
pub type FileDescriptor = i32;
pub type ByteSlice = []const u8;
pub type Callback = @c ((ctx: *!?, status: i32): void)?; // C-ABI 可选函数指针类型
pub type ArrowCb = (*i32, i32) -> bool;                   // 箭头函数签名写法
pub type SimpleCb = fn (x: u8) bool;                     // Zig 兼容简写函数类型
```
- **算术**：`+`, `-`, `*`, `/`, `%`；**环绕运算**：`+%`, `-%`, `*%`；**饱和运算**：`+|`, `-|`, `*|`, `<<|`
- **位运算**：`&`, `|`, `^`, `~`, `<<`, `>>`；**比较运算**：`==`, `!=`, `<`, `<=`, `>`, `>=`
- **复合赋值**：`=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`, `+%=`, `-%=`, `*%=`, `+|=`, `-|=`, `*|=` , `<<|=`, `??=`（空值合并赋值：`lhs ??= rhs`，当且仅当 `lhs == null` 时计算 `rhs` 并赋值，零运行时开销短路求值）
- **空值与链式解包**：`?.`（可选链：如 `user?.profile?.name`）、`.?`（强制解包可空值，空则 panic）、`??`（严格短路空值兜底，直译原生 `orelse`，右侧支持 `@panic`/`return` 或副作用调用且仅在左侧为 `null` 时求值）、`orelse`（上下文软关键字空值/错误兜底）
- **逻辑与管道**：`&&`, `||`, `!`（智能体统一写 `&&`/`||`；`and`/`or` 仅作为编译器上下文软关键字兼容）、`|>`（管道：`data |> filter() |> process()`）

---

## 四、 裸指针机制、Unsafe 操作、内嵌汇编与逃逸舱 (Raw Pointers, Unsafe & Inline Asm)

### 1. 变量常量性与指针只读性的正交解耦（`&v` 取址与 `*T!` 互操作）
> 牢记：**`*T` 是安全可变借用，不是指针！** 裸指针类型必须带尾置 `!`（单级 `*T!` / `*const T!`，二级 `**T!` / `**const T!`），永不触发自动析构。`&v` 回收为纯取址运算符，可直接初始化裸指针变量：
1. **`const p: *T! = &v;`（或 `*v!`）**：指针自身不可重新指向，但可通过 `unsafe { p.* = val; }` 修改目标内存；
2. **`let p: *const T! = &v;`**：指针变量可重新赋值指向新地址，但目标内存绝对只读；
3. **`const p: *const T! = &v;`**：双重不可变。

### 2. 获取变量裸指针与裸指针转换矩阵 (`unsafe` 内)
```typescript
let num: i32 = 100;
let v: i32 = 42;
unsafe {
    // 方式一：前置 * 与尾置 ! 直接取裸指针
    let p: *i32! = *num!;
    p.* = 200;
    let pp: **i32! = **p!;
    pp.*.* = 300;

    // 方式二：从借用显式转换为裸指针
    let p_ro: *const i32! = &v as *const i32!;
    let p_rw: *i32! = *v as *i32!;

    // 完整裸指针转换矩阵
    let p_u8: *u8! = p as *u8!;          // 按位重解释 (自动 @ptrCast(@alignCast))
    let addr: usize = p as usize;         // 指针 -> 物理地址
    let restored: *i32! = addr as *i32!;  // 地址 -> 指针
    let generic: *! = p as *!;            // 转为 *anyopaque

    let buf: [4]u8 = [1, 2, 3, 4];
    let many: [*]u8! = buf as [*]u8!;     // 数组 -> 多项指针
}
```

### 3. `unsafe { ... }` 拦截边界 (`E0209` / `E0230` / `E0231`) 与自动解引用 [SYNC_PENDING: 2026-12-21]
未包裹在 `unsafe {}` 内的底层内存操作将触发编译拦截：
1. 基础标量裸指针解引用 (`E0209`)：`p.* = 100`、`let v = p.*;`；
2. 底层裸指针类型转换 (`E0209`)：`p as *T!`、`p as usize`；
3. 裸指针切片化与切片写入 (`E0209`)：`raw_ptr[0..len]`、`raw_ptr[0..len] = data;`；
4. C-FFI 外部裸函数调用与 **`unsafe fn`** (`E0209`)：调用标记了 `unsafe fn` 的危险函数必须在 `unsafe {}` 内；
5. **Safe CP 零手工堆内存管理铁律 (`E0230` / `E0231`，`cpc check --strict-raii` / `CPC_STRICT_RAII=1` / `cpc brief --strict-raii`)**：
   - **`E0230`**：禁止在 `unsafe {}` 之外直接调用 `Allocator.{alloc,dupe,dupeZ,free,create,destroy,realloc}`；
   - **`E0231`**：禁止在 `unsafe {}` 之外直接使用无自动析构的裸 Zig 容器（`std.ArrayListUnmanaged` / `std.ArrayList` / `std.StringHashMapUnmanaged` / `std.AutoHashMapUnmanaged`）；
   - **唯一正道**：业务代码与生态包统一使用带 `~init()` 的 CP 原生 RAII 容器（`cap:col` 的 `OwnedBytes` / `OwnedStr` / `ManagedVec<T>` / `CpVec<T>`、`Map`、`Set`）、含 `~init()`/`~errinit()` 的 `struct`/`class` 或 `@arena` 作用域分配器（支持注入 `FailingAllocator` / `ArenaAllocator`，零手写 `alloc.free` 与 `errdefer`）；底层容器内部实现必须显式隔离在 `unsafe { ... }` 内。
- **🚨 自动解引用铁律**：通过单级结构体指针/借用访问成员字段时**全自动解引用**（写 `alloc.is_active = true;`）；对于多级裸指针（如双指针 `pp: **User!`），支持显式逐级解引用访问字段：`pp.*.age = 45;`！

### 4. 原生内联汇编表达式 (`@asm(...)` / `asm volatile (...)`)
```typescript
@asm("nop");
asm volatile ("nop");

let rc = asm volatile (
    "local.get %[ptr]\nlocal.get %[expected]\nmemory.atomic.wait32 0\nlocal.set %[ret]"
    : [ret] "=r" (-> u32),
    : [ptr] "r" (&ptr.raw), [expected] "r" (expect)
);
```

### 5. `zig { ... }` 原生逃逸舱与多级点路径值类型 (`Dotted Path Types`)
- 脱离 CP 借用检查，直通底层 OS 原生能力，支持内嵌于模块顶层、`class`/`struct` 内部及 `enum` 内部；
- **多级命名空间点路径类型与 `zig` 块类型别名直通**：在参数、字段或返回值类型注解中使用多级点路径类型（如 `alloc: std.mem.Allocator`、`slice: jsc.ZigString.Slice`）或在 `zig { ... }` 块中声明的 `const T = ...` 别名时，编译器自动识别其为外部原生值类型并保留完整路径，**不会像普通 `class` 那样附加 `*` 堆指针前缀**；
- 🚨 严禁使用带下划线的 `__zig__`。

---

## 五、 函数系统、形参契约、闭包、静态容器与泛型 (Functions & Generics)

### 1. 函数声明与正交形参传递契约矩阵
> **正交黄金法则**：
> - **接收者（首参无类型）**：修饰符在前（只读**直接省略 `_`**；可变写 **`*_`**；移动所有权写 **`move _`** 或 **`own _`**）。
> - **具名参数（有类型）**：可变修饰符在 `:` 后的类型位写 **`v: *T`**（编译器自动推导是值拷贝本地可变还是可变引用借用！）；所有权修饰符在参数名前写 **`move v: T`** 或 **`own v: *T`**。
> - **绝对禁手**：具名参数严禁写 `*v: T`、`let v: T`、`mut v: T` 或 `v: move T`！

```typescript
// 1. 默认只读参数（默认不可变！函数体内禁止重新赋值或修改字段）
fn inspect(data: Point, limit: i32) {
    // limit = 10; // ❌ 编译报错 E0201：parameter 'limit' is a read-only borrow
    print(data.x, limit);
}

// 2. 统一可变具名参数（v: *T —— 编译器自动推导值拷贝 vs 可变借用！）
// 2.1 函数体内对 cursor 直接重赋值 -> 编译器自动按本地可变值拷贝处理（不走借用检查，对调用方无副作用）
fn accumulate(cursor: *usize, steps: usize): usize {
    cursor += steps;
    return cursor;
}
// 2.2 函数体内修改 pt 字段 -> 编译器自动作为独占可变借用处理（就地修改调用方数据）
fn modifyPoint(pt: *Point, dx: i32) { pt.x += dx; }

// 3. 类型化裸指针形参（unsafe 级别）
fn rawOperation(ptr: *i32!) { unsafe { ptr.* = 100; } }

// 4. 所有权转移参数（move v: T / own v: *T，修饰符在参数名前，调用方原变量失效）
fn consumeUser(move u: User) { u.saveToDb(); }
fn consumeBuffer(own buf: Buffer) { drop(buf); }

// 5. 函数返回签名铁律（有返回值必写 `: ReturnType`；无返回值一律省略 `: void`！）
fn getCount(): usize { return 42; }                 // ✅ 有返回值必须写 `:`
fn logMessage(msg: string) { ... }                  // ✅ 无返回值直接省略 `: void`（严禁写 `: void`）
fn flushSocket()! { ... }                           // ✅ 仅可能报错的无返回值函数
fn findToken()?! { ... }                            // ✅ 可空且可能报错的无返回值函数
fn writeExact(): void ! std.Io.Writer.Error { ... } // 点路径显式错误集

// 6. 编译期自动推导参数（彻底淘汰 any，泛型入参用 auto）、unsafe 函数声明与内联修饰符 (@inline)
fn handleCallback(@comptime callback: auto) { ... }
pub unsafe fn direct_io_write(ptr: [*]const u8!, len: usize): ! { ... }
@inline pub fn fastAdd(a: i32, b: i32): i32 { return a + b; } // 发射为 pub inline fn

// 7. 契约式设计注解 (@pre 与 @ret —— 函数级前置与返回值后置断言)
pub fn divide(a: i32, b: i32): i32
    @pre(b != 0)
    @ret(ret >= 0)
{
    return a / b;
}
```

### 2. 匿名函数、闭包 (`=>`) 与函数类型
```typescript
// 1. 胖箭头表达式闭包与多行块闭包
let add = (a: i32, b: i32) => a + b;
let logger = (msg: string) => {
    print("[LOG]", msg);
};

// 2. move 捕获外部所有权进入闭包（常用于跨线程 spawn）
let task = spawn.cpu (move payload) => {
    processHeavy(payload);
};

// 3. 标准函数类型标注与别名
fn apply(x: i32, y: i32, op: (i32, i32): i32): i32 {
    return op(x, y);
}
pub type Predicate = fn (x: u8) bool; // Zig 兼容函数类型简写
```

### 3. 泛型、常量泛型、全大写泛型推导与类型函数
```typescript
// 1. 类型泛型与多 Trait 约束 (+)
fn map<T, U>(list: []T, func: (T): U): []U { ... }
fn processStream<T: Reader + Closer>(stream: *T) { ... }

// 2. 全大写多字符泛型占位符自动识别（如 UD, CTX, SOCKET）
// 编译器自动识别全大写标识符为泛型类型，保留值/泛型透传不强加 * 指针前缀
pub class App<UD, CTX> {
    pub data: UD;
}

// 3. 标量与多维数组常量泛型
fn makeBuffer<const N: usize>(): [N]u8 {
    return [0; N];
}
pub class Tensor<T, const shape: [usize; 2]> {
    pub data: [T; shape[0] * shape[1]];
}

// 4. 泛型类型生成函数 (Type Functions，映射 Zig fn(comptime T: type) type) & 类型标识符实参
pub fn MaybeOwned(comptime Allocator: type): type {
    return struct {
        allocator: Allocator,
        is_owned: bool = false,
        pub fn init(alloc: Allocator): Self {
            return Self{ allocator: alloc, is_owned: false };
        }
    };
}
let trimmed = std.mem.trim(u8, raw_str, " \t"); // 支持原生类型标识符 (u8/i32/usize) 直接作为实参
let is_same = std.mem.eql(u8, slice_a, slice_b);
```

### 4. 方法接收者（Receiver）统一规范：省略 `_` vs `*_` vs `move _`
- **只读实例方法**：**直接省略首参 `_`**（如 `pub fn text(): string { return _.body; }` 或 `return body;`，编译器拦截冗余显式只读 `_` `E0123`）；
- **独占可变方法**：首参必须显式声明为 **`*_`**（如 `pub fn init(*_, url: string)`、`pub fn reset(*_) { _.remaining = 0; }`）；
- **所有权消耗方法**：首参声明为 **`move _`**（或 **`own _`**）；
- **静态方法**：冠以 `static` 修饰，不含接收者，通过 `ClassName.method()` 调用；
- **🚨 绝对禁手**：**严禁书写 `self`、`this`、`*this` 或 `mut _`（触发 `E0121` / `E0104` 报错）！**

### 5. 纯静态命名空间容器与 `static { ... }` 静态块 (`static class` / `static struct` / `static { ... }`)
- **纯静态容器** (`static class` / `static struct`)：内部所有字段、常量与方法**默认全自动静态**，无需逐个写 `static`；**严禁实例化**（`new` 或 `{}` 报错）、**严禁声明 `init`/`~init`**、**严禁 `extends` 继承**；支持 `pub`/`priv`。
- **混合容器 `static { ... }` 分组块**：在同时包含实例字段与批量静态成员的 `struct` / `class` / `enum` 内，可直接用 `static { ... }` 包裹一组静态函数、静态字段与常量（块内自动视为 `static`，无需每行重复写 `static`；严禁在块内声明 `init`/`~init`/`_` 实例方法）。
- **调用规范**：`struct` 与 `class` 实例/静态规则完全统一；若以 `Type.method(...)` 形式调用未加 `static` 的实例方法且未将实例作为首参传入，编译器将按调用点缺失接收者报 `E0219`（并仅在方法体未引用任何实例状态时中性提示可考虑移入 `static { ... }`）。

---

## 六、 面向对象、枚举、联合体与 C-FFI 布局 (OOP, Enums, Unions & C-FFI)

### 1. 结构体 (`struct`) 与 类 (`class`) 清晰边界
- **`struct`（纯栈分配，无需 `new`，成员默认 `pub`，无继承）**：
  - 无 `~init()` 且全为 Copy 字段 -> POD 值类型，直接赋值发生物理值拷贝；
  - 声明 `~init()` -> 栈上 Move-Only RAII 句柄（如文件句柄、锁守卫），离开作用域自动确定性析构；
  - 声明 `ref struct` -> 栈绑定借用视图，允许持有借用字段，严禁跨 `spawn`/`await` 或 `return` 逃逸；
  - 实例化使用 `Point{ x: 10, y: 20 }` 或静态工厂 `FileHandle.open(...)`。
- **`class`（堆分配引用语义，必须 `new`，成员默认 `priv`，支持 `extends`/`super`/`Box<dyn Trait>`）**：外部公开成员必须显式加 `pub`；
  - **私有哈希前缀标识符 (`#identifier`)**：支持 `#ext: *!;` 声明硬隔离私有字段，杜绝符号遮蔽；
  - **零样板默认 `init` 自动合成**：若类包含字段且未手写 `fn init`，编译器自动合成全字段参数构造器 `new Class(f1, f2, ...)`；
  - **流式迭代器契约**：任何实现 `fn next(*_): Item?` 的类直接支持 `for (n of stream)`；
  - **内嵌 `zig { ... }`** 与 **常量**：`class` / `struct` 内部允许直接内嵌 `zig { ... }`。
- **单继承、构造/析构钩子与 `super`**：
  - 使用 `class Child extends Parent`（亦支持内联契约 `class Dog extends Animal implements Printable`）；
  - 子类构造中通过 **`super.init(...)`** 调用父类初始化；通过 `super.method(...)` 调用父类方法；
  - 构造函数为 `init(...)`（仅 `class` 实例化 `new Class(...)` 调用）；唯一析构函数为 **`~init() { ... }`**（`struct`/`class` 均可声明，无参无返回值、双重幂等，离开作用域自动触发，亦可手调 `x.~init()` 或用 `drop(x)` 提前消耗释放；**`release` 无论是否带参一律为普通方法，不再作为析构函数**）。

### 2. 枚举全特性与自洽映射体系 (Enums)
> **可见性与静态规则**：与 `struct` 一致，**`enum` 内部所有变体与成员方法默认即为 `pub`（禁止加冗余 `pub`）**；实例方法省略只读 `_`，静态方法必须显式标注 `static fn`。
```typescript
// 1. 指定底层整数位宽、特殊逃逸标识符、内嵌实例/静态方法（成员默认 pub，无需写 pub）
pub enum FetchRequestMode: u2 {
    same_origin = 0,
    @"no-cors" = 1,       // 逃逸含连字符或保留字的标识符
    cors = 2,
    navigate = 3,

    fn isCors(): bool {
        return _ == .cors || _ == .@"no-cors";
    }

    static fn defaultMode(): FetchRequestMode {
        return .cors;
    }
}

enum TaskState { Idle = 0, Running = 1, Completed = 2 }

let st = TaskState.Running;
let name = st.name;                   // "Running"（官方内置内省属性，底层 @tagName）
let code = st as i32;                 // 1（首选：直接强转获取底层数值）
let from_int = TaskState(2);          // TaskState.Completed（函数风格反向构造）
let from_get = TaskState.get("Idle"); // TaskState?（首选静态查找，等价兼容 fromName("Idle")）
let has_idle = TaskState.has("Idle"); // bool（编译期静态存在性判断）

// 2. 开放枚举（Open Enum）：末尾使用 `_` 允许承载任意未命名整型值
pub enum ExtFlag: usize { none = 0, _ }
```

### 3. 联合体与带标签联合体 (Unions & Tagged Unions / ADT)
```typescript
// 1. 带载荷强类型联合枚举（Tagged Union / ADT，映射 Zig union(enum)）
pub enum Task {
    Idle,
    Text: string,
    Move: [i32, i32],
    Compute: { batch: i32, priority: i32 },
}
// 上下文点前缀简写构造（变量/传参/返回值类型已知时省略枚举名）：
let t1: Task = .Idle;
let t2: Task = .Text("hello");
let t3: Task = .Move [15, 25];                   // 元组载荷直接接方括号
let t4: Task = .Compute { batch: 200, priority: 7 };

// 2. C-ABI 兼容重叠联合体（映射 Zig extern union）
pub @c union SocketAddr { addr4: struct_in_addr, addr6: struct_in6_addr }

// 3. 紧凑位内存联合体与无标签裸联合体
pub @packed union PackedBits { raw: u32, flag: u8 }
pub union ValueUnion { int_val: i32, byte_val: u8 }
```

### 4. C-FFI 零样板头文件吸纳、导出修饰符与系统布局装饰器
> **`@c { ... }` vs `pub @c { ... }` 极简契约**：
> - `@c { ... }` 声明**仅当前模块内可见**；**`pub @c { ... }`** 声明**向外部模块导出**。
> - 块内直接写 `fn`、`struct`、`union`、`enum`、`type`、`const`，**无需再写重复的 `pub` 或 `extern`**；无返回值 C 函数**同样直接省略 `: void`**！
```typescript
// 1. @c { ... }（模块私有）与 pub @c { ... }（模块导出）
pub @c {
    "stdio.h",
    "zlib.h",
    type z_streamp = *z_stream!;
    struct z_stream { next_in: [*]const u8!; avail_in: u32; }
    fn zlibVersion(): cstr;
    fn deflateEnd( strm: z_streamp); // 无返回值直接省略 : void
}
* = c.puts("Hello via C-FFI");

// 2. @c("alias") 符号重命名导入
@c("phr_parse_request")
pub fn parse_http_request(buf: cstr, len: usize): i32;

// 3. 单行外部变量/函数声明与导出 C-ABI 函数（无返回值一律省略 : void）
@c fn getpid(): i32;                        // 极简无 extern 单行外部 C 函数声明
pub extern fn mimalloc_free(ptr: *!);       // 显式 extern 外部 C 函数声明（省略 : void）
extern const c_global_version: u32;         // 外部 C 符号常量/变量 (extern const / extern let)
@c pub fn on_open_trampoline(s: *!) { ... } // 生成 callconv(.c)
```

| 装饰器注解 | 语义与底层发射 | 典型应用场景 |
| :--- | :--- | :--- |
| **`@c struct Bar { ... }`** | 严格遵循 C-ABI 内存对齐（映射 `extern struct`，兼容 `@extern`） | 物理结构与 C 头文件对齐 |
| **`@c union Bar { ... }`** | 严格遵循 C-ABI 内存重叠联合体（映射 `extern union`） | `SocketAddr` 网络地址复用 |
| **`@root struct Name { ... }`** | 映射至 Zig 文件顶层根作用域 `@This()`，带防遮蔽隔离 | 迁移 Zig“文件即结构体”模块 |
| **`@value struct Compact { ... }`**| 紧凑 POD 值结构体，按值传递无指针与析构守卫开销 | 短索引、句柄包装器 |
| **`@packed struct/union`** | 紧凑位域内存布局（支持 `u1`~`u7` 位宽），无对齐填充 | 网络协议头、硬件寄存器 |
| **`@opaque struct/class Baz`** | 不透明类型句柄（映射 `pub const Baz = opaque {};`） | `us_loop_t`、`App` 等 C 内核句柄 |
| **`@align(N)`** | 字段或类型级物理内存对齐（如 `@align(16) buf: [64]u8`） | SIMD 与缓存行物理对齐 |
| **`@refCount(cleanup)`** | 自动侵入式引用计数（提供 `.ref()` 与 `.deref()` 归零清理） | 共享套接字与资源池 |
| **`@c fn` / `@c pub fn`** | 强制 C 调用约定（`callconv(.c)`），**彻底替代 `@callconv`** | C 回调跳板与动态库导出 |

### 5. Trait 契约体系、默认方法、内置 Trait 与动态分发
```typescript
pub trait Printable {
    fn format(_): string;
    // Trait 支持直接编写带函数体的默认实现方法
    fn display(_) { print(_.format()); }
}

// 支持内联 implements 与独立 impl 两种实现语法
pub class Dog implements Printable {
    name: string;
    pub fn format(_): string { return _.name; }
}
impl Printable for i32 {
    fn format(_): string { return _.toString(); }
}

// 异构胖指针容器 (Box.new) 与运行时 O(1) downcast<T>() / downcast_mut<T>()
let handlers: Vec<Box<dyn EventHandler>> = Vec.new();
handlers.push(Box.new(NetworkHandler.init()));
if (net := handler.downcast<NetworkHandler>()) { net.flush_socket(); }
if (net_mut := handler.downcast_mut<NetworkHandler>()) { net_mut.reset(); }
```
- **5 大内置 Trait**：`Comparable`, `ToString`, `Clone`, `Hash`, `Debug`（标量天然实现，类可通过自定义方法或 `@[...]` 派生宏满足）。

---

## 七、 字面量、解构赋值与全景 `switch` 模式匹配 (Destructuring & Switch)

### 1. 纯正 CP 字面量与现代解构赋值（支持整体 / 局部五态借用与所有权转移）
```typescript
// 1. 纯正字面量（严禁 Zig .{} 与 &.{}）
const hex = 0xFF; const bin = 0b1010; const oct = 0o755; const ch: u8 = '\n';
const pair = [10, 20];
const obj = { name: "cp", port: 8080 };
let empty_slice: []u8 = [];
let dict = #{ "key": "value" };

// 2. 数组多模式解构（支持尾展开、首尾双端提取与通配符 * 忽略）
const [a, b] = [100, 200];
const [head, ...tail] = [1, 2, 3, 4];          // tail 为切片视图
const [startVal, ..., endVal] = arr;           // 首尾双端提取，忽略中间元素
const [first, *] = [10, 20];                   // 忽略元素用 *，严禁用 _

// 3. 对象解构五态矩阵（整体/局部只读、可变借用与显式 move；局部字段支持分离并行借用！）
const { x, y } = pt;                           // 默认只读提取（零析构）
const { id, name: userName } = user;           // 重命名映射为局部变量 userName
const { handlers: h, port } = *_;              // 整体可变借用容器（与子字段互斥）
const { *left: ml, *right: mr, label } = box;  // 局部成员分离可变借用（不同字段合法并行修改！）
const { res: r, tag } = move holder;           // 整体所有权转移（r 接管 RAII 析构）
const { move res: r, tag } = holder;           // 单字段所有权转移（仅 r 接管 RAII 析构）
const { id, ...extraProps } = user;            // 剩余字段打包为强类型匿名结构体 extraProps
const { id, ... } = user;                      // 忽略其余字段
```

### 2. 全景 `switch` 模式匹配体系
```typescript
switch (expr) {
    // 1. 枚举变体、载荷解构与剩余字段打包
    .Move [x, y] => { updatePos(x, y); },
    .Compute { batch, priority } => { processBatch(batch, priority); },
    .Compute { ...fields } => { print(fields.batch); },
    .Text text => { print(text); },

    // 2. 分支原位可变借用修改 (|*ptr|)
    .Active => |*u| { u.score += 10; },

    // 3. Walrus 子模式绑定、动态类型分支与编译期字段匹配
    s := 90..=100 => s * 2,
    w: AIWorker => w.work(100),
    @field(Tag, "foo") => 100,

    // 4. 多模式联合、区间与 if 守卫
    400 | 401 | 403 => "Client Error", // 首选竖线 | 联合（编译器亦兼容逗号 400, 401, 403 =>）
    1..=10 => "Small Range",
    1...ARES_ENOSERVER | -ARES_ENOSERVER...-1 => "Ares Range", // 支持常量端点与负数范围
    { age, role } if age >= 18 && role == "Admin" => "Superuser",

    // 5. 原生三态 & 错联合匹配（含动态 Err 状态码解构、载荷错误与 downcast）
    ok_val => handleOk(ok_val),
    err(404, msg) => handleNotFound(msg),
    err(code, msg) => handleHttpCode(code, msg),
    err(.Move [x, y]) => handleMoveErr(x, y),
    err(e: TimeoutError) => retry(e.retry_after),
    err(e := SqlError) => logSql(e.sql_state),
    err.InvalidPadding => handleInvalidPadding(),
    err(e) => handleGenericErr(e),
    null => handleNull(),

    // 6. 通配兜底
    else => handleFallback(), // 亦支持 * =>
}
```

### 3. 字符串模板插值（必须反引号）、一等公民内置 `JSON` 与 `RegExp`（无需 `import`）及管道 (`|>`)
- **`JSON` 与 `RegExp` 均为语言全局内建一等公民，无需任何 `import`**：
  - **`JSON.stringify(val)`**：将任意结构体、类、数组、字典或基础值序列化为 `string`；
  - **`JSON.parse<T>(str)?` / `JSON.parse(T, str)?`**：强类型零拷贝直接反序列化为目标类型 `T`，0 中间容器开销；
  - **`JSON.parse(str)?` / `JSON.parse(allocator, str)?`**：动态解析为 CP 自研 SIMD 零拷贝流式 `JsonValue` 树，支持 `.isObject()`, `.isArray()`, `.get("key")`, `.getIndex(0)`, `.asString()`, `.asNumber()`, `.asBool()`, `.len()` 等人体工程学方法；无论是否引入 `cap:json`，行为 100% 统一；
  - **`RegExp`**：支持 TypeScript 风格正则字面量 **`/pattern/flags`** 及 `new RegExp(pattern, flags)`，自动确定性 RAII 释放。
```typescript
let summary = `Agent ${agent_name} executed ${task_count} reductions.`;
let json_str = JSON.stringify({ id: 1, name: "cp" });                   // 无需 import
let cfg = JSON.parse<ServerConfig>(raw_body)?;                          // 强类型反序列化，无需 import
let dyn_val = JSON.parse(raw_body)?;                                    // 动态 SIMD 零拷贝 JsonValue，无需 import
if (dyn_val.isObject()) {
    let name = dyn_val.get("name")?.asString() ?? "default";
}
let email_regex = /^[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,}$/i; // 无需 import
let re_alt = new RegExp("^hello [a-z]+$", "i");                         // 二者等价
let ok = email_regex.test("dev@cp-lang.org");

let r1 = x |> mul(2);                          // 默认传入首参 -> mul(x, 2)
let r2 = r1 |> add(5, *);                      // 通配符 * 指定插槽 -> add(5, r1)
let trimmed = "  cp  " |> .trim();             // 直接调用方法
move user_obj |> modify_user(*);               // 管道所有权转移 (move)
let cfg = "config.txt" |> load_config(*)?;     // 管道尾部直接附加 ? 冒泡或 ?? 兜底
```

---

## 八、 控制流、守卫三剑客与流式类型收窄 (Control Flow & Guard Trinity)

### 1. 条件语句、海象只读与可变指针就地解包 (`*val :=`)
> **强制圆括号铁律**：`if`、`while`、`for` 头部必须加小括号 `(...)`。
```typescript
// 1. 只读海象解包 (val :=)
if (timer := heap.pop()) { timer.callback(timer.ctx); }
while (line := reader.nextLine()) { processLine(line); }

// 2. 可变指针就地解包 (*val :=) —— 零拷贝修改 Option 内部值
if (*val := state) { val = 200; }
while (*item := buffer.next()) { item.processed = true; }
```

### 2. 守卫控制流三剑客（The Guard Trinity: `||` / `??` / `?` + 发散语句）
```typescript
while (i < max_len) {
    let cur = items[i];
    i += 1;

    // 1. || 布尔条件守卫：false 时触发右侧发散语句 (continue / break / return)
    is_valid(cur) || continue;
    (cur < 100) || break;
    check_auth(cur) || return 403;

    // 2. ?? 空值守卫解包：null 时触发发散，非空直接解包赋值
    let entry = fetch_next_opt() ?? continue;
    let user = find_user(id) ?? return null;

    // 3. ? 错误联合/万能降级解包：error 或 null 时触发发散，成功直接解包赋值
    let packet = read_socket() ? break;
    let res = execute_step() ? return err(500, "step failed");

    // 4. ? 多行块降级与双重链式解包：支持多行语句，且对 (?T)! 自动先剥错误再剥空值
    let item = fetch_nested_opt_or_err() ? {
        log.warn("fetch failed or empty");
        return null;
    };
}
```

### 3. 流式类型智能收窄 (Flow-Sensitive Type Narrowing)
- `if (u != null)` 块内自动收窄为 `User`；`if (u != null && u.age >= 18)` 右侧享收窄；
- `if (ptr == null) return;` 之后代码 `ptr: *T!?` 自动收窄为非空裸指针 `*T!`。

### 4. 循环遍历 (`for ... of`)、跨层标签与具名代码块带值跳出
```typescript
for (i of 0..10) { print(i); }          // 半开区间（闭区间用 0..=10）
for (item of items) { process(item); }  // 只读遍历（遍历期间禁止修改 items）
for (*item of items) { item.active = true; }
for (move item of items) { consume(item); }

// 步进表达式 while 与编译期 inline while
let i: usize = 0;
while (i < 10) : (i += 1) { ... }
inline while (n > 0) { ... }

// 具名标签跨层跳出与继续 (break :label / continue :label)
outer: for (x of rows) {
    for (y of cols) {
        if (skip(x, y)) continue :outer;
        if (found(x, y)) break :outer;
    }
}

// 具名标签块与匿名表达式块带值跳出 ({ ... break expr; }) + 可选链 (?.) 与强制解包 (.?)
let nickname = user?.profile?.nickname;
let computed = init_blk: {
    if (cached != null) break :init_blk cached.?;
    break :init_blk computeExpensive();
};
let direct_val: i32 = ({ let base = 50; break base * 2; });
* = computeExpensive();       // 忽略未使用返回值必须用 `* = expr;`（或 `let * = expr;`），严禁 `_ = expr;`！
const [h, *, t, ...] = items; // 解构忽略元素用 `*`，方法接收者唯一保留 `_`
```
- **分号可选与 ASI**：语句末尾分号 `;` 可选，推荐使用分号保证工程清晰度；历史关键字 `match` 兼容等同于 `switch`，统一首选 `switch`。

---

## 九、 统一原生错误体系：AnyErr、动态业务 Err 与具名联合 (Unified Error Architecture)

### 1. 错误返回类型全景分类矩阵
| 错误类型形态 | 函数返回值签名 | 抛出语法 | 规则与约束说明 |
| :--- | :--- | :--- | :--- |
| **全局即席错误** | `T!` 或 `T ! AnyErr` | `return err.NotFound;` | 只能返回静态标签，禁止动态装箱（`error` / `Error` 为 `err` / `Err` 别名，首选 `err`） |
| **业务动态错误** | `T ! Err` 或 `T ! err` | `return err("msg");`<br>`return err(404, "msg");` | `Err`（`code: i32, msg: string, cause: ?*anyopaque`），签名显式 `T ! Err` |
| **具名错误集合** | `T ! FileErr` | `return FileErr.NotFound;`<br>或 `return .NotFound;` | `err FileErr { NotFound }` 声明，直接返回变体 |
| **多错误集合并** | `T ! FileErr \|\| NetErr`<br>`T ! FileErr \|\| err{Timeout, Canceled}` | 直接返回子错误变体或 `.Timeout` | 零成本原生错误集联合（支持具名错误集与匿名即席 `err{...}` 合并） |
| **混合动态升格** | `T ! FileErr \|\| Err` | 返回具名错误或 `err(...)` | 具名错误自动升格包装为 `Err` |
| **结构体/类错误** | `T ! MyStructErr` / `MyClassErr` | `return err(MyStructErr{...});` | Struct 错误栈零开销；Class 错误堆分配支持 `cause` |
| **枚举错误（含载荷）** | `T ! TaskErr` | `return err(TaskErr.Move(1, 2));` | 支持简单状态码枚举与带载荷枚举变体 |

### 2. 错误自动提升、`from` 声明式桥接与降级传播
```typescript
// 1. 枚举声明式 from 自动错误提升（在 ? 冒泡时自动转换子错误）
pub enum AppErr {
    Io(FileErr) from FileErr,
    Net(NetErr) from NetErr,
}
// 亦支持在目标错误类型内定义 pub fn from(e: SourceErr): Self

// 2. 错误冒泡、降级 (? fallback) 与带参 catch
const file = openFile("config.json")?;
const host = ping("bad.host") ? "127.0.0.1";          // 单问号后接默认值直接降级
const cfg = load_config("a.json") catch e => #{ port: 8080 };
const port = parsePort(s) catch 8080;
process() catch err => { print("Failed:", err); };
const buf = allocator.alloc(u8, 1024) catch unreachable; // unreachable 断言绝不失败，否则崩溃

// 3. 动态错误挂载底层原因链 (.with_cause) 并在 switch 中 downcast 还原
let wrapped = Err.init(500, "failed").with_cause(move box_err); // 挂载 Box<dyn Trait> 胖指针原因链
```

### 3. 确定性资源释放 (`defer` 与 `errdefer`)
```typescript
fn processFile(path: string): ! {
    let file = openFile(path)?;
    defer file.close();       // 离开作用域必执行清理
    let conn = connect()?;
    errdefer conn.abort();    // 仅当后续发生错误早退时执行清理
    file.pipeTo(conn)?;
}
```

---

## 十、 特殊代码块、编译期元编程、内置派生宏与 AOP 装饰器 (Comptime, Macros & Reflection)

### 1. 五大原生代码块矩阵
| 代码块语法 | 核心语义与职责 | 安全边界 |
| :--- | :--- | :--- |
| `unsafe { ... }` | 允许裸指针解引用、强转与裸切片写入 | unsafe |
| `zig { ... }` | Native Zig 原生逃逸舱（严禁 `__zig__`） | 底层交互 |
| `arena { ... }` | 作用域区域分配器：支持语句/表达式返回值，退出时 $O(1)$ 销毁（如 `let v: i32 = arena { let p = @alloc(64); ... };`） | 安全 |
| `fuzz <name>(<data>) { ... }` | 一等公民模糊测试块：内置语料变异驱动，支持 `cap test --fuzz` (LLVM libFuzzer + ASan) 与 `--repro` 崩溃复现 | 测试 |
| `@c { ... }` | 内联 C 头文件吸纳块（`"stdio.h"`）与 C 原型混合声明 | FFI |

### 2. 编译期元编程、静态计算块与 `@map` 完美哈希表
```typescript
// 1. 编译期求值 const VAL = @{ ... };、三元 @if 与块级 @if / @else
const COMPUTED_SIZE = @{ let a = 15; a + 25 };
const ARCH_TAG = @if (target_os == .linux) "epoll" else "kqueue";
@if (is_debug) {
    let trace = true;
} @else {
    let trace = false; // 死分支编译期彻底修剪
}

// 2. 编译期纯计算函数（显式调用必须加 @ 前缀）与静态循环展开
comptime fn getPageSize(n: usize): usize { return n * 4096; }
const PAGE_4 = @getPageSize(4); // 编译期折叠为 16384
comptime { assert(@sizeOf(SocketAddr) == 128); }
inline for (field of fields) { processField(field); }
@for (i of 0..4) { ... }

// 3. 类型内省与底层 SIMD/位计数/原子原语（用于 ptr/collections/unicode/string/sync 高性能库）
// 反射内省：@This(), @typeInfo(T) (.pointer / .@"struct" / .@"enum" / .@"union"), @is_nest, @panic(msg)
// 位重解释与地址：@bitCast(expr), @intFromPtr, @ptrFromInt, @intFromEnum, @enumFromInt, @intFromBool, @bitSizeOf, @byteSwap
// SIMD 向量与位计数：@Vector(N, T), @splat, @clz, @ctz, @popCount, @reduce, @select, @atomicLoad, @atomicStore

// 4. 编译期静态完美哈希查找表 @map（O(1) 零堆分配查找）
const ACL_MAP = @map(ACL, {
    "private": .Private,
    "public-read": .PublicRead,
});
let acl = ACL_MAP.get("public-read"); // 返回 ACL?
let ok = ACL_MAP.has("private");      // 返回 bool
```

### 3. 8 大官方内置派生宏 (`@[...]`) 与自定义宏
> **最高规范**：CP 彻底废除 `@derive(...)`，统一使用原生批量注解 **`@[...]`**。
```typescript
// 一键静态织入 7 大工业级能力（支持单写 @Json 或批量 @[...]）：
@[Clone, Comparable, Hash, ToString, Debug, Json, Default, Table("t_orders")]
pub class OrderItem {
    pub sku: string;
    pub price: f64;
}
// 自动合成：clone()、cmp()/eq()、hash()、toString()、fmt_debug()、toJson()、default()、getTableName()
// 注：@[Default] 派生生成 pub static fn default(): ClassName 零值/空值初始化工厂函数

// 字段级序列化控制（@json("alias") 重命名与 @json_ignore 过滤）
@[Json]
pub class UserProfile {
    @json("user_id")
    pub id: i32;
    pub name: string;
    @json_ignore
    pub secret_token: string;
}
// toJson() 输出: {"user_id": 1, "name": "alice"}（secret_token 被完全忽略）

// 函数级作用域区域分配器 @arena 修饰器（退出时 defer __fn_arena.deinit() O(1) 瞬时清空临时分配）
@arena
pub fn processBatch(items: []i32): i32 {
    let msg = `Processing ${items.len} items`; // 临时分配自动进入函数级 arena
    return items.len; // 标量安全返回，离开函数时零碎片一键整块销毁
}

// AST 模板宏与 Comptime 过程宏（macro 定义 + ${field} 插值 + @fieldsOf/@for/@if）
macro AutoReset(target) {
    pub fn reset(*_): void {
        @for (f of @fieldsOf(target)) {
            @if (f.type == i32 || f.type == f64) { _.${f.name} = 0; }
            @else @if (f.type == string) { _.${f.name} = ""; }
        }
    }
}
@AutoReset class Metrics { pub count: i32; pub label: string; }
```

### 4. AOP 装饰器洋葱模型 (`dec`)、强类型元注解 (`meta`) 与反射 (`reflect`)
```typescript
// 1. 强类型元注解契约定义
@target(method)
meta Get(path: string = "");
meta Auth(role: string);

// 2. AOP 装饰器定义（使用 next() 占位符实现零开销编译期洋葱模型）
dec timer(next) {
    let res = next();
    return res;
}
dec tag(next, prefix: string) {
    let required = meta.get("Auth"); // 读取当前目标元数据
    return "[" + prefix + "] " + next();
}
dec retry(times: i32 = 3) {
    return fn(next) {
        for (i of 0..times) {
            let res = next();
            if (res != null) return res;
        }
        return null;
    };
}

// 3. @reflect 激活运行时静态单例表 + @[...] 批量收拢 + @meta(k: v) 冒号键值标注
@[reflect, meta(author: "Antigravity", timeout: 3000)]
pub class UserService {
    @[timer, tag("API"), Get("/users")]
    pub fn listUsers(): string { return "users"; }
}

// 4. 完整运行时与编译期反射 API（需加 @reflect 才生成运行时 TypeInfo）
let info = reflect.type<UserService>();
let info_dyn = reflect.of(service_inst);
let m = info.getMethod("listUsers");   // 访问 info.fields, info.methods, m.meta["Get"]
let has_f = reflect.has(UserService, "listUsers");
```

---

## 十一、 异步协程、同步原语与 Actor 模型 (Concurrency & Actor)

### 1. 入口并发配置注解、双轨派生与任务协调 (`cap:parallel`)
```typescript
import { spawn, join } from "cap:parallel";

// 统一入口 Worker 注解（旧 @parallel(N) / @single_thread 为向后兼容别名）：
// @worker(8)     -> 固定 8 个物理 Worker 线程
// @worker(0)     -> 纯单线程（替代旧 @single_thread）
// @worker(1/2)   -> 物理核数一半 max(1, floor(nproc * 1 / 2))（亦可写 @worker("1/2")）
// @worker(-1)    -> 保留 1 核给系统 max(1, nproc - 1)
// @worker("max") -> 全部 CPU 逻辑核 nproc（默认 "auto" = min(max(nproc, 2), 16)）
@worker(8)
export async fn main() {
    let t1 = spawn fetchBody("https://cp-lang.org");      // 协程轻量调度 (Reductions)
    let t2 = spawn.cpu heavyMatrixMultiply(mA, mB);       // Worker 物理线程池

    let single = await t2;
    await join(t1);                                       // 协程/任务同步汇聚（规划中的 Task.all/race 见后续版本）
}

// 同步函数内使用 spawn.cpu 自定义栈大小 + 确定性 task.join()
// 支持 spawn.cpu({ stack_size: 64 * 1024 * 1024 }, fn() { ... }) / spawn.cpu(bytes, fn() { ... }) / 环境变量 CP_THREAD_STACK_MB
// 返回句柄类型为 Task（底层等价 *CpTask，可直接存入 [N]Task? 或 ManagedVec<Task>）
import { ManagedVec } from "cap:col";

let g_next_idx: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

fn runWptBatch(alloc: std.mem.Allocator, files: []const string, threads: usize)! {
    g_next_idx.store(0, .release);
    let tasks = ManagedVec<Task>.init(alloc); // 自带 ~init() RAII，无需手写 defer

    for (t of 0..threads) {
        let h = spawn.cpu({ stack_size: 64 * 1024 * 1024 }, fn() {
            while (true) {
                const i = g_next_idx.fetchAdd(1, .monotonic);
                if (i >= files.len) break;
                runSingleWptFile(files[i]);
            }
        });
        tasks.push(h)?;
    }

    // 确定性同步阻塞等待全部 OS 工作线程安全退出（幂等，异步函数内仍兼容 await h）
    for (*h of tasks) {
        h.join();
    }
}
```

### 2. 多线程共享、闭包自动 RAII 锁与硬件原子原语 (`cap:sync`)
> **跨线程铁律**：严禁将栈借用 `&T`/`*T` 跨越 `spawn`/`spawn.cpu` 传递！跨线程传递 `Shared<T>` 前必须显式调用 **`.clone()`** 增加原子引用计数。
```typescript
import { Mutex, RwLock, Atomic, Shared } from "cap:sync";

// 1. 推荐闭包模式（withLock / withRead / withWrite）：零死锁自动 defer 释放
let metrics = Shared(Mutex(AppState{ count: 0 }));
let m1 = metrics.clone();
let t = spawn.cpu () => {
    m1.withLock((s) => { s.count += 1; });
};

let cache = RwLock(CacheData{ version: 1 });
cache.withRead((c) => { print(c.version); });
cache.withWrite((c) => { c.version += 1; });

// 2. 守卫模式、非阻塞尝试与裸锁
if (g := metrics.tryLock()) { g.count += 1; } // tryLock / tryRead / tryWrite 返回 Guard?
let rawMu = Mutex(); rawMu.lock(); rawMu.unlock();

// 3. 硬件级原子操作原语 Atomic<T>
let counter = Atomic(0);
counter.inc(); counter.add(10);
let swapped = counter.cas(11, 20); // load, store, swap, cas, compareAndSwap, add, sub, inc, dec, testAndSet, clear
```

### 3. Actor 模型与零拷贝通信 (内建原语 + `cap:actor` / `cap:beam` / `cap:mem`)
> **核心契约**：`@spawn`、`@receive`、`@reply`、`@send`、`@self`、`@sender` 是编译器内建原语，**禁止**写 `import { @spawn }`；常规包装函数与类型从 `"cap:actor"` / `"cap:beam"` 导入。
```typescript
import { send, reply, receive, self_pid, sender } from "cap:actor";
import { PID, Agent, SystemAction } from "cap:beam";
import { SharedTensor, Arena } from "cap:mem";

let worker_pid = @spawn((msg) => {
    switch (msg) {
        .Data d => @reply(@sender(), { Result: processChunk(d.payload) }),
        else => print("Unknown message"),
    }
});
@send(worker_pid, { Data: { payload: chunk } });
let msg = @receive();
switch (msg) {
    .Result res => handleResult(res),
    .Error e => handleError(e),
    else => {},
}
```

### 11.4 多线程 Worker 池控制与增量编译工具链
- **统一 Worker 规格（`@worker(...)` / `cap.json` `runtime.workers` / `cpc --workers` / `CP_WORKER_COUNT`）**：
  - **按需懒启动与三轨派生关系**：`main()` 默认仅启动 1 个主线程（空载 RSS ~2 MB，7 个运行时 `threadlocal` 大数组按需懒堆分配）；仅当首次触发以下任一并发原语时才按最终规格懒初始化工作线程池：
    - `spawn`（`cap:parallel` 轻量协程池，CPS 状态机 + Reductions 协作/抢占调度，适合高并发 I/O 与百万级轻量任务）；
    - `spawn.cpu`（OS 物理 Worker 线程池，适合 CPU 密集矩阵/解析/编解码计算，不阻塞协程调度器）；
    - `@spawn`（编译器内建 Actor 原语，独立信箱零拷贝消息通信，共享底层工作窃取池）。
  - **统一规格值**：`0`（纯单线程，替代旧 `@single_thread`/`mode: "single"`）、`N`（固定 N 个 worker，如 `@worker(8)`）、`-k`（相对核数 `max(1, nproc - k)`，如 `-1`）、`"a/b"` 或 `1 / 2`（分数向下取整 `max(1, floor(nproc * a / b))`，如 `@worker(1/2)` / `@worker("1/2")`）、`"max"`（全部 CPU 核 `nproc`）、`"auto"`（默认懒启 `min(max(nproc, 2), 16)`）。
  - **严格优先级（高 → 低）**：环境变量 `CP_WORKER_COUNT` > 入口源码 `@worker(...)`（兼容旧别名 `@parallel(N)` / `@single_thread`） > 命令行 `cap build/run -w/--workers <spec>`（覆盖 `cap.json`） > `cap.json` 的 `profiles.<name>.workers` / `runtime.workers`（兼顶层 `workers`，由 `cap build`/`cap run` 自动透传 `--workers`） > 默认 `"auto"`。

```typescript
// 1. 源码入口注解示例（src/main.cp）：按物理核数一半懒启动 Worker 池
import { spawn, join } from "cap:parallel";

@worker(1/2)
export async fn main() {
    let io_task  = spawn fetchConfig("https://cp-lang.org/status");   // 协程池
    let cpu_task = spawn.cpu () => computeHeavyDigest(1024 * 1024);   // 物理线程池
    let actor    = @spawn((msg) => @reply(@sender(), msg));           // Actor 内建原语

    @send(actor, "ping");
    let pong = @receive();
    let digest = await cpu_task;
    await join(io_task);
    print(`${pong} digest=${digest}`);
}
```
```json
// 2. 项目级默认配置（cap.json，替代已废除的 "mode": "parallel"|"single"）
{
  "name": "my-service",
  "main": "src/main.cp",
  "runtime": {
    "workers": "1/2"
  }
}
```
```bash
# 3. 运行时环境变量覆盖（最高优先级）与编译器透传
CP_WORKER_COUNT=2 cap run src/main.cp       # 覆盖源码 @worker(1/2) 与 cap.json，强制 2 个 Worker
CP_WORKER_COUNT=0 ./bin/my-service          # 运维临时降级为纯单线程模式排查问题
cpc --workers=1/2 src/main.cp -o out.zig    # 编译器级直接指定默认 Worker 规格
```
- **增量检查与护栏 CLI**：
  - `cpc check -i|--inc [--socket <path>] <file.cp>`（兼容 `--incremental`）：接入常驻红绿增量守护进程（`cpc daemon [--idle-timeout 1800] [--status] [--stop]`），未改动/仅改下游无关函数体时 `<1ms` 命中返回；`cap check <file.cp>` 默认开启增量（`-f`/`--force` 强制全量重检）；
  - `cpc compile --emit-dir` + `cap test -m` / `cap run`：内置项级 `interface_hash` 红绿早停与内容哈希 stamp 校验，仅改函数体不触发下游重吐，`transpiled=0` 且产物新鲜时跳过冗余 `zig build-exe`；
  - **编译器安全护栏（`E0198`）**：默认限制 `expr_depth=128` / `stmt_depth=128` / `type_depth=128` / `source_bytes=32MiB` / `tokens=2M`，可通过 `CPC_MAX_*` 环境变量覆写。

---

## 十二、 官方标准库协议矩阵 (`cap:*`)

> **文档解耦说明**：全部官方标准库（`lib/*` / `cap:*` / `import cap from "cap"`）的高密度 API 契约已独立剥离至 **[`cp_lib_ref.md`](file:///data/dev/cp/cp_lib_ref.md)**，详细模块手册位于 `doc/lib/<mod>.md`。
> - 新增或修改 `lib/*` 标准库时，**只需更新 `cp_lib_ref.md` 与 `doc/lib/<mod>.md`**，无需触碰本文件或 `cp_ref.md`。
> - 本文件专注承载 **CP 完整语法规范与 Top 29 绝对禁手清单**；日常开发与下游转译只需查阅本文件，无需读取 `cp_ref.md`。
> - 当修改本文件语法章节时，请在对应章节标题末尾打上 `[SYNC_PENDING: YYYY-MM-DD]` 标记，由独立任务定期批量同步细化至 `cp_ref.md`。

---

## 十三、 智能体 Top 29 绝对禁手清单 (Top 29 Antipatterns)

| 禁手序号 | 错误幻觉写法 (WRONG) | CP 唯一合法写法 (CORRECT) | 根因与规则说明 |
| :---: | :--- | :--- | :--- |
| **#1** | `var x: i32 = 0;` | `let x: i32 = 0;` | CP 不存在 `var` 关键字，可变变量 100% 写作 `let` |
| **#2** | `let mut x = 1;` | `let x = 1;` | CP 彻底废除 `let mut` |
| **#3** | `fn foo(mut x: i32)` / `fn foo(let x: i32)` / `fn foo(*x: i32)` | `fn foo(x: *i32)` | 具名可变参数统一写 `v: *T`（编译器自动推导值拷贝或可变借用），严禁 `mut`/`let`/`*v: T` |
| **#4** | `fn save(v: move User)` | `fn save(move v: User)` / `fn save(own v: *User)` | 所有权转移修饰符 `move`/`own` 必须置于参数名前，严禁置于 `:` 之后 |
| **#5** | `_ = close(fd);` 或 `let _ = close(fd);` | `* = close(fd);` | `_` 是实例接收者保留字，抛弃返回值必须使用 `* = expr;` |
| **#6** | `if (opt) \|v\|` / `if (let v = opt)` / `for (arr) \|v\|` | `if (v := opt)` / `while (v := opt)` / `for (v of arr)` | 严禁 Zig 竖线捕获 `\|v\|`（`E0118`）与 `if (let v = ...)`（`E0126`），条件解包唯一合法语法为 Walrus `:=`，循环用 `for ... of` |
| **#7** | `for (x of vec) { vec.push(1); }` | 先收集或使用索引，严禁遍历中增删 | `Loop-Borrow Lock`：遍历期间容器被借用锁死，禁止内部结构修改 |
| **#8** | `fn next() ([]const u8)?` 或 `fn close(): void` | `fn next(): ([]const u8)?` / `fn close()` | 有返回值必须写 `: ReturnType`；无返回值一律省略 `: void`（含 `@c` 声明） |
| **#9** | `fn f(): !usize` 或 `fn f(): ?[]const u8` 或 `fn alloc(): []u8?` | `fn f(): usize!` / `fn f(): ([]const u8)?` / `fn alloc(): ([]u8)?` | 彻底废除前缀 `!T`/`?T`，确立类型主体居首的纯后缀体系；**可选切片必须加括号写 `([]T)?`**（`[]T?` 解析为元素可选切片而非可选切片） |
| **#10** | `let n = "123" as i32;` | `let n = i32.parse("123")?;` | 禁止对字符串用 `as` 转换数值，必须走标准受检 `parse` 方法 |
| **#11** | `fn fetch(url: string, opts: any)` | `fn fetch(url: string, opts: auto)` | CP 彻底废除 `any` 类型，泛型参数推导使用 `auto` |
| **#12** | `@extern struct Bar` / `@c { pub extern fn f(): void; }` | `@c struct Bar` / `@c { fn f(); }` | `@c {}` 内无需重复写 `pub` 或 `extern`，导出整个块用 `pub @c {}` |
| **#13** | `if (@is_beam)` | `if (@is_nest)` | 运行时模式宏统一升级为 `@is_nest`（编译参数 `--nest`） |
| **#14** | `Point{ .x = 1, .y = 2 }` | `Point{ x: 1, y: 2 }` | 结构体初始化无前导点 |
| **#15** | `const p = .{ 10, 20 };` / `.{ .x = 1 }` | `const p = [10, 20];` / `{ x: 1 }` | 元组用方括号 `[...]`，匿名对象用花括号 `{ ... }` |
| **#16** | `items: []*Timer = &.{};` | `items: []*Timer = [];` | 切片字面量用方括号 `[]`，严禁 `&.{}` |
| **#17** | `__zig__ { ... }` | `zig { ... }` | 内嵌 Zig 块严禁下划线前缀 `__zig__` |
| **#18** | `catch \|_\| { return false; }` | `catch return false;` | 废除 Zig 管道捕获，直接接 `catch e =>` 或降级语句 |
| **#19** | `const [first, _] = pair;` | `const [first, *] = pair;` | 模式匹配忽略符是 `*`，`_` 是方法接收者保留字 |
| **#20** | `let p: *any! = ...;` | `let p: *! = ...;` / `let p: *!? = ...;` | 通用裸指针推荐省略 `any`，直接写 `*!` 与 `*!?` |
| **#21** | 纯 CP 代码中滥用 `[*c]T` | `*T!` / `[*]T!` / `[]T` | `[*c]T` 仅限用于 C-FFI 头文件边界，业务代码中严禁使用 |
| **#22** | `struct` / `enum` 成员加冗余 `pub` | 直接写字段名与 `fn`，仅静态方法加 `static` | `struct` 与 `enum` 内部成员默认全部 `pub`，仅顶层模块导出统一用 `pub` |
| **#23** | `fn set(self: *Foo)` / `fn init(this)` / `fn get(_)` | 可变写 `fn set(*_)`；只读直接省略 `fn get()` | 严禁 `self`/`this`；只读方法省略 `_`，修改字段（含 `init`）必须写 `*_` |
| **#24** | 在 `unsafe {}` 外部 `ptr.*` 或强转 | `unsafe { const p = ptr as *T!; p.* = 1; }` | 裸指针操作必须在 `unsafe {}` 内，否则触发 `E0209` |
| **#25** | `ptr.*.field = val` | `ptr.field = val` | 结构体指针字段访问自动解引用，严禁 `.*.` |
| **#26** | 手写 `@ptrCast(@alignCast(p))` / `@intCast(x)` | `p as *T!` / `u32(x)`（位模式重解释用 `@bitCast`） | 数值与指针强转走 `as`/`T(x)`；物理位重解释保留 `@bitCast` |
| **#27** | `@derive(Clone, Json)` 或 `@meta(k = 1)` | `@[Clone, Json]` 与 `@meta(k: 1)` | 派生宏用 `@[...]`，元数据键值对用冒号 `:` |
| **#28** | 使用 `ArrayList` / `RingBuffer` | `Vec<T>` / `VecDeque<T>` | 标准容器使用 `cap:collections` 的 `Vec`/`VecDeque`/`HashMap` |
| **#29** | `spawn { local_ptr.* = 1; }` 或 `spawn fn(&buf)` | `spawn { move buf; ... }` 或使用 `Shared<T>` | `E0305`：严禁跨异步协程边界传递局部借用指针或切片，必须 `move` 转移所有权或使用 `Shared<T>` |
