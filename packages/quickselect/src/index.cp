// Source: npm/quickselect@3.0.0 (https://github.com/mourner/quickselect, ISC) | Upstream LOC: 74 -> CP LOC: 86 (116.2%)
/// Comparator function type returning `< 0` if `a < b`, `0` if `a == b`, `> 0` if `a > b`.
pub type CompareFn = *const fn (f64, f64): i32;

/// Rearranges items in `arr` so that all items in `[left, k]` are the smallest.
/// The `k`-th element will have the `(k - left + 1)`-th smallest value in `[left, right]`.
///
/// Mirrors `quickselect(arr, k, left = 0, right = arr.length - 1, compare = defaultCompare)`.
pub fn quickselect(
    arr: []f64,
    k: usize,
    left_opt: usize?,
    right_opt: usize?,
    compare_opt: CompareFn?,
) {
    if (arr.len <= 1) return;
    const left_u: usize = left_opt ?? 0;
    const right_u: usize = right_opt ?? (arr.len - 1);
    if (left_u >= right_u || right_u >= arr.len || k < left_u || k > right_u) return;
    quickselectStep(
        arr,
        @as(i64, @intCast(k)),
        @as(i64, @intCast(left_u)),
        @as(i64, @intCast(right_u)),
        compare_opt ?? &defaultCompare,
    );
}

fn quickselectStep(arr: []f64, k: i64, left_in: i64, right_in: i64, compare: CompareFn) {
    let left = left_in;
    let right = right_in;

    while (right > left) {
        if (right - left > 600) {
            const n: f64 = @floatFromInt(right - left + 1);
            const m: f64 = @floatFromInt(k - left + 1);
            const z: f64 = @log(n);
            const s: f64 = 0.5 * @exp(2.0 * z / 3.0);
            const sign: f64 = if (m - n / 2.0 < 0.0) -1.0 else 1.0;
            const sd: f64 = 0.5 * @sqrt(z * s * (n - s) / n) * sign;
            const kf: f64 = @floatFromInt(k);
            const new_left_i: i64 = @intFromFloat(@floor(kf - m * s / n + sd));
            const new_right_i: i64 = @intFromFloat(@floor(kf + (n - m) * s / n + sd));
            const new_left: i64 = if (new_left_i > left) new_left_i else left;
            const new_right: i64 = if (new_right_i < right) new_right_i else right;
            quickselectStep(arr, k, new_left, new_right, compare);
        }

        const t = arr[@as(usize, @intCast(k))];
        let i: i64 = left;
        let j: i64 = right;

        swap(arr, @as(usize, @intCast(left)), @as(usize, @intCast(k)));
        if (compare(arr[@as(usize, @intCast(right))], t) > 0) swap(arr, @as(usize, @intCast(left)), @as(usize, @intCast(right)));

        while (i < j) {
            swap(arr, @as(usize, @intCast(i)), @as(usize, @intCast(j)));
            i += 1;
            j -= 1;
            while (compare(arr[@as(usize, @intCast(i))], t) < 0) i += 1;
            while (compare(arr[@as(usize, @intCast(j))], t) > 0) j -= 1;
        }

        if (compare(arr[@as(usize, @intCast(left))], t) == 0) {
            swap(arr, @as(usize, @intCast(left)), @as(usize, @intCast(j)));
        } else {
            j += 1;
            swap(arr, @as(usize, @intCast(j)), @as(usize, @intCast(right)));
        }

        if (j <= k) left = j + 1;
        if (k <= j) right = j - 1;
    }
}

/// Swap two elements at indices `i` and `j` in `arr`.
pub fn swap(arr: []f64, i: usize, j: usize) {
    const tmp = arr[i];
    arr[i] = arr[j];
    arr[j] = tmp;
}

/// Default ascending numeric comparator.
pub fn defaultCompare(a: f64, b: f64): i32 {
    return if (a < b) -1 else if (a > b) 1 else 0;
}
