# supports-hyperlinks@3.2.0 (Agent Quickref)

> Detects whether a terminal supports rendering hyperlinks — 1:1 port of crates.io/supports-hyperlinks | License: Apache-2.0
> Import: `import { ... } from "supports-hyperlinks";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Stream`

## Functions
- `export fn getEnv(name: [*:0]&u8!): (&[]u8)?;`
- `export fn supportsHyperlinksWithEnv(env: HyperlinkEnv): bool;`
- `export fn supports_hyperlinks(): bool;`
- `export fn supportsHyperlinks(): bool;`
- `export fn isATty(stream: Stream): bool;`
- `export fn onWithEnv(env: HyperlinkEnv, is_tty: bool): bool;`
- `export fn on(stream: Stream): bool;`
