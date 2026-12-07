# sys-locale@0.3.2 (Agent Quickref)

> Obtain the current system or application BCP 47 locale(s) across Unix, Apple, Windows, Android — 1:1 port of crates.io/sys-locale | License: MIT OR Apache-2.0
> Import: `import { ... } from "sys-locale";` | Full types: `src/index.d.cp`

## Functions
- `export fn getLocales(): LocaleList;`
- `export fn getLocale(): LocaleString?;`
- `export fn getLocaleOr(fallback: &[]u8): LocaleString;`
