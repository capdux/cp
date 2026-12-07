// Type definitions for CP

import { LANGUAGE, LC_ALL, LC_MESSAGES, LANG, LocaleString, LocaleList, UnixEnv, posixToBcp47, getFromUnixEnv, getUnixLocales } from "./unix.cp";
export fn getLocales(): LocaleList;
export fn getLocale(): LocaleString?;
export fn getLocaleOr(fallback: &[]u8): LocaleString;
