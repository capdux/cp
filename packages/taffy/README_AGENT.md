# taffy (Agent Quick Ref)

- **Import**: `import { TaffyTree, Style, AvailableSpace, Display, Dimension, CompactLength, parseDisplay } from "taffy";`
- **Core Flow**: `let tree = TaffyTree.init(); defer tree.deinit();` -> `tree.newLeaf(style)` / `tree.newWithChildren(style, children)` -> `try tree.computeLayout(root, .{ width: AvailableSpace.definite(w), height: AvailableSpace.definite(h) })` -> `const lay = try tree.layout(node);`
- **CSS Parsers**: `parseDisplay`, `parsePosition`, `parseFlexDirection`, `parseFlexWrap`, `parseDimension`, `parseLengthPercentage`, `parseLengthPercentageAuto`, `parseGridTrackSize` (68 `parse*` fns in `style_parse.cp`)
- **Traits & Derives**: 111 `@[Copy, Clone, PartialEq, Eq, Debug, Hash]` types; 10 tree traits (`TraversePartialTree`..`LayoutGridContainer`); 10 generic op traits in `ops.cp`; `FloatContext` in `float.cp`.
- **Tests**: `cap test -m cap/test/testPkgTaffy.cp`, `testPkgTaffyDeep.cp`, `testPkgTaffyFixturesParity.cp`, `testPkgTaffyOpsAndParse.cp`
