# @cap/opentui

基于原生 [OpenTUI](https://github.com/anomalyco/opentui)（`v0.9.19`，提交 `56d3791`，MIT）的 CP 原生终端 UI 引擎绑定，内置 Yoga Flex 弹性布局、保留式场景图、离屏帧缓冲、文本/代码编辑器缓冲及增量 CommonMark/GFM Markdown 渲染器。

## 架构设计

`@cap/opentui` 严格遵循 CP 双层 `_` 前缀 FFI 隔离与 Strict-RAII 契约：

- **私有 FFI 层（`src/_sys.cp`、`src/_bridge.cp`）**：完整声明 Phase 1 全部 8 大核心 ABI 分组与 `runtime-abi.zig` 诊断接口（共 228 个 C-ABI 函数）及内部 `unsafe` 指针封送，句柄统一使用 `usize`（`0 anyopaque`、`0 var`、`0 zig{}`）。
- **公开安全 Strict-RAII 层（`src/context.cp`、`src/scene.cp`、`src/textEditor.cp`、`src/markdown.cp`、`src/index.cp`）**：零 FFI、零 `unsafe`、零裸堆分配，所有原生资源通过幂等 `~init()` / `deinit(*_)` 自动销毁，动态输出统一采用 `cap:col` 的 `OwnedBytes` / `ManagedVec<T>`。

## 核心模块与导出类型

- `context.cp`：`OtError`、`OtContext`、`OtSession`、`OtBuffer`、`OtTerminal`、`OtUnicode`、`otAbiVersion()`、`otArenaAllocatedBytes()`、`otBuildOptions()`、`otAllocatorStats()`
- `scene.cp`：`OtSceneNode`、`OtStyleProp`、`OtLayout`、`OtPaintOptions`、`OtScrollOptions`、`OtScrollState`、`OtFrameRequest`、`OtSceneStats`、`OtCursorState`
- `textEditor.cp`：`OtSyntaxStyle`、`OtTextBuffer`、`OtTextView`、`OtEditBuffer`、`OtEditorView`
- `markdown.cp`：`OtMarkdown`、`OtMarkdownOptions`、`OtMarkdownResult`、`OtMarkdownBlock`

## 许可证

MIT（上游项目：`anomalyco/opentui`）
