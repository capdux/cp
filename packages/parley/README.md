> [English](./README.md) | [中文](./README.zh-CN.md) | [AI Agent Quick Ref](./README_AGENT.md)

# parley

1:1 pure CP port of the complete 7-crate [linebender/parley](https://github.com/linebender/parley) 0.11.0 rich-text inline layout workspace (24 modules, 35.8k LOC, 5,229 `///` doc lines, 309 `@[...]` derive macros, 42 `@cfg(...)` gates, zero external C dependencies).

## Installation

```bash
cap add parley
```

## Quick Start

```cp
import {
    FontContext,
    LayoutContext,
    Layout,
    ParlanceTag,
    Properties,
    EmojiRunIter,
    ParleyPlainEditor,
} from "parley";

fn main()! {
    const tag = ParlanceTag.parse("liga").?;
    const prop = Properties.get(0x1F600);
    let it = EmojiRunIter.init("Hello \xF0\x9F\x98\x80");
    let emoji_count: usize = 0;
    while (run := it.next()) {
        if (run.end > run.start) emoji_count += 1;
    }
    std.debug.print("tag={d} is_emoji={} count={d}\n", .{ tag.asU32(), prop.isEmoji(), emoji_count });
}
```

## 7 Absorbed Crates (24 Modules)

- **`parley`**: `style.cp`, `resolve.cp`, `layout.cp`, `cluster.cp`, `editing.cp`, `shaper.cp`, `line_break.cp`, `layout_spacing.cp`, `editor_driver.cp`, `index.cp`
- **`fontique`**: `fontique.cp`, `fontique_matching.cp` (161 `SCRIPT_SAMPLES`), `fontique_charmap.cp` (cmap Format 4/10/12/13), `fontique_collection.cp`, `fontique_backends.cp` (pure-CP Fontconfig / CoreText / DirectWrite / Android)
- **`parley_engine`**: `bidi.cp`, `engine_analysis.cp` (UAX #14 Chromium overrides + LRU cache), `engine_bidi.cp` (full UAX #9), `engine_atom.cp`, `engine_reshape.cp` (incremental line reshaper)
- **`parlance`**: `parlance_types.cp` (OpenType tags, BCP-47, 120+ ISO 15924 scripts, CSS settings/family parsers, 13 `impl From<T>`)
- **`attributed_text`**: `attributed_text.cp` (multi-track storage & sweep-line segmentation)
- **`parley_data`**: `parley_data.cp` (PackTab O(1) compressed Unicode tables)
- **`parley_emoji`**: `emoji_dfa.cp` (UTS #51 13×14 DFA)

## Full Documentation

See [`doc/lib/parley.md`](../../doc/lib/parley.md) and [`src/index.d.cp`](./src/index.d.cp).
