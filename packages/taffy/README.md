> [English](./README.md) | [中文](./README.zh-CN.md) | [AI Agent Quick Ref](./README_AGENT.md)

# taffy

1:1 pure CP port of [DioxusLabs/taffy](https://github.com/DioxusLabs/taffy) — a high-performance, zero-GC CSS layout engine supporting **Block**, **Flexbox**, **CSS Grid**, **CSS Table**, and **Float** layout (20 modules, 26.4k LOC, 111 `@[Copy, Clone, PartialEq, Eq, Debug, Hash]` derive annotations, 68 CSS `from_css` parsers, 10 tree traits, 71 generic operator `impl`s).

## Installation

```bash
cap add taffy
```

## Quick Start

```cp
import { TaffyTree, Style, AvailableSpace, parseDisplay } from "taffy";

fn main()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let st = Style.default();
    st.display = try parseDisplay("flex");
    const child = try tree.newLeaf(Style.default());
    const root = try tree.newWithChildren(st, &[child]);

    try tree.computeLayout(root, .{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.definite(200.0),
    });
    const lay = try tree.layout(root);
    std.debug.print("root: {d:.1}x{d:.1}\n", .{ lay.size.width, lay.size.height });
}
```

## Module Highlights

- **Core Layout Algorithms**: `block.cp`, `flexbox.cp`, `grid.cp`, `table.cp`, `float.cp`, `round.cp`, `compute.cp`
- **Style & CSS Parsing**: `style.cp`, `compact_length.cp` (64-bit NaN-boxing), `sizing_keyword.cp`, `style_traits.cp`, `style_helpers.cp`, `style_parse.cp` (68 `from_css` parsers)
- **Tree & Caching**: `tree.cp` (`TaffyTree`), `store.cp` (9-slot layout cache), `traits.cp` (10 tree abstraction traits), `geometry.cp`, `ops.cp` (10 generic operator traits & 65 `@cfg` gates)

## Full Documentation

See [`doc/lib/taffy.md`](../../doc/lib/taffy.md) and [`src/index.d.cp`](./src/index.d.cp).
