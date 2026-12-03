// Type definitions for CP

import { upEq } from "./types.cp";
import { defaultPortForProtocol, stripTrailingColon, stripLeadingQuestion, stripLeadingHash } from "./url_parser.cp";
import { CompiledComponent, compileComponent, execComponent } from "./matcher.cp";
export class URLPattern {
    protocol: string,
    username: string,
    password: string,
    hostname: string,
    port: string,
    pathname: string,
    search: string,
    hash: string,
    ignore_case: bool,
    c_protocol: CompiledComponent,
    c_username: CompiledComponent,
    c_password: CompiledComponent,
    c_hostname: CompiledComponent,
    c_port: CompiledComponent,
    c_pathname: CompiledComponent,
    c_search: CompiledComponent,
    c_hash: CompiledComponent,
    fn fromInitOpts(init: URLPatternInit, opts: URLPatternOptions): URLPattern?;
    fn fromInit(init: URLPatternInit): URLPattern?;
    fn fromStringOpts(pattern: string, base_url: string?, opts: URLPatternOptions): URLPattern?;
    fn fromString(pattern: string, base_url: string?): URLPattern?;
    fn hasRegExpGroups(): bool;
    fn execComponents(u: ParsedUrlComponents): URLPatternResult?;
    fn execInto(input: string, base_url: string?, path_buf: []u8): URLPatternResult?;
    fn exec(input: string, base_url: string?): URLPatternResult?;
    fn test(input: string, base_url: string?): bool;
    fn testUrl(input: string, base_url: string?): bool;
    fn matches(input: string, base_url: string?): bool;
    fn execInit(init: URLPatternInit): URLPatternResult?;
    fn testInit(init: URLPatternInit): bool;
}

