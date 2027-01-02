# CP 架构与工程实践详版参考手册 (`GEMINI_REFERENCE.md`)

> 本文档为 [`GEMINI.md`](../GEMINI.md) 的无损外置详版，承载完整目录树、AI-First 诊断示例、双缓冲/多子智能体并行细则、12 步生态发版 SOP、脚本全参参考以及历次 3 小时效率与 Token 审计沉淀的专业避坑清单。日常开发以精简版 `GEMINI.md` 为热指令，按需查阅本手册对应章节。

---

## 一、项目目录拓扑与跨平台编译输出

### 1. `cp-lang/cp` 主仓库目录结构

```text
/data/dev/cp
├── _ref/                 # MIT/Apache-2.0 上游参考仓浅克隆区（如 _ref/swc/，.gitignore 忽略）
├── cpc_cp/               # CP 自举编译器正式主源码 (Pure Safe CP, 100 文件 / 10 万行, v1.0.0-selfhost)
├── cpc/                  # CP 编译器 Stage-0 冷启动参考实现 (Rust) [保留为 cpc-stage0 应急兜底]
├── cpc_dev/              # Rust cpc 同步镜像 (Gate 4 零漂移校验)
├── cap_cp/               # 纯 CP 自举包管理器与构建工具 (cap 2.0)
├── cap/                  # 包管理器与构建工具 (Zig)
│   ├── bin/              # 编译产物 (cap, cpc [Pure-CP 默认], cpc-stage0 [Rust 冷备])
│   └── test/             # 正式回归测试用例目录 (test_*.cp, testPkg*.cp)
├── lib/                  # 官方内置标准库 (cap:<mod>)
├── packages/             # 官方可安装生态包 (@cap/*, @web/*, @agent/*, 裸包) 与 registry.json
├── doc/                  # 架构文档、标准库文档 (doc/lib/*.md) 与本参考手册
├── scripts/              # 自动化构建、验收、审计与归档脚本
├── temp/                 # 临时探测与实验目录 (.gitignore 忽略，用完即清)
├── cp_agent_ref.md       # 智能体日常唯一语法契约与 Top 禁手
├── cp_agent_lib_ref.md   # 智能体日常唯一标准库/生态极简速查 (<45KB)
├── cp_lib_ref.md         # 标准库完整契约全量索引
├── cp_ref.md             # 面向程序员的权威全量语言手册（日常零读写）
└── cap.json              # 根目录全局配置
```

### 2. 标准库扁平设计（下划线 `_` 约定）

- `_` 开头文件：底层、私有、包含直接 C / FFI 操作的内部声明文件（外部不可见）。
- 普通 `.cp` 文件：100% 现代、面向对象、具备借用检查和 RAII 内存安全的对外标准库 API。

```text
lib/
├── crypto/         # 密码学库 (cap:crypto): _boringssl.zig, hash.cp, cipher.cp, random.cp, index.cp
├── net/            # 网络核心库 (cap:net): _usockets.cp, socket.cp, tcp_stream.cp, tcp_server.cp, index.cp
├── http/           # HTTP 库 (cap:http): _picohttp.cp, request.cp, response.cp, server.cp, index.cp
└── event_loop/     # 事件循环库 (cap:event_loop): timer.cp, concurrent_task.cp, file_poll.cp, loop.cp, index.cp
```

### 3. `cap` 跨平台应用工程目录规范（以 `hello/` 为例）

```text
hello/
├── cap.json                  # 核心配置：依赖声明（dep/dev/sys/lib）、编译选项
├── .gitignore                # 忽略 bin/、.cap/、cap_modules/
├── cap_modules/              # 纯源码依赖区：由 cap install 拉取（全局缓存 ~/.cap/cache 软链接）
├── src/hello.cp              # 项目入口点
├── bin/                      # 最终构建产物（宿主二进制 + cap-{macos,linux,windows}-{aarch64,x86_64}/）
└── .cap/                     # 构建中间态（obj/, zig/, zig-cache/, test-mod/, run-mod/）
```

---

## 二、CP 语言核心架构与 AI-First 三段式诊断规范

### 1. 四位一体架构

1. **调度内核**：BEAM 抢占式调度器（Reductions）与信箱机制，`actor` / `spawn` / `receive` / `reply` 为一等公民。
2. **外部感知**：高性能异步 I/O。
3. **执行引擎**：CP 编译为 Zig Native 状态机（CPS），遇到 `await` 切分状态并保存上下文至 `CPContext`，无 GC 确定性释放（`defer` / `errdefer` + 编译期自动注入 `~init()`）。
4. **零拷贝通信**：小数据物理值拷贝；大数据使用 `SharedTensor` / `Refc Binaries`（全局共享堆 + 原子引用计数 `std.atomic`）；`move` 实现单写者排他所有权转移。
5. **语言特性**：废除 `any`、隐式原型链、`interface` 与 `try/catch`；`class`/`struct` 仅作数据容器，`trait` 用于行为契约；TS 风格元组/对象解构；错误联合 `?T`/可选 `T?`/错误传播 `?`；`!{ }` 编译期代码块与 `@spawn`/`@reply`/`@map`/`@alloc`/`@async_ffi` 内建原语。

### 2. AI-First 三段式可自愈报错诊断示例

```text
error[E0105]: ambiguous condition in control flow statement
  --> src/boringssl/boringssl.cp:58:24
   |
58 |     if addr_str.len >= INET6_ADDRSTRLEN { return null; }
   |                        ^^^^^^^^^^^^^^^^
   |
   = cause: uppercase identifier 'INET6_ADDRSTRLEN' followed by '{' is ambiguous with struct literal syntax.
   = help: in CP, control flow conditions should be enclosed in parentheses.
   = suggestion: wrap the condition in parentheses:
   |
58 |     if (addr_str.len >= INET6_ADDRSTRLEN) { return null; }
   |        +                                +
```

典型规则：
1. 条件未带括号导致结构体字面量冲突 -> `help: condition should be enclosed in parentheses: if (condition) { ... }`；
2. `while true` 缺少括号 -> `help: while condition requires parentheses: while (true)`；
3. 修改只读借用参数（如 `outIP[i] = 0`）-> `suggestion: parameter 'outIP' is a read-only borrow. Add '*' to declare it as mutable borrow: '*outIP: OutIPBuf'`。

---

## 三、`cpc` 双缓冲开发、多子智能体沙盒与模块化拆分蓝图

### 1. `cpc_dev` 自研合并 7 步闭环

1. 绑定沙盒：`export CPC_BIN=/data/dev/cp/cpc_dev/target/debug/cpc`（日常 Debug 构建仅 1~2s，保留完整 Backtrace）。
2. 统一通过 `cap` 执行编译与测试（如 `cap cap/test/test_xxx.cp`）。
3. 合并前乐观锁检查 `git status --porcelain cpc/src`（或 `git diff cpc/src`）：
   - 若 `cpc/src` 有下游热修变更，先做必要性/完整性/合理性/安全性/可靠性审核，合并至 `cpc_dev/src` 重测。
4. 同步 `cpc_dev/src` 至 `cpc/src`，执行 `bash scripts/sync_cpc.sh release` 原子构建发布。
5. 切回正式版：`export CPC_BIN=/data/dev/cp/cap/bin/cpc`，清理 `.cap/test-mod` 与 `.cap/run-mod/<target>` 后跑最终验证。

### 2. 多子智能体并发沙盒 (`cpc_dev/agent_*`)

- 多路同时改编译器时，每路独占一个 `cpc_dev/agent_<N>` 目录，通过 `env CPC_BIN=/data/dev/cp/cpc_dev/agent_<N>/target/debug/cpc ./cap/bin/cap ...` 隔离验证。
- 占用前同步 `cpc_dev/src` 并检查/写入 `work.json`（`{"state": "busy"}`），释放时写回 `{"state": "idle"}`。
- 合入 `cpc_dev/src` 前执行 CAS 校验 `git status --porcelain cpc_dev/src`，如有冲突先同步再重测直至无变化。

### 3. 编译器超大文件模块化拆分蓝图（目标单文件 1,500~2,000 行）

- `cpc/src/codegen/`：`mod.rs`（主控与上下文）、`prelude.rs`（运行时辅助）、`expr.rs`、`stmt.rs`、`actor.rs`（CPS 状态机）、`types.rs`（常量泛型与布局）。
- `cpc/src/parser/`：`expr.rs`、`stmt.rs`、`types.rs`、`decl.rs`。
- `cpc/src/sema/`：`type_infer.rs`、`scope.rs`、`borrow.rs`。

---

## 四、工程提速脚本全参参考 (Scripts Reference)

| 脚本 | 核心作用 | 典型调用 |
| :--- | :--- | :--- |
| `scripts/sync_cpc.sh` | 纯 CP 自举编译并原子部署默认 `cpc`（另支持 `rust` 更新 `cpc-stage0` 冷备、`rust-default` 一键回切） | `bash scripts/sync_cpc.sh [debug\|release]` / `bash scripts/sync_cpc.sh rust release` |
| `cpc_cp/scripts/bootstrap_verify.sh` | 三阶段自举不动点验收（`Stage 0 → Stage 1 → Stage 2 == Stage 3`，校验 128/128 `.zig` 字节级一致） | `bash cpc_cp/scripts/bootstrap_verify.sh` |
| `cpc_cp/scripts/shadow_codegen_verify.sh` | Stage 2 `batch-check` + 17 项标准库/自举 `--lib` + `zig ast-check` 与速度对拍 | `bash cpc_cp/scripts/shadow_codegen_verify.sh` |
| `scripts/sync_cap.sh` | 原子构建部署 `cap` 并折叠冗长失败日志（`-79.4%` Token） | `bash scripts/sync_cap.sh [debug\|release\|fmt]` |
| `scripts/verify_module.sh` | 单命令标准库合规与模块化测试验收（0 `std.posix`/0 `@import("bun")`/`// Source:`/`cpc check`/`cap test -m`） | `bash scripts/verify_module.sh lib/json cap/test/test_json_rfc_production_deep.cp` |
| `scripts/verify_ecosystem_integrity.py` | 全仓 8 大不变量 CI 门禁（标准库文档、Agent 套件、`registry.json`、`cpc` vs `cpc_dev` 零漂移、速查手册体积、`SESSION.md` 审计） | `python3 scripts/verify_ecosystem_integrity.py` |
| `scripts/check_ecosystem_health.py` | 300ms 覆盖 16 项元数据/文档/注册表健康门禁 | `python3 scripts/check_ecosystem_health.py` |
| `scripts/test_cap_ai_toolchain.py` | 41 断言覆盖 `cap fix`/`cap brief`/`cap check` | `python3 scripts/test_cap_ai_toolchain.py` |
| `scripts/sync_session_audit.py` | `SESSION.md` 与 `SESSION_H.md` 零遗漏审计与自动补录 | `python3 scripts/sync_session_audit.py --check` |
| `scripts/archive_hot_logs.py` | 热日志无损滚动归档至 `*_H.md`（保留最近 N 条） | `python3 scripts/archive_hot_logs.py --keep 5` |
| `scripts/register_stdlib.py` | 标准库验收一键登记 4 线文档与可选提交 | `python3 scripts/register_stdlib.py --mod <mod> ...` |
| `scripts/gen_agent_lib_ref.py` | 从 `cp_lib_ref.md` 压缩生成 `<45KB` `cp_agent_lib_ref.md` | `python3 scripts/gen_agent_lib_ref.py` |
| `scripts/gen_pkg_docs.py` | 为生态包生成 `.d.cp` 与三语 README 4 件套（大升级前先 `rm -f src/index.d.cp`） | `python3 scripts/gen_pkg_docs.py --apply` |
| `scripts/gen_pkg_ref.py` | 刷新 `cp_pkg_ref.md` 与 `cp_agent_pkg_ref.md` | `python3 scripts/gen_pkg_ref.py` |
| `scripts/audit_bun_sync.py` | 规范化 `// Source:` 溯源头并对比上游 `mtime` | `python3 scripts/audit_bun_sync.py [--normalize-headers\|--mark-synced]` |
| `scripts/fetch_real_top700.py` | 拉取 crates.io 与 npm 真实下载量实时榜单 | `python3 scripts/fetch_real_top700.py` |
| `scripts/enrich_tail_docs.py` | 从 `src/index.d.cp` 批量富化中长尾包文档（保护人工精修包） | `python3 scripts/enrich_tail_docs.py` |
| `scripts/sync_upstream_pkg.py` | 一键同步含 `MIGRATE.md` 的上游生态包更新 | `python3 scripts/sync_upstream_pkg.py` |

---

## 五、标准库与生态吸收、合并、文档与发布 12 步全链路 SOP

1. **Step 1 查重、作用域分区与合并评估**：
   - 先查 `lib/`、`packages/` 与 `packages/registry.json`；通用高频能力深度合并进 `lib/<mod>/`（子文件 + `index.cp` 统一导出，顶层极简无下划线）。
   - 作用域：`@cap/*`（含原生 C/C++/Rust `cdylib`/`.a` 绑定）、`@web/*`（Web 框架插件）、`@agent/*`（多租户 AI Agent 套件，禁用 `agent-` 前缀与 `-`，统一单词或 `lowerCamelCase`）、`packages/<bare-name>/`（其他纯 CP 独立引擎）。
   - 已有同功能包严禁另起 `-crate`/`-core` 重复造轮子，融合特性并在 `aliases` 登记原包名。
2. **Step 2 `cap.json` 四键规范**：补齐 `name`/`ver`/`description`/`license`/`main`（`"src/index.cp"`）/`keywords` 与 `source`（`registry`/`name`/`repo`/`license`）；原生依赖遵循 `dep`/`dev`/`sys`/`lib` 四键规范，默认 `sys` 动态优先。
3. **Step 3 纯净度、单测与外部冒烟**：
   - `cpc brief --strict-raii` 零违规（`backup=False, zig{}=0, var=0, tuple.@N=0, anyopaque=0, E0230/E0231=0`）；
   - `cap test -m` 深测与既有基线全绿；
   - 新增/大改生态包必跑 1 条外部包名 `import { ... } from "<pkg>"` 的 `cap run` 端到端冒烟；
   - 改动原生动态库 `sys` 配置必过 `-shared` 全符号链接 + 1 条运行期真实输入/输出往返 `cap run`；
   - 1:1 迁移非测试 LOC 严格控制在 **`80% ~ 120%`**（特大型 >5 万行进 `@cap/*` `cdylib` 除外），优先复用 `lib/` > `packages/` > `std`；
   - `devDependencies` 默认跳过（严禁吸收 `eslint`/`prettier`/`typescript`/`@types/*`），测试迁移用 `--test`。
4. **Step 4 生态包 4 件套文档**：`src/index.d.cp`、`README.md`（英文+三语导航+原库溯源）、`README.zh-CN.md`、`README_AGENT.md`（`<1.2KB`）。
5. **Step 5 内置标准库文档**：同步更新 `doc/lib/<mod>.md`（架构、签名、调优、可运行示例）。
6. **Step 6 四轨参考手册同步**：追加 `cp_lib_ref.md` -> 跑 `gen_agent_lib_ref.py` + `gen_pkg_ref.py`（日常严禁读写 `cp_ref.md`）。
7. **Step 7 `packages/registry.json` 注册与本地实测**：登记顶层 key 与 `entries`（含 `source_registry`/`source_name`/`source_repo`/`license`/`cp_target`/`kind`/`aliases`/`absorbed_at`），实测 `cap search` 与 `cap info`。
8. **Step 8 四线日志与审计**：更新 `CHANGELOG.md`、`DEVLOG.md`，跑 `python3 scripts/sync_session_audit.py --check` 确认 0 遗漏。
9. **Step 9 Git 精确提交与推送**：精确 `git add`（严禁夹带 `SESSION*.md`、临时文件或凭据），`git commit -q` + `git push -q origin main`。
10. **Step 10 远端 `https://registry.capdux.org` 发布**：R2 静态产物优先（`.cap`、`index/<pkg>.json`、`registry.json`）+ D1 索引容错补偿；全局限速 ≤ **3.2 req/s**，D1 单条 SQL 绑定参数 ≤ **80**，超过 100 条用 `env.DB.batch()` 分块；凭据用完即撤绝不落盘。
11. **Step 11 远端接口与安装实测**：`curl` 校验 `/<pkg>` 与 `/v1/search?q=<pkg>` 返回 200，验证 `CAP_REGISTRY=https://registry.capdux.org cap add <pkg>`。
12. **Step 12 交付自检表**：汇报必附 Step 1–11 状态表，受阻项显式标红说明。

### 依赖独立化与生态分层

- **内置核心 (`lib/` / `cap:*`)**：零 C 依赖、高频通用底座（WebRTC/实时音视频协议与 DSP、基础图像/文档、通用编解码/哈希/加密/网络/AI 原语）。
- **外部按需包 (`packages/`)**：百万行级 C/C++/Rust 重量级库（`@cap/opus`/`@cap/ffmpeg`/`@cap/vips`/`@cap/opencv`/`@cap/onnx`/`@cap/llama`）与大型独立领域引擎。
- **运行依赖独立化**：`cap from -npm` / `cap from -crate` 递归将每个运行依赖独立转化为单独包并在 `dep` 引用，严禁粗暴内联。
- **溯源与合规**：仅限 MIT/Apache-2.0/BSD/ISC/Zlib/CC0/Unlicense 宽松许可（严禁 GPL/AGPL/SSPL；LGPL 动态库需显式合规提示），文件首行保留 `// Source: Absorbed from <repo_or_path> | Synced: YYYY-MM-DD`，跨库大包维护 `MIGRATE.md` 与 `THIRD_PARTY_NOTICES.md`。

---

## 六、配额超限安全冷却缓冲协议

遇到平台配额重置报错（`Resets in XhYmZs`）时：
1. 计算总秒数 $S = H \times 3600 + M \times 60 + Z$，叠加 2 分钟缓冲：$\text{DurationSeconds} = S + 120$。
2. 调用内置 `schedule` 工具设置一次性定时器并立即结束本轮（严禁在 Bash 中使用 `sleep`）。

---

## 七、历次实战沉淀避坑清单（原第 9–46 轮审计精选分类归档）

### 1. CP 语法 & Zig 0.17 一遍过避坑
- **关键字与遮蔽**：禁用 `let mut`/`var`/`self.`/`this.`/`let _ =`（丢弃用 `* = expr;`）；避免变量名 `dec`/`from`/`align`/`u0`/`meta`/`ctx`（`main` 内遮蔽 `cp_main_Context`）/`arena`（`test()` CPS 回调内撞名，改 `test_arena`）。
- **方法与借用**：只读实例方法省略 `_`（防 E0123），变更声明 `*_`，无 receiver 工厂必须 `pub static fn`；避免 `.startsWith`/`.endsWith`/`.toString`（写缓冲改 `.writeTo(out): usize`）；只读值方法内勿 `let copy = _; copy.f = ...`（直接构造字面量）；获取可变借用 `_.slotMut()` 前先改完 `_.other_field`（防 E0202）；返回含 RAII 句柄的结构体直接内联 `return Wrapper{ db: move inner }` 防提前 `defer __cp_deinit()`。
- **表达式与类型**：`if (v := x)` 替代 `if (x) |v|`；返回 `(?T)!E` 时写 `if (x := fn() catch null)` 或两步解包；`try` 取字段/下标前先 `const tmp = try expr;`；链式 `Type.staticFn().method()` 先绑定局部变量；高位 `u64`（`>= 0x8000_0000_0000_0000`）用高低 32 位拼接；无符号防下溢禁用 `0 - x`（用 XOR 掩码）；科学计数法必带小数点（`1.0e12`）；无穷/NaN 用 `std.math.inf(f64)`/`std.math.nan(f64)`；位移量显式 `const sh: u6 = @intCast(x);`。
- **Zig 0.17 差异**：容器用 `.empty` + 传 `alloc`（禁用 `.init(alloc)` 与 `ArrayListUnmanaged = .{}`）；文件 I/O 走 `cap:fs`（禁用已移除的 `std.fs.cwd()`）；`std.mem.trimStart` 替代 `trimLeft`；`allocator.allocSentinel(u8, s.len, 0)` 替代 `dupeZ`；`test()` 回调内禁止在 `defer` 里调 `expect_eq(...)`；对跨模块或 `ArenaAllocator` 显式标类型防 CPS 退化为 `*anyopaque`；`@cfg` 特性开关在子模块内保持私有 `const FEATURE_*`，仅根 `index.cp` 统一导出。
- **防值移动悬垂**：按值返回的 `launch()`/`init()` 禁止在返回前持久化栈内字段指针（如 `&browser.endpoint`），应堆分配或在入口刷新指针。
- **防 Zig 惰性求值假绿**：新增/修复方法验证脚本必须在 `fn main()!` 中真实实例化并调用目标 API（或 `* = &checkRefs;`）跑 `cap run` 完整链接。

### 2. 编译器 `cpc` 内部开发避坑
- **Zig 关键字与卫生前缀**：成员/捕获/形参统一走 `Self::escape_zig_ident`（仅对 `locals`/`block_locals` 转义，保留顶层 `error.*`）；Prelude 与派生宏内部符号一律加 `__cp_` 卫生前缀；Trampoline 防未用写 `_ = @TypeOf(__cp_trampoline_<name>);`。
- **后置产物检查**：形参丢弃在生成 `body_str` 后用 `code_contains_word` 判断，彻底消除 `pointless discard` 与 `unused parameter` 拉锯。
- **Zig 0.17 反射与元素类型探测**：泛型反射用 Zig 0.17 SOA `@typeInfo`（`field_names`/`field_types`/`field_attrs`/`defaultValue(T)`）；切片/数组元素类型探测统一用 `std.mem.zeroes(std.meta.Elem(@TypeOf(sl)))`。
- **`cap from` 迁移管线**：结构性变换（局部 `class` 提升、跨行 `test` 头合并）必须前置在 `repair_ts_output_by_blocks` 之前；验收必须 `cat <out.cp> && cpc brief -n 8 <out.cp>` 核查无静默 `// [ts]` 回退；UTF-8 扫描采用入口/出口 `mask_non_ascii_utf8` 保护。
- **同类缺陷全域清零**：先用脚本聚合错误码定位编译器根因，再 `rg` 全域清零同类点（如 `ModuleFeatures::scan_expr` 覆盖全部子表达式变体）。

### 3. Class B 原生 Rust `cdylib` 无损瘦身与 FFI 基线
- `Cargo.toml` 顶部加 `[workspace]`、`crate-type = ["cdylib"]`；`[profile.release]` 开启 `opt-level = "z"`、`codegen-units = 1`、`strip = "symbols"`；LTO 分级（原 `.so < 10MB` 用 `lto = "fat"`，`≥ 10MB` 用 `lto = "thin"` 防 OOM）；无 `catch_unwind` 时开启 `panic = "abort"`；附加 `RUSTFLAGS="-C link-arg=-Wl,--gc-sections -C link-arg=-Wl,--as-needed"`；C/C++ `.so` 发版前 `strip --strip-unneeded`；拷贝至 `prebuilt/linux-x86_64/` 后立即 `rm -rf rust/target`。
- FFI 句柄一律用 `usize`（`0` 表空）替代 `(*anyopaque)?`，保证 `anyopaque: 0`。
- TLS/OpenSSL：`SSL_set_fd` 默认 `BIO_NOCLOSE`，`close()` 在 `SSL_free` 后显式 `std.c.close(fd)` 并置 `-1`；ClientHello `MSG_PEEK` 缓冲 ≥ 8192B（容纳后量子 X25519MLKEM768）。

### 4. SIMD、Fuzz 与性能压测基线
- 数值/多媒体热路径优先 `@dot`/`@fma`/`@l2sq`/`@popCount`，字节扫描优先 `cap:simd`；`@Vector(16, u8)` 归约前先转数组 `const a: [16]u8 = acc;`；256-entry `comptime` 查表加 `@setEvalBranchQuota(20000)`（Slice-by-8 加 `80000`）。
- 外部输入解析器必配确定性 PRNG Fuzz 测试（0 panic/越界/溢出/死循环/泄漏）；二进制编解码器用真实外部工业解码器（Chromium/`libwebp`/`zstd`/`ffmpeg`）做像素/字节级交叉验真；基准压测用 `zig build-exe -OReleaseFast -fllvm` + `std.mem.doNotOptimizeAway`。

### 5. CDP / Playwright / Puppeteer 真机与 Mock 避坑
- 双态精确判据：以 `transport_fn != null && total_received > 0` 区分真实 Chromium 与离线 Mock；`Frame` 路由以 `parent_frame_id.len > 0` 守卫。
- 阻塞接收与防挂死：WS 接收必须带 `std.c.poll` 超时透传；根/页事件回调首行加 `if (self.closed) return;`；事件分发循环用 `initial_len` 快照 + 索引访问防扩容悬垂；嵌套回调重入前后检查 `endpoint.hasResponse(msg_id)`；超时轮询用 `CLOCK_MONOTONIC` 墙钟。
- JSON/JS 负载：大载荷小栈快路径 + 堆回退并全量 `cdpWriteJsonEscaped`；`Runtime.callFunctionOn` 传标准 `function(el) { ... }`（禁 IIFE）；`Locator` 原子求值用 `let el`（禁 `const el`）；缓存 `DOM.getDocument` 嵌套 `root.nodeId`；清理浏览器锁直接删 `Singleton*`（严禁 `pkill -f` 误杀自进程）。

### 6. 并行调度、脚本与运维避坑
- 物理目录互斥分片（`lib/` vs `packages/`、`[a-m]*` vs `[n-z]*`）；大批量扫测用 `temp/batch*_modified_files.txt` 纯相对路径清单交接。
- 改包域 `git mv` 前先扫描下游 `cap_modules/` 软链依赖并保留相对兼容软链。
- 429 重启恢复后先 `manage_subagents(Action="list")` 清理重复旧句柄，并检查 `git status --short` 独立核验半成品后再成提交。
- 单行 `python3 -c '...'` 禁止在 f-string 内写 `\"` 转义（改用 `"%s" % (...)`）；JSON 索引脚本首轮先打印 Schema 防盲猜；`edit_file` 同名方法附带前一行独有上下文防误替。
