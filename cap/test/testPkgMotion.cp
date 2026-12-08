// cap/test/testPkgMotion.cp — Comprehensive tests for `motion`
const std = @import("std");
import { expect } from "cap:test";
import {
    MOTION_VERSION,
    MotionValue,
    mix,
    progressOf,
    ThreeObject,
    ThreeMaterial,
    isThreeSubject,
    getThreeObjectValue,
    setThreeObjectValue,
    lookupThreeTransform,
    toLinear,
    toSRGB,
    parseHexColor,
    srgbToLinearColor,
    linearToSRGBColor,
    eulerFromQuaternion,
    quatFromEuler,
    resolveVGPUKey,
    VGPUSubject,
    DEG_TO_RAD,
} from "motion";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

fn main(): !void {
    // 1. Version & MotionValue
    expect(std.mem.eql(u8, MOTION_VERSION, "15.0.2"));
    let mv = MotionValue.init(10.0);
    expect(mv.get() == 10.0);
    mv.set(30.0, 500.0);
    expect(mv.get() == 30.0);
    expect(approxEq(mv.getVelocity(), 40.0, 0.001));
    mv.jump(100.0);
    expect(mv.get() == 100.0);
    expect(mv.getVelocity() == 0.0);
    expect(approxEq(mix(0.0, 100.0, 0.25), 25.0, 0.0001));
    expect(approxEq(progressOf(10.0, 50.0, 30.0), 0.5, 0.0001));

    // 2. Three.js transform, material, uniform bindings
    let mesh = ThreeObject{ .material = ThreeMaterial{} };
    expect(isThreeSubject(mesh));
    expect(lookupThreeTransform("rotateY") != null);
    expect(setThreeObjectValue(&mesh, "x", 12.5));
    expect(setThreeObjectValue(&mesh, "rotateY", 90.0));
    expect(setThreeObjectValue(&mesh, "scale", 2.5));
    expect(setThreeObjectValue(&mesh, "opacity", 0.4));
    expect(setThreeObjectValue(&mesh, "uTime", 3.14));

    if (vx := getThreeObjectValue(&mesh, "x")) {
        expect(approxEq(vx, 12.5, 0.0001));
    } else {
        expect(false);
    }
    expect(approxEq(mesh.rotation.y, 90.0 * DEG_TO_RAD, 0.0001));
    if (ry := getThreeObjectValue(&mesh, "rotateY")) {
        expect(approxEq(ry, 90.0, 0.0001));
    } else {
        expect(false);
    }
    expect(approxEq(mesh.scale.x, 2.5, 0.0001));
    expect(approxEq(mesh.scale.z, 2.5, 0.0001));
    if (op := getThreeObjectValue(&mesh, "opacity")) {
        expect(approxEq(op, 0.4, 0.0001));
    } else {
        expect(false);
    }
    if (ut := getThreeObjectValue(&mesh, "uTime")) {
        expect(approxEq(ut, 3.14, 0.0001));
    } else {
        expect(false);
    }

    // 3. vgpu color conversion & hex parsing
    expect(approxEq(toSRGB(toLinear(0.5)), 0.5, 0.0001));
    if (c := parseHexColor("#ff8000")) {
        expect(c.r == 255.0);
        expect(c.g == 128.0);
        expect(c.b == 0.0);
        const lin = srgbToLinearColor(c);
        const back = linearToSRGBColor(lin);
        expect(approxEq(back.r, 255.0, 0.01));
        expect(approxEq(back.g, 128.0, 0.01));
    } else {
        expect(false);
    }

    // 4. vgpu quaternion <-> euler & batched scene node flush
    const euler_in: [3]f64 = .{ 0.3, -0.5, 0.8 };
    const q = quatFromEuler(euler_in);
    const euler_out = eulerFromQuaternion(q);
    expect(approxEq(euler_out[0], euler_in[0], 0.0001));
    expect(approxEq(euler_out[1], euler_in[1], 0.0001));
    expect(approxEq(euler_out[2], euler_in[2], 0.0001));

    const key_t = resolveVGPUKey(true, "rotateY");
    expect(std.mem.eql(u8, key_t.path, "rotation"));
    expect(key_t.degrees == true);

    let node = VGPUSubject{};
    expect(node.queue("x", 5.0));
    expect(node.queue("rotateY", 45.0));
    expect(node.queue("scale", 3.0));
    node.flush();
    expect(approxEq(node.position[0], 5.0, 0.0001));
    expect(approxEq(node.scale[2], 3.0, 0.0001));
    if (ry2 := node.readInitial("rotateY")) {
        expect(approxEq(ry2, 45.0, 0.001));
    } else {
        expect(false);
    }
}
