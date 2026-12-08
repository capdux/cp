const std = @import("std");
import * as gql from "../../packages/graphql-client/src/index.cp";
import * as json from "cap:json";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. QuerySpec & QueryBody JSON serialization
    const spec = gql.QuerySpec.init("StarWarsQuery", "query StarWarsQuery($ep: Episode) { hero(episode: $ep) { name } }");
    let req = try gql.buildPostRequest(allocator, "https://api.example.com/graphql", spec, "{\"ep\":\"NEWHOPE\"}");
    defer req.deinit(allocator);
    if (!std.mem.eql(u8, req.content_type, "application/json")) return error.BadContentType;
    if (!json.validateJsonStrict(req.body_json)) return error.InvalidBodyJson;
    if (std.mem.indexOf(u8, req.body_json, "\"operationName\":\"StarWarsQuery\"") == null) return error.MissingOpName;

    // 2. Location, PathFragment, and Error display formatting
    const locs: [2]gql.Location = .{ gql.Location.init(3, 13), gql.Location.init(56, 1) };
    const path: [4]gql.PathFragment = .{
        gql.PathFragment.fromKey("home"),
        gql.PathFragment.fromKey("alone"),
        gql.PathFragment.fromIndex(3),
        gql.PathFragment.fromKey("rating"),
    };
    const exts: [1]gql.ExtensionEntry = .{
        gql.ExtensionEntry.init("code", "\"CAN_NOT_FETCH_BY_ID\""),
    };
    const err_obj = gql.Error.withDetails("Query failed", &locs, &path, &exts);
    const disp = try err_obj.display(allocator);
    defer allocator.free(disp);
    if (!std.mem.eql(u8, disp, "home/alone/3/rating:3:13: Query failed")) return error.BadDisplay;
    if (code := err_obj.getExtension("code")) {
        if (!std.mem.eql(u8, code, "\"CAN_NOT_FETCH_BY_ID\"")) return error.BadExt;
    } else return error.MissingExt;

    // 3. Error JSON serialization & Response envelope
    const err_json = try gql.errorToJson(allocator, err_obj);
    defer allocator.free(err_json);
    if (!json.validateJsonStrict(err_json)) return error.InvalidErrorJson;

    const ok_resp = gql.RawResponse.ok("{\"hero\":{\"name\":\"R2-D2\"}}");
    if (!ok_resp.isOk() or ok_resp.hasErrors()) return error.BadOkResp;

    const errs: [1]gql.Error = .{ err_obj };
    const err_resp = gql.RawResponse.withErrors(&errs);
    if (!err_resp.hasErrors() or err_resp.errorCount() != 1) return error.BadErrResp;
    if (!gql.validateResponseJson("{\"data\":null,\"errors\":[]}")) return error.BadValidate;
}
