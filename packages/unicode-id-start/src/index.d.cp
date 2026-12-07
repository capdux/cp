// Type definitions for CP

import { ASCII_CONTINUE, ASCII_START, CHUNK, LEAF, TRIE_CONTINUE, TRIE_START } from "./tables.cp";
export fn isIdStartAscii(b: u8): bool;
export fn isIdContinueAscii(b: u8): bool;
export fn isIdStartUnicode(ch: u21): bool;
export fn isIdStart(ch: u21): bool;
export fn isIdContinueUnicode(ch: u21): bool;
export fn isIdContinue(ch: u21): bool;
export fn is_id_start(ch: u21): bool;
export fn is_id_start_unicode(ch: u21): bool;
export fn is_id_continue(ch: u21): bool;
export fn is_id_continue_unicode(ch: u21): bool;
export fn isValidIdent(s: &[]u8): bool;
export fn scanIdentPrefix(s: &[]u8): usize;
export fn isJsIdStart(ch: u21): bool;
export fn isJsIdContinue(ch: u21): bool;
export fn countIdStart(s: &[]u8): usize?;
export fn countIdContinue(s: &[]u8): usize?;
