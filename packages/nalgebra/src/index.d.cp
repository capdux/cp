// Type definitions for CP

import { Vector2 as MintVector2, Vector3 as MintVector3, Vector4 as MintVector4, RowMatrix2 as MintRowMatrix2Legacy, RowMatrix3 as MintRowMatrix3Legacy, RowMatrix4 as MintRowMatrix4Legacy } from "../../mint/src/index.cp";
import { na_sqrt } from "./scalar.cp";
export fn vec2Add(a: MintVector2, b: MintVector2): MintVector2;
export fn vec2Sub(a: MintVector2, b: MintVector2): MintVector2;
export fn vec2Scale(v: MintVector2, s: f64): MintVector2;
export fn vec2Norm(v: MintVector2): f64;
export fn vec3Add(a: MintVector3, b: MintVector3): MintVector3;
export fn vec3Sub(a: MintVector3, b: MintVector3): MintVector3;
export fn vec3Scale(v: MintVector3, s: f64): MintVector3;
export fn vec3Norm(v: MintVector3): f64;
export fn vec3Normalize(v: MintVector3): MintVector3?;
export fn vec3Lerp(a: MintVector3, b: MintVector3, t: f64): MintVector3;
export fn vec3Distance(a: MintVector3, b: MintVector3): f64;
export fn mat2Mul(a: MintRowMatrix2Legacy, b: MintRowMatrix2Legacy): MintRowMatrix2Legacy;
export fn mat2Inverse(m: MintRowMatrix2Legacy): MintRowMatrix2Legacy?;
export fn mat3Det(m: MintRowMatrix3Legacy): f64;
export fn mat3Mul(a: MintRowMatrix3Legacy, b: MintRowMatrix3Legacy): MintRowMatrix3Legacy;
export fn mat3Inverse(m: MintRowMatrix3Legacy): MintRowMatrix3Legacy?;
export fn mat4Mul(a: MintRowMatrix4Legacy, b: MintRowMatrix4Legacy): MintRowMatrix4Legacy;
export fn mat4Translation(tx: f64, ty: f64, tz: f64): MintRowMatrix4Legacy;
export fn mat4Scaling(sx: f64, sy: f64, sz: f64): MintRowMatrix4Legacy;
export fn mat4TransformPoint(m: MintRowMatrix4Legacy, p: MintVector3): MintVector3;
