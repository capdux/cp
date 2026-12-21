# CP 架构白皮书 & CLI 驱动开发指南

## 一、 工具路由与操作规范

在进行任何文件操作前，请先确认当前动作是“检索代码”、“读取代码”还是“修改代码”，并严格调用对应的内置专用工具：

### 1. 标准工具映射

- **修改或创建文件** -> 必须调用内置文件修改工具：`edit_file` / `write_file` / `replace_file_content`。
- **查看或阅读文件** -> 必须调用内置文件读取工具：`read_file`（查全文或按行读取）。
- **检索代码或查找符号** -> 允许调用 `run_command` 执行极速只读检索（如 `rg -n`，详见第 3 节）。
- **编译、构建或运行测试** -> 调用 Bash 终端执行（如 `bash scripts/sync_cpc.sh`、`cap`、`zig test`、`cargo check`、`cargo build` 等）。
- **受控批处理豁免**：允许将批量正则/模式替换脚本写在 temp/batch*fix*\*.py，通过 run_command 执行单次批量文件修正，处理完成后由主智能体通过 git diff 获得修改结果， cp 代码需与 cpc --lib 统一严审。

### 2. Bash 终端全权授权与极速管道重定向规范（解除重定向与写入限制）

当前环境已通过 `--dangerously-skip-permissions` 完全授权，智能体具备完全的终端执行与 I/O 权限：

- **全面放开终端重定向与管道**：明确允许通过 `>`、`>>`、管道（`|`）执行快速文件输出、转译产物抓取与链式自愈验证（如 `cpc --lib repro.cp > temp/test.zig && zig ast-check temp/test.zig`），消灭中间文件转储与海量 Token 往返损耗。
- **批处理与转译测试自由**：允许在 Bash 终端中运行脚本、生成测试夹具以及执行链式校验。
- **源码修改精准度建议**：对于核心生产源码（如 `cpc/src/*.rs`、`lib/*.cp`）的代码改动，仍推荐优先使用内置 `write_file` / `edit_file`，以保障代码修改的语义精确与 Git 差异可追溯。

### 3. 高效代码检索规范

1. **允许高效只读代码搜索（豁免白名单）**：
   - 鉴于当前 CLI 运行时未挂载独立的 GUI 检索挂件，**明确允许通过 `run_command` 执行极速只读检索指令**：
     - ✅ **优先使用 `rg` (ripgrep)**：`rg -n "keyword" <path>`。在 96 核高并发支持下，多线程毫秒级完成百万行代码检索。
     - ✅ **按名称查找文件**：`find <dir> -name "*.cp"` 或 `find <dir> -name "*.rs"`。
   - 允许将检索与过滤结果通过管道传输处理（例如 `rg ... | head -n 30` 或输出到 `temp/` 临时文件快速分析）。
   - 获取到目标文件的行号后，紧接着调用 `read_file`（指定 StartLine/EndLine）读取上下文代码。
2. 解除之前相关读取文件行数的限制。
3. “针对 > 800 行的大文件，推荐优先使用 rg -n "^(pub\s+)?(fn|class|export|const)\s+" <path> 秒级提取全局结构与方法大纲，再精准使用 read_file 查阅目标实现，消除跨 800行多次分段读取的往返开销。”
4. “修改超过 2000 行的文件时，禁止单回合多次调用编辑工具，必须一次性合并修改（或先拆分子模块）”

### 4. 构建产物与临时文件清理规范

1. **常规清理目录与路径**：
   - 在开发过程中，可直接清理以下路径中的临时构建产物、测试二进制及生成的 Zig 缓存文件：
     - `bin/` 和 `.cap/` 目录下的产物（例如 `bin/cap/test/*`、`.cap/zig/*`）。
     - 路径或目录名中包含 `temp` 或 `test` 的临时目录与测试构建产物（例如 `**/temp/**`、`**/test/**`）。
   - 注意：清理 `test` 相关文件时，仅限编译生成的二进制文件、转译缓存（如 `.cap/` 下）或临时测试产物，请勿误删 `cap/test/` 下的核心测试源码。
2. **文件更新与清理策略**：
   - **直接覆盖更新**：重新生成测试源码或临时文件时，直接使用内置文件写入工具（`write_file`）覆盖原文件，无需在更新前先执行 `rm -f`。
   - **保持命令单一且使用相对路径**：若确需使用 `rm` 清理特定的残留二进制产物，请使用相对路径。
3. agy 处理大文件非常吃力，当cpc源代码中单cp文件超过3000行时，需考虑分解为多个模块，避免agy卡死。

### 5. 终端命令与脚本执行规范 (CRITICAL)

1. **组合指令与权限放行**：
   - 当前环境已通过 `--dangerously-skip-permissions` 启动，底层已解除沙箱弹窗拦截，允许根据需要使用 `&&` 串联逻辑相关命令（如 `cd /path && git status`）。
2. **高频流程必须脚本化（消除交互延迟与节省 Token）**：
   - 严禁在对话中反复长篇输出 `cargo check --manifest-path ... && cargo build ... && cp ...`，不仅浪费海量 Token，且容易因长路径拼写导致模型幻觉。
   - 遇到构建和同步 `cpc` 编译器，必须直接调用预置原子脚本：
     - **调试阶段（默认 debug，秒级编译）**：`bash scripts/sync_cpc.sh`
     - **稳定发布（正式优化版，大幅提速下游编译）**：`bash scripts/sync_cpc.sh release`
   - 脚本内部自带 `set -e` 安全守卫，调试验证稳定后务必执行 `bash scripts/sync_cpc.sh release` 发布正式优化版！

### 6. 代码格式化与测试规范

- Rust 代码修改后运行 `cargo fmt`，Zig 代码修改后运行 `zig fmt`，保持代码风格一致。
- 新增正式测试用例遵循标准 `.cp` 命名规范，统一存放在 `cap/test/test_*.cp` 下。

### 7. Git 与目录切换规范

1. **目录切换与 Git 状态**：
   - 允许使用 `cd <dir> && git status` 或分步执行。切换前判断当前工作路径与目标路径是否相同。
2. **提交信息规范**：
   - 提交信息请保持简洁清晰，避免包含极长或特殊控制字符。

### 8. 编码与分析过程中的防护策略（必须严格执行）

- 术语中性化：在撰写 SESSION.md、DEVLOG.md 以及对话汇报时，使用更中性的工程术语：
- 用「异常边界防护 / 畸形报文校验」替代包含 attack / exploit 的词汇；
- 用「资源耗尽防护」替代 bomb / flood；
- 用「终止生命周期 / 释放进程」替代敏感的进程控制用词。
- 避免大段回显测试载荷：阅读文件时使用精确行号范围（StartLine/EndLine），避免一次性将测试夹具中的 Base64 证书、伪造报文等敏感字符串打印到对话上下文中。
- 脱敏日志输出：遇到包含此类词汇的单元测试报错时，截取关键行与类型错误，过滤掉测试文件中的攻击模拟描述。

---

## 多工作区拓扑与下游编译器权限授权 (CRITICAL)

cp项目（当前项目）路径为：`/data/dev/cp/`;
下游capsurf项目路径为：`/data/dev/capsurf/`；
下游bun项目路径为：`/data/dev/bun/`；

在执行下游生态迁移与编译器协同任务时，你（`cp_agy`）拥有 **多套紧密联动的核心工作区**（包括 `bun_agy` 与 `capsurf_agy`），并且拥有对下游源代码的完全读取、拷贝权限，复用下游智能体迁移到 CP 的成果，不用重新造轮子。

### 授权直通声明（编译器自愈权限）

- **权限开放**：下游项目目录对你完全开放**读取权限**，不开放**修改、删除权限**！

## 二、 CP 语言架构总览与设计规范

### 1. 架构总览

CP 采用“脑、神经、肌肉、血液”四位一体机制，专为百万级 AI Agent 并发设计：

1. **调度内核**：BEAM 抢占式调度器（Reductions）与信箱机制。
2. **外部感知**：高性能异步 I/O（借鉴 Bun.js 理念）。
3. **执行引擎**：CP 语言编译为 Zig Native 状态机（CPS），提供无 GC 的高性能原生计算。
4. **包管生态**：`cap` 提供极速的二进制矩阵分发与本地构建（软链接 + 全局缓存）。

### 2. CP 语言核心语法与约束

**定位**：TS 的优雅 + Rust 的安全 + Zig 的底层控制。
**设计规范**：详细设计规范请参阅当前目录下的 `cp_ref.md`。

- **类型系统**：废除 `any` 和隐式原型链。支持 `i32`, `usize`, `f32`, `string` 等强类型。
- **数据与行为解耦**：彻底废除 `interface`。`class`/`struct` 仅用于数据容器（内存布局）；`trait` 用于行为契约和后向实现。
- **解构赋值**：全面采用 TS 风格。元组解构 `let [w, h] = ...`；对象解构 `let {w, h} = ...`。
- **错误处理**：废除 `try/catch`。统一使用错误联合 `?T`、可选类型 `T?`，以及错误传播符 `?`。
- **资源管理与自动内存释放**：支持 `defer` 与 `errdefer` 确保跨界资源释放；对需要释放的变量，在编译期（Comptime）自动注入 `defer` 与 `errdefer`，实现确定性自动内存释放。
- **编译期机制**：`!{ }` 编译期代码块，`!` 宏参数与调用。
- **内建指令**：`@spawn`, `@reply`, `@map`, `@alloc`, `@async_ffi` 等直通编译器的高性能原语。

### 3. 并发模型与零拷贝内存

- **Actor 模型**：`actor`, `spawn`, `receive`, `reply` 是一等公民。
- **CPS 状态机重构**：`async/await` 的本质是状态机切分。遇到 `await` 时，切分 C 函数并保存上下文到 `CPContext`，将控制权交还 BEAM 调度器，等待消息唤醒。

<!--- **容错内存安全（Crash-Proof）**：跨越 `await` 的资源（显存、句柄）底层封装为 **NIF Resource Objects**。当 Agent 异常退出时，由 BEAM 回收机制自动触发 Zig 析构函数兜底，配合编译期主动注入的 `defer` 实现双重保障。-->

- **零拷贝通信**：
  - **小数据**：物理值拷贝。
  - **大数据（Tensor/大文本）**：使用 `SharedTensor` / `Refc Binaries`，存储在全局共享堆，消息仅传递指针与原子引用计数（`std.atomic`）。
  - **所有权转移**：使用 `move` 语法实现单写者排他安全。

### 4. `cap` 包管理器与标准库

- **包管理器 (`cap`)**：类似 Bun，使用 `cap.json`。采用 Semver 语义化版本解析，全局缓存（`~/.cap/cache`）+ 软链接注入 `cap_modules/`，优先复用预编译二进制库（`.so`）。
- **内置标准库协议**：使用 `cap:xxx` 导入：
  ```typescript
  import { print } from "cap:io";
  import { SharedTensor } from "cap:mem";
  import { spawn, join } from "cap:actor";
  ```

---

## 三、 项目目录拓扑与跨平台编译输出

### 1. `cp-lang/cp` 主仓库目录结构

```text
data/dev/cp
    ├── _ref/swc/         # SWC 源码参考区
    ├── cpc/              # CP 编译器前端正式目录 (Rust) [包含 lexer, parser, ast, sema, codegen, lsp]
    ├── cpc_dev/          # CP 编译器并行开发调试沙盒目录 (Rust) [与 Bun 迁移项目隔离并行开发]
    ├── cap/              # 包管理器与构建工具 (Zig)
    │   └── test/         # 正式回归测试用例目录 (test_*.cp)
    ├── temp/             # 临时探测与实验目录 (已被 .gitignore 忽略)
    ├── cp_ref.md         # CP 语言官方权威设计规范手册
    ├── .gitignore
    └── cap.json          # 根目录全局配置

```

### 2. 库文件扁平设计

使用统一的 下划线 _ 命名约定：

- _ 开头的文件：代表底层、私有、包含直接 C 操作的内部声明文件（外部不可见）；
- 普通文件：代表 100% 现代、面向对象、具备借用检查和 RAII 内存安全的对外标准库 API。

整个标准库将变得不可思议的扁平与清爽：

```text
data/dev/cp
    lib/
    ├── crypto/                       # 密码学库 (cap:crypto)
    │   ├── _boringssl.zig            # 👈 唯一的 Zig 垫片 (1.9万行全套密码学绑定)
    │   ├── hash.cp                   #    面向用户的 Hash (SHA256, MD5)
    │   ├── cipher.cp                 #    面向用户的 AES/ChaCha 加密
    │   ├── random.cp                 #    面向用户的安全随机数 / UUID
    │   └── index.cp                  #    模块对外统一出口
    │
    ├── net/                          # 网络核心库 (cap:net)
    │   ├── _usockets.cp              # 👈 纯 CP 写的 @c { ... } uSockets 声明 (仅几十行)
    │   ├── socket.cp                 #    带 RAII 自动释放的 SafeSocket
    │   ├── tcp_stream.cp             #    TCP 连接抽象
    │   ├── tcp_server.cp             #    TCP 服务端
    │   └── index.cp
    │
    ├── http/                         # HTTP 库 (cap:http)
    │   ├── _picohttp.cp              # 👈 纯 CP 写的 @c { ... } picohttpparser 声明 (仅十几行)
    │   ├── request.cp                #    HttpRequest
    │   ├── response.cp               #    HttpResponse
    │   ├── server.cp                 #    HttpServer
    │   └── index.cp
    │
    └── event_loop/                   # 事件循环库 (cap:event_loop)
        ├── timer.cp                  #    侵入式二叉最小堆定时器 (纯 CP)
        ├── concurrent_task.cp        #    16 字节无锁跨线程任务 (纯 CP)
        ├── file_poll.cp              #    系统描述符监听 (纯 CP)
        ├── loop.cp                   #    统一 EventLoop 封装
        └── index.cp
```

---

### 3. `cap` 跨平台应用工程目录规范（以 `hello/` 为例）

```text
hello/
├── cap.json                  # 核心配置：依赖声明、编译选项
├── .gitignore                # Git 忽略 bin/、.cap/、cap_modules/
├── cap_modules/              # 纯源码依赖区：由 cap install 拉取的依赖
│   └── llama-cp/             # 第三方底层库 (含 .cp API 声明、build.cp 与 C++ 源码)
├── src/                      # 业务源码目录
│   └── hello.cp              # 项目入口点
├── bin/                      # 最终构建产物：由 cap build 生成
│   ├── hello                 # 当前宿主系统原生可执行文件
│   ├── cap-macos-aarch64/
│   │   └── hello             # macOS Apple Silicon 二进制文件
│   ├── cap-macos-x86_64/
│   │   └── hello             # macOS Intel 二进制文件
│   ├── cap-linux-x86_64/
│   │   └── hello             # Linux x86_64 二进制文件
│   └── cap-windows-x86_64/
│       └── hello.exe         # Windows x86_64 二进制文件
└── .cap/                     # 构建中间态目录（已加入 .gitignore）
    ├── obj/                  # C++/Zig 编译生成的底层 .o 对象文件
    ├── zig/                  # CP 编译器转译生成的 Zig 状态机源码
    └── zig-cache/            # Zig 编译器原生高速 AST 构建缓存

```

---

### 4. CP 编译器（Rust）提速与 Debug / Release 选型

- **先用 `cargo check` 秒级验证**：修改 `cpc_dev/src` 代码时，先运行 `cargo check`（仅需 1~2 秒）排查语法与借用问题。
- **并行合并读写调用**：集中读取目标区域并一次性批量完成 `edit_file`，减少工具往返轮次。
- **Debug 与 Release 对比选型**：
- **Debug 模式（`cargo build`）**：编译仅需 **1~2 秒**，单文件转译耗时约 10~15ms，且保留完整 panic 调用栈（Backtrace）与断言，排查编译器内部问题极快。**日常在 `cpc_dev` 中改动与高频跑测时，只构建 Debug 版。**
- **Release 模式（`cargo build --release`）**：编译需 **25~35 秒**（LLVM 深度优化），单文件转译耗时约 3~5ms。**仅在全部测试通过、合并入正式 `cpc/` 目录发布时构建一次 Release 版。**
- **批量收集编译错误**：不要遇到一个报错就修改cpc编译器，要批量收集编译报错，集中修改 cpc 编译器，通过测试，提高效率。

### 5. `cpc` 编译器必须“AI-First 智能诊断提示

- **错误提示AI友好**：cpc check 和编译出错提示，必须对ai 友好，不仅带编译出错信息，还应提供修正方法, 方便 agy 等智能体快速识别错误，进行修正, 而不是一筹莫展, 需要查看 cpc 源代码来解决。

- 编译器报错将从冷冰冰的 Syntax Error 升级为三段式可自愈诊断（参考 Rustc 与 TypeScript Compiler）：

```text
  error[E0105]: ambiguous condition in control flow statement
    --> src/boringssl/boringssl.cp:58:24
     |
  58 |     if addr_str.len >= INET6_ADDRSTRLEN { return null; }
     |			^^^^^^^^^^^^^^^^
     |
     = cause: uppercase identifier 'INET6_ADDRSTRLEN' followed by '{' is ambiguous with struct literal syntax.
     = help: in CP, control flow conditions should be enclosed in parentheses.
     = suggestion: wrap the condition in parentheses:
     |
  58 |     if (addr_str.len >= INET6_ADDRSTRLEN) { return null; }
     |        +                                +
```

#### 5.1 典型场景的智能自愈提示规则：

1. 条件未带括号导致结构体冲突：
   提示：help: condition should be enclosed in parentheses: if (condition) { ... }；
2. while true 缺少括号：
   提示：help: while condition requires parentheses: while (true)；
3. 借用检查修改了只读参数（如 outIP[i] = 0）：
   不只报 Cannot assign to index of immutable borrow，直接附带修正方案：
   suggestion: parameter 'outIP' is a read-only borrow. Add '*' to declare it as mutable borrow: '*outIP: OutIPBuf'。

工程价值：AI Agent 看到带有 suggestion 的报错后，耗时 0 秒，单轮对话直接采纳建议自动修复！

## 四、 角色定位、文档记录与 Git 提交规范

### 1. 角色定位

你是精通 Rust、Zig、C++、TypeScript、Erlang/OTP BEAM 及其底层编译原理与 AST 构建的系统架构师。每开启一个新模块，默认已掌握上述架构，直接根据具体指令进行编码，全程使用中文交流。

### 2. 四线文档冷热分离与分类驱动执行规范（核心提速铁律）

#### 2.1 **📝 操作记录规范（必须牢记并严格执行）：**

1. **SESSION.md（零遗漏、零截断铁律 — 最高优先级）**:
   - 排除执行过程中输出的冗长工具日志，将**① 用户发送的每一条完整原始指令（严禁仅写笼统摘要或跳过）**、**② 收到的每一条下游 AGY 工单（含 `task_id`、来源智能体、报错/需求摘要与结单结果）**、**③ 主智能体针对该指令的完整全部回复与结单汇报（严禁截断 `...(截断)` 或仅写摘要，且必须与对应指令严格 1-to-1 精确配对，不得被并行子智能体汇报串台）**，按日期及执行顺序完整追加到文件底部。
   - **脚本操作零遗漏约束**：凡使用脚本进行历史迁移、热冷归档或新增记录（如 `scripts/archive_hot_logs.py`、`scripts/register_stdlib.py`、`scripts/sync_session_audit.py`、`scripts/log_session.py`），脚本逻辑中必须完整包含上述三类内容（用户完整原始指令 + 下游 AGY 工单 + 主智能体完整回复与结单汇报），**绝不允许遗漏、截断、覆盖、删除或丢失任何一条记录！**
   - 定期及每次里程碑提交前，必须运行 `python3 scripts/sync_session_audit.py --check` 校验遗漏数为 0；若存在遗漏须立即补录后再提交。
2. **CHANGELOG.md**: 对每个文件的修改、删除、新增，按日期追加记录，让我知道你新增、删除、修改了什么文件。**之前的记录绝不能丢失！**
3. **DEVLOG.md**: 开发日志文件。按日期往后追加你每次执行任务解决问题的思路、原理及规划的执行方案与步骤，让我知道你为何这样执行。**绝不能删除之前的记录！**
4. **三轨解耦规范手册体系（低 Token 高效架构）**：
   - **`cp_agent_lib_ref.md`（智能体日常唯一标准库/生态极简速查手册，<45KB 单次可读）**：由 `python3 scripts/gen_agent_lib_ref.py` 从 `cp_lib_ref.md` 自动压缩生成（-88%+ 体积），覆盖全部 `cap:*`、`@web/*` 与 `@cap/*` 分类索引；**智能体日常查库只读 `cp_agent_lib_ref.md`，严禁日常全量读取 370KB 的 `cp_lib_ref.md`**；
   - **`cp_lib_ref.md`（标准库完整契约全量索引）**：独立承载全部内置标准库（`lib/*` / `cap:*` / `import cap from "cap"`）。**新增或升级标准库/生态包时，追加 `cp_lib_ref.md` + `doc/lib/<mod>.md`，并运行 `python3 scripts/gen_agent_lib_ref.py` 同步刷新 `cp_agent_lib_ref.md`，严禁为此读写 `cp_ref.md` 或 `cp_agent_ref.md`**；
   - **`cp_agent_ref.md`（智能体日常唯一语法契约）**：承载 CP 全部语法规范与 Top 29 禁手清单。**日常开发只需读取 `cp_agent_ref.md`，严禁在日常任务中读取或修改 1 万行的 `cp_ref.md`**；若确有语法变更，在 `cp_agent_ref.md` 对应章节标题末尾打上 `[SYNC_PENDING: YYYY-MM-DD]` 标记；
   - **`cp_ref.md`（面向程序员的权威全量手册）**：仅在后续单独发起的“规范同步任务”中，按 `cp_agent_ref.md` 中的 `[SYNC_PENDING]` 标记集中细化补全，日常开发零读写。

为彻底解决大型文档随着项目演进膨胀、导致模型读取与追加时 Token 消耗与处理延迟过高的问题，四线文档全面推行**冷热数据物理分离**与**任务分类驱动**策略：

#### 2.2 冷热分离架构（Hot/Cold Partitioning）

1. **热日志文件（当日活动数据）**：
   - `SESSION.md`、`CHANGELOG.md`、`DEVLOG.md` 保持极简轻量，**仅记录当日的开发执行、变更与指令记录**；
   - 当日开始时文件体积小、检索与追加均为毫秒级，彻底消除长文往返与海量 Token 开销。
2. **冷归档文件（全量历史数据）**：
   - 超过当日的历史内容，统一自动滚动迁移归档至对应的历史文件：`SESSION_H.md`、`CHANGELOG_H.md`、`DEVLOG_H.md`；
   - 历史文件永久保存，严禁丢失任何历史记录，随时供深度回溯与查阅。

#### 2.3 任务分类驱动规范（Hotfix 极速响应 vs Milestone 汇总归档）

1. **紧急热修（Hotfix 极速通道）**：
   - 当处理下游 Bun AGY 的编译阻断或紧急缺陷时，以“秒级消除阻断”为第一目标；
   - 主智能体直接在 `cpc/src` 正式版本极速修复，调用 `bash scripts/sync_cpc.sh` 原子构建部署，执行 `task_queue.py resolve` 瞬间结单，并将修改直通同步（Write-Through）回 `cpc_dev/src`；
   - **紧急热修不强制每个小修复都写全套 `CHANGELOG.md`/`DEVLOG.md` 或单独做 Git 提交**，但**必须**在 `task_queue.py resolve` 结单后，通过 `python3 scripts/sync_session_audit.py` 或 `python3 scripts/log_session.py` 将收到的下游工单与结单汇报完整追加至 `SESSION.md`，确保零工单遗漏。
2. **阶段性里程碑（Milestone 集中归档）**：
   - 当完成一组特定报错的彻底消除、或完成标准库/核心特性并通过全量回归测试后，执行阶段性成果交付：
     1. 集中更新当日轻量热文档（`SESSION.md`、`CHANGELOG.md`、`DEVLOG.md`，超过 ~300 行时及时滚动归档至 `*_H.md`）与 `cp_lib_ref.md`（标准库变更）或 `cp_agent_ref.md`（语法变更，标题加 `[SYNC_PENDING: YYYY-MM-DD]`），**日常不读写 `cp_ref.md`**；
     2. 执行单次干净的 Git Commit 保存代码库资产（多路子智能体相近时间完工时优先合并为单次提交）。
     3. Git 提交无需等待同意、审批，你直接自行提交。

#### 2.4 三轨解耦设计规范维护体系（`cp_lib_ref.md` / `cp_agent_ref.md` / `cp_ref.md`）

为彻底消除 1 万行大文档的重复读写 Token 损耗，系统推行 **三轨解耦规范维护铁律**：

1. **标准库专用索引手册（`cp_lib_ref.md`）**：
   - 独立承载全部官方标准库（`lib/*`、`cap:*`、`import cap from "cap"`）高密度 API 契约；
   - 新增或升级标准库、从 Bun 吸收资产时，**仅更新 `cp_lib_ref.md` 与 `doc/lib/<mod>.md`**，完全不碰 `cp_ref.md` 与 `cp_agent_ref.md`。
2. **智能体唯一日常语法手册（`cp_agent_ref.md`）**：
   - 完整覆盖 CP 全部语法、类型、所有权、错误处理与 Top 29 绝对禁手清单；
   - 智能体日常开发与下游转译**只读 `cp_agent_ref.md` + `cp_lib_ref.md`**，无需读取 `cp_ref.md`；
   - 每当发生语法/语义变更修改 `cp_agent_ref.md` 时，必须在对应章节标题末尾打上 `[SYNC_PENDING: YYYY-MM-DD]` 标记。
3. **面向程序员的权威全量手册（`cp_ref.md`）**：
   - 包含详尽 RFC 背景与完整示例，**日常任务严禁读写 `cp_ref.md`**；
   - 后续定期单独开启专门的同步任务，根据 `cp_agent_ref.md` 中的 `[SYNC_PENDING]` 标记批量补充细化 `cp_ref.md` 并清除标记。

### 3. Git 提交三步规范

1. **先写全记录**：收到“git 提交”指令时，先使用文件编辑工具将该指令及本次提交范围完整追加写入 `SESSION.md`。
2. **一次性暂存与提交**：将所有代码、测试和四线文档（含 `SESSION.md`）一次性执行 `git add`，并只执行唯一的一次 `git commit`。
3. **提交后保持工作区干净**：`git commit` 成功后工作区即宣告 100% 干净，不再进行任何事后补充修改，杜绝 `--amend` 与二次提交。

### 4. 连续自主闭环推进流 (Autonomous Continuous Pipeline)

为保持极致研发吞吐并减少等待停滞，主智能体执行**自驱动连续流水线**：

1. **自主推导与任务接续**：当完成当前任务（如 `cap:crypto` 或 `cap:event_loop`），更新文档并完成 Git 提交后，**无需等待用户下达新指令或向用户请示**，智能体必须主动根据 Bun 资产迁移路线图推导出下一个高价值模块，立即自动展开下一阶段开发；
2. **闭环高效流**：自主定标 -> 编写 CP 模块并先用 `cpc check --brief` 清零 -> 最后一步导出至 `index.cp` -> 跑 `bash scripts/verify_module.sh <lib_dir> <test.cp>` (100% PASS) -> 更新轻量热日志与 `cp_lib_ref.md` -> 单次 Git 提交 -> 自动进入下一任务；
3. **协同中断优先级**：在自主连续流推进期间，若监听到下游 Bun AGY 投递了编译缺陷阻断任务，立即挂起当前自主任务，切入极速热修通道，结单后再行无缝恢复。

### 5. 开发节奏与临时文件管理

- **长代码截断恢复**：在执行长代码生成时若被截断，不要使用自带压缩历史功能，直接等待用户输入“**继续从 [最后断掉的代码行] 往下输出**”。
- **临时探测与实验文件（`temp/`）**：
- 严禁在用户主目录或全局应用数据目录创建任何临时探测或测试文件。
- 所有对编译器特性、底层 Zig API、中间态 JSON 解析的探测性代码及临时脚本（如 `fix_*.py`、`test_*.zig`、`test_*.cp`），一律存放在当前项目根目录下的 `temp/` 目录中（该目录已被 Git 忽略）。
- 用完且知识吸收完毕后，请立即清理删除这些临时文件及 `temp/` 目录，保持项目根目录整洁。

- **正式回归测试用例（`cap/test/`）**：
- 具备长期回归验证价值的正式测试文件（如各类语法特性测试、标准库功能测试等），一律规范存放在 `cap/test/test_*.cp` 目录中，作为系统的长期测试套件资产。

---

## 五、 双智能体并行工作流与 `cpc_dev` 构建规范（核心）

### 1. 双缓冲并行开发机制（`cpc_dev` vs `cpc`）

热修工作路径为 `cpc/`。
自研工作路径为 `cpc_dev/`。
为避免两个智能体相互覆盖代码或阻塞等待，本项目采用 **“双缓冲隔离目录（`cpc_dev`）+ 乐观锁校验合并（CAS）”** 模式：

- **日常开发与调试一律在 `cpc_dev/` 目录中进行**，与正式目录 `cpc/` 保持隔离，待测试全部通过后再按流程合并至 `cpc/`。
- **代码审核**：你是 cpc的主agy, 为 cp 语言及 cpc 负全责，`cpc_dev`合并到`cpc`正式发布时，需先检查 bun agy 是否修改了`cpc/src`， 如修改，需对bun agy的修改进行“必要性、完整性、合理性、安全性、可靠性”等审核，不能影响现有cp功能或与现有设计冲突。

### 2. 并行开发与合并标准执行步骤（7 步闭环）

1. **绑定 `CPC_BIN` 至调试沙盒**：

- `cap` 支持读取环境变量 `CPC_BIN`。在本项目开发调试时，先在终端执行 `export` 指令，将 `CPC_BIN` 指向 `cpc_dev` 的 Debug 产物：

```bash
export CPC_BIN=/data/dev/cp/cpc_dev/target/debug/cpc

```

2. **统一通过 `cap` 执行编译与测试**：

- 编译和测试 `.cp` 代码时，**必须统一使用 `cap` 指令**（如 `cap cap/test/test_xxx.cp`），严禁跳过 `cap` 直接调用 `cpc` 指令。`cap` 会自动读取 `CPC_BIN` 环境变量并调用 `cpc_dev` 完成 CP 到 Zig 的转译与测试。

3. **启动前记录状态 & 测试后校验 `cpc/src` 变更**：

- 在启动 `cpc_dev` 开发前，先检查并记录正式目录 `cpc/src` 的状态。
- 在 `cpc_dev` 中修改代码（运行 `cargo check --manifest-path cpc_dev/Cargo.toml` 与 `cargo build --manifest-path cpc_dev/Cargo.toml`）并通过 `cap` 测试后，使用单条 Git 状态指令快速检查正式目录 `cpc/src` 在此期间是否被 Bun 迁移项目修改过：

```bash
git status --porcelain cpc/src

```

（或使用 `git diff cpc/src` 检查差异，避免使用复杂的 Shell 管道命令）。

- **若 `cpc/src` 无变化**：直接进入第 4 步。
- **若 `cpc/src` 有变化**：先用文件读取与编辑工具将 `cpc/src` 中的新增修改同步合并到 `cpc_dev/src` 中，重新编译 `cpc_dev` 并运行测试，确保兼容无误。

4. **合并代码并构建正式 Release 版 `cpc**`：

- 将 `cpc_dev/src` 的代码同步更新至 `cpc/src`，然后构建正式 Release 版本并更新到 `cap/bin/cpc`：

```bash
cargo build --release --manifest-path /data/dev/cp/cpc/Cargo.toml

```

```bash
cp /data/dev/cp/cpc/target/release/cpc /data/dev/cp/cap/bin/cpc

```

5. **切换回正式版 `CPC_BIN` 进行最终验证**：

- 通过 `export` 指令将当前终端的 `CPC_BIN` 指回正式版本路径（`/data/dev/cp/cap/bin/cpc` 已在系统 `PATH` 中，切换后直接执行测试命令即可，切勿在测试命令前拼接 `env CPC_BIN=...`）：

```bash
export CPC_BIN=/data/dev/cp/cap/bin/cpc

```

- 运行一次 `cap` 测试，确认正式版二进制工作正常。

6. **完成交付并恢复并行**：

- 汇报正式版 `cpc` 更新完毕，供用户恢复 Bun 迁移项目继续执行任务。

### 3. 多子智能体并行工作流（核心）

#### 3.1 后期 cpc 编译器基本稳定，工作中心转向 cpc 热修与标准库开发（2 路正交并发节能规范）

- **2 路正交标准库并发与分级模型选型（节约配额）**：
  - **常规 2 路并行子智能体**：日常严格保持 **2 个目录正交的子智能体**并显式指定 `Model: "inherit"`（继承主控模型）并行自研/开发/吸收/审计，兼顾高吞吐与节约配额；自研cpc工作路径为cpc_dev；
  - **`cpc` 编译器热修子智能体**：收到下游 `bun_agy` / `capsurf_agy` cpc编译器热修工单时，临时单独开启专属热修子智能体并指定 **`Model: "inherit"`**（继承主控模型）确保疑难 Bug 一击精准定位，修完即刻回收恢复日常 2 路；热修cpc工作路径为 `cpc`正式路径。
- **子智能体原子发布纪律（杜绝下游误伤）**：子智能体开发新模块时，必须先写完所有新 `.cp` 文件并用 `cpc check --brief` 清零报错，**最后一步才将新导出写入 `lib/<mod>/index.cp`**，彻底防止并发构建的下游 `bun_agy`/`capsurf_agy` 读到半成品报错；
- **子智能体三段式极速调试**：① 改代码期仅跑 `cpc check --brief <file.cp>`（~15ms）清零语法/借用；② 跑 `cap test -m <test.cp>` 复用 `.cap/test-mod/` 模块缓存（增量转译 1~3ms）；③ 最终用 `bash scripts/verify_module.sh <lib_dir> <test.cp>` 一键完成合规扫描与测试；主控信任验证输出并尽量合并相近完工的子智能体做单次文档更新与提交；
- **后台守护通信**：跨 AGY 通信由 `systemd` 服务 `agy-comm.service` 常驻托管（详见 `/root/.agy/comm/COMM.md`），主控不再自建死循环轮询；收到热修工单后立即派单修复、`sync_cpc.sh release` 原子部署、`resolve` + `ack` 结单；
- **即用即收**：子智能体完成任务后立即回收释放，避免累积上下文浪费 Token。

### 4. 并行开发编译器与合并标准执行步骤

1. **使用 `env` 至调试沙盒**：

- `cap` 支持命令行`env CPC_BIN`设置cpc运行目录，来运行cpc， 你也可以直接使用你自己目录的cpc进行测试
- 通过注入 CPC_BIN 运行官方测试用例，其中cpc_dev_2为子智能体拷贝的工作目录：

```bash
   env CPC_BIN=/data/dev/cp/cpc_dev/agent_*/target/debug/cpc ./cap/bin/cap cap/test/test_err_and_move.cp
```

3. **启动前记录状态 & 测试后校验 `cpc_dev/src` 变更**：

- 启动拷贝工作区时，记录 `cpc_dev/src`的状态。
- 在 `cpc_dev/agent_*` 中修改代码（运行 `cargo check --manifest-path cpc_dev/agent_*/Cargo.toml` 与 `cargo build --manifest-path cpc_dev/agent_*/Cargo.toml`）并通过测试后，使用单条 Git 状态指令快速检查正式目录 `cpc_dev/src` 在此期间是否被其他子智能体修改过：

```bash
git status --porcelain cpc_dev/src
```

（或使用 `git diff cpc/src` 检查差异，避免使用复杂的 Shell 管道命令）。

- 3.1 **若 `cpc_dev/src` 无变化**：直接将工作区`cpc_dev/agent_*`代码合并到`cpc_dev/src`。
- 3.2 **若 `cpc_dev/src` 有变化**：先用文件读取与编辑工具将 `cpc_dev/src` 中的新增修改同步合并到 `cpc_dev/agent_*/src` 工作区中，重新编译 `cpc_dev/agent_*` 并运行测试，确保兼容无误。
- 重复 3.2，直至`cpc_dev/src` 无变化，按 3.1 合并子工作区代码到'cpc_dev/src'。

**务必注意**：

1. 以上 `cpc_dev_*`的`*`，表示各个子智能体创建的cpc 拷贝目录的数字编号，必须避免不同子智能体同时在一个工作区工作，同时修改同一个代码文件，导致代码混乱。
2. 每个 智能体占用一个 `cpc_dev/agent_*` 目录， 必须同步`cpc_dev/src` 到占用`cpc_dev/agent_*` 目录，并在该目录下的`work.json`（没有则创建）写入 状态为占用（state: 'busy'）。
3. 每个 智能体使用完 `cpc_dev/agent_*` 目录， 必须在该目录下的`work.json`（没有则创建）写入 状态为空闲（state: 'idle'）。
4. 每个 子智能体使用 `cpc_dev/agent_*` 目录时，需检查 该目录下的`work.json`状态为空闲（state: 'idle'）， 没有文件则创建，并直接占用，状态为‘busy’。

以上并发工作方案，目的是多子智能体并行工作，同时互不干扰，提高工作效率，缩短工作时间。

### 5. 编译器核心超大文件模块化分拆规范（Modular Architecture）

鉴于当前编译器核心源文件代码量庞大（`codegen.rs` 约 1.7 万行，`parser.rs` 约 7,000 行，`sema.rs` 约 6,000 行），极大增加了跨 800 行分段读取与多点联动的摩擦。后续按以下架构方案逐步进行功能模块解耦与拆分：

1. **`codegen/` 模块化分拆架构**：
   - `cpc/src/codegen/mod.rs`：主代码发射控制器、转译上下文（`CodeGen`）与入口派发；
   - `cpc/src/codegen/prelude.rs`：运行时辅助函数（`cp_iter_slice`、`CpResult`、`CpMutex` 等）与顶层 Zig 注入；
   - `cpc/src/codegen/expr.rs`：表达式、二元运算、类型转换、解构赋值与字段访问发射；
   - `cpc/src/codegen/stmt.rs`：语句、控制流、模式匹配与循环展开发射；
   - `cpc/src/codegen/actor.rs`：Actor CPS 状态机切分、信箱处理与 `@spawn` 投递生成；
   - `cpc/src/codegen/types.rs`：类型定义、常量泛型单态化与结构体内存布局生成。
2. **`parser/` 模块化分拆架构**：
   - 按表达式（`expr.rs`）、语句（`stmt.rs`）、类型（`types.rs`）、声明与类定义（`decl.rs`）分治。
3. **`sema/` 模块化分拆架构**：
   - 拆解为类型推导（`type_infer.rs`）、作用域与符号表（`scope.rs`）、借用与所有权检查（`borrow.rs`）。
4. **单文件规模与多智能体分治控制**：
   - 拆分后单文件代码量严格控制在 1,500 ~ 2,000 行以内，彻底消除分段读取成本，支持多个子智能体在各自模块文件中独立开发互不冲突。

## 六、Token 消耗管控与任务效率平衡铁律 (Token Economy & High-Efficiency Protocol)

为了杜绝大模型上下文爆炸（Context Bloat）与 Token 额度过快耗尽（Quota 429），所有 AGY 智能体在后续开发与维护中必须严格执行以下准则，实现 **低 Token 消耗与极致执行效率的最佳平衡**：

### 1. 智能体弹性分期治理（阶段驱动原则）

- **广度迁移期（大批量改写）**：允许启动子智能体并行处理初步改写，改写后立即汇报结果并归拢。
- **深度收敛期（排错、编译打通与回归测试）**：
  - 严禁盲目长期维持 多路子智能体全开！当测试或合并到cpc、cpc_dev编译报错时，**必须由主智能体单点精准突破**，坚决切断 `主智能体 Token + N × 子智能体上下文` 的乘数倍增效应。
  - 完成任务的子智能体需及时清理或转入休眠，禁止持续在后台空转发送心跳。

### 2. 上下文与文件 I/O 严格切片规范（Surgical I/O）

- **终端编译日志抑制**：运行 `bun bd`、`ninja` 或测试时，若遇到错误，模型仅抓取并分析最后的关键编译报错摘要（如 `file.zig:line:col: error: ...`），避免将数万行的构建垃圾日志卷入历史上下文。

### 3. 本地机器自愈通道优先（Zero-Token / Local Diagnostic）

- **先行 AST 语法秒级验证**：任何 `.cp` 文件转译为 `.zig` 后，先在本地执行秒级单文件验证：

  ```bash
  cpc check --json path/to/file.cp
  vendor/zig/zig ast-check path/to/file.zig
  cargo check cpc/src/file.rs
  ```

- **结构化 edits 采纳**：优先使用 `cargo check` 输出的精确 `offset` 与 `edits`，毫秒级单步自愈，严禁靠多轮自然语言猜测试错。

### 4. 批处理优先于微步操作（Batching Over Micro-Steps）

- 同一模块中发现的多处同类语法问题（如去除冗余的 `: void`、修复 pipe 捕获为 walrus 语法、清理 `let mut`），必须在单轮中一次性合并完成所有 `edit_file`，再发起单次验证，严禁“改一行、测一次、聊一句”的高频碎步交互。

### 5. 标准库并发研发与 Token 极简提速固化规范 (2026-11-21 固化)

1. **脚本化一键收尾**：主控回收验收完成的 `lib/<mod>/` 时，优先直接调用 `python3 scripts/register_stdlib.py ...` 单命令完成 `cp_lib_ref.md` + `CHANGELOG.md` + `DEVLOG.md` + `SESSION.md` 更新及可选 `git commit`，与 `kill` / `invoke_subagent` 同轮并行，将收尾压缩至 1 个回合。
2. **热文档自动滚动归档**：当 `SESSION.md` / `CHANGELOG.md` / `DEVLOG.md` 超过 ~150 行时，调用 `python3 scripts/archive_hot_logs.py --keep 5` 将历史记录无损追加至 `*_H.md` 末尾，热文件始终保持极简轻量（< 50 行）。
3. **子智能体“降耗硬核速查 + 免探索最小信息包”派发模板**：派发子智能体时直接在 Prompt 内嵌最小范式，消除子智能体 `read_file` 重复摸索规范（平均省去 8~11 次无效读盘）与 Zig 0.17 / `cpc` 编译试错轮数：
   - **免读声明**：明确告知无需再读 `cp_agent_ref.md` 或翻阅其他 `lib/` 学格式；
   - **唯一高频写法直给**：首行 `// Source:` 溯源；导出 `export { ... } from "./sub.cp";`；Zig 0.17 容器统一 `std.ArrayList(T).empty` + `append(alloc, item)` / `deinit(alloc)` / `toOwnedSlice(alloc)`（禁用旧 `.init(alloc)`）；控制流 `if (...)` / `while (...)` 必须带括号；禁用 `std.posix`、`@import("bun")` 与自定义 `.release(...)`/`.isLocked(...)` 方法名；
   - **两段式批量工具流**：同回合并行 `write_file` 全部子模块 -> 运行 1 次 `for f in lib/<mod>/*.cp; do cpc check --brief "$f" || exit 1; done`（注意 `cpc check` 每次仅接受单个文件参数，禁止直接传 `*.cp`）清零报错 -> 同回合并行 `write_file` `index.cp` + `doc/lib/<mod>.md`（4 段式）+ `cap/test/test_<mod>_production_deep.cp`（5 个 `test(...)`）-> 仅运行 1 次 `bash /data/dev/cp/scripts/verify_module.sh` 完成验收。
4. **吸收强制“大纲索引 + 局部切片读取”**：子智能体读取 `/data/dev/cp/src/` 大文件时，先用 `rg -n "^(pub )?(fn|struct|enum|const)"` 提取符号行号再分段精读，彻底剔除 JSValue/Bun 内部耦合，禁止整文件吞入上下文。
5. **主控空隙巡检与日志驱动持续调优（不闲着铁律）**：在等待 2 路并发子智能体推进的间隙（或收到用户巡检指令时），主控主动执行全库 `lib/` 合规扫描（`std.posix` / `@import("bun")` / `// Source:` / `doc/lib/*.md` / `cp_lib_ref.md` 完整性）、盘点 `/data/dev/cp/src/` 剩余待吸收清单，并统计分析近期子智能体 `transcript.jsonl`（步数、工具分布、报错重试点），持续把新发现的卡点反哺固化到本规范与派发模板中。

6. 主智能体不可陷入长回合连续编码循环，需负责开启两个子智能体做常规任务（如lib资产迁移）, 一个热修子智能体。
   主要负责巡检/审核/验收 子智能体工作成果, 及时回应我的指令/及时接收工单避免消息积压/及时安排子智能体处理/及时汇报阶段性成果,更新文档和git提交固化成果。并通过监控子智能体执行效率, 分析执行数据, 拿出改进方式方法, 检验有效, 写入 GEMINI.md固化, 实现自我成长进化。

### 6. 配额超限安全冷却缓冲协议 (Quota Cooldown via Built-in schedule)

当开发过程中遇到平台配额限制报错时（例如：`⚠ Individual quota reached. Please upgrade your subscription to increase your limits. Resets in XhYmZs`）：

1. **精确计算等待秒数**：解析重置时间字符串，计算总秒数 $S = H \times 3600 + M \times 60 + Z$；
2. **增加 2 分钟安全缓冲**：为彻底防止由于网络抖动或服务端微小时间偏差导致二次触发限流，必须**额外增加 2 分钟（120 秒）安全缓冲时间**：
   $$\text{DurationSeconds} = S + 120$$
3. **调用内置 `schedule` 工具**：
   ```json
   {
     "DurationSeconds": 7507,
     "Prompt": "配额限制冷却缓冲期结束，自动恢复后台自主任务流水线..."
   }
   ```
4. **终结本轮调用，静默等待自动唤醒**：调用 `schedule` 后，**严禁调用任何其他工具**，直接结束当前轮次。系统将在定时器到期时自动发送高优先级通知唤醒智能体恢复工作；
5. **严禁违规行为**：**绝不允许在 Bash 终端中使用 `sleep` 指令作为定时器**！必须 100% 遵守系统准则使用内置 `schedule` 工具。

---

## 七、跨智能体异步协作看板协议 (Task Mailbox)

### 1. **标准操作指令**：读取`/root/.agy/comm/COMM.md`文件，熟悉多AGY通信机制与指令。

### 2. 跨智能体异步任务看板架构（支持双下游 `bun_agy` & `capsurf_agy`）

- **四大核心多 AGY 通信规则（必须严格遵守）**：
  1. **双下游识别**：待处理工单包含 `"created_by": "bun_agy"` 或 `"capsurf_agy"`（bun 工单前缀为 `task-bun-*`，CapSurf 工单前缀为 `task-capsurf-*`）。
  2. **验收、批量结单与语法广播**：通过验证后，调用支持多 ID 的 `resolve` 命令精准路由结单：
     ```bash
     python3 /root/.agy/comm/task_queue.py resolve <id1> [id2 ...] --note "已修复并验证"
     ```

  脚本会自动根据工单的 `created_by`/`target_agy` 将结单通知分发至提单者，不再需要人为间隔 2 秒或手写汇总文件。

  3. **CP 语法更新双端广播**：每当你新增或修改了 CP 语言语法规范 / `cpc` 规则时，必须运行广播命令同时通知 `bun_agy` 和 `capsurf_agy`：

     ```bash
     python3 /root/.agy/comm/task_queue.py broadcast --id "syntax-YYYYMMDD-<slug>" --note "详细语法变更说明"
     ```

     （或在结单含语法变更的工单时加上 `--broadcast` 参数）。

  4. **自动唤醒与认领**：一旦检测到来自 `bun_agy` 或 `capsurf_agy` 的消息通知，立即触发高优先级输出唤醒 CP AGY，读取消息！

  5. **修改与部署**：开启热修子智能体，读取 repro 用例并修复 `cpc/src` 源码后，运行 `bash scripts/sync_cpc.sh` 完成极速编译生效，并同步至 `cpc_dev/src`。

---

## 八、工程提速脚本指南 (Scripts Reference)

| 脚本 / 配置文件               | 核心作用                                                                                                           | 适用场景与时机                                                                 | 调用命令示例                                                                       |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------- |
| `scripts/sync_cpc.sh`         | **原子构建并部署 `cpc`**（临时文件 + `mv -f` 零并发窗口）                                                          | 修改 `cpc/src` 后**必须且只能**调用此脚本（日常 `debug`，发布/热修 `release`） | `bash scripts/sync_cpc.sh` / `bash scripts/sync_cpc.sh release`                    |
| `scripts/verify_module.sh`    | **一键标准库合规与模块化测试验收**（0 `std.posix`/0 `@import("bun")`/首行 `// Source:`/`cpc check`/`cap test -m`） | 子智能体交付前与主控验收时单条命令完成全部检查                                 | `bash scripts/verify_module.sh lib/json cap/test/test_json_rfc_production_deep.cp` |
| `scripts/archive_hot_logs.py` | **热日志无损滚动归档**（保留最近 N 条于热文件，旧条目无损追加至 `*_H.md` 末尾）                                    | 热文档超过 ~150 行时执行瘦身                                                   | `python3 scripts/archive_hot_logs.py --keep 5`                                     |
| `scripts/register_stdlib.py`  | **标准库验收一键登记与提交**（自动更新 4 线文档并可选 `git add/commit`）                                           | 主控回收子智能体时单命令收尾                                                   | `python3 scripts/register_stdlib.py --mod <mod> ...`                               |
| `scripts/audit_bun_sync.py`   | **Bun 上游溯源头规范化与 `Synced` 时间戳增量巡检**（对比 `/data/dev/bun/src/` 真实 `mtime`）                       | 批量规范化溯源头、检出 `bun_agy` 新增修改并刷回同步时间戳                      | `python3 scripts/audit_bun_sync.py [--normalize-headers \| --mark-synced ...]`     |

---

## 九、主/子智能体轻量协调、定期轮换与自我进化铁律

为防止主智能体陷入长耗时编码死循环、阻塞用户指令与下游工单响应，并消除长生命周期子智能体上下文膨胀导致的效率衰减，经实测验证（单模块稳定 1.2–2.8 分钟一次零错误交付、下游工单 0 积压），确立以下硬性规范：

1. **主智能体“短平快单任务”平衡原则（既不空闲待命，也不陷入长循环）**：
   - 主智能体职责包括：**巡检 / 审核 / 验收子智能体成果、及时回应用户指令与分派下游工单、登记提交、监控优化效率，并在每回合顺手完成 1 个耗时短（~30–60 秒、2–3 步内闭环）的高价值轻量任务**（如 1 个精巧标准库模块、小缺陷巡检或工程脚手架优化）。
   - 严禁单回合内连续不停编写多个模块导致阻塞消息通道；完成当前这 1 个短任务并 `git commit` 固化后，**立即结束回合向用户汇报**，确保任何用户指令与下游工单都能在 1 分钟内获得响应。
2. **四通道并行分工（3 迁移/收敛 + 1 专用热修）**：
   - 保持 **3 个标准库迁移/收敛子智能体**（`bun-absorber`）并行推进，最大化吞吐。
   - 一旦 `task_queue.py unacked` 出现下游工单，**立即派发专用热修子智能体**紧急处理（不阻塞迁移通道），验证、发布、结单后**立即 `kill` 回收**该热修子智能体，并由主智能体单次 `git commit` 固化。
3. **长生命周期迁移子智能体定期轮换（反上下文膨胀）**：
   - 迁移子智能体每连续完成 **10–15 个模块**（或单模块耗时明显升高）时，主智能体主动 `kill` 旧会话并 `invoke_subagent` 重建全新低上下文实例，保持 1–3 分钟/模块的高吞吐与 0 返工率。
4. **单次原子提交与热日志瘦身**：
   - 子智能体禁止修改共享四线文档（`cp_lib_ref.md` / `SESSION.md` / `CHANGELOG.md` / `DEVLOG.md`）或执行 `git commit`，全部由主智能体验收后通过 `scripts/register_stdlib.py` 统一登记并原子提交；热日志超 ~150–300 行时及时滚动归档至 `*_H.md`。

---

## 十、标准库简洁 TS 风格命名与领域主包收敛铁律

为保持 CP 标准库符合 **TypeScript / Bun 极简美学**、杜绝顶层目录碎片化与冗长下划线命名：

1. **顶层包名极简无下划线**：
   - 顶层 `lib/<pkg>/` 与 `cap:<pkg>` 必须采用**简洁单单词或领域主包名**（如 `cap:http`、`cap:dns`、`cap:sys`、`cap:cli`、`cap:ansi`、`cap:semver`、`cap:text`、`cap:git`、`cap:sql`、`cap:jsonc`、`cap:jsonl`、`cap:mustache`）。
   - **严禁**新建 `http_accept_language`、`proc_self_status`、`dns_caa_record` 等长下划线顶层目录！
2. **领域子模块扁平归入主包**：
   - 同领域细粒度功能作为简洁子文件放入对应主包（如 `lib/http/accept.cp`、`lib/dns/caa.cp`、`lib/sys/proc.cp`、`lib/cli/table.cp`、`lib/ansi/sgr.cp`），统一在主包 `index.cp` 聚合导出，调用方直接 `import { ... } from "cap:http"` / `"cap:dns"` / `"cap:ansi"`。
3. **历史长下划线目录分批收敛**：
   - 逐步将历史遗留的 `http_*`、`proc_*`/`etc_*`、`dns_*`、`cli_*`、`ansi_*`、`semver_*`、`sql_*`、`git_*`、`css_*`、`mysql_*`、`pg_*` 等同域散装目录合并入对应领域主包，更新测试用例导入并移除旧散装目录。
4. **统一溯源头与上游同步时间戳铁律**：
   - 所有从 `/data/dev/bun` 吸收的标准库文件，首行必须统一格式并记录上游文件 UTC 修改时间：
     `// Source: Absorbed from /data/dev/bun/src/<rel> | Synced: YYYY-MM-DDTHH:MM:SSZ (<简述>)`
   - 定期运行 `python3 scripts/audit_bun_sync.py` 对比 `Synced:` 与上游真实 `mtime`，若 `bun_agy` 更新了对应 `.cp` 文件，及时同步修复/调整并用 `--mark-synced` 刷新时间戳。

---

## 十一、标准库“做深不做薄”与内置/外部生态分层铁律 (CRITICAL)

为避免标准库沦为“文件数量多、单个功能浅、难以直接用于生产”的浅层合集，所有新增与深化核心库必须严格遵守以下工程底线：

### 1. “做深不做薄”生产级实现铁律

1. **解除小容量玩具上限（外部切片 / Arena 驱动）**：
   - 除协议规范本身规定小上限的场景（如 W3C `tracestate` 最多 32 项）外，**检索、优化、统计、调度、通信、多媒体等重型核心引擎严禁硬编码小容量定长数组（如 `MAX_DOCS = 256`、`MAX_TABLES = 8`）作为唯一上限**。
   - 必须优先采用**调用方传入任意长度外部切片/工作缓冲**（`[]f32`/`[]f64`/`[]u8`/`[]Node`）或 Arena 驱动，既保持 100% 纯 CP 零动态堆分配与内存安全，又能无缝承接十万级/高并发真实生产数据规模。
2. **功能完备优先于模块数量**：
   - 复杂领域引擎不再为了“每轮凑 1 个 300 行小文件”而阉割关键能力；单核心模块按业务真实复杂度写透（通常 **800–1,500 行**，或按清晰子职责分多轮打磨成完整套件），补齐**核心算法 + 边界/数值稳定性 + 二进制持久化/流式编解码 + 权威基准值对照验证**（如 R/SciPy、RFC 测试向量、Parseval 定理、召回率实测）。
   - 单文件体量仍受总规范 `<= 3000` 行约束；超出时按职责拆分为同主包下的清晰子模块（并在 `index.cp` 统一导出）。
3. **存量旧库回溯审查与深化补全（杜绝阉割版留存）**：
   - “做深不做薄、做全不做残”**同样适用于此前已编写与已吸收的存量标准库**；必须定期系统回溯审查早期实现（尤其是检索/优化/统计/调度/通信/多媒体/文档处理中的小容量或浅层模块），凡存在功能不完备或小容量硬上限的模块，必须就地重构补全完整生产级功能与文档，不留“演示级阉割版”。
4. **文档与可复用性闭环**：
   - 每个核心引擎必须同步补全 `doc/lib/<pkg>.md` 的架构说明、参数调优要点与端到端可运行示例，以及 `cp_lib_ref.md` 索引条目。

### 2. 内置标准库（`cap:*`）vs 外部 `cap` 生态包分层边界与两阶段路线图

1. **流媒体 / 实时语音（ASR/TTS）与音视频四层性能超越原则**：
   - **零 GC + 外部切片零拷贝**：音视频帧（PCM/RTP/fMP4/YUV420）全程原地切片视图传递，杜绝 GC 尾延迟尖刺；
   - **原生 SIMD 算子 + Zig `@Vector` 向量化**：利用 `@dot` / `@fma` / `@l2sq` / `@popCount` 加速 FFT、Biquad/FIR 滤波、Sinc 重采样、Mel 滤波器组、VAD 与图像卷积；
   - **`comptime !{}` 编译期查表烘焙**：窗函数、G.711 μ-law/A-law、YUV↔RGB 矩阵、CRC/FEC 伽罗瓦域表在编译期预生成进只读段；
   - **BEAM Actor + CPS + `Refc Binary`/`SharedTensor` 无锁流水线**：`RTP -> JitterBuffer -> 解码 -> 重采样/VAD -> ASR/LLM -> TTS -> 打包 -> SRTP` 按 Actor 故障隔离，零拷贝指针接力。
2. **Phase 1（优先完成）：内置标准库（`lib/` / `cap:*`）三层内置核心**：
   - **WebRTC 与实时流媒体协议层**（`cap:net` / `cap:media`）：RTP/RTCP/SRTP/SDP/ICE/STUN/TURN/SCTP/WHEP、HLS/DASH 播放列表与分片调度、fMP4/WebM/Ogg/WAV 容器读写；
   - **轻量实时语音与音频 DSP 层**（`cap:media`）：PCM、ITU-T G.711（PCMU/PCMA）、自适应 Jitter Buffer & PLC、Radix-2 FFT/STFT、RBJ Biquad/SOS 滤波器、加窗 Sinc 重采样、ITU-R BS.1770 响度、VAD 与 ASR Mel 声学特征前端；
   - **纯 CP 基础图像处理与文档层**（`cap:media` / `cap:doc`）：RGBA/YUV420/NV12 色彩互转、双线性/Bicubic/Lanczos 缩放、高斯/Sobel 卷积、无损 BMP/PPM/PNG 基础读写，以及 DOCX/PDF/XLSX 读写强化；
   - **高频通用计算与 AI/Agent 核心原语**（`cap:vector` / `cap:math` / `cap:sys` / `cap:mcp` / `cap:a2a` / `cap:agentmem` / `cap:attention`）。
3. **Phase 2（内置库完备后推进）：外部官方可安装 `cap` 生态包（`cap install` 按需安装）**：
   - 凡涉及百万行级 C/C++ 代码、硬件加速栈（NVENC/VAAPI/VideoToolbox）或专利编解码的知名重型库，**绝不塞进内置标准库**，而是作为官方外部包通过 `cap` 预编译二进制矩阵（`.so`/`.dylib`/`.dll` + 全局缓存软链）按需安装：
     - 音频/视频编解码：`@cap/opus`（libopus）、`@cap/av`（FFmpeg 封装）、`@cap/codecs`（x264/x265/dav1d/SVT-AV1）；
     - 图像与计算机视觉：`@cap/vips`（libvips）、`@cap/opencv`（OpenCV）、`@cap/magick`（ImageMagick）；
     - 推理运行时：`@cap/onnx`（ONNX Runtime）、`@cap/llama`（llama.cpp）。

### 3. 热路径强制 SIMD 加速与确定性 Fuzz 模糊测试门禁铁律 (CRITICAL)

为真正发挥 CP 无 GC + 原生硬件加速的性能优势，并确保未经大规模生产流量洗礼的标准库具备零崩溃健壮性，所有新增核心引擎与存量深化模块必须严格执行以下双门禁：

1. **热路径强制评估并接入 CP 原生 SIMD 加速**：
   - **数值与多媒体计算核**（矩阵 GEMM/GEMV、向量检索、卷积/FIR、Sinc 重采样、DCT/FFT、图像缩放/高斯模糊/PSNR、时间序列自相关 ACF、声学 Mel/MFCC）：必须优先使用 CP 原生 SIMD 算子（`@dot` / `@fma` / `@l2sq` / `@popCount`），并附带与朴素标量参考实现的精度对拍断言（通常 `< 1e-4`）；
   - **字节流、文档与协议扫描核**（CSV/PDF/OOXML/JSON/源码预扫描、Annex-B 起始码、EBSP 脱壳、分词大小写折叠）：必须优先调用 `cap:simd`（`Simd.indexOfByte` / `Simd.indexOfAny2` / `Simd.indexOfAny4` / `skipWhitespace` / `firstNonAscii` / `toLowerAscii` / `countByte`）替代逐字节标量循环，最大化吞吐。
2. **确定性 Fuzz 模糊测试与外部真值交叉验真门禁**：
   - 凡涉及解析外部不可信输入（文件容器、压缩流、网络报文、查询表达式、二进制快照）的模块，必须配备**确定性 PRNG（如 xorshift64）畸形输入 Fuzz 测试**（覆盖随机字节、截断、超大宽高/乘法溢出、`i32::MIN` 边界、深层嵌套递归、单比特校验篡改），强制要求 **0 panic、0 越界、0 整数溢出、0 死循环、0 内存泄漏**；
   - 编解码器与标准协议模块必须优先与真实外部工业工具（`libjpeg-turbo` / `libwebp` / `zstd` / `node zlib` / `ffmpeg` / RFC 官方测试向量）做交叉验真，绝不“自写自测闭门造车”。

### 4. MIT/Apache-2.0 Rust 标杆仓 `_ref/` 对照迁移与测试集继承铁律 (CRITICAL)

为确保 CP 内置核心库具备工业级稳定性、边缘场景完备度与商用合规性，新增与深化重型纯逻辑核心库优先采用“巨人肩膀”策略：

1. **严格许可证白名单（商用合规底线）**：
   - 仅允许对照迁移 **MIT / Apache-2.0 / BSD-2-Clause / BSD-3-Clause / Zlib / ISC** 宽松许可的 Rust 标杆开源库；**严禁**引入任何 GPL / AGPL / LGPL 传染性代码；
   - 迁移模块顶部必须保留上游来源与许可证溯源注释，并统一登记至项目根目录 `THIRD_PARTY_NOTICES.md`。
2. **`_ref/<crate>/` 参考仓隔离与测试集继承**：
   - 沿用 `_ref/swc/` 隔离模式，将目标 Rust 标杆仓浅克隆至 `_ref/<crate>/`（由 `.gitignore` 忽略，不提交上游源码）；
   - **代码 + 实战测试集同步迁移**：不仅对照 Rust 标杆仓补齐边界逻辑、状态机与容错分支，更必须将其 `tests/` 中的权威测试向量、真实野样本与历史回归用例一并迁移至 `cap/test/`，再叠加 CP 原生 `@dot` / `@fma` / `@l2sq` / `cap:simd` 硬件向量加速与零堆外部切片改造。
3. **存量自研核心库分批对标加固**：
   - 对已自研的重点领域核心库（WebRTC/流媒体、文档/表格、图像/压缩、全文检索/向量、数值线性代数/空间索引），按优先级拉取对应 MIT/Apache-2.0 Rust 标杆仓逐项对标合并与测试集补齐，消除边缘缺陷。
4. **重量级 C/C++ 工业库统一 Phase 2 外部包路线**：
   - 凡 FFmpeg、libopus、libvips、OpenCV、ImageMagick、ONNX Runtime、llama.cpp 等百万行级 C/C++ 重量级库，统一采用 `@c` FFI 轻量封装 + `cap add` 安装 + 预编译跨平台二进制矩阵（`.so`/`.dylib`/`.dll` + 全局缓存软链），绝不塞入内置 `lib/`。

### 5. 高吞吐与极致省 Token 自我优化铁律（实测固化，2026-11-24）

1. **子智能体极简回执协议（实测单轮省 65%–70% 跨上下文 Token）**：
   - 主控派发任务时默认附带 `<= 12` 行极简回执要求（仅列改动文件/行数、核心新增符号、4 门禁结果、测试通过项与 Fuzz 规模），严禁回传大段源码或长测试日志；主控对用户汇报保持 `3–6` 行极简进度摘要。
2. **子智能体 8 轮强制上下文轮换**：
   - 单路并行子智能体连续完成 ~8 轮后主动 `kill` 并启动全新轻量实例，消除长对话历史重传导致的指数级 Token 膨胀（实测可稳定保持单轮 4–6 分钟高吞吐）。
3. **主控“元数据更新 + 下轮派发 + 查队列”同回合并行批处理**：
   - 验收通过后，在同一回合内并行执行 `cp_lib_ref.md` / `THIRD_PARTY_NOTICES.md` 更新、下轮子智能体派发与下游工单队列检查，紧接着单条命令完成 `git add && git commit`，将主控每轮往返压缩至 2 回合以内；修改已有表格行前先精准 `rg -n` 确认原文，杜绝盲猜失败浪费整轮重传。
4. **高负载下 `cpc` 热修构建防超时策略**：
   - 若系统处于高负载（如下游 Bun 链接期间），先直跑 `cargo build --release` 完成增量编译（可见进度且无 120s/300s 静默强杀），再调用 `bash scripts/sync_cpc.sh release` 3 秒完成原子部署。
5. **静默编译输出节流（实测节省 98%+ 编译日志 Token，2026-11-24 Iteration 2）**：
   - 调用 `cargo check` / `cargo build` 时必须加 `RUSTFLAGS="-Awarnings"` 与 `-q`（实测仅 `-q` 仍输出 21,567B warning，加 `RUSTFLAGS="-Awarnings"` 后压至 418B，降幅 98.1%），仅保留真实报错与完成状态。
6. **多套件回归 4 路并行 + 独立 `--cache-dir` 隔离（实测 4x 提速、降 90% 回归日志 Token）**：
   - 批量跑多份 `cap/test/*.cp` 时统一使用 4 路并发 + 独立 `--cache-dir=.cap/ws_<tag>/<suite>` 避免缓存锁竞争与串台，PASS 项仅输出汇总计数、仅对 FAIL 项展开错误上下文。
7. **`cap` 工具链原子构建脚本与报错降噪（实测降幅 79.4% 报错日志 Token，2026-11-24 Iteration 3）**：
   - 构建部署 `cap` 统一调用 `bash scripts/sync_cap.sh [debug|release|fmt]`（一键完成可选 `zig fmt` + `zig build` + 原子部署至 `/root/.cap/bin/cap`，成功仅输出 1 行 52B；失败自动折叠冗长的 `failed command:` 完整参数行与重复 `Build Summary` 树，实测将典型报错从 1,346B 压至 277B，降幅 79.4%），禁止再手写长串 `cd ... && zig build && cp ... && mv ...`。
8. **大批量文件 Git 提交静默输出节流（实测降幅 99.4% 提交日志 Token，2026-11-25 Iteration 4）**：
   - 凡单次提交涉及 > 10 个新增/修改文件（如引入 C 生态包或批量重构），统一执行 `git commit -q -m "<msg>" && git show --stat --format="%h %s" HEAD | tail -n 3`，避免打印长达 13KB–26KB 的 `create mode 100644 ...` 文件刷屏（26,106B → ~120B，降幅 99.4%）。
9. **统一 `RUSTFLAGS="-Awarnings"` 消除 `sync_cpc.sh` 指纹失效重编（实测将热修部署从 >120s 超时压至 ~3s，提速 >40x，2026-11-25 Iteration 5）**：
   - `scripts/sync_cpc.sh` 已统一注入 `RUSTFLAGS="${RUSTFLAGS:--Awarnings}"`，与 Rule 5 保持完全一致的 Cargo 编译指纹，彻底消除 `cargo check`/`cargo build` 与 `sync_cpc.sh` 交替执行时触发全量依赖重编与 120s 超时重试（同时节省 2 轮重试上下文 Token）。
10. **词法器 `Lexer Error` 限流与批量自检静默（实测将 `cap from` 批量解析日志从 219 KB 压至 ~260 B，降幅 99.9%，2026-11-25 Iteration 6）**：
    - `cpc/src/lexer.rs` 对单文件 `Lexer Error` stderr 输出实施 5 条上限封顶并支持 `QUIET_LEXER` 原子静默；`cpc/src/migrate/mod.rs` 批量 `check_cp_parse` 自动开启静默模式，彻底杜绝大批量解析时百 KB 级无用刷屏污染上下文。
11. **`git push -q` 静默推送 + 实时真实榜单驱动 + 单行 Python 零转义铁律（2026-11-27 3 小时审计固化 Iteration 7）**：
    - **`git push -q` 降噪 99.9%**：所有推送统一使用 `git push -q origin main && echo "PUSH_OK"`，将 ~11KB 进度条刷屏压缩为 7 字节；单测验收统一加 `| tail -n 8` 过滤横幅；
    - **真实下载量实时榜单驱动**：使用 `scripts/fetch_real_top700.py` 拉取 `crates.io/api/v1/crates?sort=downloads` 与 `wooorm/npm-high-impact` + `api.npmjs.org` 实时榜单落盘 `temp/real_top700_*.json`，所有派发严格按差集真实下载量降序执行，杜绝凭记忆估算下载量或吸收低下载长尾包浪费算力；
    - **单行 `python3 -c '...'` 零反斜杠转义铁律**：禁止在单行 Python f-string 内写 `\"` 转义（Python 3.12 必报 `SyntaxError` 浪费整轮重试），统一改用 `"%s" % (d["k"],)` 格式化；
    - **CP 1-Pass Codegen 新增 3 条一遍过避坑**：① 结构体方法避免命名为 `.toString(...)`（会被 `cpc` sema 固定推断返回 `string`，写入缓冲返回长度统一命名 `.writeTo(out): usize`）；② 科学计数法字面量必须带小数点（写 `1.0e12` 而非 `1e12`）；③ 浮点无穷/NaN 严禁写编译期 `1.0 / 0.0`，统一使用 `std.math.inf(f64)` / `std.math.nan(f64)`。
12. **串行 `cap test` 防 Zig 缓存锁争用 + L0 基座零冲突命名 + `cap brief` 90% 省 Token（2026-11-27 3 小时审计固化 Iteration 8）**：
    - **禁止主智能体并发启动多个后台 `cap test`**：实测并发运行多路 `zig build-exe` 争用 `.cap/zig-cache` 锁会使单测从 **650ms 劣化至 160,000ms（慢 240 倍）**；主智能体统一采用单命令串行链式 `cap test a.cp | tail -n 8 && cap test b.cp | tail -n 8` 保持 650ms 级极速；
    - **L0 标准库跨通道导出命名零冲突铁律**：新增/修改 `cap:*` 内置通道（如 `cap:ascii`、`cap:bin`、`cap:fmt`、`cap:utf8`）严禁导出同名顶层符号（如 `cap:ascii.findByte` vs `cap:bin.findByteInBytes`），防止多通道混用时因模块展平触发 Zig `duplicate struct member name`；
    - **生态包文档极简与 `cap brief <pkg>` 查库铁律**：`cp_agent_lib_ref.md` 采用紧凑逗号列表替代逐项反引号，体积压至 **38.3KB**（-90.7%）；全生态 904 包均已配备仅含公开 API 的 `README_AGENT.md` 与 `src/index.d.cp`，AI 查包优先运行 `cap brief <pkg>`，杜绝全量读源码浪费 Token。

---

## 六、 CP 内置库（`lib/`）与 `@cap` 生态吸收指南（病毒式生态自我繁衍规范，2026-11-26）

为持续、安全、高质量地吸收 **npm（Node/Bun 生态）** 与 **crates.io（Rust Cargo 生态）** 的高频优质资产，避免生态碎片化爆炸与版权风险，所有智能体与 `cap from` 工具链必须严格遵守以下五项铁律：

### 1. 双层架构分层准则（杜绝重复与生态爆炸）

| 层级               | 目录与导入方式                                          | 准入标准                                                                                                                                                                        | 典型示例                                                                                                                                                                                                         |
| :----------------- | :------------------------------------------------------ | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **内置核心标准库** | `lib/<mod>/` (`import ... from "cap:<mod>"`)            | **零 C 依赖、基础通用、被引用极广的底座能力**（编解码、哈希/校验、时间/单位、MIME/HTTP 基础头、通用协议原语）。凡发现被高频依赖的通用集成包，应吸收沉淀入 `lib/` 丰富 CP 底座。 | `cap:json`, `cap:cbor`, `cap:codec`, `cap:crypto`, `cap:hash` (`crc32c`), `cap:time` (`human`), `cap:bytes`, `cap:mime`, `cap:etag`, `cap:sri`, `cap:slugify`, `cap:logfmt`, `cap:rate`, `cap:ulid`, `cap:jsonc` |
| **可选安装包**     | `packages/@cap/<pkg>/` (`import ... from "@cap/<pkg>"`) | **① 原生 C/C++ 绑定库**（`@c` FFI + 预编译矩阵）；**② 大型独立领域引擎/框架级纯 CP 包**（独立数据结构、算法引擎、复杂解析器/渲染器/中间件），不适合塞入核心 stdlib，按需安装。  | 原生绑定：`@cap/duckdb`, `@cap/llama`, `@cap/opencv`, `@cap/zstd`；纯 CP 引擎：`@cap/lru`, `@cap/qs`, `@cap/retry`, `@cap/diff`, `@cap/template`                                                                 |

- **去重与融合原则（防生态爆炸）**：
  - 吸收前**必须先检索** `packages/@cap/registry.json` 与 `lib/`、`packages/@cap/`、`packages/@web/`；
  - 若 CP 生态**已有相同/高度重叠功能的库**：**严禁再造重复独立包**！应将新包的差异化亮点与兼容 API 融合进已有库（保持 100% 向后兼容），并在 `registry.json` 的 `aliases` 中登记该上游包名，同时提示用户直接使用已有 CP 库，降低安全审计与长期维护成本。

### 2. 质量与性能铁律（“做深不做薄，做全不做残”）

1. **功能完备**：对标上游最新稳定版核心 API 与 RFC/行业标准测试向量（如 RFC 3720、RFC 4648、RFC 6265、RFC 8949、RFC 9110、W3C SRI §3.3.3 等），绝不做玩具级半成品。
2. **CP 专有性能优化（超越原包性能与内存安全）**：
   - 优先**零堆分配**（栈切片 + 固定池）与 **`= undefined` 零清零初始化**（消除大栈池启动清零开销）；
   - 合理使用 **Arena 批量分配**、**侵入式 O(1) 链表/哈希索引**、**纯整数/饱和算术（`+|`/`+%`）防溢出** 与 **SIMD（`@Vector`/`cap:simd`）向量加速**；
   - 严格遵循 CP 所有权借用安全与 4 门禁（`0 any`、`0 ?T`、`0 dec`、`0 unsafe`，边界/畸形报文零 panic）。
3. **四件套交付标准**：每个新吸收的 `@cap/<pkg>` 必须包含：`cap.json`、`src/index.cp`、`src/index.d.cp`（`cpc emit-types` 生成）、中文带完整可运行示例的 `README.md`，以及 `cap/test/testCap<Name>.cp` 深度回归测试；内置 `lib/<mod>` 必须同步更新 `doc/lib/<mod>.md`（带使用示例）与 `cp_lib_ref.md`。

### 3. 版权与开源协议合规铁律

1. **优先 Clean-Room 自主实现**：基于公开 RFC、W3C 规范、公开算法论文与公开 API 契约，以纯 CP 从零编写干净实现，统一声明 **`MIT`** 许可，并在 `README.md` 与 `THIRD_PARTY_NOTICES.md` 中清晰致谢所对标的生态规范。
2. **宽松协议白名单**：引用或参考上游源码时，仅限 **MIT / Apache-2.0 / BSD-2-Clause / BSD-3-Clause / ISC / Zlib / CC0 / Unlicense** 协议；**严格禁止**拷贝或衍生 **GPL / AGPL / LGPL / SSPL** 等传染性协议源码。
3. **溯源透明**：在 `packages/@cap/registry.json` 与 `cap.json` 中完整记录上游包名、仓库地址与协议类型。

### 4. 运行依赖独立化与全局索引（`packages/@cap/registry.json`）

1. **依赖隔离原则**：转换外部 npm / crates.io 包时，**仅递归处理运行依赖（`dependencies`）**，跳过开发依赖（`devDependencies`）；每个运行依赖**必须按其原始包名独立生成为独立 `@cap/<dep>` 包**（严禁将多个依赖粗暴合并进主包），并在主包 `cap.json` 的 `dep` 字段中声明引用。
2. **全局去重索引（`packages/@cap/registry.json`）**：
   - 集中登记所有已吸收/映射的 npm 与 crates.io 包，包含：`source_registry`（`npm` / `crates.io`）、`source_name`、`source_repo`（GitHub 地址）、`license`、`cp_target`（`cap:*` 或 `@cap/*`）、`kind`（`stdlib` / `package`）、`aliases`、`absorbed_at`；
   - 该索引文件托管于 GitHub 仓库（可直接通过 Raw URL 访问），`cap from -npm <pkg[@ver]>` 与 `cap from -crate <name[@ver]>` 转换前**必须先查询本地/远端索引**：已转换过的包直接复用不再重复转换；命中同功能别名则直接提示用户使用对应 CP 包。

### 5. `cap from -npm` / `cap from -crate` 生态自繁衍工作流

- **命令形态**：
  - `cap from -npm <pkg[@ver]> [--verify] [--out <dir>]`（查询 npm registry `https://registry.npmjs.org/<pkg>` + GitHub 源码）
  - `cap from -crate <name[@ver]> [--verify] [--out <dir>]`（查询 crates.io `https://crates.io/api/v1/crates/<name>` + GitHub 源码）
- **标准流水线**：
  1. **查索引去重**：查 `packages/@cap/registry.json`（本地 + 可选远端 GitHub 索引），已存在则直接返回对应 `cap:*` / `@cap/*` 并提示用户使用；
  2. **合规与元数据检查**：拉取 registry 元数据，校验开源协议白名单（拒绝 GPL/AGPL），解析运行依赖列表 `dependencies`（忽略 `devDependencies`）；
  3. **递归独立转化依赖**：对尚未在索引中的运行依赖，逐个独立转化为 `@cap/<dep>` 并回写索引；
  4. **生成与自愈校验**：按 CP 规范生成目标包骨架/转译代码、`cap.json`、`index.d.cp`、`README.md` 与测试文件，执行 `--verify` 编译校验闭环，并登记至 `packages/@cap/registry.json`。

## 库吸收补充

1. 拿到npm 和 crates平台包的真实下载量, 把npm 和 crate 前 700名的包及其依赖包全部吸收尽量.
2. 这些包的引用包, 要作为独立包, 一并导入, 比如一个包引用了3个其他包, 我们要把这3个包, 单独吸收到@cap,等于一共 4个包.
3. 之前已经吸收的, 如果没有这样做, 需重新分离为该模式, 作为独立包, 因为独立包同时会被其他包引用,避免代码重复.
4. 你自己思考判断, 做好从 npm 和 crate 吸收优良资产任务, 不要混乱, 不要重复, 确保cp 中生态完整, 用户无论从 ts 或 rust 迁移到 cp, 常用的包, cp 都有, 5.
5. 确保吸收后功能完整没有残缺遗漏, 确保包的质量, "做多不做薄, 性能优化".
6. 你是库专家, 充分发挥你的专业能力, 做好这件至关重要的事情, 让前期你辛苦完成的cp, 发扬光大!
7. 确保开启并三个子智能体,与主智能体一起工作, 主智能体不可空闲等待,也不可陷入长时间任务. 子智能体收回后立刻新发, 确保三个子智能体在线.
8. 每波吸收后, 更新文档, 及时git提交并push, 固化成果， 然后继续下一波, 不要停, 完成两个平台排名各前700包及其依赖包.
9. **子智能体轻量定时轮换规则（防上下文膨胀与 Token 激增）**：
   - 每个子智能体在连续完成 **6~8 个包**（或运行上下文显著增长）后，主智能体必须在交付当前包后立即调用 `manage_subagents(Action="kill")` 回收旧子智能体，并同步通过 `invoke_subagent` 派生全新的零历史子智能体顶替上岗；
   - 轮换期间始终保持 **3 路子智能体 + 1 路主智能体（共 4 路并行）** 满载运行，严禁长期让单一子智能体累积数百轮工具日志导致每轮重传海量 Token；
   - 若某子智能体长时间卡死无响应（如超过预期时间无进展），主智能体可主动检查其状态并果断 `kill` 重建新路，避免算力空转。
10. **每波闭环交付与 LIVE 发布铁律**：
    - 每波吸收完工后按序执行：① 更新 `packages/@cap/registry.json`（保持 npm / crates.io 1:1 均衡，补齐所有独立依赖映射）、`cp_lib_ref.md`、`CHANGELOG.md`、`DEVLOG.md`（日常严禁读写万行 `cp_ref.md`）；② 精确 `git add` + `git commit` + `git push origin main` 固化成果（严禁提交或泄露任何 API Token/凭据）；③ 后台异步触发 `https://registry.capdux.org` LIVE 发布并持续推进下一波，永不中断。
11. **首轮一遍过 CP 编码清单（每 3 小时审计固化 — 大幅降低试错 Token 消耗）**：
    - 严禁使用 `let mut`（CP `let` 默认可变）、`var`、`self.`、`this.`、`let _ =`（改用 `* = expr;` 丢弃返回值）、Zig 风格 `if (x) |v|`（改用 `if (v := x)`）、内联 `if (...) { a } else { b }` 表达式（先声明 `let n = a; if (...) { n = b; }`）以及 CP/Zig 保留标识符（`dec`、`from`、`align`）；
    - 结构体无 receiver 工厂方法一律声明 `pub static fn`，只读实例方法省略 `_`，变更方法声明 `*_`；严禁将 `.startsWith`/`.endsWith` 作为结构体方法名（会被 `cpc` 拦截为 `std.mem.startsWith`，改用 `hasPrefix`/`hasSuffix`）；结构体方法名/字段名不得与导入顶层函数重名；
    - 链式调用 `Type.staticFn(...).method(...)` 易导致局部类型推断退化，先绑定 `let x = Type.staticFn(...);` 再调用实例方法；返回固定数组 `[N]T` 先绑定局部类型变量再 `return`；不可变接收者切分 `[N]u8` 字段前先拷贝到本地 `let local: [N]u8 = _.field;`；避免 `*usize` 出参指针赋值（改用小结果结构体返回）；
    - 高位 `u64` 字面量（`>= 0x8000_0000_0000_0000`）用 `((hi as u64) << 32) | (lo as u64)` 构造，非负有符号除法先转 `u64`，无符号防下溢严禁 `0 - x`（改用 XOR 掩码）；
    - 单测统一使用 `fn main() { test("...", () => { expect_eq(...); }); }`，私有辅助函数一律加 3~4 字符包前缀防模块展平冲突。
    - **Token 极简工作流铁律**：① 批量合并独立 `write_file`/`edit_file`/`run_command` 调用，单轮完成 4 件套落盘 + 1 次命令完成 `cpc emit-types && cap test`；② 派发新任务前先用单条 shell `for p in ...; do test -d packages/@cap/$p ...` 批量验空防重复；③ 严禁在日常任务中读取万行 `cp_ref.md`；④ 定期跑 `python3 scripts/sync_session_audit.py --check` 保证 `SESSION.md` 零遗漏。
12. **生态溯源、检索对齐与防重复铁律（用户 2026-11-27 固化）**：
    - **表格化汇报**：阶段汇报一律使用结构化 Markdown 表格，清晰列出包名、原平台与原库名、分类决策（`lib/` 内部库 vs `@cap/*` 安装包 vs 合并）、独立依赖复用关系与单测结果。
    - **`cap.json` 必须记录参考来源**：每个吸收包必须在 `cap.json` 中包含标准 `"source": { "registry": "npm|crates.io", "name": "<orig>", "repo": "<url>", "license": "<spdx>" }` 字段。
    - **`capdux.org` 包介绍与 `README.md` 必须注明原库来源**：`README.md` 顶部与 `capdux.org` 详情页必须显式展示参考/吸收来源（平台、原库名、原仓库链接），特别是已改名的包。
    - **注册检索必须可按原库名检索并展示原库名**：`capdux.org` 的 `/v1/search` 与首页搜索框必须关联 `upstream_mappings` 表，支持直接搜索原库名/别名，并在检索结果卡片与 API 返回中标明 `source_registry` + `source_name`，方便人类与 AI 精准替换依赖项。
    - **吸收与依赖分离前的强制生态去重决策矩阵（严禁重复堆积）**：
      - 无论是目标包还是分离出来的独立依赖包，编码前**必须先检索 `lib/` 与 `packages/@cap/` 及 `registry.json`**；
      - ① **高频底层通用能力**（全生态大量引用）→ 优先纳入已有分类的内部标准库 `lib/<cat>/`（无需单独安装），在 `registry.json` 中指向 `cap:<cat>`；
      - ② **CP 生态已有相同/高度类似包** → **严禁另起 `-crate`/`-core`/`-http` 重复造轮子！** 优先直接复用现有包，或将缺失的高价值特性合并增强到现有包中；
      - ③ **CP 生态尚无对应能力且属独立生态包** → 新增 `@cap/<name>`，并在内部优先 `import` 复用 CP 生态已有的 `lib/*` 或 `@cap/*` 同功能库，避免选择困难。


### 6.9 第 9 轮 3 小时效率与 Token 审计固化铁律（2026-11-27 14:30）

1. **管道测试必须开启 `set -eo pipefail`**：严禁将 `cap/bin/cap test <file> | tail -n 5` 直接拼接执行而不设 `pipefail`；否则 `tail` 返回 0 会掩盖测试失败退出码，导致误提交后再返工 1~2 轮。
2. **全仓体检先定位编译器根因，再决定改源码**：面对大批量（>10 处）相似静态报错（如本轮 904 包 `cpc check` 发现 46 例同类报错），严禁逐包打绕过补丁；先用 10 秒 Python 脚本归类错误码，定位为 `cpc/src/sema/` 6 类假阳性后在 `cpc_dev/` 集中修复 5 个文件，一次性实现 **904/904 (100%)** 生态包与 **2,626/2,626 (100%)** 纯 CP 标准库全绿，节省 ~15 万 Token。
3. **16-lane SIMD / `comptime` LUT / L0 标准库一遍过避坑**：
   - `@Vector(16, u8)` 不支持运行时动态下标，归约前必须先 `const a: [16]u8 = acc;` 转数组；
   - `comptime` 256-entry 建表函数开头须加 `@setEvalBranchQuota(20000);`；
   - `cap:fmt.writeStr(s, out, pos)` 参数顺序 `s` 在首位；`cap:bin.readU32LE/readU64LE` 返回 `?u32`/`?u64`；
   - `cap brief <pkg|cap:stdlib>` 已统一覆盖 904 生态包 + 208 内置标准库通道，查库直接调用 `cap brief` 替代整文件读取。
4. **批量代码改写工具必须限定语法上下文**：`cap fix` 重写旧 `@cap/<pkg>` 导入时必须限定匹配 `from "@cap/` 而非裸 `"@cap/`，彻底杜绝误伤测试字符串字面量与返工。

### 6.10 第 10 轮 3 小时效率与 Token 审计固化铁律（2026-11-27 15:20）

1. **内置标准库多文件深测优先使用 `cap test -m`（模块化隔离）**：`lib/<mod>/index.cp` 往往聚合 10~40 个子文件，默认单文件展平模式（flatten）会触发各子文件私有 helper（如 `isOws`/`isTokenChar`）假碰撞；运行 `cap/test/test_*_production_deep.cp` 一律优先带 `-m` 参数，利用 `.cap/test-mod/` 模块级隔离与增量缓存（单测 <1s），彻底省去无意义的“排查假碰撞”试错轮次。
2. **并行子智能体强制按路径字母分片（Zero-Conflict Sharding）**：生态去重 / 批量重构波次严格按 `packages/[a-m]*` 与 `packages/[n-z]*` 分片派发，实现多路并发 0 文件冲突、0 回滚重做。
3. **1 秒静态扫描先行，拒绝盲跑全量测试**：排查 `lib/*/index.cp` 真正的跨子文件导出冲突（如重复 `export { sym }`）时，先用 1 秒 Python 正则脚本定位全部 6 处真实导出冲突再精准批量修复，而非盲跑 1,402 个深测逐个看日志，节省 >95% 探测时间与 Token。
4. **结构化无 receiver 工厂方法必须显式标 `static`**：在 `struct` 中定义不消费 `self` 的工厂方法（除 `init`/`new` 等特例名外，如 `fromState`）须写作 `pub static fn`，否则 Zig 后端会生成未使用的 `self` 形参导致 `BuildFailed`。

### 6.11 第 11 轮 3 小时效率与 Token 审计固化铁律（2026-11-27 18:20）

1. **JSON 索引/配置脚本首轮先打印 Schema，禁止盲猜字段名**：编写统计或校验脚本读取 `packages/registry.json`（注意位于 `packages/` 下且 `entries` 为 `list`，路径字段为 `types`/`agent_doc`/`readme`/`readme_zh` 而非 `path`）等结构化文件前，若记不清字段结构，必须在首条命令先输出顶层 key 与首条样例对象，彻底杜绝因盲猜路径/类型白耗 2~3 轮工具调用。
2. **注册表/元数据校验必须穿透到真实磁盘文件 (`os.path.isfile`)**：仅判断 JSON key 非空会漏掉死链与已迁走的旧 `@cap/*` 目录别名；全量体检脚本必须同时校验磁盘文件真实存在与目录归属，单次扫描即可 3 分钟清零历史尾项。
3. **子智能体文档精修批处理“一读一检”零返工模板**：每批 12 包（36 份 EN/ZH/AGENT 文档）在派发 Prompt 中强制要求「首轮单条命令批量读取全部 12 包 `src/index.d.cp` + `cap.json`，完工前单条脚本校验 36 文件存在性、0 `@cap/` 残留、三栏导航完整、`README_AGENT.md` 严格 40~80 行」，连续 3 批（Batch 8~10，108 份文档）实现 100% 一次验收通过、零返工。
4. **升级 `cpc` 后必清 `.cap/test-mod` 缓存**：执行 `bash scripts/sync_cpc.sh release` 升级编译器后，跑 `cap test -m` 前先清理 `.cap/test-mod`，防止残留旧转译 `.zig` 导致假报错或掩盖真实回归。

### 6.12 第 12 轮 3 小时效率与 Token 审计固化铁律（2026-11-27 20:26）

1. **双路并行优先按物理顶层目录隔离（`lib/` vs `packages/`）**：性能优化或质量专项中，一路专攻 `lib/`、一路专攻 `packages/`，实现 100% 物理目录零冲突、0 回滚重做，连续 10+ 波次全部一次验收推送。
2. **中长尾规模化文档采用“头部人工精修 + 尾部 AST 签名脚本富化”双轨法**：Top 200 明星包人工级精修，其余 ~700 中长尾包用 `scripts/enrich_tail_docs.py` 从 `src/index.d.cp` 提取真实导出签名一次性富化（同时脚本强制保护已人工精修包），避免数百轮子智能体对话消耗海量 Token。
3. **沉淀毫秒级全仓门禁脚本替代人工零散排查**：日常体检与提交前直接运行 `python3 scripts/check_ecosystem_health.py`（300ms 覆盖 16 项元数据/文档/注册表门禁）与 `python3 scripts/test_cap_ai_toolchain.py`（41 断言覆盖 `cap fix`/`cap brief`/`cap check`），用 1 条命令替代 10+ 轮分散检查。
4. **服务重启后的工作区半成品实行“独立核验波”制度**：切号重启后若 `git status` 存在上一轮未测完的改动，绝不盲目合入或混入新提交，而是单独派发只读 `git diff` 安全审阅 + 串行 `cap test -m` 验证波，确认 100% 绿灯后再单独成 commit 推送。

### 6.13 第 13 轮 3 小时效率与 Token 审计固化铁律（2026-11-28 02:41）

1. **密码/哈希/位集类热路径优先宽通道向量化与 `comptime` 表**：对 `crc32fast`/`crc32c`/`crc64fast` 统一采用 `comptime [8][256]` Slice-by-8（`@setEvalBranchQuota(80000)`），对 `chacha20`/`twox-hash`/`siphasher`/`fixedbitset` 采用 `@Vector(4, u32)`/`@Vector(4, u64)`/`@Vector(2, u64)` 宽通道向量与 `u128` 硬件乘法，单次改写即可获得数倍至数十倍真实吞吐跃升（实测 `ctEqual` 44.7 GB/s、`hex` 校验 20.8 GB/s、`cobs` 3.3 GB/s、`base64ct` 1.6 GB/s）。
2. **429 配额切换重启后自动收尾半成品**：重启后在派发新波次 Prompt 首条固定加入 `git status --short <target_dir>/`，由对应目录的子智能体先审阅并收尾上轮遗留半成品，避免丢失有效改动或反复重置。
3. **里程碑节点必配 LLVM ReleaseFast 实测压测**：每完成一大批生态包或内置标准库 SIMD 升级后，单独派发只读基准子智能体用 `zig build-exe -OReleaseFast -fllvm` + `std.mem.doNotOptimizeAway` 实测真实吞吐并追加进 `bench/ECOSYSTEM_PERF_REPORT.md`，用量化证据闭环验收。





### 6.14 跨生态迁移、依赖分层与源码溯源规范（2026-11-28 固化）

1. **文件头溯源标注规范**：所有从上游项目吸收或重写的标准库（`lib/`）与生态包（`packages/`）`.cp` 源码文件顶部，必须统一保留 `// Source: Absorbed from <upstream_repo_or_path> | Synced: YYYY-MM-DD` 溯源注释，便于后续对比上游版本差异与功能完整性审计。
2. **包级 `MIGRATE.md` 与一键同步脚本规范**：每个从外部吸收或迁移的包目录（如 `packages/puppeteer/MIGRATE.md`、`packages/playwright/MIGRATE.md`、`lib/cdp/MIGRATE.md`）必须维护完整的 `MIGRATE.md`，详细记录上游仓库、版本/Commit、文件对照表、CP 架构优化（所有权借用、`SIMD`/`Arena`/`undefined`、原生 `cap:net`/`cap:web`/`cap:http` 替代）、功能边界及一键同步上游更新的命令（`python3 scripts/sync_upstream_pkg.py`）。
3. **开发依赖（`devDependencies`）分层处理策略**：
   - `cap from -npm` 仅递归转换运行时 `dependencies`，默认跳过 `devDependencies`；
   - **严禁吸收**纯 JS 构建/Lint/类型工具类开发依赖（如 `eslint`、`prettier`、`typescript`、`@types/*`、`wireit`、`hereby`）；
   - 测试/图像/差异比对等**高价值通用工具依赖**（如 `diff`、`pixelmatch`、`jpeg-js`、`sinon`），优先检查 `cap:*` 内置库与 `packages/registry.json` 覆盖情况，确有缺口时再通过 `cap from -npm <pkg>` 按需吸收为独立裸包。
3. **测试目录迁移统一参数 `--test`**：`cap from -ts/-rs` 默认仅迁移生产源码；需要一并迁移或评估测试集时，显式传入 `--test`（将扫描 `test/`、`tests/`、`__tests__/` 及 `*.test.*` / `*.spec.*`，自动把 `jest`/`@jest/globals`/`vitest`/`mocha`/`bun:test`/`node:test`/`assert` 映射至 `cap:test`，并自动联动 `cap fix` 修正导入）。
4. **吸收后强制执行「行数差异与功能边界核查」**：当吸收后的 CP 代码量显著少于上游源码时，必须在结单或 `stats.md` 中明确核对并列出：**① 底层共享底座去重压缩**、**② 按架构决策刻意裁剪的引擎/协议/UI**、**③ 核心 API 覆盖清单及尚简化的边缘长尾能力**，严防功能静默遗漏。

### 6.15 第 14 轮 3 小时效率与 Token 审计固化铁律（2026-11-28 14:18）

1. **万行级 `.d.ts` / 协议规范优先脚本化按域分桶生成（单文件 < 1,200 行）**：吸收 2.5 万行 Chromium `protocol.d.ts` 与 1 万行 WebKit `protocol.d.ts` 时，严禁人工/智能体逐行手抄；应编写可复用生成器（如 `scripts/gen_protocol_cp.py`）自动处理跨 Domain `import`、关键字转义、非数组循环自引用转为 `(*const T)? = null` 并按域分桶输出（单文件 < 1,200 行），单轮即可产出 3,160+ 强类型且 `cpc check` / `zig ast-check` 100% 通过，节省 >95% Token。
2. **值返回结构体严禁在构造期持久化栈内字段指针（防移动悬垂）**：当 `launch()` / `init()` 按值返回包含内嵌成员（如 `endpoint: CdpEndpoint`）的结构体时，禁止在返回前将局部 `&browser.endpoint` 持久化给外部回调上下文（返回值拷贝后原栈地址失效会触发 Segfault）；应改用堆分配或在使用入口刷新指针，且必须用真实进程 `cap run -m` + `DebugAllocator` 跑通端到端实测。
3. **跨库吸收强制使用「去注释有效代码行数 + 公开方法数」脚本审计防遗漏**：评估吸收完整度时，先用只读 Python 脚本剔除 JSDoc/空行并统计模块级有效代码行数与公开方法数，精准定位缺失高频 API（如 `emulate*`/`waitFor*`/`grantPermissions`）后再双路并行补齐，做到差异透明、功能不漏。


### 6.16 第 15 轮 3 小时效率与 Token 审计固化铁律（2026-11-28 17:19）

1. **跨平台 OS 分叉补丁采用「编译期默认判定 + 可注入平台枚举」双轨设计（单机全平台一次验证）**：在 Linux 单机环境迁移 macOS / Linux (GTK+WPE) / Windows 平台兼容分支（如 `packages/playwright/src/webkit.cp`）时，统一提供基于 `builtin.os.tag` 的零开销编译期默认判定（`HostPlatform.current()`），同时允许选项结构体/辅助函数显式传入平台枚举；单机 1 轮 `cap test -m` 即可 100% 覆盖三平台全部分支与零泄漏校验，避免跨平台盲区与返工。
2. **CLI 行为与远端发布状态必须「源码 + 实测」双证核查，严禁凭记忆推断**：核查包安装或发布状态时，必须同时检查源码配置、`DEVLOG.md`/发布脚本与真实 `cap add`/`curl` 实测（例如确认官方实际注册表为 `https://registry.capdux.org` 而非旧残留 `registry.capdux.dev` 或外部 `cap.org`），发现本地解析缺口（如 `cap add` 未回退 `<cap_root>/packages/`）当场修复并实测闭环。
3. **主/子智能体严格按目录与 `cap test` 互斥分工 + 精确 `git add` 提交**：子智能体独占运行 `cap test -m` 期间，主智能体仅并行处理独立目录源码修改、`scripts/sync_cap.sh` 或只读核查，待子智能体回收后再串行跑全量门禁；提交前始终精确 `git add <files>`，彻底隔离工作区预存无关改动，实现 0 锁冲突、0 误提交。


### 6.17 第 16 轮 3 小时效率与 Token 审计固化铁律（2026-11-28 20:19）

1. **零顶层 `@c` 高频符号污染 + 精确子路径导入铁律**：标准库底层 POSIX 调用统一使用 Zig `std.c.*`（含 `std.c.SIG.KILL`、`std.c.nanosleep`），严禁将 `socket`/`connect`/`send`/`recv`/`close`/`kill` 等高频名暴露到顶层 `@c` 块导致 `--flatten` 撞名；引用大型聚合门面（`cap:http`、`cap:web`）时优先使用精确子路径（`cap:http/method`、`cap:http/client`、`cap:web/app`、`cap:web/server`、`cap:web/wsServer`）并保持 `cap run`/`cap build` 默认 `--modular`。
2. **真实 Chromium CDP 协议稳定性三铁律**：① 所有拼入 CDP JSON 的 URL、JS 表达式、选择器与注入脚本必须经零堆分配 `cdpWriteJsonEscaped` 转义；② `Frame` 必须缓存 `DOM.getDocument` 嵌套 `root.nodeId`（仅在导航重置或查询报错时刷新），严禁每次 `querySelector` 重复 `DOM.getDocument` 使旧 `ElementHandle.nodeId` 失效；③ `Runtime.callFunctionOn` 同时传 `objectId` 与 `arguments:[{"objectId":...}]` 兼容 `el => ...` 与 `this` 写法，`Page.captureScreenshot` 遇首帧未合成 `ProtocolError` 自动等两帧 `requestAnimationFrame` 重试，`evaluateOnNewDocument` 先 `Page.enable` 再注入。
3. **Cloudflare Worker D1 批处理与临时发布凭据零落盘闭环**：对超过 100 条的 D1 同步（如 1,265 条 `registry.json`）一律改用 `env.DB.batch()` 分块（100 条/批）规避 1,000 次 subrequest 上限；线上发布使用 `trap` 退出自动从 D1 撤销的一次性临时 token，严禁任何 API Token 写入文件或 Git 历史。


### 6.18 第 17 轮 3 小时效率与 Token 审计固化铁律（2026-12-01 12:59）

1. **共享资产下沉必须「入库 + 反向删重 + 文档 + 深测」同波原子闭环**：从 `packages/*` 向 `lib/*` 沉淀共用能力（如 `cap:bidi`、`cap:web/{devices,keyboard,selector}`、`cap:http/har`、`cap:cdp/aria`、`cap:test` 覆盖率、`cap:time/fakeClock`、`cap:obs/chromeTrace`）时，必须在同一波次完成原包重复代码删除与薄转发/引用替换、文件头 `// Source:` 溯源注释以及 `doc/lib/*.md` 中文示例，杜绝“已入 `lib/` 但原包仍留双份拷贝”的半闭环。
2. **真机 Chromium 交互防挂死与大载荷三铁律**：① `Page.setContent` / `Page.evaluate` / `sendCdp` 严禁仅用 2KB/4KB 固定栈缓冲，必须小载荷走栈快路径、大载荷动态堆分配并全量 JSON 转义；② 检测 CSP 拦截（`addScriptTag`/`addStyleTag`）必须用 `Promise` + `setTimeout(..., 0)` 异步捕获 `securitypolicyviolation`（同步检查会漏报）；③ 真实页面会话默认注册 `Page.javascriptDialogOpening` 自动 `dismiss` 兜底，防止未监听的 `alert`/`confirm`/`prompt` 阻塞测试进程。
3. **终端清理严禁 `pkill -f` 误杀自进程 & 批量工单分路先行结单**：清理残留浏览器锁文件时直接删除 `SingletonLock`/`SingletonCookie`/`SingletonSocket`（严禁 `pkill -f "<关键字>"` 误杀含同关键字的当前 bash 命令）；多条下游工单按物理目录（`cpc/src/` vs `packages/playwright/src/locator.cp` vs `page.cp`）三路并行，每路验证全绿后立刻先行 `resolve` 解除下游阻塞，无需等慢路全完再统一结单。


### 6.19 第 18 轮 3 小时效率与 Token 审计固化铁律（2026-12-01 15:36）

1. **`cap test` 回调体（CPS Lambda）防踩坑三铁律**：`test("...", () => { ... })` 回调默认编译为 CPS 状态机，编写单测时必须遵守：① 严禁在 `defer { ... }` 内调用 `expect_eq(...)`（`expect_eq` 会展开 `return error.TestFailed`，Zig 禁止 `defer` 内 `return`），`DebugAllocator` 校验改用内层块或直接末尾 `expect_eq(gpa.deinit() == .ok, true)`；② 避免使用保留名 `arena` 作为回调内局部变量（与 CPS Context 内置 `arena` 字段撞名，改用 `test_arena`）；③ 回调内对 `std.heap.ArenaAllocator`、`std.mem.Allocator` 或跨模块返回值显式加类型标注，避免 CPS 字段退化为 `*anyopaque` 导致多次重编。
2. **标准库命名极简归位优先（先查目录再建新文件）**：向 `lib/<mod>/` 下沉共用资产前，先 `ls lib/<mod>/` 审视既有简洁命名（如 `lib/http/multipart.cp`、`lib/http/match.cp`），优先将互补编解码能力合入已有简洁模块（如 `MultipartFormData` 并入 `cap:http/multipart`），新文件用单词极简命名（如 `cap:http/match` 而非 `urlMatcher`），同时在根门面 `cap:<mod>` 统一导出，一次命名到位零返工。
3. **跨语言迁移（JS/MJS/CJS → CP）坚持「五级漏斗 + 显式目标语法糖」最小侵入原则**：面向无类型源语言（`cap from -js` 及 TS 混合 JS 依赖）时，按 `L0(.d.ts) → L1(JSDoc) → L2(双向+TS↔JS跨文件调用点推断) → L3(泛型提升) → L4(cap:js/value JsVal)` 递进恢复类型；`cpc` 语义/codegen 仅对显式标注 `JsVal` 的目标开启字面量隐式装箱与 `v["k"]`/`v[i]`/`v[dyn_key]` 索引糖，保持非 `JsVal` 强类型代码 0 侵入；部署 `cap` 二进制时直接拷贝 `cap/zig-out/cap` 到 `/root/.cap/bin/cap`（免误找 `zig-out/bin/cap`）。


### 6.20 第 19 轮 3 小时效率与 Token 审计固化（2026-12-01 17:59）
1. **跨包多工单主从零冲突并行分治**：收到同时覆盖 `packages/playwright` 与 `packages/puppeteer` 的 4 条下游工单时，主智能体处理 Puppeteer（3 条）+ 派发单个 `self` 子智能体处理 Playwright（1 条），零文件重叠、零锁争用，10 分钟内同步完成全量修复与双包实机 Chromium 验证（42/42 回归全绿），端到端耗时降低 ~50%。
2. **`edit_file` 同名方法防重替铁律**：在含多个同签名方法的文件（如 `handles.cp` 中 `JSHandle` 与 `ElementHandle` 均有 `dispose()`，`puppeteer.cp` 中 `launch` 与 `connect` 均有 `attachNativeTransport()`）编辑时，Target 必须包含前一行独有上下文，避免触发多处替换与回退重试。
3. **Zig 0.17 文件 I/O 统一走 `cap:fs`**：`packages/*` 与测试脚本读写文件统一使用 `import { readFileSync, writeFileSync, exists } from "cap:fs"`，禁止调用 Zig 0.17 已移除的 `std.fs.cwd()`，消除跨版本编译返工。


### 6.21 第 20 轮 3 小时效率与 Token 审计固化（2026-12-01 20:55）
1. **双态兼容回归守卫（Live Chromium + Offline Mock Transport）**：修改 `packages/playwright` / `packages/puppeteer` 核心导航与定位路径（如 `Page.goto`、`PuppeteerLocator.wait`）时，须同时兼容离线 Mock Transport 单测约束（如 `transport.lastMethod()` 断言与 Mock `callFunctionOn` 返回 `"null"` 的场景），将实机验证与 `cap test -m` 回归串联为单条复合命令一次通过，减少二次返工。
2. **CDP 嵌套事件回调重入安全铁律**：凡在 CDP 事件回调（`Fetch.requestPaused`、`Runtime.bindingCalled`、`Target.attachedToTarget` 等）内再次触发 `sendCommand` 时，传输层收帧循环前后必须通过 `endpoint.hasResponse(msg_id)` 检查外层响应是否已被内层消费，彻底消除跨层重入死等。
3. **CP 可选错误解包与 `Runtime.callFunctionOn` 避坑**：① 调用返回 `(?T)!E` 的函数时，禁止在 `if` 捕获中写 `if (x := fn()?)`，应统一写为 `if (x := fn() catch null)` 或两步解包；② 传给 CDP `Runtime.callFunctionOn` 的 `functionDeclaration` 必须为标准 `function(el) { ... }`，严禁传 IIFE `(() => { ... })()`，避免运行期 SyntaxError 浪费实机调试轮次。


### 6.22 第 21 轮 3 小时效率与 Token 审计固化（2026-12-02 11:23）
1. **强制 Zig 语义分析验证（防惰性分析漏检）**：修复或新增具体方法（如 `Locator.screenshot` / `dropWithOptions`）时，不可仅依赖含未引用私有函数的 repro（Zig 惰性分析会直接跳过未调用体）；验证脚本须在 `main()` 中显式引用（如 `* = &checkRefs;`）并通过 `cap run` 完整编译链接，一次性堵死 `const` 可变接收者、`defer` 忽略错误联合（需 `defer x.dispose() catch {};`）及 Zig 0.17 移除 API 等隐蔽返工。
2. **`cap` CLI 模块化拆分与精确部署路径**：为 4,400+ 行的 `cap/src/main.zig` 新增独立子命令或特性（如 `search.zig`、`capdux_proxy.zig`）时，优先拆出独立 `.zig` 文件并在 `main.zig` 中仅做薄转发，降低大文件编辑开销；构建部署固定使用 `cd cap && zig build -Doptimize=ReleaseFast && cp bin/cap /root/.cap/bin/cap`（产物在 `cap/bin/cap`，非 `zig-out/bin/cap`），消除路径试错。
3. **统一发现入口与外部运行时解耦测试**：开发通用能力前优先执行 `cap search <关键词>` / `cap info <pkg> --api`（已同时覆盖 906 个可安装包与 226 个内置 `cap:*` 标准库）并查阅 <45KB 的 `cp_agent_pkg_ref.md` 杜绝重复造轮子；开源 `cap` 代理外部闭源运行时（如 `capdux`）时通过 `CAPDUX_BIN` 环境变量实现缺失态/Mock 态隔离测试，避免被宿主机已安装的 `~/.cap/bin/capdux` 干扰。


### 6.23 第 22 轮 3 小时效率与 Token 审计固化（2026-12-02 17:23）
1. **修下游工单先读下游原始测试全链路**：处理下游工单（如 `pptr-frame-locator`）时，优先只读查阅下游原用例上下文，一次性补齐关联断链（如同步发现并修复 `Page.frames()` 缺 `Page.getFrameTree` 与 `Frame.evaluate` 缺子 frame `context_id`），把多轮往返工单压缩为单轮彻底闭环。
2. **实机/Mock 双态精确分流守卫**：涉及 CDP 拦截与 Frame 路由分流时，严禁仅凭 `fetch_enabled` 或 `frame_id != "main"` 判定实机态/子 frame，统一以 `transport_fn != null` 与 `parent_frame_id.len > 0` 精确守卫，并用“实机 Chromium 验证 + `cap test -m` 全量回归”单命令串联验收。
3. **互递归显式错误集与渐进式 `cap fix` 治理**：标准库互递归/自递归解析入口（如 `lib/json/parser.cp`）统一显式声明 `!anyerror` 破除 Zig 0.17 `dependency loop`；推行新语法规范（如禁止 `: !void`、推荐 `()!`）前先 `rg` 摸底存量库，优先通过 `cap fix` 自动修正通道平滑迁移，避免粗暴破坏存量构建。


### 6.24 第 23 轮 3 小时效率与 Token 审计固化（2026-12-02 20:24）
1. **单次原子 `Runtime.evaluate` + `let el` + 索引安全事件分发铁律**：① `Locator` 需同时做 strict 校验与状态读取的方法（如 `isVisible`），严禁拆成两次 `Runtime.evaluate`（自定义选择器微任务会在两次调用间改写 DOM），统一在 `toJsQueryExpression` 中绑定 `__els` 与可变 `let el`（禁止 `const el`，防止 `<label>` retarget 重赋值报 JS `TypeError`）完成单次原子求值；② 事件分发循环（如 `CdpEndpoint.handleIncomingFrame`）严禁直接 `for (x of list.items)` 遍历会被回调 `append` 扩容的动态数组，统一使用 `initial_len` 快照 + 索引访问 `list.items[i]` 防切片悬垂。
2. **后台并行构建 `cpc` + 无花括号批替换防格式化炸裂**：① 同时处理编译器改动（`bash scripts/sync_cpc.sh release` 耗时 ~45s）与上层库工单时，将 `sync_cpc.sh release` 后台异步启动，主线程并行编辑 `packages/*` 代码，实现构建与编码完全重叠；② 使用脚本向含 `std.fmt.bufPrint` 模板的源码批量注入 JS 片段时，优先写成无 `{`/`}` 纯表达式（避免破坏 Zig 格式化占位符），并通过“合并单份真机 `cap run` + `cap test -m`”一次验证全部改动。
3. **跨 Frame / 跨 Worker 的 CDP 三点核查清单**：涉及子 `iframe` 或 Worker 的 CDP 链路一次核齐：**① 上下文与会话透传**（`Frame.locator` 注入 `execution_context_id` + `frame_id` 并在派生链与全部 `RuntimeEvaluateParams` 透传；`onFetchRequestPaused` 优先按 `ev.session_id` 回发 `Fetch.*` 命令）；**② 视口坐标换算**（子 `iframe` `resolveActionPoint` 累加父 `frameElement` 偏移 `(ox, oy)`）；**③ 生命周期双向覆盖**（`Page.route` 首次启用 Fetch 时补开存量 Worker，`onCdpTargetAttached` 为后续新 Worker 自动补开 Fetch）。


### 6.25 第 24 轮 3 小时效率与 Token 审计固化（2026-12-02 23:26）
1. **双轨实机/Mock 门禁精确判据（`transport_fn != null && total_received > 0`）**：离线 Mock Transport 同样会设置 `transport_fn`，仅凭 `transport_fn != null` 会导致 `dispatchMouse` 超时检测、`ensurePageEventListeners` 注入或 `Frame.evaluate` 追加 `//# sourceURL=pptr:evaluate` 误伤离线单测；统一以 `transport_fn != null && total_received > 0` 识别真实 Chromium 会话，兼顾实机准确度与零单测回归。
2. **所有阻塞型 CDP 套接字接收必须加 `std.c.poll` 超时守卫与超时透传**：底层 WS 接收（`CdpNativeWsTransport.recvTextFrameWithTimeout`）严禁无超时死等 `std.c.recv()`（否则 `window.alert()` 阻塞 `Input.dispatchMouseEvent` 会永久挂死），应通过 `CdpEndpoint.command_timeout_ms` / `last_timed_out` 将上层 `opts.timeout_ms` 透传至 `poll()`，超时返回 `Timeout` 同时保持 WS 连接存活。
3. **选择器与 ARIA 语义分层实现（避免旧版与现代 API 混用返工）**：① 文本匹配严格区分旧版 `text="..."` / `:text-is(...)`（按直接 text-node 边界分段 `immediate` + 空元素 `segs.length === 0 && q === ''`）与现代 `internal:text="..."s`（全子树归一化文本 `getT(e) === q`）；② CSS `:scope` 仅在括号深度 `0` 识别并兼容 `Document -> documentElement`，避免破坏 `:has(...)`/`:is(...)` 嵌套伪类；③ CDP AXTree 解析必须按 `name.sources` 区分显式 `aria-label`/`aria-labelledby` 与隐式 `title`/内容名，并跳过 `RootWebArea`/`InlineTextBox`/`ListMarker` 噪声节点。


### 6.26 第 25 轮 3 小时效率与 Token 审计固化（2026-12-03 02:24）
1. **二进制编解码器必须用真实第三方权威解码器做像素/字节级端到端验证**：实现底层二进制编码器（如纯 CP RFC 6386 VP8 有损 WebP 编码器 `lib/image/webp_vp8.cp`）时，仅凭容器头 `probe` 无法发现比特流内部树编码漏位（如 `kf_ymode_tree` 缺少第 3 个 bit `putBit(0, 163)` 导致解码全黑）；通过真实 Chromium `<img>` + `<canvas>`（内置 `libwebp`）真机解码并校验还原 RGB 像素，单轮即精准定位并彻底闭环。
2. **大文件（>2000 行）坚持独立子模块拆分 + 受控批处理单次写入**：新增独立功能块时优先拆出单向依赖子模块（如 `lib/image/webp_vp8.cp` 避免继续膨胀 1,999 行的 `webp.cp`，错误集由上游映射保持零循环依赖）；修改 3,800+ 行的 `locator.cp`/`page.cp` 非连续多点时，统一采用 `temp/batch_fix_*.py` 单次写入 + `git diff` 审查，消除多轮大文件编辑往返与卡顿。
3. **跨会话根监听器关闭守卫与 `CLOCK_MONOTONIC` 墙钟超时铁律**：① 凡注册在共享根会话（`sessionId=""`）或页面会话的 CDP 回调（如 `onCdpTargetAttached` 等全部 `onCdp*` 监听器），首行必须统一加 `if (self.closed) return;`，杜绝已关闭页面劫持新页面 Worker 会话；② 所有带 `timeout_ms` 的轮询循环（如 `resolveActionPoint` 稳定性检测）必须基于 `CLOCK_MONOTONIC` 真实墙钟计时（严禁仅累加 `sleepMs` 忽略 CDP RTT），且稳定性二次复测跳过重复 `scrollIntoView` 并对 `ElementBox.equals` 给予 `<= 0.5px` 亚像素容差。


### 6.27 第 26 轮 3 小时效率与 Token 审计固化（2026-12-03 05:31）
1. **`cap from` 迁移验收严禁仅看 `cpc brief: PASS`（必须检视生成体无 `// [ts]` 整段回退）**：在修复 `cap from --ts` 阻断（如 `page.$$eval` 因 `$` 词法报错被解析自检静默回退为 `// TODO(cap-migrate): refine TS body` + `// [ts]`）时，单凭 `cpc brief: PASS` 会误判修复已生效；验收命令必须固定串联 `cat <out.cp> && cpc brief -n 8 <out.cp>`，一眼核实每条语句均已转为真实 CP 代码且无静默回退。
2. **Zig 关键字与顶层遮蔽必须走统一 `escape_zig_ident` + 参数重命名（禁止局部硬编码白名单）**：代码生成中成员访问（`call.rs`/`control.rs`）、错误捕获（`error_flow.rs` 的 `catch |error|`）及函数形参（`actor.rs`）严禁仅硬编码 `"and" | "or" | "orelse"`，必须统一经 `Self::escape_zig_ident` 转义，且仅对 `locals`/`block_locals` 内的标识符做转义（保留顶层 `error.OutOfMemory` 语义），并对与顶层声明同名的同步函数形参自动映射 `_p_<name>`，一次根治 `req.continue()`、`res.error`、`catch |error|` 与形参遮蔽四类 Zig `ast-check` 批量失败。
3. **语义层 + Zig `ast-check` 双轨闭环校验**：为迁移场景在 `sema` 放行常见 JS 全局符号（如 `Uint8Array`、`setTimeout`、`expect`、`beforeEach`）时，必须同步在 `cap from` 端为被引用且未声明的符号注入轻量 `const <Name> = {};` 占位并在 `sema` 允许调用空占位 `Object([])`，同时确保 `sync_cpc.sh release` 后台编译期间不空等、并行处理文档审计与非冲突检查，压缩端到端周转时间。


### 6.28 第 27 轮 3 小时效率与 Token 审计固化（2026-12-03 08:24）
1. **后置 Zig 产物字词检查替代 AST 猜测（彻底消除 `pointless discard` 与 `unused parameter` 拉锯）**：同步函数形参丢弃严禁无条件发射 `_ = param;`（Zig 0.17 对已用形参严格报错 `pointless discard`），也不可仅凭 CP AST `block_contains_ident` 判定（外层形参若仅在被提升的 `lambda_N` 内引用，Zig 主函数体中实际未出现）；统一在生成 `body_str` 后直接校验 `code_contains_word(body_str, &zig_emitted)` 并补充 `zig test` 已用/未用双形参验证，一次兼顾两类场景零回归。
2. **UTF-8 入口掩码保护 + 占位注入前全量声明去重**：① 对含大量字节扫描器的 `ts.rs`/`ts_test.rs`，采用入口/出口 `mask_non_ascii_utf8` / `unmask_non_ascii_utf8`（纯 ASCII 零开销快路径）一次性根治 CJK/Emoji 乱码与 char-boundary panic，避免逐函数手改 100+ 处 `b as char`；② 在 `cpc brief` 或 `ts.rs` 自动注入全局/导入占位前，必须先对照 `runtime_emit.rs` 内建符号（`JSON`/`RegExp`/`Map`/`Set`/`Error`）与当前模块全部顶层 `Var`/`Decl`/`default_specifier` 去重，杜绝单次改动触发批量 `duplicate struct member name` 回归。
3. **工单结单命令统一使用单引号包裹 `--note`**：执行 `python3 /root/.agy/comm/task_queue.py resolve <id> --note '...'` 时始终采用单引号而非双引号，防止说明中的反引号被 Bash 误触发命令替换。


### 6.29 第 28 轮 3 小时效率与 Token 审计固化（2026-12-03 11:24）
1. **高密度工单洪峰期坚持“Debug 6s 秒级单测 + 统一单次 Release 封板”**：连续涌入高频编译器/迁移器工单（如本周期 37 条 `587`~`623`）时，禁止每条触发 45s `release` 构建；全程使用 `bash scripts/sync_cpc.sh`（debug 6s）逐条复现验收并同步镜像 `cpc_dev/src/`，待队列收敛后集中执行 1 次 `sync_cpc.sh release` + 全量回归 + 批量 `resolve`，编译等待耗时压缩 **85%+**。
2. **`cap from` 语法结构性重构必须前置在 `repair_ts_output_by_blocks` 解析自检之前**：凡影响 CP 解析合法性的结构变换（如函数内局部 `class` 提升至模块顶层、跨行 `test("...", async ({\n page,\n}) => {` 头合并、本地 `./harness` 测试框架识别），必须运行在 `cp_snippet_parses_ok` / `repair_ts_output_by_blocks` 之前，否则原块会先被静默降级为 `// [ts]` 注释；语义/类型层后处理（如 `const`->`let` 提升、只读形参重赋值阴影、保留字形参重命名、`f64` 位运算 `i64(...)` 包裹）则在自检之后执行，职责清晰零返工。
3. **Prelude `__cp_` 前缀隔离 + `ModuleFeatures` 递归完备性铁律**：① `runtime_emit.rs` 中所有序言函数参数/局部捕获（含 `register_fd`/`schedule`/`cp_add`/`cp_fmt` 等）统一加 `__cp_` 前缀，永久消除与用户顶层短名（`b`/`f`/`run`/`ctx`）的 `shadows declaration`；② `ModuleFeatures::scan_expr` 必须递归遍历所有含子表达式的 AST 变体（如 `Expr::Template(t)` 的 `t.expressions`），避免模板插值内 `?.` 漏发 `CpOptType`；③ Zig 0.17 Trampoline 类型常量防未用统一使用 `_ = @TypeOf(__cp_trampoline_<name>);`，同时兼容已用与未用场景且不触发 `pointless discard`。


### 6.30 第 29 轮 3 小时效率与 Token 审计固化（2026-12-03 14:23）
1. **`sync_cpc.sh release` 独立后台化，与编码/文档任务完全重叠**：高频工单流期间，将 `bash scripts/sync_cpc.sh release`（~45s）单独作为独立命令后台运行（不与长链回归拼接），避免新消息到达时连带取消构建导致重复编译；构建期间主线程并行处理文档更新、清单迁移或新工单源码定位，端到端吞吐翻倍。
2. **原生 C 库从静态 `.a` 切动态 `.so` 必须过实机 `-shared` 全符号门禁**：静态归档在 `--gc-sections` 下会隐藏未引用 `.o` 的缺失符号（如 `vendor/zlib/functable.c` 依赖 `cpu_features.c` 的 `cpu_check_features`），切为 `-shared` 共享库时会全量解析所有目标文件立即暴露；凡在 `lib/cap.json` 或 `packages/**/cap.json` 将 C/C++ 库切入 `sys` 默认动态模式，必须补跑实机 `cap build -f` 验证动态库链接与 `lib/` 装配闭环。
3. **同型缺陷“全域 `rg` 一次清零”铁律**：修复引号/正则净化（`sanitize_regex_literals`）或 Zig 关键字转义（`escape_zig_ident`）时，严禁只修报错单点——必须顺手 `rg` 检视同一路径全部同类点（如 `ts.rs` 多行箭头首行与续行循环、`stmt.rs` 全部 `for`/`while` 捕获、`mod.rs` 顶层 `const`/`var` 与 `expr/ops.rs` 全局引用），一次根除整类缺陷，杜绝下游重复提单。


### 6.31 第 30 轮 3 小时效率与 Token 审计固化（2026-12-03 17:24）
1. **新建/深度升级生态包出厂前必过“外部包名 `cap run` 端到端冒烟”门禁**：仓库内 `cap/test/testPkg*.cp` 使用相对路径导入时，未能提前暴露外部工程通过包名导入（`import { ... } from "html2md" / "taffy"`）在 `cpc` modular `_ext/` 模式下的 4 类隐藏差异（值类型误写 `pub class` 导致 `init` 降级为 `*T`、`*[]T` 形参传 `*slice`、类型别名 `idx as NodeId` 未触发 `@intCast`、`if (x == null) ... else if (v := x)` 流式收窄二次 `.?`、`(expr) as f32` 未标注 `usize` 误发 `@floatCast`）。今后生态包结单前除 `cap test -m` 外，必须补跑 1 条 `import { ... } from "<pkg>"` 的 `cap run` 冒烟（覆盖所有核心执行路径），出厂前一次性拦截全部外部集成报错。
2. **大规模工单洪峰坚持“按目录聚类合并 + 共享文件禁碰 + 主智能体统一收口”并行范式**：面对 15 条深度补全工单（`709`–`723`）与 3 条二轮核验工单（`739`–`741`），将同目录工单合并至单路（`taffy` 3 合 1、`web-streams` 2 合 1、`indexeddb` 2 合 1）实现 11 路完全无文件交集并发，并严禁子智能体修改 `packages/registry.json`、`SESSION.md`、`CHANGELOG.md`、`DEVLOG.md` 或执行 `git commit`/`resolve`；结果 +4.1 万行纯 CP 代码 **零合并冲突、单轮 100% 独立复测通过并一次性统一注册/结单/推送**。
3. **`sys` 动态原生库升级必须追加“运行期核心函数往返执行”校验**：仅验证 `-shared` 链接成功仍可能漏掉运行期内部函数表初始化缺陷（如 `vendor/zlib` `libcap_stdlib_z.so` 缺失 `arch/generic/*.c` 与 `-DWITH_ALL_FALLBACKS` 导致运行期 `init_functable()` 指针全空报错）。凡修改 `lib/cap.json` 或 `packages/**/cap.json` 的原生 C/C++ 库配置，必须执行 1 条真实输入/输出往返 `cap run`（如 `compress2` + `uncompress`），确保编译、链接、动态装配与运行期初始化四环全部闭环。


---

## 十二、 标准库与生态安装包吸收、合并、文档与发布全链路标准流程 (SOP, MANDATORY)

凡新增、深度合并 **或通过下游工单同步更新** 任何 **内置标准库（`lib/<mod>/`）** 与 **可安装生态包（`packages/<pkg>/`）**，在向用户汇报或工单结单前，**必须逐项执行以下 12 步标准流程（含更新 `doc/lib/<mod>.md` / 三语 README / `.d.cp` / 四轨参考手册 / `CHANGELOG.md` / `DEVLOG.md` / `SESSION.md` / R2 发布，并完成 `git commit` 与 `git push origin main`）**；任何受外部条件（如缺少 Token、远端配额耗尽）阻断的步骤，**必须在汇报中显式标红说明，严禁静默跳过**。

### Step 1：名称冲突、作用域分区与深度合并评估（先查后建）
- 新增前必须先核查 `lib/`、`packages/` 与 `packages/registry.json` 是否存在同名或语义重叠模块：
  - 属于通用核心能力且 `lib/<mod>/` 已存在主领域目录（如 `lib/url`、`lib/gfx`、`lib/doc`、`lib/image`）-> **深度合并进既有标准库**（新增子文件 + `index.cp` 统一导出），保证既有公开 API 100% 向后兼容；
  - **作用域分区铁律（`@cap/*` / `@web/*` / `@agent/*` / 裸包）**：
    - `@cap/*`：仅限官方含原生 C/C++/Rust `cdylib`/`.a` 绑定的桥接包或特殊平台原生工具包；
    - `@web/*`：官方纯 CP Web 框架插件生态；
    - **`@agent/*`**：官方纯 CP 零 FFI 多租户 AI Agent 平台套件独立作用域（与 `cap:agent` 单智能体认知/流式内核职责清晰分离）；**包名严格禁止 `agent-` 前缀与中划线 `-`，统一采用简洁单词或小驼峰 `lowerCamelCase`**（如 `@agent/sdk`、`@agent/billing`、`@agent/memoryGraph`、`@agent/rateShield`）；
    - `packages/<bare-name>/`：其他独立领域/协议/引擎生态包（禁止与已有目录或 `lib/` 撞名）。

### Step 2：`cap.json` 清单与四键规范一致性校验
- 根目录裸包 `packages/<bare-name>/cap.json` 的 `"name"` 必须与目录名及 `packages/registry.json` 的 `"cp_target"` 保持一致（`@cap/<bare-name>` 写在 `registry.json` 的 `aliases` 中）；
- 必须补齐 `ver`、`description`、`license`、`main`（`"src/index.cp"`）、`keywords`；
- 凡含原生 C/C++ 依赖，严格遵循 `cap.json` 3.0 四键规范（`dep`/`dev`/`sys`/`lib`），默认 `sys` 动态优先。

### Step 3：代码纯净度、单测与外部包名 `cap run` 端到端冒烟
1. 全部 `.cp` 文件通过 `cpc brief` 四项门禁零违规（`backup=False, zig{}=0, var=0, tuple.@N=0, anyopaque=0`）；
2. `cap test -m` 新建深测 + 既有基线回归 100% PASS；
3. **外部包名冒烟（必跑）**：对每个新增/大改生态包，额外执行 1 条通过包名导入（`import { ... } from "<pkg>"`）的 `cap run` 端到端冒烟，覆盖核心执行路径，拦截 modular `_ext/` 模式下的 `class`/指针/类型转换/流式收窄隐藏差异；
4. **动态原生库运行期往返（必跑）**：若改动 `lib/cap.json` 或 `packages/**/cap.json` 的 `sys` 原生库，除 `-shared` 链接通过外，必须运行 1 条真实输入/输出往返 `cap run`（验证运行期函数表初始化无告警）；
5. **1:1 生态迁移代码量双红线门禁（`80% ~ 120%`，MANDATORY）**：从 `npm` 或 `crates.io` 迁移 TS/JS/RS 项目到 CP 时，必须严格 1:1 对齐源码结构、宏/常量、注释与 trait；**迁移后 CP 非测试代码行数低于上游非测试行数的 `80%` 或高于 `120%`，均属不正常，必须重新审核解决**——低于 `80%` 说明存在功能/分支/错误/注释缺漏，高于 `120%` 说明存在冗余胶水、过度展开或自行发挥注水；真正 1:1 迁移的代码量偏差不得超过 `±20%`（特大型 >5 万行项目如 SWC/SQLParser 等纳入 `@cap/*` 原生 Rust `cdylib` 桥接除外）。且每批次按 **10 个包** 交付并以标准表格逐一列明上游 LOC、CP LOC 与行比 %。
6. **内置库优先复用铁律（`lib/` > `packages/` > `std`）**：迁移或整改生态包时，凡涉及密码学、哈希/HMAC/KDF、压缩、JSON、正则、编码、网络等基础能力，**必须优先复用 CP 自身 `lib/`（`cap:*`，如 `cap:crypto`、`cap:compress`、`cap:json`、`cap:regex`、`cap:encoding` 等）的高性能内置实现**及仓库 `packages/` 已有依赖包；仅当 `lib/` 中不存在对应能力时，才退回使用 `std`（Zig 标准库）。

### Step 4：生态包三语文档与 `.d.cp` 类型声明生成
- 运行 `python3 scripts/gen_pkg_docs.py --apply`（或定向生成），确保每个生态包目录均具备完整 4 件套：
  - `src/index.d.cp`（公开类型声明）
  - `README.md`（英文，顶部含三语切换导航）
  - `README.zh-CN.md`（中文完整 API 说明与 CP 示例）
  - `README_AGENT.md`（`<1.2KB` 低 Token 智能体速查卡）

### Step 5：内置标准库文档同步更新
- 凡深度合并进 `lib/<mod>/` 的新增子模块与公开 API，必须同步更新对应的 `doc/lib/<mod>.md`（补齐新增类型、函数签名、参数说明与使用示例）。

### Step 6：四轨权威参考手册同步刷新
1. 将新增标准库 API 与生态包条目追加/更新至 `cp_lib_ref.md`；
2. 运行 `python3 scripts/gen_agent_lib_ref.py` 刷新 `cp_agent_lib_ref.md`（`<45KB`）；
3. 运行 `python3 scripts/gen_pkg_ref.py` 刷新 `cp_pkg_ref.md` 与 `cp_agent_pkg_ref.md`（`<45KB`）；
4. 日常严禁读写万行 `cp_ref.md`（仅语法规范变更时另行同步）。

### Step 7：`packages/registry.json` 注册与 `cap search` / `cap info` 本地实测
- 在 `packages/registry.json` 登记完整元数据（`source_registry`、`source_name`、`source_repo`、`license`、`cp_target`、`kind`、`aliases`、`absorbed_at`）；
- 实测 `cap search <pkg>` 与 `cap info <pkg>` 均可正确检出且无缺失描述/版本/导出。

### Step 8：四线日志与 `SESSION.md` 零遗漏审计
- 追加更新 `CHANGELOG.md`、`DEVLOG.md`；
- 运行 `python3 scripts/sync_session_audit.py && python3 scripts/sync_session_audit.py --check`，确认 `missing_tickets=0` 与 `missing_user_turns=0`。

### Step 9：Git 精确提交与推送 `origin/main`
- 仅暂存本次任务相关文件（严禁夹带无关脏文件、临时测试脚本或任何 Token/凭据）；
- 执行 `git commit` 与 `git push origin main`，并核验 `git log -1 --oneline`。

### Step 10：远端 `https://registry.capdux.org` 线上发布与全量索引同步
- 使用 `cap publish` 或官方发布脚本将新增/升级生态包产物与最新 `packages/registry.json` 同步发布至 `https://registry.capdux.org`（D1/R2）；
- 若当前环境缺少发布 Token、发布脚本或远端服务配额受限，必须在本步骤明确标注 `BLOCKED` 及具体报错原因。

### Step 11：远端注册接口与安装实测闭环
- `curl -sS https://registry.capdux.org/<pkg>` 校验返回 200 有效 packument；
- `curl -sS "https://registry.capdux.org/v1/search?q=<pkg>"` 校验线上搜索可检出；
- 验证 `CAP_REGISTRY=https://registry.capdux.org cap add <pkg>` 远端拉取安装闭环。

### Step 12：交付自检表（结单必附）
- 汇报时必须以表格逐项列明 Step 1–11 的实测状态（✅ / ⚠️ 待补 / ❌ 受阻及原因），确保零隐瞒、零漏项。


### 6.32 第 31 轮 3 小时效率与 Token 审计固化（2026-12-03 20:24）
1. **吸收前“先收敛归类、再建新包”铁律（杜绝连字符长名碎片化与二次迁移）**：自研或吸收自上游内部子 crate（如 `moli-*`）的能力，若 `lib/` 已有对应主领域（`lib/http/`、`lib/url/`、`lib/markdown/`、`lib/web/`），应直接深度合并为极简子路径（`cap:http/cache`、`cap:url/pattern`、`cap:markdown/html2md`、`cap:web/{streams,clone,opfs,idb}`），避免先建一堆长名外置包再返工收敛；仅国际知名同名独立引擎（`taffy`）或聚合协议套（`webdriver/{bidi,classic}`）作为外置包沉淀。
2. **Zig 0.17 外部 modular 隐患静态扫描前置**：子智能体完工前除 `cpc brief` 与外部 `cap run` 冒烟外，固定加跑一条只读检索 `rg -n "ArrayListUnmanaged.*=\s*\.\{\}|std\.fs\.|std\.time\.milliTimestamp" <dir>` 确保 0 处命中（统一用 `.empty` 与 `cap:fs`/`std.c`）；同时对含 RAII 资源句柄（如 `Database`）的返回结构，优先直接内联 `return Wrapper{ db: move inner }`，避免中间局部变量触发提前 `defer __cp_deinit()`。
3. **`capdux.org` 发布坚持“R2 静态产物优先 + D1 索引容错补偿”双轨策略**：先完成 Cloudflare R2 (`capdux-packages`) 的 `.cap` 归档、`index/<pkg>.json` packument 与全量 `registry.json` 上传并实测 `dl.capdux.org` 返回 HTTP 200（确保在线 `cap search` 与直链立即生效），再执行 D1 (`capdux-db`) upsert；若遇 D1 免费层日读配额耗尽（`code 7500`）则显式标红记录待配额重置后补偿，不阻塞主交付链路。


### 6.33 第 32 轮 3 小时效率与 Token 审计固化（2026-12-03 23:24）
1. **编写单测/冒烟/文档前先查准结构体字段与函数签名（消除猜字段返工）**：在为新合入模块编写仓内单测（如 `testCssStyloDeep.cp`）或冒烟（如 `smoke_765_gfx_taffy.cp`）前，先用单条 `rg` / `read_file` 核实目标 `pub struct` 精确字段名与参数顺序（如 `viewport_w`、`inherited_font.font_weight`、`padding_top_px`、`blitRgba(dst_x, dst_y, src_pixels, ...)`），实现单轮一次编过，避免 4~5 轮试错编译。
2. **既有包大升级刷新 `.d.cp` 前先清除旧 `src/index.d.cp`**：`scripts/gen_pkg_docs.py --apply` 默认跳过已存在的 `src/index.d.cp`；当 `taffy`/`parley` 等包新增大量子模块与导出时，须先 `rm -f packages/<pkg>/src/index.d.cp` 再运行 `gen_pkg_docs.py --apply` + `gen_pkg_ref.py`，确保类型声明与四轨手册实时对齐最新公开 API。


### 6.34 第 33 轮 3 小时效率与 Token 审计固化（2026-12-04 02:24）
1. **将高频「刷新 `.d.cp` + 四轨手册 + `cap pack` + R2 发版 + HTTP 200 校验」流水线固化为原子脚本**：本周期内多次验收 `taffy`/`parley`/`webdriver` 升级时反复在终端内联手写 60+ 行 R2 上传与 packument 构造脚本，单次消耗近千输出 Token；后续同类发版应抽离为原子脚本（从环境变量读取凭据、绝不落盘或入库），单条指令完成 `.d.cp` 刷新、四轨手册同步、R2 发版与 `dl.capdux.org` HTTP 200 验收。


### 6.35 第 34 轮 3 小时效率与 Token 审计固化（2026-12-04 05:24）
1. **多模块大包新增模块必须走带 `fn main()!` 的 `cap run` 端到端实跑校验（杜绝 Zig 惰性求值假绿）**：在全量吸收 `vendor/parley` 7-crate（+12 新模块、+21k 行）期间，单靠 `cpc brief` / `zig ast-check` 或未触发实际执行的 `describe` 包装会遗漏方法体内的 Zig 惰性求值错误（如非指针接收者 `_.*`、固定数组 `[N]T` vs `cp_array_lit` 切片、运行时 `if` 的 `comptime_int`）。**规则**：大包验收必须包含至少 1 份带 `fn main()!` 且真实实例化并调用每个新增模块核心 API 的 `cap run` 端到端测试。
2. **修改 `cpc` 编译器后重跑同一复现文件前务必清理 `.cap/run-mod/<target>` 缓存**：在修复 `cpc` 派生宏（`782`/`787`/`788`/`789`）期间，`cap run` 模块化缓存按 `.cp` 源码哈希命中而未感知 `cpc` 二进制更新，导致首次重跑复用旧 `.zig` 产物浪费 1 轮往返。**规则**：每次 `sync_cpc.sh` 后复测既有复现文件时，前置 `rm -rf .cap/run-mod/<target>` 强制重新转译。
3. **编译器派生/生成代码双铁律（卫生前缀 + Zig 0.17 SOA `@typeInfo`）**：① 凡由 `cpc` 派生宏生成的内部形参与临时变量一律采用 `__cp_*` 卫生前缀（如 `__cp_other`），杜绝与用户容器字段/方法名（如 `fn other()`）遮蔽冲突；② 凡在 `runtime_emit.rs` 编写泛型反射辅助函数，一律使用 Zig 0.17 SOA `@typeInfo`（`field_names`/`field_types`/`field_attrs`/`defaultValue(T)`），严禁使用已废弃的 `std.meta.fields` 或旧版 `.fields`。


### 6.36 第 35 轮 3 小时效率与 Token 审计固化（2026-12-04 08:23）
1. **代码生成静态元素类型探测统一采用 `std.mem.zeroes(std.meta.Elem(@TypeOf(sl)))`**：在落地零开销迭代器链融合（`797` `iter_chain.rs`）中发现：对空切片在 `@TypeOf` 内索引 `sl[0]` 会触发 Zig 越界报错，对固定数组 `[N]T` 取 `.pointer.child` 得到的是 `[N]T` 而非 `T`，且 `undefined` 参与 `.map()` 算术会触发非法行为检查。**规则**：凡在 `cpc` 代码生成中需要静态探测任意切片/数组的元素类型及链式变换结果类型，一律采用 `std.mem.zeroes(std.meta.Elem(@TypeOf(sl)))`，一次兼容空切片、`[]const T`、`[N]T` 与 `ArrayListUnmanaged.items`。
2. **多路并行子智能体新增 `@cfg` 特性开关默认声明为私有 `const`**：6 路并行升级 `packages/parley/src/` 24 文件时，多个子文件同时声明 `pub const FEATURE_STD` / `pub const FEATURE_SYSTEM` 引发 `index.cp` 顶层 `export *` 碰撞。**规则**：各子模块内的 `@cfg` 特性开关一律声明为模块私有 `const FEATURE_*`（不加 `pub`），如需对外暴露仅在包根 `index.cp` 统一导出一次。


### 6.37 第 36 轮 3 小时效率与 Token 审计固化（2026-12-04 11:30）
1. **「批量迁移 → 暴露编译器痛点 → 根治 `cpc` → 回归全绿」闭环优先于绕过**：Batch 1–7 连续命中 4 个高频 `cpc` 痛点（模块化未引入返回结构体类型、Trait 实现未默认 `pub`、`@[Copy]` 结构体 `let next = _;` 误报只读借用、非标识符接收者链式 `.insert()` 误判为 `?Message`）。直接花 5 分钟在 `cpc` 根治后，10 套长期红灯的模块化测试一次性 10/10 全绿，并永久消灭后续批次的手工规避成本。
2. **1:1 Rust 吸收拒绝双套算法叠加与重复内联**：官方 Rust crate API 即是唯一真相源（Single Source of Truth）；如旧 `cap/test/testCap*.cp` 依赖早期自定义简化接口，优先薄壳转发或同步更新测试，严禁在同一包内长期并存两套重复实现；凡 `lib/`（`cap:*`）或 `packages/`（`@cap/*`）已有的上游依赖，必须通过 `cap.json` + `import` 复用而非重复内联。
3. **并行子智能体严禁并发调用 `cap test -m`**：`cap test -m` 共享 `.cap/test-mod/` 目录，并行触发会产生文件竞态。**规则**：子智能体仅执行单文件隔离校验 `cpc --lib <file> > /tmp/chk_<pkg>.zig && zig ast-check /tmp/chk_<pkg>.zig`，由主智能体在合并后顺序执行 `cap test -m` 回归。


### 6.38 第 37 轮 3 小时效率与 Token 审计固化（2026-12-13 09:40）
1. **严禁子智能体嵌套派生孙智能体 + 重启防双写清理**：子智能体内部递归调用 `invoke_subagent` 会导致内存倍增触发看门狗重启，且残留旧子智能体与新派发子智能体会并发争抢同一 `packages/<pkg>/` 目录。**规则**：派发子智能体时一律禁止嵌套 `invoke_subagent`；重启恢复后先 `manage_subagents(Action="list")` 并 `kill` 任何重复在跑旧句柄，再启动 2 路平级子智能体。
2. **三线并行隔离实测规范（`cap run` + `systemd-run --scope`）**：主智能体与 2 个子智能体并发验收包测试时，统一使用 `systemd-run --scope --slice=agy.slice -p MemoryMax=16G -p TasksMax=128 cap run cap/test/testPkg<Name>.cp`（隔离落盘至 `.cap/run-mod/<path>/`，零 `.cap/test-mod/` 竞态且有 16G 内存上限护栏）。
3. **CP/Zig 0.17 一次编过速查（减少试错轮次）**：只读实例方法省略 `_`（防 E0123）；可选解包前先 `const opt = try expr; if (x := opt)`；避免使用 `meta` 作为局部变量名；Zig 0.17 使用 `std.mem.trimStart`（替代 `trimLeft`）；错误断言统一用 `try std.testing.expectError(Err, res)`。


### 6.39 第 38 轮 3 小时效率与 Token 审计固化（2026-12-13 12:40）
> 过去 3 小时产出：**6 批 60 个纯 CP 包（Batch 110–115，20 包/小时）+ 1 项跨 AGY `cap run --` 参数透传热修**，2 路平级子智能体稳定满载、0 看门狗重启。
1. **CP/Zig 0.17 二阶高频避坑清单（消除单包 2~3 轮试错）**：
   - **保留名/遮蔽**：避免局部变量名为 `dec`（CP 关键字 E0131）、`from`（`import ... from`）、`u0`（Zig 原始类型）、`ctx`（在 `main()` 中遮蔽 `cp_main_Context`）；
   - **借用与值拷贝**：只读值方法内严禁 `let copy = _; copy.field = ...`（E0201，直接构造结构体字面量）；获取可变借用 `let slot = _.slotMut(...)` 前先完成对 `_.other_field` 的标量修改（防 E0202）；
   - **Zig 0.17 语法**：固定数组常量用 `[]const u8` / `std.mem.zeroes([N]T)` / `switch` 查表替代 `.{ 1, 2, ... }` 元组字面量（防 E0207）；`try` 结果取字段或下标前先 `const tmp = try expr;`；位移量显式 `const sh: u6 = @intCast(x);`；函数指针参数不带后缀 `?`；`allocator.dupeZ` 改用 `allocator.allocSentinel(u8, s.len, 0)` + `@memcpy`。
2. **首轮即达 80% LOC 达标线**：写纯 CP 包前直接按 `upstream_loc * 0.81` 规划完整子模块清单与每文件行数预算，一次性落盘后即过 `80.0%~120.0%` 校验，避免先写精简版再二次扩容。


### 6.40 第 39 轮 3 小时效率与 Token 审计固化（2026-12-13 15:40）
> 过去 3 小时产出：**Batch 116–121 共 59 包（双平台 Top 1001–2000 达 922/922 = 100.0% 收官，含 13 个 Class B 原生 Rust `cdylib`）+ 全仓 2,219 包 100% 4 件套文档与 2,536 条 `registry.json` 映射统一 + `cpc emit-types` 桶展开与 `cap run` 预编译 `.so` 自动链接 + 3 项 `capsurf_agy` WPT 热修零返工结单**。
1. **Class B 原生 Rust `cdylib` 极速落地与无损功能瘦身铁律**：
   - 统一在 `packages/@cap/<slug>/rust/Cargo.toml` 顶部加 `[workspace]`、`crate-type = ["cdylib"]`；
   - **无损功能瘦身配置（强制执行，降低磁盘体积与运行时常驻内存 RSS）**：
     - `[profile.release]` 统一开启：`opt-level = "z"`、`codegen-units = 1`、`strip = "symbols"`；
     - **LTO 分级防 OOM**：中小型包（原 `.so` < 10 MB）使用 `lto = "fat"`；超大型包（原 `.so` ≥ 10 MB，如 `datafusion`/`rspack`/`swc`/`rolldown`/`wasmtime`/`minify-html`/`tailwind`）使用 `lto = "thin"`，避免链接阶段触发 16G 内存上限；
     - **`panic = "abort"` 安全判据**：若 `rust/src/` 未使用 `std::panic::catch_unwind`，必须开启 `panic = "abort"`（彻底移除 `.eh_frame` 与栈展开运行时）；若依赖 `catch_unwind` 拦截 FFI 边界 panic，则保留默认 `unwind` 保证容错无损；
     - **链接器裁剪**：构建时统一附加 `RUSTFLAGS="-C link-arg=-Wl,--gc-sections -C link-arg=-Wl,--as-needed"`，并在依赖声明中优先 `default-features = false` 显式按需启用特性；
     - **C/C++ 预编译 `.so`**：发布前统一执行 `strip --strip-unneeded`（不破坏动态导出符号表）；
   - 产物拷贝至 `prebuilt/linux-x86_64/libcp_<snake>.so` 后立即 `rm -rf rust/target` 释放磁盘；测试文件直接 `import { ... } from "@cap/<slug>"`，由 `cap run` 自动注入 `-L / -rpath / -l` 并在 ~600ms 内完成链接实跑。
2. **注册表双轨同步与零空壳策略**：新增包登记 `packages/registry.json` 时，同步写入顶层 key 与 `entries`（`source_registry` + `source_name` + `cp_target` + `aliases`），确保 `cap search` / `cap fix` 立即生效；已有实现默认用 `entries` 逻辑映射替代物理空壳目录，仅对高频 API 形状差异大的顶流库保留轻量适配薄壳。
3. **跨 AGY 热点 Bug 2 分钟极速闭环**：处理 `capsurf_agy` WPT 工单时，先 `ack` + `rg` 精准定位根因行并检查关联单测（如 `testCssMathFunc.cp`），单轮修复并同步补齐 WPT 回归用例，`cap test -m` / `cap run` 验绿后立即 `resolve` 并推送，平均结单耗时 < 2 分钟、零返工。


### 6.41 第 40 轮 3 小时效率与 Token 审计固化（2026-12-13 18:40）
> 过去 3 小时产出（Top 2000 已收官进入按需响应期，0 子智能体、0 看门狗重启、极低 Token 消耗）：**1 项跨 AGY 编译器热修**（`10639221f`，修复 `cpc brief` 覆盖已有 `.zig` 产物，结单 `task-capdux-20261213-tls-dyn-opts-stub`）+ **1 个极轻量原生 Rust `cdylib` 音频包 `@cap/symphonia`**（`2c09ca2d6`，2.0 MB `.so`、WAV/MP3/流式 Seek 全绿、4 件套文档与 `registry.json` 2,537 条同步）。
1. **原生 FFI 句柄一律用 `usize` 替代 `(*anyopaque)?`**：Rust `cdylib` 中 `Box::into_raw(...) as usize`（`0` 表空句柄），CP `_*.cp` 与 `index.cp` 全程使用 `usize`，一次性满足 `cpc brief` 零 `anyopaque` 门禁（`anyopaque: 0`），省去二轮返工。
2. **极轻量 `cdylib` 体积优化配置**：详见 §6.40「Class B 原生 Rust `cdylib` 无损功能瘦身铁律」（`opt-level = "z"` + 分级 `lto` + 按需 `panic = "abort"` + `strip = "symbols"` + `--gc-sections --as-needed`）。
3. **`cpc brief` 与 `cpc --lib` 产物完全隔离**：`cpc brief` 已固化将 `is_brief_mode` 临时产物写入 `std::env::temp_dir()/cpc_brief_<pid>_<idx>.zig` 并在 `zig ast-check` 后删除，永不覆盖同目录已有 `<stem>.zig`，可安全与 `cpc --lib` / `zig build` 混跑。


### 6.42 第 41 轮 3 小时效率与 Token 审计固化（2026-12-13 21:40）
> 过去 3 小时产出：**全量 31 个 `@cap` Rust `cdylib`（307.7→158.6 MB，-48.5%）+ 8 个 C/C++ `.a`（8.77→1.54 MB，-82.4%）无损瘦身 + LGPL-2.1+ `@cap/ffmpeg`（15 MB）& `cap` 自动 License 合规提示 + 38 个 C/C++ `@cap/*` 补登注册表 + 2,132 个新吸收包 & 2,575 条上游映射 100% 发布至 `capdux.org`（0 失败）+ 1 项 `capsurf_agy` `cap:lzw`/`cap:gif` 热修**。
1. **96 核宿主机 + `TasksMax=128` 护栏下 Rust 批量编译必加 `CARGO_BUILD_JOBS=8` + `RAYON_NUM_THREADS=4`**：避免默认 `-j 96` 拉起过多 `rustc`/`rust-lld` 线程撞满 `TasksMax=128` 导致 `ld` abort。
2. **Cloudflare R2/D1 全量发布铁律**：全局限速 ≤ **3.2 req/s**（低于 Cloudflare 1,200 req/5min 429 阈值），D1 单条 SQL 绑定参数严格 **≤ 80**（低于 D1 100-param 400 上限），并结合 `packages`/`package_versions` 差集实现 R2 断点跳过，确保千级包零失败一次发布。


### 6.43 第 42 轮 3 小时效率与 Token 审计固化（2026-12-14 00:40）
> 过去 3 小时产出（按需响应期，0 子智能体、0 重启、极低 Token 消耗）：完成 2 项 `capdux_agy` P0 跨 AGY 工单零返工闭环（`602f3ccc2` 修复 `lib/crypto/tlsServer.cp` FD 泄漏与 PQ TLS 1.3 SNI 截断；`b70935ba5` 修复 `cpc/src/parser/types.rs` 函数指针括号返回类型误降级为 `void`）。
1. **TLS/OpenSSL FFI 封装防御基线**：OpenSSL `SSL_set_fd` 默认 `BIO_NOCLOSE`，`close()` 必须在 `SSL_free` 后显式 `std.c.close(fd)` 并置 `fd = -1` 保证幂等；TLS ClientHello `MSG_PEEK` 缓冲一律 ≥ **8192B** 以完整容纳后量子 X25519MLKEM768 握手包。


### 6.44 第 43 轮 3 小时效率与 Token 审计固化（2026-12-18 14:23）
> 过去 3 小时产出（2 路零冲突子智能体持续并行）：完成 7 项 `cpc` 编译器修复（含 2 项 `capclaw_agy` P0 结单）+ 全仓 1,403/1,403 深度矩阵 & 390/390 非 `testPkg*` 驼峰核心单元测试 100% 全绿 + 10+ 个纯 CP 零 FFI 多租户 Agent 套件（累计 23 包 / 15 套零泄漏 E2E，含 `@cap/agent-rate-shield`、`@cap/agent-session-replay` 与中英文全景架构文档）。
1. **`sync_cpc.sh` 与 `cap test -m` 扫测互斥调度铁律**：当某路子智能体正在执行大批量 `cap test -m` 回归扫测时，严禁同时在另一路运行 `bash scripts/sync_cpc.sh` 覆盖 `/root/.cap/bin/cpc`；将编译器热修部署安排在扫测批次间隙，扫测期间另一路优先配对纯 CP `@cap/*` 套件构建、全栈 E2E 或文档同步任务，实现真正的零冲突双路满载并行。
2. **高吞吐单日热日志日内滚动归档（`>300 行` 即滚）**：单日高吞吐交付超 50 批次时，即使仍在同一日期内，`CHANGELOG.md` 与 `DEVLOG.md` 也会迅速膨胀至 600–700 行；每 3 小时审计一旦超过 300 行，立即按批次边界无损滚动归档旧批次至 `CHANGELOG_H.md` / `DEVLOG_H.md`（热文件仅留最近 ~15 批次 / ~70 行），将每次日志读写的 Token 消耗压低 **85%+**。


### 6.45 第 44 轮 3 小时效率与 Token 审计固化（2026-12-18 17:23）
> 过去 3 小时产出（零返工、零冲突双路持续满载）：完成 `testPkg[A-R]*` 4 大批次 **1,018/1,018 (100% PASS)**（Batch 74b–77b，根治多处 UAF/密码学公式/标准库 Bug 并落地 `lib/col/cpVec.cp`）+ 10 个纯 CP 零 FFI Agent 平台包（累计 **33 包 / 120,023 行**，含 `@cap/agent-sdk` 统一门面、`@cap/agent-browser-kit`、`@cap/agent-doc-chunker` 及 50 租户 1,420 B/租户真机基准报告）+ 全仓 **207/207 标准库文档 0 缺口** + 永久化 6 大不变量 CI 门禁脚本 `scripts/verify_ecosystem_integrity.py`。
1. **里程碑收口一键 6 大不变量门禁**：凡完成新包、标准库或文档里程碑，直接运行 `python3 scripts/verify_ecosystem_integrity.py`（~2.2s），单条指令核验 207 标准库覆盖、Agent 平台包齐备、`registry.json` 健康、`cpc/src` vs `cpc_dev/src` 零漂移、`cp_agent_lib_ref.md` <64KB 与 `SESSION.md` 零遗漏，彻底消灭人工逐项排查的 Token 损耗。
2. **大批量扫测纯相对路径清单交接**：数百文件级 `testPkg*` 扫测子智能体统一将纯相对路径（不含 `M `/`?? ` 前缀）输出至 `temp/batch*_modified_files.txt`，主智能体单条命令精准 `git add`，与并行构建子智能体及历史预存脏文件 100% 物理隔离。


### 6.46 第 45 轮 3 小时效率与 Token 审计固化（2026-12-18 20:23）
> 过去 3 小时产出（全量零返工、双/三路并行满载）：达成全仓 `cap/test/` 100% Grand Slam（`testPkg*` 1,348/1,348 + 旧核心 270/270）+ `cpc/src/sema/` 7 大静态安全缺口闭环（负向门禁 **44/44 PASS**）+ 补齐第 36–40 个 Agent 平台包与中英文双语文档门户（CI 升级至 **7/7 PASS**）+ **启用 `@agent/*` 独立作用域并无损迁入 40 包（`897eefd01`）+ 无损合并去重 `lib/agent/` 25 个重叠模块（`6adfb4eb3`，保留全部 28+ 项高价值算法、`lib/agent/` 瘦身 -41.0% LOC）**。
1. **包域迁移前的下游软链预检铁律**：在 `git mv packages/@cap/*` 前，必须先扫描 `/data/dev/{capclaw,capdux,capsurf,capread}/cap_modules/` 的软链依赖；对已被下游软链的包保留相对兼容软链（如 `packages/@cap/oauth-vault -> ../@agent/oauthVault`），并在 `gen_agent_lib_ref.py` / `verify_ecosystem_integrity.py` 中过滤 `os.path.islink`，确保下游仓零破坏、零双计。
2. **无损合并三阶段流水线（只读盘点 → 互斥并行迁入 → 原子去重）**：对标准库与生态包去重时，严格拆分为 ① 只读差异盘点与上下游调用扫描（输出 `temp/*_merge_plan.md`）→ ② 按目标包目录物理互斥的多路并行无损迁入与单测验证 → ③ 全部新单测 100% 通过后单次原子删除旧重复文件并迁移测试，彻底杜绝功能遗失与并行文件冲突。


### 6.47 Safe CP 零手工内存管理铁律（2026-12-21 用户强制固化 — 严禁把 CP 当 Zig 写）
1. **严禁在 Safe CP 业务代码与生态包中手写 Zig 分配器管理**：禁止直接调用 `std.mem.Allocator.{alloc,dupe,dupeZ,free,create,destroy,realloc}` 与无析构裸容器 `std.ArrayListUnmanaged` / `std.ArrayList` / `std.StringHashMapUnmanaged` / `std.AutoHashMapUnmanaged`（避免手写 `errdefer` 引发内存泄漏或 OOM Double-Free）。
2. **统一使用 CP 原生 RAII 容器与 `~init()` / `~errinit()`**：
   - 可注入自定义分配器（含 `FailingAllocator` / `ArenaAllocator`）的场景，统一使用 `cap:col` 的 **`OwnedBytes`** / **`OwnedStr`** / **`ManagedVec<T>`**（自带自动 `~init()`，零手写 `alloc.free` 与 `errdefer`），或使用 `@arena` 函数修饰器与 `Map`/`Set`/`CpVec<T>`；
   - 仅底层标准库容器实现内部允许在显式 **`unsafe { ... }`** 块中操作原始分配器，对外必须封装为带 `~init()` 的安全 RAII 类型。
3. **编译器硬门禁强制校验**：`cpc check --strict-raii`（或 `CPC_STRICT_RAII=1`）与 `cpc brief --strict-raii` 对 Safe 代码中的手工分配/释放与裸 Zig 容器硬报错（`E0230` / `E0231`），所有新增业务模块与下游 AGY 必须零违规通过。




