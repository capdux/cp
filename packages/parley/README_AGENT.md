# parley (Agent Quick Ref)

- **Import**: `import { FontContext, LayoutContext, Layout, ParlanceTag, Properties, AttributedText, EmojiRunIter, EngineAnalyzer, EngineBidiResolver, EngineReshaper, FontiqueCollection, detectCurrentBackend, AlignmentSolver, ParleyPlainEditor } from "parley";`
- **Layout**: `FontContext` + `LayoutContext` -> `rangedBuilder` -> `buildInto` -> `breakAllLines(w)` -> `alignLines(w, .Start, ...)`
- **7 Crates (24 files)**: `parley` (10f), `fontique` (5f, pure-CP Fontconfig/CoreText/DirectWrite/Android), `parley_engine` (5f, UAX #9/14 + incremental reshaper), `parlance` (`parlance_types.cp`, 13 `impl From<T>`), `attributed_text`, `parley_data` (PackTab O(1)), `parley_emoji` (13x14 DFA).
- **Disambiguated Aliases**: `ResolveStyleRange`, `ClusterBreakReason`, `ClusterLineMetrics`, `AtomTextRange`, `ReshapeCharInfo`, `SpacingBoxMetrics`, `SpacingStyleMetrics`, `SpacingInlineBoxPlacement`.
- **Tests**: `cap test -m cap/test/testPkgParleyDeep.cp`, `cap run cap/test/testPkgParleyWorkspaceDeep.cp`
