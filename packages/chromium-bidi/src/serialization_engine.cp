// packages/chromium-bidi/src/serialization_engine.cp
// W3C WebDriver BiDi `script` RemoteValue / LocalValue serialization, SerializationOptions,
// ResultOwnership handle pinning (`root` / `none`), `script.disown`, and `ChannelProxy`.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// `script.ResultOwnership` (`root` | `none`).
pub enum ResultOwnership {
    None = 0,
    Root = 1,
}

/// `script.SerializationOptions.includeShadowTree`.
pub enum ShadowTreeMode {
    None = 0,
    Open = 1,
    All = 2,
}

/// `script.SerializationOptions`.
pub struct SerializationOptions {
    pub maxDomDepth: u32? = 0,
    pub maxObjectDepth: u32? = null,
    pub includeShadowTree: ShadowTreeMode = ShadowTreeMode.None,
}

/// W3C WebDriver BiDi `script.RemoteValue` / `script.LocalValue` type tags.
pub enum BidiValueType {
    Undefined = 0,
    Null = 1,
    String = 2,
    Number = 3,
    Boolean = 4,
    BigInt = 5,
    Array = 6,
    Object = 7,
    RegExp = 8,
    Date = 9,
    Map = 10,
    Set = 11,
    Node = 12,
    Window = 13,
    Error = 14,
    Function = 15,
}

pub fn bidiValueTypeStr(t: BidiValueType): string {
    return switch (t) {
        BidiValueType.Undefined => "undefined",
        BidiValueType.Null => "null",
        BidiValueType.String => "string",
        BidiValueType.Number => "number",
        BidiValueType.Boolean => "boolean",
        BidiValueType.BigInt => "bigint",
        BidiValueType.Array => "array",
        BidiValueType.Object => "object",
        BidiValueType.RegExp => "regexp",
        BidiValueType.Date => "date",
        BidiValueType.Map => "map",
        BidiValueType.Set => "set",
        BidiValueType.Node => "node",
        BidiValueType.Window => "window",
        BidiValueType.Error => "error",
        BidiValueType.Function => "function",
    };
}

/// Serialized WebDriver BiDi `script.RemoteValue`.
pub struct RemoteValue {
    pub valueType: BidiValueType = BidiValueType.Undefined;
    pub stringVal: string = "";
    pub numberVal: f64 = 0.0;
    pub boolVal: bool = false;
    pub handle: string = "";
    pub sharedId: string = "";
    pub internalId: string = "";

    pub static fn fromString(s: string): RemoteValue {
        return RemoteValue{ valueType: BidiValueType.String, stringVal: s };
    }

    pub static fn fromNumber(n: f64): RemoteValue {
        return RemoteValue{ valueType: BidiValueType.Number, numberVal: n };
    }

    pub static fn fromBool(b: bool): RemoteValue {
        return RemoteValue{ valueType: BidiValueType.Boolean, boolVal: b };
    }

    pub static fn fromNode(sharedId: string, handle: string): RemoteValue {
        return RemoteValue{ valueType: BidiValueType.Node, sharedId: sharedId, handle: handle };
    }

    /// Format as W3C BiDi JSON `RemoteValue` (`{"type":"string","value":"..."}`).
    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        return switch (_.valueType) {
            BidiValueType.Undefined => unsafe { alloc.dupe(u8, "{\"type\":\"undefined\"}") },
            BidiValueType.Null => unsafe { alloc.dupe(u8, "{\"type\":\"null\"}") },
            BidiValueType.String => std.fmt.allocPrint(alloc, "{{\"type\":\"string\",\"value\":\"{s}\"}}", .{ _.stringVal }),
            BidiValueType.Boolean => std.fmt.allocPrint(alloc, "{{\"type\":\"boolean\",\"value\":{s}}}", .{ if (_.boolVal) "true" else "false" }),
            BidiValueType.Number => blk: {
                if (std.math.isNan(_.numberVal)) break :blk unsafe { alloc.dupe(u8, "{\"type\":\"number\",\"value\":\"NaN\"}") };
                if (std.math.isPositiveInf(_.numberVal)) break :blk unsafe { alloc.dupe(u8, "{\"type\":\"number\",\"value\":\"Infinity\"}") };
                if (std.math.isNegativeInf(_.numberVal)) break :blk unsafe { alloc.dupe(u8, "{\"type\":\"number\",\"value\":\"-Infinity\"}") };
                break :blk std.fmt.allocPrint(alloc, "{{\"type\":\"number\",\"value\":{d}}}", .{ _.numberVal });
            },
            BidiValueType.Node => std.fmt.allocPrint(alloc, "{{\"type\":\"node\",\"sharedId\":\"{s}\"}}", .{ _.sharedId }),
            else => std.fmt.allocPrint(alloc, "{{\"type\":\"{s}\"}}", .{ bidiValueTypeStr(_.valueType) }),
        };
    }
}

/// Pinned remote object handle (`ResultOwnership.Root` + `script.disown`).
pub struct PinnedHandle {
    pub handle: string = "";
    pub realmId: string = "";
    pub cdpObjectId: string = "";
    pub disowned: bool = false;
}

/// Registry of pinned remote object handles per realm (`script.disown`).
pub struct RemoteHandleRegistry {
    pub handles: ManagedVec<PinnedHandle>;

    pub static fn init(): RemoteHandleRegistry {
        return RemoteHandleRegistry{ handles: ManagedVec<PinnedHandle>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.handles.deinit();
    }

    pub fn pin(*_, alloc: std.mem.Allocator, handle: string, realmId: string, cdpObjectId: string): void! {
        if (_.handles.capacity() == 0) _.handles.alloc = alloc;
        try _.handles.push(PinnedHandle{
            handle: handle,
            realmId: realmId,
            cdpObjectId: cdpObjectId,
        });
    }

    pub fn disown(*_, realmId: string, handle: string): bool {
        let i: usize = 0;
        while (i < _.handles.items.len) {
            if (!_.handles.items[i].disowned &&
                std.mem.eql(u8, _.handles.items[i].realmId, realmId) &&
                std.mem.eql(u8, _.handles.items[i].handle, handle)) {
                _.handles.items[i].disowned = true;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeCountForRealm(realmId: string): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.handles.items.len) {
            if (!_.handles.items[i].disowned && std.mem.eql(u8, _.handles.items[i].realmId, realmId)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }
}

/// `script.ChannelProperties` & `ChannelProxy` (`src/bidiMapper/modules/script/ChannelProxy.js`).
pub struct ChannelBinding {
    pub channelId: string = "";
    pub ownership: ResultOwnership = ResultOwnership.None;
    pub messagesSent: u64 = 0;
}
