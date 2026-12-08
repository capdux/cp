import * as vbs from "../../packages/value-bag-serde1/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    if (!vbs.FEATURE_OWNED or !vbs.FEATURE_JSON or !vbs.FEATURE_TEST) {
        return error.FeatureFlagMismatch;
    }
    if (!vbs.json.validateJsonStrict("{\"ok\":true}")) {
        return error.JsonValidationFailed;
    }
    print("testPkgValueBagSerde1: ALL PASSED\n");
}
