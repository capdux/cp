# `parley` — 纯 CP 7-Crate 富文本排版与跨平台字体引擎参考手册

> **安装包名**：`parley`（别名 `@cap/parley`、`fontique`）  
> **源码路径**：`packages/parley/src/`（24 个模块 / 35,772 总行 / 26,549 纯代码 / 5,229 行 `///` 文档注释 / 309 处 `@[...]` 派生宏 / 42 处 `@cfg(...)`）  
> **上游对标**：`crates.io:parley` 0.11.0 完整 7-Crate 工作区（[linebender/parley](https://github.com/linebender/parley)，MIT）

---

## 1. 7 大 Crate 与 24 个模块拓扑

| 上游 Crate | CP 模块文件 | 核心能力 |
|---|---|---|
| `parley`（主引擎） | `index.cp`, `style.cp`, `resolve.cp`, `layout.cp`, `cluster.cp`, `editing.cp`, `shaper.cp`, `line_break.cp`, `layout_spacing.cp`, `editor_driver.cp` | `FontContext`/`LayoutContext`/`RangedBuilder`/`TreeStyleBuilder`/`Layout`/`LineBreaker`、`InlineBox`、`ContentWidths`、`StyleMetrics`/`WhitespaceCollapser`/`SpacingProcessor`/`AlignmentSolver`、`ParleyPlainEditor`/`PlainEditorDriver`（IME 组合、指针命中、按词/按行选区编辑） |
| `fontique`（字体发现） | `fontique.cp`, `fontique_matching.cp`, `fontique_charmap.cp`, `fontique_collection.cp`, `fontique_backends.cp` | `FontiqueCollection`/`FontiqueQuery`/`FontiqueSourceCache`/`FontiqueScanner`、161 项 `SCRIPT_SAMPLES`、cmap Format 4/10/12/13、纯 CP 零 C 依赖跨平台 OS 字体后端（Fontconfig / CoreText / DirectWrite / Android） |
| `parley_engine`（高阶内核） | `bidi.cp`, `engine_analysis.cp`, `engine_bidi.cp`, `engine_atom.cp`, `engine_reshape.cp` | `EngineAnalyzer`、`EngineLruCache`、UAX #14 Chromium `BreakOverrides`、完整 UAX #9 `EngineBidiResolver`（含 L1/L2/N0 配对括号）、`ShapingAtom`/`EngineShapeCache`、`ShapedText`/`EngineReshaper` 增量行重成形 |
| `parlance`（排版类型） | `parlance_types.cp` | `ParlanceTag`、120+ ISO 15924 `ParlanceScript`、BCP-47 `ParlanceLanguage`、`NormalizedCoord`、`ParlanceSynthesis`、CSS `font-feature-settings`/`font-variation-settings`/`font-family` 解析器、13 个 `impl From<T>` |
| `attributed_text` | `attributed_text.cp` | UTF-8 边界校验、`TextRange`、`ChunkedTextStorage`、Sweep-line `AttributeSegmentsWorkspace`、`AttributeTrack<Attr>`、`AttributedText<Attr>`、`MultiTrackAttributedText<Attr>` |
| `parley_data` | `parley_data.cp` | PackTab 四级压缩 O(1) Unicode 属性查表（`Properties`、`UnicodeGeneralCategory`、`UnicodeGraphemeClusterBreak`、`UnicodeBidiClass`） |
| `parley_emoji` | `emoji_dfa.cp` | UTS #51 13×14 `EmojiDFA` 与流式 UTF-8 切分迭代器 `EmojiRunIter` |

---

## 2. 冲突符号消歧别名（`index.cp` 统一导出）

为保证既有 API 100% 向后兼容并同时导出全部 7-Crate 符号，[index.cp](file:///data/dev/cp/packages/parley/src/index.cp) 提供以下消歧别名：

- `ResolveStyleRange`（`resolve.cp::StyleRange`）
- `ClusterBreakReason` / `ClusterLineMetrics`（`cluster.cp`）
- `AtomTextRange`（`engine_atom.cp::EngineTextRange`）
- `ReshapeCharInfo`（`engine_reshape.cp::EngineCharInfo`）
- `SpacingBoxMetrics` / `SpacingStyleMetrics` / `SpacingInlineBoxPlacement` / `spacingShiftFromParent` / `spacingComputeInlineBoxPlacement`（`layout_spacing.cp`）

---

## 3. 快速使用示例

```cp
import {
    ParlanceTag,
    ParlanceLanguage,
    Properties,
    EmojiRunIter,
    EngineBidiResolver,
    detectCurrentBackend,
    ParleyPlainEditor,
} from "parley";

fn main()! {
    const tag = ParlanceTag.parse("liga").?;
    const prop = Properties.get(0x1F600);
    let it = EmojiRunIter.init("Hi \xF0\x9F\x98\x80");
    let emojis: usize = 0;
    while (r := it.next()) {
        if (r.end > r.start) emojis += 1;
    }
    const backend = detectCurrentBackend();
    let ed = ParleyPlainEditor.new(16.0);
    defer ed.deinit(std.heap.page_allocator);
    try ed.setText(std.heap.page_allocator, "Hello Parley!");
    std.debug.print("tag={d} emoji={} count={d} backend={d} text={s}\n", .{
        tag.asU32(), prop.isEmoji(), emojis, @intFromEnum(backend), ed.rawText(),
    });
}
```

---

## 4. 回归测试套件

- `cap test -m cap/test/testPkgParleyDeep.cp` — 排版核心、合成 TTF 字体、`InlineBox`、`ContentWidths`、增量 `LineBreaker` 与对齐回归
- `cap test -m cap/test/testPkgParleyWorkspaceDeep.cp` — 全 7-Crate 9 大工作区模块端到端集成测试
