// Type definitions for CP

import { SizeHint, StringContext, AutoContext, NodeType, IterType, IntoIterType, DrainType, IntersectionType, DifferenceType, SymmetricDifferenceType, UnionType } from "./iter.cp";
import { LinkedHashSetVisitor, serializeJson, deserializeJsonI64, deserializeJsonStringsOwned } from "./serde.cp";
export fn LinkedHashSetWithContext(comptime T: type, comptime Context: type): type;
export fn LinkedHashSet(comptime T: type): type;
