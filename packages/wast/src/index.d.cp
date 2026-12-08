// Type definitions for CP

import { ParseBuffer } from "./parser.cp";
import { EncodeOptions } from "./encode.cp";
import { Module, parseCoreModule } from "./core/module.cp";
import { encodeCoreModule } from "./core/binary.cp";
import { Component, Wat, WatKind, parseComponent, parseWatDoc } from "./component/component.cp";
import { encodeComponent } from "./component/binary.cp";
import { Wast, parseWast } from "./wast.cp";
export fn watToWasm(alloc: std.mem.Allocator, wat_src: &[]u8): ![]u8;
export fn watToWasmWithOptions(alloc: std.mem.Allocator, wat_src: &[]u8, opts: EncodeOptions): ![]u8;
export fn parseModuleFromBuffer(buf: &mut ParseBuffer): !Module;
export fn parseComponentFromBuffer(buf: &mut ParseBuffer): !Component;
export fn parseWastFromBuffer(buf: &mut ParseBuffer): !Wast;
