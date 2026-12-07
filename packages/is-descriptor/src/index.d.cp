// Type definitions for CP

import { JsType, PropEntry, NamedDescriptor, isObject, isDataDescriptor } from "is-data-descriptor";
import { JsType as AccJsType, PropEntry as AccPropEntry, isAccessorDescriptor } from "is-accessor-descriptor";
export fn toAccType(t: JsType): AccJsType;
export fn checkAccessor(entries: &[]PropEntry): bool;
export fn isDescriptor(entries: &[]PropEntry): bool;
export fn isDescriptorVal(kind: JsType, entries: &[]PropEntry, throws_on_inspect: bool): bool;
export fn isDescriptorProp(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool, ctor_throws: bool): bool;
export fn isDescriptorFallback(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool, ctor_throws: bool): bool;
