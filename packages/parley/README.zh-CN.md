> [English](./README.md) | [中文](./README.zh-CN.md) | [AI Agent 速查卡](./README_AGENT.md)

# parley

纯 CP 1:1 完整吸收自 [linebender/parley](https://github.com/linebender/parley) 0.11.0 全部 7 个生产 Crate 的富文本行排版与跨平台字体引擎工作区（24 个模块 / 35.8k 总行 / 26.5k 纯代码 / 5,229 行 `///` 文档注释 / 309 处 `@[...]` 派生宏 / 42 处 `@cfg(...)` / 零外部 C 依赖）。

## 安装

```bash
cap add parley
```

## 快速上手

```cp
import { ParlanceTag, Properties, EmojiRunIter, ParleyPlainEditor } from "parley";

fn main()! {
    const tag = ParlanceTag.parse("liga").?;
    const prop = Properties.get(0x1F600);
    let it = EmojiRunIter.init("Hello \xF0\x9F\x98\x80");
    let emoji_count: usize = 0;
    while (run := it.next()) {
        if (run.end > run.start) emoji_count += 1;
    }
    let ed = ParleyPlainEditor.new(16.0);
    defer ed.deinit(std.heap.page_allocator);
    try ed.setText(std.heap.page_allocator, "Hello Parley CP!");
    std.debug.print("tag={d} emoji={} count={d} text={s}\n", .{
        tag.asU32(), prop.isEmoji(), emoji_count, ed.rawText(),
    });
}
```

## 7 大工作区模块拓扑

- **`parley` 主引擎**：`style.cp`、`resolve.cp`、`layout.cp`、`cluster.cp`、`editing.cp`、`shaper.cp`、`line_break.cp`、`layout_spacing.cp`、`editor_driver.cp`、`index.cp`
- **`fontique` 字体引擎**：`fontique.cp`、`fontique_matching.cp`（161 项 `SCRIPT_SAMPLES`）、`fontique_charmap.cp`（cmap Format 4/10/12/13）、`fontique_collection.cp`、`fontique_backends.cp`（纯 CP Fontconfig / CoreText / DirectWrite / Android 跨平台后端）
- **`parley_engine` 高阶内核**：`bidi.cp`、`engine_analysis.cp`（UAX #14 Chromium 断行覆盖 + LRU）、`engine_bidi.cp`（完整 UAX #9）、`engine_atom.cp`、`engine_reshape.cp`（增量重成形）
- **`parlance` 排版类型**：`parlance_types.cp`（OpenType 标签、BCP-47、120+ ISO 15924、CSS 解析器、13 个 `impl From<T>`）
- **`attributed_text`**：`attributed_text.cp`（多轨属性文本与 sweep-line 分段）
- **`parley_data`**：`parley_data.cp`（PackTab 四级压缩 O(1) Unicode 查表）
- **`parley_emoji`**：`emoji_dfa.cp`（UTS #51 13×14 DFA）

## 完整参考

详见 [`doc/lib/parley.md`](../../doc/lib/parley.md) 与 [`src/index.d.cp`](./src/index.d.cp)。
